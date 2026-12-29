#ifndef ROLLMGR_RECORDSPAGE_H
#define ROLLMGR_RECORDSPAGE_H

#include "types.h"

#include <QWidget>

class AppContext;
class GridFilter;
class GridModel;
class PeriodSelector;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableView;

// Raw check-in records, optionally with the calculated status of each record.
class RecordsPage : public QWidget
{
    Q_OBJECT
public:
    explicit RecordsPage(AppContext *ctx, QWidget *parent = 0);

    void showRange(const QDate &from, const QDate &to);
    QVector<CheckinRow> visibleRecords() const;
    bool statusShown() const;

public slots:
    void reload();

private slots:
    void applyFilter();
    void updateColumns();
    void deleteSelected();
    void contextMenu(const QPoint &pos);
    void updateButtons();

private:
    AppContext *m_ctx;
    PeriodSelector *m_period;
    QComboBox *m_dept;
    QLineEdit *m_search;
    QCheckBox *m_showStatus;
    QLabel *m_count;
    QPushButton *m_delete;
    QTableView *m_view;
    GridModel *m_model;
    GridFilter *m_filter;
    QVector<CheckinRow> m_rows;
};

#endif
