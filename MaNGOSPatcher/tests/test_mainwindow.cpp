#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include <QPushButton>
#include <QPlainTextEdit>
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

    void clickKeepsOperationReportInLog()
    {
        // The operation report must survive the post-op refresh() (which clears
        // the log), so a user always sees what happened -- especially a failure
        // message. Proxy: the patch report ("... (backup: ...)") is present in
        // the log after the click; the plain "already patched" refresh line is
        // not enough on its own.
        QTemporaryDir tmp;
        QVector<BuildDef> fb = fakeBuilds();
        writeFile(QDir(tmp.path()).filePath("Fake.exe"), unpatchedBuf());

        MainWindow w(tmp.path(), fb);
        QPushButton *btn = w.findChild<QPushButton *>();
        QTest::mouseClick(btn, Qt::LeftButton);

        QPlainTextEdit *logw = w.findChild<QPlainTextEdit *>();
        QVERIFY(logw != nullptr);
        QVERIFY(logw->toPlainText().contains("backup:"));
    }
};

QTEST_MAIN(TestMainWindow)
#include "test_mainwindow.moc"
