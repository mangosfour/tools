#include <QtTest>
#include "PatchEngine.h"
#include "testhelpers.h"

using namespace patcher;
using namespace patcher::test;

class TestEngine : public QObject
{
    Q_OBJECT
private slots:
    void identifyKnownSize()
    {
        QVector<BuildDef> fb = fakeBuilds();
        const BuildDef *d = identifyBuild(16, fb);
        QVERIFY(d != nullptr);
        QCOMPARE(d->fileName, QString("Fake.exe"));
    }

    void identifyUnknownSize()
    {
        QVector<BuildDef> fb = fakeBuilds();
        QVERIFY(identifyBuild(99, fb) == nullptr);
    }

    void identifyRealSizes()
    {
        QVERIFY(identifyBuild(13154864) != nullptr);
        QVERIFY(identifyBuild(20915760) != nullptr);
    }
};

QTEST_APPLESS_MAIN(TestEngine)
#include "test_engine.moc"
