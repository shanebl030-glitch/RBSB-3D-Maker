#pragma once
#include "mesh.h"
#include "lighting.h"
#include <QColor>
#include <QDialog>
#include <QImage>
#include <QList>
#include <QVector3D>
class QButtonGroup;
class QComboBox;
class QPushButton;
class QLineEdit;
class QGridLayout;
class QScrollArea;
class QLabel;

enum class SurfaceFinish { Classic, StudioMetal, Gradient, Iridescent, Gloss, SatinMetal, Matte };
struct SurfaceLook {
    QColor front, sides, bevel, back, background, gradientEnd;
    SurfaceFinish finish=SurfaceFinish::Classic;
};
struct StylePreset {
    QString name, sample, family;
    bool bold=true, italic=false;
    int depth=22, profile=2, width=24;
    QVector3D angles;
    SurfaceLook look;
    LightingRig lighting=defaultLighting();
    QString subtitleFamily;
    int subtitleSize=17, lineSpacing=100;

};
const QList<StylePreset> &stylePresets();
QStringList surfaceFinishNames();
QString presetCategory(const StylePreset &p);
QFont presetFont(const StylePreset &p);
MeshOptions presetMesh(const StylePreset &p);
std::vector<TextStyleRun> presetRuns(const StylePreset &p);

class TemplateGallery final : public QDialog {
public:
    TemplateGallery(QWidget *parent,const QList<QImage> &previews);
    int selected() const;
    int textMode() const;
    bool checkControls();
private:
    QButtonGroup *cards=nullptr;
    QComboBox *mode=nullptr,*category=nullptr;
    QLineEdit *search=nullptr;
    QGridLayout *grid=nullptr;
    QScrollArea *scroll=nullptr;
    QLabel *count=nullptr,*empty=nullptr;
    int visibleCount=0;
    void filter();
    QPushButton *apply=nullptr;
};
