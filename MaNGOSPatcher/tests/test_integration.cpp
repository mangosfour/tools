#include <QtTest>
#include <QFileInfo>
#include <QFile>
#include "PatchEngine.h"

using namespace patcher;

static const QString kClientDir =
    "E:/Mangos/Clients/MoP_Four/WoW-5.4.8-18414-all";

class TestIntegration : public QObject
{
    Q_OBJECT
private slots:
    void realClientRecognisedAndConsistent()
    {
        if (!QFileInfo::exists(kClientDir + "/Wow.exe"))
        {
            QSKIP("real 5.4.8 client not present; skipping integration test");
        }

        QVector<Target> ts = discover(kClientDir);
        QVERIFY(!ts.isEmpty());
        for (const Target &t : ts)
        {
            // A pristine client validates Unpatched; an already-in-place-patched
            // one validates Patched. Either is acceptable; Mismatch is not.
            QVERIFY2(t.def != nullptr, qPrintable(t.fileName + ": unrecognised"));
            QVERIFY2(t.state == TargetState::Unpatched || t.state == TargetState::Patched,
                     qPrintable(t.fileName + ": unexpected state\n" + t.report));
        }
    }

    void patchedCopyMatchesTableBytes()
    {
        const QString exePath = kClientDir + "/Wow.exe";
        if (!QFileInfo::exists(exePath))
        {
            QSKIP("real 5.4.8 client not present; skipping");
        }

        QFile f(exePath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray data = f.readAll();
        f.close();

        const BuildDef *def = identifyBuild(data.size());
        QVERIFY(def != nullptr);

        const QByteArray p = buildCopy(data, *def, true);
        for (const PatchSite &s : def->sites)
        {
            QCOMPARE(p.mid(s.offset, s.patched.size()), s.patched);
        }
    }
};

QTEST_GUILESS_MAIN(TestIntegration)
#include "test_integration.moc"
