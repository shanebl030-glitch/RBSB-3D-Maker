#include "project_io.h"
#include "practice.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QHash>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QDebug>
#include <cmath>
#include <algorithm>

namespace {
constexpr int MaxBytes=48*1024*1024, MaxTextUnits=20000, FormatVersion=19;
const QString FormatId="RBSB-3D-Maker";
QJsonValue rgba(const QColor &colour){
    if(!colour.isValid())return QJsonValue(QJsonValue::Null);
    const auto c=colour.toRgb().rgba64();
    return QJsonArray{int(c.red()),int(c.green()),int(c.blue()),int(c.alpha())};
}
QJsonArray vector3(const QVector3D &v){return {double(v.x()),double(v.y()),double(v.z())};}
QJsonObject textureEntry(const SurfaceTexture &t,bool embedAssets){
    const auto asset=t.png.isEmpty()?QJsonValue(QJsonValue::Null):
        QJsonValue(QString::fromLatin1(embedAssets?t.png.toBase64():t.digest.toHex()));
    QJsonObject entry{{"name",t.name},{"enabled",t.enabled},{"scale",t.scale},{"rotation",t.rotation},
        {"offsetX",t.offsetX},{"offsetY",t.offsetY},{"bump",t.bump},{"png",asset}};
    if(t.tint)entry["tint"]=true;
    return entry;
}
QJsonObject partJson(const PartStyle &p,QJsonObject &assets,bool embedAssets){
    QJsonArray colours;for(const auto &c:p.colours)colours.append(rgba(c));
    QJsonObject result{{"depth",p.depth},{"width",p.width},{"profile",p.profile},{"finish",p.finish},{"colours",colours}};
    QJsonArray selected;bool assigned=false;
    for(const auto &o:p.textures){
        if(!o.assigned){selected.append(QJsonValue(QJsonValue::Null));continue;}
        assigned=true;selected.append(textureEntry(o.texture,false));
        if(!o.texture.png.isEmpty()){
            const auto digest=QString::fromLatin1(o.texture.digest.toHex());
            if(!assets.contains(digest))assets[digest]=embedAssets?QString::fromLatin1(o.texture.png.toBase64()):digest;
        }
    }
    if(assigned)result["textures"]=selected;
    return result;
}
QJsonObject runJson(const TextStyleRun &r,QJsonObject &assets,bool embedAssets){
    return {{"start",r.start},{"length",r.length},{"family",r.family},{"size",r.sizePercent},
            {"bold",r.bold},{"italic",r.italic},{"part",partJson(r.part,assets,embedAssets)}};
}
bool sameStyle(const TextStyleRun &a,const TextStyleRun &b){
    return a.family==b.family&&a.sizePercent==b.sizePercent&&a.bold==b.bold&&a.italic==b.italic&&a.part==b.part;
}
bool validUtf16(const QString &s){
    for(qsizetype i=0;i<s.size();++i){
        if(s.at(i).isHighSurrogate()){
            if(++i>=s.size()||!s.at(i).isLowSurrogate())return false;
        }else if(s.at(i).isLowSurrogate())return false;
    }
    return true;
}
bool boundary(const QString &s,int at){return at==0||at==s.size()||!s.at(at).isLowSurrogate();}
struct Reader{
    QString error;
    void bad(const QString &field){if(error.isEmpty())error="Invalid project field: "+field;}
    QJsonObject object(const QJsonValue &v,const QString &field){
        if(!v.isObject())bad(field);return v.toObject();
    }
    QJsonArray array(const QJsonValue &v,const QString &field,int count=-1){
        if(!v.isArray()||(count>=0&&v.toArray().size()!=count)){bad(field);return {};}
        return v.toArray();
    }
    QString string(const QJsonValue &v,const QString &field,int limit){
        if(!v.isString()||v.toString().size()>limit||!validUtf16(v.toString())){bad(field);return {};}
        return v.toString();
    }
    double real(const QJsonValue &v,const QString &field,double low,double high){
        const auto n=v.toDouble();
        if(!v.isDouble()||!std::isfinite(n)||n<low||n>high){bad(field);return low;}
        return n;
    }
    int integer(const QJsonValue &v,const QString &field,int low,int high){
        const double n=real(v,field,low,high);
        if(n!=std::floor(n)){bad(field);return low;}
        return int(n);
    }
    bool boolean(const QJsonValue &v,const QString &field){
        if(!v.isBool())bad(field);return v.toBool();
    }
    QColor colour(const QJsonValue &v,const QString &field,bool allowInherit=false){
        if(allowInherit&&v.isNull())return {};
        const auto a=array(v,field,4);if(a.size()!=4)return {};
        return QColor::fromRgba64(quint16(integer(a.at(0),field,0,65535)),quint16(integer(a.at(1),field,0,65535)),
                                  quint16(integer(a.at(2),field,0,65535)),quint16(integer(a.at(3),field,0,65535)));
    }
    QVector3D angles(const QJsonValue &v,const QString &field){
        const auto a=array(v,field,3);if(a.size()!=3)return {};
        return {float(real(a.at(0),field,-180,180)),float(real(a.at(1),field,-180,180)),float(real(a.at(2),field,-180,180))};
    }
};
QJsonObject materialJson(const AdvancedMaterial &a){
    return {{"roughness",a.roughness},{"metalness",a.metalness},{"reflections",a.reflections},
            {"transmission",a.transmission},{"ior",a.ior}};
}
AdvancedMaterial readMaterial(Reader &r,const QJsonValue &value,const QString &field){
    const auto a=r.object(value,field);
    return {r.integer(a.value("roughness"),field+".roughness",0,100),
        r.integer(a.value("metalness"),field+".metalness",0,100),
        r.integer(a.value("reflections"),field+".reflections",0,100),
        r.integer(a.value("transmission"),field+".transmission",0,100),
        r.integer(a.value("ior"),field+".ior",100,250)};
}
QJsonArray textureJson(const TextureSet &set,bool embedAssets){
    QJsonArray textures;
    for(const auto &t:set)textures.append(textureEntry(t,embedAssets));
    return textures;
}
using SelectionAssets=QHash<QString,SurfaceTexture>;
void readTextureEntry(Reader &r,const QJsonValue &value,SurfaceTexture &asset,const QString &field,const SelectionAssets *assets=nullptr){
    const auto t=r.object(value,field);
    const auto name=r.string(t.value("name"),field+".name",200);
    const bool enabled=r.boolean(t.value("enabled"),field+".enabled");
    const auto png=t.value("png");
    if(!png.isNull()){
        if(assets){
            const auto digest=r.string(png,field+".asset",64);
            const auto it=assets->constFind(digest);
            if(it==assets->cend())r.bad(field+".unknown asset");
            else {asset=*it;asset.name=name;}
        }else{
            const auto encoded=r.string(png,field+".png",4*((MaxTextureBytes+2)/3)).toLatin1();
            const auto bytes=QByteArray::fromBase64(encoded);QString reason;
            if(bytes.toBase64()!=encoded||!decodeTexturePng(bytes,name,asset,reason))r.bad(field+".png");
        }
    }else if(enabled||!name.isEmpty())r.bad(field+".missing asset");
    asset.enabled=enabled;asset.scale=r.integer(t.value("scale"),field+".scale",10,400);
    asset.rotation=r.integer(t.value("rotation"),field+".rotation",-180,180);
    asset.offsetX=r.integer(t.value("offsetX"),field+".offsetX",-200,200);
    asset.offsetY=r.integer(t.value("offsetY"),field+".offsetY",-200,200);
    asset.bump=r.integer(t.value("bump"),field+".bump",0,100);
    if(t.contains("tint"))asset.tint=r.boolean(t.value("tint"),field+".tint");
}
void readTextures(Reader &r,const QJsonValue &value,TextureSet &set,const QString &field){
    const auto entries=r.array(value,field,TextureCount);
    if(entries.size()==TextureCount)for(int i=0;i<TextureCount;++i)
        readTextureEntry(r,entries[i],set[size_t(i)],field);
}
SelectionAssets readSelectionAssets(Reader &r,const QJsonValue &value){
    const auto obj=r.object(value,"selectedTextureAssets");SelectionAssets assets;
    if(obj.size()>64){r.bad("too many selected texture assets");return assets;}
    qint64 memory=0;
    for(auto it=obj.begin();it!=obj.end()&&!r.error.size();++it){
        const auto key=it.key();
        const auto encoded=r.string(it.value(),"selectedTextureAssets.png",4*((MaxTextureBytes+2)/3)).toLatin1();
        const auto bytes=QByteArray::fromBase64(encoded);
        SurfaceTexture t;QString reason;
        if(bytes.toBase64()!=encoded||!decodeTexturePng(bytes,QString(),t,reason)||
           key!=QString::fromLatin1(t.digest.toHex())){r.bad("selected texture digest");break;}
        memory+=t.image.sizeInBytes();
        if(memory>256ll*1024*1024){r.bad("selected texture decoded memory limit");break;}
        assets.insert(key,t);
    }
    return assets;
}
bool nativeSuffix(const QString &path){return QFileInfo(path).suffix().compare("rbsb3d",Qt::CaseInsensitive)==0;}
}

static QByteArray serializeProject(const NativeProject &p,bool embedAssets){
    QJsonArray runs;QJsonObject assets;bool selectionTextures=false;
    // Canonicalise adjacent fragments with identical editable attributes.
    // QTextDocument may combine such runs when loading.
    TextStyleRun pending;bool have=false;
    for(const auto &r:p.geometry.runs){
        for(const auto &t:r.part.textures)selectionTextures|=t.assigned;
        if(have&&pending.start+pending.length==r.start&&sameStyle(pending,r)){pending.length+=r.length;continue;}
        if(have)runs.append(runJson(pending,assets,embedAssets));pending=r;have=true;
    }
    if(have)runs.append(runJson(pending,assets,embedAssets));
    const auto &g=p.geometry;
    const auto &l=p.look;
    QJsonArray lights;
    for(const auto &light:p.lighting.lights)lights.append(QJsonObject{
        {"azimuth",double(light.azimuth)},{"elevation",double(light.elevation)},{"intensity",double(light.intensity)},
        {"colour",rgba(light.colour)},{"enabled",light.enabled}});
    QJsonArray panelColours;for(const auto &c:g.design.surfaceOverrides)panelColours.append(rgba(c));
    const auto tinted=[](const TextureSet &set){return std::any_of(set.begin(),set.end(),[](const auto &t){return t.tint;});};
    const bool newer=selectionTextures||tinted(l.textures)||tinted(g.design.textures);
    const bool hasReflection=!(p.lighting.reflection==ReflectionSettings{});
    const bool hasAnimation=!(p.animation==AnimationSettings{});
    const bool hasTimeline=p.animation.mode==MotionMode::Timeline;
    const bool hasLettering=!(g.lettering==LetteringTransform{});
    const bool hasStudioAnimation=p.animation.studio();
    const bool hasAdvancedAnimation=p.animation.advanced()||hasStudioAnimation;
    const bool hasSvgSizing=!(g.design.svgSize==SvgSizeSettings{});
    const bool hasSvgTransform=g.design.svgSize.hasTransform();
    const bool hasCustom=!g.design.customShape.source.isEmpty()||g.design.useCustomShape;
    const bool hasBackground=!(p.backdrop==BackgroundSettings{});
    const bool hasOcclusion=!(p.lighting.occlusion==AmbientOcclusionSettings{});
    QJsonObject root{
        {"format",FormatId},{"version",hasLettering?FormatVersion:hasTimeline?18:hasStudioAnimation?17:hasAdvancedAnimation?16:hasSvgTransform?15:hasSvgSizing?14:hasAnimation?13:hasCustom?12:hasBackground?11:hasOcclusion?10:hasReflection?9:newer?8:p.lighting.shadows==ShadowSettings{}?(int(g.design.shape)<4?5:6):7},{"text",p.text},
        {"font",QJsonObject{{"family",p.font.family()},{"weight",int(p.font.weight())},{"italic",p.font.italic()}}},
        {"geometry",QJsonObject{{"depth",double(g.depth)},{"bevelWidth",double(g.bevelWidth)},{"profile",g.profile},
            {"tracking",double(g.tracking)},{"lineSpacing",double(g.lineSpacing)},{"align",int(g.align)},{"quality",int(g.quality)},{"runs",runs}}},
        {"design",QJsonObject{{"mode",int(g.design.mode)},{"shape",int(g.design.shape)},{"padding",g.design.padding},
            {"thickness",g.design.thickness},{"borderWidth",g.design.borderWidth},{"bevel",g.design.bevel},
            {"colour",rgba(g.design.colour)},{"finish",g.design.finish},{"profile",g.design.profile},
            {"surfaceOverrides",panelColours},{"advanced",materialJson(g.design.advanced)},{"textures",textureJson(g.design.textures,embedAssets)}}},
        {"surface",QJsonObject{{"front",rgba(l.front)},{"sides",rgba(l.sides)},{"bevel",rgba(l.bevel)},{"back",rgba(l.back)},
            {"background",rgba(l.background)},{"gradientEnd",rgba(l.gradientEnd)},{"finish",int(l.finish)},
            {"advanced",materialJson(l.advanced)},{"textures",textureJson(l.textures,embedAssets)}}},
        {"lighting",QJsonObject{{"ambient",double(p.lighting.ambient)},{"lights",lights}}},
        {"camera",QJsonObject{{"angles",vector3(p.angles)},{"fitAngles",vector3(p.fitAngles)},{"zoom",double(p.zoom)},
            {"pan",QJsonArray{p.pan.x(),p.pan.y()}}}}
    };
    if(newer||hasReflection||hasOcclusion||hasBackground||hasCustom||hasAnimation||hasSvgSizing||hasLettering)root["selectedTextureAssets"]=assets;
    const auto &sh=p.lighting.shadows;
    if(!(sh==ShadowSettings{}))root["shadows"]=QJsonObject{
        {"enabled",sh.enabled},{"backdrop",sh.backdrop},{"opacity",sh.opacity},{"softness",sh.softness},
        {"distance",sh.distance},{"azimuth",sh.azimuth},{"elevation",sh.elevation},{"colour",rgba(sh.colour)}};
    if(hasReflection){
        const auto &r=p.lighting.reflection;
        root["reflection"]=QJsonObject{{"enabled",r.enabled},{"opacity",r.opacity},{"length",r.length},{"gap",r.gap},{"fade",r.fade}};
    }
    if(hasOcclusion){
        const auto &a=p.lighting.occlusion;
        root["occlusion"]=QJsonObject{{"enabled",a.enabled},{"strength",a.strength},{"radius",a.radius}};
    }
    if(hasBackground){
        const auto &b=p.backdrop;
        root["backdrop"]=QJsonObject{{"mode",int(b.mode)},{"secondary",rgba(b.secondary)},{"angle",b.angle},
            {"centerX",b.centerX},{"centerY",b.centerY},{"radius",b.radius},{"fit",int(b.fit)},{"opacity",b.opacity},
            {"name",b.image.name},{"png",b.image.png.isEmpty()?QJsonValue(QJsonValue::Null):QJsonValue(QString::fromLatin1(embedAssets?b.image.png.toBase64():b.image.digest.toHex()))}};
    }
    if(hasCustom){
        const auto &svg=g.design.customShape;
        root["customShape"]=QJsonObject{{"active",g.design.useCustomShape},{"name",svg.name},
            {"svg",QString::fromLatin1(embedAssets?svg.source.toBase64():svg.digest.toHex())}};
    }
    if(hasLettering){
        const auto &t=g.lettering;
        root["letteringTransform"]=QJsonObject{{"width",t.width},{"height",t.height},{"offsetX",t.offsetX},
            {"offsetY",t.offsetY},{"rotation",t.rotation},{"lockOriginal",t.lockOriginal}};
    }
    if(hasSvgSizing){
        const auto &s=g.design.svgSize;
        QJsonObject sizing{{"width",s.width},{"height",s.height},{"lockOriginal",s.lockOriginal}};
        if(hasSvgTransform||hasAdvancedAnimation||hasLettering){
            sizing["fixedSize"]=s.fixedSize;sizing["offsetX"]=s.offsetX;sizing["offsetY"]=s.offsetY;sizing["rotation"]=s.rotation;
        }
        root["svgSizing"]=sizing;
    }
    if(hasAnimation||hasLettering){
        const auto &a=p.animation;
        QJsonObject motion{{"mode",int(a.mode)},{"durationMs",a.durationMs},{"fps",a.fps},
            {"startAngle",a.startAngle},{"endAngle",a.endAngle},{"loop",a.loop},{"previewSpeed",a.previewSpeed}};
        if(hasAdvancedAnimation||hasLettering){motion["strength"]=a.strength;motion["easing"]=int(a.easing);}
        if(hasStudioAnimation||hasLettering){
            motion["scope"]=int(a.scope);motion["stagger"]=a.stagger;motion["cycles"]=a.cycles;
            motion["crawlTilt"]=a.crawlTilt;motion["crawlPerspective"]=a.crawlPerspective;
            motion["reverse"]=a.reverse;motion["alternate"]=a.alternate;motion["crawlFade"]=a.crawlFade;
            QJsonArray keys;
            for(const auto &k:a.keys)keys.append(QJsonArray{k.time,k.x,k.y,k.zoom,k.rx,k.ry,k.rz,k.opacity});
            motion["keys"]=keys;
        }
        if(hasTimeline)motion["tracks"]=embedAssets?QJsonValue(encodeTimelineTracks(a.tracks)):QJsonValue(QString::fromLatin1(timelineTracksState(a.tracks)));
        root["animation"]=motion;
    }
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

QByteArray encodeNativeProject(const NativeProject &p){return serializeProject(p,true);}
QByteArray nativeProjectState(const NativeProject &p){return serializeProject(p,false);}

bool decodeNativeProject(const QByteArray &data,NativeProject &project,QString &error){
    error.clear();
    if(data.isEmpty()||data.size()>MaxBytes){error="Project is empty or exceeds the 48 MiB file limit.";return false;}
    QJsonParseError parse;const auto doc=QJsonDocument::fromJson(data,&parse);
    if(parse.error!=QJsonParseError::NoError||!doc.isObject()){error="Invalid or damaged RBSB project JSON.";return false;}
    const auto root=doc.object();
    if(root.value("format").toString()!=FormatId){error="Not an RBSB 3D Text Maker project.";return false;}
    const auto version=root.value("version");
    if(!version.isDouble()||(version.toDouble()!=1&&version.toDouble()!=2&&version.toDouble()!=3&&version.toDouble()!=4&&version.toDouble()!=5&&version.toDouble()!=6&&version.toDouble()!=7&&version.toDouble()!=8&&version.toDouble()!=9&&version.toDouble()!=10&&version.toDouble()!=11&&version.toDouble()!=12&&version.toDouble()!=13&&version.toDouble()!=14&&version.toDouble()!=15&&version.toDouble()!=16&&version.toDouble()!=17&&version.toDouble()!=18&&version.toDouble()!=FormatVersion)){
        error="Unsupported RBSB project version. Open it with a compatible version of RBSB 3D Text Maker.";return false;
    }
    Reader r;NativeProject p;
    const bool legacy=version.toInt()==1;
    const int maxFinish=legacy?int(SurfaceFinish::Matte):int(surfaceFinishNames().size())-1;
    p.text=r.string(root.value("text"),"text",MaxTextUnits);
    // Qt canonical plain text uses LF, and runs use UTF-16 positions.
    if(p.text.contains(QChar('\r'))||p.text.contains(QChar(0x2028))||p.text.contains(QChar(0x2029))||
       p.text.contains(QChar(0x00a0))||p.text.contains(QChar(0)))r.bad("text normalization");
    const auto f=r.object(root.value("font"),"font");
    const auto family=r.string(f.value("family"),"font.family",512);
    if(family.isEmpty())r.bad("font.family");
    p.font=QFont(family,12,r.integer(f.value("weight"),"font.weight",1,1000),r.boolean(f.value("italic"),"font.italic"));
    const auto g=r.object(root.value("geometry"),"geometry");
    p.geometry.depth=float(r.real(g.value("depth"),"geometry.depth",double(.01f),1));
    p.geometry.bevelWidth=float(r.real(g.value("bevelWidth"),"geometry.bevelWidth",0,double(.036f)));
    p.geometry.profile=r.integer(g.value("profile"),"geometry.profile",0,int(bevelProfiles().size())-1);
    p.geometry.tracking=float(r.real(g.value("tracking"),"geometry.tracking",50,200));
    p.geometry.lineSpacing=float(r.real(g.value("lineSpacing"),"geometry.lineSpacing",50,250));
    p.geometry.align=TextAlign(r.integer(g.value("align"),"geometry.align",0,2));
    p.geometry.quality=MeshQuality(r.integer(g.value("quality"),"geometry.quality",0,2));
    if(version.toInt()>=4){
        const auto d=r.object(root.value("design"),"design");
        auto &setting=p.geometry.design;
        setting.mode=DesignMode(r.integer(d.value("mode"),"design.mode",0,4));
        setting.shape=DesignShape(r.integer(d.value("shape"),"design.shape",0,version.toInt()>=6?int(DesignShape::Count)-1:3));
        setting.padding=r.integer(d.value("padding"),"design.padding",5,100);
        setting.thickness=r.integer(d.value("thickness"),"design.thickness",2,100);
        setting.borderWidth=r.integer(d.value("borderWidth"),"design.borderWidth",2,40);
        setting.bevel=r.integer(d.value("bevel"),"design.bevel",0,36);
        setting.colour=r.colour(d.value("colour"),"design.colour");
        setting.finish=r.integer(d.value("finish"),"design.finish",0,int(surfaceFinishNames().size())-1);
        if(version.toInt()>=5){
            setting.profile=r.integer(d.value("profile"),"design.profile",0,int(bevelProfiles().size())-1);
            const auto colours=r.array(d.value("surfaceOverrides"),"design.surfaceOverrides",4);
            if(colours.size()==4)for(int i=0;i<4;++i)setting.surfaceOverrides[size_t(i)]=r.colour(colours.at(i),"design.surfaceOverride",true);
            setting.advanced=readMaterial(r,d.value("advanced"),"design.advanced");
            readTextures(r,d.value("textures"),setting.textures,"design.textures");
        }
    }
    const auto selectedAssets=version.toInt()>=8?readSelectionAssets(r,root.value("selectedTextureAssets")):SelectionAssets{};
    const auto runs=r.array(g.value("runs"),"geometry.runs");
    if(runs.size()>p.text.size())r.bad("geometry.runs count");
    int lastEnd=0;
    for(const auto &item:runs){
        if(!r.error.isEmpty())break;
        const auto o=r.object(item,"run");
        TextStyleRun t;
        t.start=r.integer(o.value("start"),"run.start",0,int(p.text.size()));
        t.length=r.integer(o.value("length"),"run.length",1,std::max(1,int(p.text.size())));
        const int end=t.start+t.length;
        if(t.start<lastEnd||end>p.text.size()||!boundary(p.text,t.start)||!boundary(p.text,end)){
            r.bad("run range");break;
        }
        for(int i=lastEnd;i<t.start;++i)if(p.text.at(i)!=QChar('\n'))r.bad("unformatted text gap");
        lastEnd=end;
        t.family=r.string(o.value("family"),"run.family",512);
        t.sizePercent=r.integer(o.value("size"),"run.size",10,300);
        t.bold=r.boolean(o.value("bold"),"run.bold");t.italic=r.boolean(o.value("italic"),"run.italic");
        const auto m=r.object(o.value("part"),"run.part");
        t.part.depth=r.integer(m.value("depth"),"part.depth",-1,100);
        if(t.part.depth==0)r.bad("part.depth");
        t.part.width=r.integer(m.value("width"),"part.width",-1,36);
        t.part.profile=r.integer(m.value("profile"),"part.profile",-1,int(bevelProfiles().size())-1);
        t.part.finish=r.integer(m.value("finish"),"part.finish",-1,maxFinish);
        const auto colours=r.array(m.value("colours"),"part.colours",5);
        if(colours.size()==5)for(int i=0;i<5;++i)t.part.colours[size_t(i)]=r.colour(colours.at(i),"part.colour",true);
        if(version.toInt()>=8&&m.contains("textures")){
            const auto entries=r.array(m.value("textures"),"part.textures",TextureCount);
            if(entries.size()==TextureCount)for(int i=0;i<TextureCount;++i){
                if(entries[i].isNull())continue;
                auto &o=t.part.textures[size_t(i)];o.assigned=true;
                readTextureEntry(r,entries[i],o.texture,"part.texture",&selectedAssets);
            }
        }
        p.geometry.runs.push_back(t);
    }
    for(int i=lastEnd;i<p.text.size();++i)if(p.text.at(i)!=QChar('\n'))r.bad("unformatted text suffix");
    const auto l=r.object(root.value("surface"),"surface");
    p.look={r.colour(l.value("front"),"surface.front"),r.colour(l.value("sides"),"surface.sides"),
        r.colour(l.value("bevel"),"surface.bevel"),r.colour(l.value("back"),"surface.back"),
        r.colour(l.value("background"),"surface.background"),r.colour(l.value("gradientEnd"),"surface.gradientEnd"),
        SurfaceFinish(r.integer(l.value("finish"),"surface.finish",0,maxFinish))};
    if(!legacy)p.look.advanced=readMaterial(r,l.value("advanced"),"surface.advanced");
    if(version.toInt()>=3)readTextures(r,l.value("textures"),p.look.textures,"surface.textures");
    // Schema 4 used artwork-wide advanced material parameters for its panel.
    // Preserve that visual result while migrating to independent settings.
    if(version.toInt()==4)p.geometry.design.advanced=p.look.advanced;
    const auto rig=r.object(root.value("lighting"),"lighting");
    p.lighting.ambient=float(r.real(rig.value("ambient"),"lighting.ambient",0,1));
    const auto lights=r.array(rig.value("lights"),"lighting.lights",3);
    if(lights.size()==3)for(int i=0;i<3;++i){
        const auto light=r.object(lights.at(i),"light");
        p.lighting.lights[size_t(i)]={float(r.real(light.value("azimuth"),"light.azimuth",-180,180)),
            float(r.real(light.value("elevation"),"light.elevation",-90,90)),float(r.real(light.value("intensity"),"light.intensity",0,2)),
            r.colour(light.value("colour"),"light.colour"),r.boolean(light.value("enabled"),"light.enabled")};
    }
    if(version.toInt()==7||(version.toInt()>=8&&root.contains("shadows"))){
        const auto sh=r.object(root.value("shadows"),"shadows");
        auto &v=p.lighting.shadows;
        v.enabled=r.boolean(sh.value("enabled"),"shadows.enabled");
        v.backdrop=r.boolean(sh.value("backdrop"),"shadows.backdrop");
        v.opacity=r.integer(sh.value("opacity"),"shadows.opacity",0,100);
        v.softness=r.integer(sh.value("softness"),"shadows.softness",0,100);
        v.distance=r.integer(sh.value("distance"),"shadows.distance",0,100);
        v.azimuth=r.integer(sh.value("azimuth"),"shadows.azimuth",-75,75);
        v.elevation=r.integer(sh.value("elevation"),"shadows.elevation",-75,75);
        v.colour=r.colour(sh.value("colour"),"shadows.colour");
    }
    if(version.toInt()==9||(version.toInt()>=10&&root.contains("reflection"))){
        const auto refl=r.object(root.value("reflection"),"reflection");
        auto &v=p.lighting.reflection;
        v.enabled=r.boolean(refl.value("enabled"),"reflection.enabled");
        v.opacity=r.integer(refl.value("opacity"),"reflection.opacity",0,100);
        v.length=r.integer(refl.value("length"),"reflection.length",10,100);
        v.gap=r.integer(refl.value("gap"),"reflection.gap",0,30);
        v.fade=r.integer(refl.value("fade"),"reflection.fade",0,100);
    }
    if(version.toInt()==10||(version.toInt()>=11&&root.contains("occlusion"))){
        const auto ao=r.object(root.value("occlusion"),"occlusion");
        auto &v=p.lighting.occlusion;
        v.enabled=r.boolean(ao.value("enabled"),"occlusion.enabled");
        v.strength=r.integer(ao.value("strength"),"occlusion.strength",0,100);
        v.radius=r.integer(ao.value("radius"),"occlusion.radius",2,60);
    }
    if(version.toInt()==11||(version.toInt()>=12&&root.contains("backdrop"))){
        auto o=r.object(root.value("backdrop"),"backdrop");auto &b=p.backdrop;
        b.mode=BackgroundMode(r.integer(o.value("mode"),"backdrop.mode",0,3));
        b.secondary=r.colour(o.value("secondary"),"backdrop.secondary");
        b.angle=r.integer(o.value("angle"),"backdrop.angle",0,360);
        b.centerX=r.integer(o.value("centerX"),"backdrop.centerX",0,100);
        b.centerY=r.integer(o.value("centerY"),"backdrop.centerY",0,100);
        b.radius=r.integer(o.value("radius"),"backdrop.radius",20,200);
        b.fit=BackgroundFit(r.integer(o.value("fit"),"backdrop.fit",0,2));
        b.opacity=r.integer(o.value("opacity"),"backdrop.opacity",0,100);
        const auto name=r.string(o.value("name"),"backdrop.name",200);
        const auto asset=o.value("png");
        if(!asset.isNull()){
            auto encoded=r.string(asset,"backdrop.png",4*((MaxBackgroundBytes+2)/3)).toLatin1();
            const auto bytes=QByteArray::fromBase64(encoded);QString reason;
            if(bytes.toBase64()!=encoded||!decodeBackgroundPng(bytes,name,b.image,reason))r.bad("backdrop.png");
        }else if(!name.isEmpty())r.bad("backdrop.name");
    }
    if(version.toInt()==12||(version.toInt()>=13&&root.contains("customShape"))){
        const auto object=r.object(root.value("customShape"),"customShape");auto &d=p.geometry.design;
        d.useCustomShape=r.boolean(object.value("active"),"customShape.active");
        const auto name=r.string(object.value("name"),"customShape.name",200);
        const auto encoded=r.string(object.value("svg"),"customShape.svg",4*((MaxSvgBytes+2)/3)).toLatin1();
        const auto bytes=QByteArray::fromBase64(encoded);QString reason;
        if(bytes.toBase64()!=encoded||!parseSvgShape(bytes,name,d.customShape,reason)||!usableSvgShape(d.customShape))r.bad("customShape.svg");
    }
    if(version.toInt()==14||version.toInt()==15||(version.toInt()>=16&&root.contains("svgSizing"))){
        const auto o=r.object(root.value("svgSizing"),"svgSizing");auto &d=p.geometry.design;auto &s=d.svgSize;
        if(version.toInt()>=15){
            s.fixedSize=r.boolean(o.value("fixedSize"),"svgSizing.fixedSize");
            s.offsetX=r.integer(o.value("offsetX"),"svgSizing.offsetX",-MaxSvgOffset,MaxSvgOffset);
            s.offsetY=r.integer(o.value("offsetY"),"svgSizing.offsetY",-MaxSvgOffset,MaxSvgOffset);
            s.rotation=r.integer(o.value("rotation"),"svgSizing.rotation",-MaxSvgRotation,MaxSvgRotation);
        }
        const int low=s.fixedSize?MinSvgDimension:MinSvgScale,high=s.fixedSize?MaxSvgDimension:MaxSvgScale;
        s.width=r.integer(o.value("width"),"svgSizing.width",low,high);
        s.height=r.integer(o.value("height"),"svgSizing.height",low,high);
        s.lockOriginal=r.boolean(o.value("lockOriginal"),"svgSizing.lockOriginal");
        if(!d.customShape.valid()||!s.valid())r.bad("svgSizing");
    }
    if(version.toInt()>=19){
        const auto o=r.object(root.value("letteringTransform"),"letteringTransform");auto &t=p.geometry.lettering;
        t.width=r.integer(o.value("width"),"letteringTransform.width",MinLetteringScale,MaxLetteringScale);
        t.height=r.integer(o.value("height"),"letteringTransform.height",MinLetteringScale,MaxLetteringScale);
        t.offsetX=r.integer(o.value("offsetX"),"letteringTransform.offsetX",-MaxLetteringOffset,MaxLetteringOffset);
        t.offsetY=r.integer(o.value("offsetY"),"letteringTransform.offsetY",-MaxLetteringOffset,MaxLetteringOffset);
        t.rotation=r.integer(o.value("rotation"),"letteringTransform.rotation",-MaxLetteringRotation,MaxLetteringRotation);
        t.lockOriginal=r.boolean(o.value("lockOriginal"),"letteringTransform.lockOriginal");
        if(!t.valid())r.bad("letteringTransform");
    }
    if(version.toInt()==13||version.toInt()>=16||(version.toInt()>=14&&root.contains("animation"))){
        const auto o=r.object(root.value("animation"),"animation");auto &a=p.animation;
        a.mode=MotionMode(r.integer(o.value("mode"),"animation.mode",0,version.toInt()>=18?int(MotionMode::Count)-1:version.toInt()>=17?int(MotionMode::CustomKeys):version.toInt()>=16?LegacyMotionCount-1:4));
        a.durationMs=r.integer(o.value("durationMs"),"animation.durationMs",250,60000);
        a.fps=r.integer(o.value("fps"),"animation.fps",1,60);
        a.startAngle=r.integer(o.value("startAngle"),"animation.startAngle",-720,720);
        a.endAngle=r.integer(o.value("endAngle"),"animation.endAngle",-720,720);
        a.loop=r.boolean(o.value("loop"),"animation.loop");
        a.previewSpeed=r.integer(o.value("previewSpeed"),"animation.previewSpeed",25,200);
        if(version.toInt()>=16){
            a.strength=r.integer(o.value("strength"),"animation.strength",25,200);
            a.easing=MotionEasing(r.integer(o.value("easing"),"animation.easing",0,3));
        }
        if(version.toInt()>=17){
            a.scope=MotionScope(r.integer(o.value("scope"),"animation.scope",0,3));
            a.stagger=r.integer(o.value("stagger"),"animation.stagger",0,90);
            a.cycles=r.integer(o.value("cycles"),"animation.cycles",1,8);
            a.crawlTilt=r.integer(o.value("crawlTilt"),"animation.crawlTilt",0,75);
            a.crawlPerspective=r.integer(o.value("crawlPerspective"),"animation.crawlPerspective",0,45);
            a.reverse=r.boolean(o.value("reverse"),"animation.reverse");
            a.alternate=r.boolean(o.value("alternate"),"animation.alternate");
            a.crawlFade=r.boolean(o.value("crawlFade"),"animation.crawlFade");
            const auto keys=r.array(o.value("keys"),"animation.keys");
            if(keys.size()>64)r.bad("animation.keys");
            else for(const auto &key:keys){
                const auto k=r.array(key,"animation.key",8);
                if(k.size()!=8)continue;
                a.keys.append({r.integer(k[0],"key.time",0,1000),r.integer(k[1],"key.x",-250,250),r.integer(k[2],"key.y",-250,250),
                    r.integer(k[3],"key.zoom",5,300),r.integer(k[4],"key.rx",-720,720),r.integer(k[5],"key.ry",-720,720),
                    r.integer(k[6],"key.rz",-720,720),r.integer(k[7],"key.opacity",0,100)});
            }
        }
        if(version.toInt()==18||(version.toInt()>=19&&a.mode==MotionMode::Timeline)){
            QString issue;if(a.mode!=MotionMode::Timeline||!decodeTimelineTracks(o.value("tracks"),a.tracks,issue))r.bad("animation.tracks");
        }else if(version.toInt()>=19&&o.contains("tracks"))r.bad("animation.tracks");
        if(!validAnimation(a))r.bad("animation");
    }
    const auto camera=r.object(root.value("camera"),"camera");
    p.angles=r.angles(camera.value("angles"),"camera.angles");p.fitAngles=r.angles(camera.value("fitAngles"),"camera.fitAngles");
    p.zoom=float(r.real(camera.value("zoom"),"camera.zoom",double(.3f),4));
    const auto offset=r.array(camera.value("pan"),"camera.pan",2);
    if(offset.size()==2)p.pan={r.real(offset.at(0),"camera.pan.x",-1,1),r.real(offset.at(1),"camera.pan.y",-1,1)};
    if(!r.error.isEmpty()){error=r.error;return false;}
    project=std::move(p);return true;
}
bool readNativeProject(const QString &path,NativeProject &project,QString &error){
    if(!nativeSuffix(path)){error="Select an .rbsb3d project file.";return false;}
    if(!Practice::mayRead(path,error))return false;
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    if(file.size()>MaxBytes){error="Project exceeds the 48 MiB file limit.";return false;}
    const auto data=file.read(MaxBytes+1);
    if(file.error()!=QFileDevice::NoError){error=file.errorString();return false;}
    return decodeNativeProject(data,project,error);
}
bool writeNativeProject(const QString &path,const NativeProject &project,QString &error){
    if(!nativeSuffix(path)){error="Save editable projects with the .rbsb3d extension.";return false;}
    const auto data=encodeNativeProject(project);
    NativeProject validated;
    if(!decodeNativeProject(data,validated,error))return false;
    if(!Practice::mayWrite(path,error))return false;
    // No direct-write fallback: never truncate the previous saved version
    // if the temporary write or atomic replacement fails.
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
    if(file.write(data)!=data.size()){error=file.errorString();file.cancelWriting();return false;}
    if(!file.commit()){error=file.errorString();return false;}
    return true;
}
int nativeProjectTest(){
    auto fail=[](const QString &why){qCritical()<<"Native project regression:"<<why;return 1;};
    NativeProject p;
    p.text=QString::fromUtf8(u8"RBSB\n\nA😀 café\n");
    p.font=QFont("DejaVu Sans",12,QFont::Bold,true);
    p.geometry.runs={{0,4,"DejaVu Serif",125,true,false},{6,int(p.text.size())-7,"DejaVu Sans",27,false,true}};
    auto &part=p.geometry.runs[1].part;part.depth=8;part.width=12;part.profile=30;part.finish=6;
    part.colours[0]=QColor::fromRgba64(12345,45678,50000,65535);part.colours[4]=QColor("#fedcba");
    p.geometry.depth=.31f;p.geometry.bevelWidth=.036f;p.geometry.profile=33;p.geometry.quality=MeshQuality::Ultra;
    p.geometry.tracking=116;p.geometry.lineSpacing=91;p.geometry.align=TextAlign::Right;
    p.geometry.design={DesignMode::Border,DesignShape::RoundedRectangle,27,19,12,22,QColor::fromRgba64(9854,22782,49191,65535),9};
    p.geometry.design.profile=12;p.geometry.design.surfaceOverrides[0]=QColor("#123456");
    p.geometry.design.surfaceOverrides[1]=QColor::fromRgba64(1000,20480,59999,65535);
    p.geometry.design.advanced={15,72,18,44,211};
    p.look.front=QColor::fromRgba64(4321,55678,65432,65535);p.look.finish=SurfaceFinish::Chrome;p.look.advanced={37,84,62,53,167};
    QString assetError;
    if(!makeTexturePreset(0,p.look.textures[0],assetError)||!makeTexturePreset(3,p.look.textures[2],assetError))
        return fail("texture fixtures: "+assetError);
    if(!makeTexturePreset(1,p.geometry.design.textures[0],assetError)||!makeTexturePreset(4,p.geometry.design.textures[3],assetError))
        return fail("panel texture fixtures: "+assetError);
    p.geometry.design.textures[0].scale=186;p.geometry.design.textures[3].rotation=45;
    p.look.textures[0].scale=135;p.look.textures[0].rotation=-17;p.look.textures[0].offsetX=19;
    p.look.textures[2].bump=49;p.look.textures[2].enabled=false;
    p.lighting.lights[2]={-146.75f,36.25f,1.45f,QColor("#ffa946"),true};
    p.lighting.ambient=.3725f;p.angles={12.34f,-24.56f,3.21f};p.fitAngles={0,60,0};p.zoom=1.237f;p.pan={.0825,-.0575};
    const auto bytes=encodeNativeProject(p);
    NativeProject restored;QString error;
    if(!decodeNativeProject(bytes,restored,error)||encodeNativeProject(restored)!=bytes)return fail("complete state round trip: "+error);
    QTemporaryDir dir;if(!dir.isValid())return fail("temporary directory");
    const auto path=dir.filePath("Artwork.rbsb3d");
    if(!writeNativeProject(path,p,error)||!readNativeProject(path,restored,error)||encodeNativeProject(restored)!=bytes)
        return fail("atomic save/reopen: "+error);
    const auto root=QJsonDocument::fromJson(bytes).object();
    auto reject=[&](const QByteArray &bad){
        NativeProject previous=p;QString reason;
        return !decodeNativeProject(bad,previous,reason)&&!reason.isEmpty()&&encodeNativeProject(previous)==bytes;
    };
    auto changed=root;changed["version"]=15;
    if(!reject(QJsonDocument(changed).toJson())||!reject(bytes.left(bytes.size()/2))||!reject("{}")||
       !reject(QByteArray(MaxBytes+1,'x')))return fail("corrupt/foreign/future/oversized input");
    auto shadowed=p;shadowed.lighting.shadows={true,false,78,54,35,42,-21,QColor("#302544")};
    const auto shadowBytes=encodeNativeProject(shadowed);
    if(QJsonDocument::fromJson(shadowBytes).object().value("version").toInt()!=7||
       !decodeNativeProject(shadowBytes,restored,error)||encodeNativeProject(restored)!=shadowBytes||
       !(restored.lighting.shadows==shadowed.lighting.shadows))return fail("schema seven shadow round trip");
    auto badShadow=QJsonDocument::fromJson(shadowBytes).object();auto settings=badShadow.value("shadows").toObject();
    settings["softness"]=101;badShadow["shadows"]=settings;
    if(!reject(QJsonDocument(badShadow).toJson())||!decodeNativeProject(bytes,restored,error)||
       !(restored.lighting.shadows==ShadowSettings{}))return fail("shadow range and legacy defaults");
    // Schema 8 embeds a selected image once even when several independent
    // run/surface assignments share it. Empty assigned slots strip defaults.
    auto selected=shadowed;
    selected.geometry.runs[0].part.textures[0]={true,p.look.textures[0]};
    selected.geometry.runs[1].part.textures[1]={true,p.look.textures[0]};
    selected.geometry.runs[1].part.textures[0]={true,SurfaceTexture{}};
    selected.geometry.runs[0].part.textures[0].texture.rotation=18;
    selected.geometry.runs[0].part.textures[0].texture.tint=true;
    selected.geometry.design.textures[0].tint=true;
    const auto selectedBytes=encodeNativeProject(selected);
    const auto selectedRoot=QJsonDocument::fromJson(selectedBytes).object();
    if(selectedRoot.value("version").toInt()!=8||selectedRoot.value("selectedTextureAssets").toObject().size()!=1||
       !decodeNativeProject(selectedBytes,restored,error)||encodeNativeProject(restored)!=selectedBytes||
       restored.geometry.runs[0].part.textures[0]!=selected.geometry.runs[0].part.textures[0]||
       !restored.geometry.runs[1].part.textures[0].assigned||restored.geometry.runs[1].part.textures[0].texture.active())
        return fail("schema eight selected texture round trip: "+error);
    auto reflecting=selected;reflecting.lighting.reflection={true,68,51,4,92};
    const auto reflectionBytes=encodeNativeProject(reflecting);
    auto reflectedRoot=QJsonDocument::fromJson(reflectionBytes).object();
    if(reflectedRoot.value("version").toInt()!=9||!decodeNativeProject(reflectionBytes,restored,error)||
       !(restored.lighting.reflection==reflecting.lighting.reflection)||encodeNativeProject(restored)!=reflectionBytes)
        return fail("schema nine reflection with selected textures and shadows: "+error);
    auto reflectionOnly=p;reflectionOnly.lighting.reflection={true,70,45,3,90};
    const auto onlyBytes=encodeNativeProject(reflectionOnly);
    if(!decodeNativeProject(onlyBytes,restored,error)||encodeNativeProject(restored)!=onlyBytes)
        return fail("reflection without selected assets: "+error);
    auto invalidReflection=reflectedRoot.value("reflection").toObject();invalidReflection["length"]=0;
    reflectedRoot["reflection"]=invalidReflection;
    if(!reject(QJsonDocument(reflectedRoot).toJson())||
       !decodeNativeProject(shadowBytes,restored,error)||!(restored.lighting.reflection==ReflectionSettings{}))
        return fail("reflection bounds and legacy defaults");
    auto occluded=reflecting;occluded.lighting.occlusion={true,86,44};
    const auto aoBytes=encodeNativeProject(occluded);
    auto aoRoot=QJsonDocument::fromJson(aoBytes).object();
    if(aoRoot.value("version").toInt()!=10||!decodeNativeProject(aoBytes,restored,error)||
       !(restored.lighting.occlusion==occluded.lighting.occlusion)||encodeNativeProject(restored)!=aoBytes)
        return fail("schema ten occlusion with shadows, reflection and selected textures: "+error);
    auto aoOnly=p;aoOnly.lighting.occlusion={true,70,30};const auto aoOnlyBytes=encodeNativeProject(aoOnly);
    if(!decodeNativeProject(aoOnlyBytes,restored,error)||encodeNativeProject(restored)!=aoOnlyBytes||
       !(restored.lighting.reflection==ReflectionSettings{}))return fail("occlusion alone without reflection or selection textures");
    auto invalidAo=aoRoot.value("occlusion").toObject();invalidAo["radius"]=61;aoRoot["occlusion"]=invalidAo;
    if(!reject(QJsonDocument(aoRoot).toJson())||!decodeNativeProject(reflectionBytes,restored,error)||
       !(restored.lighting.occlusion==AmbientOcclusionSettings{}))return fail("occlusion range and schema nine compatibility");
    auto scene=occluded;scene.backdrop.mode=BackgroundMode::Image;scene.backdrop.fit=BackgroundFit::Fit;
    scene.backdrop.angle=31;scene.backdrop.centerX=13;scene.backdrop.radius=155;scene.backdrop.opacity=73;
    const auto &source=p.look.textures[0];QString bgError;
    if(!decodeBackgroundPng(source.png,"backdrop.png",scene.backdrop.image,bgError))return fail("background fixture: "+bgError);
    const auto bgBytes=encodeNativeProject(scene);auto bgRoot=QJsonDocument::fromJson(bgBytes).object();
    if(bgRoot.value("version").toInt()!=11||!decodeNativeProject(bgBytes,restored,error)||
       !(restored.backdrop==scene.backdrop)||encodeNativeProject(restored)!=bgBytes||
       !(restored.lighting.occlusion==scene.lighting.occlusion))return fail("schema eleven full round trip: "+error);
    auto gradient=p;gradient.backdrop.mode=BackgroundMode::Linear;
    const auto gradientBytes=encodeNativeProject(gradient);
    if(!decodeNativeProject(gradientBytes,restored,error)||encodeNativeProject(restored)!=gradientBytes||
       !(restored.lighting.occlusion==AmbientOcclusionSettings{}))return fail("schema eleven without AO");
    auto corrupt=bgRoot.value("backdrop").toObject();corrupt["png"]="not a png";bgRoot["backdrop"]=corrupt;
    if(!reject(QJsonDocument(bgRoot).toJson())||!decodeNativeProject(aoBytes,restored,error)||
       !(restored.backdrop==BackgroundSettings{}))return fail("invalid background and old schema defaults");
    auto custom=scene;QString svgError;
    if(!parseSvgShape("<svg><rect width='200' height='100' rx='12'/></svg>","custom.svg",custom.geometry.design.customShape,svgError))return fail(svgError);
    custom.geometry.design.useCustomShape=true;
    const auto customBytes=encodeNativeProject(custom);auto customRoot=QJsonDocument::fromJson(customBytes).object();
    if(customRoot.value("version").toInt()!=12||!decodeNativeProject(customBytes,restored,error)||
       !restored.geometry.design.useCustomShape||encodeNativeProject(restored)!=customBytes||
       nativeProjectState(restored)!=nativeProjectState(custom))return fail("schema twelve SVG round trip: "+error);
    custom.backdrop=BackgroundSettings{};custom.geometry.design.useCustomShape=false;
    const auto inactive=encodeNativeProject(custom);
    if(!decodeNativeProject(inactive,restored,error)||restored.geometry.design.useCustomShape||!restored.geometry.design.customShape.valid()||
       encodeNativeProject(restored)!=inactive)return fail("inactive portable SVG");
    auto svgObject=customRoot.value("customShape").toObject();svgObject["svg"]="invalid";customRoot["customShape"]=svgObject;
    if(!reject(QJsonDocument(customRoot).toJson())||!decodeNativeProject(bgBytes,restored,error)||
       restored.geometry.design.customShape.valid()||restored.geometry.design.useCustomShape)return fail("invalid SVG and older schema");
    NativeProject animated=custom;animated.animation={MotionMode::SwingX,3750,24,-60,55,false,125};
    const auto animationBytes=encodeNativeProject(animated);
    auto animationRoot=QJsonDocument::fromJson(animationBytes).object();
    if(animationRoot.value("version").toInt()!=13||!decodeNativeProject(animationBytes,restored,error)||
       !(restored.animation==animated.animation)||!restored.geometry.design.customShape.valid()||
       encodeNativeProject(restored)!=animationBytes||nativeProjectState(restored)!=nativeProjectState(animated))
        return fail("schema thirteen with portable assets: "+error);
    auto simpleMotion=p;simpleMotion.animation.mode=MotionMode::RotateY;
    const auto motionBytes=encodeNativeProject(simpleMotion);
    if(!decodeNativeProject(motionBytes,restored,error)||!(restored.animation==simpleMotion.animation)||
       encodeNativeProject(restored)!=motionBytes)return fail("schema thirteen without optional effects");
    for(const auto &key:QStringList{"mode","durationMs","fps","startAngle","endAngle","loop","previewSpeed"}){
        auto invalid=animationRoot;auto anim=invalid.value("animation").toObject();anim.remove(key);invalid["animation"]=anim;
        if(!reject(QJsonDocument(invalid).toJson()))return fail("missing animation field: "+key);
    }
    auto badAnimation=animationRoot;auto anim=badAnimation.value("animation").toObject();anim["fps"]=61;badAnimation["animation"]=anim;
    if(!reject(QJsonDocument(badAnimation).toJson())||!decodeNativeProject(customBytes,restored,error)||
       !(restored.animation==AnimationSettings{}))return fail("animation bounds and schema twelve compatibility");
    auto sized=animated;sized.geometry.design.svgSize={175,130,false};
    const auto sizeBytes=encodeNativeProject(sized);auto sizeRoot=QJsonDocument::fromJson(sizeBytes).object();
    if(sizeRoot.value("version").toInt()!=14||!decodeNativeProject(sizeBytes,restored,error)||
       !(restored.geometry.design.svgSize==sized.geometry.design.svgSize)||
       !(restored.animation==sized.animation)||restored.geometry.design.useCustomShape||
       encodeNativeProject(restored)!=sizeBytes||nativeProjectState(restored)!=nativeProjectState(sized))
        return fail("schema fourteen inactive SVG sizing and animation: "+error);
    sized.animation=AnimationSettings{};sized.geometry.design.useCustomShape=true;sized.geometry.design.svgSize={140,140,true};
    const auto lockedBytes=encodeNativeProject(sized);
    if(!decodeNativeProject(lockedBytes,restored,error)||!(restored.geometry.design.svgSize==sized.geometry.design.svgSize)||
       !(restored.animation==AnimationSettings{})||encodeNativeProject(restored)!=lockedBytes)
        return fail("schema fourteen sizing without motion: "+error);
    for(const auto &field:QStringList{"width","height","lockOriginal"}){
        auto bad=sizeRoot;auto size=bad.value("svgSizing").toObject();size.remove(field);bad["svgSizing"]=size;
        if(!reject(QJsonDocument(bad).toJson()))return fail("missing SVG size field: "+field);
    }
    auto badSize=sizeRoot;auto size=badSize.value("svgSizing").toObject();size["width"]=401;badSize["svgSizing"]=size;
    if(!reject(QJsonDocument(badSize).toJson()))return fail("SVG width limit");
    size["width"]=175;size["lockOriginal"]=true;badSize["svgSizing"]=size;
    if(!reject(QJsonDocument(badSize).toJson()))return fail("invalid locked proportions");
    badSize=sizeRoot;badSize.remove("customShape");
    if(!reject(QJsonDocument(badSize).toJson())||!decodeNativeProject(animationBytes,restored,error)||
       !(restored.geometry.design.svgSize==SvgSizeSettings{}))return fail("SVG sizing asset and schema thirteen compatibility");
    auto transformed=animated;transformed.geometry.design.svgSize={235,95,true,true,-25,18,30};
    const auto transformBytes=encodeNativeProject(transformed);
    const auto transformRoot=QJsonDocument::fromJson(transformBytes).object();
    if(transformRoot.value("version").toInt()!=15||!decodeNativeProject(transformBytes,restored,error)||
       !(restored.geometry.design.svgSize==transformed.geometry.design.svgSize)||
       !(restored.animation==transformed.animation)||restored.geometry.design.useCustomShape||
       nativeProjectState(restored)!=nativeProjectState(transformed)||encodeNativeProject(restored)!=transformBytes)
        return fail("schema fifteen fixed SVG transform and animation: "+error);
    for(const auto &field:QStringList{"width","height","lockOriginal","fixedSize","offsetX","offsetY","rotation"}){
        auto bad=transformRoot;auto t=bad.value("svgSizing").toObject();t.remove(field);bad["svgSizing"]=t;
        if(!reject(QJsonDocument(bad).toJson()))return fail("missing SVG transformation field: "+field);
    }
    for(const auto &field:QStringList{"width","height","offsetX","offsetY","rotation"}){
        auto bad=transformRoot;auto t=bad.value("svgSizing").toObject();t[field]=9999;bad["svgSizing"]=t;
        if(!reject(QJsonDocument(bad).toJson()))return fail("SVG transformation range: "+field);
    }
    auto noAsset=transformRoot;noAsset.remove("customShape");
    if(!reject(QJsonDocument(noAsset).toJson())||!decodeNativeProject(sizeBytes,restored,error)||
       restored.geometry.design.svgSize.hasTransform()||encodeNativeProject(restored)!=sizeBytes)
        return fail("schema fifteen asset validation and schema fourteen compatibility");
    transformed.geometry.design.svgSize={150,105,false,false,0,-15,-45};
    const auto relativeTransform=encodeNativeProject(transformed);
    if(!decodeNativeProject(relativeTransform,restored,error)||!(restored.geometry.design.svgSize==transformed.geometry.design.svgSize)||
        encodeNativeProject(restored)!=relativeTransform)return fail("schema fifteen relative SVG transform");
    auto crawl=transformed;crawl.animation={MotionMode::PerspectiveCrawl,12000,30,0,360,false,125,140,MotionEasing::Linear};
    const auto crawlBytes=encodeNativeProject(crawl);
    const auto crawlRoot=QJsonDocument::fromJson(crawlBytes).object();
    if(crawlRoot.value("version").toInt()!=16||!decodeNativeProject(crawlBytes,restored,error)||
       !(restored.animation==crawl.animation)||!(restored.geometry.design.svgSize==crawl.geometry.design.svgSize)||
       encodeNativeProject(restored)!=crawlBytes||nativeProjectState(restored)!=nativeProjectState(crawl))
        return fail("schema sixteen with transformed SVG: "+error);
    auto studio=crawl;studio.animation.mode=MotionMode::Wave;studio.animation.scope=MotionScope::Word;
    studio.animation.stagger=75;studio.animation.reverse=true;studio.animation.cycles=3;
    auto studioBytes=encodeNativeProject(studio);
    if(QJsonDocument::fromJson(studioBytes).object().value("version").toInt()!=17||
       !decodeNativeProject(studioBytes,restored,error)||!(restored.animation==studio.animation)||
       encodeNativeProject(restored)!=studioBytes)return fail("schema seventeen exact motion round trip: "+error);
    studio.animation.mode=MotionMode::CustomKeys;studio.animation.scope=MotionScope::Artwork;studio.animation.keys={{0,0,0,50,0,0,0,0},{500,25,20,110,0,45,0,100},{1000,0,0,100,0,0,0,100}};
    studioBytes=encodeNativeProject(studio);
    if(!decodeNativeProject(studioBytes,restored,error)||!(restored.animation==studio.animation))return fail("schema seventeen keyframes");
    auto timeline=studio;timeline.animation=timelineFromAnimation(studio.animation);
    TimelineTrack timelineCamera;timelineCamera.target=TrackTarget::Camera;TimelineKey k;k.pose.time=1000;k.pose.zoom=150;timelineCamera.keys={TimelineKey{},k};timeline.animation.tracks.append(timelineCamera);
    const auto timelineBytes=encodeNativeProject(timeline);
    if(QJsonDocument::fromJson(timelineBytes).object().value("version").toInt()!=18||!decodeNativeProject(timelineBytes,restored,error)||
       !(restored.animation==timeline.animation)||encodeNativeProject(restored)!=timelineBytes||nativeProjectState(restored)!=nativeProjectState(timeline))return fail("schema eighteen timeline round trip: "+error);
    // Schema nineteen can accompany legacy, advanced, studio and timeline
    // animation settings, or no motion at all. Old projects retain their
    // exact previous schema and take the neutral lettering transform.
    for(auto fixture:{p,sized,crawl,studio,timeline}){
        fixture.geometry.lettering={135,72,-8,5,13,false};
        const auto letteringBytes=encodeNativeProject(fixture);
        auto letteringRoot=QJsonDocument::fromJson(letteringBytes).object();
        if(letteringRoot.value("version").toInt()!=19||!decodeNativeProject(letteringBytes,restored,error)||
           !(restored.geometry.lettering==fixture.geometry.lettering)||!(restored.animation==fixture.animation)||
           !(restored.geometry.design.svgSize==fixture.geometry.design.svgSize)||encodeNativeProject(restored)!=letteringBytes||
           nativeProjectState(restored)!=nativeProjectState(fixture))return fail("schema nineteen lettering round trip: "+error);
        for(const auto &field:QStringList{"width","height","offsetX","offsetY","rotation","lockOriginal"}){
            auto bad=letteringRoot;auto t=bad.value("letteringTransform").toObject();t.remove(field);bad["letteringTransform"]=t;
            if(!reject(QJsonDocument(bad).toJson()))return fail("missing lettering transform field: "+field);
        }
        auto bad=letteringRoot;auto t=bad.value("letteringTransform").toObject();t["rotation"]=181;bad["letteringTransform"]=t;
        if(!reject(QJsonDocument(bad).toJson()))return fail("invalid lettering rotation");
        t["rotation"]=13;t["lockOriginal"]=true;bad["letteringTransform"]=t;
        if(!reject(QJsonDocument(bad).toJson()))return fail("invalid lettering lock");
    }
    if(!decodeNativeProject(timelineBytes,restored,error)||!(restored.geometry.lettering==LetteringTransform{})||
       encodeNativeProject(restored)!=timelineBytes)return fail("schema eighteen neutral lettering migration");
    auto wrongTimeline=QJsonDocument::fromJson(timelineBytes).object();auto wrongMotion=wrongTimeline.value("animation").toObject();wrongMotion["tracks"]=QJsonArray{};wrongTimeline["animation"]=wrongMotion;
    if(!reject(QJsonDocument(wrongTimeline).toJson()))return fail("invalid schema eighteen timeline");
    auto badKeys=QJsonDocument::fromJson(studioBytes).object();auto badMotion=badKeys.value("animation").toObject();
    badMotion["keys"]=QJsonArray{QJsonArray{0,0,0,100,0,0,0,100}};badKeys["animation"]=badMotion;
    if(!reject(QJsonDocument(badKeys).toJson()))return fail("invalid keyframe track accepted");
    auto crawlOnly=p;crawlOnly.animation=crawl.animation;
    const auto simpleCrawl=encodeNativeProject(crawlOnly);
    if(!decodeNativeProject(simpleCrawl,restored,error)||!(restored.animation==crawlOnly.animation)||
       encodeNativeProject(restored)!=simpleCrawl||restored.geometry.design.svgSize.hasTransform())
        return fail("schema sixteen without SVG");
    for(const auto &field:QStringList{"mode","strength","easing"}){
        auto brokenMotion=crawlRoot;auto m=brokenMotion.value("animation").toObject();m.remove(field);brokenMotion["animation"]=m;
        if(!reject(QJsonDocument(brokenMotion).toJson()))return fail("missing advanced animation field: "+field);
        m[field]=999;brokenMotion["animation"]=m;
        if(!reject(QJsonDocument(brokenMotion).toJson()))return fail("advanced animation range: "+field);
    }
    if(!decodeNativeProject(transformBytes,restored,error)||encodeNativeProject(restored)!=transformBytes||
       restored.animation.advanced())return fail("schema fifteen animation compatibility");
    auto broken=selectedRoot;broken["selectedTextureAssets"]=QJsonObject{};
    if(!reject(QJsonDocument(broken).toJson()))return fail("missing selected texture asset");
    auto tintOnly=p;tintOnly.look.textures[0].tint=true;
    const auto tintBytes=encodeNativeProject(tintOnly);
    if(!decodeNativeProject(tintBytes,restored,error)||encodeNativeProject(restored)!=tintBytes||!restored.look.textures[0].tint||
       !(restored.lighting.shadows==ShadowSettings{}))return fail("schema eight tint-only without shadows");
    // A genuine version-one payload has no advanced material object.
    auto old=root;old["version"]=1;old.remove("design");auto oldSurface=old.value("surface").toObject();
    oldSurface.remove("advanced");oldSurface.remove("textures");oldSurface["finish"]=int(SurfaceFinish::SatinMetal);old["surface"]=oldSurface;
    if(!decodeNativeProject(QJsonDocument(old).toJson(),restored,error)||
       restored.look.finish!=SurfaceFinish::SatinMetal||restored.look.advanced.roughness!=25||
       restored.look.advanced.ior!=145||restored.look.textures[0].active())return fail("version one backward compatibility: "+error);
    auto v2=root;v2["version"]=2;v2.remove("design");auto v2surf=v2.value("surface").toObject();v2surf.remove("textures");v2["surface"]=v2surf;
    if(!decodeNativeProject(QJsonDocument(v2).toJson(),restored,error)||
       restored.look.advanced.ior!=167||restored.look.textures[0].active())return fail("version two migration");
    auto v3=root;v3["version"]=3;v3.remove("design");
    if(!decodeNativeProject(QJsonDocument(v3).toJson(),restored,error)||restored.geometry.design.mode!=DesignMode::Text||
       !restored.look.textures[0].active()||restored.look.textures[0].digest!=p.look.textures[0].digest)return fail("version three design migration");
    auto v4=root;v4["version"]=4;auto v4design=v4.value("design").toObject();
    for(const auto &key:{"profile","surfaceOverrides","advanced","textures"})v4design.remove(key);
    v4["design"]=v4design;
    if(!decodeNativeProject(QJsonDocument(v4).toJson(),restored,error)||
       restored.geometry.design.mode!=DesignMode::Border||restored.geometry.design.profile!=2||
       restored.geometry.design.surfaceOverrides[0].isValid()||restored.geometry.design.advanced.ior!=167||
       restored.geometry.design.textures[0].active())return fail("version four panel migration");
    // Every new stable shape ID round-trips. Old four shapes continue
    // saving as schema 5 so dev2 can still reopen those projects.
    if(root.value("version").toInt()!=5)return fail("legacy shape project version");
    for(int i=0;i<int(DesignShape::Count);++i){
        NativeProject fixture;fixture.geometry.design.shape=DesignShape(i);
        fixture.geometry.design.mode=DesignMode::Border;
        const auto shapeBytes=encodeNativeProject(fixture);
        const auto shapeRoot=QJsonDocument::fromJson(shapeBytes).object();
        if(shapeRoot.value("version").toInt()!=(i<4?5:6)||!decodeNativeProject(shapeBytes,restored,error)||
           restored.geometry.design.shape!=DesignShape(i)||encodeNativeProject(restored)!=shapeBytes)return fail("shape project ID round trip");
    }
    changed=root;auto invalidShape=root.value("design").toObject();invalidShape["shape"]=int(DesignShape::Octagon);changed["design"]=invalidShape;
    if(!reject(QJsonDocument(changed).toJson()))return fail("schema five rejects unsupported shape");
    changed["version"]=6;invalidShape["shape"]=int(DesignShape::Count);changed["design"]=invalidShape;
    if(!reject(QJsonDocument(changed).toJson()))return fail("schema six rejects invalid shape index");
    changed=root;auto badDesign=root.value("design").toObject();badDesign["profile"]=999;changed["design"]=badDesign;
    if(!reject(QJsonDocument(changed).toJson()))return fail("invalid panel profile");
    changed=root;badDesign=root.value("design").toObject();auto panelTextures=badDesign.value("textures").toArray();
    auto badPanelTexture=panelTextures.at(0).toObject();badPanelTexture["rotation"]=181;panelTextures[0]=badPanelTexture;
    badDesign["textures"]=panelTextures;changed["design"]=badDesign;
    if(!reject(QJsonDocument(changed).toJson()))return fail("invalid panel texture transform");
    changed=root;badDesign=root.value("design").toObject();badDesign["mode"]=5;changed["design"]=badDesign;
    if(!reject(QJsonDocument(changed).toJson()))return fail("invalid design mode");
    changed=root;badDesign=root.value("design").toObject();badDesign["borderWidth"]=0;changed["design"]=badDesign;
    if(!reject(QJsonDocument(changed).toJson()))return fail("invalid border width");
    changed=root;auto corruptSurface=root.value("surface").toObject();auto textureArray=corruptSurface.value("textures").toArray();
    auto badTexture=textureArray.at(0).toObject();badTexture["png"]="bad!";textureArray[0]=badTexture;
    corruptSurface["textures"]=textureArray;changed["surface"]=corruptSurface;
    if(!reject(QJsonDocument(changed).toJson()))return fail("invalid embedded texture");
    changed=root;corruptSurface=root.value("surface").toObject();textureArray=corruptSurface.value("textures").toArray();
    badTexture=textureArray.at(0).toObject();badTexture["scale"]=0;textureArray[0]=badTexture;
    corruptSurface["textures"]=textureArray;changed["surface"]=corruptSurface;
    if(!reject(QJsonDocument(changed).toJson()))return fail("invalid texture transform");
    changed=root;auto surface=changed.value("surface").toObject();auto material=surface.value("advanced").toObject();
    material["ior"]=300;surface["advanced"]=material;changed["surface"]=surface;
    if(!reject(QJsonDocument(changed).toJson()))return fail("invalid material range");
    changed=root;auto geometry=root.value("geometry").toObject();auto runs=geometry.value("runs").toArray();
    auto second=runs.at(1).toObject();second["start"]=1;runs[1]=second;geometry["runs"]=runs;changed["geometry"]=geometry;
    if(!reject(QJsonDocument(changed).toJson()))return fail("overlapping runs");
    changed=root;auto camera=root.value("camera").toObject();camera["zoom"]=99;changed["camera"]=camera;
    if(!reject(QJsonDocument(changed).toJson()))return fail("invalid camera");
    changed=root;geometry=root.value("geometry").toObject();geometry["depth"]="32";changed["geometry"]=geometry;
    if(!reject(QJsonDocument(changed).toJson()))return fail("wrong field type");
    auto invalid=p;invalid.geometry.depth=99;
    if(writeNativeProject(path,invalid,error)||!readNativeProject(path,restored,error)||encodeNativeProject(restored)!=bytes)
        return fail("failed save destroyed previous version");
    if(writeNativeProject(dir.filePath("source.x3d"),p,error)||writeNativeProject(dir.filePath("missing/file.rbsb3d"),p,error))
        return fail("unsafe or unwritable output path");
    p.geometry.runs[1].part.depth=17;
    if(!writeNativeProject(path,p,error)||!readNativeProject(path,restored,error)||encodeNativeProject(restored)!=encodeNativeProject(p))return fail("overwrite update");
    NativeProject blank;
    if(!decodeNativeProject(encodeNativeProject(blank),restored,error)||!restored.text.isEmpty())return fail("blank project");
    qInfo()<<"Native project codec passed: UTF-16, exact 16-bit colour, typography, per-part overrides, light and camera, round trip, version/type/range validation, atomic update and failed-save protection.";
    return 0;
}

