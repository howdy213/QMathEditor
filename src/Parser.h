#pragma once

#include <QString>
#include <QVector>

#include "Box.h"
#include "Entity.h"

struct ParseError {};

class ParserMathText
{
public:
    ParserMathText(const QString& source, const EntityTable* entities);
    Box* parse();

private:
    void skipSpaces();
    QChar nextChar();
    Box* expression();
    Box* term();
    Box* factor();
    Box* element();
    Box* atom();
    Box* function(const QString& name, QVector<Box*>& arg);
    QString entityName();
    static bool isSpecialChar(QChar ch);
    static bool isAlpha(QChar ch);
    static bool isDigit(QChar ch);
    static bool isAlphaOrDigit(QChar ch);
    static bool isWhiteSpace(QChar ch);
    static void throwInvalidArgument() { throw ParseError(); }

    QString m_source;
    int m_pos = 0;
    const EntityTable* m_entities = nullptr;
};
