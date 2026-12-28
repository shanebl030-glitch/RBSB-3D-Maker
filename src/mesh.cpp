#include "mesh.h"
#include <QPainterPath>
#include <QFontMetricsF>
#include <QPolygonF>
#include <GL/glu.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>

namespace {
struct TessData {
    std::deque<std::array<GLdouble,3>> points;
    std::vector<QVector3D> primitive, triangles;
    GLenum mode = GL_TRIANGLES;
    bool failed = false;
};
void begin(GLenum mode, void *user) {
    auto &d = *static_cast<TessData*>(user);
    d.mode = mode; d.primitive.clear();
}
void vertex(void *point, void *user) {
    auto *p = static_cast<GLdouble*>(point);
    static_cast<TessData*>(user)->primitive.emplace_back(float(p[0]),float(p[1]),0);
}
void end(void *user) {
    auto &d = *static_cast<TessData*>(user);
    auto &p = d.primitive;
    auto tri = [&](size_t a,size_t b,size_t c) {
        d.triangles.insert(d.triangles.end(),{p[a],p[b],p[c]});
    };
    if (d.mode == GL_TRIANGLES) {
        for(size_t i=0;i+2<p.size();i+=3) tri(i,i+1,i+2);
    } else if(d.mode == GL_TRIANGLE_FAN) {
        for(size_t i=1;i+1<p.size();++i) tri(0,i,i+1);
    } else if(d.mode == GL_TRIANGLE_STRIP) {
        for(size_t i=0;i+2<p.size();++i) {
            if(i%2) tri(i+1,i,i+2); else tri(i,i+1,i+2);
        }
    } else d.failed=true;
}
void combine(GLdouble p[3], void *[4], GLfloat[4], void **out, void *user) {
    auto &d = *static_cast<TessData*>(user);
    d.points.push_back({p[0],p[1],p[2]});
    *out = d.points.back().data();
}
void error(GLenum,void *user) { static_cast<TessData*>(user)->failed=true; }
Vertex v(QVector3D p,QVector3D n,float side) {
    return {p.x(),p.y(),p.z(),n.x(),n.y(),n.z(),side};
}
}
std::vector<Vertex> textMesh(const QString &text,const QFont &font,float depth) {
    if(text.trimmed().isEmpty() || !std::isfinite(depth) || depth<=0 || text.size()>4000) return {};
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    QFont scaled=font; scaled.setPixelSize(180);
    QFontMetricsF fm(scaled);
    float y=0;
    for(const auto &line:text.split('\n')) {
        path.addText(QPointF(-fm.horizontalAdvance(line)/2,y),scaled,line);
        y+=float(fm.lineSpacing());
    }
    const auto b=path.boundingRect();
    if(b.isEmpty()) return {};
    float scale=2.0f/float(std::max(b.width(),b.height()));
    const auto polys=path.toSubpathPolygons();
    TessData d;
    GLUtesselator *t=gluNewTess();
    if(!t) return {};
    gluTessCallback(t,GLU_TESS_BEGIN_DATA,reinterpret_cast<_GLUfuncptr>(begin));
    gluTessCallback(t,GLU_TESS_VERTEX_DATA,reinterpret_cast<_GLUfuncptr>(vertex));
    gluTessCallback(t,GLU_TESS_END_DATA,reinterpret_cast<_GLUfuncptr>(end));
    gluTessCallback(t,GLU_TESS_COMBINE_DATA,reinterpret_cast<_GLUfuncptr>(combine));
    gluTessCallback(t,GLU_TESS_ERROR_DATA,reinterpret_cast<_GLUfuncptr>(error));
    gluTessProperty(t,GLU_TESS_WINDING_RULE,GLU_TESS_WINDING_NONZERO);
    gluTessNormal(t,0,0,1);
    auto xy=[&](QPointF p){return QVector3D(float(p.x()-b.center().x())*scale,float(b.center().y()-p.y())*scale,0);};
    gluTessBeginPolygon(t,&d);
    for(const auto &poly:polys) {
        if(poly.size()<3) continue;
        gluTessBeginContour(t);
        const auto count=poly.isClosed()?poly.size()-1:poly.size();
        for(qsizetype i=0;i<count;++i) {
            auto p=xy(poly[i]); d.points.push_back({p.x(),p.y(),0});
            auto *a=d.points.back().data(); gluTessVertex(t,a,a);
        }
        gluTessEndContour(t);
    }
    gluTessEndPolygon(t); gluDeleteTess(t);
    if(d.failed || d.triangles.empty()) return {};
    std::vector<Vertex> result;
    float z=depth/2;
    for(size_t i=0;i+2<d.triangles.size();i+=3) {
        for(size_t j=0;j<3;++j) {
            auto p=d.triangles[i+j]; p.setZ(z); result.push_back(v(p,{0,0,1},0));
        }
        for(int j=2;j>=0;--j) {
            auto p=d.triangles[i+size_t(j)]; p.setZ(-z); result.push_back(v(p,{0,0,-1},0));
        }
    }
    for(const auto &poly:polys) {
        const auto count=poly.isClosed()?poly.size()-1:poly.size();
        for(qsizetype i=0;i<count;++i) {
            auto q=poly[i], r=poly[(i+1)%count];
            auto a=xy(q), c=xy(r);
            auto e=c-a;
            if(e.lengthSquared()<1e-12f) continue;
            QVector3D n(e.y(),-e.x(),0); n.normalize();
            QPointF mid=(q+r)/2;
            QPointF offset(n.x()*0.2,-n.y()*0.2);
            if(path.contains(mid+offset)) n=-n;
            a.setZ(z); c.setZ(z);
            auto af=a,cf=c; af.setZ(-z);cf.setZ(-z);
            for(auto p:{a,c,cf,a,cf,af}) result.push_back(v(p,n,1));
        }
    }
    return result;
}
