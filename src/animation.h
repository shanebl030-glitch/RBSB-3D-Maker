#pragma once
#include <QVector3D>
#include <QMatrix4x4>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QColor>
#include <QJsonArray>
#include <algorithm>
#include <cmath>
#include <utility>

// Append-only motion IDs: projects with the original five modes retain
// their exact motion and timing. Playback state never becomes a project edit.
enum class MotionMode { None=0, RotateY, RotateX, SwingY, SwingX, RotateZ, SwingZ,
    Tumble, SlideLeft, SlideRight, SlideUp, SlideDown, ZoomIn, ZoomOut, Pulse,
    Bounce, Orbit, Spiral, PerspectiveCrawl, FlyIn, FlyOut, RockZoom,
    ReverseCrawl, SideCrawl, DiagonalCrawl, ArcCrawl, Credits, TunnelCrawl, HorizonCrawl,
    Roll, Pendulum, Corkscrew, Gyroscope, Wave, Ripple, Float, Elastic, Shake, FlipReveal,
    Drop, Assemble, Scatter, Burst, SwingIn, SwingOut, Pop, Jump, Drift, Swoop,
    FadeIn, FadeOut, FadePulse, Typewriter, Erase, Cascade, Fold, Accordion,
    Shimmer, ColourCycle, Spotlight, CustomKeys, Timeline, Count };
constexpr int LegacyMotionCount=22;
enum class MotionScope { Artwork=0, Character, Word, Line };
struct MotionKey {
    int time=0,x=0,y=0,zoom=100,rx=0,ry=0,rz=0,opacity=100;
    bool operator==(const MotionKey &o) const {return time==o.time&&x==o.x&&y==o.y&&zoom==o.zoom&&rx==o.rx&&ry==o.ry&&rz==o.rz&&opacity==o.opacity;}
};
enum class MotionEasing { Linear=0, Smooth, EaseIn, EaseOut };
enum class TrackTarget { Artwork=0, Lettering, Support, Character, Word, Line, Camera, Light, Count };
enum class TrackEase { Linear=0, Smooth, EaseIn, EaseOut, Bounce, Elastic, Custom, Count };
struct TimelineKey {
    MotionKey pose;
    TrackEase easing=TrackEase::Linear;
    int curveA=25,curveB=75, intensity=100,perspective=0;
    QColor colour=Qt::white;
    bool operator==(const TimelineKey &o)const{return pose==o.pose&&easing==o.easing&&curveA==o.curveA&&curveB==o.curveB&&intensity==o.intensity&&perspective==o.perspective&&colour==o.colour;}
};
struct TimelineTrack {
    TrackTarget target=TrackTarget::Artwork;
    int index=0;
    bool enabled=true;
    QVector<TimelineKey> keys;
    bool operator==(const TimelineTrack &o)const{return target==o.target&&index==o.index&&enabled==o.enabled&&keys==o.keys;}
};
struct TimelinePose {
    TrackTarget target=TrackTarget::Artwork;
    int index=0;
    QVector3D angles;
    float x=0,y=0,scale=1,opacity=1,intensity=1,perspective=0;
    QColor colour=Qt::white;
};
struct TimelineTargets {
    QStringList characters,words,lines;
    bool support=false;
    QVector<TrackTarget> allowed; // empty: all standard targets
};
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
    QVector<TimelineTrack> tracks;
    bool studio()const{return int(mode)>=LegacyMotionCount||scope!=MotionScope::Artwork||stagger!=40||cycles!=1||crawlTilt!=52||crawlPerspective!=32||reverse||alternate||!crawlFade||!keys.isEmpty();}
    bool advanced()const{return int(mode)>4||strength!=100||easing!=MotionEasing::Linear;}
    bool operator==(const AnimationSettings &o)const{
        return mode==o.mode&&durationMs==o.durationMs&&fps==o.fps&&
            startAngle==o.startAngle&&endAngle==o.endAngle&&loop==o.loop&&previewSpeed==o.previewSpeed&&
            strength==o.strength&&easing==o.easing&&scope==o.scope&&stagger==o.stagger&&cycles==o.cycles&&crawlTilt==o.crawlTilt&&crawlPerspective==o.crawlPerspective&&reverse==o.reverse&&alternate==o.alternate&&crawlFade==o.crawlFade&&keys==o.keys&&tracks==o.tracks;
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
    QVector<TimelinePose> timelinePoses;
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
bool validTimeline(const QVector<TimelineTrack> &tracks);
double trackEasing(TrackEase easing,double phase,int curveA=25,int curveB=75);
TimelinePose evaluateTrack(const TimelineTrack &track,double time);
TimelineKey timelineKeyAt(const TimelineTrack &track,int time);
const TimelinePose *findTimelinePose(const AnimationSample &sample,TrackTarget target,int index=0);
// The length really played, which is a whole number of frames.
inline double timelineLength(const AnimationSettings &a){return animationIntervals(a)*1000./a.fps;}
// The time, 0-1000, of an animation that started `ms` ago. After the end it is
// 1000, or within the next repeat.
double timelineTimeAt(const AnimationSettings &a,double ms);
// Adds a key with the values the track has at that time, or finds the one that
// is there. Returns its place, or -1 if the track is full.
int insertTimelineKey(TimelineTrack &track,int time);
// Keys keep their order and never share a time: limits for this key.
std::pair<int,int> timelineKeyRange(const TimelineTrack &track,int key);
// How well a ready-made motion can become keys. `result` always is a valid
// timeline with the same length, frame rate and repeat. A layer gets a track
// for the whole artwork, a scene one for the camera.
enum class TimelineConversion { Exact, Close, Impossible };
TimelineConversion timelineConversion(const AnimationSettings &a,bool scene,AnimationSettings &result);
QMatrix4x4 timelineTransform(const TimelinePose &pose,QVector3D pivot={});
QString timelineTrackName(TrackTarget target,int index=0,const TimelineTargets &names={});
QStringList trackEasingNames();
QJsonArray encodeTimelineTracks(const QVector<TimelineTrack> &tracks);
// The same content in memory, to compare. Much quicker with many keys.
QByteArray timelineTracksState(const QVector<TimelineTrack> &tracks);
bool decodeTimelineTracks(const QJsonValue &json,QVector<TimelineTrack> &tracks,QString &error);
QByteArray encodeTimelinePreset(const AnimationSettings &a);
bool decodeTimelinePreset(const QByteArray &bytes,AnimationSettings &a,QString &error);
AnimationSettings timelineFromAnimation(const AnimationSettings &a);
bool insertTimelineMotion(TimelineTrack &track,const AnimationSettings &preset,int begin,int end);
int timelineTest();
