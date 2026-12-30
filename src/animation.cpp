#include "animation.h"
#include <QDebug>
int animationTest(){
    auto fail=[](const char *why){qCritical()<<"Animation math QA:"<<why;return 1;};
    AnimationSettings a;
    if(animationIntervals(a)!=120||!animationOffset(a,60).isNull())return fail("defaults");
    a.mode=MotionMode::RotateY;
    if(animationOffset(a,0)!=QVector3D()||animationOffset(a,30)!=QVector3D(0,90,0)||
       animationOffset(a,60)!=QVector3D(0,180,0)||animationOffset(a,120)!=QVector3D(0,360,0))
        return fail("full-turn samples");
    a.startAngle=135;a.endAngle=-225;a.mode=MotionMode::RotateX;
    if(animationOffset(a,60)!=QVector3D(-45,0,0)||animationOffset(a,-1)!=QVector3D(135,0,0)||
       animationOffset(a,200)!=QVector3D(-225,0,0))return fail("reverse motion and clamp");
    a.mode=MotionMode::SwingY;a.startAngle=-45;a.endAngle=65;
    if(animationOffset(a,0)!=QVector3D(0,-45,0)||animationOffset(a,60)!=QVector3D(0,65,0)||
       animationOffset(a,120)!=QVector3D(0,-45,0)||animationOffset(a,30)!=animationOffset(a,90))
        return fail("smooth swing cycle");
    a.mode=MotionMode::SwingX;
    if(animationOffset(a,60)!=QVector3D(65,0,0))return fail("vertical swing");
    if(animationFrameAt(a,0,1000)!=30||animationFrameAt(a,0,4000)!=0||
       animationFrameAt(a,110,1000)!=20||animationFrameAt(a,0,8000)!=0)return fail("elapsed loop");
    a.loop=false;
    if(animationFrameAt(a,110,1000)!=120||animationFrameAt(a,10,0)!=10)return fail("terminal/pause");
    a.previewSpeed=200;if(animationFrameAt(a,0,1000)!=60)return fail("preview speed");
    a.previewSpeed=25;if(animationFrameAt(a,0,2000)!=15)return fail("slow preview");
    a.durationMs=250;a.fps=1;if(animationIntervals(a)!=1)return fail("minimum interval");
    a.durationMs=60000;a.fps=60;if(animationIntervals(a)!=3600)return fail("maximum interval");
    qInfo()<<"Animation QA passed: deterministic rotation/swing, independent axes and offsets, elapsed clock, loop/end, playback rate and frame bounds.";
    return 0;
}
