#include "settingsdialog.h"
#include "appcontext.h"
#include "reasons.h"
#include "textcodecs.h"
#include "translations.h"
#include "uiutil.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimeEdit>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {
const int kCodeRole = Qt::UserRole + 1;

QLabel *hintLabel(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setWordWrap(true);
    l->setStyleSheet(QStringLiteral("color: #666666;"));
    return l;
}
}

SettingsDialog::SettingsDialog(AppContext *ctx, QWidget *parent)
    : QDialog(parent), m_ctx(ctx), m_languageChanged(false)
{
    setWindowTitle(tr("Settings"));
    m_tabs = new QTabWidget(this);
    m_tabs->addTab(createRulesPage(), tr("Check-in rules"));
    m_tabs->addTab(createHolidaysPage(), tr("Holidays"));
    m_tabs->addTab(createReasonsPage(), tr("Absence reasons"));
    m_tabs->addTab(createImportPage(), tr("Import"));
    m_tabs->addTab(createGeneralPage(), tr("General"));

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(bb, SIGNAL(accepted()), this, SLOT(accept()));
    connect(bb, SIGNAL(rejected()), this, SLOT(reject()));
    QVBoxLayout *l = new QVBoxLayout(this);
    l->addWidget(m_tabs);
    l->addWidget(bb);
    resize(640, 520);
}

// ---------------------------------------------------------------- pages

QWidget *SettingsDialog::createRulesPage()
{
    QWidget *w = new QWidget(this);
    AppSettings *s = m_ctx->settings();
    m_threshold = new QTimeEdit(s->threshold(), w);
    m_threshold->setDisplayFormat(QStringLiteral("HH:mm"));
    m_grace = new QSpinBox(w);
    m_grace->setRange(0, 240);
    m_grace->setSuffix(tr(" min"));
    m_grace->setValue(s->graceMinutes());
    m_threshold->setMaximumWidth(110);
    m_grace->setMaximumWidth(110);
    m_grace->setToolTip(tr("Check-ins up to this many minutes after the threshold still count as Normal"));

    QGroupBox *days = new QGroupBox(tr("Working days"), w);
    QGridLayout *dg = new QGridLayout(days);
    const QList<int> wd = s->workdays();
    m_days.resize(7);
    for (int d = 1; d <= 7; ++d) {
        QCheckBox *cb = new QCheckBox(UiUtil::weekdayName(d), days);
        cb->setChecked(wd.contains(d));
        m_days[d - 1] = cb;
        dg->addWidget(cb, (d - 1) / 4, (d - 1) % 4);
        connect(cb, SIGNAL(toggled(bool)), this, SLOT(updateRuleHint()));
    }

    m_ruleHint = new QLabel(w);
    m_ruleHint->setWordWrap(true);
    m_ruleHint->setFrameShape(QFrame::StyledPanel);
    m_ruleHint->setMargin(8);

    QFormLayout *form = new QFormLayout;
    form->addRow(tr("Standard check-in time:"), m_threshold);
    form->addRow(tr("Grace period:"), m_grace);

    QVBoxLayout *l = new QVBoxLayout(w);
    l->addLayout(form);
    l->addWidget(days);
    l->addWidget(m_ruleHint);
    l->addWidget(hintLabel(tr("A person's first check-in of the day decides the status. "
                              "Working days without any check-in are Absent; you can record a reason for them "
                              "in the Daily Attendance view."),
                           w));
    l->addStretch();
    connect(m_threshold, SIGNAL(timeChanged(QTime)), this, SLOT(updateRuleHint()));
    connect(m_grace, SIGNAL(valueChanged(int)), this, SLOT(updateRuleHint()));
    updateRuleHint();
    return w;
}

void SettingsDialog::updateRuleHint()
{
    const QTime limit = m_threshold->time().addSecs(m_grace->value() * 60);
    QStringList days;
    for (int i = 0; i < m_days.size(); ++i)
        if (m_days.at(i)->isChecked())
            days << UiUtil::weekdayName(i + 1);
    m_ruleHint->setText(tr("Check-ins at or before %1 are <b>Normal</b>, later ones are <b>Late</b>.")
                                .arg(limit.toString(QStringLiteral("HH:mm")))
                        + QStringLiteral("<br>")
                        + (days.isEmpty() ? tr("No working days selected.")
                                          : tr("Working days: %1.").arg(days.join(QStringLiteral(", ")))));
}

QWidget *SettingsDialog::createHolidaysPage()
{
    QWidget *w = new QWidget(this);
    m_holidays = new QTableWidget(0, 2, w);
    m_holidays->setHorizontalHeaderLabels(QStringList() << tr("Date") << tr("Description"));
    m_holidays->horizontalHeader()->setStretchLastSection(true);
    m_holidays->horizontalHeader()->resizeSection(0, 140);
    m_holidays->verticalHeader()->setVisible(false);
    m_holidays->setSelectionBehavior(QAbstractItemView::SelectRows);
    const QMap<QDate, QString> hol = m_ctx->db()->holidays();
    for (QMap<QDate, QString>::const_iterator it = hol.constBegin(); it != hol.constEnd(); ++it) {
        const int r = m_holidays->rowCount();
        m_holidays->insertRow(r);
        QTableWidgetItem *d = new QTableWidgetItem(QLocale().toString(it.key(), QStringLiteral("yyyy-MM-dd ddd")));
        d->setData(kCodeRole, it.key());
        d->setFlags(d->flags() & ~Qt::ItemIsEditable);
        m_holidays->setItem(r, 0, d);
        m_holidays->setItem(r, 1, new QTableWidgetItem(it.value()));
    }
    QPushButton *add = new QPushButton(tr("Add..."), w);
    QPushButton *remove = new QPushButton(tr("Remove"), w);
    connect(add, SIGNAL(clicked()), this, SLOT(addHoliday()));
    connect(remove, SIGNAL(clicked()), this, SLOT(removeHoliday()));
    QHBoxLayout *b = new QHBoxLayout;
    b->addWidget(add);
    b->addWidget(remove);
    b->addStretch();
    QVBoxLayout *l = new QVBoxLayout(w);
    l->addWidget(hintLabel(tr("Holidays are not working days: nobody is counted absent on them."), w));
    l->addWidget(m_holidays, 1);
    l->addLayout(b);
    return w;
}

void SettingsDialog::addHoliday()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Add holiday"));
    QDateEdit *from = new QDateEdit(QDate::currentDate(), &dlg);
    from->setCalendarPopup(true);
    from->setDisplayFormat(QStringLiteral("yyyy-MM-dd ddd"));
    QDateEdit *to = new QDateEdit(QDate::currentDate(), &dlg);
    to->setCalendarPopup(true);
    to->setDisplayFormat(QStringLiteral("yyyy-MM-dd ddd"));
    QLineEdit *desc = new QLineEdit(&dlg);
    QFormLayout *f = new QFormLayout;
    f->addRow(tr("From:"), from);
    f->addRow(tr("To:"), to);
    f->addRow(tr("Description:"), desc);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, SIGNAL(accepted()), &dlg, SLOT(accept()));
    connect(bb, SIGNAL(rejected()), &dlg, SLOT(reject()));
    connect(from, SIGNAL(dateChanged(QDate)), to, SLOT(setDate(QDate)));
    QVBoxLayout *l = new QVBoxLayout(&dlg);
    l->addLayout(f);
    l->addWidget(bb);
    if (dlg.exec() != QDialog::Accepted)
        return;
    QDate a = qMin(from->date(), to->date());
    const QDate b = qMax(from->date(), to->date());
    for (; a <= b; a = a.addDays(1)) {
        bool exists = false;
        for (int r = 0; r < m_holidays->rowCount(); ++r)
            if (m_holidays->item(r, 0)->data(kCodeRole).toDate() == a)
                exists = true;
        if (exists)
            continue;
        int row = 0;
        while (row < m_holidays->rowCount() && m_holidays->item(row, 0)->data(kCodeRole).toDate() < a)
            ++row;
        m_holidays->insertRow(row);
        QTableWidgetItem *d = new QTableWidgetItem(QLocale().toString(a, QStringLiteral("yyyy-MM-dd ddd")));
        d->setData(kCodeRole, a);
        d->setFlags(d->flags() & ~Qt::ItemIsEditable);
        m_holidays->setItem(row, 0, d);
        m_holidays->setItem(row, 1, new QTableWidgetItem(desc->text().trimmed()));
    }
}

void SettingsDialog::removeHoliday()
{
    QList<int> rows;
    const QModelIndexList sel = m_holidays->selectionModel()->selectedRows();
    for (int i = 0; i < sel.size(); ++i)
        rows << sel.at(i).row();
    std::sort(rows.begin(), rows.end());
    for (int i = rows.size() - 1; i >= 0; --i)
        m_holidays->removeRow(rows.at(i));
}

QWidget *SettingsDialog::createReasonsPage()
{
    QWidget *w = new QWidget(this);
    m_reasons = new QListWidget(w);
    const QStringList codes = m_ctx->settings()->absenceReasons();
    for (int i = 0; i < codes.size(); ++i)
        addReasonItem(codes.at(i));
    QPushButton *add = new QPushButton(tr("Add..."), w);
    QPushButton *rename = new QPushButton(tr("Rename..."), w);
    QPushButton *remove = new QPushButton(tr("Remove"), w);
    QPushButton *up = new QPushButton(tr("Move up"), w);
    QPushButton *down = new QPushButton(tr("Move down"), w);
    QPushButton *restore = new QPushButton(tr("Restore defaults"), w);
    connect(add, SIGNAL(clicked()), this, SLOT(addReason()));
    connect(rename, SIGNAL(clicked()), this, SLOT(renameReason()));
    connect(remove, SIGNAL(clicked()), this, SLOT(removeReason()));
    connect(up, SIGNAL(clicked()), this, SLOT(moveReasonUp()));
    connect(down, SIGNAL(clicked()), this, SLOT(moveReasonDown()));
    connect(restore, SIGNAL(clicked()), this, SLOT(restoreReasons()));
    QVBoxLayout *b = new QVBoxLayout;
    b->addWidget(add);
    b->addWidget(rename);
    b->addWidget(remove);
    b->addSpacing(8);
    b->addWidget(up);
    b->addWidget(down);
    b->addStretch();
    b->addWidget(restore);
    QHBoxLayout *h = new QHBoxLayout;
    h->addWidget(m_reasons, 1);
    h->addLayout(b);
    QVBoxLayout *l = new QVBoxLayout(w);
    l->addWidget(hintLabel(tr("Reasons offered for absences. When recording an absence you can also type a "
                              "custom reason and add a note."),
                           w));
    l->addLayout(h, 1);
    return w;
}

void SettingsDialog::addReasonItem(const QString &code)
{
    QListWidgetItem *it = new QListWidgetItem(Reasons::display(code), m_reasons);
    it->setData(kCodeRole, code);
    if (Reasons::isBuiltin(code))
        it->setToolTip(tr("Built-in reason (shown in the current language)"));
}

void SettingsDialog::addReason()
{
    bool ok = false;
    const QString text = QInputDialog::getText(this, tr("Add reason"), tr("Reason:"), QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || text.isEmpty())
        return;
    const QString code = Reasons::codeForText(text);
    for (int i = 0; i < m_reasons->count(); ++i)
        if (m_reasons->item(i)->data(kCodeRole).toString() == code)
            return;
    addReasonItem(code);
}

void SettingsDialog::renameReason()
{
    QListWidgetItem *it = m_reasons->currentItem();
    if (!it)
        return;
    if (Reasons::isBuiltin(it->data(kCodeRole).toString())) {
        QMessageBox::information(this, tr("Rename reason"),
                                 tr("Built-in reasons follow the selected language and cannot be renamed. "
                                    "Remove it and add your own reason instead."));
        return;
    }
    bool ok = false;
    const QString text = QInputDialog::getText(this, tr("Rename reason"), tr("Reason:"), QLineEdit::Normal, it->text(), &ok)
                                 .trimmed();
    if (!ok || text.isEmpty())
        return;
    it->setText(text);
    it->setData(kCodeRole, text);
}

void SettingsDialog::removeReason()
{
    delete m_reasons->currentItem();
}

void SettingsDialog::moveReasonUp()
{
    const int r = m_reasons->currentRow();
    if (r <= 0)
        return;
    QListWidgetItem *it = m_reasons->takeItem(r);
    m_reasons->insertItem(r - 1, it);
    m_reasons->setCurrentRow(r - 1);
}

void SettingsDialog::moveReasonDown()
{
    const int r = m_reasons->currentRow();
    if (r < 0 || r >= m_reasons->count() - 1)
        return;
    QListWidgetItem *it = m_reasons->takeItem(r);
    m_reasons->insertItem(r + 1, it);
    m_reasons->setCurrentRow(r + 1);
}

void SettingsDialog::restoreReasons()
{
    m_reasons->clear();
    const QStringList codes = Reasons::builtinCodes();
    for (int i = 0; i < codes.size(); ++i)
        addReasonItem(codes.at(i));
}

QWidget *SettingsDialog::createImportPage()
{
    QWidget *w = new QWidget(this);
    m_identity = new QLineEdit(w);
    m_identity->setPlaceholderText(tr("Empty: identify people by name"));
    m_identity->setToolTip(tr("Header of the column that uniquely identifies a person, "
                              "for example \"Employee ID\" or the Chinese equivalent"));
    m_aliases = new QTableWidget(ImportProfile::FieldCount, 1, w);
    m_aliases->setHorizontalHeaderLabels(QStringList() << tr("Accepted column names (comma separated)"));
    m_aliases->horizontalHeader()->setStretchLastSection(true);
    QStringList rowLabels;
    for (int f = 0; f < ImportProfile::FieldCount; ++f)
        rowLabels << ImportProfile::fieldLabel(ImportProfile::Field(f));
    m_aliases->setVerticalHeaderLabels(rowLabels);
    m_formats = new QPlainTextEdit(w);
    m_formats->setToolTip(tr("One format per line. yyyy=year, MM=month, dd=day, HH=hour, mm=minute, ss=second"));
    m_encoding = new QComboBox(w);
    const QStringList encs = TextCodecs::availableEncodings();
    for (int i = 0; i < encs.size(); ++i)
        m_encoding->addItem(i == 0 ? tr("Automatic") : encs.at(i), encs.at(i));
    m_autoAdd = new QCheckBox(tr("Add new people to the employee list when importing"), w);
    QPushButton *restore = new QPushButton(tr("Restore defaults"), w);
    connect(restore, SIGNAL(clicked()), this, SLOT(restoreImportDefaults()));

    QFormLayout *form = new QFormLayout;
    form->addRow(tr("Identity column:"), m_identity);
    form->addRow(tr("CSV encoding:"), m_encoding);
    QVBoxLayout *l = new QVBoxLayout(w);
    l->addWidget(hintLabel(tr("Columns of an import file are recognised by their names. Add the names your "
                              "check-in system uses (any language); unmatched columns are kept as extra "
                              "information. No rebuild is needed when the export format changes."),
                           w));
    l->addLayout(form);
    l->addWidget(m_aliases, 2);
    l->addWidget(new QLabel(tr("Time formats (for times stored as text):"), w));
    l->addWidget(m_formats, 1);
    QHBoxLayout *b = new QHBoxLayout;
    b->addWidget(m_autoAdd);
    b->addStretch();
    b->addWidget(restore);
    l->addLayout(b);
    loadImportProfile(false);
    return w;
}

void SettingsDialog::loadImportProfile(bool defaults)
{
    const ImportProfile p = defaults ? ImportProfile() : m_ctx->settings()->importProfile();
    m_identity->setText(defaults ? QString() : p.identityHeader());
    for (int f = 0; f < ImportProfile::FieldCount; ++f)
        m_aliases->setItem(f, 0, new QTableWidgetItem(p.aliases(ImportProfile::Field(f)).join(QStringLiteral(", "))));
    m_formats->setPlainText(p.timestampFormats().join(QLatin1Char('\n')));
    const int idx = m_encoding->findData(defaults ? QStringLiteral("auto") : m_ctx->settings()->csvEncoding());
    m_encoding->setCurrentIndex(idx >= 0 ? idx : 0);
    m_autoAdd->setChecked(defaults ? true : m_ctx->settings()->autoAddEmployees());
}

void SettingsDialog::restoreImportDefaults()
{
    loadImportProfile(true);
}

QWidget *SettingsDialog::createGeneralPage()
{
    QWidget *w = new QWidget(this);
    m_language = new QComboBox(w);
    const QList<QPair<QString, QString> > langs = Translations::available(m_ctx->dataDir());
    for (int i = 0; i < langs.size(); ++i)
        m_language->addItem(langs.at(i).second, langs.at(i).first);
    const int idx = m_language->findData(m_ctx->settings()->language());
    m_language->setCurrentIndex(idx >= 0 ? idx : 0);

    QLabel *dataDir = new QLabel(QDir::toNativeSeparators(m_ctx->dataDir()), w);
    dataDir->setTextInteractionFlags(Qt::TextSelectableByMouse);
    dataDir->setWordWrap(true);
    QLabel *dbPath = new QLabel(QDir::toNativeSeparators(m_ctx->db()->path()), w);
    dbPath->setTextInteractionFlags(Qt::TextSelectableByMouse);
    dbPath->setWordWrap(true);
    QPushButton *open = new QPushButton(tr("Open data folder"), w);
    connect(open, SIGNAL(clicked()), this, SLOT(openDataFolder()));

    QFormLayout *form = new QFormLayout;
    form->addRow(tr("Language:"), m_language);
    form->addRow(QString(), hintLabel(tr("The new language is used after restarting the program. To add a "
                                         "language, put its rollmgr_XX.qm file (XX = language code) into the \"translations\" "
                                         "folder next to the program."),
                                      w));
    form->addRow(tr("Data folder:"), dataDir);
    form->addRow(tr("Database:"), dbPath);
    form->addRow(QString(), open);
    QVBoxLayout *l = new QVBoxLayout(w);
    l->addLayout(form);
    l->addStretch();
    return w;
}

void SettingsDialog::openDataFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_ctx->dataDir()));
}

// ---------------------------------------------------------------- save

void SettingsDialog::accept()
{
    AppSettings *s = m_ctx->settings();
    QList<int> days;
    for (int i = 0; i < m_days.size(); ++i)
        if (m_days.at(i)->isChecked())
            days << i + 1;
    if (days.isEmpty()) {
        m_tabs->setCurrentIndex(0);
        QMessageBox::warning(this, tr("Settings"), tr("Select at least one working day."));
        return;
    }
    s->setThreshold(m_threshold->time());
    s->setGraceMinutes(m_grace->value());
    s->setWorkdays(days);

    QMap<QDate, QString> hol;
    for (int r = 0; r < m_holidays->rowCount(); ++r)
        hol.insert(m_holidays->item(r, 0)->data(kCodeRole).toDate(),
                   m_holidays->item(r, 1) ? m_holidays->item(r, 1)->text().trimmed() : QString());
    m_ctx->db()->setHolidays(hol);

    QStringList reasons;
    for (int i = 0; i < m_reasons->count(); ++i)
        reasons << m_reasons->item(i)->data(kCodeRole).toString();
    s->setAbsenceReasons(reasons);

    ImportProfile p = s->importProfile();
    p.setIdentityHeader(m_identity->text().trimmed());
    for (int f = 0; f < ImportProfile::FieldCount; ++f) {
        QStringList al;
        const QTableWidgetItem *it = m_aliases->item(f, 0);
        const QStringList parts = it ? it->text().split(QLatin1Char(',')) : QStringList();
        for (int i = 0; i < parts.size(); ++i)
            if (!parts.at(i).trimmed().isEmpty())
                al << parts.at(i).trimmed();
        p.setAliases(ImportProfile::Field(f), al);
    }
    QStringList fmts;
    const QStringList lines = m_formats->toPlainText().split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i)
        if (!lines.at(i).trimmed().isEmpty())
            fmts << lines.at(i).trimmed();
    p.setTimestampFormats(fmts.isEmpty() ? ImportProfile::defaultTimestampFormats() : fmts);
    s->setImportProfile(p);
    s->setCsvEncoding(m_encoding->itemData(m_encoding->currentIndex()).toString());
    s->setAutoAddEmployees(m_autoAdd->isChecked());

    const QString lang = m_language->itemData(m_language->currentIndex()).toString();
    m_languageChanged = lang != s->language();
    s->setLanguage(lang);
    s->sync();
    m_ctx->notifySettingsChanged();
    QDialog::accept();
}
