#include "camera.h"
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
QMatrix4x4 rotation(QVector3D a){
    QMatrix4x4 m;
    m.rotate(a.x(),1,0,0);m.rotate(a.y(),0,1,0);m.rotate(a.z(),0,0,1);
    return m;
}
struct Bounds{
    QVector3D low,high;
};
Bounds projectedBounds(QVector3D low,QVector3D high,const QMatrix4x4 &rotation){
    const float large=std::numeric_limits<float>::max();
    Bounds b{{large,large,large},{-large,-large,-large}};
    for(int i=0;i<8;++i){
        const auto p=rotation.map(QVector3D(i&1?low.x():high.x(),i&2?low.y():high.y(),i&4?low.z():high.z()));
        b.low.setX(std::min(b.low.x(),p.x()));b.high.setX(std::max(b.high.x(),p.x()));
        b.low.setY(std::min(b.low.y(),p.y()));b.high.setY(std::max(b.high.y(),p.y()));
        b.low.setZ(std::min(b.low.z(),p.z()));b.high.setZ(std::max(b.high.z(),p.z()));
    }
    return b;
}
}
CameraFrame makeCameraFrame(QVector3D minCorner,QVector3D maxCorner,
                            QVector3D angles,QVector3D fitAngles,QSize pixels,float zoom,QPointF pan,const ReflectionSettings &reflection){
    const float width=float(std::max(1,pixels.width())),height=float(std::max(1,pixels.height()));
    const float aspect=width/height;
    CameraFrame frame;
    frame.model=rotation(angles);
    auto reference=projectedBounds(minCorner,maxCorner,rotation(fitAngles));
    auto current=projectedBounds(minCorner,maxCorner,frame.model);
    // Mirror the posed artwork in camera space; its Y extent is compressed
    // independently of the actual mesh. Both fit and current bounds include
    // the reflection, but the scale uses the last explicit fit orientation.
    if(reflection.enabled){
        const float length=reflection.length/100.f,gap=reflection.gap/100.f;
        const float span=std::max(current.high.y()-current.low.y(),.001f);
        frame.reflectionLowY=current.low.y();frame.reflectionSpan=span;
        QMatrix4x4 mirror;
        mirror.translate(0,current.low.y()*(1+length)-gap*span,0);
        mirror.scale(1,-length,1);
        frame.reflectionModel=mirror*frame.model;
        current.low.setY(current.low.y()-span*(length+gap));
        reference.low.setY(reference.low.y()-std::max(reference.high.y()-reference.low.y(),.001f)*(length+gap));
    }
    // Reference extents are recalculated for document/viewport changes,
    // never from the current orbit. No auto-zoom during rotation.
    frame.halfHeight=std::max(.05f,std::max((reference.high.y()-reference.low.y())*.5f,
        (reference.high.x()-reference.low.x())*.5f/aspect))*1.12f/std::max(zoom,.1f);
    frame.pixelsPerUnit=height/(2*frame.halfHeight);
    const auto center=(current.low+current.high)*.5f;
    // Depth precision adapts to the current orientation. X/Y scale does not.
    // Pan is a screen-relative offset, independent of zoom, orientation and aspect.
    const float cx=center.x()-float(pan.x())*2*frame.halfHeight*aspect;
    const float cy=center.y()+float(pan.y())*2*frame.halfHeight;
    frame.projection.ortho(cx-frame.halfHeight*aspect,cx+frame.halfHeight*aspect,
        cy-frame.halfHeight,cy+frame.halfHeight,-current.high.z()-.05f,-current.low.z()+.05f);
    return frame;
}
QMatrix4x4 exportTileProjection(QSize output,QRect tile){
    QMatrix4x4 crop;
    const double w=output.width(),h=output.height(),tw=tile.width(),th=tile.height();
    crop(0,0)=float(w/tw);crop(1,1)=float(h/th);
    crop(0,3)=float((w-2.*tile.x()-tw)/tw);
    crop(1,3)=float((2.*tile.y()+th-h)/th);
    return crop;
}
int cameraMathTest(){
    auto fail=[](const char *reason){qCritical()<<"Camera regression:"<<reason;return 1;};
    const QVector3D lo(-1,-.34f,-.24f),hi(1,.49f,.24f),ref(0,0,0);
    const auto centre=(lo+hi)*.5f;
    for(const auto size:{QSize(1280,720),QSize(2560,1600),QSize(800,1200),QSize(3840,2160)}){
        const auto base=makeCameraFrame(lo,hi,ref,ref,size,1);
        for(const auto angles:{QVector3D(0,0,0),QVector3D(0,45,0),QVector3D(0,90,0),
                QVector3D(0,180,0),QVector3D(33,-67,15),QVector3D(89,20,0),QVector3D(-45,35,90)}){
            const auto c=makeCameraFrame(lo,hi,angles,ref,size,1);
            if(std::abs(c.halfHeight-base.halfHeight)>1e-6f||std::abs(c.pixelsPerUnit-base.pixelsPerUnit)>1e-4f)
                return fail("rotation changed camera scale");
            const auto point=c.model.map(centre);
            const auto ndc=c.projection.map(point);
            if(std::abs(ndc.x())>1e-5f||std::abs(ndc.y())>1e-5f)return fail("centre moved during orbit");
            const auto px=c.projection.map(point+QVector3D(.2f,0,0));
            const auto py=c.projection.map(point+QVector3D(0,.2f,0));
            const float sx=(px.x()-ndc.x())*size.width()*.5f,sy=(py.y()-ndc.y())*size.height()*.5f;
            if(std::abs(sx-sy)>.001f||std::abs(sx-c.pixelsPerUnit*.2f)>.001f)return fail("non-uniform pixel scaling");
            for(int i=0;i<8;++i){
                const auto v=c.projection.map(c.model.map(QVector3D(i&1?lo.x():hi.x(),i&2?lo.y():hi.y(),i&4?lo.z():hi.z())));
                if(v.z()<-1.00001f||v.z()>1.00001f)return fail("rotation caused depth clipping");
            }
            const auto positioned=makeCameraFrame(lo,hi,angles,ref,size,1,QPointF(.125,-.075));
            const auto shifted=positioned.projection.map(positioned.model.map(centre));
            if(std::abs(shifted.x()-.25f)>1e-5f||std::abs(shifted.y()-.15f)>1e-5f||
               std::abs(positioned.pixelsPerUnit-c.pixelsPerUnit)>1e-5f)return fail("pan changed scale or incorrect offset");
            const auto positionedZoom=makeCameraFrame(lo,hi,angles,ref,size,1.25f,QPointF(.125,-.075));
            const auto zoomShift=positionedZoom.projection.map(positionedZoom.model.map(centre));
            if(std::abs(zoomShift.x()-.25f)>1e-5f||std::abs(zoomShift.y()-.15f)>1e-5f)return fail("zoom moved pan anchor");
            const auto zoomed=makeCameraFrame(lo,hi,angles,ref,size,1.25f);
            if(std::abs(zoomed.pixelsPerUnit/base.pixelsPerUnit-1.25f)>1e-5f)return fail("explicit zoom scale");
        }
    }
    const QSize wide(1280,720);
    const QVector3D side(0,90,0);
    const auto fixed=makeCameraFrame(lo,hi,side,ref,wide,1);
    const auto refitted=makeCameraFrame(lo,hi,side,side,wide,1);
    if(refitted.pixelsPerUnit<=fixed.pixelsPerUnit*1.05f)return fail("explicit fit did not reframe skinny side");
    // Verify adjacent tiles use the same global pixel grid, including
    // overscan past the right/bottom edge of a partially filled tile.
    const QSize output(7680,4320);
    for(const auto tile:{QRect(0,0,1024,1024),QRect(3072,2048,1024,1024),QRect(7168,4096,1024,1024)}){
        const auto crop=exportTileProjection(output,tile);
        auto ndc=[&](double x,double y){return QVector3D(float(2*x/output.width()-1),float(1-2*y/output.height()),.25f);};
        const auto a=crop.map(ndc(tile.x(),tile.y())),b=crop.map(ndc(tile.x()+tile.width(),tile.y()+tile.height()));
        const auto middle=crop.map(ndc(tile.x()+tile.width()*.5,tile.y()+tile.height()*.5));
        if((a-QVector3D(-1,1,.25f)).length()>1e-5f||(b-QVector3D(1,-1,.25f)).length()>1e-5f||
           (middle-QVector3D(0,0,.25f)).length()>1e-5f)return fail("tiled export projection");
    }
    ReflectionSettings reflection;reflection.enabled=true;reflection.length=54;reflection.gap=8;
    const auto original=makeCameraFrame(lo,hi,ref,ref,wide,1);
    const auto mirrored=makeCameraFrame(lo,hi,ref,ref,wide,1,{},reflection);
    const auto mirrorTop=mirrored.reflectionModel.map(lo);
    const auto mirrorBottom=mirrored.reflectionModel.map(hi);
    const float height=hi.y()-lo.y();
    if(std::abs(mirrorTop.y()-(lo.y()-.08f*height))>1e-5f||
       std::abs(mirrorTop.y()-mirrorBottom.y()-.54f*height)>1e-5f||
       mirrored.halfHeight<original.halfHeight)return fail("reflection gap, length or composition");
    for(const auto pose:{QVector3D(10,-30,7),QVector3D(-5,40,20),QVector3D(0,90,0)}){
        const auto a=makeCameraFrame(lo,hi,pose,ref,wide,1,{},reflection);
        if(std::abs(a.pixelsPerUnit-mirrored.pixelsPerUnit)>1e-5f)return fail("reflection changed fixed orbit scale");
        const auto b=makeCameraFrame(lo,hi,pose,pose,wide,1,{},reflection);
        for(int i=0;i<8;++i){
            QVector3D corner(i&1?lo.x():hi.x(),i&2?lo.y():hi.y(),i&4?lo.z():hi.z());
            for(auto m:{b.model,b.reflectionModel}){
                const auto v=b.projection.map(m.map(corner));
                if(std::abs(v.x())>1.00001f||std::abs(v.y())>1.00001f||std::abs(v.z())>1.00001f)
                    return fail("fit reflection clipped corner");
            }
        }
    }
    qInfo()<<"Camera math passed: orbit scale, aspect, pivot, depth, zoom, pan, reflection composition and explicit fit";
    return 0;
}

