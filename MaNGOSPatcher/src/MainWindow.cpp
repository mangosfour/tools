#include "MainWindow.h"

#include <QCoreApplication>
#include <QFont>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>

namespace patcher {

MainWindow::MainWindow(QWidget *parent)
    : MainWindow(QCoreApplication::applicationDirPath(), knownBuilds(), parent)
{
}

MainWindow::MainWindow(const QString &dir, const QVector<BuildDef> &builds, QWidget *parent)
    : QMainWindow(parent), m_dir(dir), m_builds(&builds)
{
    buildUi();
    refresh();
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *outer = new QVBoxLayout(central);

    auto *group = new QGroupBox(tr("Log"), central);
    auto *groupLayout = new QVBoxLayout(group);
    m_log = new QPlainTextEdit(group);
    m_log->setReadOnly(true);
    m_log->setFont(QFont("Consolas", 9));
    groupLayout->addWidget(m_log);
    outer->addWidget(group);

    auto *row = new QHBoxLayout();
    row->addWidget(new QLabel(tr("Status:"), central));
    m_statusValue = new QLabel(tr("Loading..."), central);
    row->addWidget(m_statusValue);
    row->addStretch();
    m_button = new QPushButton(tr("Patch"), central);
    m_button->setEnabled(false);
    m_button->setMinimumWidth(90);
    connect(m_button, &QPushButton::clicked, this, &MainWindow::onActionClicked);
    row->addWidget(m_button);
    outer->addLayout(row);

    setCentralWidget(central);
    setWindowTitle(tr("MaNGOS 5.4.8 Patcher"));
    resize(420, 260);
}

void MainWindow::log(const QString &line)
{
    m_log->appendPlainText(line);
}

void MainWindow::refresh()
{
    m_log->clear();
    const QVector<Target> targets = discover(m_dir, *m_builds);

    if (targets.isEmpty())
    {
        log(tr("No Wow.exe / Wow-64.exe found in this folder."));
        log(tr("Place this program in your WoW directory and make sure WoW is closed."));
        m_statusValue->setText(tr("Error"));
        m_statusValue->setStyleSheet("color: red;");
        m_button->setEnabled(false);
        return;
    }

    bool anyUnpatched = false;
    bool anyActionable = false;
    bool allActionablePatched = true;

    for (const Target &t : targets)
    {
        switch (t.state)
        {
            case TargetState::Unpatched:
                log(QString("Loaded %1 - ready to patch").arg(t.fileName));
                anyUnpatched = true;
                anyActionable = true;
                allActionablePatched = false;
                break;
            case TargetState::Patched:
                log(QString("Loaded %1 - already patched").arg(t.fileName));
                anyActionable = true;
                break;
            case TargetState::Mixed:
                log(QString("%1 - partially patched; restore the backup or reinstall").arg(t.fileName));
                log(t.report.trimmed());
                break;
            case TargetState::Mismatch:
                log(QString("%1 - unsupported or modified; skipped").arg(t.fileName));
                if (!t.report.trimmed().isEmpty())
                {
                    log(t.report.trimmed());
                }
                break;
        }
    }

    if (!anyActionable)
    {
        m_statusValue->setText(tr("Mismatch"));
        m_statusValue->setStyleSheet("color: red;");
        m_button->setEnabled(false);
        return;
    }

    m_statusValue->setText(tr("Ready!"));
    m_statusValue->setStyleSheet("color: orange;");
    m_button->setEnabled(true);

    if (anyUnpatched)
    {
        m_button->setText(tr("Patch"));
        log(tr("Ready to patch."));
    }
    else if (allActionablePatched)
    {
        m_button->setText(tr("Unpatch"));
        log(tr("All binaries already patched. Click Unpatch to restore."));
    }
    else
    {
        m_button->setText(tr("Patch"));
    }
}

void MainWindow::onActionClicked()
{
    const bool isPatch = (m_button->text() == tr("Patch"));
    const QVector<Target> targets = discover(m_dir, *m_builds);
    bool ok = true;
    bool acted = false;
    QStringList reports;

    for (const Target &t : targets)
    {
        if (isPatch && t.state == TargetState::Unpatched)
        {
            OpResult r = applyPatch(m_dir, t);
            reports << r.report.trimmed();
            ok = ok && r.ok;
            acted = true;
        }
        else if (!isPatch && t.state == TargetState::Patched)
        {
            OpResult r = applyUnpatch(m_dir, t);
            reports << r.report.trimmed();
            ok = ok && r.ok;
            acted = true;
        }
    }

    // Re-scan first (the files changed), THEN append the operation outcome and
    // set the final status, so a failure message (e.g. a locked exe because WoW
    // is running) and the Error state survive the refresh instead of being
    // wiped by it.
    refresh();
    for (const QString &r : reports)
    {
        if (!r.isEmpty())
        {
            log(r);
        }
    }
    if (acted)
    {
        m_statusValue->setText(ok ? tr("Success!") : tr("Error!"));
        m_statusValue->setStyleSheet(ok ? "color: green;" : "color: red;");
    }
}

} // namespace patcher
