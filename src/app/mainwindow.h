#ifndef ROLLMGR_MAINWINDOW_H
#define ROLLMGR_MAINWINDOW_H

#include <QMainWindow>

class AppContext;
class AttendancePage;
class EmployeesPage;
class QLabel;
class QTabWidget;
class RecordsPage;
class SummaryPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(AppContext *ctx, QWidget *parent = 0);

    void importFile(const QString &path);

protected:
    void closeEvent(QCloseEvent *e);
    void dragEnterEvent(QDragEnterEvent *e);
    void dropEvent(QDropEvent *e);

private slots:
    void importCheckins();
    void exportReport();
    void exportRecords();
    void backupDatabase();
    void openDataFolder();
    void deleteAllCheckins();
    void showSettings();
    void about();
    void updateStatus();

private:
    void createActions();

    AppContext *m_ctx;
    QTabWidget *m_tabs;
    RecordsPage *m_records;
    AttendancePage *m_attendance;
    SummaryPage *m_summary;
    EmployeesPage *m_employees;
    QLabel *m_status;
};

#endif
