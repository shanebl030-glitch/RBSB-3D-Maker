#pragma once
#include <QByteArray>
#include <QImage>
#include <QStringList>
#include <array>

constexpr int TextureCount=4;
constexpr int MaxTextureSide=2048;
constexpr int MaxTextureBytes=3*1024*1024;
struct SurfaceTexture {
    QString name;
    QByteArray png, digest;
    QImage image;
    bool enabled=false;
    int scale=100, rotation=0, offsetX=0, offsetY=0, bump=0;
    bool active() const {return enabled&&!image.isNull();}
};
using TextureSet=std::array<SurfaceTexture,TextureCount>;
QStringList texturePresetNames();
bool importSurfaceTexture(const QString &path,SurfaceTexture &texture,QString &error);
bool makeSurfaceTexture(const QImage &input,const QString &name,SurfaceTexture &texture,QString &error);
bool decodeTexturePng(const QByteArray &png,const QString &name,SurfaceTexture &texture,QString &error);
bool makeTexturePreset(int index,SurfaceTexture &texture,QString &error);
int textureTest();
