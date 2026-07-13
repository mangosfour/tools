#include <QtTest>
#include "PatchTable.h"

using namespace patcher;

class TestPatchTable : public QObject
{
    Q_OBJECT
private slots:
    void hasTwoBuilds()
    {
        QCOMPARE(knownBuilds().size(), 2);
    }

    void x86Def()
    {
        const BuildDef &b = knownBuilds()[0];
        QCOMPARE(b.fileName, QString("Wow.exe"));
        QCOMPARE(b.exeLength, qint64(13154864));
        QCOMPARE(b.sites.size(), 5);
    }

    void x64Def()
    {
        const BuildDef &b = knownBuilds()[1];
        QCOMPARE(b.fileName, QString("Wow-64.exe"));
        QCOMPARE(b.exeLength, qint64(20915760));
        QCOMPARE(b.sites.size(), 5);
    }

    void everySiteIsWellFormed()
    {
        for (const BuildDef &b : knownBuilds())
        {
            for (const PatchSite &s : b.sites)
            {
                QVERIFY(s.offset > 0);
                QVERIFY(!s.unpatched.isEmpty());
                QCOMPARE(s.unpatched.size(), s.patched.size());
                QVERIFY(s.unpatched != s.patched);
            }
        }
    }
};

QTEST_APPLESS_MAIN(TestPatchTable)
#include "test_patchtable.moc"
