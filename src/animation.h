#pragma once
#include <QVector3D>
#include <algorithm>
#include <cmath>

// Stored animation describes motion relative to the editable camera pose.
// Playback time and the current frame are transient, never project edits.
enum class MotionMode { None=0, RotateY, RotateX, SwingY, SwingX };
struct AnimationSettings {
    MotionMode mode=MotionMode::None;
    int durationMs=4000;
    int fps=30;
    int startAngle=0,endAngle=360;
    bool loop=true;
    int previewSpeed=100; // percentage, does not change rendered frame timing
    bool operator==(const AnimationSettings &o)const{
        return mode==o.mode&&durationMs==o.durationMs&&fps==o.fps&&
               startAngle==o.startAngle&&endAngle==o.endAngle&&loop==o.loop&&previewSpeed==o.previewSpeed;
    }
};
inline int animationIntervals(const AnimationSettings &a){
    return std::max(1,int(std::lround(double(a.durationMs)*a.fps/1000.)));
}
inline int animationFrameAt(const AnimationSettings &a,int origin,qint64 elapsedMs){
    // A monotonic elapsed clock, not timer tick count, avoids accumulated
    // drift on slow graphics devices. Loop playback excludes the duplicate end sample.
    const int n=animationIntervals(a);
    const double frames=std::max(0.,double(elapsedMs))*a.fps*a.previewSpeed/100000.;
    const double total=std::clamp(origin,0,n)+std::floor(frames+1e-8);
    return a.loop?int(std::fmod(total,n)):int(std::min(total,double(n)));
}
inline QVector3D animationOffset(const AnimationSettings &a,int frame){
    if(a.mode==MotionMode::None)return {};
    const int n=animationIntervals(a);
    const double phase=double(std::clamp(frame,0,n))/n;
    const bool swing=a.mode==MotionMode::SwingX||a.mode==MotionMode::SwingY;
    // One smooth round trip: start -> end at the midpoint -> start.
    const double t=swing?(1.-std::cos(phase*6.2831853071795864769))*.5:phase;
    const float v=float(a.startAngle+(a.endAngle-a.startAngle)*t);
    return a.mode==MotionMode::RotateX||a.mode==MotionMode::SwingX?QVector3D(v,0,0):QVector3D(0,v,0);
}
int animationTest();
