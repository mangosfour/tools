#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include <QPushButton>
#include "MainWindow.h"
#include "testhelpers.h"

using namespace patcher;
using namespace patcher::test;

class TestMainWindow : public QObject
{
    Q_OBJECT
private slots:
    void showsPatchWhenUnpatched()
    {
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds(); // must outlive the window
        writeFile(QDir(tmp.path()).filePath("Fake.exe"), unpatchedBuf());

        MainWindow w(tmp.path(), fb);
        QPushButton *btn = w.findChild<QPushButton *>();
        QVERIFY(btn != nullptr);
        QCOMPARE(btn->text(), QString("Patch"));
        QVERIFY(btn->isEnabled());
    }

    void clickPatchesAndFlipsToUnpatch()
    {
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        writeFile(QDir(tmp.path()).filePath("Fake.exe"), unpatchedBuf());

        MainWindow w(tmp.path(), fb);
        QPushButton *btn = w.findChild<QPushButton *>();
        QCOMPARE(btn->text(), QString("Patch"));

        QTest::mouseClick(btn, Qt::LeftButton);

        QVERIFY(QFile::exists(QDir(tmp.path()).filePath("Fake_backup.exe")));
        QCOMPARE(btn->text(), QString("Unpatch"));
    }
};

QTEST_MAIN(TestMainWindow)
#include "test_mainwindow.moc"
