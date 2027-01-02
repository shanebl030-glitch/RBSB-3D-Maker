#include "production.h"
#include "practice.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSaveFile>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QColorSpace>
#include <QDebug>
#include <QSet>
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
namespace {
int sceneStart(const Production &p,int scene){
    int n=0;for(int i=0;i<scene&&i<p.scenes.size();++i)n+=intervals(p.scenes[i].durationMs,p.fps)-overlap(p,i);return n;
}
}
int productionSceneAt(const Production &p,int frame){
    int i=int(p.scenes.size())-1;while(i>0&&sceneStart(p,i)>frame)--i;return std::max(0,i);
}
double productionSceneTime(const Production &p,int frame){return (frame-sceneStart(p,productionSceneAt(p,frame)))*1000./p.fps;}
int productionFrameAt(const Production &p,int scene,double ms){
    scene=qBound(0,scene,std::max(0,int(p.scenes.size())-1));
    const int first=sceneStart(p,scene),end=scene+1<p.scenes.size()?sceneStart(p,scene+1):productionFrameCount(p);
    return qBound(first,first+qRound(ms*p.fps/1000.),std::max(first,end-1));
}
double productionTimeIn(const Production &p,int scene,int frame){return (frame-sceneStart(p,scene))*1000./p.fps;}
int productionFrameIn(const Production &p,int scene,double ms){
    return sceneStart(p,scene)+qBound(0,int(std::lround(std::clamp(ms,0.,1e6)*p.fps/1000.)),intervals(p.scenes[scene].durationMs,p.fps)-1);
}
double productionTail(const Production &p,int scene){return (intervals(p.scenes[scene].durationMs,p.fps)-overlap(p,scene))*1000./p.fps;}
int productionSceneFrame(const Production &p,int scene){return productionFrameAt(p,scene,overlap(p,scene-1)*1000./p.fps);}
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
namespace {
// One list of fields for the file and for the state, so they cannot differ.
QJsonObject productionJson(const Production &p,const std::function<QJsonValue(const NativeProject &)> &artwork){
    QJsonArray scenes;
    for(const auto &s:p.scenes){
        QJsonArray layers;for(const auto &l:s.layers){
            const auto &t=l.transform;
            layers.append(QJsonObject{{"name",l.name},{"visible",l.visible},{"locked",l.locked},{"transform",QJsonArray{t.x,t.y,t.z,t.width,t.height,t.depth,t.rx,t.ry,t.rz}},{"artwork",artwork(l.art)}});
        }
        scenes.append(QJsonObject{{"name",s.name},{"durationMs",s.durationMs},{"transition",int(s.transition)},{"transitionMs",s.transitionMs},{"environment",artwork(s.environment)},{"layers",layers}});
    }
    return {{"format","rbsb-production"},{"version",1},{"fps",p.fps},{"scenes",scenes}};
}
}
QByteArray productionState(const Production &p){
    QString error;if(!validProduction(p,error))return {};
    // The artworks follow the other fields, each with its size in those fields.
    // Put inside them as text, each would be converted and escaped once more.
    QByteArray artworks;
    const auto fields=QJsonDocument(productionJson(p,[&](const NativeProject &art){const auto state=nativeProjectState(art);artworks+=state;return QJsonValue(state.size());})).toJson(QJsonDocument::Compact);
    return fields+artworks;
}
void productionAssets(const Production &p,const std::function<void(const void *,qint64)> &use){
    const auto texture=[&](const SurfaceTexture &t){if(!t.png.isEmpty())use(t.png.constData(),t.png.size()+t.image.sizeInBytes());};
    const auto artwork=[&](const NativeProject &a){
        for(const auto &t:a.look.textures)texture(t);
        for(const auto &t:a.geometry.design.textures)texture(t);
        for(const auto &r:a.geometry.runs)for(const auto &t:r.part.textures)texture(t.texture);
        texture(a.backdrop.image);
        if(const auto &svg=a.geometry.design.customShape.source;!svg.isEmpty())use(svg.constData(),svg.size());
    };
    for(const auto &s:p.scenes){artwork(s.environment);for(const auto &l:s.layers)artwork(l.art);}
}
qint64 productionHistoryLimit=512ll*1024*1024;
void trimProductionHistory(QVector<Production> &undo,QVector<Production> &redo,const Production &current,int steps,qint64 bytes){
    if(undo.size()>steps)undo.remove(0,undo.size()-steps);
    QSet<const void*> counted;qint64 held=0;
    productionAssets(current,[&](const void *key,qint64){counted.insert(key);});
    // Nearest steps first. The first one that does not fit goes, with all
    // steps beyond it in the same direction.
    const auto keep=[&](QVector<Production> &stack,qsizetype distance){
        const auto at=stack.size()-distance;if(at<0)return;
        QHash<const void*,qint64> added;qint64 size=0;
        productionAssets(stack.at(at),[&](const void *key,qint64 amount){if(!counted.contains(key)&&!added.contains(key)){added.insert(key,amount);size+=amount;}});
        if(distance>1&&size>0&&held+size>bytes){stack.remove(0,at+1);return;}
        held+=size;for(auto it=added.cbegin();it!=added.cend();++it)counted.insert(it.key());
    };
    for(qsizetype distance=1;distance<=std::max(undo.size(),redo.size());++distance){keep(undo,distance);keep(redo,distance);}
}
QByteArray encodeProduction(const Production &p){
    QString error;if(!validProduction(p,error))return {};
    const auto data=QJsonDocument(productionJson(p,[](const NativeProject &art){return QJsonValue(native(art));})).toJson(QJsonDocument::Compact);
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
    if(!Practice::mayWrite(path,error))return false;
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit()){error=file.errorString();return false;}return true;
}
bool saveProduction(const QString &path,const Production &p,QString &error){
    const auto data=encodeProduction(p);Production verified;
    return decodeProduction(data,verified,error)&&writeProductionData(path,data,error);
}
bool loadProduction(const QString &path,Production &p,QString &error){
    if(!Practice::mayRead(path,error))return false;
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
    // Every frame belongs to one scene, and its time leads back to it.
    for(const int fps:{1,10,24,60})for(int kind=0;kind<4;++kind){
        Production q;q.fps=fps;
        for(const int ms:{2000,250,1300,4000}){auto s=newProductionScene(n,"Scene");s.durationMs=ms;s.transition=SceneTransition(kind);s.transitionMs=700;q.scenes.append(s);}
        for(int k=0,last=0;k<productionFrameCount(q);++k){
            const auto at=productionPosition(q,k);const int scene=productionSceneAt(q,k);
            if(scene!=(at.second>=0?at.second:at.first)||scene<last||productionFrameAt(q,scene,productionSceneTime(q,k))!=k)return fail("scene of a frame");
            last=scene;
        }
        // The whole length of every scene, with both of its transitions.
        for(int i=0;i<4;++i){
            int own=0;
            for(int k=0;k<productionFrameCount(q);++k){
                const auto at=productionPosition(q,k);if(at.first!=i&&at.second!=i)continue;++own;
                const double ms=productionTimeIn(q,i,k);if(qRound(ms)!=(at.first==i?at.firstMs:at.secondMs)||productionFrameIn(q,i,ms)!=k)return fail("time within a whole scene");
                if((ms>=productionTail(q,i)-1e-6)!=(at.first==i&&at.second>=0))return fail("start of the next transition");
            }
            if(own!=std::max(1,int(std::lround(q.scenes[i].durationMs*fps/1000.)))||productionFrameIn(q,i,-50)!=productionFrameIn(q,i,0)||productionFrameIn(q,i,1e6)!=productionFrameIn(q,i,0)+own-1)return fail("limits of a whole scene");
        }
        for(int i=0;i<4;++i){const int k=productionSceneFrame(q,i);const auto at=productionPosition(q,k);if(productionSceneAt(q,k)!=i||(i==0&&k!=0)||(fps>=10&&i==3&&at.second>=0))return fail("first frame of a scene");}
    }
    {
        // Between two longest overlaps no frame shows only the middle scene. The
        // nearest is its last frame before the next transition begins.
        Production q;q.fps=10;
        for(int i=0;i<3;++i){auto s=newProductionScene(n,"Scene");s.durationMs=1000;s.transition=SceneTransition::Crossfade;s.transitionMs=30000;q.scenes.append(s);}
        const int k=productionSceneFrame(q,1);const auto at=productionPosition(q,k),next=productionPosition(q,k+1);
        if(k!=9||at.first!=0||at.second!=1||at.blend<.8||next.first!=1||next.second!=2)return fail("nearest frame of a scene without its own");
    }
    const auto m=l.transform.matrix();const auto origin=m.map(QVector3D{});if((origin-QVector3D(.3f,-.5f,.8f)).length()>1e-5f)return fail("XYZ transform");
    QImage x(16,16,QImage::Format_ARGB32_Premultiplied),y=x;x.fill(Qt::red);y.fill(Qt::blue);
    auto half=transitionImage(x,y,.5,SceneTransition::Crossfade);
    if(half.pixelColor(0,0)!=QColor(128,0,128)||transitionImage(x,y,.5,SceneTransition::FadeThroughBlack).pixelColor(0,0)!=QColor(Qt::black)||transitionImage(x,y,.5,SceneTransition::SlideLeft).pixelColor(15,0)!=QColor(Qt::blue))return fail("transition pixels");
    auto bad=p;bad.scenes[0].layers[0].transform.depth=0;if(validProduction(bad,error))return fail("invalid transform");
    if(animationExportFrames(productionExportSettings(p))!=productionFrameCount(p))return fail("export duration");
    // The state must tell apart exactly what the file tells apart.
    {
        const auto picture=[](QColor c){QImage im(8,8,QImage::Format_RGB32);im.fill(c);SurfaceTexture t;QString e;makeSurfaceTexture(im,"picture",t,e);t.enabled=true;return t;};
        const auto red=picture(Qt::red),blue=picture(Qt::blue);
        auto base=p;auto &art=base.scenes[0].layers[0].art;art.look.textures[0]=red;art.look.textures[1]=blue;art.backdrop.image=red;
        TextStyleRun run;run.length=4;run.family="DejaVu Sans";run.part.textures[0].assigned=true;run.part.textures[0].texture=red;art.geometry.runs={run};
        SvgShape svg;if(!parseSvgShape("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 9 9'><path d='M0 0L9 0L9 9Z'/></svg>","a",svg,error))return fail("state fixture "+error);
        auto svg2=svg;if(!parseSvgShape("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 9 9'><path d='M0 0L9 0L0 9Z'/></svg>","a",svg2,error))return fail("state fixture "+error);
        art.geometry.design.customShape=svg;
        using Edit=std::function<void(Production &)>;const auto first=[](Production &q)->ProductionLayer &{return q.scenes[0].layers[0];};
        TimelineKey start,end;end.pose.time=900;TimelineTrack word;word.target=TrackTarget::Word;word.keys={end};TimelineTrack whole;whole.keys={start,end};start.pose.time=100;whole.keys[0]=start;
        art.animation.mode=MotionMode::Timeline;art.animation.tracks={whole,word};
        const auto tracks=[&](Production &q)->QVector<TimelineTrack> &{return first(q).art.animation.tracks;};const auto key=[&](Production &q)->TimelineKey &{return tracks(q)[0].keys[0];};
        const QVector<QPair<const char*,Edit>> edits{
            {"frame rate",[](auto &q){q.fps=11;}},{"scene name",[](auto &q){q.scenes[1].name="Other";}},{"duration",[](auto &q){q.scenes[0].durationMs+=100;}},
            {"transition",[](auto &q){q.scenes[0].transition=SceneTransition::SlideLeft;}},{"overlap",[](auto &q){q.scenes[0].transitionMs+=50;}},
            {"scene order",[](auto &q){q.scenes.swapItemsAt(0,1);}},{"scene camera",[](auto &q){q.scenes[0].environment.angles.setX(3);}},{"zoom",[](auto &q){q.scenes[0].environment.zoom=1.5f;}},
            {"shadows",[](auto &q){q.scenes[0].environment.lighting.shadows.enabled=!q.scenes[0].environment.lighting.shadows.enabled;}},
            {"scene motion",[](auto &q){q.scenes[0].environment.animation.mode=MotionMode::SwingY;}},
            {"layer name",[&](auto &q){first(q).name="Other";}},{"visible",[&](auto &q){first(q).visible=false;}},{"locked",[&](auto &q){first(q).locked=true;}},
            {"layer order",[](auto &q){q.scenes[0].layers.swapItemsAt(0,1);}},{"layer removed",[](auto &q){q.scenes[0].layers.removeLast();}},
            {"x",[&](auto &q){first(q).transform.x++;}},{"y",[&](auto &q){first(q).transform.y++;}},{"z",[&](auto &q){first(q).transform.z++;}},
            {"width",[&](auto &q){first(q).transform.width++;}},{"height",[&](auto &q){first(q).transform.height++;}},{"depth",[&](auto &q){first(q).transform.depth++;}},
            {"rotate x",[&](auto &q){first(q).transform.rx++;}},{"rotate y",[&](auto &q){first(q).transform.ry++;}},{"rotate z",[&](auto &q){first(q).transform.rz++;}},
            {"text",[&](auto &q){first(q).art.text+="!";}},{"font",[&](auto &q){first(q).art.font.setItalic(true);}},{"colour",[&](auto &q){first(q).art.look.front=Qt::magenta;}},
            {"layer motion",[&](auto &q){auto &a=first(q).art.animation;a.mode=MotionMode::RotateY;a.tracks.clear();}},
            {"image replaced",[&](auto &q){first(q).art.look.textures[0]=blue;}},{"images swapped",[&](auto &q){std::swap(first(q).art.look.textures[0],first(q).art.look.textures[1]);}},
            {"image setting",[&](auto &q){first(q).art.look.textures[0].scale++;}},{"image name",[&](auto &q){first(q).art.look.textures[0].name="other";}},{"background image",[&](auto &q){first(q).art.backdrop.image=blue;}},
            {"lettering image",[&](auto &q){first(q).art.geometry.runs[0].part.textures[0].texture=blue;}},{"SVG",[&](auto &q){first(q).art.geometry.design.customShape=svg2;}},
            {"track target",[&](auto &q){tracks(q)[0].target=TrackTarget::Lettering;}},{"track part",[&](auto &q){tracks(q)[1].index++;}},{"track off",[&](auto &q){tracks(q)[0].enabled=false;}},{"track order",[&](auto &q){tracks(q).swapItemsAt(0,1);}},{"track removed",[&](auto &q){tracks(q).removeLast();}},
            {"key removed",[&](auto &q){tracks(q)[0].keys.removeLast();}},{"key moved to the next track",[&](auto &q){auto &t=tracks(q);t[1].keys.prepend(t[0].keys.takeLast());}},{"keys of the scene",[&](auto &q){q.scenes[0].environment.animation=first(q).art.animation;}},
            {"key time",[&](auto &q){key(q).pose.time++;}},{"key x",[&](auto &q){key(q).pose.x++;}},{"key y",[&](auto &q){key(q).pose.y++;}},{"key scale",[&](auto &q){key(q).pose.zoom++;}},{"key rotate x",[&](auto &q){key(q).pose.rx++;}},{"key rotate y",[&](auto &q){key(q).pose.ry++;}},{"key rotate z",[&](auto &q){key(q).pose.rz++;}},{"key opacity",[&](auto &q){key(q).pose.opacity--;}},
            {"key easing",[&](auto &q){key(q).easing=TrackEase::Bounce;}},{"curve start",[&](auto &q){key(q).curveA++;}},{"curve end",[&](auto &q){key(q).curveB--;}},{"key intensity",[&](auto &q){key(q).intensity++;}},{"key perspective",[&](auto &q){key(q).perspective++;}},{"key colour",[&](auto &q){key(q).colour=QColor("#fffffe");}}};
        const auto file=encodeProduction(base),state=productionState(base);
        if(file.isEmpty()||state.isEmpty())return fail("state fixture");
        for(const auto &[name,edit]:edits){
            auto q=base;edit(q);
            if(encodeProduction(q)==file||productionState(q)==state)return fail(QString("state misses a change of ")+name);
            if(encodeProduction(base)!=file||productionState(base)!=state)return fail(QString("original changed by ")+name);
        }
        Production again;if(!decodeProduction(file,again,error)||productionState(again)!=state)return fail("state after saving and opening: "+error);
        // History limits: shared images count once, the nearest steps stay.
        const auto with=[&](const SurfaceTexture &t){auto q=p;q.scenes[0].layers[0].art.look.textures[0]=t;return q;};
        const qint64 one=red.png.size()+red.image.sizeInBytes();const auto green=picture(Qt::green),grey=picture(Qt::gray);
        const QVector<Production> history{with(blue),with(green),with(red),with(red),with(grey)};QVector<Production> none;
        auto h=history;trimProductionHistory(h,none,with(red),100,2*one+one/2);if(h.size()!=4)return fail("history size limit");
        h=history;trimProductionHistory(h,none,p,100,1);if(h.size()!=1||productionState(h[0])!=productionState(with(grey)))return fail("newest history step");
        h=history;trimProductionHistory(h,none,p,3,one*100);if(h.size()!=3||productionState(h[0])!=productionState(with(red)))return fail("history step limit");
        auto r=history;h=history;trimProductionHistory(h,r,p,100,2*one+one/2);if(h.size()!=3||r.size()!=3)return fail("limit shared by Undo and Redo");
        // Random edits, Undo and Redo beside a history without a memory limit.
        // Images have different sizes and appear in two places.
        QVector<SurfaceTexture> pool;for(int i=0;i<12;++i){QImage im(8+i*4,8,QImage::Format_RGB32);im.fill(QColor::fromHsv(i*30,255,255));SurfaceTexture t;if(!makeSurfaceTexture(im,"pool",t,error))return fail("history pool "+error);pool.append(t);}
        quint32 seed=7;const auto random=[&](int n){seed=seed*1664525u+1013904223u;return int((seed>>16)%quint32(n));};
        const auto same=[](const Production &a,const Production &b){
            const auto &x=a.scenes[0].layers[0].art.look.textures,&y=b.scenes[0].layers[0].art.look.textures;
            return a.fps==b.fps&&x[0].png==y[0].png&&x[1].png==y[1].png;
        };
        for(const qint64 budget:{qint64(1),3*one,8*one}){
            QVector<Production> undo,redo,allUndo,allRedo;auto now=p;int dropped=0;
            const auto move=[](QVector<Production> &from,QVector<Production> &to,Production current){to.append(std::move(current));return from.takeLast();};
            for(int i=0;i<700;++i){
                const int action=random(5);
                if(action<3||(action==3?undo:redo).isEmpty()){
                    undo.append(now);allUndo.append(now);redo.clear();allRedo.clear();
                    auto &textures=now.scenes[0].layers[0].art.look.textures;textures[size_t(random(2))]=random(4)?pool[random(12)]:SurfaceTexture{};now.fps=1+i%60;
                }else if(action==3){const auto old=now;now=move(undo,redo,old);if(!same(move(allUndo,allRedo,old),now))return fail("Undo after trimming");}
                else{const auto old=now;now=move(redo,undo,old);if(!same(move(allRedo,allUndo,old),now))return fail("Redo after trimming");}
                const auto hadUndo=!undo.isEmpty(),hadRedo=!redo.isEmpty();const auto total=undo.size()+redo.size();
                trimProductionHistory(undo,redo,now,100,budget);dropped+=int(total-undo.size()-redo.size());
                if(undo.size()>100||hadUndo==undo.isEmpty()||hadRedo==redo.isEmpty())return fail("a nearest step was dropped");
                // What is kept beyond the nearest steps fits with them.
                QSet<const void*> counted;qint64 held=0;productionAssets(now,[&](const void *key,qint64){counted.insert(key);});
                for(const auto *stack:{&undo,&redo})for(const auto &step:*stack)productionAssets(step,[&](const void *key,qint64 size){if(!counted.contains(key)){counted.insert(key);held+=size;}});
                if(held>budget){
                    QSet<const void*> near;qint64 size=0;productionAssets(now,[&](const void *key,qint64){near.insert(key);});
                    for(const auto *stack:{&undo,&redo})if(!stack->isEmpty())productionAssets(stack->last(),[&](const void *key,qint64 amount){if(!near.contains(key)){near.insert(key);size+=amount;}});
                    if(held!=size)return fail("history holds more than its limit");
                }
            }
            if(!dropped)return fail("history limit was never reached");
        }
    }
    qInfo()<<"Production QA: state equal exactly when files are equal, history limits, scene overlap, XYZ transform, bounded portable nested projects and transitions passed.";return 0;
}
