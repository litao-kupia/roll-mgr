#include "importdialog.h"
#include "appcontext.h"
#include "excelutil.h"
#include "gridmodel.h"
#include "textcodecs.h"
#include "uiutil.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>

namespace {
const int kPreviewRows = 300;
}

ImportDialog::ImportDialog(AppContext *ctx, const QString &path, QWidget *parent)
    : QDialog(parent), m_ctx(ctx), m_path(path), m_loaded(false), m_format(SpreadsheetReader::Unknown),
      m_updating(false)
{
    setWindowTitle(tr("Import check-ins"));
    setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);

    // --- source
    m_fileLabel = new QLabel(this);
    m_fileLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_sheet = new QComboBox(this);
    m_sheet->setMinimumContentsLength(12);
    m_headerRow = new QSpinBox(this);
    m_headerRow->setRange(1, 1000);
    m_headerRow->setValue(1);
    m_headerRow->setToolTip(tr("Row that contains the column names"));
    m_encoding = new QComboBox(this);
    const QStringList encs = TextCodecs::availableEncodings();
    for (int i = 0; i < encs.size(); ++i)
        m_encoding->addItem(i == 0 ? tr("Automatic") : encs.at(i), encs.at(i));
    const int encIdx = m_encoding->findData(ctx->settings()->csvEncoding());
    m_encoding->setCurrentIndex(encIdx >= 0 ? encIdx : 0);
    m_encoding->setToolTip(tr("Character encoding of text (CSV) files"));
    m_encodingLabel = new QLabel(tr("Encoding:"), this);

    QHBoxLayout *src = new QHBoxLayout;
    src->addWidget(new QLabel(tr("Sheet:"), this));
    src->addWidget(m_sheet);
    src->addSpacing(12);
    src->addWidget(new QLabel(tr("Header row:"), this));
    src->addWidget(m_headerRow);
    src->addSpacing(12);
    src->addWidget(m_encodingLabel);
    src->addWidget(m_encoding);
    src->addStretch();

    // --- mapping
    QGroupBox *mapBox = new QGroupBox(tr("Column mapping"), this);
    QGridLayout *grid = new QGridLayout(mapBox);
    m_combos.resize(ImportProfile::FieldCount);
    const ImportProfile::Field order[] = { ImportProfile::Name, ImportProfile::Title, ImportProfile::Department,
                                           ImportProfile::Timestamp, ImportProfile::Date, ImportProfile::Time,
                                           ImportProfile::Identity };
    for (int k = 0; k < ImportProfile::FieldCount; ++k) {
        const ImportProfile::Field f = order[k];
        QComboBox *cb = new QComboBox(mapBox);
        cb->setMinimumContentsLength(16);
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLength);
        m_combos[f] = cb;
        QString label = ImportProfile::fieldLabel(f);
        if (f == ImportProfile::Name || f == ImportProfile::Timestamp)
            label += QStringLiteral(" *");
        QLabel *l = new QLabel(label + QLatin1Char(':'), mapBox);
        const int row = k % 4;
        const int col = (k / 4) * 2;
        grid->addWidget(l, row, col);
        grid->addWidget(cb, row, col + 1);
        connect(cb, SIGNAL(currentIndexChanged(int)), this, SLOT(mappingChanged()));
    }
    m_combos[ImportProfile::Identity]->setToolTip(
            tr("Column that uniquely identifies a person (e.g. employee number). "
               "Without it, people are identified by name."));
    m_combos[ImportProfile::Date]->setToolTip(tr("Only needed when date and time are in separate columns"));
    m_combos[ImportProfile::Time]->setToolTip(tr("Only needed when date and time are in separate columns"));
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    grid->setColumnMinimumWidth(2, 0);

    m_formats = new QLineEdit(ctx->settings()->importProfile().timestampFormats().join(QStringLiteral("; ")), mapBox);
    m_formats->setToolTip(tr("Formats tried in order when a time is stored as text. "
                             "yyyy=year, MM=month, dd=day, HH=hour, mm=minute, ss=second."));
    QPushButton *detect = new QPushButton(tr("Detect again"), mapBox);
    detect->setToolTip(tr("Guess the mapping from the column names"));
    QHBoxLayout *fmtRow = new QHBoxLayout;
    fmtRow->addWidget(new QLabel(tr("Time formats:"), mapBox));
    fmtRow->addWidget(m_formats, 1);
    fmtRow->addWidget(detect);
    grid->addLayout(fmtRow, 4, 0, 1, 4);

    m_remember = new QCheckBox(tr("Remember this mapping for future imports"), this);
    m_remember->setChecked(true);
    m_addPeople = new QCheckBox(tr("Add new people to the employee list"), this);
    m_addPeople->setChecked(ctx->settings()->autoAddEmployees());

    // --- preview
    m_parsed = new QStandardItemModel(this);
    m_raw = new QStandardItemModel(this);
    m_parsedView = UiUtil::makeTable(this);
    m_parsedView->setSortingEnabled(false);
    m_parsedView->setModel(m_parsed);
    m_rawView = UiUtil::makeTable(this);
    m_rawView->setSortingEnabled(false);
    m_rawView->verticalHeader()->setVisible(true);
    m_rawView->setModel(m_raw);
    m_tabs = new QTabWidget(this);
    m_tabs->addTab(m_parsedView, tr("Check-ins to import"));
    m_tabs->addTab(m_rawView, tr("File contents"));

    m_summary = new QLabel(this);
    m_summary->setWordWrap(true);
    m_issuesBtn = new QPushButton(tr("Show problems..."), this);
    QHBoxLayout *sumRow = new QHBoxLayout;
    sumRow->addWidget(m_summary, 1);
    sumRow->addWidget(m_issuesBtn);

    QDialogButtonBox *bb = new QDialogButtonBox(this);
    m_importBtn = bb->addButton(tr("Import"), QDialogButtonBox::AcceptRole);
    bb->addButton(QDialogButtonBox::Cancel);
    connect(bb, SIGNAL(accepted()), this, SLOT(accept()));
    connect(bb, SIGNAL(rejected()), this, SLOT(reject()));

    QVBoxLayout *l = new QVBoxLayout(this);
    l->addWidget(m_fileLabel);
    l->addLayout(src);
    l->addWidget(mapBox);
    QHBoxLayout *opts = new QHBoxLayout;
    opts->addWidget(m_remember);
    opts->addWidget(m_addPeople);
    opts->addStretch();
    l->addLayout(opts);
    l->addWidget(m_tabs, 1);
    l->addLayout(sumRow);
    l->addWidget(bb);
    resize(980, 720);

    connect(m_sheet, SIGNAL(currentIndexChanged(int)), this, SLOT(sheetChanged()));
    connect(m_headerRow, SIGNAL(valueChanged(int)), this, SLOT(sheetChanged()));
    connect(m_encoding, SIGNAL(currentIndexChanged(int)), this, SLOT(reloadFile()));
    connect(m_formats, SIGNAL(editingFinished()), this, SLOT(mappingChanged()));
    connect(detect, SIGNAL(clicked()), this, SLOT(autoDetect()));
    connect(m_issuesBtn, SIGNAL(clicked()), this, SLOT(showIssues()));

    reloadFile();
}

void ImportDialog::reloadFile()
{
    ReadOptions opts;
    opts.encoding = m_encoding->itemData(m_encoding->currentIndex()).toString();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_sheets.clear();
    m_loadError.clear();
    m_loaded = SpreadsheetReader::read(m_path, opts, &m_sheets, &m_loadError, &m_format);
    QApplication::restoreOverrideCursor();

    const bool text = m_format == SpreadsheetReader::Csv || m_format == SpreadsheetReader::Html;
    m_encoding->setVisible(text);
    m_encodingLabel->setVisible(text);
    m_fileLabel->setText(tr("<b>%1</b> &nbsp; (%2)")
                                 .arg(QFileInfo(m_path).fileName().toHtmlEscaped(),
                                      SpreadsheetReader::formatName(m_format)));

    m_updating = true;
    const int prevSheet = m_sheet->currentIndex();
    m_sheet->clear();
    int best = 0;
    for (int i = 0; i < m_sheets.size(); ++i) {
        m_sheet->addItem(m_sheets.at(i).name.isEmpty() ? tr("Sheet %1").arg(i + 1) : m_sheets.at(i).name);
        if (m_sheets.at(i).rows.size() > m_sheets.at(best).rows.size() && m_sheets.at(best).rows.size() < 2)
            best = i;
    }
    m_sheet->setCurrentIndex(prevSheet >= 0 && prevSheet < m_sheets.size() ? prevSheet : best);
    m_sheet->setEnabled(m_sheets.size() > 1);
    m_updating = false;
    sheetChanged();
}

void ImportDialog::sheetChanged()
{
    if (m_updating)
        return;
    fillMappingCombos();
    autoDetect();
}

void ImportDialog::fillMappingCombos()
{
    m_updating = true;
    const int si = m_sheet->currentIndex();
    QStringList headers;
    if (si >= 0 && si < m_sheets.size())
        headers = Importer::headers(m_sheets.at(si), m_headerRow->value() - 1);
    for (int f = 0; f < ImportProfile::FieldCount; ++f) {
        QComboBox *cb = m_combos.at(f);
        cb->clear();
        cb->addItem(f == ImportProfile::Identity ? tr("(use the name)") : tr("(none)"), -1);
        for (int c = 0; c < headers.size(); ++c) {
            const QString h = headers.at(c).isEmpty() ? tr("(no header)") : headers.at(c);
            cb->addItem(ExcelUtil::columnName(c) + QStringLiteral(": ") + h, c);
        }
    }
    m_updating = false;
}

void ImportDialog::autoDetect()
{
    const int si = m_sheet->currentIndex();
    if (si < 0 || si >= m_sheets.size()) {
        updatePreview();
        return;
    }
    const ImportProfile profile = m_ctx->settings()->importProfile();
    const QVector<int> cols = profile.detectColumns(Importer::headers(m_sheets.at(si), m_headerRow->value() - 1));
    m_updating = true;
    for (int f = 0; f < ImportProfile::FieldCount; ++f) {
        const int idx = m_combos.at(f)->findData(cols.value(f, -1));
        m_combos.at(f)->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    m_updating = false;
    updatePreview();
}

QVector<int> ImportDialog::currentMapping() const
{
    QVector<int> cols(ImportProfile::FieldCount, -1);
    for (int f = 0; f < ImportProfile::FieldCount; ++f) {
        const QComboBox *cb = m_combos.at(f);
        if (cb->currentIndex() >= 0)
            cols[f] = cb->itemData(cb->currentIndex()).toInt();
    }
    return cols;
}

void ImportDialog::mappingChanged()
{
    if (!m_updating)
        updatePreview();
}

void ImportDialog::updatePreview()
{
    m_parsed->clear();
    m_raw->clear();
    const int si = m_sheet->currentIndex();
    if (!m_loaded || si < 0 || si >= m_sheets.size()) {
        m_summary->setText(m_loadError.isEmpty() ? tr("The file contains no data.") : m_loadError);
        m_importBtn->setEnabled(false);
        m_issuesBtn->setVisible(false);
        return;
    }
    const SheetData &sheet = m_sheets.at(si);
    const int headerRow = m_headerRow->value() - 1;
    const QVector<int> cols = currentMapping();

    // raw view
    const int nCols = sheet.columnCount();
    QStringList rawHeaders;
    const QStringList headers = Importer::headers(sheet, headerRow);
    for (int c = 0; c < nCols; ++c) {
        QString h = ExcelUtil::columnName(c);
        for (int f = 0; f < ImportProfile::FieldCount; ++f)
            if (cols.at(f) == c)
                h += QStringLiteral(" ") + QChar(0x2192) + QStringLiteral(" ")
                        + ImportProfile::fieldLabel(ImportProfile::Field(f));
        rawHeaders << h;
    }
    m_raw->setColumnCount(nCols);
    m_raw->setHorizontalHeaderLabels(rawHeaders);
    const int rawLimit = qMin(sheet.rows.size(), kPreviewRows);
    QStringList rowLabels;
    for (int r = 0; r < rawLimit; ++r) {
        QList<QStandardItem *> items;
        for (int c = 0; c < nCols; ++c) {
            QStandardItem *it = new QStandardItem(Importer::cellText(sheet.cell(r, c)));
            if (r == headerRow) {
                QFont f = it->font();
                f.setBold(true);
                it->setFont(f);
                it->setBackground(QColor(0xDD, 0xE5, 0xF0));
            }
            items << it;
        }
        m_raw->appendRow(items);
        rowLabels << QString::number(r + 1);
    }
    m_raw->setVerticalHeaderLabels(rowLabels);

    // parsed view
    ImportProfile profile = m_ctx->settings()->importProfile();
    QStringList fmts = m_formats->text().split(QLatin1Char(';'));
    for (int i = 0; i < fmts.size(); ++i)
        fmts[i] = fmts.at(i).trimmed();
    fmts.removeAll(QString());
    if (!fmts.isEmpty())
        profile.setTimestampFormats(fmts);

    QString missing;
    const bool complete = Importer::mappingIsComplete(cols, &missing);
    if (!complete) {
        m_result = ImportResultSet();
        m_summary->setText(QStringLiteral("<span style='color:#b71c1c'>%1</span>")
                                   .arg(tr("Choose the column for: %1").arg(missing).toHtmlEscaped()));
        m_importBtn->setEnabled(false);
        m_issuesBtn->setVisible(false);
        m_tabs->setCurrentWidget(m_rawView);
        return;
    }
    m_result = Importer::build(sheet, headerRow, cols, profile);
    const bool showKey = cols.at(ImportProfile::Identity) >= 0;
    QStringList ph;
    ph << tr("Date") << tr("Time") << tr("Name") << tr("Title") << tr("Department");
    if (showKey)
        ph << tr("Identity");
    ph << tr("Other columns");
    m_parsed->setColumnCount(ph.size());
    m_parsed->setHorizontalHeaderLabels(ph);
    const int lim = qMin(m_result.records.size(), kPreviewRows);
    for (int i = 0; i < lim; ++i) {
        const CheckinRecord &r = m_result.records.at(i);
        QList<QStandardItem *> items;
        items << new QStandardItem(QLocale().toString(r.timestamp.date(), QStringLiteral("yyyy-MM-dd ddd")))
              << new QStandardItem(r.timestamp.time().toString(QStringLiteral("HH:mm:ss"))) << new QStandardItem(r.name)
              << new QStandardItem(r.title) << new QStandardItem(r.department);
        if (showKey)
            items << new QStandardItem(r.key);
        QString extra;
        if (!r.extraJson.isEmpty()) {
            const QJsonObject o = QJsonDocument::fromJson(r.extraJson.toUtf8()).object();
            QStringList parts;
            for (QJsonObject::const_iterator it = o.constBegin(); it != o.constEnd(); ++it)
                parts << it.key() + QStringLiteral(": ") + it.value().toString();
            extra = parts.join(QStringLiteral("; "));
        }
        items << new QStandardItem(extra);
        m_parsed->appendRow(items);
    }
    m_parsedView->horizontalHeader()->resizeSection(0, 120);
    m_parsedView->horizontalHeader()->resizeSection(2, 140);
    m_parsedView->horizontalHeader()->resizeSection(3, 130);
    m_parsedView->horizontalHeader()->resizeSection(4, 130);
    m_tabs->setCurrentWidget(m_parsedView);

    QString text = tr("%n data row(s) in the sheet", 0, m_result.dataRows) + QStringLiteral(": ")
            + tr("<b>%n check-in(s) ready to import</b>", 0, m_result.records.size());
    if (!m_result.issues.isEmpty())
        text += QStringLiteral(", <span style='color:#b71c1c'>")
                + tr("%n row(s) with problems will be skipped", 0, m_result.issues.size()) + QStringLiteral("</span>");
    if (m_result.records.size() > kPreviewRows)
        text += QStringLiteral(" ") + tr("(preview shows the first %1)").arg(kPreviewRows);
    if (!m_result.records.isEmpty()) {
        QDate first = m_result.records.first().timestamp.date(), last = first;
        for (int i = 0; i < m_result.records.size(); ++i) {
            const QDate d = m_result.records.at(i).timestamp.date();
            first = qMin(first, d);
            last = qMax(last, d);
        }
        text += QStringLiteral("<br>") + tr("Dates: %1 to %2").arg(first.toString(QStringLiteral("yyyy-MM-dd")),
                                                                  last.toString(QStringLiteral("yyyy-MM-dd")));
    }
    m_summary->setText(text);
    m_issuesBtn->setVisible(!m_result.issues.isEmpty());
    m_importBtn->setEnabled(!m_result.records.isEmpty());
}

void ImportDialog::showIssues()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Rows that will be skipped"));
    QPlainTextEdit *text = new QPlainTextEdit(&dlg);
    text->setReadOnly(true);
    QStringList lines;
    for (int i = 0; i < m_result.issues.size(); ++i)
        lines << tr("Row %1: %2").arg(m_result.issues.at(i).row).arg(m_result.issues.at(i).message);
    text->setPlainText(lines.join(QLatin1Char('\n')));
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(bb, SIGNAL(rejected()), &dlg, SLOT(reject()));
    QVBoxLayout *l = new QVBoxLayout(&dlg);
    l->addWidget(text);
    l->addWidget(bb);
    dlg.resize(520, 400);
    dlg.exec();
}

void ImportDialog::rememberMapping()
{
    const int si = m_sheet->currentIndex();
    if (si < 0 || si >= m_sheets.size())
        return;
    const QStringList headers = Importer::headers(m_sheets.at(si), m_headerRow->value() - 1);
    ImportProfile profile = m_ctx->settings()->importProfile();
    const QVector<int> cols = currentMapping();
    for (int f = 0; f < ImportProfile::FieldCount; ++f) {
        const ImportProfile::Field field = ImportProfile::Field(f);
        if (field == ImportProfile::Identity)
            continue;
        const int c = cols.at(f);
        if (c < 0 || c >= headers.size() || headers.at(c).trimmed().isEmpty())
            continue;
        const QString norm = ImportProfile::normalizeHeader(headers.at(c));
        QStringList aliases = profile.aliases(field);
        bool known = false;
        for (int a = 0; a < aliases.size() && !known; ++a)
            known = ImportProfile::normalizeHeader(aliases.at(a)) == norm;
        if (!known) {
            aliases.prepend(headers.at(c).trimmed());
            profile.setAliases(field, aliases);
        }
    }
    const int idc = cols.at(ImportProfile::Identity);
    profile.setIdentityHeader(idc >= 0 && idc < headers.size() ? headers.at(idc).trimmed() : QString());
    QStringList fmts = m_formats->text().split(QLatin1Char(';'));
    for (int i = 0; i < fmts.size(); ++i)
        fmts[i] = fmts.at(i).trimmed();
    fmts.removeAll(QString());
    if (!fmts.isEmpty())
        profile.setTimestampFormats(fmts);
    m_ctx->settings()->setImportProfile(profile);
    m_ctx->settings()->setCsvEncoding(m_encoding->itemData(m_encoding->currentIndex()).toString());
}

void ImportDialog::accept()
{
    if (m_result.records.isEmpty())
        return;
    if (m_remember->isChecked())
        rememberMapping();
    m_ctx->settings()->setAutoAddEmployees(m_addPeople->isChecked());

    QApplication::setOverrideCursor(Qt::WaitCursor);
    Database::InsertResult res;
    const bool ok = m_ctx->db()->insertCheckins(m_result.records, QFileInfo(m_path).fileName(), m_addPeople->isChecked(),
                                                &res);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::critical(this, tr("Import failed"),
                              tr("The check-ins could not be saved:\n%1").arg(m_ctx->db()->lastError()));
        return;
    }
    m_first = m_result.records.first().timestamp.date();
    m_last = m_first;
    for (int i = 0; i < m_result.records.size(); ++i) {
        m_first = qMin(m_first, m_result.records.at(i).timestamp.date());
        m_last = qMax(m_last, m_result.records.at(i).timestamp.date());
    }
    QStringList lines;
    lines << tr("%n new check-in(s) imported.", 0, res.inserted);
    if (res.duplicates > 0)
        lines << tr("%n check-in(s) were already in the database and were skipped.", 0, res.duplicates);
    if (!m_result.issues.isEmpty())
        lines << tr("%n row(s) could not be read and were skipped.", 0, m_result.issues.size());
    if (res.newEmployees > 0)
        lines << tr("%n new person(s) added to the employee list.", 0, res.newEmployees);
    QMessageBox::information(this, tr("Import finished"), lines.join(QLatin1Char('\n')));
    m_ctx->notifySettingsChanged();
    m_ctx->notifyDataChanged();
    QDialog::accept();
}
