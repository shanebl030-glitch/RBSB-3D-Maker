#include "background.h"
#include "practice.h"
#include <QBuffer>
#include <QColorSpace>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <algorithm>
namespace {
bool valid(QSize s,int side,qint64 pixels){return s.width()>0&&s.height()>0&&s.width()<=side&&s.height()<=side&&qint64(s.width())*s.height()<=pixels;}
void assign(SurfaceTexture &out,const QImage &im,const QByteArray &png,const QString &name){
    out=SurfaceTexture{};out.image=im.convertToFormat(QImage::Format_RGBA8888);
    out.png=png;out.digest=QCryptographicHash::hash(png,QCryptographicHash::Sha256);
    out.name=name.left(200);out.enabled=true;
}
QByteArray encode(const QImage &im){QByteArray b;QBuffer buf(&b);buf.open(QIODevice::WriteOnly);if(!im.save(&buf,"PNG"))return {};return b;}
}
bool importBackgroundImage(const QString &path,SurfaceTexture &out,QString &error){
    error.clear();if(!Practice::mayRead(path,error))return false;
    QFile f(path);if(!f.open(QIODevice::ReadOnly)){error=f.errorString();return false;}
    if(f.size()<=0||f.size()>64ll*1024*1024){error="Choose a raster image no larger than 64 MiB.";return false;}
    QImageReader reader(&f);reader.setAutoTransform(true);const auto fmt=reader.format().toLower();
    if(fmt!="png"&&fmt!="jpg"&&fmt!="jpeg"&&fmt!="bmp"&&fmt!="webp"&&fmt!="tif"&&fmt!="tiff"){error="Choose PNG, JPEG, BMP, WebP or TIFF.";return false;}
    if(!valid(reader.size(),8192,33554432)){error="Background source must be at most 8192 pixels per side and 32 megapixels.";return false;}
    auto im=reader.read();if(im.isNull()){error=reader.errorString();return false;}
    if(im.colorSpace().isValid()&&im.colorSpace()!=QColorSpace(QColorSpace::SRgb))im.convertToColorSpace(QColorSpace(QColorSpace::SRgb));
    if(im.width()>MaxBackgroundSide||im.height()>MaxBackgroundSide)im=im.scaled(MaxBackgroundSide,MaxBackgroundSide,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    im=im.convertToFormat(QImage::Format_RGBA8888);auto png=encode(im);
    while(png.size()>MaxBackgroundBytes&&std::max(im.width(),im.height())>64){
        im=im.scaled(std::max(1,im.width()*3/4),std::max(1,im.height()*3/4),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);png=encode(im);
    }
    if(png.isEmpty()||png.size()>MaxBackgroundBytes){error="Unable to embed background within 12 MiB.";return false;}
    assign(out,im,png,QFileInfo(path).fileName());return true;
}
bool decodeBackgroundPng(const QByteArray &png,const QString &name,SurfaceTexture &out,QString &error){
    error.clear();if(png.isEmpty()||png.size()>MaxBackgroundBytes){error="Invalid background asset size.";return false;}
    QBuffer buf;buf.setData(png);buf.open(QIODevice::ReadOnly);QImageReader reader(&buf,"png");
    if(!valid(reader.size(),MaxBackgroundSide,qint64(MaxBackgroundSide)*MaxBackgroundSide)){error="Invalid background dimensions.";return false;}
    const auto im=reader.read();if(im.isNull()||!valid(im.size(),MaxBackgroundSide,qint64(MaxBackgroundSide)*MaxBackgroundSide)){error="Invalid background PNG.";return false;}
    assign(out,im,png,name);return true;
}
QByteArray backgroundGLSL(){return R"(
uniform int bgMode,bgFit;
uniform vec3 background,bgSecondary;
uniform vec4 bgMap;
uniform vec2 bgFullSize,bgDirection,bgCenter,bgImageSize;
uniform float bgRadius,bgOpacity;
uniform sampler2D bgImage;
vec3 canvasColour(){
    if(bgMode==0)return background;
    vec2 uv=bgMap.xy+gl_FragCoord.xy*bgMap.zw;
    if(bgMode==1){
        vec2 pos=(uv-.5)*bgFullSize;
        float extent=dot(abs(bgDirection),bgFullSize);
        float t=.5+dot(pos,bgDirection)/max(extent,1.0);
        return mix(background,bgSecondary,clamp(t,0.0,1.0));
    }
    if(bgMode==2){
        vec2 fromCenter=(uv-bgCenter)*bgFullSize;
        vec2 farthest=max(bgCenter,1.0-bgCenter)*bgFullSize;
        float t=clamp(length(fromCenter)/max(length(farthest)*bgRadius,1.0),0.0,1.0);
        return mix(background,bgSecondary,t*t*(3.0-2.0*t));
    }
    if(bgMode==3){
        vec2 tex=uv;
        if(bgFit!=2){
            vec2 ratios=bgFullSize/bgImageSize;
            float scale=bgFit==0?min(ratios.x,ratios.y):max(ratios.x,ratios.y);
            tex=(uv-.5)*bgFullSize/(bgImageSize*scale)+.5;
            if(any(lessThan(tex,vec2(0.0)))||any(greaterThan(tex,vec2(1.0))))return background;
        }
        vec4 im=texture(bgImage,tex);
        return background*(1.0-im.a*bgOpacity)+im.rgb*bgOpacity;
    }
    return background;
}
)";}
