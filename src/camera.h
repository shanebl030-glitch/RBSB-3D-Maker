#pragma once
#include <QMatrix4x4>
#include <QVector3D>
#include <QSize>
#include <QPointF>
#include <QRect>
#include "lighting.h"

// Current orientation sets the model transform and clipping only.
// Fit orientation is the last explicit fit (or document/reset angle).
// It determines the orthographic scale independently of camera orbit.
struct CameraFrame {
    QMatrix4x4 model,projection;
    float halfHeight=1;
    float pixelsPerUnit=1;
    QMatrix4x4 reflectionModel;
    float reflectionLowY=0,reflectionSpan=1;
};
CameraFrame makeCameraFrame(QVector3D minCorner,QVector3D maxCorner,
                            QVector3D angles,QVector3D fitAngles,QSize pixels,float zoom,QPointF pan={},const ReflectionSettings &reflection={});
// Maps a top-left pixel tile of the full output into its own clip space.
QMatrix4x4 exportTileProjection(QSize output,QRect tile);
int cameraMathTest();

