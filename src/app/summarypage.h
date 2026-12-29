#ifndef ROLLMGR_SUMMARYPAGE_H
#define ROLLMGR_SUMMARYPAGE_H

#include "attendance.h"

#include <QWidget>

class AppContext;
class GridFilter;
class GridModel;
class PeriodSelector;
class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QModelIndex;
class QStackedWidget;
class QTableView;

// Statistics per person for a day / week / month / custom period.
class SummaryPage : public QWidget
{
    Q_OBJECT
public:
    explicit SummaryPage(AppContext *ctx, QWidget *parent = 0);

    PeriodSelector *period() const { return m_period; }
    QString department() const;

signals:
    void exportRequested();

public slots:
    void reload();

private slots:
    void applyFilter();
    void switchView(int id);
    void detailActivated(const QModelIndex &index);

private:
    AppContext *m_ctx;
    PeriodSelector *m_period;
    QComboBox *m_dept;
    QLineEdit *m_search;
    QButtonGroup *m_viewGroup;
    QLabel *m_info;
    QStackedWidget *m_stack;
    QTableView *m_summaryView;
    QTableView *m_detailView;
    GridModel *m_summary;
    GridModel *m_detail;
    GridFilter *m_summaryFilter;
    GridFilter *m_detailFilter;
    PeriodReport m_report;
};

#endif
