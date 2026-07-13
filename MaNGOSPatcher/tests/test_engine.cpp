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

    void validateUnpatched()
    {
        QVector<BuildDef> fb = fakeBuilds();
        ValidateResult r = validate(unpatchedBuf(), fb[0]);
        QCOMPARE(int(r.state), int(TargetState::Unpatched));
        QVERIFY(r.report.isEmpty());
    }

    void validatePatched()
    {
        QVector<BuildDef> fb = fakeBuilds();
        QByteArray p = unpatchedBuf();
        p[4] = '\x90'; p[5] = '\x90'; p[10] = '\x00';
        ValidateResult r = validate(p, fb[0]);
        QCOMPARE(int(r.state), int(TargetState::Patched));
    }

    void validateMixed()
    {
        QVector<BuildDef> fb = fakeBuilds();
        QByteArray m = unpatchedBuf();
        m[4] = '\x90'; m[5] = '\x90'; // site0 patched, site1 still unpatched
        ValidateResult r = validate(m, fb[0]);
        QCOMPARE(int(r.state), int(TargetState::Mixed));
    }

    void validateMismatch()
    {
        QVector<BuildDef> fb = fakeBuilds();
        QByteArray bad = unpatchedBuf();
        bad[4] = '\x77'; // neither unpatched nor patched
        ValidateResult r = validate(bad, fb[0]);
        QCOMPARE(int(r.state), int(TargetState::Mismatch));
        QVERIFY(r.report.contains("offset"));
    }
};

QTEST_APPLESS_MAIN(TestEngine)
#include "test_engine.moc"
