#ifndef ROLLMGR_SETTINGSDIALOG_H
#define ROLLMGR_SETTINGSDIALOG_H

#include <QDialog>
#include <QVector>

class AppContext;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QTimeEdit;

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(AppContext *ctx, QWidget *parent = 0);
    bool languageChanged() const { return m_languageChanged; }

public slots:
    void accept();

private slots:
    void updateRuleHint();
    void addHoliday();
    void removeHoliday();
    void addReason();
    void renameReason();
    void removeReason();
    void moveReasonUp();
    void moveReasonDown();
    void restoreReasons();
    void restoreImportDefaults();
    void openDataFolder();

private:
    QWidget *createRulesPage();
    QWidget *createHolidaysPage();
    QWidget *createReasonsPage();
    QWidget *createImportPage();
    QWidget *createGeneralPage();
    void loadImportProfile(bool defaults);
    void addReasonItem(const QString &code);

    AppContext *m_ctx;
    bool m_languageChanged;
    QTabWidget *m_tabs;
    // rules
    QTimeEdit *m_threshold;
    QSpinBox *m_grace;
    QVector<QCheckBox *> m_days;
    QLabel *m_ruleHint;
    // holidays
    QTableWidget *m_holidays;
    // reasons
    QListWidget *m_reasons;
    // import
    QLineEdit *m_identity;
    QTableWidget *m_aliases;
    QPlainTextEdit *m_formats;
    QComboBox *m_encoding;
    QCheckBox *m_autoAdd;
    // general
    QComboBox *m_language;
};

#endif
