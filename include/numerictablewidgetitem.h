#ifndef NUMERICTABLEWIDGETITEM_H
#define NUMERICTABLEWIDGETITEM_H

#include <QTableWidgetItem>
#include "unitconversions.h"

class NumericTableWidgetItem : public QTableWidgetItem
{
public:
    enum class NumberType
    {
        Number,
        Duration,
        CoordinateRA,
        CoordinateDEC
    };

    NumericTableWidgetItem(const QString &text, NumberType numberType = NumberType::Number, int type = Type)
        : QTableWidgetItem(text, type), m_numberType(numberType) {}

    NumericTableWidgetItem(const QString &text, int type)
        : NumericTableWidgetItem(text, NumberType::Number, type) {}

    NumberType numberType() const { return m_numberType; }

    QVariant data(int role) const override
    {
        const QVariant value = QTableWidgetItem::data(role);
        if (role == Qt::DisplayRole && m_numberType == NumberType::Duration)
        {
            bool ok;
            const int seconds = value.toInt(&ok);
            if (ok)
                return UnitConversions::formatDuration(seconds);
        }
        else if (role == Qt::DisplayRole && m_numberType == NumberType::CoordinateRA)
        {
            bool ok;
            const double hours = value.toDouble(&ok);
            if (ok)
                return UnitConversions::formatRA(hours);
        }
        else if (role == Qt::DisplayRole && m_numberType == NumberType::CoordinateDEC)
        {
            bool ok;
            const double degrees = value.toDouble(&ok);
            if (ok)
                return UnitConversions::formatDec(degrees);
        }
        return value;
    }

    NumericTableWidgetItem *clone() const override
    {
        return new NumericTableWidgetItem(*this);
    }

    bool operator<(const QTableWidgetItem &other) const override
    {
        bool ok1, ok2;
        // Compare raw values even when the displayed duration omits seconds.
        double val1 = data(Qt::EditRole).toDouble(&ok1);
        double val2 = other.data(Qt::EditRole).toDouble(&ok2);
        if (ok1 && ok2)
        {
            return val1 < val2;
        }
        else
        {
            // fallback to string comparison
            return text() < other.text();
        }
    }

private:
    NumberType m_numberType;
};

#endif
