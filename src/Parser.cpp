#include "Parser.h"

#include <QStringList>

ParserMathText::ParserMathText(const QString& source, const EntityTable* entities)
    : m_source(source), m_entities(entities)
{
}

bool ParserMathText::isWhiteSpace(QChar ch)
{
    return ch == QLatin1Char(' ') || ch == QLatin1Char('\t') || ch == QLatin1Char('\n');
}

bool ParserMathText::isAlphaOrDigit(QChar ch)
{
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

bool ParserMathText::isAlpha(QChar ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

bool ParserMathText::isDigit(QChar ch)
{
    return ch >= '0' && ch <= '9';
}

bool ParserMathText::isSpecialChar(QChar ch)
{
    const ushort c = ch.unicode();
    switch (c) {
    case '~': case '!': case '@': case '#': case '$': case '%':
    case '^': case '&': case '*': case '(': case ')': case ':':
    case ';': case '\\': case '|': case ',': case '/':
        return true;
    default:
        return false;
    }
}

void ParserMathText::skipSpaces()
{
    while (m_pos >= 0 && m_pos < m_source.size() && isWhiteSpace(m_source.at(m_pos)))
        ++m_pos;
}

QChar ParserMathText::nextChar()
{
    if (m_pos < 0)
        m_pos = 0;
    skipSpaces();
    if (m_pos >= m_source.size())
        return QChar(0);
    ++m_pos;
    return m_source.at(m_pos - 1);
}

Box* ParserMathText::parse()
{
    m_pos = 0;
    if (m_source.trimmed().isEmpty())
        throw ParseError();
    Box* box1 = nullptr;
    try {
        box1 = expression();
        if (box1->className() != QLatin1String("MRow")) {
            Box* box = new MRow();
            box->addBox(box1);
            box1 = box;
        }
    } catch (const ParseError&) {
        throw;
    }

    while (m_pos < m_source.size()) {
        const QChar ch = nextChar();
        if (ch == '=') {
            try {
                Box* box2 = expression();
                box1->addBox(new MO(QStringLiteral("=")));
                if (box2->className() != QLatin1String("MRow")) {
                    box1->addBox(box2);
                } else {
                    while (box2->childrenCount() > 0) {
                        Box* box = box2->removeBox(0);
                        box1->addBox(box);
                    }
                    delete box2;
                }
            } catch (const ParseError&) {
                delete box1;
                throw;
            }
        } else {
            delete box1;
            throw ParseError();
        }
    }
    return box1;
}

Box* ParserMathText::expression()
{
    skipSpaces();
    Box* box1 = nullptr;
    try {
        box1 = term();
        if (box1->className() != QLatin1String("MRow")) {
            Box* box = new MRow();
            box->addBox(box1);
            box1 = box;
        }
    } catch (const ParseError&) {
        throw;
    }

    while (m_pos < m_source.size()) {
        const QChar ch = nextChar();
        switch (ch.unicode()) {
        case '+': {
            const QChar ch1 = nextChar();
            if (ch1 == '-') {
                box1->addBox(new Entity(0x29, QStringLiteral("Lucida Bright Math Symbol"),
                                        QStringLiteral("plusmn"), QStringLiteral("plusmn"),
                                        QStringLiteral("plusmn"), true, false));
            } else {
                --m_pos;
                box1->addBox(new MO(QStringLiteral("+")));
            }
            try {
                Box* box2 = term();
                if (box2->className() == QLatin1String("MRow")) {
                    while (box2->childrenCount() > 0) {
                        Box* box = box2->removeBox(0);
                        box1->addBox(box);
                    }
                    delete box2;
                } else {
                    box1->addBox(box2);
                }
            } catch (const ParseError&) {
                delete box1;
                throw;
            }
            break;
        }
        case '-': {
            const QChar ch1 = nextChar();
            if (ch1 == '+') {
                box1->addBox(new Entity(0x2A, QStringLiteral("Lucida Bright Math Symbol"),
                                        QStringLiteral("mnplus"), QStringLiteral("mnplus"),
                                        QStringLiteral("mnplus"), true, false));
            } else {
                --m_pos;
                box1->addBox(new MO(QStringLiteral("-"), QStringLiteral("&minus;")));
            }
            try {
                Box* box2 = term();
                if (box2->className() == QLatin1String("MRow")) {
                    while (box2->childrenCount() > 0) {
                        Box* box = box2->removeBox(0);
                        box1->addBox(box);
                    }
                    delete box2;
                } else {
                    box1->addBox(box2);
                }
            } catch (const ParseError&) {
                delete box1;
                throw;
            }
            break;
        }
        default:
            --m_pos;
            return box1;
        }
    }
    return box1;
}

Box* ParserMathText::term()
{
    skipSpaces();
    Box* box1 = nullptr;
    try {
        box1 = factor();
        if (box1->className() != QLatin1String("MRow")) {
            Box* box = new MRow();
            box->addBox(box1);
            box1 = box;
        }
    } catch (const ParseError&) {
        throw;
    }

    while (m_pos < m_source.size()) {
        const QChar ch = nextChar();
        switch (ch.unicode()) {
        case '*': {
            try {
                Box* box2 = factor();
                box1->addBox(new MO(QStringLiteral("*"), QStringLiteral("&times;")));
                if (box2->className() == QLatin1String("MRow")) {
                    while (box2->childrenCount() > 0) {
                        Box* box = box2->removeBox(0);
                        box1->addBox(box);
                    }
                    delete box2;
                } else {
                    box1->addBox(box2);
                }
            } catch (const ParseError&) {
                delete box1;
                throw;
            }
            break;
        }
        case '/': {
            try {
                Box* box2 = factor();
                if (box1->boxAt(0)->className() == QLatin1String("MBrace")) {
                    Box* box = box1->boxAt(0)->removeBox(0);
                    delete box1;
                    box1 = box;
                }
                if (box2->boxAt(0)->className() == QLatin1String("MBrace")) {
                    Box* box = box2->boxAt(0)->removeBox(0);
                    delete box2;
                    box2 = box;
                }
                Box* frac = new MFrac(box1, box2);
                box1 = frac;
                Box* row = new MRow();
                row->addBox(box1);
                box1 = row;
            } catch (const ParseError&) {
                delete box1;
                throw;
            }
            break;
        }
        case '<': {
            QChar ch1 = nextChar();
            Box* box2 = nullptr;
            if (ch1 == '=' || ch1 == '>') {
                try {
                    box2 = factor();
                } catch (const ParseError&) {
                    delete box1;
                    throw;
                }
            } else {
                --m_pos;
                try {
                    box2 = factor();
                } catch (const ParseError&) {
                    delete box1;
                    throw;
                }
            }
            if (ch1 == '=')
                box1->addBox(new MO(QStringLiteral("<="), QStringLiteral("&le;")));
            else if (ch1 == '>')
                box1->addBox(new Entity(0x22, QStringLiteral("Lucida Bright Math Symbol"),
                                        QStringLiteral("NotEqual"), QStringLiteral("NotEqual"),
                                        QStringLiteral("ne"), true, true));
            else
                box1->addBox(new MO(QStringLiteral("<")));

            if (box2->className() == QLatin1String("MRow")) {
                while (box2->childrenCount() > 0) {
                    Box* box = box2->removeBox(0);
                    box1->addBox(box);
                }
                delete box2;
            } else {
                box1->addBox(box2);
            }
            break;
        }
        case '>': {
            const QChar ch1 = nextChar();
            Box* box2 = nullptr;
            if (ch1 == '=') {
                try {
                    box2 = factor();
                } catch (const ParseError&) {
                    delete box1;
                    throw;
                }
            } else {
                --m_pos;
                try {
                    box2 = factor();
                } catch (const ParseError&) {
                    delete box1;
                    throw;
                }
            }
            if (ch1 == '=')
                box1->addBox(new MO(QStringLiteral(">="), QStringLiteral("&ge;")));
            else
                box1->addBox(new MO(QStringLiteral(">")));

            if (box2->className() == QLatin1String("MRow")) {
                while (box2->childrenCount() > 0) {
                    Box* box = box2->removeBox(0);
                    box1->addBox(box);
                }
                delete box2;
            } else {
                box1->addBox(box2);
            }
            break;
        }
        default:
            --m_pos;
            return box1;
        }
    }
    return box1;
}

Box* ParserMathText::factor()
{
    skipSpaces();
    Box* box1 = nullptr;
    try {
        box1 = element();
        if (box1->className() != QLatin1String("MRow")) {
            Box* box = new MRow();
            box->addBox(box1);
            box1 = box;
        }
    } catch (const ParseError&) {
        throw;
    }

    while (m_pos < m_source.size()) {
        const QChar ch = nextChar();
        switch (ch.unicode()) {
        case '^': {
            try {
                Box* box2 = element();
                if (box2->boxAt(0)->className() == QLatin1String("MBrace")) {
                    Box* box = box2->boxAt(0)->removeBox(0);
                    delete box2;
                    box2 = box;
                }
                box1 = new MSubSup(box1, nullptr, box2);
                Box* row = new MRow();
                row->addBox(box1);
                box1 = row;
            } catch (const ParseError&) {
                delete box1;
                throw;
            }
            break;
        }
        case '_': {
            try {
                Box* box2 = element();
                if (box2->boxAt(0)->className() == QLatin1String("MBrace")) {
                    Box* box = box2->boxAt(0)->removeBox(0);
                    delete box2;
                    box2 = box;
                }
                box1 = new MSubSup(box1, box2, nullptr);
                Box* row = new MRow();
                row->addBox(box1);
                box1 = row;
            } catch (const ParseError&) {
                delete box1;
                throw;
            }
            break;
        }
        default:
            --m_pos;
            return box1;
        }
    }
    return box1;
}

Box* ParserMathText::element()
{
    skipSpaces();
    bool bSign = false;
    QChar ch = nextChar();
    if (ch == '-')
        bSign = true;
    else if (ch != '+')
        --m_pos;

    ch = nextChar();
    Box* box1 = nullptr;
    if (ch == '(') {
        try {
            box1 = expression();
            ch = nextChar();
            if (ch != ')') {
                delete box1;
                throw ParseError();
            }
            Box* box = new MBrace(box1);
            box1 = box;
            Box* row = new MRow();
            row->addBox(box1);
            box1 = row;
        } catch (const ParseError&) {
            throw;
        }
    } else {
        --m_pos;
        try {
            box1 = atom();
        } catch (const ParseError&) {
            throw;
        }
    }
    if (bSign) {
        if (box1->className() == QLatin1String("MRow"))
            box1->insertBox(0, new MO(QStringLiteral("-"), QStringLiteral("&minus;")));
    }
    return box1;
}

Box* ParserMathText::atom()
{
    skipSpaces();
    QString st;
    QStringList entities;
    QVector<Box*> arg;
    while (m_pos < m_source.size()) {
        const QChar ch = m_source.at(m_pos);
        if (isAlphaOrDigit(ch)) {
            st += ch;
            entities.append(QString(ch));
            ++m_pos;
        } else if (ch == '\\') {
            ++m_pos;
            const QString ss = entityName();
            if (ss.isEmpty()) {
                throw ParseError();
            }
            const QChar ch1 = nextChar();
            if (ch1 != '\\' && ss.size() > 1) {
                throw ParseError();
            }
            st += ss;
            entities.append(ss);
        } else {
            break;
        }
    }
    if (st.isEmpty())
        throw ParseError();

    if (m_pos < m_source.size()) {
        const QChar ch = nextChar();
        if (ch == '(') {
            skipSpaces();
            bool loop = true;
            while (m_pos < m_source.size() && loop) {
                Box* box1 = nullptr;
                try {
                    box1 = expression();
                    arg.append(box1);
                    box1 = nullptr;
                    const QChar ch2 = nextChar();
                    switch (ch2.unicode()) {
                    case ')':
                        loop = false;
                        break;
                    case ',':
                        break;
                    default:
                        for (Box* b : arg) delete b;
                        arg.clear();
                        throw ParseError();
                    }
                } catch (const ParseError&) {
                    for (Box* b : arg) delete b;
                    arg.clear();
                    delete box1;
                    throw;
                }
            }
            Box* box = function(st, arg);
            Box* row = new MRow();
            row->addBox(box);
            return row;
        }
        --m_pos;
    }

    Box* box = new MRow();
    for (const QString& token : entities) {
        if (token.size() == 1) {
            const QChar ch = token.at(0);
            if (isAlpha(ch) || isSpecialChar(ch))
                box->addBox(new MI(token));
            else if (isDigit(ch))
                box->addBox(new MN(token));
        } else {
            const MathEntity me = m_entities ? m_entities->info(token) : MathEntity();
            if (me.charCode > 0) {
                box->addBox(new Entity(me.charCode, me.fontName, me.entityName,
                                       me.mathmlName, me.latexName, me.isOperator, me.inverted));
            } else {
                delete box;
                throw ParseError();
            }
        }
    }
    return box;
}

Box* ParserMathText::function(const QString& rawName, QVector<Box*>& arg)
{
    const QString fName = rawName.toUpper();
    Box* box = nullptr;
    quint8 symsign = 0;
    if (fName == QLatin1String("SQRT") || fName == QLatin1String("ROOT")) {
        if (arg.size() == 1)
            box = new MRoot(arg[0]);
        else if (arg.size() == 2)
            box = new MRoot(arg[0], arg[1]);
        else
            throwInvalidArgument();
    } else if (fName == QLatin1String("SUM") || fName == QLatin1String("UNI") ||
               fName == QLatin1String("INSEC") || fName == QLatin1String("PROD") ||
               fName == QLatin1String("INT") || fName == QLatin1String("INT2") ||
               fName == QLatin1String("INT3")) {
        if (fName == QLatin1String("SUM")) symsign = 0xAA;
        else if (fName == QLatin1String("UNI")) symsign = 0x7E;
        else if (fName == QLatin1String("PROD")) symsign = 0xA9;
        else if (fName == QLatin1String("INSEC")) symsign = 0x80;
        else if (fName == QLatin1String("INT")) symsign = 0x97;
        else if (fName == QLatin1String("INT2")) symsign = 0xB0;
        else if (fName == QLatin1String("INT3")) symsign = 0xB1;
        if (arg.size() == 1)
            box = new MSymbol(arg[0], nullptr, nullptr, symsign);
        else if (arg.size() == 2)
            box = new MSymbol(arg[0], arg[1], nullptr, symsign);
        else if (arg.size() == 3)
            box = new MSymbol(arg[0], arg[1], arg[2], symsign);
        else
            throwInvalidArgument();
    } else if (fName == QLatin1String("OVER")) {
        if (arg.size() == 1) box = new MOver(arg[0], 1);
        else throwInvalidArgument();
    } else if (fName == QLatin1String("DOVER")) {
        if (arg.size() == 1) box = new MOver(arg[0], 2);
        else throwInvalidArgument();
    } else if (fName == QLatin1String("VEC")) {
        if (arg.size() == 1) box = new MOver(arg[0], 3);
        else throwInvalidArgument();
    } else if (fName == QLatin1String("HAT")) {
        if (arg.size() == 1) box = new MOver(arg[0], 4);
        else throwInvalidArgument();
    } else if (fName == QLatin1String("ARC")) {
        if (arg.size() == 1) box = new MOver(arg[0], 5);
        else throwInvalidArgument();
    } else {
        throw ParseError();
    }
    return box;
}

QString ParserMathText::entityName()
{
    QString st;
    while (m_pos < m_source.size()) {
        const QChar ch = m_source.at(m_pos);
        if (!st.isEmpty() && isSpecialChar(ch))
            break;
        if (isSpecialChar(ch)) {
            st = QString(ch);
            ++m_pos;
            break;
        } else if (isAlpha(ch)) {
            st += ch;
            ++m_pos;
        } else {
            break;
        }
    }
    return st;
}
