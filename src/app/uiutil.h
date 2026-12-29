#ifndef ROLLMGR_UIUTIL_H
#define ROLLMGR_UIUTIL_H

#include <QString>
#include <QStringList>

class QComboBox;
class QLabel;
class QTableView;
class QWidget;

namespace UiUtil {

// A table view configured the same way everywhere (row selection, sorting, Ctrl+C copy).
QTableView *makeTable(QWidget *parent);
void copySelection(QTableView *view);

// Department filter combo: first item "All departments" (empty data); keeps the selection.
void fillDepartments(QComboBox *combo, const QStringList &departments);
QString selectedDepartment(const QComboBox *combo);

// Small coloured "chip" label used for counters.
QLabel *makeChip(QWidget *parent);
void setChip(QLabel *chip, const QString &text, int statusKind);

QString weekdayName(int dayOfWeek); // localized, 1 = Monday

} // namespace UiUtil

#endif
