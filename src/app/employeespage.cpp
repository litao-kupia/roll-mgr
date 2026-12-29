#include "employeespage.h"
#include "appcontext.h"
#include "gridmodel.h"
#include "uiutil.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

// ---------------------------------------------------------------- EmployeeDialog

EmployeeDialog::EmployeeDialog(const Employee &e, const QStringList &departments, bool isNew, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(isNew ? tr("Add person") : tr("Edit person"));
    m_name = new QLineEdit(e.name, this);
    m_key = new QLineEdit(e.key, this);
    m_key->setPlaceholderText(tr("Same as name"));
    m_keyHint = new QLabel(tr("The value of the identity column in the import files. "
                              "Leave empty to identify this person by name."),
                           this);
    m_keyHint->setWordWrap(true);
    m_keyHint->setStyleSheet(QStringLiteral("color: #666666;"));
    m_originalKey = isNew ? QString() : e.key;
    if (e.key == e.name)
        m_key->clear();
    m_title = new QLineEdit(e.title, this);
    m_dept = new QComboBox(this);
    m_dept->setEditable(true);
    m_dept->addItems(departments);
    m_dept->setEditText(e.department);
    m_hasStart = new QCheckBox(tr("Counted from"), this);
    m_start = new QDateEdit(e.startDate.isValid() ? e.startDate : QDate::currentDate(), this);
    m_start->setCalendarPopup(true);
    m_start->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_hasStart->setChecked(e.startDate.isValid());
    m_start->setEnabled(e.startDate.isValid());
    m_hasStart->setToolTip(tr("Days before this date are not counted as absences"));
    m_active = new QCheckBox(tr("Active (expected to check in)"), this);
    m_active->setChecked(e.active);
    m_note = new QLineEdit(e.note, this);

    QHBoxLayout *start = new QHBoxLayout;
    start->addWidget(m_hasStart);
    start->addWidget(m_start);
    start->addStretch();

    QFormLayout *form = new QFormLayout;
    form->addRow(tr("Name:"), m_name);
    form->addRow(tr("Identity:"), m_key);
    form->addRow(QString(), m_keyHint);
    form->addRow(tr("Title:"), m_title);
    form->addRow(tr("Department:"), m_dept);
    form->addRow(tr("Start date:"), start);
    form->addRow(QString(), m_active);
    form->addRow(tr("Note:"), m_note);

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = bb->button(QDialogButtonBox::Ok);
    connect(bb, SIGNAL(accepted()), this, SLOT(accept()));
    connect(bb, SIGNAL(rejected()), this, SLOT(reject()));
    connect(m_name, SIGNAL(textChanged(QString)), this, SLOT(validate()));
    connect(m_hasStart, SIGNAL(toggled(bool)), this, SLOT(toggleStart(bool)));

    QVBoxLayout *l = new QVBoxLayout(this);
    l->addLayout(form);
    l->addWidget(bb);
    setMinimumWidth(420);
    validate();
}

void EmployeeDialog::validate()
{
    m_ok->setEnabled(!m_name->text().trimmed().isEmpty());
}

void EmployeeDialog::toggleStart(bool on)
{
    m_start->setEnabled(on);
}

Employee EmployeeDialog::employee() const
{
    Employee e;
    e.name = m_name->text().simplified();
    e.key = m_key->text().simplified();
    if (e.key.isEmpty())
        e.key = m_originalKey.isEmpty() ? e.name : m_originalKey; // renaming keeps matching the import files
    e.title = m_title->text().simplified();
    e.department = m_dept->currentText().simplified();
    e.startDate = m_hasStart->isChecked() ? m_start->date() : QDate();
    e.active = m_active->isChecked();
    e.note = m_note->text().trimmed();
    return e;
}

// ---------------------------------------------------------------- EmployeesPage

namespace {
enum Col { ColName, ColTitle, ColDept, ColKey, ColStart, ColActive, ColNote, NCols };
}

EmployeesPage::EmployeesPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    m_dept = new QComboBox(this);
    m_dept->setMinimumContentsLength(14);
    m_dept->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLength);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search..."));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(200);
    m_showInactive = new QCheckBox(tr("Show inactive"), this);
    m_showInactive->setChecked(true);
    m_count = new QLabel(this);

    m_add = new QPushButton(tr("Add..."), this);
    m_edit = new QPushButton(tr("Edit..."), this);
    m_activate = new QPushButton(tr("Set active"), this);
    m_deactivate = new QPushButton(tr("Set inactive"), this);
    m_deactivate->setToolTip(tr("Inactive people are not expected to check in (e.g. left the company)"));
    m_delete = new QPushButton(tr("Delete..."), this);

    m_model = new GridModel(this);
    m_model->setHeaders(QStringList() << tr("Name") << tr("Title") << tr("Department") << tr("Identity")
                                      << tr("Counted from") << tr("Active") << tr("Note"));
    m_model->setAlignment(ColActive, Qt::AlignCenter);
    m_filter = new GridFilter(this);
    m_filter->setSourceModel(m_model);
    m_view = UiUtil::makeTable(this);
    m_view->setModel(m_filter);
    m_view->sortByColumn(ColName, Qt::AscendingOrder);
    QHeaderView *h = m_view->horizontalHeader();
    h->resizeSection(ColName, 160);
    h->resizeSection(ColTitle, 150);
    h->resizeSection(ColDept, 150);
    h->resizeSection(ColKey, 130);
    h->resizeSection(ColStart, 110);
    h->resizeSection(ColActive, 70);

    QHBoxLayout *filters = new QHBoxLayout;
    filters->addWidget(new QLabel(tr("Department:"), this));
    filters->addWidget(m_dept);
    filters->addWidget(m_search, 1);
    filters->addWidget(m_showInactive);
    filters->addStretch();
    filters->addWidget(m_count);

    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addWidget(m_add);
    buttons->addWidget(m_edit);
    buttons->addWidget(m_activate);
    buttons->addWidget(m_deactivate);
    buttons->addStretch();
    buttons->addWidget(m_delete);

    QLabel *hint = new QLabel(tr("People are added automatically when their check-ins are imported. "
                                 "Active people are expected to check in on every working day."),
                              this);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color: #666666;"));

    QVBoxLayout *l = new QVBoxLayout(this);
    l->addLayout(filters);
    l->addWidget(m_view, 1);
    l->addLayout(buttons);
    l->addWidget(hint);

    connect(m_dept, SIGNAL(currentIndexChanged(int)), this, SLOT(applyFilter()));
    connect(m_search, SIGNAL(textChanged(QString)), this, SLOT(applyFilter()));
    connect(m_showInactive, SIGNAL(toggled(bool)), this, SLOT(reload()));
    connect(m_add, SIGNAL(clicked()), this, SLOT(addEmployee()));
    connect(m_edit, SIGNAL(clicked()), this, SLOT(editEmployee()));
    connect(m_activate, SIGNAL(clicked()), this, SLOT(activate()));
    connect(m_deactivate, SIGNAL(clicked()), this, SLOT(deactivate()));
    connect(m_delete, SIGNAL(clicked()), this, SLOT(deleteEmployees()));
    connect(m_view, SIGNAL(activated(QModelIndex)), this, SLOT(editEmployee()));
    connect(m_view->selectionModel(), SIGNAL(selectionChanged(QItemSelection, QItemSelection)), this,
            SLOT(updateButtons()));
    connect(ctx, SIGNAL(dataChanged()), this, SLOT(reload()));
    reload();
}

void EmployeesPage::reload()
{
    UiUtil::fillDepartments(m_dept, m_ctx->db()->departments());
    m_employees = m_ctx->db()->employees();
    QVector<GridModel::Row> rows;
    int active = 0;
    for (int i = 0; i < m_employees.size(); ++i) {
        const Employee &e = m_employees.at(i);
        if (e.active)
            ++active;
        if (!e.active && !m_showInactive->isChecked())
            continue;
        GridModel::Row r;
        r.cells << e.name << e.title << e.department << (e.key == e.name ? QString() : e.key)
                << (e.startDate.isValid() ? e.startDate.toString(QStringLiteral("yyyy-MM-dd")) : QString())
                << (e.active ? tr("Yes") : tr("No")) << e.note;
        if (!e.active)
            r.rowKind = StatusColors::Repeat;
        r.payload = e.key;
        rows.append(r);
    }
    m_model->setRows(rows);
    m_count->setText(tr("%n person(s)", 0, m_employees.size()) + QStringLiteral(", ") + tr("%n active", 0, active));
    applyFilter();
}

void EmployeesPage::applyFilter()
{
    m_filter->setColumnValue(ColDept, UiUtil::selectedDepartment(m_dept));
    m_filter->setText(m_search->text());
    updateButtons();
}

QStringList EmployeesPage::selectedKeys() const
{
    QStringList keys;
    const QModelIndexList sel = m_view->selectionModel()->selectedRows();
    for (int i = 0; i < sel.size(); ++i)
        keys << sel.at(i).data(GridModel::PayloadRole).toString();
    return keys;
}

void EmployeesPage::updateButtons()
{
    const int n = selectedKeys().size();
    m_edit->setEnabled(n == 1);
    m_activate->setEnabled(n > 0);
    m_deactivate->setEnabled(n > 0);
    m_delete->setEnabled(n > 0);
}

void EmployeesPage::addEmployee()
{
    Employee e;
    e.startDate = QDate::currentDate();
    EmployeeDialog dlg(e, m_ctx->db()->departments(), true, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (!m_ctx->db()->saveEmployee(dlg.employee(), QString()))
        QMessageBox::warning(this, tr("Add person"), m_ctx->db()->lastError());
    m_ctx->notifyDataChanged();
}

void EmployeesPage::editEmployee()
{
    const QStringList keys = selectedKeys();
    if (keys.size() != 1)
        return;
    for (int i = 0; i < m_employees.size(); ++i) {
        if (m_employees.at(i).key != keys.first())
            continue;
        EmployeeDialog dlg(m_employees.at(i), m_ctx->db()->departments(), false, this);
        if (dlg.exec() != QDialog::Accepted)
            return;
        if (!m_ctx->db()->saveEmployee(dlg.employee(), keys.first()))
            QMessageBox::warning(this, tr("Edit person"), m_ctx->db()->lastError());
        m_ctx->notifyDataChanged();
        return;
    }
}

void EmployeesPage::setActive(bool active)
{
    const QStringList keys = selectedKeys();
    for (int i = 0; i < m_employees.size(); ++i) {
        if (!keys.contains(m_employees.at(i).key))
            continue;
        Employee e = m_employees.at(i);
        e.active = active;
        m_ctx->db()->saveEmployee(e, e.key);
    }
    m_ctx->notifyDataChanged();
}

void EmployeesPage::deleteEmployees()
{
    const QStringList keys = selectedKeys();
    if (keys.isEmpty())
        return;
    QMessageBox box(QMessageBox::Question, tr("Delete people"),
                    tr("Delete %n selected person(s) from the employee list?", 0, keys.size()), QMessageBox::NoButton,
                    this);
    box.setInformativeText(tr("You can keep their check-in records (they will still appear in reports as "
                              "\"not in employee list\") or delete them too."));
    QPushButton *keep = box.addButton(tr("Delete, keep check-ins"), QMessageBox::AcceptRole);
    QPushButton *all = box.addButton(tr("Delete with check-ins"), QMessageBox::DestructiveRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(keep);
    box.exec();
    if (box.clickedButton() != keep && box.clickedButton() != all)
        return;
    const bool withRecords = box.clickedButton() == all;
    for (int i = 0; i < keys.size(); ++i)
        m_ctx->db()->deleteEmployee(keys.at(i), withRecords);
    m_ctx->notifyDataChanged();
}
