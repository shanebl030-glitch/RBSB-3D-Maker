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
    Bounce, Orbit, Spiral, PerspectiveCrawl, FlyIn, FlyOut, RockZoom,
    ReverseCrawl, SideCrawl, DiagonalCrawl, ArcCrawl, Credits, TunnelCrawl, HorizonCrawl,
    Roll, Pendulum, Corkscrew, Gyroscope, Wave, Ripple, Float, Elastic, Shake, FlipReveal,
    Drop, Assemble, Scatter, Burst, SwingIn, SwingOut, Pop, Jump, Drift, Swoop,
    FadeIn, FadeOut, FadePulse, Typewriter, Erase, Cascade, Fold, Accordion,
    Shimmer, ColourCycle, Spotlight, CustomKeys, Count };
constexpr int LegacyMotionCount=22;
enum class MotionScope { Artwork=0, Character, Word, Line };
struct MotionKey {
    int time=0,x=0,y=0,zoom=100,rx=0,ry=0,rz=0,opacity=100;
    bool operator==(const MotionKey &o) const {return time==o.time&&x==o.x&&y==o.y&&zoom==o.zoom&&rx==o.rx&&ry==o.ry&&rz==o.rz&&opacity==o.opacity;}
};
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
    MotionScope scope=MotionScope::Artwork;
    int stagger=40,cycles=1,crawlTilt=52,crawlPerspective=32;
    bool reverse=false,alternate=false,crawlFade=true;
    QVector<MotionKey> keys;
    bool studio()const{return int(mode)>=LegacyMotionCount||scope!=MotionScope::Artwork||stagger!=40||cycles!=1||crawlTilt!=52||crawlPerspective!=32||reverse||alternate||!crawlFade||!keys.isEmpty();}
    bool advanced()const{return int(mode)>4||strength!=100||easing!=MotionEasing::Linear;}
    bool operator==(const AnimationSettings &o)const{
        return mode==o.mode&&durationMs==o.durationMs&&fps==o.fps&&
            startAngle==o.startAngle&&endAngle==o.endAngle&&loop==o.loop&&previewSpeed==o.previewSpeed&&
            strength==o.strength&&easing==o.easing&&scope==o.scope&&stagger==o.stagger&&cycles==o.cycles&&crawlTilt==o.crawlTilt&&crawlPerspective==o.crawlPerspective&&reverse==o.reverse&&alternate==o.alternate&&crawlFade==o.crawlFade&&keys==o.keys;
    }
};
struct AnimationSample {
    QVector3D angles;
    float scale=1, x=0, y=0, perspective=0;
    bool active=false, absolutePose=false;
    float opacity=1,lightSweep=0,hue=0;
    AnimationSettings local;
    int frame=0;
    bool grouped=false;
};
struct MotionDraw {
    int first=0,count=0;
    QMatrix4x4 transform;
    bool visible=true;
    float opacity=1;
};
struct AnimationPreset {
    QString name,description;
    AnimationSettings settings;
    QString category;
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
bool animationIsCrawl(MotionMode mode);
bool animationRequiresGroups(MotionMode mode);
MotionScope animationScope(const AnimationSettings &a);
AnimationSample groupAnimationSample(const AnimationSample &sample,int group,int groups);
QMatrix4x4 groupAnimationTransform(const AnimationSample &sample,QVector3D pivot,float relativeSize=1);
QMatrix4x4 animationProjection(const AnimationSample &sample);
int animationTest();
