#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include "PatchEngine.h"
#include "testhelpers.h"

using namespace patcher;
using namespace patcher::test;

class TestFileOps : public QObject
{
    Q_OBJECT
private slots:
    void discoverFindsUnpatched()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QVector<BuildDef> fb = fakeBuilds();
        writeFile(QDir(tmp.path()).filePath("Fake.exe"), unpatchedBuf());

        QVector<Target> ts = discover(tmp.path(), fb);
        QCOMPARE(ts.size(), 1);
        QCOMPARE(ts[0].fileName, QString("Fake.exe"));
        QVERIFY(ts[0].def != nullptr);
        QCOMPARE(int(ts[0].state), int(TargetState::Unpatched));
    }

    void discoverReportsUnsupportedSize()
    {
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        writeFile(QDir(tmp.path()).filePath("Fake.exe"), QByteArray(8, '\x00')); // wrong size

        QVector<Target> ts = discover(tmp.path(), fb);
        QCOMPARE(ts.size(), 1);
        QVERIFY(ts[0].def == nullptr);
        QCOMPARE(int(ts[0].state), int(TargetState::Mismatch));
    }

    void discoverIgnoresMissing()
    {
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        QVector<Target> ts = discover(tmp.path(), fb);
        QCOMPARE(ts.size(), 0);
    }

    void patchThenUnpatchRoundTrip()
    {
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        const QString exe = QDir(tmp.path()).filePath("Fake.exe");
        const QString backup = QDir(tmp.path()).filePath("Fake_backup.exe");
        writeFile(exe, unpatchedBuf());

        QVector<Target> ts = discover(tmp.path(), fb);
        QCOMPARE(ts.size(), 1);

        OpResult pr = applyPatch(tmp.path(), ts[0]);
        QVERIFY2(pr.ok, qPrintable(pr.report));
        QVERIFY(QFile::exists(backup));
        QCOMPARE(readFile(exe), buildCopy(unpatchedBuf(), fb[0], true));
        QCOMPARE(readFile(backup), unpatchedBuf());

        QVector<Target> ts2 = discover(tmp.path(), fb);
        QCOMPARE(int(ts2[0].state), int(TargetState::Patched));

        OpResult ur = applyUnpatch(tmp.path(), ts2[0]);
        QVERIFY2(ur.ok, qPrintable(ur.report));
        QCOMPARE(readFile(exe), unpatchedBuf());
        QVERIFY(!QFile::exists(backup));
    }

    void patchReplacesStaleBackup()
    {
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        const QString exe = QDir(tmp.path()).filePath("Fake.exe");
        const QString backup = QDir(tmp.path()).filePath("Fake_backup.exe");
        writeFile(exe, unpatchedBuf());
        writeFile(backup, QByteArray(16, '\x55')); // stale junk backup

        QVector<Target> ts = discover(tmp.path(), fb);
        OpResult pr = applyPatch(tmp.path(), ts[0]);
        QVERIFY2(pr.ok, qPrintable(pr.report));
        QCOMPARE(readFile(backup), unpatchedBuf()); // stale backup replaced by real original
    }

    void patchLeavesNoTempFile()
    {
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        const QString exe = QDir(tmp.path()).filePath("Fake.exe");
        writeFile(exe, unpatchedBuf());

        QVector<Target> ts = discover(tmp.path(), fb);
        OpResult pr = applyPatch(tmp.path(), ts[0]);
        QVERIFY2(pr.ok, qPrintable(pr.report));
        QVERIFY(!QFile::exists(exe + ".patch.tmp"));
        QCOMPARE(readFile(exe), buildCopy(unpatchedBuf(), fb[0], true));
    }

    void unpatchRestoresBackupNotCurrentFile()
    {
        // A same-size edit OUTSIDE the five patch sites must not survive an
        // unpatch: the restore must come from the pristine backup, not from a
        // reconstruction of the current (modified) file (validate() only checks
        // the sites, so discover() still reports it Patched).
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        const QString exe = QDir(tmp.path()).filePath("Fake.exe");
        writeFile(exe, unpatchedBuf());

        QVector<Target> ts = discover(tmp.path(), fb);
        QVERIFY2(applyPatch(tmp.path(), ts[0]).ok, "patch failed");

        // Corrupt a non-site byte (sites are at offsets 4, 5, 10; 0 is free).
        QByteArray patched = readFile(exe);
        patched[0] = '\x77';
        writeFile(exe, patched);

        QVector<Target> ts2 = discover(tmp.path(), fb);
        QCOMPARE(int(ts2[0].state), int(TargetState::Patched));

        OpResult u = applyUnpatch(tmp.path(), ts2[0]);
        QVERIFY2(u.ok, qPrintable(u.report));
        // Restored from the backup -> byte 0 is 0x11 again, not the 0x77 edit.
        QCOMPARE(readFile(exe), unpatchedBuf());
        QVERIFY(!QFile::exists(QDir(tmp.path()).filePath("Fake_backup.exe")));
    }

    void unpatchRefusesWrongLengthBackup()
    {
        // A backup with the right unpatched bytes at the sites but the wrong
        // total length (validate() only checks the sites) must be refused, not
        // renamed over the client exe.
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        const QString exe = QDir(tmp.path()).filePath("Fake.exe");
        const QString backup = QDir(tmp.path()).filePath("Fake_backup.exe");
        writeFile(exe, unpatchedBuf());

        QVector<Target> ts = discover(tmp.path(), fb);
        QVERIFY2(applyPatch(tmp.path(), ts[0]).ok, "patch failed");

        // Overwrite the backup with a wrong-length blob whose sites still look
        // unpatched (def.exeLength is 16; this is 17 bytes).
        QByteArray bad = unpatchedBuf();
        bad.append('\x00');
        writeFile(backup, bad);

        QVector<Target> ts2 = discover(tmp.path(), fb);
        OpResult u = applyUnpatch(tmp.path(), ts2[0]);
        QVERIFY(!u.ok);
        QVERIFY(u.report.contains("refusing to restore"));
        // The patched exe is left intact (not clobbered by the bad backup).
        QVERIFY(QFile::exists(exe));
    }
};

QTEST_GUILESS_MAIN(TestFileOps)
#include "test_fileops.moc"
