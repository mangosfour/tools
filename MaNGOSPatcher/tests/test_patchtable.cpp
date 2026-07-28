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
        QCOMPARE(b.sites.size(), 4);
    }

    void x64Def()
    {
        const BuildDef &b = knownBuilds()[1];
        QCOMPARE(b.fileName, QString("Wow-64.exe"));
        QCOMPARE(b.exeLength, qint64(20915760));
        QCOMPARE(b.sites.size(), 6);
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

    // With hand-computed offsets across six sites per build, two entries silently
    // overlapping is the realistic authoring error: applying one would corrupt the
    // other's unpatched-byte check and leave the exe in a state the tool cannot undo.
    void sitesDoNotOverlap()
    {
        for (const BuildDef &b : knownBuilds())
        {
            for (int i = 0; i < b.sites.size(); ++i)
            {
                for (int j = i + 1; j < b.sites.size(); ++j)
                {
                    const PatchSite &a = b.sites[i];
                    const PatchSite &c = b.sites[j];
                    const bool disjoint = a.offset + a.unpatched.size() <= c.offset
                                          || c.offset + c.unpatched.size() <= a.offset;
                    QVERIFY2(disjoint, qPrintable(QString("%1: sites at 0x%2 and 0x%3 overlap")
                                                      .arg(b.fileName)
                                                      .arg(a.offset, 0, 16)
                                                      .arg(c.offset, 0, 16)));
                }
            }
        }
    }
};

QTEST_APPLESS_MAIN(TestPatchTable)
#include "test_patchtable.moc"
