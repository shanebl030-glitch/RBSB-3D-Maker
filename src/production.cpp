#include "production.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSaveFile>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QColorSpace>
#include <QDebug>
#include <atomic>

namespace {
constexpr qsizetype MaxProductionBytes=ProductionMaxBytes;
std::atomic<quint64> revision{1};
bool between(int v,int lo,int hi){return v>=lo&&v<=hi;}
int intervals(int ms,int fps){return std::max(1,qRound(double(ms)*fps/1000.));}
int overlap(const Production &p,int i){
    if(i<0||i+1>=p.scenes.size()||p.scenes[i].transition==SceneTransition::Cut)return 0;
    const auto &s=p.scenes[i];return std::max(0,std::min({qRound(double(s.transitionMs)*p.fps/1000.),intervals(s.durationMs,p.fps)/2,intervals(p.scenes[i+1].durationMs,p.fps)/2}));
}
QJsonObject native(const NativeProject &p){return QJsonDocument::fromJson(encodeNativeProject(p)).object();}
bool nativeFrom(QJsonValue value,NativeProject &p,QString &error){return value.isObject()&&decodeNativeProject(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact),p,error);}
bool integer(QJsonValue v,int &out){if(!v.isDouble()||std::abs(v.toDouble())>1000000||v.toDouble()!=std::floor(v.toDouble()))return false;out=v.toInt();return true;}
bool nameOk(const QString &s){return !s.trimmed().isEmpty()&&s.size()<=128&&!s.contains(QChar(0));}
}
void ProductionScene::touch(){revision=::revision.fetch_add(1);}
QMatrix4x4 ObjectTransform::matrix()const{
    QMatrix4x4 m;m.translate(x/100.f,y/100.f,z/100.f);m.rotate(rx,1,0,0);m.rotate(ry,0,1,0);m.rotate(rz,0,0,1);m.scale(width/100.f,height/100.f,depth/100.f);return m;
}
bool ObjectTransform::valid()const{
    return between(x,-500,500)&&between(y,-500,500)&&between(z,-500,500)&&between(width,5,400)&&between(height,5,400)&&between(depth,5,400)&&between(rx,-720,720)&&between(ry,-720,720)&&between(rz,-720,720);
}
void setProductionText(NativeProject &art,const QString &text){
    art.text=text;art.geometry.runs.clear();
    if(!text.isEmpty())art.geometry.runs.push_back({0,int(text.size()),art.font.family(),100,art.font.bold(),art.font.italic(),{}});
}
ProductionScene newProductionScene(const NativeProject &source,const QString &name){
    ProductionScene s;s.name=name;s.environment=source;s.environment.geometry=MeshOptions{};setProductionText(s.environment,"Scene");
    s.environment.look.textures={};s.environment.animation=AnimationSettings{};
    s.environment.fitAngles=s.environment.angles;s.environment.pan={};s.environment.zoom=1;
    s.durationMs=4000;s.touch();return s;
}
Production newProduction(const NativeProject &source){
    Production p;auto s=newProductionScene(source,"Scene 1");ProductionLayer l;l.name="Artwork";l.art=source;
    if(l.art.text.trimmed().isEmpty()&&l.art.geometry.design.mode==DesignMode::Text)setProductionText(l.art,"RBSB 3D");
    if(l.art.animation.mode!=MotionMode::None)s.durationMs=l.art.animation.durationMs;
    if(animationIsCrawl(l.art.animation.mode)||l.art.animation.mode==MotionMode::Shimmer||l.art.animation.mode==MotionMode::ColourCycle||l.art.animation.mode==MotionMode::Spotlight){
        s.environment.animation=l.art.animation;l.art.animation=AnimationSettings{};
    }
    s.layers.append(l);p.scenes.append(s);return p;
}
int productionFrameCount(const Production &p){
    int n=0;for(int i=0;i<p.scenes.size();++i)n+=intervals(p.scenes[i].durationMs,p.fps)-overlap(p,i);return n;
}
ProductionPosition productionPosition(const Production &p,int frame){
    ProductionPosition pos;if(p.scenes.isEmpty())return pos;
    frame=qBound(0,frame,std::max(0,productionFrameCount(p)-1));int start=0;
    for(int i=0;i<p.scenes.size();++i){
        const int length=intervals(p.scenes[i].durationMs,p.fps),mix=overlap(p,i);
        const int local=frame-start;
        if(local<length||i==p.scenes.size()-1){
            pos.first=i;pos.firstMs=qRound(std::max(0,local)*1000./p.fps);
            if(mix>0&&local>=length-mix){
                const int k=local-(length-mix);pos.second=i+1;pos.secondMs=qRound(k*1000./p.fps);
                pos.blend=double(k+1)/(mix+1);pos.transition=p.scenes[i].transition;
            }
            return pos;
        }
        start+=length-mix;
    }return pos;
}
bool validProduction(const Production &p,QString &error){
    auto fail=[&](QString s){error=s;return false;};
    if(!between(p.fps,1,60)||p.scenes.isEmpty()||p.scenes.size()>ProductionMaxScenes)return fail("Set 1–60 FPS and keep 1–8 scenes.");
    int total=0;
    for(const auto &s:p.scenes){
        if(!nameOk(s.name)||!between(s.durationMs,250,60000)||!between(s.transitionMs,0,30000)||int(s.transition)<0||int(s.transition)>3||s.layers.size()>ProductionMaxLayers||!validAnimation(s.environment.animation))return fail("Invalid scene, duration, transition or layer count.");
        total+=s.durationMs;
        for(const auto &l:s.layers)if(!nameOk(l.name)||!l.transform.valid()||!validAnimation(l.art.animation))return fail("Invalid object name, transform or animation.");
    }
    if(total>ProductionMaxDurationMs||productionFrameCount(p)>60*p.fps)return fail("Combined scene duration is limited to 60 seconds, including frame rounding.");
    error.clear();return true;
}
QByteArray encodeProduction(const Production &p){
    QString error;if(!validProduction(p,error))return {};
    QJsonArray scenes;
    for(const auto &s:p.scenes){
        QJsonArray layers;for(const auto &l:s.layers){
            const auto &t=l.transform;
            layers.append(QJsonObject{{"name",l.name},{"visible",l.visible},{"locked",l.locked},{"transform",QJsonArray{t.x,t.y,t.z,t.width,t.height,t.depth,t.rx,t.ry,t.rz}},{"artwork",native(l.art)}});
        }
        scenes.append(QJsonObject{{"name",s.name},{"durationMs",s.durationMs},{"transition",int(s.transition)},{"transitionMs",s.transitionMs},{"environment",native(s.environment)},{"layers",layers}});
    }
    const auto data=QJsonDocument(QJsonObject{{"format","rbsb-production"},{"version",1},{"fps",p.fps},{"scenes",scenes}}).toJson(QJsonDocument::Compact);
    return data.size()<=MaxProductionBytes?data:QByteArray{};
}
bool decodeProduction(const QByteArray &data,Production &p,QString &error){
    auto fail=[&](const QString &why){error=why;return false;};
    if(data.isEmpty()||data.size()>MaxProductionBytes)return fail("Production is empty or exceeds the 96 MiB limit.");
    QJsonParseError parse;const auto doc=QJsonDocument::fromJson(data,&parse);
    if(parse.error!=QJsonParseError::NoError||!doc.isObject())return fail("Invalid production document.");
    const auto root=doc.object();Production next;int version=0;
    if(root.value("format").toString()!="rbsb-production"||!integer(root.value("version"),version)||version!=1||!integer(root.value("fps"),next.fps)||!root.value("scenes").isArray())return fail("Unsupported production format.");
    auto scenes=root.value("scenes").toArray();if(scenes.isEmpty()||scenes.size()>ProductionMaxScenes)return fail("Invalid scene count.");
    for(const auto &v:scenes){
        if(!v.isObject())return fail("Invalid scene record.");const auto o=v.toObject();ProductionScene s;int transition;
        s.name=o.value("name").toString();
        if(!integer(o.value("durationMs"),s.durationMs)||!integer(o.value("transitionMs"),s.transitionMs)||!integer(o.value("transition"),transition)||!nativeFrom(o.value("environment"),s.environment,error)||!o.value("layers").isArray())return fail(error.isEmpty()?"Invalid scene fields.":error);
        s.transition=SceneTransition(transition);auto layers=o.value("layers").toArray();if(layers.size()>ProductionMaxLayers)return fail("Invalid layer count.");
        for(const auto &item:layers){
            if(!item.isObject())return fail("Invalid layer record.");auto obj=item.toObject();ProductionLayer l;l.name=obj.value("name").toString();
            if(!obj.value("visible").isBool()||!obj.value("locked").isBool()||!obj.value("transform").isArray()||obj.value("transform").toArray().size()!=9)return fail("Invalid layer fields.");
            l.visible=obj.value("visible").toBool();l.locked=obj.value("locked").toBool();
            const auto a=obj.value("transform").toArray();int n[9];for(int i=0;i<9;++i)if(!integer(a[i],n[i]))return fail("Invalid layer transform.");
            l.transform={n[0],n[1],n[2],n[3],n[4],n[5],n[6],n[7],n[8]};
            if(!nativeFrom(obj.value("artwork"),l.art,error))return fail(error.isEmpty()?"Invalid embedded artwork.":error);
            s.layers.append(l);
        }s.touch();next.scenes.append(s);
    }
    if(!validProduction(next,error))return false;p=next;return true;
}
bool writeProductionData(const QString &path,const QByteArray &data,QString &error){
    if(QFileInfo(path).suffix().compare("rbsbshow",Qt::CaseInsensitive)!=0){error="Use the .rbsbshow extension.";return false;}
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit()){error=file.errorString();return false;}return true;
}
bool saveProduction(const QString &path,const Production &p,QString &error){
    const auto data=encodeProduction(p);Production verified;
    return decodeProduction(data,verified,error)&&writeProductionData(path,data,error);
}
bool loadProduction(const QString &path,Production &p,QString &error){
    QFile f(path);if(!f.open(QIODevice::ReadOnly)){error=f.errorString();return false;}
    if(f.size()>MaxProductionBytes){error="Production exceeds the 96 MiB limit.";return false;}
    return decodeProduction(f.read(MaxProductionBytes+1),p,error);
}
AnimationSettings productionExportSettings(const Production &p){
    AnimationSettings a;a.mode=MotionMode::RotateY;a.fps=p.fps;a.loop=true;
    a.durationMs=qBound(250,qRound(productionFrameCount(p)*1000./p.fps),60000);return a;
}
AnimationSample productionSample(const AnimationSettings &a,int ms){
    auto copy=a;copy.previewSpeed=100;return animationSample(copy,animationFrameAt(copy,0,ms));
}
QImage transitionImage(const QImage &a,const QImage &b,double t,SceneTransition transition){
    if(a.isNull()||b.size()!=a.size())return {};t=std::clamp(t,0.,1.);
    if(transition==SceneTransition::Cut)return t<.5?a:b;
    QImage image(a.size(),QImage::Format_ARGB32_Premultiplied);
    if(image.isNull())return {};
    const auto x=a.convertToFormat(QImage::Format_ARGB32_Premultiplied),y=b.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if(transition==SceneTransition::SlideLeft){
        image.fill(Qt::transparent);QPainter p(&image);p.setCompositionMode(QPainter::CompositionMode_Source);
        const int dx=qRound(t*image.width());p.drawImage(-dx,0,x);p.drawImage(image.width()-dx,0,y);p.end();
    }else{
        int w=qRound(t*256);const bool black=transition==SceneTransition::FadeThroughBlack;
        for(int row=0;row<image.height();++row){
            auto *out=reinterpret_cast<QRgb*>(image.scanLine(row));
            auto *u=reinterpret_cast<const QRgb*>(x.constScanLine(row)),*v=reinterpret_cast<const QRgb*>(y.constScanLine(row));
            for(int col=0;col<image.width();++col){
                QRgb left=u[col],right=v[col];int f=w;
                if(black){if(t<.5){right=qRgba(0,0,0,255);f=qRound(t*512);}else{left=qRgba(0,0,0,255);f=qRound((t-.5)*512);}}
                auto mix=[&](int i,int j){return (i*(256-f)+j*f+128)/256;};
                out[col]=qRgba(mix(qRed(left),qRed(right)),mix(qGreen(left),qGreen(right)),mix(qBlue(left),qBlue(right)),mix(qAlpha(left),qAlpha(right)));
            }
        }
    }image.setColorSpace(QColorSpace(QColorSpace::SRgb));return image;
}
QImage renderProductionFrame(const Production &p,int frame,const RasterOptions &o,const ProductionSceneRenderer &render,QString &error){
    if(p.scenes.isEmpty()||!render){error="No production scene.";return {};}
    const auto f=productionPosition(p,frame);auto a=render(p.scenes[f.first],f.firstMs,o,error);
    if(a.isNull()||!error.isEmpty()||f.second<0)return a;
    auto b=render(p.scenes[f.second],f.secondMs,o,error);if(b.isNull()||!error.isEmpty())return {};
    auto mixed=transitionImage(a,b,f.blend,f.transition);if(mixed.isNull())error="Transition rendering failed.";return mixed;
}
int productionTest(){
    auto fail=[](const QString &m){qCritical()<<"Production QA:"<<m;return 1;};
    NativeProject n;setProductionText(n,"RBSB");Production p=newProduction(n);p.fps=10;
    auto &a=p.scenes[0];a.durationMs=2000;a.transition=SceneTransition::Crossfade;a.transitionMs=500;
    ProductionLayer l;l.name="Subtitle";setProductionText(l.art,"Brothers");l.transform={30,-50,80,65,37,120,0,15,10};l.locked=true;a.layers.append(l);
    auto b=newProductionScene(n,"Scene 2");b.durationMs=1000;b.layers.append(l);p.scenes.append(b);
    QString error;auto bytes=encodeProduction(p);Production restored;if(!validProduction(p,error)||!decodeProduction(bytes,restored,error)||encodeProduction(restored)!=bytes)return fail("portable nested artwork and transform");
    if(productionFrameCount(p)!=25||productionPosition(p,15).first!=0||productionPosition(p,15).second!=1||productionPosition(p,20).first!=1||productionPosition(p,20).firstMs!=500)return fail("overlap timing");
    const auto m=l.transform.matrix();const auto origin=m.map(QVector3D{});if((origin-QVector3D(.3f,-.5f,.8f)).length()>1e-5f)return fail("XYZ transform");
    QImage x(16,16,QImage::Format_ARGB32_Premultiplied),y=x;x.fill(Qt::red);y.fill(Qt::blue);
    auto half=transitionImage(x,y,.5,SceneTransition::Crossfade);
    if(half.pixelColor(0,0)!=QColor(128,0,128)||transitionImage(x,y,.5,SceneTransition::FadeThroughBlack).pixelColor(0,0)!=QColor(Qt::black)||transitionImage(x,y,.5,SceneTransition::SlideLeft).pixelColor(15,0)!=QColor(Qt::blue))return fail("transition pixels");
    auto bad=p;bad.scenes[0].layers[0].transform.depth=0;if(validProduction(bad,error))return fail("invalid transform");
    if(animationExportFrames(productionExportSettings(p))!=productionFrameCount(p))return fail("export duration");
    qInfo()<<"Production QA: scene overlap, XYZ transform, bounded portable nested projects and transitions passed.";return 0;
}
