#ifndef ROLLMGR_ABSENCEDIALOG_H
#define ROLLMGR_ABSENCEDIALOG_H

#include "types.h"

#include <QDialog>

class QComboBox;
class QLineEdit;

// Choose an absence reason (predefined list or custom text) and an optional note.
class AbsenceDialog : public QDialog
{
    Q_OBJECT
public:
    AbsenceDialog(const QStringList &reasonCodes, const QString &who, const QDate &day, QWidget *parent = 0);

    void setAbsence(const Absence &a);
    Absence absence() const;
    bool clearRequested() const { return m_clear; }

private slots:
    void clearAndAccept();

private:
    QComboBox *m_reason;
    QLineEdit *m_note;
    bool m_clear;
};

#endif
