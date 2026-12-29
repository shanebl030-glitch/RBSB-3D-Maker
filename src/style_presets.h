#pragma once
#include "mesh.h"
#include <QColor>
#include <QDialog>
#include <QImage>
#include <QList>
#include <QVector3D>
class QButtonGroup;
class QComboBox;
class QPushButton;

enum class SurfaceFinish { Classic, StudioMetal, Gradient, Iridescent, Gloss };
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
};
const QList<StylePreset> &stylePresets();
QStringList surfaceFinishNames();
QFont presetFont(const StylePreset &p);
MeshOptions presetMesh(const StylePreset &p);

class TemplateGallery final : public QDialog {
public:
    TemplateGallery(QWidget *parent,const QList<QImage> &previews);
    int selected() const;
    int textMode() const;
    bool checkControls();
private:
    QButtonGroup *cards=nullptr;
    QComboBox *mode=nullptr;
    QPushButton *apply=nullptr;
};
