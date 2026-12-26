#include "AboutDialog.h"
#include "Palette.h"

#include <QLabel>
#include <QPushButton>

namespace {
int ax(int dlu) { return qRound(dlu * 1.5); }
int ay(int dlu) { return qRound(dlu * 1.625); }
} // namespace

AboutDialog::AboutDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("About QMathEditor"));
    setFixedSize(ax(297), ay(78));
    setFont(QFont(QStringLiteral("MS Shell Dlg 2"), 8));

    auto* logo = new QLabel(this);
    logo->setGeometry(ax(7), ay(14), ax(109), ay(42));
    logo->setPixmap(QPixmap::fromImage(loadImageResource(QStringLiteral("logo.bmp"))));
    logo->setAlignment(Qt::AlignCenter);
    logo->setStyleSheet(QStringLiteral("QLabel { border: 1px solid #808080; background: white; }"));

    auto* text1 = new QLabel(QStringLiteral("Mathematcal Formual Editor\nVersion 1.1"), this);
    text1->setGeometry(ax(126), ay(10), ax(95) + 20, 32);
    text1->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    auto* text2 = new QLabel(QStringLiteral("Written by vunh@vnschool.net\nToolbar button source code was taken from\nwt@umsicht.fhg.de with some improvement\nUpdated by howdy213"), this);
    text2->setGeometry(ax(126), ay(30), ax(164), ay(41));
    text2->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    auto* ok = new QPushButton(QStringLiteral("OK"), this);
    ok->setGeometry(ax(240), ay(7), ax(50), ay(14));
    ok->setDefault(true);
    ok->setAutoDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
}
