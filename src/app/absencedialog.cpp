#include "absencedialog.h"
#include "reasons.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

AbsenceDialog::AbsenceDialog(const QStringList &reasonCodes, const QString &who, const QDate &day, QWidget *parent)
    : QDialog(parent), m_clear(false)
{
    setWindowTitle(tr("Absence reason"));
    QLabel *head = new QLabel(this);
    head->setTextFormat(Qt::RichText);
    head->setText(QStringLiteral("<b>%1</b><br>%2").arg(who.toHtmlEscaped(), QLocale().toString(day, QLocale::LongFormat)));

    m_reason = new QComboBox(this);
    m_reason->setEditable(true);
    m_reason->setInsertPolicy(QComboBox::NoInsert);
    for (int i = 0; i < reasonCodes.size(); ++i)
        m_reason->addItem(Reasons::display(reasonCodes.at(i)), reasonCodes.at(i));
    m_reason->setToolTip(tr("Pick a reason from the list or type your own"));
    m_reason->setMinimumWidth(240);

    m_note = new QLineEdit(this);
    m_note->setPlaceholderText(tr("Optional note"));

    QFormLayout *form = new QFormLayout;
    form->addRow(tr("Reason:"), m_reason);
    form->addRow(tr("Note:"), m_note);

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton *clear = bb->addButton(tr("Clear reason"), QDialogButtonBox::ResetRole);
    connect(bb, SIGNAL(accepted()), this, SLOT(accept()));
    connect(bb, SIGNAL(rejected()), this, SLOT(reject()));
    connect(clear, SIGNAL(clicked()), this, SLOT(clearAndAccept()));

    QVBoxLayout *l = new QVBoxLayout(this);
    l->addWidget(head);
    l->addSpacing(6);
    l->addLayout(form);
    l->addWidget(bb);
}

void AbsenceDialog::setAbsence(const Absence &a)
{
    if (!a.reason.isEmpty()) {
        const int idx = m_reason->findData(a.reason);
        if (idx >= 0)
            m_reason->setCurrentIndex(idx);
        else
            m_reason->setEditText(Reasons::display(a.reason));
    }
    m_note->setText(a.note);
}

Absence AbsenceDialog::absence() const
{
    Absence a;
    const QString text = m_reason->currentText().trimmed();
    const int idx = m_reason->findText(text);
    a.reason = idx >= 0 ? m_reason->itemData(idx).toString() : Reasons::codeForText(text);
    a.note = m_note->text().trimmed();
    return a;
}

void AbsenceDialog::clearAndAccept()
{
    m_clear = true;
    accept();
}
