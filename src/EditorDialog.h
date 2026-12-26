#pragma once

#include <QDialog>
#include <QStringList>

class MathEditWidget;
class PaletteButton;
class QComboBox;
class QLineEdit;
class QCheckBox;

class EditorDialog : public QDialog
{
    Q_OBJECT
public:
    explicit EditorDialog(QWidget* parent = nullptr);
    ~EditorDialog() override;

protected:
    void showEvent(QShowEvent* event) override;

private:
    enum ButtonId {
        BtnEquation,
        BtnBrace,
        BtnCoreData,
        BtnSum,
        BtnProd,
        BtnFunction,
        BtnIntegral,
        BtnDerivative,
        BtnPbyq,
        BtnMatrix,
        BtnVector,
        BtnArrows,
        BtnUpperGreek,
        BtnLowerGreek
    };

    void initToolbarEntity();
    void onPaletteSelected(ButtonId id, int index);
    PaletteButton* makePalette(const QString& image, int imageWidth, int cols,
                               const QString& tooltip, int x, int y, ButtonId id);
    void onParser();
    void onSaveFile();
    void onOpenFile();
    void onCredit();
    void onResetCopyOptions();

    MathEditWidget* m_editor = nullptr;
    QComboBox* m_fontSizeList = nullptr;
    QLineEdit* m_formulaText = nullptr;
    QCheckBox* m_copyMathML = nullptr;
    QCheckBox* m_copyImage = nullptr;
    bool m_firstShow = true;

    QStringList m_lowerGreek;
    QStringList m_upperGreek;
    QStringList m_stdOp;
    QStringList m_geoOp;
    QStringList m_arrOp;
    QStringList m_dotOp;
    QStringList m_moreSym;
};
