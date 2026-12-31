#pragma once
#include "lighting.h"
#include "animation.h"
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QMatrix4x4>
#include <QSize>

// A bounded, full-artwork, orthographic screen-space AO prepass. Geometry is
// reprojected into one common map, independent of canvas pan/zoom/export tiles.
// The final material shader reuses that map even for mirrored artwork.
class AmbientOcclusionRenderer final : protected QOpenGLFunctions_3_3_Core {
public:
    bool initialize(QString &error);
    void destroy();
    bool prepare(QOpenGLBuffer &buffer,int count,QVector3D minCorner,QVector3D maxCorner,
                 QVector3D pose,quint64 meshVersion,const AmbientOcclusionSettings &settings,int maxSide,const QVector<MotionDraw> &draws={});
    void bind(QOpenGLShaderProgram &program,const AmbientOcclusionSettings &settings);
    void unbind();
    static const char *materialGLSL();
private:
    bool allocate(QSize size);
    QOpenGLVertexArrayObject vao;
    QOpenGLShaderProgram geometryProgram,estimateProgram,blurProgram;
    GLuint fbo[3]{},textures[3]{},depthBuffer=0;
    QSize mapSize;
    bool initialized=false,available=false,ready=false;
    quint64 cachedMesh=0;
    QVector3D cachedPose;
    int cachedRadius=0,cachedSide=0;
    QMatrix4x4 clipMatrix;
    float worldPixel=1,depthSpan=1;
};
