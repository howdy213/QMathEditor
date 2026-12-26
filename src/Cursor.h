#pragma once

#include <QPoint>
#include <QString>

#include "Box.h"

class MathEditWidget;

class Cursor
{
public:
    explicit Cursor(MathEditWidget* widget = nullptr);

    void setRoot(Box* box) { m_root = box; }
    Box* root() const { return m_root; }
    void setBox(Box* box) { m_current = box; }
    Box* box() const { return m_current; }
    void setEndBox(bool b) { m_endBox = b; }
    bool isEndBox() const { return m_endBox; }

    int index() const;
    Box* parent() const;
    bool isTemplate() const;
    int childrenCount() const;
    QString className() const;

    bool moveLeft();
    bool moveRight();
    bool moveUp();
    bool moveDown();
    void moveInPoint(int cx, int cy);

    void showCaret();
    void hideCaret();
    void destroyCaret();

    QPoint caretPos() const;
    int caretHeight() const;

private:
    Box* moveRightBox(Box* box);
    Box* moveLeftBox(Box* box);
    Box* moveRightInBox(Box* box);
    Box* moveLeftInBox(Box* box);
    Box* moveUpBox(Box* box);
    Box* moveDownBox(Box* box);
    Box* moveInBox(int cx, int cy, Box* box);

    Box* m_root = nullptr;
    MathEditWidget* m_widget = nullptr;
    Box* m_current = nullptr;
    bool m_endBox = true;
};
