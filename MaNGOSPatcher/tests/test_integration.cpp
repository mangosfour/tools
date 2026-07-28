#include <QtTest>
#include <QFileInfo>
#include <QFile>
#include "PatchEngine.h"

using namespace patcher;

static const QString kClientDir =
    "E:/Mangos/Clients/MoP_Four/WoW-5.4.8-18414-all";

// Always read the pristine *_backup.exe when one exists.
//
// The live Wow.exe/Wow-64.exe in a working client are usually already patched, and if they
// were patched by an OLDER version of PatchTable.h they validate as Mismatch -- which would
// fail this test for a reason that has nothing to do with the current table being correct.
// The backup is the untouched original, so it gives a deterministic answer regardless of
// what state the developer's client happens to be in.
static QString pristinePath(const QString &exeName)
{
    const QFileInfo fi(exeName);
    const QString backup =
        kClientDir + "/" + fi.completeBaseName() + "_backup." + fi.suffix();
    if (QFileInfo::exists(backup))
    {
        return backup;
    }
    return kClientDir + "/" + exeName;
}

static bool readPristine(const QString &exeName, QByteArray &out)
{
    QFile f(pristinePath(exeName));
    if (!f.open(QIODevice::ReadOnly))
    {
        return false;
    }
    out = f.readAll();
    f.close();
    return true;
}

class TestIntegration : public QObject
{
    Q_OBJECT
private slots:
    // Every offset and every `unpatched` blob in the table must match a real 5.4.8 binary.
    // This is the test that catches a mistyped offset -- the unit tests only check the
    // table is well formed, not that it describes the actual client.
    void tableMatchesRealClient()
    {
        for (const BuildDef &def : knownBuilds())
        {
            QByteArray data;
            if (!QFileInfo::exists(pristinePath(def.fileName)))
            {
                QSKIP("real 5.4.8 client not present; skipping integration test");
            }
            QVERIFY2(readPristine(def.fileName, data), qPrintable(def.fileName + ": unreadable"));

            QCOMPARE(qint64(data.size()), def.exeLength);
            QCOMPARE(identifyBuild(data.size()), &def);

            const ValidateResult vr = validate(data, def);
            QVERIFY2(vr.state == TargetState::Unpatched,
                     qPrintable(def.fileName + ": pristine client did not validate as "
                                               "Unpatched\n"
                                + vr.report));
        }
    }

    // Applying the table to a real client must produce exactly the bytes the table promises,
    // and round-tripping back must reproduce the original byte for byte.
    void patchAndUnpatchRoundTrip()
    {
        for (const BuildDef &def : knownBuilds())
        {
            QByteArray data;
            if (!QFileInfo::exists(pristinePath(def.fileName)))
            {
                QSKIP("real 5.4.8 client not present; skipping integration test");
            }
            QVERIFY(readPristine(def.fileName, data));

            const QByteArray patched = buildCopy(data, def, true);
            QCOMPARE(patched.size(), data.size());
            for (const PatchSite &s : def.sites)
            {
                QCOMPARE(patched.mid(s.offset, s.patched.size()), s.patched);
            }
            QCOMPARE(validate(patched, def).state, TargetState::Patched);

            QCOMPARE(buildCopy(patched, def, false), data);
        }
    }
};

QTEST_GUILESS_MAIN(TestIntegration)
#include "test_integration.moc"
