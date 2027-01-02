#include "textures.h"
#include "practice.h"
#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QColorSpace>
#include <QCryptographicHash>
#include <QDebug>
#include <QTemporaryDir>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {
constexpr qint64 MaxImportBytes=32*1024*1024;
constexpr qint64 MaxSourcePixels=16*1024*1024;
bool allowedSize(QSize s,int maxSide,qint64 maxPixels){
    return s.isValid()&&s.width()>0&&s.height()>0&&s.width()<=maxSide&&s.height()<=maxSide&&
        qint64(s.width())*s.height()<=maxPixels;
}
QByteArray encodePng(const QImage &im){
    QByteArray bytes;QBuffer buf(&bytes);
    if(!buf.open(QIODevice::WriteOnly)||!im.save(&buf,"PNG"))return {};
    return bytes;
}
void assign(SurfaceTexture &t,const QImage &image,const QByteArray &png,const QString &name){
    t.image=image;t.png=png;t.digest=QCryptographicHash::hash(png,QCryptographicHash::Sha256);
    t.name=name.left(200);t.enabled=true;
}
float hash(int x,int y){
    uint32_t v=uint32_t(x)*374761393u+uint32_t(y)*668265263u;
    v=(v^(v>>13))*1274126177u;return float((v^(v>>16))&65535u)/65535.f;
}
float mixf(float a,float b,float t){return a+(b-a)*t;}
float noise(float x,float y,int nx,int ny){
    x*=nx;y*=ny;int ix=int(std::floor(x)),iy=int(std::floor(y));
    float a=x-ix,b=y-iy;a=a*a*(3-2*a);b=b*b*(3-2*b);
    auto h=[&](int u,int v){return hash((u%nx+nx)%nx,(v%ny+ny)%ny);};
    return mixf(mixf(h(ix,iy),h(ix+1,iy),a),mixf(h(ix,iy+1),h(ix+1,iy+1),a),b);
}
float fbm(float x,float y,int nx,int ny){
    return noise(x,y,nx,ny)*.55f+noise(x,y,nx*2,ny*2)*.28f+noise(x,y,nx*4,ny*4)*.12f+
        noise(x,y,nx*8,ny*8)*.05f;
}
QRgb colour(float r,float g,float b){
    auto c=[](float v){return std::clamp(int(std::round(v)),0,255);};
    return qRgb(c(r),c(g),c(b));
}
}
QStringList texturePresetNames(){return {"Warm wood","Brushed steel","White marble","Carbon fibre","Natural stone"};}
bool makeSurfaceTexture(const QImage &input,const QString &name,SurfaceTexture &texture,QString &error){
    error.clear();
    if(input.isNull()||!allowedSize(input.size(),4096,MaxSourcePixels)){error="Texture exceeds the supported image dimensions.";return false;}
    QImage im=input;
    if(im.colorSpace().isValid()&&im.colorSpace()!=QColorSpace(QColorSpace::SRgb))im.convertToColorSpace(QColorSpace(QColorSpace::SRgb));
    im=im.convertToFormat(QImage::Format_RGBA8888);
    if(im.width()>MaxTextureSide||im.height()>MaxTextureSide)im=im.scaled(MaxTextureSide,MaxTextureSide,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    // Keep each embedded asset bounded. Downsize gradually if the compressed
    // image is especially noisy, preserving proportions and alpha.
    QByteArray png=encodePng(im);
    while(png.size()>MaxTextureBytes&&std::max(im.width(),im.height())>64){
        const QSize next(std::max(1,im.width()*3/4),std::max(1,im.height()*3/4));
        im=im.scaled(next,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);png=encodePng(im);
    }
    if(png.isEmpty()||png.size()>MaxTextureBytes){error="Unable to encode texture within the 3 MiB embedded asset limit.";return false;}
    assign(texture,im,png,name);return true;
}
bool importSurfaceTexture(const QString &path,SurfaceTexture &texture,QString &error){
    error.clear();if(!Practice::mayRead(path,error))return false;
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    if(file.size()<=0||file.size()>MaxImportBytes){error="Texture files must be 32 MiB or smaller.";return false;}
    QImageReader reader(&file);
    reader.setAutoTransform(true);
    // Raster-only import. Never follow file references or load SVG/XML.
    const auto fmt=reader.format().toLower();
    if(fmt!="png"&&fmt!="jpg"&&fmt!="jpeg"&&fmt!="bmp"&&fmt!="webp"&&fmt!="tiff"&&fmt!="tif"){
        error="Choose a supported raster image (PNG, JPEG, BMP, WebP or TIFF).";return false;
    }
    if(!allowedSize(reader.size(),4096,MaxSourcePixels)){error="Texture source must be at most 4096 pixels per side and 16 megapixels.";return false;}
    const auto image=reader.read();
    if(image.isNull()){error=reader.errorString();return false;}
    return makeSurfaceTexture(image,QFileInfo(path).fileName(),texture,error);
}
bool decodeTexturePng(const QByteArray &png,const QString &name,SurfaceTexture &texture,QString &error){
    error.clear();
    if(png.isEmpty()||png.size()>MaxTextureBytes){error="Embedded texture exceeds its size limit.";return false;}
    QBuffer buffer;buffer.setData(png);buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer,"png");
    if(!allowedSize(reader.size(),MaxTextureSide,qint64(MaxTextureSide)*MaxTextureSide)){error="Invalid embedded PNG dimensions.";return false;}
    const auto image=reader.read();
    if(image.isNull()||!allowedSize(image.size(),MaxTextureSide,qint64(MaxTextureSide)*MaxTextureSide)){error="Invalid embedded PNG texture.";return false;}
    assign(texture,image.convertToFormat(QImage::Format_RGBA8888),png,name);return true;
}
bool makeTexturePreset(int index,SurfaceTexture &texture,QString &error){
    const auto names=texturePresetNames();
    if(index<0||index>=names.size()){error="Unknown texture preset.";return false;}
    constexpr int size=512;
    constexpr float pi=3.14159265358979323846f;
    QImage im(size,size,QImage::Format_RGB32);
    for(int y=0;y<size;++y){
        auto *row=reinterpret_cast<QRgb*>(im.scanLine(y));
        for(int x=0;x<size;++x){
            const float u=float(x)/size,v=float(y)/size,n=fbm(u,v,5,5);
            float a=0;
            switch(index){
            case 0:{
                float warp=fbm(u,v,3,12);
                float bands=.5f+.5f*std::sin(2*pi*(v*17+warp*.85f));
                float fine=noise(u,v,16,100),dark=std::pow(bands,6.f);
                a=38*n+25*fine-48*dark;
                row[x]=colour(131+a,75+a*.75f,36+a*.6f);break;
            }
            case 1:{
                float streak=noise(u,v,3,190)*.7f+noise(u,v,18,256)*.3f;
                a=85*(streak-.5f)+18*(n-.5f);
                row[x]=colour(145+a,150+a,157+a);break;
            }
            case 2:{
                float veins=std::abs(std::sin(2*pi*(u*2+v+n*.70f)));
                float dark=std::exp(-veins*veins*35.f)*.78f+std::exp(-veins*veins*6.f)*.12f;
                a=25*(n-.5f)-105*dark;
                row[x]=colour(233+a,230+a,224+a*.88f);break;
            }
            case 3:{
                float tx=u*16,ty=v*16;int ix=int(tx),iy=int(ty);
                float fx=tx-ix,fy=ty-iy;
                bool across=((ix+iy)&1)==0;float strand=across?fy:fx;
                float edge=std::min({fx,1-fx,fy,1-fy});
                a=18+62*std::sin(pi*strand)*std::sin(pi*strand)+9*std::sin(2*pi*strand*6);
                a*=std::clamp(edge*13.f,.35f,1.f);
                row[x]=colour(a,a+3,a+7);break;
            }
            default:{
                float grit=noise(u,v,90,90),grain=noise(u,v,200,200);
                float pit=std::pow(std::max(0.f,1.f-grit*2.f),3.f);
                a=80*(n-.5f)+38*(grain-.5f)-42*pit;
                row[x]=colour(142+a,138+a,130+a*.9f);break;
            }
            }
        }
    }
    return makeSurfaceTexture(im,names[index],texture,error);
}
int textureTest(){
    auto fail=[](const QString &what){qCritical()<<"Texture test failed:"<<what;return 1;};
    QString error;SurfaceTexture t;QByteArray previous;
    for(int i=0;i<texturePresetNames().size();++i){
        if(!makeTexturePreset(i,t,error)||!t.active()||t.png.size()>MaxTextureBytes||t.digest==previous)return fail("preset: "+error);
        previous=t.digest;SurfaceTexture reopened;
        if(!decodeTexturePng(t.png,t.name,reopened,error)||reopened.digest!=t.digest||
           reopened.image!=t.image)return fail("embedded PNG round trip");
    }
    const auto digest=t.digest;
    if(decodeTexturePng("not png","bad",t,error)||t.digest!=digest)return fail("damaged PNG replaced asset");
    QTemporaryDir dir;if(!dir.isValid())return fail("temp directory");
    const auto p=dir.filePath("source.png");
    QImage source(121,71,QImage::Format_RGBA8888);source.fill(QColor(230,75,115,122));
    if(!source.save(p)||!importSurfaceTexture(p,t,error)||t.image.size()!=source.size()||t.image.pixelColor(0,0)!=source.pixelColor(0,0))
        return fail("raster import with alpha: "+error);
    const auto bad=dir.filePath("bad.svg");QFile file(bad);if(!file.open(QIODevice::WriteOnly))return fail("test fixture");
    file.write("<svg xmlns='http://www.w3.org/2000/svg' width='1' height='1'/>");file.close();
    if(importSurfaceTexture(bad,t,error))return fail("non-raster accepted");
    qInfo()<<"Texture assets passed: five originals, deterministic PNG assets, raster alpha, rejected unsupported formats and corrupt data.";
    return 0;
}
