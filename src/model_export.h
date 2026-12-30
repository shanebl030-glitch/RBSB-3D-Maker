#pragma once
#include "mesh.h"
#include "style_presets.h"
#include <QDialog>
#include <functional>
#include <array>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QDialogButtonBox;

enum class ModelFormat { ThreeMF, STL, OBJ, PLY, Blend };
struct ModelExportOptions {
    ModelFormat format=ModelFormat::ThreeMF;
    MeshQuality quality=MeshQuality::High;
    double widthMm=100;
    bool upright=false;
};
struct ModelMaterial {
    QColor colour;
    float roughness=.35f,metallic=0,transmission=0,ior=1.45f;
};
struct ModelTriangle {
    std::array<quint32,3> v{};
    std::array<QVector3D,3> normals{};
    quint32 material=0;
};
struct ModelPart {
    QString name;
    std::vector<QVector3D> vertices;
    std::vector<ModelTriangle> faces;
};
struct ExportModel {
    std::vector<ModelMaterial> materials;
    std::vector<ModelPart> parts;
    QVector3D dimensions;
    size_t triangles=0,openEdges=0,badEdges=0,discarded=0;
    bool overlappingPartsPossible=false;
    bool closed()const{return openEdges==0&&badEdges==0;}
};
QString modelExtension(ModelFormat format);
QString modelFilter(ModelFormat format);
bool prepareExportModel(const MeshResult &mesh,const MeshOptions &geometry,const SurfaceLook &look,
                        const ModelExportOptions &options,ExportModel &out,QString &error);
using ModelProgress=std::function<bool(const QString&)>;
bool writeExportModel(const ExportModel &model,const ModelExportOptions &options,const QString &path,
                      QString &error,const ModelProgress &progress={},QString *sidecar=nullptr);
int modelExportTest(const QString &directory,bool blenderRequired);

class ModelExportDialog final:public QDialog {
public:
    explicit ModelExportDialog(QWidget *parent);
    ModelExportOptions options()const;
private:
    QComboBox *format=nullptr,*mesh=nullptr,*orientation=nullptr;
    QDoubleSpinBox *width=nullptr;
    QLabel *details=nullptr;
    QDialogButtonBox *buttons=nullptr;
    void refresh();
};
