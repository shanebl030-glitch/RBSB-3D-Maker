#include "mesh.h"
#include <QPainterPath>
#include <QFontMetricsF>
#include <QPolygonF>
#include <QTextLayout>
#include <QGlyphRun>
#include <QMap>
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
#include <map>
#include <limits>
#include <unordered_set>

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

// Analytic contour normals. Averaging neighbouring edge directions produces
// continuous shading on a curve while creases greater than 40 degrees stay sharp.
QVector3D unitNormal(QVector3D n){
    const float length=std::sqrt(n.lengthSquared());return length>1e-12f?n/length:QVector3D(0,0,1);
}
QVector3D edgeNormal(const IntPoint &a,const IntPoint &b){
    return unitNormal({float(b.Y-a.Y),float(a.X-b.X),0});
}
struct CornerNormal {
    QVector3D incoming,outgoing;
    // A bevel ring needs a stable normal at every shared vertex. Choosing
    // between two corner normals independently for each tiny tessellation
    // triangle produces alternating light/dark strips at sharp glyph corners.
    // The bisector is used only on the bevel; the walls retain hard creases.
    QVector3D forBevel()const {
        const auto sum=incoming+outgoing;
        return sum.lengthSquared()>1e-10f?unitNormal(sum):incoming;
    }
    QVector3D forFace(QVector3D face)const {
        constexpr float crease=.76604444f; // cos(40 degrees)
        if(QVector3D::dotProduct(incoming,outgoing)>=crease)return unitNormal(incoming+outgoing);
        return QVector3D::dotProduct(incoming,face)>QVector3D::dotProduct(outgoing,face)?incoming:outgoing;
    }
};
CornerNormal corner(const Path &p,size_t i){
    const size_t n=p.size();
    return {edgeNormal(p[(i+n-1)%n],p[i]),edgeNormal(p[i],p[(i+1)%n])};
}
using XYKey=std::pair<cInt,cInt>;
using RingNormals=std::map<XYKey,CornerNormal>;

// A small bounding-volume hierarchy indexes the *original* glyph contour.
// Inset paths can introduce short, irregular miter edges; derive their
// shading direction from the nearest original edge instead.
class SourceNormalField {
    struct Edge {
        QPointF a,b;
        QVector3D na,nb;
    };
    struct Node {
        double minX=1e9,maxX=-1e9,minY=1e9,maxY=-1e9;
        size_t begin=0,end=0;
        int left=-1,right=-1;
    };
    std::vector<Edge> edges;
    std::vector<Node> nodes;
    int build(size_t begin,size_t end){
        Node n;n.begin=begin;n.end=end;
        for(size_t i=begin;i<end;++i){
            const auto &e=edges[i];
            n.minX=std::min(n.minX,std::min(e.a.x(),e.b.x()));n.maxX=std::max(n.maxX,std::max(e.a.x(),e.b.x()));
            n.minY=std::min(n.minY,std::min(e.a.y(),e.b.y()));n.maxY=std::max(n.maxY,std::max(e.a.y(),e.b.y()));
        }
        const int index=int(nodes.size());nodes.push_back(n);
        if(end-begin>8){
            const bool x=n.maxX-n.minX>=n.maxY-n.minY;const size_t middle=begin+(end-begin)/2;
            std::nth_element(edges.begin()+ptrdiff_t(begin),edges.begin()+ptrdiff_t(middle),edges.begin()+ptrdiff_t(end),
                [x](const Edge &a,const Edge &b){return x?a.a.x()+a.b.x()<b.a.x()+b.b.x():a.a.y()+a.b.y()<b.a.y()+b.b.y();});
            const int l=build(begin,middle),r=build(middle,end);nodes[size_t(index)].left=l;nodes[size_t(index)].right=r;
        }
        return index;
    }
    static double boundDistance(const Node &n,QPointF p){
        const double dx=std::max({n.minX-p.x(),0.0,p.x()-n.maxX}),dy=std::max({n.minY-p.y(),0.0,p.y()-n.maxY});
        return dx*dx+dy*dy;
    }
    struct Hit{double distance=std::numeric_limits<double>::infinity();QVector3D direction;};
    static Hit project(const Edge &e,QPointF p){
        const auto d=e.b-e.a;
        const auto t=std::clamp(QPointF::dotProduct(p-e.a,d)/QPointF::dotProduct(d,d),0.0,1.0);
        const auto v=p-(e.a+t*d);
        return {QPointF::dotProduct(v,v),unitNormal(e.na*float(1-t)+e.nb*float(t))};
    }
    // First find the actual nearest edge. A second bounded query looks for
    // a materially different edge direction in the corner's blend band.
    // A distance-based blend (rather than an integer-coordinate tie) makes
    // the result continuous as different offset rings approach a miter.
    void nearest(int index,QPointF p,Hit &hit)const{
        const auto &n=nodes[size_t(index)];
        if(boundDistance(n,p)>hit.distance)return;
        if(n.left>=0){
            const bool leftFirst=boundDistance(nodes[size_t(n.left)],p)<boundDistance(nodes[size_t(n.right)],p);
            nearest(leftFirst?n.left:n.right,p,hit);nearest(leftFirst?n.right:n.left,p,hit);return;
        }
        for(size_t i=n.begin;i<n.end;++i){
            const auto h=project(edges[i],p);
            if(h.distance<hit.distance)hit=h;
        }
    }
    void contrasting(int index,QPointF p,const QVector3D &primary,Hit &other)const{
        const auto &n=nodes[size_t(index)];
        if(boundDistance(n,p)>other.distance)return;
        if(n.left>=0){
            const bool leftFirst=boundDistance(nodes[size_t(n.left)],p)<boundDistance(nodes[size_t(n.right)],p);
            contrasting(leftFirst?n.left:n.right,p,primary,other);contrasting(leftFirst?n.right:n.left,p,primary,other);return;
        }
        for(size_t i=n.begin;i<n.end;++i){
            const auto h=project(edges[i],p);
            if(h.distance<other.distance&&QVector3D::dotProduct(primary,h.direction)<.90f)other=h;
        }
    }

public:
    explicit SourceNormalField(const Paths &paths){
        for(const auto &p:paths)for(size_t i=0;i<p.size();++i){
            const size_t j=(i+1)%p.size();
            if(p[i]==p[j])continue;
            const auto n=edgeNormal(p[i],p[j]);
            edges.push_back({QPointF(p[i].X/units,p[i].Y/units),QPointF(p[j].X/units,p[j].Y/units),
                             corner(p,i).forFace(n),corner(p,j).forFace(n)});
        }
        if(!edges.empty())build(0,edges.size());
    }
    CornerNormal at(QPointF p)const{
        if(nodes.empty())return {{1,0,0},{1,0,0}};
        Hit h;nearest(0,p,h);
        const double distance=std::sqrt(h.distance);
        // The blend region scales with inset depth. The quantization floor
        // avoids toggling between different normals on neighboring rings.
        const double band=std::max(8/units,distance*.40);
        Hit other;other.distance=(distance+band)*(distance+band);
        contrasting(0,p,h.direction,other);
        QVector3D blended=h.direction;
        if(other.direction.lengthSquared()>0){
            const double t=std::clamp(1-(std::sqrt(other.distance)-distance)/band,0.0,1.0);
            const float mix=float(.5*t*t*(3-2*t));
            const auto n=h.direction*(1-mix)+other.direction*mix;
            if(n.lengthSquared()>1e-9f)blended=unitNormal(n);
        }
        return {blended,blended};
    }
};
// Stable tangent direction on each actual offset contour. Sampling by
// arc length ignores short quantized miter edges and handles the entire
// straight terminal without a nearest-source-edge switch.
class ArcNormalField {
    std::vector<QPointF> p;
    std::vector<double> arc;
    double radius;
    QPointF pointAt(double s)const{
        const double total=arc.back();
        if(total<=0)return p.front();
        s=std::fmod(s,total);if(s<0)s+=total;
        const size_t i=std::min(p.size()-1,size_t(std::upper_bound(arc.begin(),arc.end(),s)-arc.begin()-1));
        const double length=arc[i+1]-arc[i];
        return length>0?p[i]+(p[(i+1)%p.size()]-p[i])*((s-arc[i])/length):p[i];
    }
public:
    ArcNormalField(const Path &path,double width):radius(std::clamp(width*.12,.0003,.004)){
        for(const auto &v:path)p.emplace_back(v.X/units,v.Y/units);
        arc.push_back(0);
        for(size_t i=0;i<p.size();++i){const auto d=p[(i+1)%p.size()]-p[i];arc.push_back(arc.back()+std::hypot(d.x(),d.y()));}
        radius=std::min(radius,arc.back()*.08);
    }
    double start(size_t i)const{return arc[i];}
    double length(size_t i)const{return arc[i+1]-arc[i];}
    QVector3D at(double s)const{
        const auto d=pointAt(s+radius)-pointAt(s-radius);
        return unitNormal(QVector3D(float(d.y()),float(-d.x()),0));
    }
};
RingNormals contourNormals(const Paths &paths,float width){
    RingNormals result;
    for(const auto &p:paths){
        const ArcNormalField field(p,width);
        for(size_t i=0;i<p.size();++i){
            const auto pt=p[i];const auto n=field.at(field.start(i));
            result.emplace(XYKey(pt.X,pt.Y),CornerNormal{n,n});
        }
    }
    return result;
}
QVector3D normalFromDirection(QVector3D n,double slope){
    if(!std::isfinite(slope)||slope>1e6)return n;
    return unitNormal({float(n.x()*slope),float(n.y()*slope),1});
}
QVector3D profileNormal(QVector3D p,QVector3D face,const RingNormals &outer,const RingNormals &inner,
                        float zOuter,float zInner,double slopeOuter,double slopeInner,const SourceNormalField *source){
    const XYKey key{std::llround(double(p.x())*units),std::llround(double(p.y())*units)};
    const auto a=outer.find(key),b=inner.find(key);
    const bool outerCloser=std::abs(p.z()-zOuter)<=std::abs(p.z()-zInner);
    if(a!=outer.end()&&(b==inner.end()||outerCloser))return normalFromDirection(a->second.forBevel(),slopeOuter);
    if(b!=inner.end())return normalFromDirection(b->second.forBevel(),slopeInner);
    // GLU may create intersection vertices. Interpolate the profile direction
    // from the original contour so a generated point does not become faceted.
    if(source){
        const double t=zInner==zOuter?.5:std::clamp(double(p.z()-zOuter)/double(zInner-zOuter),0.0,1.0);
        const double aAngle=std::atan(slopeOuter),bAngle=std::atan(slopeInner);
        const double slope=std::tan(aAngle+(bAngle-aAngle)*t);
        return normalFromDirection(source->at(QPointF(p.x(),p.y())).forBevel(),slope);
    }
    return face;
}
// Triangulate a cap or the planar projection of a nested bevel annulus.
// Vertex normals are calculated from contour directions and the profile's
// derivative, not from the individually triangulated bevel faces.
bool tessellate(const Paths &outer,float zOuter,const Paths &inner,float zInner,
                std::vector<Vertex> &out,float surface,
                const RingNormals *outerNormals=nullptr,const RingNormals *innerNormals=nullptr,
                double slopeOuter=0,double slopeInner=0,const SourceNormalField *source=nullptr){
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
        const std::array<QVector3D,3> positions{a,b,c};
        std::array<QVector3D,3> normals;
        for(size_t j=0;j<3;++j){
            const auto p=positions[j];
            if(outerNormals&&innerNormals){
                normals[j]=profileNormal(p,n,*outerNormals,*innerNormals,zOuter,zInner,slopeOuter,slopeInner,source);
            }else normals[j]={0,0,1};
            out.push_back(v(p,normals[j],surface));
        }
        for(int j=2;j>=0;--j){
            auto p=positions[size_t(j)],normal=normals[size_t(j)];p.setZ(-p.z());normal.setZ(-normal.z());
            out.push_back(v(p,normal,surface));
        }
    }
    return true;
}
// Connect each pair of corresponding contour loops with a local strip.
// The cap still uses GLU; it is not suitable for a narrow raised band where
// arbitrary long diagonals magnify tiny lighting differences at terminals.
// Every projected triangle must face the same way and the strip must cover
// exactly the expected area. If a difficult contour cannot be paired, use
// the established annulus tessellator rather than emit a broken mesh.
struct BandPoint {QPointF p;QVector3D direction;};
double area2(QPointF a,QPointF b,QPointF c){
    return (b.x()-a.x())*(c.y()-a.y())-(b.y()-a.y())*(c.x()-a.x());
}
double dist2(QPointF a,QPointF b){
    const auto d=a-b;return QPointF::dotProduct(d,d);
}
double pairedStep(const Paths &paths,MeshQuality quality,float width){
    const double minimum=quality==MeshQuality::Ultra?.0025:quality==MeshQuality::High?.004:.009;
    const double maximum=quality==MeshQuality::Ultra?.015:quality==MeshQuality::High?.025:.045;
    const double factor=quality==MeshQuality::Ultra?.18:quality==MeshQuality::High?.28:.60;
    double step=std::clamp(double(width)*factor,minimum,maximum);
    double perimeter=0;size_t count=0;
    for(const auto &p:paths){
        count+=p.size();
        for(size_t i=0;i<p.size();++i){
            const auto a=p[i],b=p[(i+1)%p.size()];
            perimeter+=std::hypot(double(b.X-a.X),double(b.Y-a.Y))/units;
        }
    }
    return count>=24000?10:std::max(step,perimeter/double(24000-count));
}
std::vector<BandPoint> sampleLoop(const Path &path,double step,float width){
    std::vector<BandPoint> points;points.reserve(path.size());
    const ArcNormalField field(path,width);
    for(size_t i=0;i<path.size();++i){
        const auto a=path[i],b=path[(i+1)%path.size()];
        const QPointF start(a.X/units,a.Y/units),end(b.X/units,b.Y/units);
        const auto d=end-start;
        const int pieces=std::max(1,int(std::ceil(std::hypot(d.x(),d.y())/step)));
        for(int j=0;j<pieces;++j){
            // Interpolating in double coordinates avoids tiny integer-grid
            // zigzags in an otherwise perfectly straight terminal edge.
            const QPointF p=start+d*(j/double(pieces));
            points.push_back({p,field.at(field.start(i)+field.length(i)*(j/double(pieces)))});
        }
    }
    return points;
}
// Fallback triangulation uses exactly the same sample locations and
// tangent normals as the paired strip. Otherwise a single fallback band
// between two smooth bands creates a conspicuous line at every boundary.
struct SmoothPoint{
    std::array<GLdouble,3> coords;QVector3D n;
};
struct SmoothTessData{
    std::deque<SmoothPoint> points;
    std::vector<const SmoothPoint*> primitive;
    std::vector<Vertex> vertices;
    GLenum mode=GL_TRIANGLES;bool failed=false;
};
void smoothBegin(GLenum mode,void *u){
    auto &d=*static_cast<SmoothTessData*>(u);d.mode=mode;d.primitive.clear();
}
void smoothVertex(void *p,void *u){
    static_cast<SmoothTessData*>(u)->primitive.push_back(static_cast<SmoothPoint*>(p));
}
void smoothEnd(void *u){
    auto &d=*static_cast<SmoothTessData*>(u);const auto &p=d.primitive;
    auto triangle=[&](size_t i,size_t j,size_t k){
        const auto &a=p[i]->coords,&b=p[j]->coords,&c=p[k]->coords;
        const double area=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
        if(std::abs(area)<1e-15)return;
        if(area<0)std::swap(j,k);
        std::array<Vertex,3> vtx;
        const std::array<size_t,3> indices{i,j,k};
        for(size_t n=0;n<3;++n){
            const auto &q=*p[indices[n]];
            vtx[n]=v(QVector3D(float(q.coords[0]),float(q.coords[1]),float(q.coords[2])),q.n,.4f);
        }
        d.vertices.insert(d.vertices.end(),vtx.begin(),vtx.end());
        for(int n=2;n>=0;--n){auto q=vtx[size_t(n)];q.pz=-q.pz;q.nz=-q.nz;d.vertices.push_back(q);}
    };
    if(d.mode==GL_TRIANGLES){for(size_t i=0;i+2<p.size();i+=3)triangle(i,i+1,i+2);}
    else if(d.mode==GL_TRIANGLE_FAN){for(size_t i=1;i+1<p.size();++i)triangle(0,i,i+1);}
    else if(d.mode==GL_TRIANGLE_STRIP){for(size_t i=0;i+2<p.size();++i)triangle(i,i+1,i+2);}
    else d.failed=true;
}
void smoothCombine(GLdouble xyz[3],void *data[4],GLfloat weights[4],void **out,void *u){
    auto &d=*static_cast<SmoothTessData*>(u);QVector3D n;
    for(int i=0;i<4;++i)if(data[i])n+=static_cast<SmoothPoint*>(data[i])->n*weights[i];
    d.points.push_back({{xyz[0],xyz[1],xyz[2]},unitNormal(n)});*out=&d.points.back();
}
void smoothError(GLenum,void *u){static_cast<SmoothTessData*>(u)->failed=true;}
bool sampledAnnulus(const Paths &a,float za,const Paths &b,float zb,double sa,double sb,
                    double stepA,double stepB,float width,std::vector<Vertex> &out){
    SmoothTessData d;auto *t=gluNewTess();if(!t)return false;
    gluTessCallback(t,GLU_TESS_BEGIN_DATA,reinterpret_cast<_GLUfuncptr>(smoothBegin));
    gluTessCallback(t,GLU_TESS_VERTEX_DATA,reinterpret_cast<_GLUfuncptr>(smoothVertex));
    gluTessCallback(t,GLU_TESS_END_DATA,reinterpret_cast<_GLUfuncptr>(smoothEnd));
    gluTessCallback(t,GLU_TESS_COMBINE_DATA,reinterpret_cast<_GLUfuncptr>(smoothCombine));
    gluTessCallback(t,GLU_TESS_ERROR_DATA,reinterpret_cast<_GLUfuncptr>(smoothError));
    gluTessProperty(t,GLU_TESS_WINDING_RULE,GLU_TESS_WINDING_NONZERO);gluTessNormal(t,0,0,1);
    auto add=[&](const Paths &paths,float z,double slope,double step,bool reverse){
        for(const auto &path:paths){
            auto points=sampleLoop(path,step,width);
            if(points.size()<3)continue;
            gluTessBeginContour(t);
            for(size_t i=0;i<points.size();++i){
                const auto &q=points[reverse?points.size()-1-i:i];
                d.points.push_back({{q.p.x(),q.p.y(),z},normalFromDirection(q.direction,slope)});
                auto &p=d.points.back();gluTessVertex(t,p.coords.data(),&p);
            }
            gluTessEndContour(t);
        }
    };
    gluTessBeginPolygon(t,&d);add(a,za,sa,stepA,false);add(b,zb,sb,stepB,true);
    gluTessEndPolygon(t);gluDeleteTess(t);
    if(d.failed||d.vertices.empty())return false;
    out.insert(out.end(),d.vertices.begin(),d.vertices.end());return true;
}
bool zipLoop(const Path &outer,const Path &inner,float za,float zb,double sa,double sb,
             double stepA,double stepB,float width,std::vector<Vertex> &out){
    auto a=sampleLoop(outer,stepA,width),b=sampleLoop(inner,stepB,width);
    if(a.size()<3||b.size()<3)return false;
    // Try deterministic extremal seams. A tangent start can be invalid
    // when one offset contour loses a short segment.
    const auto minX=size_t(std::min_element(a.begin(),a.end(),[](const auto &u,const auto &v){
        return u.p.x()==v.p.x()?u.p.y()<v.p.y():u.p.x()<v.p.x();
    })-a.begin());

    const auto maxX=size_t(std::max_element(a.begin(),a.end(),[](const auto &u,const auto &v){return u.p.x()<v.p.x();})-a.begin());
    const auto minY=size_t(std::min_element(a.begin(),a.end(),[](const auto &u,const auto &v){return u.p.y()<v.p.y();})-a.begin());
    const auto maxY=size_t(std::max_element(a.begin(),a.end(),[](const auto &u,const auto &v){return u.p.y()<v.p.y();})-a.begin());
    const size_t mark=out.size();
    auto attempt=[&](size_t ia){
    const auto ib=size_t(std::min_element(b.begin(),b.end(),[&](const auto &u,const auto &v){
        return dist2(u.p,a[ia].p)<dist2(v.p,a[ia].p);
    })-b.begin());
    auto A=[&](size_t i)->const BandPoint&{return a[(ia+i)%a.size()];};
    auto B=[&](size_t j)->const BandPoint&{return b[(ib+j)%b.size()];};
    auto encode=[](const BandPoint &p,float z,double slope){
        return v(QVector3D(float(p.p.x()),float(p.p.y()),z),normalFromDirection(p.direction,slope),.4f);
    };
    auto emitPair=[&](Vertex u,Vertex v1,Vertex w){
        out.insert(out.end(),{u,v1,w});
        auto mirror=[](Vertex v2){v2.pz=-v2.pz;v2.nz=-v2.nz;return v2;};
        out.insert(out.end(),{mirror(w),mirror(v1),mirror(u)});
    };
    // A purely greedy zipper can reach a dead end near tight glyph corners.
    // Backtrack only when necessary and remember rejected states. Both steps
    // preserve the projected winding, so a completed path cannot overlap.
    struct State{size_t i,j;unsigned tried=0;};
    std::vector<State> stack{{0,0,0}};
    std::unordered_set<size_t> dead;
    const auto key=[&](size_t i,size_t j){return i*(b.size()+1)+j;};
    constexpr double eps=1e-13;
    size_t attempts=0;
    while(!stack.empty()&&attempts++<65000){
        auto &st=stack.back();
        const size_t i=st.i,j=st.j;
        if(i==a.size()&&j==b.size())break;
        const auto &p=A(i),&q=B(j);
        const double aa=i<a.size()?area2(p.p,A(i+1).p,q.p):-1;
        const double ab=j<b.size()?area2(p.p,B(j+1).p,q.p):-1;
        const bool canA=!(st.tried&1)&&i<a.size()&&aa>=-eps&&!dead.count(key(i+1,j));
        const bool canB=!(st.tried&2)&&j<b.size()&&ab>=-eps&&!dead.count(key(i,j+1));
        if(!canA&&!canB){dead.insert(key(i,j));stack.pop_back();continue;}
        const bool takeA=canA&&(!canB||dist2(A(i+1).p,q.p)<=dist2(p.p,B(j+1).p));
        st.tried|=takeA?1:2;
        stack.push_back({i+size_t(takeA),j+size_t(!takeA),0});
    }
    if(stack.empty()||stack.back().i!=a.size()||stack.back().j!=b.size())return false;
    double sum=0;
    for(size_t k=1;k<stack.size();++k){
        const size_t i=stack[k-1].i,j=stack[k-1].j;
        const auto &p=A(i),&q=B(j);
        if(stack[k].i!=i){
            const double aa=area2(p.p,A(i+1).p,q.p);
            if(aa>eps){emitPair(encode(p,za,sa),encode(A(i+1),za,sa),encode(q,zb,sb));sum+=aa*.5;}
        }else{
            const double ab=area2(p.p,B(j+1).p,q.p);
            if(ab>eps){emitPair(encode(p,za,sa),encode(B(j+1),zb,sb),encode(q,zb,sb));sum+=ab*.5;}
        }
    }
    const double expected=(Area(outer)-Area(inner))/(units*units);
    return expected>0&&std::abs(sum-expected)<=std::max(1e-10,expected*1e-5);
    };
    for(size_t seam:{minX,maxX,minY,maxY}){
        if(attempt(seam))return true;
        out.resize(mark);
    }
    return false;
}
bool pairedBand(const Paths &outer,float za,const Paths &inner,float zb,
                double sa,double sb,MeshQuality quality,float width,
                std::vector<Vertex> &out,bool &allPaired){
    allPaired=true;
    if(outer.size()!=inner.size())return false;
    const double stepA=pairedStep(outer,quality,width),stepB=pairedStep(inner,quality,width);
    std::vector<bool> used(inner.size(),false);
    const size_t mark=out.size();
    for(const auto &a:outer){
        const bool positive=Orientation(a);size_t best=inner.size();double cost=1e99;
        for(size_t i=0;i<inner.size();++i){
            const auto &b=inner[i];
            if(used[i]||Orientation(b)!=positive)continue;
            if(positive?PointInPolygon(b.front(),a)==0:PointInPolygon(a.front(),b)==0)continue;
            const double dif=Area(a)-Area(b);
            if(dif>0&&dif<cost){cost=dif;best=i;}
        }
        if(best==inner.size()){out.resize(mark);return false;}
        const auto &b=inner[best];
        if(!zipLoop(a,b,za,zb,sa,sb,stepA,stepB,width,out)){
            allPaired=false;
            if(!sampledAnnulus(Paths{a},za,Paths{b},zb,sa,sb,stepA,stepB,width,out)){
                out.resize(mark);return false;
            }
        }
        used[best]=true;
    }
    return out.size()>mark;
}
void walls(const Paths &paths,float z,std::vector<Vertex> &out){
    for(const auto &poly:paths){
        if(poly.size()<3)continue;
        for(size_t i=0;i<poly.size();++i){
            const size_t next=(i+1)%poly.size();
            auto a=point(poly[i],z),b=point(poly[next],z);
            auto edge=b-a;if(edge.lengthSquared()<1e-20f)continue;
            const auto face=edgeNormal(poly[i],poly[next]);
            const auto na=corner(poly,i).forFace(face),nb=corner(poly,next).forFace(face);
            auto aBack=a,bBack=b;aBack.setZ(-z);bBack.setZ(-z);
            out.insert(out.end(),{v(a,na,1),v(bBack,nb,1),v(b,nb,1),
                                  v(a,na,1),v(aBack,na,1),v(bBack,nb,1)});
        }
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
// The final nine cross sections are original faceted profiles. Knots are
// exact mesh stops, so their distinct shoulders stay crisp at every quality.
using KnotProfile=std::array<std::pair<double,double>,5>;
static const std::array<KnotProfile,9> facetProfiles={{
    {{{0,0},{.16,.47},{.49,.67},{.81,.88},{1,1}}},
    {{{0,0},{.22,.11},{.43,.63},{.86,.85},{1,1}}},
    {{{0,0},{.12,.07},{.51,.23},{.76,.83},{1,1}}},
    {{{0,0},{.26,.35},{.50,.47},{.74,.82},{1,1}}},
    {{{0,0},{.10,.35},{.31,.43},{.88,.89},{1,1}}},
    {{{0,0},{.30,.18},{.53,.72},{.79,.83},{1,1}}},
    {{{0,0},{.14,.19},{.44,.31},{.69,.90},{1,1}}},
    {{{0,0},{.20,.40},{.58,.55},{.78,.91},{1,1}}},
    {{{0,0},{.31,.08},{.60,.46},{.91,.93},{1,1}}}
}};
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
    case 13:return std::sin(t*pi/2);
    case 14:return 1-std::cos(t*pi/2);
    case 15:return t*t*t;
    case 16:return 1-std::pow(1-t,3);
    case 17:return t*t*(2-t);
    case 18:return 1-(1-t)*(1-t)*(1+t);
    case 19:return t*t*t*(10+t*(-15+6*t));
    case 20:return .5*t+.5*t*t*(3-2*t);
    case 21:return std::pow(t,5);
    case 22:return 1-std::pow(1-t,5);
    case 23:{double a=t*t*t,b=std::pow(1-t,3);return a/(a+b);}
    case 24:{double a=t*t,b=(1-t)*(1-t);return a/(a+b);}
    default:{
        if(profile>=25&&profile<=33){
            const auto &knots=facetProfiles[size_t(profile-25)];
            for(size_t i=1;i<knots.size();++i)if(t<=knots[i].first){
                const auto [x0,y0]=knots[i-1];const auto [x1,y1]=knots[i];
                return y0+(y1-y0)*(t-x0)/(x1-x0);
            }
        }
        return t;
    }
    }
}
double profileDerivative(int p,double t,double segmentSlope){
    switch(p){
    case 2:{const double d=std::sqrt(std::max(0.0,1-(1-t)*(1-t)));return d<1e-10?std::numeric_limits<double>::infinity():(1-t)/d;}
    case 3:{const double d=std::sqrt(std::max(0.0,1-t*t));return d<1e-10?std::numeric_limits<double>::infinity():t/d;}
    case 4:return 6*t*(1-t);
    case 5:return .3+1.4*t;
    case 6:return .3+1.4*(1-t);
    case 11:return .5*pi*std::sin(pi*t);
    case 12:return .55+1.8*t*t*t;
    default:
        if(p>=13&&p<=24){
            const double a=std::max(0.0,t-.00001),b=std::min(1.0,t+.00001);
            return (profileHeight(p,b)-profileHeight(p,a))/(b-a);
        }
        return segmentSlope; // linear or intentional hard profile break
    }
}
std::vector<double> profileStops(int p,MeshQuality quality,float width){
    if(p>=25&&p<=33){
        std::vector<double> stops;
        for(auto k:facetProfiles[size_t(p-25)])stops.push_back(k.first);
        return stops;
    }
    switch(p){
    case 0:case 1:return {0,1};
    case 7:return {0,.35,1};
    case 8:return {0,.55,1};
    case 9:case 10:return {0,.25,.75,1};
    default:break;
    }
    // Rounded cross-sections now have an analytic fragment normal. Twenty-
    // four angular stops already give sub-pixel geometric error at the
    // supported close-up scale, without the ultra-thin offset bands that
    // can produce needle triangles near sharp terminal tips. Ultra still
    // uses its finer original Bézier outline and tighter contour sampling.
    const int n=quality==MeshQuality::Ultra?(p==2?24:40):quality==MeshQuality::High?24:8;
    std::vector<double> s{0};
    for(int i=1;i<n;++i){
        const double u=i/double(n),theta=u*pi/2;
        // Uniform angular sampling avoids coarse facets near circular endpoints.
        const double t=p==2?1-std::cos(theta):p==3?std::sin(theta):u;
        if((t-s.back())*width>=3/units&&(1-t)*width>=3/units)s.push_back(t);
    }
    s.push_back(1);return s;
}
double curveTolerance(MeshQuality quality){
    // Tolerances refer to normalized model coordinates (longest dimension = 2).
    switch(quality){
    case MeshQuality::Preview:return .0008;
    case MeshQuality::Ultra:return .000008;
    default:return .000025;
    }
}
void appendPoint(Path &out,const QPointF &p){
    IntPoint q(std::llround(p.x()*units),std::llround(p.y()*units));
    if(out.empty()||out.back()!=q)out.push_back(q);
}
double distanceSquaredToSegment(QPointF p,QPointF a,QPointF b){
    const auto chord=b-a;const double length=QPointF::dotProduct(chord,chord);
    if(length<=1e-30){const auto d=p-a;return QPointF::dotProduct(d,d);}
    const double t=std::clamp(QPointF::dotProduct(p-a,chord)/length,0.0,1.0);
    const auto d=p-(a+t*chord);return QPointF::dotProduct(d,d);
}
void flattenCubic(Path &out,QPointF a,QPointF b,QPointF c,QPointF d,double toleranceSquared,int depth=0){
    if(depth>=18||(distanceSquaredToSegment(b,a,d)<=toleranceSquared&&distanceSquaredToSegment(c,a,d)<=toleranceSquared)){
        appendPoint(out,d);return;
    }
    const auto ab=(a+b)/2,bc=(b+c)/2,cd=(c+d)/2,abc=(ab+bc)/2,bcd=(bc+cd)/2,mid=(abc+bcd)/2;
    flattenCubic(out,a,ab,abc,mid,toleranceSquared,depth+1);
    flattenCubic(out,mid,bcd,cd,d,toleranceSquared,depth+1);
}
Paths flattenPath(const QPainterPath &path,const QRectF &bounds,MeshQuality quality,size_t limit=0,const QTransform *transform=nullptr){
    size_t flushed=0;
    const double scale=2/std::max(bounds.width(),bounds.height());
    const double tolerance=curveTolerance(quality);
    auto normalized=[&](const QPainterPath::Element &e){const QPointF p((e.x-bounds.center().x())*scale,(bounds.center().y()-e.y)*scale);return transform?transform->map(p):p;};
    Paths result;Path current;QPointF previous;
    auto flush=[&](){
        if(current.size()>1&&current.front()==current.back())current.pop_back();
        if(current.size()>=3){flushed+=current.size();result.push_back(std::move(current));}
        current.clear();
    };
    for(int i=0;i<path.elementCount();++i){
        const auto e=path.elementAt(i);
        if(e.isMoveTo()){flush();previous=normalized(e);appendPoint(current,previous);}
        else if(e.isLineTo()){previous=normalized(e);appendPoint(current,previous);}
        else if(e.type==QPainterPath::CurveToElement&&i+2<path.elementCount()){
            auto a=normalized(e),b=normalized(path.elementAt(i+1)),end=normalized(path.elementAt(i+2));
            flattenCubic(current,previous,a,b,end,tolerance*tolerance);previous=end;i+=2;
        }
        if(limit&&flushed+current.size()>limit)return {};
    }
    flush();return result;
}
size_t outlineCount(const Paths &paths){
    size_t n=0;for(const auto &p:paths)n+=p.size();return n;
}
struct ShapedPart {PartStyle style;QPainterPath path;int motionGroup=-1,word=-1,line=-1;QString label,wordLabel,lineLabel;};
std::vector<ShapedPart> shapedText(const QString &text,QFont font,const MeshOptions &options,std::vector<TextCursorCell> *cells,MotionScope scope){
    font.setPixelSize(180);
    font.setLetterSpacing(QFont::PercentageSpacing,options.tracking);
    QFontMetricsF fm(font);
    std::vector<ShapedPart> parts;
    std::vector<PartStyle> styles(size_t(text.size()));
    for(const auto &r:options.runs)for(int k=std::max(0,r.start);k<std::min(int(text.size()),r.start+r.length);++k)styles[size_t(k)]=r.part;
    const bool mixed=std::any_of(styles.begin(),styles.end(),[](const auto &p){return p.overridden();});
    auto group=[&](const PartStyle &style,int motionGroup,int word,int line,const QString &label,const QString &wordLabel,const QString &lineLabel)->QPainterPath&{
        for(auto &p:parts)if(p.style==style&&p.motionGroup==motionGroup)return p.path;
        parts.push_back({style,{},motionGroup,word,line,label,wordLabel,lineLabel});parts.back().path.setFillRule(Qt::WindingFill);return parts.back().path;
    };
    auto cursorDepth=[&](int pos){
        float depth=options.depth;
        if(pos>=0&&pos<int(styles.size())&&styles[size_t(pos)].depth>0)depth=std::clamp(styles[size_t(pos)].depth,1,100)/100.f;
        switch(options.design.mode){
        case DesignMode::Button:return QPair<float,float>{.003f,-.001f};
        case DesignMode::Board:return QPair<float,float>{depth-.001f,-.001f};
        case DesignMode::Cutout:return QPair<float,float>{0.f,-options.design.thickness/100.f};
        default:return QPair<float,float>{depth*.5f,-depth*.5f};
        }
    };
    qreal y=0;int lineStart=0,nextGroup=0,nextWord=0,nextLine=0;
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
                if(cells){
                    // QTextLayout supplies grapheme-safe caret positions,
                    // including tracking, mixed fonts and bidirectional runs.
                    for(int begin=0;begin<int(lineText.size());){
                        const int end=std::clamp(layout.nextCursorPosition(begin),begin+1,int(lineText.size()));
                        const auto lead=line.cursorToX(begin,QTextLine::Leading);
                        const auto trail=line.cursorToX(begin,QTextLine::Trailing);
                        qreal finish=trail;
                        if(std::abs(finish-lead)<.001)finish=line.cursorToX(end,QTextLine::Leading);
                        QFont cellFont=font;
                        for(const auto &range:ranges)if(begin>=range.start&&begin<range.start+range.length){
                            cellFont=range.format.font();break;
                        }
                        const QFontMetricsF metrics(cellFont);
                        const auto depth=cursorDepth(lineStart+begin);
                        cells->push_back({lineStart+begin,lineStart+end,float(anchor+lead),float(anchor+finish),
                            float(y+line.ascent()-metrics.ascent()),float(y+line.ascent()+metrics.descent()),depth.first,depth.second});
                        begin=end;
                    }
                }
                // Layout is shaped once for each complete line. Extract ranges
                // from that layout rather than independently typesetting letters.
                // Shared ligature glyphs belong to the first logical range.
                struct Seen { QRawFont font; quint32 glyph; QPointF pos; int segment; };
                std::vector<Seen> seen;
                auto append=[&](const QList<QGlyphRun> &glyphRuns,const PartStyle &style,int segment,int motionGroup,int word=-1,int line=-1,QString label={},QString wordLabel={},QString lineLabel={}){
                    auto &path=group(style,motionGroup,word,line,label,wordLabel,lineLabel);
                    for(const auto &run:glyphRuns){
                        const auto glyphs=run.glyphIndexes();const auto positions=run.positions();
                        const auto raw=run.rawFont();
                        for(qsizetype i=0;i<std::min(glyphs.size(),positions.size());++i){
                            if((mixed||scope!=MotionScope::Artwork)&&std::any_of(seen.begin(),seen.end(),[&](const Seen &g){
                                return g.segment!=segment&&g.glyph==glyphs[i]&&g.pos==positions[i]&&g.font==raw;
                            }))continue;
                            if(mixed||scope!=MotionScope::Artwork)seen.push_back({raw,glyphs[i],positions[i],segment});
                            auto p=raw.pathForGlyph(glyphs[i]);
                            QTransform tr;tr.translate(positions[i].x()+anchor,positions[i].y()+y);
                            path.addPath(tr.map(p));
                        }
                    }
                };
                if(scope==MotionScope::Artwork){
                    if(!mixed)append(layout.glyphRuns(),{},0,-1);
                    else for(int begin=0;begin<int(lineText.size());){
                        const auto &style=styles[size_t(lineStart+begin)];int end=begin+1;
                        while(end<int(lineText.size())&&styles[size_t(lineStart+end)]==style)++end;
                        append(layout.glyphRuns(begin,end-begin),style,begin,-1);begin=end;
                    }
                }else{
                    // Shape complete lines once (including ligatures and bidi).
                    // Extract grapheme/word/line ranges from the same layout;
                    // style boundaries may split a group but never its pivot.
                    int wordEnd=0,wordId=-1;QString wordLabel;
                    const int lineId=nextLine++;
                    for(int begin=0;begin<int(lineText.size());){
                        if(lineText.at(begin).isSpace()){++begin;continue;}
                        int finish=begin+1;
                        if(scope==MotionScope::Line)finish=int(lineText.size());
                        else if(scope==MotionScope::Character)finish=std::clamp(layout.nextCursorPosition(begin),begin+1,int(lineText.size()));
                        else while(finish<int(lineText.size())&&!lineText.at(finish).isSpace())++finish;
                        if(begin>=wordEnd){
                            wordEnd=begin+1;while(wordEnd<int(lineText.size())&&!lineText.at(wordEnd).isSpace())++wordEnd;
                            wordId=nextWord++;wordLabel=lineText.mid(begin,wordEnd-begin);
                        }
                        const int id=nextGroup++;
                        for(int start=begin;start<finish;){
                            const auto &style=styles[size_t(lineStart+start)];int end=start+1;
                            while(end<finish&&styles[size_t(lineStart+end)]==style)++end;
                            append(layout.glyphRuns(start,end-start),style,start,id,wordId,lineId,lineText.mid(begin,finish-begin),wordLabel,lineText);start=end;
                        }
                        begin=finish;
                    }
                }
            }
        }else if(cells){
            const auto depth=cursorDepth(lineStart);
            cells->push_back({lineStart,lineStart,0,0,float(y),float(y+fm.height()),depth.first,depth.second});
        }
        y+=fm.lineSpacing()*options.lineSpacing/100;
        lineStart+=int(lineText.size())+1;
    }
    return parts;
}
}
// A direct regression for the original nearest-edge discontinuity. Two
// adjacent rounded-bevel rings near a convex miter must not flip between
// perpendicular source edges just because of tiny coordinate perturbations.
bool bevelFieldRegression(){
    const Paths square{{{0,0},{1000000,0},{1000000,1000000},{0,1000000}}};
    const SourceNormalField field(square);
    const auto a=field.at(QPointF(.03002,.03)).forBevel();
    const auto b=field.at(QPointF(.03,.03002)).forBevel();
    const auto mid=field.at(QPointF(.03,.03)).forBevel();
    const auto straight=field.at(QPointF(.03,.5)).forBevel();
    return QVector3D::dotProduct(a,b)>.9999f&&
           QVector3D::dotProduct(a,mid)>.9999f&&
           QVector3D::dotProduct(b,mid)>.9999f&&
           mid.x()<-.65f&&mid.y()<-.65f&&straight.x()<-.99f&&std::abs(straight.y())<.01f;
}
QStringList bevelProfiles(){
    return {"None","Classic chamfer","Rounded edge","Concave cove","Soft ogee","Rising curve",
            "Soft shoulder","Double-cut crown","Double-cut foot","Raised shoulder","Central ridge",
            "Sinusoidal","Steep inner lip",
            "Silk dome","Silk cove","Cubic rise","Cubic shoulder","Soft ramp","Reverse ramp",
            "Sculpted S","Gentle S","Deep sweep","Broad shoulder","Crown roll","Satin roll",
            "Faceted fan","Inset crown","Deep facet","Split ridge","Narrow shoulder","Raised facet",
            "Inner prism","Fine crown","Long facet"};
}
static MeshResult buildPart(const Paths &input,const MeshOptions &o,MeshQuality quality){
    MeshResult result;result.effectiveQuality=quality;
    Paths base;
    Clipper unioner;unioner.AddPaths(input,ptSubject,true);
    if(!unioner.Execute(ctUnion,base,pftNonZero,pftNonZero)||base.empty())return result;
    const auto topo=topology(base);
    result.outlineVertices=outlineCount(base);
    float w=o.profile?std::clamp(o.bevelWidth,0.f,.25f):0.f;
    std::vector<double> stops;
    std::vector<Paths> rings;
    // A narrower bevel is preferable to erasing a small glyph or its counter.
    while(w>=.0002f){
        stops=profileStops(o.profile,quality,w);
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
        const double ta=stops[i-1],tb=stops[i],ha=profileHeight(o.profile,ta),hb=profileHeight(o.profile,tb);
        float za=shoulder+bevelHeight*float(ha),zb=shoulder+bevelHeight*float(hb);
        const double secant=(hb-ha)/(tb-ta),ratio=bevelHeight/w;
        const double sa=ratio*profileDerivative(o.profile,ta,secant),sb=ratio*profileDerivative(o.profile,tb,secant);
        ++result.bevelBands;
        bool allPaired=false;
        if(pairedBand(rings[i-1],za,rings[i],zb,sa,sb,quality,w,result.vertices,allPaired)){
            if(allPaired)++result.pairedBevelBands;
        }else if(!sampledAnnulus(rings[i-1],za,rings[i],zb,sa,sb,pairedStep(rings[i-1],quality,w),pairedStep(rings[i],quality,w),w,result.vertices)){valid=false;break;}
    }
    if(valid)valid=tessellate(rings.back(),top,{},0,result.vertices,0);
    if(!valid){
        result.bevelBands=result.pairedBevelBands=0;
        result.vertices.clear();
        if(!tessellate(base,top,{},0,result.vertices,0))return {};
        walls(base,top,result.vertices);return result;
    }
    result.effectiveBevel=w;return result;
}
// Original closed outlines for plaque and frame designs, in the same
// model coordinates as the shaped text. All contours are CCW.
QStringList designShapeNames(){
    return {"Oval","Rounded rectangle","Rectangle","Circle","Square","Capsule",
            "Chamfered rectangle","Inset corners","Diamond","Triangle","Inverted triangle",
            "Pentagon","Hexagon","Heptagon","Octagon","Nonagon","Decagon","Dodecagon",
            "Trapezoid","Inverted trapezoid","Parallelogram","Shield","Arch","Heart",
            "4-point star","5-point star","6-point star","8-point star","Cross","Gear",
            "Scalloped","Ticket"};
}
static Path designOutline(DesignShape shape,double rx,double ry,MeshQuality quality){
    Path p;
    const int quarter=quality==MeshQuality::Preview?24:quality==MeshQuality::High?48:192;
    auto polygon=[&](std::initializer_list<QPointF> points){
        for(auto v:points)appendPoint(p,{v.x()*rx,v.y()*ry});
    };
    auto radial=[&](int n,double start,double inner=1.0){
        // Polygon or alternating inner/outer star radius. Normalize the
        // silhouette on both axes, without moving its editable centre.
        std::vector<QPointF> points;double mx=0,my=0;
        for(int i=0;i<n;++i){
            const double a=start+2*pi*i/n,r=i%2?inner:1;
            const QPointF v(r*std::cos(a),r*std::sin(a));points.push_back(v);
            mx=std::max(mx,std::abs(v.x()));my=std::max(my,std::abs(v.y()));
        }
        for(auto v:points)appendPoint(p,{rx*v.x()/mx,ry*v.y()/my});
    };
    switch(shape){
    case DesignShape::Rectangle:
    case DesignShape::Square:
        if(shape==DesignShape::Square)rx=ry=std::max(rx,ry);
        polygon({{1,1},{-1,1},{-1,-1},{1,-1}});break;
    case DesignShape::RoundedRectangle:
    case DesignShape::Capsule:{
        const double radius=(shape==DesignShape::Capsule?1.0:.24)*std::min(rx,ry);
        const QPointF centres[]={{rx-radius,ry-radius},{-rx+radius,ry-radius},
                                  {-rx+radius,-ry+radius},{rx-radius,-ry+radius}};
        for(int corner=0;corner<4;++corner)for(int i=0;i<=quarter;++i){
            const double a=(corner+i/double(quarter))*pi/2;
            appendPoint(p,centres[corner]+QPointF(radius*std::cos(a),radius*std::sin(a)));
        }
        break;}
    case DesignShape::ChamferedRectangle:
        polygon({{1,.65},{.75,1},{-.75,1},{-1,.65},{-1,-.65},{-.75,-1},{.75,-1},{1,-.65}});break;
    case DesignShape::InsetCorners:
        polygon({{1,.68},{.77,.68},{.77,1},{-.77,1},{-.77,.68},{-1,.68},{-1,-.68},{-.77,-.68},{-.77,-1},{.77,-1},{.77,-.68},{1,-.68}});break;
    case DesignShape::Diamond:polygon({{1,0},{0,1},{-1,0},{0,-1}});break;
    case DesignShape::Triangle:polygon({{0,1},{-1,-1},{1,-1}});break;
    case DesignShape::InvertedTriangle:polygon({{1,1},{-1,1},{0,-1}});break;
    case DesignShape::Pentagon:radial(5,pi/2);break;
    case DesignShape::Hexagon:radial(6,0);break;
    case DesignShape::Heptagon:radial(7,pi/2);break;
    case DesignShape::Octagon:radial(8,pi/8);break;
    case DesignShape::Nonagon:radial(9,pi/2);break;
    case DesignShape::Decagon:radial(10,pi/10);break;
    case DesignShape::Dodecagon:radial(12,pi/12);break;
    case DesignShape::Trapezoid:polygon({{.62,1},{-.62,1},{-1,-1},{1,-1}});break;
    case DesignShape::InvertedTrapezoid:polygon({{1,1},{-1,1},{-.62,-1},{.62,-1}});break;
    case DesignShape::Parallelogram:polygon({{1,1},{-.56,1},{-1,-1},{.56,-1}});break;
    case DesignShape::Shield:
        polygon({{1,.92},{.56,.86},{0,1},{-.56,.86},{-1,.92},{-.94,-.25},{-.65,-.65},{0,-1},{.65,-.65},{.94,-.25}});break;
    case DesignShape::Arch:
        for(int i=0;i<=2*quarter;++i){const double a=pi*i/(2*quarter);appendPoint(p,{rx*std::cos(a),ry*(.12+.88*std::sin(a))});}
        appendPoint(p,{-rx,-ry});appendPoint(p,{rx,-ry});break;
    case DesignShape::Heart:{
        // Smooth original Bézier silhouette with a shallow central cleft,
        // sampled with the same quality levels as other curved shapes.
        QPainterPath outline;outline.moveTo(0,.43);
        outline.cubicTo(.42,1.20,1.20,1.13,.96,.21);
        outline.cubicTo(.79,-.46,.30,-.78,0,-1);
        outline.cubicTo(-.30,-.78,-.79,-.46,-.96,.21);
        outline.cubicTo(-1.20,1.13,-.42,1.20,0,.43);
        const auto b=outline.boundingRect();
        for(int i=0;i<quarter*4;++i){auto v=outline.pointAtPercent(i/double(quarter*4));appendPoint(p,{v.x()*rx/std::max(std::abs(b.left()),std::abs(b.right())),v.y()*ry/std::max(std::abs(b.top()),std::abs(b.bottom()))});}
        break;}
    case DesignShape::Star4:radial(8,0,.49);break;
    case DesignShape::Star5:radial(10,pi/2,.57);break;
    case DesignShape::Star6:radial(12,pi/2,.63);break;
    case DesignShape::Star8:radial(16,0,.70);break;
    case DesignShape::Cross:
        polygon({{.40,1},{-.40,1},{-.40,.40},{-1,.40},{-1,-.40},{-.40,-.40},{-.40,-1},{.40,-1},{.40,-.40},{1,-.40},{1,.40},{.40,.40}});break;
    case DesignShape::Gear:
        for(int i=0;i<48;++i){const double a=2*pi*i/48,r=i%4==0||i%4==3?.82:1;appendPoint(p,{rx*r*std::cos(a),ry*r*std::sin(a)});}break;
    case DesignShape::Scalloped:
        for(int i=0;i<quarter*4;++i){const double a=2*pi*i/(quarter*4),r=.92+.08*std::cos(12*a);appendPoint(p,{rx*r*std::cos(a),ry*r*std::sin(a)});}break;
    case DesignShape::Ticket:
        appendPoint(p,{rx,ry});appendPoint(p,{-rx,ry});appendPoint(p,{-rx,.27*ry});
        for(int i=1;i<=2*quarter;++i){const double a=pi*i/(2*quarter);appendPoint(p,{rx*(-1+.19*std::sin(a)),ry*.27*std::cos(a)});}
        appendPoint(p,{-rx,-ry});appendPoint(p,{rx,-ry});appendPoint(p,{rx,-.27*ry});
        for(int i=1;i<=2*quarter;++i){const double a=pi*i/(2*quarter);appendPoint(p,{rx*(1-.19*std::sin(a)),-ry*.27*std::cos(a)});}
        break;
    case DesignShape::Circle:
    case DesignShape::Oval:
        if(shape==DesignShape::Circle)rx=ry=std::max(rx,ry);
        for(int i=0;i<quarter*4;++i){const double a=2*pi*i/(quarter*4);appendPoint(p,{rx*std::cos(a),ry*std::sin(a)});}
        break;
    default:return {};
    }
    if(p.size()>1&&p.front()==p.back())p.pop_back();
    if(!Orientation(p))ReversePath(p);
    return p;
}
QPolygonF designShapePreview(DesignShape shape){
    QPolygonF polygon;
    const double ry=shape==DesignShape::Square||shape==DesignShape::Circle?1.0:.70;
    for(const auto &v:designOutline(shape,1,ry,MeshQuality::Preview))polygon<<QPointF(v.X/units,-v.Y/units);
    return polygon;
}
static bool designDifference(const Path &outer,const Paths &holes,Paths &result){
    Clipper c;
    if(!c.AddPath(outer,ptSubject,true))return false;
    if(!holes.empty())c.AddPaths(holes,ptClip,true);
    return c.Execute(ctDifference,result,pftNonZero,pftNonZero)&&!result.empty();
}
// Canonicalise each SVG object's fill independently, then union the
// silhouettes. Applying even/odd globally would erase overlapping objects.
static Paths customShapePaths(const SvgShape &asset,MeshQuality quality,double scaleX,double scaleY){
    if(!asset.valid()||!std::isfinite(scaleX)||!std::isfinite(scaleY)||scaleX<=0||scaleY<=0)return {};
    constexpr size_t budget=24000;
    Clipper merged;size_t count=0;bool filled=false;
    for(const auto &path:asset.paths){
        auto raw=flattenPath(path,asset.bounds,quality,budget);
        if(raw.empty())return {};
        count+=outlineCount(raw);if(count>budget)return {};
        Clipper object;Paths canonical;object.AddPaths(raw,ptSubject,true);
        const auto fill=path.fillRule()==Qt::OddEvenFill?pftEvenOdd:pftNonZero;
        if(!object.Execute(ctUnion,canonical,fill,fill))return {};
        if(!canonical.empty()){merged.AddPaths(canonical,ptSubject,true);filled=true;}
    }
    Paths result;
    if(!filled||!merged.Execute(ctUnion,result,pftNonZero,pftNonZero)||outlineCount(result)>budget)return {};
    for(auto &path:result)for(auto &point:path){
        point.X=std::llround(point.X*scaleX);point.Y=std::llround(point.Y*scaleY);
    }
    return result;
}
bool usableSvgShape(const SvgShape &asset){
    // Reject excessive or empty boolean geometry before changing the editor
    // or opening an embedded asset. Check both preview and export detail.
    for(auto quality:{MeshQuality::Preview,MeshQuality::High,MeshQuality::Ultra})
        if(customShapePaths(asset,quality,1.,1.).empty())return false;
    return true;
}
MeshResult makeTextMesh(const QString &text,const QFont &font,const MeshOptions &o,bool includeCursor,MotionScope scope){
    MeshResult result;
    const auto &d=o.design;
    const bool panel=d.mode!=DesignMode::Text;
    if((text.trimmed().isEmpty()&&!panel&&!includeCursor)||text.size()>2000||!std::isfinite(o.depth)||o.depth<=0||o.depth>3||
       !std::isfinite(o.bevelWidth)||o.bevelWidth<0||!std::isfinite(o.tracking)||o.tracking<50||o.tracking>200||
       !std::isfinite(o.lineSpacing)||o.lineSpacing<50||o.lineSpacing>250||o.profile<0||o.profile>=bevelProfiles().size()||
       int(d.mode)<0||int(d.mode)>4||int(d.shape)<0||int(d.shape)>=int(DesignShape::Count)||d.padding<5||d.padding>100||
       d.thickness<2||d.thickness>100||d.borderWidth<2||d.borderWidth>40||d.bevel<0||d.bevel>36||d.profile<0||d.profile>=bevelProfiles().size()||
       !d.colour.isValid()||d.finish<0||d.finish>11||(d.useCustomShape&&!d.customShape.valid())||!d.svgSize.valid()||!o.lettering.valid())return result;
    const auto parts=shapedText(text,font,o,includeCursor?&result.cursorCells:nullptr,d.mode==DesignMode::Cutout?MotionScope::Artwork:scope);
    QRectF bounds;bool anyBevel=panel&&d.bevel>0&&d.profile>0;
    for(const auto &p:parts){
        if(p.path.isEmpty())continue;
        bounds=bounds.united(p.path.boundingRect());
        int profile=p.style.profile>=0?p.style.profile:o.profile;
        float width=p.style.width>=0?p.style.width/1000.f:o.bevelWidth;
        anyBevel=anyBevel||(profile>0&&width>0);
    }
    const bool noInk=bounds.isEmpty();
    if(noInk){
        if(!panel){
            // Blank text still needs a usable insertion point. It must not
            // affect the fallback camera or create any exported geometry.
            QFont blank=font;blank.setPixelSize(180);
            const QFontMetricsF metrics(blank);
            bounds=QRectF(-metrics.height(),0,2*metrics.height(),metrics.height());
        }else bounds=QRectF(0,0,2,1);
    }
    const double cursorScale=2/std::max(bounds.width(),bounds.height());
    for(auto &cell:result.cursorCells){
        cell.x0=float((cell.x0-bounds.center().x())*cursorScale);
        cell.x1=float((cell.x1-bounds.center().x())*cursorScale);
        cell.top=float((bounds.center().y()-cell.top)*cursorScale);
        cell.bottom=float((bounds.center().y()-cell.bottom)*cursorScale);
    }
    if(noInk&&!panel)return result;
    auto quality=MeshQuality(std::clamp(int(o.quality),0,2));
    std::vector<Paths> inputs;
    const size_t budget=anyBevel?24000:100000;
    for(;;){
        size_t total=0;inputs.clear();
        for(const auto &p:parts){inputs.push_back(flattenPath(p.path,bounds,quality));total+=outlineCount(inputs.back());}
        if(total<=budget||quality==MeshQuality::Preview)break;
        quality=MeshQuality(int(quality)-1);
    }
    // Keep the neutral contours for automatic panel fitting. Re-flatten
    // transformed lettering at the same world-space curve tolerance, rather
    // than stretching a coarse polygon (especially important at 8K).
    const auto letteringMatrix=o.lettering.matrix();
    std::vector<Paths> transformedInputs;
    auto letteringQuality=quality;
    if(!o.lettering.identity()){
        for(;;){
            size_t total=0;transformedInputs.clear();
            for(const auto &p:parts){
                transformedInputs.push_back(flattenPath(p.path,bounds,letteringQuality,0,&letteringMatrix));
                total+=outlineCount(transformedInputs.back());
            }
            if(total<=budget||letteringQuality==MeshQuality::Preview)break;
            letteringQuality=MeshQuality(int(letteringQuality)-1);
        }
    }
    const auto &letterInputs=o.lettering.identity()?inputs:transformedInputs;
    result.effectiveQuality=letteringQuality;bool first=true;
    // Compact group IDs of actual ink (space-only/empty outlines do not
    // steal a timing slot). A mixed-style word shares one group pivot.
    QMap<int,QRectF> rawGroups,rawWords,rawLines;
    QMap<int,QString> groupLabels,wordLabels,lineLabels;
    for(const auto &p:parts)if(p.motionGroup>=0&&!p.path.isEmpty()){
        const auto rect=p.path.boundingRect();
        rawGroups[p.motionGroup]=rawGroups.value(p.motionGroup).united(rect);
        groupLabels[p.motionGroup]=p.label;
        if(p.word>=0){rawWords[p.word]=rawWords.value(p.word).united(rect);wordLabels[p.word]=p.wordLabel;}
        if(p.line>=0){rawLines[p.line]=rawLines.value(p.line).united(rect);lineLabels[p.line]=p.lineLabel;}
    }
    QMap<int,int> groupIds,wordIds,lineIds;
    for(auto it=rawGroups.cbegin();it!=rawGroups.cend();++it){groupIds[it.key()]=result.motionGroups++;result.timelineTargets.characters.append(groupLabels[it.key()]);}
    for(auto it=rawWords.cbegin();it!=rawWords.cend();++it){wordIds[it.key()]=int(result.timelineTargets.words.size());result.timelineTargets.words.append(wordLabels[it.key()]);}
    for(auto it=rawLines.cbegin();it!=rawLines.cend();++it){lineIds[it.key()]=int(result.timelineTargets.lines.size());result.timelineTargets.lines.append(lineLabels[it.key()]);}
    result.timelineTargets.support=panel;
    auto pivot=[&](const QRectF &r){
        const auto c=r.center();
        const QPointF p((c.x()-bounds.center().x())*cursorScale,(bounds.center().y()-c.y())*cursorScale);
        const auto moved=o.lettering.identity()?p:letteringMatrix.map(p);
        return QVector3D(float(moved.x()),float(moved.y()),0);
    };

    auto append=[&](MeshResult mesh,const MeshOptions &options,const PartStyle &style,float z,bool support){
        if(mesh.vertices.empty()||result.vertices.size()+mesh.vertices.size()>8000000)return false;
        for(auto &v:mesh.vertices)v.pz+=z;
        result.batches.push_back({result.vertices.size(),mesh.vertices.size(),options.depth,mesh.effectiveBevel,
                                  options.profile,style,z,support});
        result.vertices.insert(result.vertices.end(),mesh.vertices.begin(),mesh.vertices.end());
        result.outlineVertices+=mesh.outlineVertices;result.bevelBands+=mesh.bevelBands;result.pairedBevelBands+=mesh.pairedBevelBands;
        result.effectiveBevel=first?mesh.effectiveBevel:std::min(result.effectiveBevel,mesh.effectiveBevel);first=false;
        return true;
    };
    if(panel){
        const double scale=1/std::max(bounds.width(),bounds.height());
        double rx=std::max(.075,bounds.width()*scale),ry=std::max(.075,bounds.height()*scale);
        if(!d.useCustomShape&&(d.shape==DesignShape::Circle||d.shape==DesignShape::Square))rx=ry=std::max(rx,ry);
        if(!d.useCustomShape&&(d.shape==DesignShape::Oval||d.shape==DesignShape::Circle)){
            // Fit the actual glyph contours rather than blindly clipping
            // the corners of a multiline rectangular text layout.
            double factor=1;
            for(const auto &group:inputs)for(const auto &path:group)for(const auto &v:path)
                factor=std::max(factor,std::hypot(v.X/(units*rx),v.Y/(units*ry)));
            rx*=factor;ry*=factor;
        }
        rx=rx*(1+d.padding/100.)+.045;ry=ry*(1+d.padding/100.)+.045;
        Paths body;
        if(d.useCustomShape){
            const auto &transform=d.svgSize;
            const auto b=d.customShape.bounds;const double longest=std::max(b.width(),b.height());
            const double size=std::max(rx,ry);
            const double sx=transform.fixedSize?transform.width/100.*longest/b.width():size*transform.width/100.;
            const double sy=transform.fixedSize?transform.height/100.*longest/b.height():size*transform.height/100.;
            // Work in the SVG's centred local XY plane: independent
            // dimensions, then rotation, then translation. Transform the
            // filled contours before cuts, border offsets or bevel meshing;
            // the original SVG bytes, lettering and extrusion stay intact.
            auto silhouette=customShapePaths(d.customShape,quality,sx,sy);
            if(silhouette.empty())return {};
            if(transform.rotation||transform.offsetX||transform.offsetY){
                const double angle=transform.rotation*pi/180.;
                const double cosA=std::cos(angle),sinA=std::sin(angle);
                const double dx=2*units*transform.offsetX/100.,dy=2*units*transform.offsetY/100.;
                for(auto &path:silhouette)for(auto &point:path){
                    const double x=point.X,y=point.Y;
                    point.X=std::llround(x*cosA-y*sinA+dx);
                    point.Y=std::llround(x*sinA+y*cosA+dy);
                }
            }
            if(d.mode==DesignMode::Cutout){
                Clipper c; c.AddPaths(silhouette,ptSubject,true);
                for(const auto &group:letterInputs)if(!group.empty())c.AddPaths(group,ptClip,true);
                if(!c.Execute(ctDifference,body,pftNonZero,pftNonZero)||body.empty())return {};
            }else if(d.mode==DesignMode::Border){
                // Offset all filled contours, then subtract the original.
                // Original holes and separate islands remain part of the frame.
                const double width=2*std::min(b.width()*sx,b.height()*sy)/longest*d.borderWidth/100.;
                ClipperOffset co(2.,60.);co.AddPaths(silhouette,jtMiter,etClosedPolygon);
                Paths outer;co.Execute(outer,width*units);
                Clipper c;c.AddPaths(outer,ptSubject,true);c.AddPaths(silhouette,ptClip,true);
                if(!c.Execute(ctDifference,body,pftNonZero,pftNonZero)||body.empty())return {};
            }else body=silhouette;
        }else{
        if(d.shape==DesignShape::Square)rx=ry=std::max(rx,ry);
        Path inner=designOutline(d.shape,rx,ry,quality);
        if(int(d.shape)>=4){
            // A filled rectangle is a conservative envelope for every
            // glyph and its bevel, even when a concave notch lies between
            // contour vertices. Fit it before the actual glyph boolean.
            const auto envelope=designOutline(DesignShape::Rectangle,rx,ry,quality);
            auto enclosed=[&]{
                Clipper c;Paths outside;
                return c.AddPath(envelope,ptSubject,true)&&c.AddPath(inner,ptClip,true)&&
                       c.Execute(ctDifference,outside,pftNonZero,pftNonZero)&&outside.empty();
            };
            for(int attempts=0;attempts<16&&!enclosed();++attempts){
                rx*=1.12;ry*=1.12;inner=designOutline(d.shape,rx,ry,quality);
            }
            if(!enclosed())return {};
        }
        // Verify actual containment before cutting holes. The additional
        // margin protects text corners and the panel's rounded bevel.
        auto contains=[&]{
            for(const auto &group:inputs)for(const auto &path:group)for(const auto &v:path)
                if(PointInPolygon(v,inner)!=1)return false;
            return true;
        };
        for(int attempts=0;attempts<5&&!contains();++attempts){
            rx*=1.15;ry*=1.15;inner=designOutline(d.shape,rx,ry,quality);
        }
        if(!contains())return {};
        if(d.mode==DesignMode::Cutout){
            // The complete text outline is a boolean subtraction, including
            // true counters (the centre islands of O, B, etc.).
            Clipper glyphs;bool have=false;Paths cut;
            for(const auto &group:letterInputs)if(!group.empty()){glyphs.AddPaths(group,ptSubject,true);have=true;}
            if(have&&!glyphs.Execute(ctUnion,cut,pftNonZero,pftNonZero))return {};
            if(!designDifference(inner,cut,body))return {};
        }else if(d.mode==DesignMode::Border){
            const double width=2*std::min(rx,ry)*d.borderWidth/100.;
            if(int(d.shape)<4){
                if(!designDifference(designOutline(d.shape,rx+width,ry+width,quality),Paths{inner},body))return {};
            }else{
                // True outward offset rather than scaling: concave arms,
                // notches and sloped edges retain a continuous frame wall.
                ClipperOffset co(2.0,60.0);co.AddPath(inner,jtMiter,etClosedPolygon);
                Paths outer;co.Execute(outer,width*units);
                if(outer.size()!=1||!designDifference(outer.front(),Paths{inner},body)||topology(body)!=std::make_pair(1,1))return {};
            }
        }else body={inner};
        }
        MeshOptions support;support.depth=d.thickness/100.f;support.profile=d.bevel?d.profile:0;
        support.bevelWidth=d.bevel/1000.f;
        // Board and button front surfaces sit at z=0. A free-standing
        // border shares the original text's midplane.
        const float z=d.mode==DesignMode::Border?0.f:-support.depth*.5f;
        if(!append(buildPart(body,support,quality),support,{},z,true))return {};
    }
    if(d.mode==DesignMode::Cutout)return result;
    for(size_t i=0;i<parts.size();++i){
        if(letterInputs[i].empty())continue;
        const auto &style=parts[i].style;
        MeshOptions part;part.depth=style.depth>0?std::clamp(style.depth,1,100)/100.f:o.depth;
        part.profile=style.profile>=0?std::clamp(style.profile,0,int(bevelProfiles().size())-1):o.profile;
        part.bevelWidth=style.width>=0?std::clamp(style.width,0,36)/1000.f:o.bevelWidth;
        if(d.mode==DesignMode::Button){part.depth=.004f;part.profile=0;part.bevelWidth=0;}
        const float z=(d.mode==DesignMode::Button||d.mode==DesignMode::Board)?part.depth*.5f-.001f:0.f;
        if(!append(buildPart(letterInputs[i],part,letteringQuality),part,style,z,false))return {};
        const int group=parts[i].motionGroup;
        if(group>=0&&groupIds.contains(group)){
            auto &batch=result.batches.back();batch.motionGroup=groupIds[group];
            batch.motionPivot=pivot(rawGroups[group]);
            const int word=parts[i].word,line=parts[i].line;
            if(wordIds.contains(word)){batch.motionWord=wordIds[word];batch.wordPivot=pivot(rawWords[word]);}
            if(lineIds.contains(line)){batch.motionLine=lineIds[line];batch.linePivot=pivot(rawLines[line]);}
        }
    }
    return result;
}

