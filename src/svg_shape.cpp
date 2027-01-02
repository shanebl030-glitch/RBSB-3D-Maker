#include "svg_shape.h"
#include "practice.h"
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTransform>
#include <QXmlStreamReader>
#include <QMap>
#include <QDebug>
#include <algorithm>
#include <cmath>

namespace {
constexpr double Pi=3.14159265358979323846,Bound=1e8;
bool bounded(double n){return std::isfinite(n)&&std::abs(n)<=Bound;}
bool bounded(QPointF p){return bounded(p.x())&&bounded(p.y());}
struct Scan {
    QString s; qsizetype i=0;
    void spaces(){while(i<s.size()&&(s[i].isSpace()||s[i]==','))++i;}
    bool end(){spaces();return i==s.size();}
    QChar peek(){spaces();return i<s.size()?s[i]:QChar();}
    bool number(double &n){
        spaces();static const QRegularExpression re(R"([+-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)");
        const auto m=re.match(s,i,QRegularExpression::NormalMatch,QRegularExpression::AnchorAtOffsetMatchOption);
        if(!m.hasMatch())return false;bool ok=false;n=m.captured().toDouble(&ok);i=m.capturedEnd();return ok&&bounded(n);
    }
    bool flag(double &n){spaces();if(i>=s.size()||(s[i]!='0'&&s[i]!='1'))return false;n=s[i++]=='1'?1:0;return true;}
    bool point(QPointF &p){double x,y;if(!number(x)||!number(y))return false;p={x,y};return true;}
};
// SVG endpoint elliptical arc converted into short cubic segments. The
// maximum 45 degree span keeps approximation error below visible 8K scale.
bool arc(QPainterPath &p,QPointF start,QPointF end,double rx,double ry,double degrees,bool large,bool sweep){
    rx=std::abs(rx);ry=std::abs(ry);
    if(start==end)return true;
    if(rx<1e-9||ry<1e-9){p.lineTo(end);return true;}
    const double phi=std::fmod(degrees,360.)*Pi/180.,co=std::cos(phi),si=std::sin(phi);
    const auto mid=(start+end)/2,d=(start-end)/2;
    const double x=co*d.x()+si*d.y(),y=-si*d.x()+co*d.y();
    const double lam=x*x/(rx*rx)+y*y/(ry*ry);
    if(lam>1){const double k=std::sqrt(lam);rx*=k;ry*=k;}
    const double nx=x/rx,ny=y/ry,den=nx*nx+ny*ny;
    if(den<=1e-30){p.lineTo(end);return true;}
    const double factor=(large==sweep?-1.:1.)*std::sqrt(std::max(0.,(1-den)/den));
    const double cx=factor*rx*ny,cy=-factor*ry*nx;
    const QPointF center(mid.x()+co*cx-si*cy,mid.y()+si*cx+co*cy);
    const double a=std::atan2((y-cy)/ry,(x-cx)/rx);
    double delta=std::atan2((-y-cy)/ry,(-x-cx)/rx)-a;
    if(sweep&&delta<0)delta+=2*Pi;if(!sweep&&delta>0)delta-=2*Pi;
    const int segments=std::max(1,int(std::ceil(std::abs(delta)/(Pi/4))));
    auto pt=[&](double t){return center+QPointF(co*rx*std::cos(t)-si*ry*std::sin(t),si*rx*std::cos(t)+co*ry*std::sin(t));};
    auto tangent=[&](double t){return QPointF(-co*rx*std::sin(t)-si*ry*std::cos(t),-si*rx*std::sin(t)+co*ry*std::cos(t));};
    for(int i=0;i<segments;++i){
        const double t=a+delta*i/segments,u=a+delta*(i+1)/segments,k=4./3*std::tan((u-t)/4);
        const QPointF b=p.currentPosition()+k*tangent(t),c=pt(u)-k*tangent(u),q=i==segments-1?end:pt(u);
        if(!bounded(b)||!bounded(c)||!bounded(q))return false;p.cubicTo(b,c,q);
    }
    return true;
}
bool pathData(const QString &s,QPainterPath &p){
    Scan r{s};QChar command,previous;QPointF pos,start,lastC,lastQ;bool have=false;
    while(!r.end()){
        const auto next=r.peek();if(next.isLetter()){command=next;++r.i;}else if(command.isNull())return false;
        const QChar c=command.toUpper();const bool rel=command.isLower();
        if(!have&&c!='M')return false;
        auto get=[&](QPointF &q){if(!r.point(q))return false;if(rel)q+=pos;return bounded(q);};
        QPointF q,a,b;double x,y,angle,large,sweep;
        if(c=='M'){
            if(!get(q))return false;p.moveTo(q);pos=start=q;have=true;command=rel?'l':'L';
        }else if(c=='L'){if(!get(q))return false;p.lineTo(q);pos=q;}
        else if(c=='H'){if(!r.number(x))return false;q={rel?pos.x()+x:x,pos.y()};if(!bounded(q))return false;p.lineTo(q);pos=q;}
        else if(c=='V'){if(!r.number(y))return false;q={pos.x(),rel?pos.y()+y:y};if(!bounded(q))return false;p.lineTo(q);pos=q;}
        else if(c=='C'){if(!get(a)||!get(b)||!get(q))return false;p.cubicTo(a,b,q);lastC=b;pos=q;}
        else if(c=='S'){a=(previous=='C'||previous=='S')?pos*2.-lastC:pos;if(!get(b)||!get(q)||!bounded(a))return false;p.cubicTo(a,b,q);lastC=b;pos=q;}
        else if(c=='Q'){if(!get(a)||!get(q))return false;p.quadTo(a,q);lastQ=a;pos=q;}
        else if(c=='T'){a=(previous=='Q'||previous=='T')?pos*2.-lastQ:pos;if(!get(q)||!bounded(a))return false;p.quadTo(a,q);lastQ=a;pos=q;}
        else if(c=='A'){
            if(!r.number(x)||!r.number(y)||!r.number(angle)||!r.flag(large)||!r.flag(sweep)||!get(q)||!arc(p,pos,q,x,y,angle,large!=0,sweep!=0))return false;pos=q;
        }else if(c=='Z'){p.closeSubpath();pos=start;command=QChar();}
        else return false;
        previous=c;if(p.elementCount()>MaxSvgElements)return false;
    }
    return have;
}
bool transform(const QString &s,QTransform &out){
    Scan r{s};int count=0;
    while(!r.end()){
        QString key;while(r.i<s.size()&&s[r.i].isLetter())key+=s[r.i++];
        r.spaces();if(r.i>=s.size()||s[r.i++]!='('||++count>32)return false;
        QVector<double> v;r.spaces();while(r.i<s.size()&&s[r.i]!=')'){
            double n;if(!r.number(n)||v.size()>=6)return false;v<<n;r.spaces();
        }
        if(r.i>=s.size()||s[r.i++]!=')')return false;
        QTransform t;
        if(key=="matrix"&&v.size()==6)t=QTransform(v[0],v[1],v[2],v[3],v[4],v[5]);
        else if(key=="translate"&&(v.size()==1||v.size()==2))t.translate(v[0],v.size()==2?v[1]:0);
        else if(key=="scale"&&(v.size()==1||v.size()==2))t.scale(v[0],v.size()==2?v[1]:v[0]);
        else if(key=="rotate"&&(v.size()==1||v.size()==3)){
            if(v.size()==3)t.translate(v[1],v[2]);t.rotate(v[0]);if(v.size()==3)t.translate(-v[1],-v[2]);
        }else if(key=="skewX"&&v.size()==1)t.shear(std::tan(v[0]*Pi/180),0);
        else if(key=="skewY"&&v.size()==1)t.shear(0,std::tan(v[0]*Pi/180));
        else return false;
        out=t*out; // SVG transform list applies the rightmost operation first.
        for(double n:{out.m11(),out.m12(),out.m21(),out.m22(),out.dx(),out.dy()})if(!bounded(n))return false;
    }
    return true;
}
using Props=QMap<QString,QString>;
bool readLength(const Props &p,const QString &key,double &v,double fallback=0){
    if(!p.contains(key)){v=fallback;return true;}
    Scan s{p.value(key).trimmed()};if(!s.number(v))return false;
    // SVG user units and explicit px are supported; other units must be converted.
    return s.end()||s.s.mid(s.i).trimmed()=="px";
}
bool geometry(const QString &tag,const Props &a,QPainterPath &p){
    double x,y,w,h,rx,ry;
    if(tag=="path")return a.contains("d")&&pathData(a.value("d"),p);
    if(tag=="rect"){
        if(!readLength(a,"x",x)||!readLength(a,"y",y)||!readLength(a,"width",w)||!readLength(a,"height",h)||w<=0||h<=0||
           !readLength(a,"rx",rx)||!readLength(a,"ry",ry)||rx<0||ry<0)return false;
        if(!a.contains("rx"))rx=ry;if(!a.contains("ry"))ry=rx;
        if(rx>0&&ry>0)p.addRoundedRect(QRectF(x,y,w,h),std::min(rx,w/2),std::min(ry,h/2),Qt::AbsoluteSize);
        else p.addRect(x,y,w,h);return true;
    }
    if(tag=="circle"||tag=="ellipse"){
        if(!readLength(a,"cx",x)||!readLength(a,"cy",y))return false;
        if(tag=="circle"){if(!readLength(a,"r",rx))return false;ry=rx;}
        else if(!readLength(a,"rx",rx)||!readLength(a,"ry",ry))return false;
        if(rx<=0||ry<=0)return false;p.addEllipse(QPointF(x,y),rx,ry);return true;
    }
    if(tag=="polygon"||tag=="polyline"){
        Scan s{a.value("points")};QPointF q;if(!s.point(q))return false;p.moveTo(q);
        while(!s.end()){if(!s.point(q)||p.elementCount()>MaxSvgElements)return false;p.lineTo(q);}
        if(p.elementCount()<3)return false;p.closeSubpath();return true;
    }
    return false;
}
struct Context {QTransform matrix;QString fill="black",rule="nonzero",visibility="visible";bool hidden=false,skip=false;};
}
bool parseSvgShape(const QByteArray &data,const QString &name,SvgShape &out,QString &error){
    error.clear();auto fail=[&](const QString &e){error=e;return false;};
    if(data.isEmpty()||data.size()>MaxSvgBytes)return fail("Choose an uncompressed SVG no larger than 512 KiB.");
    QXmlStreamReader xml(data);QVector<Context> stack;SvgShape result;bool root=false;int count=0,elements=0;
    while(!xml.atEnd()){
        const auto type=xml.readNext();
        if(type==QXmlStreamReader::DTD||type==QXmlStreamReader::EntityReference)return fail("SVG DTDs and entities are not supported.");
        if(type==QXmlStreamReader::StartElement){
            if(++count>2048||stack.size()>=32)return fail("SVG nesting or element limit exceeded.");
            const auto tag=xml.name().toString();const auto ns=xml.namespaceUri();
            if(!root){if(tag!="svg"||(!ns.isEmpty()&&ns!=QStringLiteral("http://www.w3.org/2000/svg")))return fail("Not an SVG document.");root=true;}
            Context ctx=stack.isEmpty()?Context{}:stack.back();
            if(tag=="script"||tag=="foreignObject"||tag=="style")return fail("Scripts, HTML and stylesheet elements are not supported.");
            if(ctx.skip||tag=="metadata"||tag=="title"||tag=="desc"||tag=="defs"||(!ns.isEmpty()&&ns!=QStringLiteral("http://www.w3.org/2000/svg"))){
                ctx.skip=true;stack<<ctx;continue;
            }
            if(tag=="svg"&&!stack.isEmpty())return fail("Nested SVG viewports are not supported.");
            Props a;for(const auto &attr:xml.attributes()){const auto k=attr.name().toString();if(attr.namespaceUri().isEmpty())a[k]=attr.value().toString();}
            const auto style=a.value("style");for(const auto &entry:style.split(';',Qt::SkipEmptyParts)){
                const auto colon=entry.indexOf(':');if(colon>0)a[entry.left(colon).trimmed()]=entry.mid(colon+1).trimmed();
            }
            for(const auto &effect:{"clip-path","mask","filter"})if(a.contains(effect)&&a.value(effect)!="none")return fail("Convert clipping, masks and filters to filled paths before importing.");
            if(a.contains("transform")){QTransform m;if(!transform(a["transform"],m))return fail("Invalid or excessive SVG transformation.");ctx.matrix=m*ctx.matrix;}
            for(double n:{ctx.matrix.m11(),ctx.matrix.m12(),ctx.matrix.m21(),ctx.matrix.m22(),ctx.matrix.dx(),ctx.matrix.dy()})if(!bounded(n))return fail("SVG transformation exceeds the supported coordinate range.");
            if(a.contains("fill")&&a["fill"]!="inherit")ctx.fill=a["fill"].trimmed();
            if(a.contains("fill-rule")&&a["fill-rule"]!="inherit")ctx.rule=a["fill-rule"].trimmed();
            if(a.contains("visibility")&&a["visibility"]!="inherit")ctx.visibility=a["visibility"].trimmed();
            if(a.value("display")=="none"||a.value("opacity")=="0"||a.value("opacity")=="0.0")ctx.hidden=true;
            if(ctx.rule!="nonzero"&&ctx.rule!="evenodd")return fail("Unsupported SVG fill rule.");
            stack<<ctx;
            if(ctx.hidden||tag=="svg"||tag=="g")continue;
            if(ctx.visibility=="hidden"||ctx.visibility=="collapse")continue;
            if(tag!="path"&&tag!="rect"&&tag!="circle"&&tag!="ellipse"&&tag!="polygon"&&tag!="polyline")
                return fail("Unsupported SVG element: "+tag+". Convert shapes and text to filled paths.");
            if(ctx.fill=="none"||a.value("fill-opacity")=="0")continue;
            // Paint colours/gradients/strokes are intentionally not used to build geometry.
            QPainterPath path;if(!geometry(tag,a,path))return fail("Invalid or unsupported SVG geometry in "+tag+".");
            path=ctx.matrix.map(path);path.setFillRule(ctx.rule=="evenodd"?Qt::OddEvenFill:Qt::WindingFill);
            for(int i=0;i<path.elementCount();++i){const auto e=path.elementAt(i);if(!bounded(e.x)||!bounded(e.y))return fail("SVG coordinates exceed the supported range.");}
            if(path.boundingRect().isEmpty())continue;
            elements+=path.elementCount();if(elements>MaxSvgElements||result.paths.size()>=MaxSvgPaths)return fail("SVG geometry is too complex; simplify its paths first.");
            result.bounds=result.bounds.united(path.boundingRect());result.paths<<path;
        }else if(type==QXmlStreamReader::EndElement){if(!stack.isEmpty())stack.pop_back();}
    }
    if(xml.hasError())return fail("Invalid SVG XML: "+xml.errorString());
    if(!root||result.paths.isEmpty()||result.bounds.isEmpty()||std::min(result.bounds.width(),result.bounds.height())<1e-7||
       std::min(result.bounds.width(),result.bounds.height())/std::max(result.bounds.width(),result.bounds.height())<.005)
        return fail("No usable filled SVG silhouette. Convert strokes to filled paths and use a non-degenerate shape.");
    result.name=name.left(200);result.source=data;result.digest=QCryptographicHash::hash(data,QCryptographicHash::Sha256);
    out=std::move(result);return true;
}
bool importSvgShape(const QString &path,SvgShape &out,QString &error){
    if(!Practice::mayRead(path,error))return false;
    QFile f(path);if(!f.open(QIODevice::ReadOnly)){error=f.errorString();return false;}
    if(f.size()>MaxSvgBytes){error="SVG exceeds the 512 KiB limit.";return false;}
    return parseSvgShape(f.read(MaxSvgBytes+1),QFileInfo(path).fileName(),out,error);
}
int svgShapeTest(){
    auto fail=[](const QString &s){qCritical()<<"SVG parser QA failed:"<<s;return 1;};
    SvgShape s;QString error;
    const QByteArray svg=R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 200 100"><g transform="translate(10 5) scale(2)"><path fill-rule="evenodd" d="M0 0 H80 V40 H0 Z M20 10 h40 v20 h-40 z"/></g><circle cx="195" cy="50" r="5"/><rect x="0" y="90" width="20" height="10" rx="2"/></svg>)SVG";
    if(!parseSvgShape(svg,"fixture.svg",s,error)||s.paths.size()!=3||s.paths[0].fillRule()!=Qt::OddEvenFill||
       s.paths[0].boundingRect()!=QRectF(10,5,160,80)||s.bounds!=QRectF(0,5,200,95))return fail(error+" transform or geometry");
    const QByteArray curves=R"SVG(<svg><path d="M0 50 C0 0 20 0 30 30 S60 60 70 30 Q80 0 90 30 T110 30 A20 20 0 0 1 150 30 L150 80 H0 Z"/></svg>)SVG";
    if(!parseSvgShape(curves,"curves",s,error)||s.paths[0].elementCount()<20)return fail(error+" curves");
    for(const QByteArray &bad:{QByteArray("<svg><script/></svg>"),QByteArray("<!DOCTYPE svg [<!ENTITY a SYSTEM 'file:///etc/passwd'>]><svg>&a;</svg>"),
         QByteArray("<svg><image href='https://example.com/a.png'/></svg>"),QByteArray("<svg><path d='M0 0 C2 3'/></svg>"),
         QByteArray("<svg><path fill='none' stroke='black' d='M0 0 L20 20 L5 10 Z'/></svg>"),QByteArray("<svg><rect width='10' height='10' clip-path='url(#a)'/></svg>")})
        if(parseSvgShape(bad,"bad",s,error)||error.isEmpty())return fail("invalid SVG accepted");
    qInfo()<<"SVG parser QA passed: transforms, fill rules, compound paths, basic primitives, Bézier/arc commands and rejection of active/unsupported content.";return 0;
}
