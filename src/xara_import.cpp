#include "xara_import.h"
#include <QXmlStreamReader>
#include <QFontDatabase>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace {
bool number(const QString &s,double &n){bool ok=false;n=s.trimmed().toDouble(&ok);return ok&&std::isfinite(n);}
float clamped(const QString &s,float old,float low,float high,float scale=1){
    double n=0;if(!number(s,n))return old;return float(std::clamp(n*scale,double(low),double(high)));
}
bool flag(const QString &s){return s.trimmed().compare("true",Qt::CaseInsensitive)==0||s.trimmed()=="1";}
QColor readColour(QXmlStreamReader &xml,QColor fallback){
    float h=0,s=0,v=0;bool found=false;
    while(xml.readNextStartElement()){
        const auto tag=xml.name().toString();auto val=xml.readElementText(QXmlStreamReader::SkipChildElements);
        if(tag=="H")h=clamped(val,0,0,1,.001f);
        else if(tag=="S")s=clamped(val,0,0,1,.001f);
        else if(tag=="V"){v=clamped(val,0,0,1,.001f);found=true;}
    }
    return found?QColor::fromHsvF(h==1?0:h,s,v):fallback;
}
bool equal(const TextStyleRun &a,const TextStyleRun &b){
    return a.family==b.family&&a.sizePercent==b.sizePercent&&a.bold==b.bold&&a.italic==b.italic;
}
bool readText(QXmlStreamReader &xml,XaraImport &p){
    TextStyleRun style;style.family=p.font.family();bool seen=false;
    bool depthSet=false,faceSet=false,sideSet=false;
    bool mixedGeometry=false,mixedColours=false;
    while(xml.readNextStartElement()){
        const auto tag=xml.name().toString();
        if(tag=="FrontColour"){
            auto c=readColour(xml,p.face);
            if(!faceSet){p.face=c;faceSet=true;}else if(c!=p.face)mixedColours=true;
            continue;
        }
        if(tag=="SideColour"){
            auto c=readColour(xml,p.side);
            if(!sideSet){p.side=c;sideSet=true;}else if(c!=p.side)mixedColours=true;
            continue;
        }
        if(tag=="Text"||tag=="Page"){xml.skipCurrentElement();p.warnings<<"Nested text/page data was not imported.";continue;}
        const auto value=xml.readElementText(QXmlStreamReader::SkipChildElements);
        if(tag=="Font"){
            if(!value.trimmed().isEmpty()){style.family=value.trimmed().left(256);if(!seen)p.font.setFamily(style.family);}
        } else if(tag=="Size"){
            // Xara size records are relative to the fitted headline. Exact scaling is not calibrated.
            style.sizePercent=qRound(clamped(value,100,10,300));
        } else if(tag=="Bold"){style.bold=flag(value);}
        else if(tag=="Italic"){style.italic=flag(value);}
        else if(tag=="LineSpacing"){p.geometry.lineSpacing=clamped(value,100,50,250);}
        else if(tag=="ExtrudeDepth"){
            float d=clamped(value,p.geometry.depth,.01f,1,.01f);
            if(!depthSet){p.geometry.depth=d;depthSet=true;}else if(std::abs(d-p.geometry.depth)>1e-4f)mixedGeometry=true;
        } else if(tag=="BevelType"){
            double n=0;if(number(value,n)&&n>0){p.geometry.profile=2;p.geometry.bevelWidth=.025f;}
        } else if(tag=="Kerning"||tag=="Tracking"){
            if(value.trimmed()!="0"&&!value.trimmed().isEmpty())p.warnings<<"Xara kerning/tracking records are not yet imported.";
        } else if(tag=="Char"){
            bool ok=false;uint cp=value.trimmed().toUInt(&ok);
            if(!ok||cp>0x10ffff||cp==0){p.error="Invalid Xara character code.";return false;}
            QString piece;
            if(cp==13||cp==10){
                if(cp==10&&p.text.endsWith('\n'))continue;
                piece="\n";
            } else if(cp<=0xffff)piece=QChar(ushort(cp));
            else {char32_t u=char32_t(cp);piece=QString::fromUcs4(&u,1);}
            if(p.text.size()+piece.size()>2000){p.error="Xara project exceeds the 2,000-character import limit.";return false;}
            int start=int(p.text.size());p.text+=piece;seen=true;
            if(!p.geometry.runs.empty()&&equal(p.geometry.runs.back(),style)&&
               p.geometry.runs.back().start+p.geometry.runs.back().length==start)
                p.geometry.runs.back().length+=int(piece.size());
            else {auto r=style;r.start=start;r.length=int(piece.size());p.geometry.runs.push_back(r);}
        }
    }
    if(mixedGeometry)p.warnings<<"Mixed extrusion depths are approximated with the first depth.";
    if(mixedColours)p.warnings<<"Mixed character colours are approximated with the first face/side colours.";
    if(p.geometry.profile)p.warnings<<"Xara bevel style is approximated with an original rounded bevel.";
    return !xml.hasError();
}
}
XaraImport importXara3D(QIODevice &source){
    XaraImport p;
    constexpr qint64 limit=16*1024*1024;
    const auto data=source.read(limit+1);
    if(data.size()>limit||!source.atEnd()){p.error="Xara project exceeds the 16 MiB import limit.";return p;}
    QXmlStreamReader xml(data);
    xml.setEntityExpansionLimit(4096);
    while(!xml.atEnd()&&!xml.isStartElement()){
        auto t=xml.readNext();
        if(t==QXmlStreamReader::DTD){p.error="DTD declarations are not allowed in imported projects.";return p;}
    }
    if(xml.hasError()||xml.name()!=QStringLiteral("Xara3D")){
        p.error="Not a supported Xara3D XML project. Standard X3D scenes are a different format.";return p;
    }
    bool haveText=false,hasLights=false,hasAnimation=false,hasTexture=false,hasShape=false,hasShadow=false,hasCamera=false;
    while(xml.readNextStartElement()){
        auto tag=xml.name().toString();
        if(tag=="Text"){
            if(haveText){p.warnings<<"Only the first text block is imported.";xml.skipCurrentElement();continue;}
            haveText=true;if(!readText(xml,p)){if(p.error.isEmpty())p.error=xml.errorString();return p;}continue;
        }
        if(tag=="BackgroundColour"){p.background=readColour(xml,p.background);continue;}
        if(tag=="Textures"){if(xml.readNextStartElement()){hasTexture=true;xml.skipCurrentElement();while(xml.readNextStartElement())xml.skipCurrentElement();}continue;}
        if(tag.startsWith("Lighting")){hasLights=true;xml.skipCurrentElement();continue;}
        if(tag=="Thumbnail"){xml.skipCurrentElement();continue;}
        const auto val=xml.readElementText(QXmlStreamReader::SkipChildElements);
        if(tag=="Version")p.version=val;
        else if(tag=="ObserverTheta"){p.rx=clamped(val,p.rx,-180,180);hasCamera=true;}
        else if(tag=="ObserverPhi"){p.ry=clamped(val,p.ry,-180,180);hasCamera=true;}
        else if(tag=="ObserverRho"){p.rz=clamped(val,p.rz,-180,180);hasCamera=true;}
        else if(tag=="Animated")hasAnimation=flag(val);
        else if(tag=="Shadow")hasShadow=flag(val);
        else if(tag=="Button"||tag=="Board"||tag=="BoardWithHoles"||tag=="Border"){
            if(flag(val)){
                hasShape=true;
                const auto mode=tag=="Button"?DesignMode::Button:tag=="Board"?DesignMode::Board:
                    tag=="BoardWithHoles"?DesignMode::Cutout:DesignMode::Border;
                if(int(mode)>int(p.geometry.design.mode))p.geometry.design.mode=mode;
            }
        }
        else if(tag.endsWith("TextureID")&&!val.trimmed().isEmpty())hasTexture=true;
    }
    while(!xml.atEnd())xml.readNext();
    if(xml.hasError()){p.error=xml.errorString();return p;}
    if(!haveText||p.text.trimmed().isEmpty()){p.error="Project has no supported editable text.";return p;}
    for(qsizetype i=0;i<p.text.size();++i){
        if(p.text.at(i).isHighSurrogate()){
            if(++i>=p.text.size()||!p.text.at(i).isLowSurrogate()){p.error="Invalid Unicode in Xara text.";return p;}
        }else if(p.text.at(i).isLowSurrogate()){p.error="Invalid Unicode in Xara text.";return p;}
    }
    if(hasLights)p.warnings<<"Original light settings are not yet applied.";
    if(hasAnimation)p.warnings<<"Animation is not yet imported.";
    if(hasTexture)p.warnings<<"Texture data is not yet imported.";
    if(hasShape){p.geometry.design.colour=p.side;
        p.warnings<<"Button/board/border mode is approximated with RBSB's original oval design; original outlines, dimensions and panel materials are not imported.";}
    if(hasShadow)p.warnings<<"Shadows are not yet imported.";
    if(hasCamera)p.warnings<<"Camera angles are approximate; original perspective is not yet calibrated.";
    p.warnings<<"Relative text size, HSV colours and extrusion are interpreted approximately.";
    QSet<QString> missing;const auto fonts=QFontDatabase::families();
    for(const auto &r:p.geometry.runs)if(!fonts.contains(r.family,Qt::CaseInsensitive))missing.insert(r.family);
    for(const auto &fam:missing)p.warnings<<"Missing local font: "+fam+" (system fallback will be used).";
    p.warnings.removeDuplicates();p.ok=true;return p;
}
