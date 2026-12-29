#include "periodselector.h"
#include "attendance.h"

#include <QComboBox>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QStyle>
#include <QToolButton>

PeriodSelector::PeriodSelector(bool allowAll, QWidget *parent)
    : QWidget(parent), m_allowAll(allowAll), m_updating(false)
{
    m_type = new QComboBox(this);
    m_type->addItem(tr("Today"), int(Today));
    m_type->addItem(tr("Day"), int(Day));
    m_type->addItem(tr("Week"), int(Week));
    m_type->addItem(tr("Month"), int(Month));
    m_type->addItem(tr("Custom range"), int(Custom));
    if (allowAll)
        m_type->addItem(tr("All dates"), int(All));
    m_type->setToolTip(tr("Period to show"));

    m_prev = new QToolButton(this);
    m_prev->setArrowType(Qt::LeftArrow);
    m_prev->setAutoRaise(true);
    m_prev->setToolTip(tr("Previous period"));
    m_next = new QToolButton(this);
    m_next->setArrowType(Qt::RightArrow);
    m_next->setAutoRaise(true);
    m_next->setToolTip(tr("Next period"));

    const QString fmt = QStringLiteral("yyyy-MM-dd ddd");
    m_anchor = new QDateEdit(QDate::currentDate(), this);
    m_anchor->setCalendarPopup(true);
    m_anchor->setDisplayFormat(fmt);
    m_from = new QDateEdit(QDate::currentDate().addDays(-6), this);
    m_from->setCalendarPopup(true);
    m_from->setDisplayFormat(fmt);
    m_to = new QDateEdit(QDate::currentDate(), this);
    m_to->setCalendarPopup(true);
    m_to->setDisplayFormat(fmt);
    m_dash = new QLabel(QString(QChar(0x2013)), this);
    m_today = new QToolButton(this);
    m_today->setText(tr("Today"));
    m_today->setToolTip(tr("Jump to the period containing today"));
    m_info = new QLabel(this);
    m_info->setStyleSheet(QStringLiteral("color: #666666;"));

    QHBoxLayout *l = new QHBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(4);
    l->addWidget(m_type);
    l->addSpacing(6);
    l->addWidget(m_prev);
    l->addWidget(m_anchor);
    l->addWidget(m_from);
    l->addWidget(m_dash);
    l->addWidget(m_to);
    l->addWidget(m_next);
    l->addWidget(m_today);
    l->addSpacing(8);
    l->addWidget(m_info);

    connect(m_type, SIGNAL(currentIndexChanged(int)), this, SLOT(onTypeChanged()));
    connect(m_prev, SIGNAL(clicked()), this, SLOT(prev()));
    connect(m_next, SIGNAL(clicked()), this, SLOT(next()));
    connect(m_today, SIGNAL(clicked()), this, SLOT(goToday()));
    connect(m_anchor, SIGNAL(dateChanged(QDate)), this, SLOT(updateUi()));
    connect(m_from, SIGNAL(dateChanged(QDate)), this, SLOT(updateUi()));
    connect(m_to, SIGNAL(dateChanged(QDate)), this, SLOT(updateUi()));
    updateUi();
}

PeriodSelector::Type PeriodSelector::type() const
{
    return Type(m_type->itemData(m_type->currentIndex()).toInt());
}

void PeriodSelector::setType(Type t)
{
    const int idx = m_type->findData(int(t));
    if (idx >= 0)
        m_type->setCurrentIndex(idx);
}

QDate PeriodSelector::anchor() const
{
    return type() == Today ? QDate::currentDate() : m_anchor->date();
}

void PeriodSelector::setAnchor(const QDate &d)
{
    m_anchor->setDate(d);
}

void PeriodSelector::setRange(const QDate &from, const QDate &to)
{
    m_updating = true;
    if (from == to) {
        setType(Day);
        m_anchor->setDate(from);
    } else {
        setType(Custom);
        m_from->setDate(from);
        m_to->setDate(to);
    }
    m_updating = false;
    updateUi();
}

QDate PeriodSelector::from() const
{
    QDate f, t;
    switch (type()) {
    case Today: return QDate::currentDate();
    case Day: return m_anchor->date();
    case Week: Attendance::periodBounds(Attendance::Week, m_anchor->date(), &f, &t); return f;
    case Month: Attendance::periodBounds(Attendance::Month, m_anchor->date(), &f, &t); return f;
    case Custom: return qMin(m_from->date(), m_to->date());
    default: return QDate();
    }
}

QDate PeriodSelector::to() const
{
    QDate f, t;
    switch (type()) {
    case Today: return QDate::currentDate();
    case Day: return m_anchor->date();
    case Week: Attendance::periodBounds(Attendance::Week, m_anchor->date(), &f, &t); return t;
    case Month: Attendance::periodBounds(Attendance::Month, m_anchor->date(), &f, &t); return t;
    case Custom: return qMax(m_from->date(), m_to->date());
    default: return QDate();
    }
}

QString PeriodSelector::describe() const
{
    const QLocale loc;
    switch (type()) {
    case All:
        return tr("All dates");
    case Today:
    case Day:
        return loc.toString(from(), QLocale::LongFormat);
    case Month:
        return loc.standaloneMonthName(from().month()) + QLatin1Char(' ') + QString::number(from().year());
    default:
        return tr("%1 to %2 (%n days)", 0, int(from().daysTo(to())) + 1)
                .arg(from().toString(QStringLiteral("yyyy-MM-dd")), to().toString(QStringLiteral("yyyy-MM-dd")));
    }
}

void PeriodSelector::onTypeChanged()
{
    if (type() == Custom && !m_updating) {
        m_updating = true;
        // start the custom range from what was shown before
        m_from->setDate(m_anchor->date().addDays(-6));
        m_to->setDate(m_anchor->date());
        m_updating = false;
    }
    updateUi();
}

void PeriodSelector::step(int direction)
{
    switch (type()) {
    case Today:
        setType(Day);
        m_anchor->setDate(QDate::currentDate().addDays(direction));
        break;
    case Day:
        m_anchor->setDate(m_anchor->date().addDays(direction));
        break;
    case Week:
        m_anchor->setDate(m_anchor->date().addDays(7 * direction));
        break;
    case Month:
        m_anchor->setDate(m_anchor->date().addMonths(direction));
        break;
    case Custom: {
        const int len = int(from().daysTo(to())) + 1;
        m_updating = true;
        m_from->setDate(from().addDays(len * direction));
        m_to->setDate(to().addDays(len * direction));
        m_updating = false;
        updateUi();
        break;
    }
    default:
        break;
    }
}

void PeriodSelector::goToday()
{
    m_updating = true;
    if (type() == Custom || type() == All) {
        setType(Day);
    }
    m_anchor->setDate(QDate::currentDate());
    m_updating = false;
    updateUi();
}

void PeriodSelector::updateUi()
{
    if (m_updating)
        return;
    const Type t = type();
    m_anchor->setVisible(t == Day || t == Week || t == Month);
    m_from->setVisible(t == Custom);
    m_dash->setVisible(t == Custom);
    m_to->setVisible(t == Custom);
    m_prev->setVisible(t != All);
    m_next->setVisible(t != All);
    m_today->setVisible(t != Today && t != All);
    m_info->setText(t == Day || t == Today ? QString() : describe());
    emit changed();
}
