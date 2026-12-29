#ifndef ROLLMGR_ATTENDANCEPAGE_H
#define ROLLMGR_ATTENDANCEPAGE_H

#include "attendance.h"

#include <QWidget>

class AppContext;
class GridFilter;
class GridModel;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QModelIndex;
class QPushButton;
class QTableView;

// Who checked in on one day: Normal / Late / Absent, with absence reasons.
class AttendancePage : public QWidget
{
    Q_OBJECT
public:
    explicit AttendancePage(AppContext *ctx, QWidget *parent = 0);
    QDate date() const;
    void setDate(const QDate &d);

public slots:
    void reload();

private slots:
    void applyFilter();
    void prevDay();
    void nextDay();
    void today();
    void setReason();
    void clearReason();
    void activated(const QModelIndex &index);
    void updateButtons();

private:
    QStringList selectedAbsentKeys() const;

    AppContext *m_ctx;
    QDateEdit *m_date;
    QLabel *m_dayInfo;
    QLabel *m_chipExpected;
    QLabel *m_chipNormal;
    QLabel *m_chipLate;
    QLabel *m_chipAbsent;
    QLabel *m_chipExcused;
    QLabel *m_chipPending;
    QComboBox *m_dept;
    QComboBox *m_statusFilter;
    QLineEdit *m_search;
    QPushButton *m_setReason;
    QPushButton *m_clearReason;
    QTableView *m_view;
    GridModel *m_model;
    GridFilter *m_filter;
    PeriodReport m_report;
};

#endif
