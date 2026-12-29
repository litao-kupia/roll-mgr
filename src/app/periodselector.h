#ifndef ROLLMGR_PERIODSELECTOR_H
#define ROLLMGR_PERIODSELECTOR_H

#include <QDate>
#include <QWidget>

class QComboBox;
class QDateEdit;
class QLabel;
class QToolButton;

// Period picker: Today / Day / Week / Month / Custom range (and optionally All dates),
// with previous/next navigation.
class PeriodSelector : public QWidget
{
    Q_OBJECT
public:
    enum Type { Today = 0, Day, Week, Month, Custom, All };

    explicit PeriodSelector(bool allowAll, QWidget *parent = 0);

    Type type() const;
    void setType(Type t);
    QDate from() const;     // invalid for All
    QDate to() const;       // invalid for All
    QDate anchor() const;
    void setAnchor(const QDate &d);
    void setRange(const QDate &from, const QDate &to); // switches to Custom (or Day if equal)
    QString describe() const;                          // human readable range

signals:
    void changed();

private slots:
    void onTypeChanged();
    void step(int direction);
    void prev() { step(-1); }
    void next() { step(1); }
    void goToday();
    void updateUi();

private:
    QComboBox *m_type;
    QToolButton *m_prev;
    QToolButton *m_next;
    QDateEdit *m_anchor;
    QDateEdit *m_from;
    QDateEdit *m_to;
    QLabel *m_dash;
    QToolButton *m_today;
    QLabel *m_info;
    bool m_allowAll;
    bool m_updating;
};

#endif
