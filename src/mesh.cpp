#include "mesh.h"
#include <QPainterPath>
#include <QFontMetricsF>
#include <QPolygonF>
#include <QTextLayout>
#include <QGlyphRun>
#include <QRawFont>
#include <QTextOption>
#include <QTextCharFormat>
#include <QTransform>
#include <GL/glu.h>
#include <polyclipping/clipper.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <utility>

namespace {
using namespace ClipperLib;
constexpr double units=1000000.0, pi=3.14159265358979323846;
struct TessData {
    std::deque<std::array<GLdouble,3>> points;
    std::vector<QVector3D> primitive, triangles;
    GLenum mode = GL_TRIANGLES;
    bool failed = false;
};
void begin(GLenum mode, void *user) {
    auto &d=*static_cast<TessData*>(user); d.mode=mode; d.primitive.clear();
}
void vertex(void *point, void *user) {
    auto *p=static_cast<GLdouble*>(point);
    static_cast<TessData*>(user)->primitive.emplace_back(float(p[0]),float(p[1]),float(p[2]));
}
void end(void *user) {
    auto &d=*static_cast<TessData*>(user); auto &p=d.primitive;
    auto tri=[&](size_t a,size_t b,size_t c){d.triangles.insert(d.triangles.end(),{p[a],p[b],p[c]});};
    if(d.mode==GL_TRIANGLES) {
        for(size_t i=0;i+2<p.size();i+=3)tri(i,i+1,i+2);
    } else if(d.mode==GL_TRIANGLE_FAN) {
        for(size_t i=1;i+1<p.size();++i)tri(0,i,i+1);
    } else if(d.mode==GL_TRIANGLE_STRIP) {
        for(size_t i=0;i+2<p.size();++i)if(i%2)tri(i+1,i,i+2);else tri(i,i+1,i+2);
    } else d.failed=true;
}
void combine(GLdouble p[3],void *[4],GLfloat[4],void **out,void *user) {
    auto &d=*static_cast<TessData*>(user);d.points.push_back({p[0],p[1],p[2]});*out=d.points.back().data();
}
void error(GLenum,void *user){static_cast<TessData*>(user)->failed=true;}
Vertex v(QVector3D p,QVector3D n,float side){return {p.x(),p.y(),p.z(),n.x(),n.y(),n.z(),side};}
QVector3D point(const IntPoint &p,float z){return {float(p.X/units),float(p.Y/units),z};}

// Triangulate a cap or the planar projection of a nested bevel annulus.
// Each input contour carries its elevation; the shaded triangles retain it.
bool tessellate(const Paths &outer,float zOuter,const Paths &inner,float zInner,
                std::vector<Vertex> &out,float surface){
    TessData d;auto *t=gluNewTess();if(!t)return false;
    gluTessCallback(t,GLU_TESS_BEGIN_DATA,reinterpret_cast<_GLUfuncptr>(begin));
    gluTessCallback(t,GLU_TESS_VERTEX_DATA,reinterpret_cast<_GLUfuncptr>(vertex));
    gluTessCallback(t,GLU_TESS_END_DATA,reinterpret_cast<_GLUfuncptr>(end));
    gluTessCallback(t,GLU_TESS_COMBINE_DATA,reinterpret_cast<_GLUfuncptr>(combine));
    gluTessCallback(t,GLU_TESS_ERROR_DATA,reinterpret_cast<_GLUfuncptr>(error));
    gluTessProperty(t,GLU_TESS_WINDING_RULE,GLU_TESS_WINDING_NONZERO);
    gluTessNormal(t,0,0,1);
    auto add=[&](const Paths &paths,float z,bool reverse){
        for(const auto &poly:paths){
            if(poly.size()<3)continue;
            gluTessBeginContour(t);
            for(size_t i=0;i<poly.size();++i){
                const auto &p=poly[reverse?poly.size()-1-i:i];
                d.points.push_back({p.X/units,p.Y/units,z});
                auto *a=d.points.back().data();gluTessVertex(t,a,a);
            }
            gluTessEndContour(t);
        }
    };
    gluTessBeginPolygon(t,&d);add(outer,zOuter,false);add(inner,zInner,true);
    gluTessEndPolygon(t);gluDeleteTess(t);
    if(d.failed||d.triangles.empty())return false;
    for(size_t i=0;i+2<d.triangles.size();i+=3){
        auto a=d.triangles[i],b=d.triangles[i+1],c=d.triangles[i+2];
        auto n=QVector3D::crossProduct(b-a,c-a);
        if(n.lengthSquared()<1e-22f)continue;
        if(n.z()<0){std::swap(b,c);n=-n;}
        n/=std::sqrt(n.lengthSquared());
        for(auto p:{a,b,c})out.push_back(v(p,n,surface));
        n.setZ(-n.z());
        for(auto p:{c,b,a}){p.setZ(-p.z());out.push_back(v(p,n,surface));}
    }
    return true;
}
void walls(const Paths &paths,float z,std::vector<Vertex> &out){
    for(const auto &poly:paths)for(size_t i=0;i<poly.size();++i){
        auto a=point(poly[i],z),b=point(poly[(i+1)%poly.size()],z);
        auto edge=b-a;QVector3D n(edge.y(),-edge.x(),0);
        if(n.lengthSquared()<1e-20f)continue;
        n/=std::sqrt(n.lengthSquared());auto aBack=a,bBack=b;aBack.setZ(-z);bBack.setZ(-z);
        for(auto p:{a,bBack,b,a,aBack,bBack})out.push_back(v(p,n,1));
    }
}
Paths offset(const Paths &base,float width){
    if(width<1e-7f)return base;
    ClipperOffset co(2.0,60.0);
    co.AddPaths(base,jtMiter,etClosedPolygon);
    Paths result;co.Execute(result,-width*units);return result;
}
std::pair<int,int> topology(const Paths &p){
    int outer=0,hole=0;for(const auto &c:p)if(Orientation(c))++outer;else ++hole;
    return {outer,hole};
}
double area(const Paths &p){double total=0;for(const auto &c:p)total+=Area(c);return total;}

// Profile functions describe the shoulder-to-face height at normalized inset t.
// All are original, monotone curves; sharp profiles use deliberate slope changes.
double profileHeight(int profile,double t){
    t=std::clamp(t,0.0,1.0);
    switch(profile){
    case 1:return t; // chamfer
    case 2:return std::sqrt(std::max(0.0,1-(1-t)*(1-t))); // convex round
    case 3:return 1-std::sqrt(std::max(0.0,1-t*t)); // concave cove
    case 4:return t*t*(3-2*t); // ogee
    case 5:return .3*t+.7*t*t;
    case 6:return .3*t+.7*(2*t-t*t);
    case 7:return t<.35?t*1.9:.665+(t-.35)*(.335/.65);
    case 8:return t<.55?t*.45:.2475+(t-.55)*(.7525/.45);
    case 9:return t<.25?t*2.4:(t<.75?.6+(t-.25)*.25:.725+(t-.75)*1.1);
    case 10:return t<.25?t*.25:(t<.75?.0625+(t-.25)*1.75:.9375+(t-.75)*.25);
    case 11:return (1-std::cos(pi*t))/2;
    case 12:return .55*t+.45*std::pow(t,4);
    default:return t;
    }
}
std::vector<double> profileStops(int p){
    switch(p){
    case 1:return {0,1};
    case 7:return {0,.35,1};
    case 8:return {0,.55,1};
    case 9:case 10:return {0,.25,.75,1};
    default:{std::vector<double> s;for(int i=0;i<=8;++i)s.push_back(i/8.0);return s;}
    }
}
QPainterPath shapedText(const QString &text,QFont font,const MeshOptions &options){
    font.setPixelSize(180);
    font.setLetterSpacing(QFont::PercentageSpacing,options.tracking);
    QFontMetricsF fm(font);
    QPainterPath path;path.setFillRule(Qt::WindingFill);
    qreal y=0;int lineStart=0;
    for(const auto &lineText:text.split('\n')){
        if(!lineText.isEmpty()){
            QTextLayout layout(lineText,font);
            QList<QTextLayout::FormatRange> ranges;
            for(const auto &r:options.runs){
                const int begin=std::max(lineStart,r.start);
                const int end=std::min(lineStart+int(lineText.size()),r.start+r.length);
                if(end<=begin)continue;
                QFont styled=font;
                if(!r.family.isEmpty())styled.setFamily(r.family);
                styled.setPixelSize(qRound(180*std::clamp(r.sizePercent,10,300)/100.0));
                styled.setBold(r.bold);styled.setItalic(r.italic);
                QTextCharFormat format;format.setFont(styled);
                ranges.append({begin-lineStart,end-begin,format});
            }
            layout.setFormats(ranges);
            QTextOption opt;opt.setWrapMode(QTextOption::NoWrap);opt.setAlignment(Qt::AlignLeft);layout.setTextOption(opt);
            layout.beginLayout();auto line=layout.createLine();
            if(line.isValid()){
                line.setLineWidth(1000000);line.setPosition(QPointF(0,0));
            }
            layout.endLayout();
            if(line.isValid()){
                const qreal width=line.naturalTextWidth();
                qreal anchor=options.align==TextAlign::Left?0:options.align==TextAlign::Right?-width:-width/2;
                for(const auto &run:layout.glyphRuns()){
                    const auto glyphs=run.glyphIndexes();const auto positions=run.positions();
                    const auto raw=run.rawFont();
                    for(qsizetype i=0;i<std::min(glyphs.size(),positions.size());++i){
                        auto p=raw.pathForGlyph(glyphs[i]);
                        QTransform tr;tr.translate(positions[i].x()+anchor,positions[i].y()+y);
                        path.addPath(tr.map(p));
                    }
                }
            }
        }
        y+=fm.lineSpacing()*options.lineSpacing/100;
        lineStart+=int(lineText.size())+1;
    }
    return path;
}
}
QStringList bevelProfiles(){
    return {"None","Classic chamfer","Rounded edge","Concave cove","Soft ogee","Rising curve",
            "Soft shoulder","Double-cut crown","Double-cut foot","Raised shoulder","Central ridge",
            "Sinusoidal","Steep inner lip"};
}
MeshResult makeTextMesh(const QString &text,const QFont &font,const MeshOptions &o){
    MeshResult result;
    if(text.trimmed().isEmpty()||text.size()>2000||!std::isfinite(o.depth)||o.depth<=0||o.depth>3||
       !std::isfinite(o.bevelWidth)||o.bevelWidth<0||!std::isfinite(o.tracking)||o.tracking<50||o.tracking>200||
       !std::isfinite(o.lineSpacing)||o.lineSpacing<50||o.lineSpacing>250||o.profile<0||o.profile>=bevelProfiles().size())return result;
    const auto path=shapedText(text,font,o);const auto bounds=path.boundingRect();
    if(bounds.isEmpty())return result;
    const double scale=2/std::max(bounds.width(),bounds.height());
    Paths input;
    for(const auto &poly:path.toSubpathPolygons()){
        Path p;for(const auto &q:poly){
            IntPoint pt(std::llround((q.x()-bounds.center().x())*scale*units),
                        std::llround((bounds.center().y()-q.y())*scale*units));
            if(p.empty()||pt!=p.back())p.push_back(pt);
        }
        if(p.size()>1&&p.front()==p.back())p.pop_back();
        if(p.size()>=3)input.push_back(std::move(p));
    }
    Paths base;
    Clipper unioner;unioner.AddPaths(input,ptSubject,true);
    if(!unioner.Execute(ctUnion,base,pftNonZero,pftNonZero)||base.empty())return result;
    const auto topo=topology(base);
    float w=o.profile?std::clamp(o.bevelWidth,0.f,.25f):0.f;
    const auto stops=profileStops(o.profile);
    std::vector<Paths> rings;
    // A narrower bevel is preferable to erasing a small glyph or its counter.
    while(w>=.0002f){
        rings.clear();rings.push_back(base);
        bool valid=true;double lastArea=area(base);
        for(size_t i=1;i<stops.size();++i){
            auto p=offset(base,float(w*stops[i]));double a=area(p);
            if(p.empty()||topology(p)!=topo||a<=0||a>=lastArea){valid=false;break;}
            lastArea=a;rings.push_back(std::move(p));
        }
        if(valid)break;
        w*=.5f;
    }
    const float top=o.depth/2;
    if(w<.0002f||rings.size()!=stops.size()){
        if(!tessellate(base,top,{},0,result.vertices,0))return {};
        walls(base,top,result.vertices);return result;
    }
    const float bevelHeight=std::min(w,o.depth*.45f), shoulder=top-bevelHeight;
    walls(base,shoulder,result.vertices);
    bool valid=true;
    for(size_t i=1;i<rings.size();++i){
        float za=shoulder+bevelHeight*float(profileHeight(o.profile,stops[i-1]));
        float zb=shoulder+bevelHeight*float(profileHeight(o.profile,stops[i]));
        if(!tessellate(rings[i-1],za,rings[i],zb,result.vertices,.4f)){valid=false;break;}
    }
    if(valid)valid=tessellate(rings.back(),top,{},0,result.vertices,0);
    if(!valid){
        result.vertices.clear();
        if(!tessellate(base,top,{},0,result.vertices,0))return {};
        walls(base,top,result.vertices);return result;
    }
    result.effectiveBevel=w;return result;
}
