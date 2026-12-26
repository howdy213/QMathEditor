#pragma once

#include <QString>
#include <QVector>

struct MathEntity
{
    quint8 charCode = 0;
    QString fontName;
    QString entityName;
    QString mathmlName;
    QString latexName;
    bool inverted = false;
    bool isOperator = false;
};

class EntityTable
{
public:
    void clear() { m_list.clear(); }
    void add(const MathEntity& e) { m_list.append(e); }
    MathEntity info(const QString& entity) const
    {
        for (const MathEntity& e : m_list) {
            if (e.entityName == entity)
                return e;
        }
        return MathEntity();
    }
    int size() const { return m_list.size(); }

private:
    QVector<MathEntity> m_list;
};
