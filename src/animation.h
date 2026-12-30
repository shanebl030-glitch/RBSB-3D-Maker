#pragma once
#include <QVector3D>
#include <QMatrix4x4>
#include <QString>
#include <QStringList>
#include <QVector>
#include <algorithm>
#include <cmath>

// Append-only motion IDs: projects with the original five modes retain
// their exact motion and timing. Playback state never becomes a project edit.
enum class MotionMode { None=0, RotateY, RotateX, SwingY, SwingX, RotateZ, SwingZ,
    Tumble, SlideLeft, SlideRight, SlideUp, SlideDown, ZoomIn, ZoomOut, Pulse,
    Bounce, Orbit, Spiral, PerspectiveCrawl, FlyIn, FlyOut, RockZoom, Count };
enum class MotionEasing { Linear=0, Smooth, EaseIn, EaseOut };
struct AnimationSettings {
    MotionMode mode=MotionMode::None;
    int durationMs=4000;
    int fps=30;
    int startAngle=0,endAngle=360;
    bool loop=true;
    int previewSpeed=100;
    int strength=100;
    MotionEasing easing=MotionEasing::Linear;
    bool advanced()const{return int(mode)>4||strength!=100||easing!=MotionEasing::Linear;}
    bool operator==(const AnimationSettings &o)const{
        return mode==o.mode&&durationMs==o.durationMs&&fps==o.fps&&
            startAngle==o.startAngle&&endAngle==o.endAngle&&loop==o.loop&&previewSpeed==o.previewSpeed&&
            strength==o.strength&&easing==o.easing;
    }
};
struct AnimationSample {
    QVector3D angles;
    float scale=1, x=0, y=0, perspective=0;
    bool active=false, absolutePose=false;
};
struct AnimationPreset {
    QString name,description;
    AnimationSettings settings;
};
QStringList animationMotionNames();
const QVector<AnimationPreset> &animationPresets();
bool animationUsesAngles(MotionMode mode);
bool validAnimation(const AnimationSettings &a);
inline int animationIntervals(const AnimationSettings &a){
    return std::max(1,int(std::lround(double(a.durationMs)*a.fps/1000.)));
}
inline int animationExportFrames(const AnimationSettings &a){
    // Loop clips exclude the duplicate endpoint; one-shots include the
    // final settled frame. The original preview speed never affects export.
    return animationIntervals(a)+(a.loop?0:1);
}
inline int animationFrameAt(const AnimationSettings &a,int origin,qint64 elapsedMs){
    const int n=animationIntervals(a);
    const double frames=std::max(0.,double(elapsedMs))*a.fps*a.previewSpeed/100000.;
    const double total=std::clamp(origin,0,n)+std::floor(frames+1e-8);
    return a.loop?int(std::fmod(total,n)):int(std::min(total,double(n)));
}
AnimationSample animationSample(const AnimationSettings &a,int frame);
inline QVector3D animationOffset(const AnimationSettings &a,int frame){return animationSample(a,frame).angles;}
QMatrix4x4 animationProjection(const AnimationSample &sample);
int animationTest();
