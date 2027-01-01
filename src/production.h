#pragma once
#include "project_io.h"
#include "image_export.h"
#include "animation_export.h"
#include <QImage>
#include <QUuid>
#include <functional>

constexpr qint64 ProductionMaxBytes=96ll*1024*1024;
constexpr int ProductionMaxScenes=8,ProductionMaxLayers=12,ProductionMaxDurationMs=60000;
enum class SceneTransition { Cut, Crossfade, FadeThroughBlack, SlideLeft };
struct ObjectTransform {
    int x=0,y=0,z=0,width=100,height=100,depth=100,rx=0,ry=0,rz=0;
    QMatrix4x4 matrix() const;
    bool valid() const;
};
struct ProductionLayer {
    QString name="Artwork";
    bool visible=true,locked=false;
    ObjectTransform transform;
    NativeProject art;
};
struct ProductionScene {
    QString name="Scene 1";
    int durationMs=4000,transitionMs=0;
    SceneTransition transition=SceneTransition::Cut; // to next scene, overlapping outgoing tail
    NativeProject environment;
    QVector<ProductionLayer> layers;
    QUuid id=QUuid::createUuid();
    quint64 revision=0; // transient render cache identity
    void touch();
};
struct Production {
    int fps=30;
    QVector<ProductionScene> scenes;
};
struct ProductionPosition { int first=0,second=-1,firstMs=0,secondMs=0;double blend=0;SceneTransition transition=SceneTransition::Cut; };
void setProductionText(NativeProject &art,const QString &text);
Production newProduction(const NativeProject &source);
ProductionScene newProductionScene(const NativeProject &source,const QString &name);
int productionFrameCount(const Production &p);
ProductionPosition productionPosition(const Production &p,int frame);
// The scene a frame belongs to for editing: in a transition, the incoming one.
int productionSceneAt(const Production &p,int frame);
// A time within that scene, and the frame at such a time. The time is limited
// to the frames that belong to the scene.
double productionSceneTime(const Production &p,int frame);
int productionFrameAt(const Production &p,int scene,double ms);
// The same for the whole length of the scene, including the part where the
// next scene already comes in and that productionSceneAt() gives to the next.
double productionTimeIn(const Production &p,int scene,int frame);
int productionFrameIn(const Production &p,int scene,double ms);
// Where the next scene starts to come in, in the time of this scene.
double productionTail(const Production &p,int scene);
// The first frame that shows only this scene, after any transition into it.
int productionSceneFrame(const Production &p,int scene);
bool validProduction(const Production &p,QString &error);
QByteArray encodeProduction(const Production &p);
// Everything encodeProduction() saves, with a fingerprint in place of each
// image and SVG. Two productions have equal states exactly when their files
// would be equal, without the cost of encoding large images.
QByteArray productionState(const Production &p);
// Reports the memory of each image and SVG. Shared assets report the same key.
void productionAssets(const Production &p,const std::function<void(const void *key,qint64 bytes)> &use);
bool decodeProduction(const QByteArray &data,Production &p,QString &error);
// `data` must be the validated output of encodeProduction().
bool writeProductionData(const QString &path,const QByteArray &data,QString &error);
bool saveProduction(const QString &path,const Production &p,QString &error);
bool loadProduction(const QString &path,Production &p,QString &error);
AnimationSettings productionExportSettings(const Production &p);
AnimationSample productionSample(const AnimationSettings &a,int ms);
QImage transitionImage(const QImage &a,const QImage &b,double blend,SceneTransition transition);
using ProductionSceneRenderer=std::function<QImage(const ProductionScene &,int,const RasterOptions &,QString&)>;
QImage renderProductionFrame(const Production &p,int frame,const RasterOptions &o,const ProductionSceneRenderer &render,QString &error);
// Memory for images that only Undo and Redo use. Changed only by checks.
extern qint64 productionHistoryLimit;
// Call after every change, Undo and Redo. Keeps `steps` Undo steps, and of both
// lists the steps nearest to `current` whose images, not counting those
// `current` uses, fit in `bytes` together. The nearest step of each list (its
// last) always stays, even if it is larger, so the last action can be reversed.
void trimProductionHistory(QVector<Production> &undo,QVector<Production> &redo,const Production &current,int steps,qint64 bytes);
int productionTest();
