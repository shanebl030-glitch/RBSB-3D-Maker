#pragma once
#include "textures.h"
#include <QColor>
// The primary colour is still SurfaceLook::background, maintaining existing projects.
enum class BackgroundMode { Solid, Linear, Radial, Image };
enum class BackgroundFit { Fit, Fill, Stretch };
constexpr int MaxBackgroundSide=4096, MaxBackgroundBytes=12*1024*1024;
struct BackgroundSettings {
    BackgroundMode mode=BackgroundMode::Solid;
    QColor secondary=QColor("#394f69");
    int angle=90, centerX=50, centerY=50, radius=100, opacity=100;
    BackgroundFit fit=BackgroundFit::Fill;
    SurfaceTexture image;
    bool operator==(const BackgroundSettings &o)const {
        return mode==o.mode&&secondary==o.secondary&&angle==o.angle&&centerX==o.centerX&&centerY==o.centerY&&radius==o.radius&&opacity==o.opacity&&fit==o.fit&&image==o.image;
    }
};
bool importBackgroundImage(const QString &path,SurfaceTexture &out,QString &error);
bool decodeBackgroundPng(const QByteArray &png,const QString &name,SurfaceTexture &out,QString &error);
QByteArray backgroundGLSL();
