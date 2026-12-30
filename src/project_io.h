#pragma once
#include "style_presets.h"
#include "background.h"
#include "animation.h"
#include <QByteArray>
#include <QPointF>

// Schema 16 adds extended motion modes, effect strength and easing. Earlier schemas remain readable.
struct NativeProject {
    QString text;
    QFont font=QFont("DejaVu Sans",12,QFont::Bold);
    MeshOptions geometry;
    SurfaceLook look{QColor("#37b9d1"),QColor("#278399"),QColor("#309eb5"),QColor("#37b9d1"),
                     QColor("#080a0d"),QColor("#ffd64a"),SurfaceFinish::Classic};
    LightingRig lighting=defaultLighting();
    BackgroundSettings backdrop;
    AnimationSettings animation;
    QVector3D angles{15,-25,0},fitAngles{15,-25,0};
    float zoom=1;
    QPointF pan;
};
QByteArray encodeNativeProject(const NativeProject &project);
QByteArray nativeProjectState(const NativeProject &project);
bool decodeNativeProject(const QByteArray &data,NativeProject &project,QString &error);
bool readNativeProject(const QString &path,NativeProject &project,QString &error);
bool writeNativeProject(const QString &path,const NativeProject &project,QString &error);
int nativeProjectTest();

