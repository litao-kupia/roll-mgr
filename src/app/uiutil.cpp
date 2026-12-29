#include "uiutil.h"
#include "gridmodel.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QTableView>

#include <algorithm>

namespace UiUtil {

QTableView *makeTable(QWidget *parent)
{
    QTableView *v = new QTableView(parent);
    v->setAlternatingRowColors(true);
    v->setSelectionBehavior(QAbstractItemView::SelectRows);
    v->setSelectionMode(QAbstractItemView::ExtendedSelection);
    v->setEditTriggers(QAbstractItemView::NoEditTriggers);
    v->setSortingEnabled(true);
    v->setWordWrap(false);
    v->setCornerButtonEnabled(false);
    v->verticalHeader()->setVisible(false);
    v->verticalHeader()->setDefaultSectionSize(v->fontMetrics().height() + 8);
    v->horizontalHeader()->setHighlightSections(false);
    v->horizontalHeader()->setStretchLastSection(true);
    v->horizontalHeader()->setSectionsMovable(true);
    v->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    QAction *copy = new QAction(QApplication::translate("UiUtil", "Copy"), v);
    copy->setShortcut(QKeySequence::Copy);
    copy->setShortcutContext(Qt::WidgetShortcut);
    QObject::connect(copy, &QAction::triggered, v, [v]() { copySelection(v); });
    v->addAction(copy);
    return v;
}

void copySelection(QTableView *view)
{
    const QModelIndexList rows = view->selectionModel() ? view->selectionModel()->selectedRows() : QModelIndexList();
    if (rows.isEmpty())
        return;
    QList<int> rowNums;
    for (int i = 0; i < rows.size(); ++i)
        rowNums << rows.at(i).row();
    std::sort(rowNums.begin(), rowNums.end());
    QAbstractItemModel *m = view->model();
    QHeaderView *h = view->horizontalHeader();
    QStringList lines;
    QStringList header;
    for (int vi = 0; vi < h->count(); ++vi) {
        const int c = h->logicalIndex(vi);
        if (!view->isColumnHidden(c))
            header << m->headerData(c, Qt::Horizontal).toString();
    }
    lines << header.join(QLatin1Char('\t'));
    for (int i = 0; i < rowNums.size(); ++i) {
        QStringList cells;
        for (int vi = 0; vi < h->count(); ++vi) {
            const int c = h->logicalIndex(vi);
            if (!view->isColumnHidden(c))
                cells << m->index(rowNums.at(i), c).data().toString().replace(QLatin1Char('\n'), QLatin1Char(' '));
        }
        lines << cells.join(QLatin1Char('\t'));
    }
    QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
}

void fillDepartments(QComboBox *combo, const QStringList &departments)
{
    const QString current = selectedDepartment(combo);
    combo->blockSignals(true);
    combo->clear();
    combo->addItem(QApplication::translate("UiUtil", "All departments"), QString());
    for (int i = 0; i < departments.size(); ++i)
        combo->addItem(departments.at(i), departments.at(i));
    const int idx = combo->findData(current);
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
    combo->blockSignals(false);
}

QString selectedDepartment(const QComboBox *combo)
{
    if (combo->currentIndex() < 0)
        return QString();
    return combo->itemData(combo->currentIndex()).toString();
}

QLabel *makeChip(QWidget *parent)
{
    QLabel *l = new QLabel(parent);
    l->setMargin(0);
    return l;
}

void setChip(QLabel *chip, const QString &text, int kind)
{
    const QColor fg = StatusColors::foreground(kind);
    QColor bg = StatusColors::background(kind);
    if (!bg.isValid())
        bg = QColor(0xEE, 0xEE, 0xEE);
    chip->setText(text);
    chip->setStyleSheet(QStringLiteral("QLabel { color: %1; background: %2; border: 1px solid %3;"
                                       " border-radius: 9px; padding: 2px 10px; }")
                                .arg(fg.isValid() ? fg.name() : QStringLiteral("#333333"), bg.name(),
                                     bg.darker(115).name()));
}

QString weekdayName(int dayOfWeek)
{
    return QLocale().dayName(dayOfWeek, QLocale::LongFormat);
}

} // namespace UiUtil
