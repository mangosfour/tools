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

namespace {

QString backupName(const QString &fileName)
{
    QFileInfo fi(fileName);
    return fi.completeBaseName() + "_backup." + fi.suffix();
}

} // namespace

OpResult applyPatch(const QString &dir, const Target &t)
{
    if (!t.def)
    {
        return { false, "  no build definition\n" };
    }

    QDir d(dir);
    const QString file = d.filePath(t.fileName);
    const QString backup = d.filePath(backupName(t.fileName));
    const QString patchTmp = file + ".patch.tmp";

    QFile in(file);
    if (!in.open(QIODevice::ReadOnly))
    {
        return { false, QString("  cannot read %1\n").arg(t.fileName) };
    }
    const QByteArray data = in.readAll();
    in.close();

    const QByteArray patched = buildCopy(data, *t.def, true);

    // Write the complete patched image to a temp file first; the live binary is
    // never touched until a fully-written copy exists on disk.
    QFile::remove(patchTmp);
    {
        QFile out(patchTmp);
        if (!out.open(QIODevice::WriteOnly) || out.write(patched) != patched.size())
        {
            out.close();
            QFile::remove(patchTmp);
            return { false, QString("  error preparing patched %1\n").arg(t.fileName) };
        }
        out.close();
    }

    // Replace any stale backup, then move the original aside.
    if (QFile::exists(backup) && !QFile::remove(backup))
    {
        QFile::remove(patchTmp);
        return { false, QString("  could not remove old %1 — is WoW running?\n")
                            .arg(backupName(t.fileName)) };
    }

    if (!QFile::rename(file, backup))
    {
        QFile::remove(patchTmp);
        return { false, QString("  could not back up %1 — make sure WoW is closed\n")
                            .arg(t.fileName) };
    }

    // Swap the completed temp into place; on failure restore from backup.
    if (!QFile::rename(patchTmp, file))
    {
        if (!QFile::rename(backup, file))
        {
            return { false, QString("  error installing patched %1; original preserved as %2\n")
                                .arg(t.fileName, backupName(t.fileName)) };
        }
        QFile::remove(patchTmp);
        return { false, QString("  error installing patched %1; restored from backup\n")
                            .arg(t.fileName) };
    }

    return { true, QString("  patched %1 (backup: %2)\n")
                       .arg(t.fileName, backupName(t.fileName)) };
}

OpResult applyUnpatch(const QString &dir, const Target &t)
{
    if (!t.def)
    {
        return { false, "  no build definition\n" };
    }

    QDir d(dir);
    const QString file = d.filePath(t.fileName);
    const QString backup = d.filePath(backupName(t.fileName));
    const QString restoreTmp = file + ".restore.tmp";
    const QString patchedTmp = file + ".patched.tmp";

    QFile in(file);
    if (!in.open(QIODevice::ReadOnly))
    {
        return { false, QString("  cannot read %1\n").arg(t.fileName) };
    }
    const QByteArray data = in.readAll();
    in.close();

    const QByteArray restored = buildCopy(data, *t.def, false);

    QFile::remove(restoreTmp);
    QFile::remove(patchedTmp);

    {
        QFile rf(restoreTmp);
        if (!rf.open(QIODevice::WriteOnly) || rf.write(restored) != restored.size())
        {
            rf.close();
            QFile::remove(restoreTmp);
            return { false, QString("  error preparing restored %1\n").arg(t.fileName) };
        }
        rf.close();
    }

    if (!QFile::rename(file, patchedTmp))
    {
        QFile::remove(restoreTmp);
        return { false, QString("  could not move %1 aside — make sure WoW is closed\n")
                            .arg(t.fileName) };
    }

    if (!QFile::rename(restoreTmp, file))
    {
        if (!QFile::rename(patchedTmp, file))
        {
            return { false, QString("  error restoring %1; patched copy preserved as %2\n")
                                .arg(t.fileName, QFileInfo(patchedTmp).fileName()) };
        }
        return { false, QString("  error restoring %1; rolled back\n").arg(t.fileName) };
    }

    QFile::remove(patchedTmp);
    QFile::remove(backup);
    return { true, QString("  restored %1\n").arg(t.fileName) };
}

} // namespace patcher
