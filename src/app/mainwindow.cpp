#include "mainwindow.h"
#include "appcontext.h"
#include "attendancepage.h"
#include "employeespage.h"
#include "exportdialog.h"
#include "importdialog.h"
#include "periodselector.h"
#include "recordspage.h"
#include "reportbuilder.h"
#include "settingsdialog.h"
#include "spreadsheetreader.h"
#include "summarypage.h"
#include "version.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QProcess>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QToolBar>
#include <QUrl>

MainWindow::MainWindow(AppContext *ctx, QWidget *parent) : QMainWindow(parent), m_ctx(ctx)
{
    setWindowTitle(tr("Roll Manager - Check-in Management"));
    setAcceptDrops(true);

    m_records = new RecordsPage(ctx, this);
    m_attendance = new AttendancePage(ctx, this);
    m_summary = new SummaryPage(ctx, this);
    m_employees = new EmployeesPage(ctx, this);

    m_tabs = new QTabWidget(this);
    m_tabs->setDocumentMode(true);
    m_tabs->addTab(m_attendance, tr("Daily Attendance"));
    m_tabs->addTab(m_summary, tr("Period Summary"));
    m_tabs->addTab(m_records, tr("Check-in Records"));
    m_tabs->addTab(m_employees, tr("Employees"));
    m_tabs->setTabToolTip(0, tr("Who checked in on a given day, who was late or absent"));
    m_tabs->setTabToolTip(1, tr("Statistics per person for a day, week, month or custom period"));
    m_tabs->setTabToolTip(2, tr("All imported check-in records, with or without calculated status"));
    m_tabs->setTabToolTip(3, tr("People expected to check in"));
    setCentralWidget(m_tabs);

    m_status = new QLabel(this);
    statusBar()->addPermanentWidget(m_status);

    createActions();
    connect(m_summary, SIGNAL(exportRequested()), this, SLOT(exportReport()));
    connect(ctx, SIGNAL(dataChanged()), this, SLOT(updateStatus()));
    updateStatus();

    const QByteArray geo = ctx->settings()->value(QStringLiteral("ui/geometry")).toByteArray();
    if (!geo.isEmpty())
        restoreGeometry(geo);
    else
        resize(1180, 760);
    m_tabs->setCurrentIndex(ctx->settings()->value(QStringLiteral("ui/tab"), 0).toInt());
}

void MainWindow::createActions()
{
    QStyle *st = style();
    QAction *importAct = new QAction(st->standardIcon(QStyle::SP_DialogOpenButton), tr("&Import Check-ins..."), this);
    importAct->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_I));
    importAct->setStatusTip(tr("Load an Excel or CSV file exported by the camera check-in system"));
    importAct->setIconText(tr("Import"));
    connect(importAct, SIGNAL(triggered()), this, SLOT(importCheckins()));

    QAction *exportAct = new QAction(st->standardIcon(QStyle::SP_DialogSaveButton), tr("&Export Report..."), this);
    exportAct->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_E));
    exportAct->setStatusTip(tr("Export daily, weekly or monthly attendance statistics to Excel"));
    exportAct->setIconText(tr("Export Report"));
    connect(exportAct, SIGNAL(triggered()), this, SLOT(exportReport()));

    QAction *exportRecAct = new QAction(tr("Export &Check-in Records..."), this);
    exportRecAct->setStatusTip(tr("Export the records shown in the Check-in Records view"));
    connect(exportRecAct, SIGNAL(triggered()), this, SLOT(exportRecords()));

    QAction *backupAct = new QAction(tr("&Back Up Database..."), this);
    connect(backupAct, SIGNAL(triggered()), this, SLOT(backupDatabase()));
    QAction *folderAct = new QAction(tr("Open &Data Folder"), this);
    connect(folderAct, SIGNAL(triggered()), this, SLOT(openDataFolder()));
    QAction *deleteAllAct = new QAction(tr("Delete &All Check-ins..."), this);
    connect(deleteAllAct, SIGNAL(triggered()), this, SLOT(deleteAllCheckins()));

    QAction *quitAct = new QAction(tr("E&xit"), this);
    quitAct->setShortcut(QKeySequence::Quit);
    connect(quitAct, SIGNAL(triggered()), this, SLOT(close()));

    QAction *settingsAct = new QAction(st->standardIcon(QStyle::SP_FileDialogDetailedView), tr("&Settings..."), this);
    settingsAct->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_Comma));
    settingsAct->setStatusTip(tr("Check-in time, working days, holidays, absence reasons, import columns, language"));
    settingsAct->setIconText(tr("Settings"));
    connect(settingsAct, SIGNAL(triggered()), this, SLOT(showSettings()));

    QAction *refreshAct = new QAction(st->standardIcon(QStyle::SP_BrowserReload), tr("&Refresh"), this);
    refreshAct->setShortcut(QKeySequence::Refresh);
    connect(refreshAct, SIGNAL(triggered()), m_ctx, SIGNAL(dataChanged()));

    QAction *aboutAct = new QAction(tr("&About Roll Manager"), this);
    connect(aboutAct, SIGNAL(triggered()), this, SLOT(about()));
    QAction *aboutQtAct = new QAction(tr("About &Qt"), this);
    connect(aboutQtAct, SIGNAL(triggered()), qApp, SLOT(aboutQt()));

    QMenu *file = menuBar()->addMenu(tr("&File"));
    file->addAction(importAct);
    file->addSeparator();
    file->addAction(exportAct);
    file->addAction(exportRecAct);
    file->addSeparator();
    file->addAction(backupAct);
    file->addAction(folderAct);
    file->addSeparator();
    file->addAction(quitAct);

    QMenu *view = menuBar()->addMenu(tr("&View"));
    for (int i = 0; i < m_tabs->count(); ++i) {
        QAction *a = view->addAction(m_tabs->tabText(i));
        a->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_1 + i));
        a->setData(i);
        connect(a, &QAction::triggered, this, [this, i]() { m_tabs->setCurrentIndex(i); });
    }
    view->addSeparator();
    view->addAction(refreshAct);

    QMenu *tools = menuBar()->addMenu(tr("&Tools"));
    tools->addAction(settingsAct);
    tools->addSeparator();
    tools->addAction(deleteAllAct);

    QMenu *help = menuBar()->addMenu(tr("&Help"));
    help->addAction(aboutAct);
    help->addAction(aboutQtAct);

    QToolBar *tb = addToolBar(tr("Main toolbar"));
    tb->setObjectName(QStringLiteral("mainToolbar"));
    tb->setMovable(false);
    tb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    tb->addAction(importAct);
    tb->addAction(exportAct);
    tb->addSeparator();
    tb->addAction(refreshAct);
    tb->addAction(settingsAct);
}

void MainWindow::updateStatus()
{
    const int n = m_ctx->db()->checkinCount();
    QDate first, last;
    QString text = tr("%n check-in(s) in the database", 0, n);
    if (m_ctx->db()->dateRange(&first, &last))
        text += QStringLiteral(" (") + first.toString(QStringLiteral("yyyy-MM-dd")) + QStringLiteral(" - ")
                + last.toString(QStringLiteral("yyyy-MM-dd")) + QLatin1Char(')');
    m_status->setText(text);
    m_status->setToolTip(QDir::toNativeSeparators(m_ctx->db()->path()));
}

void MainWindow::importCheckins()
{
    QString dir = m_ctx->settings()->lastDirectory(QStringLiteral("import"));
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString path = QFileDialog::getOpenFileName(this, tr("Import check-ins"), dir, SpreadsheetReader::fileFilter());
    if (path.isEmpty())
        return;
    m_ctx->settings()->setLastDirectory(QStringLiteral("import"), QFileInfo(path).absolutePath());
    importFile(path);
}

void MainWindow::importFile(const QString &path)
{
    ImportDialog dlg(m_ctx, path, this);
    if (!dlg.loadOk()) {
        QMessageBox::warning(this, tr("Import check-ins"),
                             tr("The file could not be read:\n%1").arg(dlg.loadError()));
        return;
    }
    if (dlg.exec() == QDialog::Accepted && dlg.firstDate().isValid()) {
        m_records->showRange(dlg.firstDate(), dlg.lastDate());
        m_summary->period()->setRange(dlg.firstDate(), dlg.lastDate());
        m_attendance->setDate(dlg.lastDate());
        m_tabs->setCurrentWidget(m_summary);
        statusBar()->showMessage(tr("Imported %1").arg(QFileInfo(path).fileName()), 8000);
    }
}

void MainWindow::exportReport()
{
    ExportDialog dlg(m_ctx, this);
    PeriodSelector *p = m_summary->period();
    dlg.setPeriod(p->type(), p->anchor(), p->from(), p->to());
    dlg.setDepartment(m_summary->department());
    dlg.exec();
}

void MainWindow::exportRecords()
{
    const QVector<CheckinRow> rows = m_records->visibleRecords();
    if (rows.isEmpty()) {
        QMessageBox::information(this, tr("Export check-in records"),
                                 tr("There are no records to export. Choose a period in the Check-in Records view first."));
        m_tabs->setCurrentWidget(m_records);
        return;
    }
    QString dir = m_ctx->settings()->lastDirectory(QStringLiteral("export"));
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString selected;
    QString path = QFileDialog::getSaveFileName(this, tr("Export check-in records"),
                                                QDir(dir).filePath(tr("checkins") + QStringLiteral(".xlsx")),
                                                tr("Excel workbook (*.xlsx)") + QStringLiteral(";;") + tr("CSV file (*.csv)"),
                                                &selected);
    if (path.isEmpty())
        return;
    const bool csv = path.endsWith(QLatin1String(".csv"), Qt::CaseInsensitive) || selected.contains(QLatin1String("*.csv"));
    if (csv && !path.endsWith(QLatin1String(".csv"), Qt::CaseInsensitive))
        path += QStringLiteral(".csv");
    if (!csv && !path.endsWith(QLatin1String(".xlsx"), Qt::CaseInsensitive))
        path += QStringLiteral(".xlsx");
    m_ctx->settings()->setLastDirectory(QStringLiteral("export"), QFileInfo(path).absolutePath());
    QString error;
    const bool ok = csv ? ReportBuilder::writeRecordsCsv(path, rows, m_ctx->rules(), m_records->statusShown(), &error)
                        : ReportBuilder::writeRecordsXlsx(path, rows, m_ctx->rules(), m_records->statusShown(), &error);
    if (!ok)
        QMessageBox::critical(this, tr("Export failed"), error);
    else
        statusBar()->showMessage(tr("Saved %1").arg(QDir::toNativeSeparators(path)), 8000);
}

void MainWindow::backupDatabase()
{
    const QString name = QStringLiteral("roll-mgr-backup-") + QDate::currentDate().toString(QStringLiteral("yyyyMMdd"))
            + QStringLiteral(".db");
    const QString path = QFileDialog::getSaveFileName(
            this, tr("Back up database"),
            QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(name),
            tr("Database (*.db)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!m_ctx->db()->backupTo(path, &error))
        QMessageBox::critical(this, tr("Back up database"), error);
    else
        statusBar()->showMessage(tr("Database saved to %1").arg(QDir::toNativeSeparators(path)), 8000);
}

void MainWindow::openDataFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_ctx->dataDir()));
}

void MainWindow::deleteAllCheckins()
{
    const int n = m_ctx->db()->checkinCount();
    if (n == 0)
        return;
    if (QMessageBox::warning(this, tr("Delete all check-ins"),
                             tr("Delete all %n check-in record(s)? Employees, holidays and absence reasons are kept.\n"
                                "Consider backing up the database first.",
                                0, n),
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    m_ctx->db()->deleteAllCheckins();
    m_ctx->notifyDataChanged();
}

void MainWindow::showSettings()
{
    SettingsDialog dlg(m_ctx, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (dlg.languageChanged()) {
        if (QMessageBox::question(this, tr("Language"), tr("The language will change after a restart. Restart now?"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes) {
            close();
            QProcess::startDetached(QCoreApplication::applicationFilePath(), QStringList());
            qApp->quit();
        }
    }
}

void MainWindow::about()
{
    QMessageBox::about(this, tr("About Roll Manager"),
                       tr("<h3>Roll Manager %1</h3>"
                          "<p>Check-in management for camera-based check-in systems: import exported check-ins, "
                          "see who was on time, late or absent, and export daily, weekly and monthly statistics.</p>"
                          "<p>Data folder: %2</p>")
                               .arg(QStringLiteral(ROLLMGR_VERSION), QDir::toNativeSeparators(m_ctx->dataDir()).toHtmlEscaped()));
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    m_ctx->settings()->setValue(QStringLiteral("ui/geometry"), saveGeometry());
    m_ctx->settings()->setValue(QStringLiteral("ui/tab"), m_tabs->currentIndex());
    m_ctx->settings()->sync();
    e->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls() && e->mimeData()->urls().size() == 1 && e->mimeData()->urls().first().isLocalFile())
        e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *e)
{
    const QString path = e->mimeData()->urls().first().toLocalFile();
    e->acceptProposedAction();
    importFile(path);
}
