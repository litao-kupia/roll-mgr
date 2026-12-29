#ifndef ROLLMGR_IMPORTDIALOG_H
#define ROLLMGR_IMPORTDIALOG_H

#include "importer.h"
#include "sheetdata.h"
#include "spreadsheetreader.h"

#include <QDialog>
#include <QList>
#include <QVector>

class AppContext;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QStandardItemModel;
class QTabWidget;
class QTableView;

// Preview an export file, map its columns and import the check-ins.
class ImportDialog : public QDialog
{
    Q_OBJECT
public:
    ImportDialog(AppContext *ctx, const QString &path, QWidget *parent = 0);

    bool loadOk() const { return m_loaded; }
    QString loadError() const { return m_loadError; }
    // after a successful import
    QDate firstDate() const { return m_first; }
    QDate lastDate() const { return m_last; }

public slots:
    void accept();

private slots:
    void reloadFile();
    void sheetChanged();
    void autoDetect();
    void mappingChanged();
    void showIssues();

private:
    void fillMappingCombos();
    QVector<int> currentMapping() const;
    void rememberMapping();
    void updatePreview();

    AppContext *m_ctx;
    QString m_path;
    bool m_loaded;
    QString m_loadError;
    SpreadsheetReader::Format m_format;
    QList<SheetData> m_sheets;
    ImportResultSet m_result;
    QDate m_first;
    QDate m_last;
    bool m_updating;

    QLabel *m_fileLabel;
    QComboBox *m_sheet;
    QSpinBox *m_headerRow;
    QComboBox *m_encoding;
    QLabel *m_encodingLabel;
    QVector<QComboBox *> m_combos;
    QLineEdit *m_formats;
    QCheckBox *m_remember;
    QCheckBox *m_addPeople;
    QLabel *m_summary;
    QPushButton *m_issuesBtn;
    QTabWidget *m_tabs;
    QTableView *m_parsedView;
    QTableView *m_rawView;
    QStandardItemModel *m_parsed;
    QStandardItemModel *m_raw;
    QPushButton *m_importBtn;
};

#endif
