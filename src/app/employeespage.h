#ifndef ROLLMGR_EMPLOYEESPAGE_H
#define ROLLMGR_EMPLOYEESPAGE_H

#include "types.h"

#include <QDialog>
#include <QWidget>

class AppContext;
class GridFilter;
class GridModel;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QModelIndex;
class QPushButton;
class QTableView;

class EmployeeDialog : public QDialog
{
    Q_OBJECT
public:
    EmployeeDialog(const Employee &e, const QStringList &departments, bool isNew, QWidget *parent = 0);
    Employee employee() const;

private slots:
    void validate();
    void toggleStart(bool on);

private:
    QLineEdit *m_key;
    QLineEdit *m_name;
    QLineEdit *m_title;
    QComboBox *m_dept;
    QCheckBox *m_hasStart;
    QDateEdit *m_start;
    QCheckBox *m_active;
    QLineEdit *m_note;
    QPushButton *m_ok;
    QLabel *m_keyHint;
    QString m_originalKey;
};

// The list of people expected to check in.
class EmployeesPage : public QWidget
{
    Q_OBJECT
public:
    explicit EmployeesPage(AppContext *ctx, QWidget *parent = 0);

public slots:
    void reload();

private slots:
    void applyFilter();
    void addEmployee();
    void editEmployee();
    void deleteEmployees();
    void setActive(bool active);
    void activate() { setActive(true); }
    void deactivate() { setActive(false); }
    void updateButtons();

private:
    QStringList selectedKeys() const;

    AppContext *m_ctx;
    QComboBox *m_dept;
    QLineEdit *m_search;
    QCheckBox *m_showInactive;
    QLabel *m_count;
    QPushButton *m_add;
    QPushButton *m_edit;
    QPushButton *m_activate;
    QPushButton *m_deactivate;
    QPushButton *m_delete;
    QTableView *m_view;
    GridModel *m_model;
    GridFilter *m_filter;
    QVector<Employee> m_employees;
};

#endif
