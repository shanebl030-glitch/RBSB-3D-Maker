#pragma once
#include <QByteArray>
#include <QImage>
#include <QStringList>
#include <QMetaType>
#include <array>

constexpr int TextureCount=4;
constexpr int MaxTextureSide=2048;
constexpr int MaxTextureBytes=3*1024*1024;
struct SurfaceTexture {
    QString name;
    QByteArray png, digest;
    QImage image;
    bool enabled=false, tint=false;
    int scale=100, rotation=0, offsetX=0, offsetY=0, bump=0;
    bool active() const {return enabled&&!image.isNull();}
    bool operator==(const SurfaceTexture &o)const{
        return name==o.name&&digest==o.digest&&enabled==o.enabled&&tint==o.tint&&scale==o.scale&&
            rotation==o.rotation&&offsetX==o.offsetX&&offsetY==o.offsetY&&bump==o.bump;
    }
    bool operator!=(const SurfaceTexture &o)const{return !(*this==o);}
};
// An assigned but empty texture explicitly suppresses the artwork-wide
// texture. An unassigned override follows the selected surface's default.
struct TextureOverride {
    bool assigned=false;
    SurfaceTexture texture;
    bool operator==(const TextureOverride &o)const{
        return assigned==o.assigned&&(!assigned||texture==o.texture);
    }
    bool operator!=(const TextureOverride &o)const{return !(*this==o);}
};
Q_DECLARE_METATYPE(TextureOverride)
using TextureSet=std::array<SurfaceTexture,TextureCount>;
QStringList texturePresetNames();
bool importSurfaceTexture(const QString &path,SurfaceTexture &texture,QString &error);
bool makeSurfaceTexture(const QImage &input,const QString &name,SurfaceTexture &texture,QString &error);
bool decodeTexturePng(const QByteArray &png,const QString &name,SurfaceTexture &texture,QString &error);
bool makeTexturePreset(int index,SurfaceTexture &texture,QString &error);
int textureTest();

