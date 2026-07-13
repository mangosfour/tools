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
};

QTEST_GUILESS_MAIN(TestFileOps)
#include "test_fileops.moc"
