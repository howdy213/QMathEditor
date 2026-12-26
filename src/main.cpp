#include "EditorDialog.h"

#include <QApplication>
#include <QFile>
#include <QFontDatabase>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("QMathEditor"));
    app.setApplicationVersion(QStringLiteral("1.0"));

    QFile fontFile(QStringLiteral(":/fonts/lmath1.TTF"));
    if (fontFile.open(QIODevice::ReadOnly))
        QFontDatabase::addApplicationFontFromData(fontFile.readAll());

    EditorDialog dlg;
    dlg.show();
    return app.exec();
}
