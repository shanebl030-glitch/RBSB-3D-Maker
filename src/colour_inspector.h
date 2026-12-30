#pragma once
#include <QWidget>
#include <QColor>
#include <array>
class QComboBox;
class QSpinBox;
class QLineEdit;
class QLabel;
class SaturationValueField;
class HueField;

enum class ColourTarget { Front, Sides, Bevel, Back, Background, GradientEnd, All, Count };

class ColourInspector final : public QWidget {
    Q_OBJECT
public:
    explicit ColourInspector(QWidget *parent=nullptr);
    QColor colour(ColourTarget target)const;
    void setColour(ColourTarget target,const QColor &colour);
    void selectTarget(ColourTarget target);
    void setSurfaceEditingEnabled(bool enabled);
    bool checkControls();
signals:
    void colourEdited(int target,const QColor &colour);
private:
    QComboBox *targets,*mode;
    QLineEdit *hex;
    QLabel *sample;
    SaturationValueField *plane;
    HueField *hueStrip;
    std::array<QSpinBox*,3> channels;
    std::array<QLabel*,3> channelLabels;
    std::array<QColor,int(ColourTarget::Count)> colours;
    std::array<int,int(ColourTarget::Count)> hues{};
    bool syncing=false, surfaceEditingEnabled=true;
    int active()const;
    void refresh();
    void apply(const QColor &colour,int rememberedHue=-1);
    void channelsChanged();
};

