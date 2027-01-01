#include "animation.h"
#include <array>
#include <QJsonObject>
#include <QJsonDocument>
#include <QSet>
#include <QDebug>
#include <limits>
namespace {
bool inRange(int n,int lo,int hi){return n>=lo&&n<=hi;}
bool validKey(const TimelineKey &k){
    const auto &p=k.pose;
    return inRange(p.time,0,1000)&&inRange(p.x,-250,250)&&inRange(p.y,-250,250)&&inRange(p.zoom,5,300)&&
        inRange(p.rx,-720,720)&&inRange(p.ry,-720,720)&&inRange(p.rz,-720,720)&&inRange(p.opacity,0,100)&&
        inRange(int(k.easing),0,int(TrackEase::Count)-1)&&inRange(k.curveA,0,100)&&inRange(k.curveB,0,100)&&
        inRange(k.intensity,0,200)&&inRange(k.perspective,0,45)&&k.colour.isValid()&&k.colour.alpha()==255;
}
bool groupedTarget(TrackTarget t){return t==TrackTarget::Character||t==TrackTarget::Word||t==TrackTarget::Line;}
int maxTrackIndex(TrackTarget t){return groupedTarget(t)?1999:t==TrackTarget::Light?2:0;}
}
bool validTimeline(const QVector<TimelineTrack> &tracks){
    if(tracks.isEmpty()||tracks.size()>64)return false;
    QSet<int> identities;
    for(const auto &t:tracks){
        if(!inRange(int(t.target),0,int(TrackTarget::Count)-1)||!inRange(t.index,0,maxTrackIndex(t.target))||t.keys.isEmpty()||t.keys.size()>64)return false;
        const int id=int(t.target)*2000+t.index;if(identities.contains(id))return false;identities.insert(id);
        int prev=-1;for(const auto &k:t.keys){if(!validKey(k)||k.pose.time<=prev)return false;prev=k.pose.time;}
    }
    return true;
}
QStringList trackEasingNames(){return {"Linear","Smooth in/out","Ease in","Ease out","Bounce","Elastic","Custom curve"};}
double trackEasing(TrackEase e,double t,int a,int b){
    t=std::clamp(t,0.,1.);
    if(t==0||t==1)return t;
    switch(e){
    case TrackEase::Smooth:return t*t*(3-2*t);
    case TrackEase::EaseIn:return t*t;
    case TrackEase::EaseOut:return 1-(1-t)*(1-t);
    case TrackEase::Bounce:{
        constexpr double n=7.5625,d=2.75;
        if(t<1/d)return n*t*t;
        if(t<2/d){t-=1.5/d;return n*t*t+.75;}
        if(t<2.5/d){t-=2.25/d;return n*t*t+.9375;}
        t-=2.625/d;return n*t*t+.984375;
    }
    case TrackEase::Elastic:return std::pow(2.,-10*t)*std::sin((10*t-.75)*2.0943951023931953)+1;
    case TrackEase::Custom:{const double u=1-t;return 3*u*u*t*a/100.+3*u*t*t*b/100.+t*t*t;}
    default:return t;
    }
}
TimelinePose evaluateTrack(const TimelineTrack &track,double time){
    TimelinePose p;p.target=track.target;p.index=track.index;if(track.keys.isEmpty())return p;
    time=std::clamp(time,0.,1000.);
    int hi=0;while(hi<track.keys.size()&&track.keys[hi].pose.time<time)++hi;
    const int right=std::min(hi,int(track.keys.size())-1),left=std::max(0,hi-1);
    const auto &a=track.keys[left],&b=track.keys[right];
    const double t=left==right?0.:trackEasing(a.easing,(time-a.pose.time)/(b.pose.time-a.pose.time),a.curveA,a.curveB);
    auto mix=[&](int x,int y){return float(x+(y-x)*t);};
    p.x=std::clamp(mix(a.pose.x,b.pose.x)/100,-2.5f,2.5f);p.y=std::clamp(mix(a.pose.y,b.pose.y)/100,-2.5f,2.5f);
    p.scale=std::clamp(mix(a.pose.zoom,b.pose.zoom)/100,.05f,3.f);p.angles={mix(a.pose.rx,b.pose.rx),mix(a.pose.ry,b.pose.ry),mix(a.pose.rz,b.pose.rz)};
    p.opacity=std::clamp(mix(a.pose.opacity,b.pose.opacity)/100,0.f,1.f);p.intensity=std::clamp(mix(a.intensity,b.intensity)/100,0.f,2.f);
    p.perspective=std::clamp(mix(a.perspective,b.perspective)/100,0.f,.45f);
    p.colour=QColor(qBound(0,qRound(mix(a.colour.red(),b.colour.red())),255),qBound(0,qRound(mix(a.colour.green(),b.colour.green())),255),qBound(0,qRound(mix(a.colour.blue(),b.colour.blue())),255));
    return p;
}
TimelineKey timelineKeyAt(const TimelineTrack &track,int time){
    const auto p=evaluateTrack(track,time);TimelineKey k;
    k.pose={time,qRound(p.x*100),qRound(p.y*100),qRound(p.scale*100),
        qBound(-720,qRound(p.angles.x()),720),qBound(-720,qRound(p.angles.y()),720),qBound(-720,qRound(p.angles.z()),720),qRound(p.opacity*100)};
    k.intensity=qRound(p.intensity*100);k.perspective=qRound(p.perspective*100);k.colour=p.colour;return k;
}
const TimelinePose *findTimelinePose(const AnimationSample &s,TrackTarget target,int index){
    for(const auto &p:s.timelinePoses)if(p.target==target&&p.index==index)return &p;
    return nullptr;
}
QMatrix4x4 timelineTransform(const TimelinePose &p,QVector3D pivot){
    AnimationSample s;s.angles=p.angles;s.scale=p.scale;s.x=p.x;s.y=p.y;return groupAnimationTransform(s,pivot,1.f);
}
QString timelineTrackName(TrackTarget target,int index,const TimelineTargets &names){
    const auto group=[&](const QString &label,const QStringList &list){return QString("%1 %2%3").arg(label).arg(index+1).arg(index<list.size()?" · "+list[index]:QString());};
    switch(target){
    case TrackTarget::Artwork:return "Whole artwork";
    case TrackTarget::Lettering:return "All lettering";
    case TrackTarget::Support:return "Board / frame";
    case TrackTarget::Character:return group("Character",names.characters);
    case TrackTarget::Word:return group("Word",names.words);
    case TrackTarget::Line:return group("Line",names.lines);
    case TrackTarget::Camera:return "Camera";
    case TrackTarget::Light:return QString("Light %1").arg(index+1);
    default:return "Unknown track";
    }
}
// One list of numbers for the file and for the state, so they cannot differ.
static std::array<int,13> keyNumbers(const TimelineKey &k){
    const auto &p=k.pose;return {p.time,p.x,p.y,p.zoom,p.rx,p.ry,p.rz,p.opacity,int(k.easing),k.curveA,k.curveB,k.intensity,k.perspective};
}
QByteArray timelineTracksState(const QVector<TimelineTrack> &tracks){
    QByteArray result;const auto add=[&](qint64 n){result+=QByteArray::number(n);result+=',';};add(tracks.size());
    for(const auto &t:tracks){
        add(int(t.target));add(t.index);add(t.enabled);add(t.keys.size());
        for(const auto &k:t.keys){for(const int n:keyNumbers(k))add(n);add(k.colour.rgb()&0xffffff);}
    }return result;
}
QJsonArray encodeTimelineTracks(const QVector<TimelineTrack> &tracks){
    QJsonArray result;
    for(const auto &t:tracks){
        QJsonArray keys;for(const auto &k:t.keys){
            QJsonArray key;for(const int n:keyNumbers(k))key.append(n);key.append(k.colour.name());keys.append(key);
        }
        result.append(QJsonObject{{"target",int(t.target)},{"index",t.index},{"enabled",t.enabled},{"keys",keys}});
    }return result;
}
bool decodeTimelineTracks(const QJsonValue &json,QVector<TimelineTrack> &tracks,QString &error){
    auto fail=[&]{error="Invalid timeline track or keyframe data.";return false;};
    if(!json.isArray()||json.toArray().isEmpty()||json.toArray().size()>64)return fail();
    QVector<TimelineTrack> next;
    auto integer=[](const QJsonValue &v,int &n){if(!v.isDouble()||!std::isfinite(v.toDouble())||v.toDouble()!=std::floor(v.toDouble())||std::abs(v.toDouble())>100000)return false;n=v.toInt();return true;};
    for(const auto &v:json.toArray()){
        if(!v.isObject())return fail();const auto o=v.toObject();TimelineTrack t;int target=0;
        if(!integer(o.value("target"),target)||!integer(o.value("index"),t.index)||!o.value("enabled").isBool()||!o.value("keys").isArray())return fail();
        t.target=TrackTarget(target);t.enabled=o.value("enabled").toBool();const auto keys=o.value("keys").toArray();
        if(keys.isEmpty()||keys.size()>64)return fail();
        for(const auto &k:keys){
            if(!k.isArray()||k.toArray().size()!=14)return fail();
            const auto a=k.toArray();int n[13];for(int i=0;i<13;++i)if(!integer(a[i],n[i]))return fail();
            if(!a[13].isString())return fail();const auto colour=a[13].toString();
            if(colour.size()!=7||!colour.startsWith('#'))return fail();
            TimelineKey key;key.pose={n[0],n[1],n[2],n[3],n[4],n[5],n[6],n[7]};key.easing=TrackEase(n[8]);
            key.curveA=n[9];key.curveB=n[10];key.intensity=n[11];key.perspective=n[12];key.colour=QColor(colour);t.keys.append(key);
        }next.append(t);
    }
    if(!validTimeline(next))return fail();tracks=next;error.clear();return true;
}
QByteArray encodeTimelinePreset(const AnimationSettings &a){
    if(a.mode!=MotionMode::Timeline||!validAnimation(a))return {};
    return QJsonDocument(QJsonObject{{"format","rbsb-animation-timeline"},{"version",1},{"durationMs",a.durationMs},{"fps",a.fps},{"loop",a.loop},{"tracks",encodeTimelineTracks(a.tracks)}}).toJson(QJsonDocument::Compact);
}
bool decodeTimelinePreset(const QByteArray &bytes,AnimationSettings &a,QString &error){
    auto fail=[&]{error="Invalid or unsupported RBSB animation preset.";return false;};
    if(bytes.isEmpty()||bytes.size()>1024*1024)return fail();
    QJsonParseError parse;const auto doc=QJsonDocument::fromJson(bytes,&parse);
    if(parse.error!=QJsonParseError::NoError||!doc.isObject())return fail();const auto o=doc.object();
    if(o.value("format").toString()!="rbsb-animation-timeline"||o.value("version").toDouble()!=1||!o.value("loop").isBool())return fail();
    const auto d=o.value("durationMs").toDouble(-1),f=o.value("fps").toDouble(-1);
    if(!inRange(int(std::clamp(d,-1.,60001.)),250,60000)||d!=std::floor(d)||d>60000||f<1||f>60||f!=std::floor(f))return fail();
    AnimationSettings next;next.mode=MotionMode::Timeline;next.durationMs=int(d);next.fps=int(f);next.loop=o.value("loop").toBool();
    if(!decodeTimelineTracks(o.value("tracks"),next.tracks,error)||!validAnimation(next))return fail();
    a=next;error.clear();return true;
}
bool insertTimelineMotion(TimelineTrack &track,const AnimationSettings &preset,int begin,int end){
    if(begin<0||end>1000||end-begin<16||preset.mode==MotionMode::None||preset.mode==MotionMode::Timeline||preset.mode==MotionMode::CustomKeys||animationScope(preset)!=MotionScope::Artwork||
        animationIsCrawl(preset.mode)||preset.mode==MotionMode::Shimmer||preset.mode==MotionMode::ColourCycle||preset.mode==MotionMode::Spotlight||track.target==TrackTarget::Light)return false;
    auto next=track;next.keys.erase(std::remove_if(next.keys.begin(),next.keys.end(),[&](const auto &k){return k.pose.time>=begin&&k.pose.time<=end;}),next.keys.end());
    for(int i=0;i<=16;++i){
        auto s=animationSample(preset,qRound(animationIntervals(preset)*i/16.));TimelineKey key;
        key.pose={begin+qRound((end-begin)*i/16.),qBound(-250,qRound(s.x*100),250),qBound(-250,qRound(s.y*100),250),qBound(5,qRound(s.scale*100),300),
            qBound(-720,qRound(s.angles.x()),720),qBound(-720,qRound(s.angles.y()),720),qBound(-720,qRound(s.angles.z()),720),qBound(0,qRound(s.opacity*100),100)};
        next.keys.append(key);
    }
    std::sort(next.keys.begin(),next.keys.end(),[](const auto &a,const auto &b){return a.pose.time<b.pose.time;});
    if(!validTimeline({next}))return false;track=next;return true;
}
AnimationSettings timelineFromAnimation(const AnimationSettings &a){
    if(a.mode==MotionMode::Timeline)return a;
    AnimationSettings next;next.mode=MotionMode::Timeline;next.durationMs=a.durationMs;next.fps=a.fps;next.loop=a.loop;next.previewSpeed=a.previewSpeed;
    TimelineTrack t;
    if(a.mode==MotionMode::CustomKeys){
        for(const auto &k:a.keys){TimelineKey tk;tk.pose=k;tk.easing=TrackEase(a.easing);t.keys.append(tk);}
    }else if(a.mode!=MotionMode::None)insertTimelineMotion(t,a,0,1000);
    if(t.keys.isEmpty()){TimelineKey start,end;end.pose.time=1000;t.keys={start,end};}
    next.tracks={t};return next;
}
double timelineTimeAt(const AnimationSettings &a,double ms){
    const double length=timelineLength(a);ms=std::max(0.,ms);
    // A hair before the end of a repeat is its end: frame times are not exact.
    if(a.loop){ms=std::fmod(ms,length);if(length-ms<1e-6)ms=0;}
    return std::min(1000.,ms*1000./length);
}
int insertTimelineKey(TimelineTrack &track,int time){
    int i=0;while(i<track.keys.size()&&track.keys[i].pose.time<time)++i;
    if(i<track.keys.size()&&track.keys[i].pose.time==time)return i;
    if(track.keys.size()>=64)return -1;
    track.keys.insert(i,timelineKeyAt(track,time));return i;
}
std::pair<int,int> timelineKeyRange(const TimelineTrack &t,int key){
    return {key>0?t.keys[key-1].pose.time+1:0,key+1<t.keys.size()?t.keys[key+1].pose.time-1:1000};
}
TimelineConversion timelineConversion(const AnimationSettings &a,bool scene,AnimationSettings &result){
    result=timelineFromAnimation(a);if(a.mode==MotionMode::Timeline||a.mode==MotionMode::None)return TimelineConversion::Exact;
    auto &main=result.tracks[0];TimelineTrack test;
    const auto reset=[&]{TimelineKey first,last;last.pose.time=1000;main.keys={first,last};};
    if(scene)main.target=TrackTarget::Camera; // what such a motion moves
    if(animationScope(a)!=MotionScope::Artwork||(a.mode!=MotionMode::CustomKeys&&!insertTimelineMotion(test,a,0,1000))){reset();return TimelineConversion::Impossible;}
    if(!scene)for(auto &k:main.keys){k.pose.x=qRound(k.pose.x*.9);k.pose.y=qRound(k.pose.y*.9);} // layers move in these steps
    else if(std::any_of(main.keys.cbegin(),main.keys.cend(),[](const auto &k){return k.pose.opacity!=100;})){
        // A camera cannot fade; the whole scene can.
        TimelineTrack fade;for(auto &k:main.keys){TimelineKey f;f.pose.time=k.pose.time;f.pose.opacity=k.pose.opacity;f.easing=k.easing;k.pose.opacity=100;fade.keys.append(f);}
        result.tracks.append(fade);
    }
    double worst=0;
    for(int f=0;f<=animationIntervals(a);++f){
        const auto from=animationSample(a,f),to=animationSample(result,f);float opacity=1;
        if(scene){
            if(const auto *whole=findTimelinePose(to,TrackTarget::Artwork))opacity=whole->opacity;
            for(const float d:{from.x-to.x,from.y-to.y,from.scale-to.scale,from.perspective-to.perspective,(from.angles-to.angles).length()/57.3f})worst=std::max(worst,double(std::abs(d)));
        }else{
            const auto *pose=findTimelinePose(to,TrackTarget::Artwork);opacity=pose->opacity;
            const auto x=groupAnimationTransform(from,{},.9f),y=timelineTransform(*pose);for(int i=0;i<16;++i)worst=std::max(worst,double(std::abs(x.constData()[i]-y.constData()[i])));
        }
        worst=std::max(worst,double(std::abs(from.opacity-opacity)));
    }
    return worst<.002?TimelineConversion::Exact:TimelineConversion::Close;
}
int timelineTest(){
    auto fail=[](const char *why){qCritical()<<"Timeline QA:" <<why;return 1;};
    AnimationSettings a;a.mode=MotionMode::Timeline;a.loop=false;
    TimelineTrack t;t.target=TrackTarget::Character;t.index=2;TimelineKey k,r;r.pose={1000,50,0,200,0,90,0,0};t.keys={k,r};a.tracks={t};
    TimelineTrack cam;cam.target=TrackTarget::Camera;TimelineKey c,d;d.pose.time=1000;d.pose.zoom=150;d.perspective=30;cam.keys={c,d};a.tracks.append(cam);
    TimelineTrack light;light.target=TrackTarget::Light;light.index=1;d.pose.zoom=100;d.intensity=50;d.colour=QColor("#ff0000");light.keys={c,d};a.tracks.append(light);
    if(!validAnimation(a)||animationScope(a)!=MotionScope::Character)return fail("valid timeline");
    auto s=animationSample(a,animationIntervals(a)/2);auto part=findTimelinePose(s,TrackTarget::Character,2);auto l=findTimelinePose(s,TrackTarget::Light,1);
    if(!part||!l||part->scale!=1.5f||part->opacity!=.5f||part->angles.y()!=45||s.scale!=1.25f||std::abs(s.perspective-.15f)>.0001||l->intensity!=.75f||l->colour.green()!=128)return fail("independent interpolation");
    if(findTimelinePose(s,TrackTarget::Character,1))return fail("unassigned target");
    for(int i=0;i<int(TrackEase::Count);++i){auto e=TrackEase(i);if(trackEasing(e,0)!=0||trackEasing(e,1)!=1||!std::isfinite(trackEasing(e,.42)))return fail("curve endpoints");}
    auto bytes=encodeTimelinePreset(a);AnimationSettings restored;QString error;
    if(!decodeTimelinePreset(bytes,restored,error)||!(restored==a))return fail("portable preset");
    auto bad=a;bad.tracks.append(t);if(validAnimation(bad))return fail("duplicate track");
    bad=a;bad.tracks[0].keys[1].pose.time=0;if(validAnimation(bad))return fail("duplicate keyframe");
    auto motion=animationPresets().first().settings;TimelineTrack sequence;
    if(!insertTimelineMotion(sequence,motion,0,400)||!insertTimelineMotion(sequence,motion,600,1000)||sequence.keys.size()!=34)return fail("sequenced motion insertion");
    auto frozen=evaluateTrack(sequence,500);if(!std::isfinite(frozen.angles.y()))return fail("sequence gap");
    // Keys: adding, order and limits.
    TimelineTrack edit=t;if(insertTimelineKey(edit,0)!=0||edit.keys.size()!=2||insertTimelineKey(edit,500)!=1||edit.keys.size()!=3||!(edit.keys[1].pose==timelineKeyAt(t,500).pose))return fail("insert a key");
    if(timelineKeyRange(edit,0)!=std::pair(0,499)||timelineKeyRange(edit,1)!=std::pair(1,999)||timelineKeyRange(edit,2)!=std::pair(501,1000))return fail("key limits");
    TimelineTrack full;for(int i=0;i<64;++i){TimelineKey q;q.pose.time=i*10;full.keys.append(q);}
    if(insertTimelineKey(full,5)!=-1||full.keys.size()!=64||insertTimelineKey(full,630)!=63)return fail("full track");
    // The time within an animation: shorter, longer, repeated, other frame rate.
    AnimationSettings clip=a;clip.durationMs=2000;clip.fps=30;clip.loop=false;
    if(timelineTimeAt(clip,0)!=0||timelineTimeAt(clip,500)!=250||timelineTimeAt(clip,2000)!=1000||timelineTimeAt(clip,9000)!=1000)return fail("time in an animation");
    clip.loop=true;if(timelineTimeAt(clip,2000)!=0||timelineTimeAt(clip,4500)!=250)return fail("time in a repeat");
    clip.fps=7;clip.durationMs=1050;if(timelineLength(clip)!=1000||std::abs(timelineTimeAt(clip,1250)-250)>1e-6)return fail("length in whole frames");
    // Conversion says how close it is, and keeps length, rate and repeat.
    const auto convert=[&](AnimationSettings from,bool scene,TimelineConversion want){
        from.durationMs=1700;from.fps=23;AnimationSettings to;const auto got=timelineConversion(from,scene,to);
        return got==want&&validAnimation(to)&&to.mode==MotionMode::Timeline&&to.durationMs==1700&&to.fps==23&&to.loop==from.loop;
    };
    AnimationSettings keys;keys.mode=MotionMode::CustomKeys;{MotionKey q,w;w.time=1000;w.x=50;w.opacity=20;keys.keys={q,w};}
    AnimationSettings still;still.mode=MotionMode::RotateY;still.startAngle=still.endAngle=30;
    AnimationSettings turn=still;turn.endAngle=360;AnimationSettings letters;letters.mode=MotionMode::Typewriter;letters.scope=MotionScope::Character;
    AnimationSettings fade;fade.mode=MotionMode::FadeIn;AnimationSettings shine;shine.mode=MotionMode::Shimmer;AnimationSettings crawl;crawl.mode=MotionMode::PerspectiveCrawl;
    for(const bool scene:{false,true})if(!convert(still,scene,TimelineConversion::Exact)||!convert(turn,scene,TimelineConversion::Close)||!convert(shine,scene,TimelineConversion::Impossible)||!convert(crawl,scene,TimelineConversion::Impossible)||!convert(letters,scene,TimelineConversion::Impossible))return fail(scene?"conversion for a scene":"conversion for a layer");
    AnimationSettings faded;timelineConversion(fade,true,faded);if(faded.tracks.size()!=2||faded.tracks[1].target!=TrackTarget::Artwork||faded.tracks[1].keys.first().pose.opacity!=0)return fail("fading scene conversion");
    for(const auto &preset:animationPresets())for(const bool scene:{false,true}){
        AnimationSettings to;const auto kind=timelineConversion(preset.settings,scene,to);if(!validAnimation(to))return fail("preset conversion");
        // "Close" must mean close: compare what is drawn.
        if(kind!=TimelineConversion::Impossible&&!scene)for(int f=0;f<=animationIntervals(to);++f){
            const auto x=animationSample(preset.settings,f),y=animationSample(to,f);const auto *pose=findTimelinePose(y,TrackTarget::Artwork);
            if(!pose||std::abs(x.x*.9f-pose->x)>.35f||std::abs(x.y*.9f-pose->y)>.35f||std::abs(x.scale-pose->scale)>.25f)return fail(qPrintable("not close: "+preset.name));
        }
    }
    qInfo()<<"Timeline QA passed: independent target interpolation, curves, camera, light, motion insertion and portable presets.";
    return 0;
}
