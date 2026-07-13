#include "PatchEngine.h"
#include <QStringList>
#include <QDir>
#include <QFileInfo>

namespace patcher {

const BuildDef *identifyBuild(qint64 fileSize, const QVector<BuildDef> &builds)
{
    for (const BuildDef &b : builds)
    {
        if (b.exeLength == fileSize)
        {
            return &b;
        }
    }
    return nullptr;
}

ValidateResult validate(const QByteArray &data, const BuildDef &def)
{
    bool allUnpatched = true;
    bool allPatched = true;
    QString report;

    for (const PatchSite &s : def.sites)
    {
        QByteArray cur = data.mid(s.offset, s.unpatched.size());
        const bool isUn = (cur == s.unpatched);
        const bool isP = (cur == s.patched);

        if (!isUn)
        {
            allUnpatched = false;
        }
        if (!isP)
        {
            allPatched = false;
        }

        if (!isUn && !isP)
        {
            report += QString("  offset 0x%1: expected %2 or %3, found %4\n")
                          .arg(s.offset, 0, 16)
                          .arg(QString::fromLatin1(s.unpatched.toHex(' ')))
                          .arg(QString::fromLatin1(s.patched.toHex(' ')))
                          .arg(QString::fromLatin1(cur.toHex(' ')));
        }
    }

    TargetState state;
    if (allUnpatched)
    {
        state = TargetState::Unpatched;
    }
    else if (allPatched)
    {
        state = TargetState::Patched;
    }
    else if (report.isEmpty())
    {
        state = TargetState::Mixed; // each site matched one-or-other, not uniform
    }
    else
    {
        state = TargetState::Mismatch;
    }

    return { state, report };
}

QByteArray buildCopy(const QByteArray &data, const BuildDef &def, bool wantPatched)
{
    QByteArray out = data; // detaches; we write into the copy
    for (const PatchSite &s : def.sites)
    {
        const QByteArray &src = wantPatched ? s.patched : s.unpatched;
        for (qsizetype i = 0; i < src.size(); ++i)
        {
            out[s.offset + i] = src[i];
        }
    }
    return out;
}

QVector<Target> discover(const QString &dir, const QVector<BuildDef> &builds)
{
    QVector<Target> out;
    QDir d(dir);
    for (const BuildDef &def : builds)
    {
        const QString path = d.filePath(def.fileName);
        QFileInfo fi(path);
        if (!fi.exists())
        {
            continue;
        }

        if (fi.size() != def.exeLength)
        {
            out.append({ def.fileName, nullptr, TargetState::Mismatch,
                         QString("  %1: unsupported size %2 (expected %3)\n")
                             .arg(def.fileName)
                             .arg(fi.size())
                             .arg(def.exeLength) });
            continue;
        }

        QFile f(path);
        f.open(QIODevice::ReadOnly);
        const QByteArray data = f.readAll();
        f.close();

        ValidateResult vr = validate(data, def);
        out.append({ def.fileName, &def, vr.state, vr.report });
    }
    return out;
}

} // namespace patcher
