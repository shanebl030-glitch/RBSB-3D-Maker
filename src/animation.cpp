#include "animation.h"
#include <QDebug>
#include <QStringList>

QStringList animationMotionNames(){
    return {"None (still artwork)","Rotate horizontally (Y)","Rotate vertically (X)","Swing horizontally (Y)","Swing vertically (X)",
        "Spin clockwise / counterclockwise (Z)","Rock side to side (Z)","3-axis tumble","Slide left","Slide right","Slide up","Slide down",
        "Zoom in","Zoom out","Pulse","Bounce","Orbit","Spiral","Perspective title crawl","Fly in and settle","Fly out","Rock and zoom"};
}
bool animationUsesAngles(MotionMode mode){
    return int(mode)>=int(MotionMode::RotateY)&&int(mode)<=int(MotionMode::Tumble);
}
bool validAnimation(const AnimationSettings &a){
    return int(a.mode)>=0&&int(a.mode)<int(MotionMode::Count)&&a.durationMs>=250&&a.durationMs<=60000&&
        a.fps>=1&&a.fps<=60&&a.startAngle>=-720&&a.startAngle<=720&&a.endAngle>=-720&&a.endAngle<=720&&
        a.previewSpeed>=25&&a.previewSpeed<=200&&a.strength>=25&&a.strength<=200&&int(a.easing)>=0&&int(a.easing)<=3;
}
const QVector<AnimationPreset> &animationPresets(){
    using M=MotionMode;using E=MotionEasing;
    static const QVector<AnimationPreset> presets=[]{
        QVector<AnimationPreset> p;
        auto add=[&](QString name,QString description,M m,int ms,bool loop=true,int start=0,int end=360,int strength=100,E easing=E::Linear){
            p.push_back({name,description,{m,ms,30,start,end,loop,100,strength,easing}});
        };
        add("Classic turntable","One complete horizontal revolution",M::RotateY,4000);
        add("Reverse turntable","Horizontal rotation in the opposite direction",M::RotateY,4000,true,360,0);
        add("Vertical roll","A complete vertical revolution",M::RotateX,4000);
        add("Double flip","Two vertical revolutions",M::RotateX,5000,true,0,720);
        add("Clockwise spin","Rotate in the face of the artwork",M::RotateZ,4000,true,0,-360);
        add("Counterclockwise spin","Rotate in the opposite direction",M::RotateZ,4000,true,0,360);
        add("Horizontal showcase","Smooth side-to-side inspection",M::SwingY,5000,true,-45,45);
        add("Vertical showcase","Smooth upward and downward tilt",M::SwingX,5000,true,-30,30);
        add("Gentle rocking","A small alternating roll",M::SwingZ,3500,true,-12,12);
        add("3D tumble","Combined horizontal, vertical and face rotation",M::Tumble,6000);
        add("Slide left to right","Travel across the canvas",M::SlideRight,4000,false);
        add("Slide right to left","Travel across the canvas in reverse",M::SlideLeft,4000,false);
        add("Rising title","Travel from below the canvas to above",M::SlideUp,5000,false);
        add("Falling title","Travel from above to below",M::SlideDown,5000,false);
        add("Cinematic zoom in","Grow toward the viewer and settle",M::ZoomIn,3000,false,0,360,100,E::EaseOut);
        add("Cinematic zoom out","Shrink away from the viewer",M::ZoomOut,3000,false,0,360,100,E::EaseIn);
        add("Breathing logo","A repeating gentle enlargement",M::Pulse,3000);
        add("Power pulse","A more dramatic repeating enlargement",M::Pulse,2000,true,0,360,180);
        add("Bouncing logo","A repeating soft vertical bounce",M::Bounce,3000);
        add("Orbital showcase","Circle the centre with a small tilt",M::Orbit,5000);
        add("Spiral entrance","Spin and grow into view",M::Spiral,4000,false,0,360,100,E::EaseOut);
        add("Perspective title crawl","Original receding text crawl — ideal for multiline opening titles",M::PerspectiveCrawl,12000,false);
        add("Fly in and settle","Arrive from the left with a gentle turn",M::FlyIn,3000,false,0,360,100,E::EaseOut);
        add("Fly out","Turn and depart to the right",M::FlyOut,3000,false,0,360,100,E::EaseIn);
        add("Rock and zoom","Repeating tilt with a breathing zoom",M::RockZoom,4500);
        return p;
    }();
    return presets;
}
AnimationSample animationSample(const AnimationSettings &a,int frame){
    AnimationSample s;
    if(a.mode==MotionMode::None||!validAnimation(a))return s;
    s.active=true;
    const double phase=double(std::clamp(frame,0,animationIntervals(a)))/animationIntervals(a);
    double t=phase;
    switch(a.easing){
    case MotionEasing::Smooth:t=t*t*(3-2*t);break;
    case MotionEasing::EaseIn:t=t*t;break;
    case MotionEasing::EaseOut:t=1-(1-t)*(1-t);break;
    default:break;
    }
    constexpr double pi=3.14159265358979323846;
    const double wave=std::sin(2*pi*t),pulse=(1-std::cos(2*pi*t))*.5;
    const float k=a.strength/100.f;
    const bool swing=a.mode==MotionMode::SwingX||a.mode==MotionMode::SwingY||a.mode==MotionMode::SwingZ;
    const float v=float(a.startAngle+(a.endAngle-a.startAngle)*(swing?pulse:t));
    switch(a.mode){
    case MotionMode::RotateY:case MotionMode::SwingY:s.angles={0,v,0};break;
    case MotionMode::RotateX:case MotionMode::SwingX:s.angles={v,0,0};break;
    case MotionMode::RotateZ:case MotionMode::SwingZ:s.angles={0,0,v};break;
    case MotionMode::Tumble:s.angles={v,v*2,v};break;
    case MotionMode::SlideLeft:s.x=float(2.2*k*(1-2*t));break;
    case MotionMode::SlideRight:s.x=float(2.2*k*(2*t-1));break;
    case MotionMode::SlideUp:s.y=float(2.2*k*(2*t-1));break;
    case MotionMode::SlideDown:s.y=float(2.2*k*(1-2*t));break;
    case MotionMode::ZoomIn:s.scale=float(1-(.9*std::min(k,1.f))*(1-t));break;
    case MotionMode::ZoomOut:s.scale=float(1-(.9*std::min(k,1.f))*t);break;
    case MotionMode::Pulse:s.scale=float(1+.24*k*pulse);break;
    case MotionMode::Bounce:s.y=float(.40*k*std::abs(std::sin(3*pi*t)));break;
    case MotionMode::Orbit:s.x=float(.32*k*wave);s.y=float(.21*k*pulse);s.angles={float(12*k*wave),float(24*k*wave),0};break;
    case MotionMode::Spiral:s.scale=float(.10+.9*t);s.angles={0,float(35*k*(1-t)),float(-360*k*(1-t))};break;
    case MotionMode::PerspectiveCrawl:
        // A generic original opening-title movement. The title rises
        // through a receding projective plane; use face-on reference
        // framing so a previous orbit does not turn the crawl sideways.
        s.absolutePose=true;s.angles={-52,0,0};
        s.scale=float(1.55-1.22*t);s.y=float((-1.65+2.95*t)*k);
        s.perspective=.32f;break;
    case MotionMode::FlyIn:s.x=float(-2.2*k*(1-t));s.scale=float(.50+.50*t);s.angles={0,float(-65*k*(1-t)),float(-10*k*(1-t))};break;
    case MotionMode::FlyOut:s.x=float(2.2*k*t);s.scale=float(1-.50*t);s.angles={0,float(65*k*t),float(10*k*t)};break;
    case MotionMode::RockZoom:s.angles={float(12*k*wave),0,float(10*k*wave)};s.scale=float(1+.18*k*pulse);break;
    default:break;
    }
    return s;
}
QMatrix4x4 animationProjection(const AnimationSample &s){
    QMatrix4x4 projective,move;
    if(s.perspective!=0){
        // Foreshorten the upper part of a tilted title, preserving depth
        // order without a near-plane intersection in normally fitted art.
        projective(3,1)=s.perspective;projective(2,2)=.25f;
    }
    move.translate(s.x,s.y,0);move.scale(s.scale,s.scale,1);
    return move*projective;
}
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
    if(animationPresets().size()<24||animationMotionNames().size()!=int(MotionMode::Count))return fail("preset catalogue");
    for(const auto &preset:animationPresets()){
        const auto &s=preset.settings;
        if(!validAnimation(s)||animationExportFrames(s)!=animationIntervals(s)+(s.loop?0:1))return fail("preset validation");
        for(int i=0;i<=animationIntervals(s);i+=std::max(1,animationIntervals(s)/5)){
            const auto f=animationSample(s,i);const auto m=animationProjection(f);
            if(!f.active||f.scale<=0||!std::isfinite(f.x)||!std::isfinite(f.y)||!std::isfinite(f.perspective))return fail("finite sampled motion");
            bool invertible=false;m.inverted(&invertible);if(!invertible)return fail("invertible clip transform");
        }
    }
    AnimationSettings crawl{MotionMode::PerspectiveCrawl,12000,30,0,360,false,100};
    const auto begin=animationSample(crawl,0),middle=animationSample(crawl,180),finish=animationSample(crawl,360);
    if(!begin.absolutePose||begin.perspective<=0||!(begin.y<middle.y&&middle.y<finish.y)||!(begin.scale>middle.scale&&middle.scale>finish.scale))
        return fail("rising receding perspective crawl");
    AnimationSettings slide{MotionMode::SlideRight,1000,30,0,360,false,100};
    if(animationSample(slide,0).x>=0||animationSample(slide,30).x<=0||std::abs(animationSample(slide,15).x)>1e-6)
        return fail("slide endpoints");
    slide.easing=MotionEasing::EaseIn;if(animationSample(slide,15).x>=0)return fail("easing");
    slide.previewSpeed=200;if(animationExportFrames(slide)!=31)return fail("preview speed affected export");
    slide.strength=201;if(validAnimation(slide))return fail("invalid strength");
    qInfo()<<"Animation QA passed: deterministic rotation/swing, independent axes and offsets, elapsed clock, loop/end, playback rate and frame bounds.";
    return 0;
}
