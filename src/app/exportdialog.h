#ifndef ROLLMGR_EXPORTDIALOG_H
#define ROLLMGR_EXPORTDIALOG_H

#include <QDate>
#include <QDialog>

class AppContext;
class PeriodSelector;
class QCheckBox;
class QComboBox;
class QLabel;
class QRadioButton;

// Export period statistics (today / day / week / month / custom) to Excel or CSV.
class ExportDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ExportDialog(AppContext *ctx, QWidget *parent = 0);

    void setPeriod(int periodType, const QDate &anchor, const QDate &from, const QDate &to);
    void setDepartment(const QString &dept);

public slots:
    void accept();

private slots:
    void updateUi();

private:
    QString defaultFileName() const;

    AppContext *m_ctx;
    PeriodSelector *m_period;
    QComboBox *m_dept;
    QRadioButton *m_xlsx;
    QRadioButton *m_csv;
    QCheckBox *m_detail;
    QCheckBox *m_records;
    QComboBox *m_csvTable;
    QCheckBox *m_open;
    QLabel *m_preview;
};

#endif
