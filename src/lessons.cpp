#include "lessons.h"
#include "learning_centre.h"
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include "practice.h"
#include <QDebug>
#include <QFile>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>
#include <algorithm>
#include <cmath>

bool LessonState::sameArt(const LessonState &o)const{return nativeProjectState(art)==nativeProjectState(o.art);}
void LessonMemory::watch(const LessonState &start,const LessonState &now){
    if(now.undos>start.undos)undone=true;
    if(undone&&now.redos>start.redos)redone=true;
    if(now.plays>start.plays)played=true;
    if(!now.playing)return;
    // From the beginning of the first scene, through to the end of the last.
    const int last=int(now.production.scenes.size())-1;const auto place=now.shownScene<=last?now.production.scenes.value(now.shownScene).durationMs:0;
    if(now.shownScene==0&&now.moment<place*.3)first=true;
    if(first&&now.shownScene==last&&now.moment>place*(last>0?.25:.75))second=true;
}

namespace {
using S=LessonState;using M=LessonMemory;
constexpr int Changed=5;
float front(const S &s){return s.art.angles.y();}
float apart(float a,float b){return std::abs(std::remainder(a-b,360.f));}
const ProductionScene &scene(const S &s){static const ProductionScene none;return s.scene<s.production.scenes.size()?s.production.scenes[s.scene]:none;}
// The layer that the step is about: the one selected when it began.
const ProductionLayer *subject(const S &start,const S &now){
    if(start.scene>=now.production.scenes.size()||start.production.scenes[start.scene].id!=now.production.scenes[start.scene].id)return nullptr;
    const auto &l=now.production.scenes[start.scene].layers;return start.layer>=0&&start.layer<l.size()&&l.size()==start.production.scenes[start.scene].layers.size()?&l[start.layer]:nullptr;
}
int layersIn(const S &s){int n=0;for(const auto &c:s.production.scenes)n+=int(c.layers.size());return n;}
bool plainText(const ProductionLayer &l){return l.art.geometry.design.mode==DesignMode::Text&&!l.art.text.trimmed().isEmpty();}
int furthest(const ObjectTransform &a,const ObjectTransform &b){return std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)});}
const QVector<TimelineKey> &keys(const S &s){
    static const QVector<TimelineKey> none;const auto *l=subject(s,s);
    return l&&l->art.animation.mode==MotionMode::Timeline&&!l->art.animation.tracks.isEmpty()?l->art.animation.tracks.first().keys:none;
}
bool sameKeys(const S &a,const S &b){return keys(a).size()==keys(b).size()&&!keys(a).isEmpty();}
bool changedPose(const TimelineKey &a,const TimelineKey &b){auto x=a.pose,y=b.pose;x.time=y.time=0;return !(x==y);}
// Any key for which `test` holds, between the first and the last, or at them.
bool anyKey(const S &a,const S &b,bool middle,const std::function<bool(const TimelineKey&,const TimelineKey&)> &test){
    if(!sameKeys(a,b))return false;
    for(int i=0;i<keys(a).size();++i)if((i>0&&i+1<keys(a).size())==middle&&test(keys(a)[i],keys(b)[i]))return true;
    return false;
}
int keyMoved(const S &a,const S &b,bool middle){int most=0;anyKey(a,b,middle,[&](const auto &x,const auto &y){most=std::max(most,std::abs(x.pose.time-y.pose.time));return false;});return most;}
double whereShown(const S &s){const auto *l=subject(s,s);return l&&l->art.animation.mode==MotionMode::Timeline?s.moment/l->art.animation.durationMs*1000:0;}
bool runs(const S &s,const std::function<bool(const TextStyleRun&)> &test,bool all){
    const auto &r=s.art.geometry.runs;return !r.empty()&&(all?std::all_of(r.begin(),r.end(),test):std::any_of(r.begin(),r.end(),test));
}
QString family(const S &s){return s.art.geometry.runs.empty()?QString():s.art.geometry.runs.front().family;}
int thickness(const S &s){const int all=qRound(s.art.geometry.depth*100);int most=all;for(const auto &r:s.art.geometry.runs)if(r.part.depth>0)most=std::abs(r.part.depth-all)>std::abs(most-all)?r.part.depth:most;return most;}
int edgeBy(const S &a,const S &b){return std::abs(qRound((a.art.geometry.bevelWidth-b.art.geometry.bevelWidth)*1000));}
bool partColour(const S &a,const S &b,int i){
    for(const auto &r:b.art.geometry.runs)if(r.part.colours[size_t(i)].isValid()&&!runs(a,[&](const auto &q){return q.part.colours[size_t(i)]==r.part.colours[size_t(i)];},false))return true;
    return false;
}
// The keyframes of the selected layer, or of the scene.
const QVector<TimelineTrack> &tracks(const S &s,bool ofScene){
    static const QVector<TimelineTrack> none;const AnimationSettings *a=nullptr;
    if(ofScene)a=&scene(s).environment.animation;else if(const auto *l=subject(s,s))a=&l->art.animation;
    return a&&a->mode==MotionMode::Timeline?a->tracks:none;
}
bool changedKey(const TimelineKey &a,const TimelineKey &b){return changedPose(a,b)||a.intensity!=b.intensity||a.perspective!=b.perspective||a.colour!=b.colour;}
// A key of a track for which `of` holds was changed, and no key or track added.
bool trackEdited(const S &a,const S &b,bool ofScene,const std::function<bool(const TimelineTrack&,int)> &of){
    const auto &x=tracks(a,ofScene),&y=tracks(b,ofScene);if(x.size()!=y.size())return false;
    for(int t=0;t<x.size();++t){
        if(x[t].target!=y[t].target||x[t].index!=y[t].index||x[t].keys.size()!=y[t].keys.size()||!of(y[t],t))continue;
        for(int k=0;k<x[t].keys.size();++k)if(changedKey(x[t].keys[k],y[t].keys[k]))return true;
    }
    return false;
}
int lights(const S &s){const auto &t=tracks(s,true);return int(std::count_if(t.cbegin(),t.cend(),[](const auto &x){return x.target==TrackTarget::Light;}));}
bool sameScenes(const S &a,const S &b){return a.production.scenes.size()==b.production.scenes.size();}
int cameraBy(const S &a,const S &b){const auto x=scene(a).environment.angles,y=scene(b).environment.angles;return qRound(std::max({apart(x.x(),y.x()),apart(x.y(),y.y()),apart(x.z(),y.z())}));}
int lastScene(const S &s){return int(s.production.scenes.size())-1;}
bool otherLayer(const S &a,const S &b){return b.scene!=a.scene||b.layer!=a.layer;}
}

const QMap<QString,LessonRule> &lessonRules(){
    static const QMap<QString,LessonRule> rules{
        {"always",[](const S&,const S&,const M&){return true;}},
        // Your first 3D text
        {"textTyped",[](const S &a,const S &b,const M&){const auto t=b.art.text.trimmed();return !t.isEmpty()&&t!=a.art.text.trimmed();}},
        {"textEmpty",[](const S&,const S &b,const M&){return b.art.text.trimmed().isEmpty();}},
        {"fontChanged",[](const S &a,const S &b,const M&){const auto was=family(a);return runs(b,[&](const auto &r){return r.family!=was;},true);}},
        {"fontPartly",[](const S &a,const S &b,const M&){const auto was=family(a);return runs(b,[&](const auto &r){return r.family!=was;},false)&&runs(b,[&](const auto &r){return r.family==was;},false);}},
        {"sizeChanged",[](const S &a,const S &b,const M&){if(a.art.geometry.runs.empty())return false;const auto f=a.art.geometry.runs.front();
            return runs(b,[&](const auto &r){return r.sizePercent!=f.sizePercent||r.bold!=f.bold||r.italic!=f.italic;},false);}},
        {"depthChanged",[](const S &a,const S &b,const M&){return std::abs(thickness(a)-thickness(b))>=Changed;}},
        {"depthLittle",[](const S &a,const S &b,const M&){const int by=std::abs(thickness(a)-thickness(b));return by>0&&by<Changed;}},
        {"edgeChanged",[](const S &a,const S &b,const M&){return a.art.geometry.profile!=b.art.geometry.profile||edgeBy(a,b)>=Changed;}},
        {"edgeLittle",[](const S &a,const S &b,const M&){return a.art.geometry.profile==b.art.geometry.profile&&edgeBy(a,b)>0&&edgeBy(a,b)<Changed;}},
        {"frontChanged",[](const S &a,const S &b,const M&){return a.art.look.front!=b.art.look.front||partColour(a,b,0);}},
        {"otherColour",[](const S &a,const S &b,const M&){const auto &x=a.art.look,&y=b.art.look;
            return x.sides!=y.sides||x.bevel!=y.bevel||x.back!=y.back||x.background!=y.background||x.gradientEnd!=y.gradientEnd||partColour(a,b,1)||partColour(a,b,2)||partColour(a,b,3);}},
        {"turned",[](const S &a,const S &b,const M&){return apart(a.art.angles.x(),b.art.angles.x())>=Changed||apart(front(a),front(b))>=Changed||apart(a.art.angles.z(),b.art.angles.z())>=Changed;}},
        {"movedOrZoomed",[](const S &a,const S &b,const M&){return a.art.pan!=b.art.pan||!qFuzzyCompare(a.art.zoom,b.art.zoom);}},
        {"undoRedo",[](const S &a,const S &b,const M &m){return m.undone&&m.redone&&a.sameArt(b);}},
        {"undoneOnly",[](const S &a,const S &b,const M &m){return m.undone&&!a.sameArt(b);}},
        {"changedInstead",[](const S &a,const S &b,const M &m){return !m.undone&&!a.sameArt(b);}},
        // Saving, Undo and recovery
        {"saved",[](const S &a,const S &b,const M&){return a.file!=S::File::Saved&&b.file==S::File::Saved;}},
        {"undoneNow",[](const S &a,const S &b,const M&){return b.undos>a.undos&&!a.sameArt(b);}},
        {"redoneNow",[](const S &a,const S &b,const M&){return b.redos>a.redos&&!a.sameArt(b);}},
        {"redoGone",[](const S &a,const S &b,const M&){return !b.redoable&&b.redos==a.redos;}},
        {"unsavedChange",[](const S &a,const S &b,const M&){return b.file==S::File::Unsaved&&!a.sameArt(b);}},
        {"savedChange",[](const S &a,const S &b,const M&){return b.file==S::File::Saved&&!a.sameArt(b);}},
        {"copyMade",[](const S &a,const S &b,const M&){return b.copies>a.copies;}},
        {"nothingUnsaved",[](const S&,const S &b,const M&){return b.file!=S::File::Unsaved;}},
        // Your first production
        {"playedStopped",[](const S&,const S &b,const M &m){return m.played&&!b.playing;}},
        {"stillPlaying",[](const S&,const S &b,const M &m){return m.played&&b.playing;}},
        {"playing",[](const S&,const S &b,const M&){return b.playing;}},
        {"textLayerAdded",[](const S &a,const S &b,const M&){
            if(a.scene>=b.production.scenes.size()||b.production.scenes.size()!=a.production.scenes.size())return false;
            const auto &was=a.production.scenes[a.scene].layers,&is=b.production.scenes[a.scene].layers;if(is.size()<=was.size())return false;
            // A copy of a layer, or of the designer's artwork, is no new text.
            int text=0,before=0;for(const auto &l:is)text+=plainText(l)&&l.name!="Designer artwork"&&!l.name.endsWith(" copy");for(const auto &l:was)before+=plainText(l);return text>before;}},
        {"otherLayerAdded",[](const S &a,const S &b,const M&){return b.production.scenes.size()==a.production.scenes.size()&&layersIn(b)>layersIn(a);}},
        {"sceneAdded",[](const S &a,const S &b,const M&){return b.production.scenes.size()>a.production.scenes.size();}},
        {"wordsChanged",[](const S &a,const S &b,const M&){const auto *was=subject(a,a),*is=subject(a,b);return was&&is&&!is->art.text.trimmed().isEmpty()&&is->art.text!=was->art.text;}},
        {"otherWords",[](const S &a,const S &b,const M&){const auto *is=subject(a,b);if(!is)return false;const auto &x=a.production.scenes[a.scene].layers,&y=b.production.scenes[a.scene].layers;
            for(int i=0;i<x.size();++i)if(i!=a.layer&&x[i].art.text!=y[i].art.text)return true;return false;}},
        {"otherLayer",[](const S &a,const S &b,const M&){return otherLayer(a,b);}},
        {"layerMoved",[](const S &a,const S &b,const M&){const auto *was=subject(a,a),*is=subject(a,b);return was&&is&&furthest(was->transform,is->transform)>=Changed;}},
        {"layerMovedLittle",[](const S &a,const S &b,const M&){const auto *was=subject(a,a),*is=subject(a,b);const int by=was&&is?furthest(was->transform,is->transform):0;return by>0&&by<Changed;}},
        {"layerSized",[](const S &a,const S &b,const M&){const auto *was=subject(a,a),*is=subject(a,b);if(!was||!is)return false;const auto &x=was->transform,&y=is->transform;
            return x.width!=y.width||x.height!=y.height||x.depth!=y.depth||x.rx!=y.rx||x.ry!=y.ry||x.rz!=y.rz;}},
        {"sceneFilled",[](const S &a,const S &b,const M&){if(b.production.scenes.size()<=a.production.scenes.size())return false;
            return std::all_of(b.production.scenes.cbegin(),b.production.scenes.cend(),[](const auto &s){return std::any_of(s.layers.cbegin(),s.layers.cend(),[](const auto &l){return l.visible;});});}},
        {"newSceneEmpty",[](const S &a,const S &b,const M&){return b.production.scenes.size()>a.production.scenes.size()&&scene(b).layers.isEmpty();}},
        {"layerInOldScene",[](const S &a,const S &b,const M&){return b.production.scenes.size()==a.production.scenes.size()&&layersIn(b)>layersIn(a);}},
        {"transitionChosen",[](const S &a,const S &b,const M&){for(int i=0;i<lastScene(b);++i){const auto &s=b.production.scenes[i];
            if(s.transition!=SceneTransition::Cut&&s.transitionMs>0&&(i>=a.production.scenes.size()||s.transition!=a.production.scenes[i].transition))return true;}return false;}},
        {"transitionOnLast",[](const S &a,const S &b,const M&){const int i=lastScene(b);return i>=0&&i<a.production.scenes.size()&&b.production.scenes[i].transition!=a.production.scenes[i].transition;}},
        {"lastScene",[](const S&,const S &b,const M&){return b.scene==lastScene(b);}},
        {"notAtStart",[](const S&,const S &b,const M&){return b.shownScene>0||b.moment>100;}},
        {"playedAcross",[](const S&,const S&,const M &m){return m.second;}},
        {"playedLate",[](const S&,const S &b,const M &m){return m.played&&!m.first&&b.shownScene>0;}},
        {"stoppedEarly",[](const S&,const S &b,const M &m){return m.played&&!m.second&&!b.playing;}},
        // Your first keyframes
        {"panelOpen",[](const S&,const S &b,const M&){return b.panel;}},
        {"panelClosed",[](const S&,const S &b,const M&){return !b.panel;}},
        {"keysStarted",[](const S&,const S &b,const M&){return keys(b).size()>=2;}},
        {"sceneKeys",[](const S &a,const S &b,const M&){return !(scene(a).environment.animation==scene(b).environment.animation);}},
        {"firstKeySelected",[](const S&,const S &b,const M&){return b.panel&&!b.ofScene&&b.track==0&&b.key==0&&!keys(b).isEmpty();}},
        {"wrongKey",[](const S&,const S &b,const M&){return b.key>0;}}, // no key at all is not a wrong one
        {"otherKey",[](const S&,const S &b,const M&){return b.key!=0;}},
        {"firstKeyTurned",[](const S &a,const S &b,const M&){if(!sameKeys(a,b))return false;const auto &x=keys(a).first().pose,&y=keys(b).first().pose;return std::max({std::abs(x.rx-y.rx),std::abs(x.ry-y.ry),std::abs(x.rz-y.rz)})>=Changed;}},
        {"lastKeyTurned",[](const S &a,const S &b,const M&){if(!sameKeys(a,b))return false;for(int i=1;i<keys(a).size();++i)if(changedPose(keys(a)[i],keys(b)[i]))return true;return false;}},
        {"firstKeyOther",[](const S &a,const S &b,const M&){return sameKeys(a,b)&&changedPose(keys(a).first(),keys(b).first());}},
        {"layerTurned",[](const S &a,const S &b,const M&){const auto *was=subject(a,a),*is=subject(a,b);return was&&is&&(was->transform.rx!=is->transform.rx||was->transform.ry!=is->transform.ry||was->transform.rz!=is->transform.rz);}},
        {"middleKeyAdded",[](const S &a,const S &b,const M&){const auto &k=keys(b);if(k.size()<=keys(a).size())return false;for(int i=1;i+1<k.size();++i)if(k[i].pose.time>=100&&k[i].pose.time<=900)return true;return false;}},
        {"nearKey",[](const S&,const S &b,const M&){const double t=whereShown(b);for(const auto &k:keys(b))if(std::abs(k.pose.time-t)<100)return true;return keys(b).isEmpty()||t>900;}},
        {"middleKeyChanged",[](const S &a,const S &b,const M&){return anyKey(a,b,true,changedPose);}},
        {"endKeyChanged",[](const S &a,const S &b,const M&){return anyKey(a,b,false,changedPose);}},
        {"notMiddle",[](const S&,const S &b,const M&){return b.key<1||b.key+1>=keys(b).size();}},
        {"middleKeyMoved",[](const S &a,const S &b,const M&){return keyMoved(a,b,true)>=20;}},
        {"middleKeyMovedLittle",[](const S &a,const S &b,const M&){const int by=keyMoved(a,b,true);return by>0&&by<20;}},
        {"endKeyMoved",[](const S &a,const S &b,const M&){return keyMoved(a,b,false)>0;}},
        {"easeChanged",[](const S &a,const S &b,const M&){if(!sameKeys(a,b))return false;for(int i=0;i+1<keys(a).size();++i)if(keys(a)[i].easing!=keys(b)[i].easing)return true;return false;}},
        {"easeOnLast",[](const S &a,const S &b,const M&){return sameKeys(a,b)&&keys(a).last().easing!=keys(b).last().easing;}},
        {"lastOrNoKey",[](const S&,const S &b,const M&){return b.key<0||b.key+1>=keys(b).size();}},
        {"playedThrough",[](const S&,const S&,const M &m){return m.second;}},
        {"playedShort",[](const S&,const S &b,const M &m){return m.played&&!m.second&&!b.playing;}},
        // Timing and transitions
        {"firstScene",[](const S&,const S &b,const M&){return b.scene==0;}},
        {"notFirstScene",[](const S&,const S &b,const M&){return b.scene!=0;}},
        {"firstLengthChanged",[](const S &a,const S &b,const M&){return sameScenes(a,b)&&std::abs(a.production.scenes[0].durationMs-b.production.scenes[0].durationMs)>=100;}},
        {"lengthInstead",[](const S &a,const S &b,const M&){return sameScenes(a,b)&&a.production.scenes[0].durationMs!=b.production.scenes[0].durationMs;}},
        {"otherLengthChanged",[](const S &a,const S &b,const M&){if(!sameScenes(a,b))return false;for(int i=1;i<a.production.scenes.size();++i)if(a.production.scenes[i].durationMs!=b.production.scenes[i].durationMs)return true;return false;}},
        {"overlapChanged",[](const S &a,const S &b,const M&){const auto &x=a.production.scenes[0],&y=b.production.scenes[0];return y.transition!=SceneTransition::Cut&&y.transitionMs>0&&std::abs(x.transitionMs-y.transitionMs)>=100;}},
        {"noTransition",[](const S&,const S &b,const M&){return b.production.scenes[0].transition==SceneTransition::Cut;}},
        {"inTransition",[](const S&,const S &b,const M&){return b.blending;}},
        {"pastTransition",[](const S&,const S &b,const M&){return !b.blending&&b.shownScene>0;}},
        {"beforeTransition",[](const S&,const S &b,const M&){return !b.blending&&b.shownScene==0&&b.moment>100;}},
        // Smoother movement
        {"sceneChosen",[](const S&,const S &b,const M&){return b.ofScene;}},
        {"trackAdded",[](const S &a,const S &b,const M&){return tracks(b,false).size()>tracks(a,false).size();}},
        {"trackChanged",[](const S &a,const S &b,const M&){return trackEdited(a,b,false,[](const auto&,int t){return t>0;});}},
        {"firstTrackChanged",[](const S &a,const S &b,const M&){return trackEdited(a,b,false,[](const auto&,int t){return t==0;});}},
        {"layerMovedAll",[](const S &a,const S &b,const M&){const auto *was=subject(a,a),*is=subject(a,b);return was&&is&&furthest(was->transform,is->transform)>0;}},
        {"newKeyLost",[](const S&,const S &b,const M&){return b.track==0||b.key!=0;}},
        // Camera and lights
        {"cameraTurned",[](const S &a,const S &b,const M&){return cameraBy(a,b)>=Changed;}},
        {"cameraTurnedLittle",[](const S &a,const S &b,const M&){return cameraBy(a,b)>0&&cameraBy(a,b)<Changed;}},
        {"effectChanged",[](const S &a,const S &b,const M&){const auto &x=scene(a).environment.lighting,&y=scene(b).environment.lighting;
            return x.shadows.enabled!=y.shadows.enabled||x.reflection.enabled!=y.reflection.enabled||x.occlusion.enabled!=y.occlusion.enabled;}},
        {"sceneChosenNow",[](const S&,const S &b,const M&){return b.panel&&b.ofScene;}},
        {"layerChosen",[](const S&,const S &b,const M&){return !b.ofScene;}},
        {"cameraKeysStarted",[](const S&,const S &b,const M&){return !tracks(b,true).isEmpty()&&tracks(b,true).first().keys.size()>=2;}},
        {"firstSceneKey",[](const S&,const S &b,const M&){return b.panel&&b.ofScene&&b.track==0&&b.key==0&&!tracks(b,true).isEmpty();}},
        {"noKey",[](const S&,const S &b,const M&){return b.key<0;}},
        {"cameraMoved",[](const S &a,const S &b,const M&){return trackEdited(a,b,true,[](const auto &t,int){return t.target==TrackTarget::Camera;});}},
        {"lightAdded",[](const S &a,const S &b,const M&){return lights(b)>lights(a);}},
        {"otherTrackAdded",[](const S &a,const S &b,const M&){return tracks(b,true).size()>tracks(a,true).size()&&lights(b)==lights(a);}},
        {"lightChanged",[](const S &a,const S &b,const M&){return trackEdited(a,b,true,[](const auto &t,int){return t.target==TrackTarget::Light;});}},
        // Export a video
        {"fpsChanged",[](const S &a,const S &b,const M&){return a.production.fps!=b.production.fps;}},
        {"productionChanged",[](const S &a,const S &b,const M&){return productionState(a.production)!=productionState(b.production);}},
        {"timelineSeen",[](const S &a,const S &b,const M&){return b.timelines>a.timelines;}},
        {"sceneTimelineSeen",[](const S &a,const S &b,const M&){return b.sceneTimelines>a.sceneTimelines;}},
        {"exported",[](const S &a,const S &b,const M&){return b.exports>a.exports;}},
        {"exportStopped",[](const S &a,const S &b,const M&){return b.stopped>a.stopped;}},
    };
    return rules;
}

namespace {
QString otherFont(const QString &used){
    const auto all=QFontDatabase::families();
    for(const char *name:{"DejaVu Serif","Liberation Serif","Noto Serif","Ubuntu","Liberation Sans","DejaVu Sans Mono"})if(name!=used&&all.contains(name))return name;
    for(const auto &name:all)if(name!=used&&QFontDatabase::isSmoothlyScalable(name))return name;
    return used;
}
ProductionLayer layerOf(const NativeProject &plain,const QString &name,const QString &words){
    ProductionLayer l;l.name=name;l.art=plain;l.art.geometry.design=DesignSettings{};l.art.animation=AnimationSettings{};setProductionText(l.art,words);return l;
}
ProductionLayer subtitle(const NativeProject &plain,const QString &words){ // as + Add > Text makes it
    auto l=layerOf(plain,"Text",words);l.transform.y=-55;l.transform.width=l.transform.height=65;return l;
}
AnimationSettings twoKeys(){
    AnimationSettings a;timelineConversion(AnimationSettings{},false,a);a.durationMs=3000;a.fps=30;a.loop=false;return a;
}
TimelineTrack newTrack(TrackTarget target){TimelineTrack t;t.target=target;TimelineKey first,last;last.pose.time=1000;t.keys={first,last};return t;} // as + Track makes it
ProductionScene ending(const NativeProject &plain){auto s=newProductionScene(plain,"Ending");s.durationMs=3000;s.layers.append(layerOf(plain,"Text","THE END"));return s;}
ProductionScene opening(const NativeProject &plain,bool moving){
    auto s=newProductionScene(plain,"Opening");s.durationMs=3000;auto title=layerOf(plain,"Main title","MY SHOW");
    title.art.look.front=QColor("#ffb02e");title.art.look.sides=QColor("#8a5a10");title.art.look.bevel=QColor("#ffd27d");title.transform.y=12;
    if(moving){auto a=twoKeys();a.tracks[0].keys[0].pose.ry=-70;a.tracks[0].keys[0].easing=TrackEase::Smooth;title.art.animation=a;}
    s.layers.append(title);return s;
}
}
LessonState lessonStart(const Lesson &lesson,int step,const NativeProject &plain){
    LessonState s;s.art=plain;
    if(lesson.id=="first-text"){
        setProductionText(s.art,step>0?"HELLO":"RBSB");auto &g=s.art.geometry;
        if(step>1)for(auto &r:g.runs)r.family=otherFont(r.family);
        if(step>2)g.depth=.45f;
        if(step>3)g.bevelWidth=.06f;
        if(step>4)s.art.look.front=QColor("#ffb02e");
        if(step>5)s.art.angles={18,32,0};
        return s;
    }
    if(lesson.id=="saving"){
        setProductionText(s.art,"RBSB");const auto old=s.art;
        if(step==0)return s;
        setProductionText(s.art,"HELLO");s.earlier={old};s.undoable=true;s.file=step>1?LessonState::File::Saved:LessonState::File::Unsaved;
        if(step==3){s.art=old;s.file=LessonState::File::Unsaved;s.undone=s.redoable=true;s.undoable=false;}
        if(step>2)s.undos=1;
        if(step>3)s.redos=1;
        if(step>4){setProductionText(s.art,"HELLO AGAIN");s.file=step>7?LessonState::File::Saved:LessonState::File::Unsaved;}
        if(step>5)s.copies=1;
        return s;
    }
    s.production.scenes.reserve(2);s.production.scenes.append(opening(plain,lesson.id=="first-production"||lesson.id=="timing"||lesson.id=="export-video"));auto &first=s.production.scenes[0];
    if(lesson.id=="first-production"){
        if(step>2){first.layers.append(subtitle(plain,step>3?"Season one":"New text"));s.layer=1;}
        if(step>4)first.layers[1].transform.y=-38;
        if(step>5){auto second=newProductionScene(plain,"Scene 2");second.layers.append(layerOf(plain,"Text","THE END"));s.production.scenes.append(second);s.scene=1;s.layer=0;}
        if(step>6){first.transition=SceneTransition::Crossfade;first.transitionMs=500;s.scene=0;s.layer=0;}
    }else if(lesson.id=="timing"){
        s.production.scenes.append(ending(plain));if(step==0)s.scene=1;
        if(step>1)first.durationMs=2000;
        if(step>2){first.transition=SceneTransition::FadeThroughBlack;first.transitionMs=500;}
        if(step>3)first.transitionMs=1000;
        if(step==5){s.moment=1500;s.blending=true;s.shownScene=1;}
    }else if(lesson.id=="smoother"){
        s.panel=true;auto &a=first.layers[0].art.animation;a=twoKeys();a.tracks[0].keys[0].pose.ry=-80;
        if(step>1)s.key=0;
        if(step>2)a.tracks[0].keys[0].easing=TrackEase::EaseOut;
        if(step>3){a.tracks.append(newTrack(TrackTarget::Word));s.track=1;}
        if(step>4)a.tracks[1].keys[0].pose.y=60;
    }else if(lesson.id=="camera"){
        auto &e=first.environment;auto &a=e.animation;
        if(step>0)e.angles={e.angles.x(),25,e.angles.z()};
        if(step>1)e.lighting.reflection.enabled=!e.lighting.reflection.enabled;
        if(step>2)s.panel=s.ofScene=true;
        if(step>3){a=twoKeys();a.tracks[0].target=TrackTarget::Camera;}
        if(step>4)s.key=0;
        if(step>5)a.tracks[0].keys[0].pose.zoom=50;
        if(step>6){a.tracks.append(newTrack(TrackTarget::Light));s.track=1;}
        if(step>7)a.tracks[1].keys[0].intensity=0;
    }else if(lesson.id=="export-video"){
        auto second=ending(plain);second.durationMs=1500;first.durationMs=1500;first.layers[0].art.animation.durationMs=1500;
        first.transition=SceneTransition::Crossfade;first.transitionMs=500;s.production.scenes.append(second);
        if(step>0)s.production.fps=24;
        s.file=step>2?LessonState::File::Saved:step>0?LessonState::File::Unsaved:LessonState::File::None;
        if(step>4)s.exports=1;
    }else{
        s.panel=step>0;auto &a=first.layers[0].art.animation;
        if(step>1)a=twoKeys();
        if(step>2)s.key=0;
        if(step>3)a.tracks[0].keys[0].pose.ry=-80;
        if(step>4){insertTimelineKey(a.tracks[0],500);s.key=1;s.moment=1500;}
        if(step>5)a.tracks[0].keys[1].pose.zoom=130;
        if(step>6){a.tracks[0].keys[1].pose.time=600;s.moment=1800;}
        if(step>7)a.tracks[0].keys[1].easing=TrackEase::Smooth;
        if(step>9)s.timelines=1;
    }
    // Always the same scenes, but never the cached pictures of an earlier try.
    for(int i=0;i<s.production.scenes.size();++i){auto &c=s.production.scenes[i];c.id=QUuid::createUuidV5(QUuid(),QString("%1/%2").arg(lesson.id).arg(i));c.touch();}
    return s;
}

const QVector<Lesson> &lessons(){
    static const QVector<Lesson> all=[]{
        QVector<Lesson> result;QFile f(":/help/lessons.json");if(!f.open(QIODevice::ReadOnly))return result;
        const auto text=[](const QJsonObject &o,const char *name){return o.value(QLatin1String(name)).toString();};
        for(const auto &v:QJsonDocument::fromJson(f.readAll()).array()){
            const auto o=v.toObject();Lesson l{text(o,"id"),text(o,"title"),text(o,"area"),text(o,"summary"),text(o,"help"),o.value("minutes").toInt(),o.value("studio").toBool(),text(o,"own"),{}};
            for(const auto &w:o.value("steps").toArray()){
                const auto p=w.toObject();LessonStep s{text(p,"id"),text(p,"title"),text(p,"text"),text(p,"keys"),text(p,"why"),text(p,"waiting"),text(p,"done"),text(p,"rule"),text(p,"help"),{},{}};
                for(const auto &t:p.value("targets").toArray())s.targets+=t.toString();
                for(const auto &t:p.value("keyTargets").toArray())s.keyTargets+=t.toString();
                for(const auto &h:p.value("hints").toArray())s.hints.append({text(h.toObject(),"when"),text(h.toObject(),"text")});
                s.slow=p.value("slow").toBool();l.steps.append(s);
            }
            result.append(l);
        }
        return result;
    }();
    return all;
}
QStringList lessonAreas(){QStringList all;for(const auto &l:lessons())if(!all.contains(l.area))all+=l.area;return all;}
QVector<const Lesson*> findLessons(const QString &words,const QString &area){
    QVector<const Lesson*> found;const auto wanted=words.simplified().split(' ',Qt::SkipEmptyParts);
    for(const auto &l:lessons()){
        if(!area.isEmpty()&&l.area!=area)continue;
        auto text=l.title+' '+l.area+' '+l.summary;for(const auto &p:l.steps)text+=' '+p.title+' '+p.text;
        text.remove('*');
        if(std::all_of(wanted.cbegin(),wanted.cend(),[&](const auto &w){return text.contains(w,Qt::CaseInsensitive);}))found.append(&l);
    }
    return found;
}
const Lesson *findLesson(const QString &id){for(const auto &l:lessons())if(l.id==id)return &l;return nullptr;}

namespace {
QSettings store(){return QSettings(QSettings::IniFormat,QSettings::UserScope,"RBSB","RBSB 3D Maker");}
QString key(const QString &lesson,const char *name){return "learning/"+lesson+"/"+name;}
}
LessonProgress LessonProgress::of(const QString &lesson){
    LessonProgress p;const auto *l=findLesson(lesson);if(!l)return p;
    auto s=store();bool number=false;const int step=s.value(key(lesson,"step"),-1).toInt(&number);
    p.step=number&&step>=0&&step<l->steps.size()?step:-1;
    p.assisted=p.step>=0&&s.value(key(lesson,"assisted"),false).toBool();
    p.finished=s.value(key(lesson,"finished"),false).toBool();p.withHelp=p.finished&&s.value(key(lesson,"finishedWithHelp"),false).toBool();
    return p;
}
void LessonProgress::recordStep(const QString &lesson,int step,bool assisted){
    if(Practice::active()||!findLesson(lesson))return;
    auto s=store();s.setValue(key(lesson,"step"),step);s.setValue(key(lesson,"assisted"),assisted);
}
void LessonProgress::recordFinished(const QString &lesson,bool assisted){
    if(Practice::active()||!findLesson(lesson))return;
    // Once finished without help it stays so, however it is repeated.
    const auto before=of(lesson);auto s=store();s.setValue(key(lesson,"finished"),true);s.setValue(key(lesson,"finishedWithHelp"),assisted&&!(before.finished&&!before.withHelp));
    s.remove(key(lesson,"step"));s.remove(key(lesson,"assisted"));
}
bool LessonProgress::offered(){return store().value("learning/offered",false).toBool();}
void LessonProgress::setOffered(){store().setValue("learning/offered",true);}
bool LessonProgress::automatic(){return store().value("learning/automatic",true).toBool();}
void LessonProgress::setAutomatic(bool on){if(!Practice::active())store().setValue("learning/automatic",on);}

int lessonTest(){
    const auto fail=[](const QString &what){qCritical()<<"Lesson test failed:"<<what;return 1;};
    QTemporaryDir temp;qputenv("XDG_CONFIG_HOME",QFile::encodeName(temp.path()));QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,temp.path());
    QFile help(":/help/topics.json");if(!help.open(QIODevice::ReadOnly))return fail("help topics");
    QStringList topics;for(const auto &v:QJsonDocument::fromJson(help.readAll()).array())topics+=v.toObject().value("id").toString();
    if(lessons().size()!=8)return fail("lessons missing");
    const auto &rules=lessonRules();QStringList ids,usedRules;NativeProject plain;setProductionText(plain,"RBSB");
    for(const auto &l:lessons()){
        for(const auto &p:l.steps)for(const auto &t:{p.text,p.keys,p.why,l.own})if(QString(t).remove('*').contains("…."))return fail("four dots in "+l.id+"/"+p.id);
        if(l.id.isEmpty()||ids.contains(l.id)||l.title.isEmpty()||l.area.isEmpty()||l.summary.isEmpty()||l.studio==l.own.isEmpty()||l.minutes<1||l.steps.isEmpty()||!topics.contains(l.help))return fail("lesson "+l.id);
        ids+=l.id;
        for(int i=0;i<l.steps.size();++i){
            const auto &p=l.steps[i];const auto at=l.id+"/"+p.id;
            if(p.id.isEmpty()||p.title.isEmpty()||p.text.isEmpty()||p.keys.isEmpty()||p.why.isEmpty()||p.done.isEmpty()||p.targets.isEmpty())return fail("text of "+at);
            if(!topics.contains(p.help))return fail("help of "+at);
            if(!rules.contains(p.rule))return fail("rule of "+at);usedRules+=p.rule;
            for(const auto &h:p.hints){if(!rules.contains(h.when)||h.text.isEmpty())return fail("hint of "+at);usedRules+=h.when;}
            for(const auto &t:p.targets)if(t.contains('?')){if(!rules.contains(t.section('?',0,0)))return fail("target of "+at);usedRules+=t.section('?',0,0);}
            // The built-in example: the same every time, not done at the
            // beginning of a step, and done where the next one begins.
            const auto from=lessonStart(l,i,plain),again=lessonStart(l,i,plain),to=lessonStart(l,i+1,plain);
            if(!from.sameArt(again)||productionState(from.production)!=productionState(again.production))return fail("start of "+at+" differs");
            QString error;for(const auto *s:{&from,&to})if(l.studio&&!validProduction(s->production,error))return fail("example of "+at+": "+error);
            const auto done=rules.value(p.rule);const bool by=p.rule.startsWith("played")||p.rule=="undoRedo";
            if(p.rule!="always"&&done(from,from,{}))return fail(at+" is done before it begins");
            if(!by&&!done(from,to,{}))return fail(at+" is not done by its own example");
            if(by&&!done(from,to,{true,true,true,true,true}))return fail(at+" is not done by playing or undoing");
            for(const auto &h:p.hints)if(h.when!="nearKey"&&h.when!="lastScene"&&h.when!="notMiddle"&&h.when!="lastOrNoKey"&&rules.value(h.when)(from,from,{}))return fail("hint of "+at+" before anything happened: "+h.when);
        }
    }
    for(auto i=rules.cbegin();i!=rules.cend();++i)if(!usedRules.contains(i.key()))return fail("unused rule "+i.key());

    // A wrong action gives its hint and does not finish the step.
    const auto wrong=[&](const char *lesson,int step,const char *hint,const std::function<void(LessonState&,LessonMemory&)> &act){
        const auto &l=*findLesson(lesson);const auto from=lessonStart(l,step,plain);auto now=from;LessonMemory m;act(now,m);
        const auto &p=l.steps[step];if(rules.value(p.rule)(from,now,m)){qCritical()<<"finished by a wrong action:"<<lesson<<p.id<<hint;return false;}
        for(const auto &h:p.hints)if(rules.value(h.when)(from,now,m)){if(h.when==hint)return true;qCritical()<<"hint"<<h.when<<"instead of"<<hint<<"in"<<p.id;return false;}
        qCritical()<<"no hint:"<<p.id<<hint;return false;
    };
    const auto layers=[](LessonState &s)->QVector<ProductionLayer>&{return s.production.scenes[s.scene].layers;};
    using File=LessonState::File;
    const auto track=[](LessonState &s)->QVector<TimelineKey>&{return s.production.scenes[0].layers[0].art.animation.tracks[0].keys;};
    const bool good=
        wrong("first-text",0,"textEmpty",[](auto &s,auto&){setProductionText(s.art,"  ");})&&
        wrong("first-text",1,"fontPartly",[](auto &s,auto&){auto r=s.art.geometry.runs[0];r.start=2;r.length-=2;r.family="Other";s.art.geometry.runs[0].length=2;s.art.geometry.runs.push_back(r);})&&
        wrong("first-text",1,"sizeChanged",[](auto &s,auto&){s.art.geometry.runs[0].sizePercent=140;})&&
        wrong("first-text",2,"depthLittle",[](auto &s,auto&){s.art.geometry.depth+=.02f;})&&
        wrong("first-text",2,"edgeChanged",[](auto &s,auto&){s.art.geometry.bevelWidth+=.02f;})&&
        wrong("first-text",3,"edgeLittle",[](auto &s,auto&){s.art.geometry.bevelWidth+=.002f;})&&
        wrong("first-text",3,"depthChanged",[](auto &s,auto&){s.art.geometry.depth=.9f;})&&
        wrong("first-text",4,"otherColour",[](auto &s,auto&){s.art.look.sides=Qt::red;})&&
        wrong("first-text",5,"movedOrZoomed",[](auto &s,auto&){s.art.zoom=2;})&&
        wrong("first-text",6,"undoneOnly",[](auto &s,auto &m){s.art.angles={};m.undone=true;})&&
        wrong("first-text",6,"changedInstead",[](auto &s,auto&){s.art.angles={};})&&
        wrong("first-production",1,"stillPlaying",[](auto &s,auto &m){s.playing=m.played=true;})&&
        wrong("first-production",2,"otherLayerAdded",[&](auto &s,auto&){auto l=layers(s)[0];l.name+=" copy";layers(s).append(l);})&&
        wrong("first-production",2,"sceneAdded",[&](auto &s,auto&){s.production.scenes.append(newProductionScene(plain,"Scene 2"));})&&
        wrong("first-production",3,"otherWords",[&](auto &s,auto&){s.layer=0;setProductionText(layers(s)[0].art,"Oops");})&&
        wrong("first-production",3,"otherLayer",[&](auto &s,auto&){s.layer=0;})&&
        wrong("first-production",4,"layerMovedLittle",[&](auto &s,auto&){layers(s)[1].transform.y+=2;})&&
        wrong("first-production",4,"layerSized",[&](auto &s,auto&){layers(s)[1].transform.width=90;})&&
        wrong("first-production",4,"otherLayer",[&](auto &s,auto&){s.layer=0;layers(s)[0].transform.y=50;})&&
        wrong("first-production",5,"newSceneEmpty",[&](auto &s,auto&){s.production.scenes.append(newProductionScene(plain,"Scene 2"));s.scene=1;})&&
        wrong("first-production",5,"layerInOldScene",[&](auto &s,auto&){layers(s).append(subtitle(plain,"New text"));})&&
        wrong("first-production",6,"transitionOnLast",[](auto &s,auto&){s.production.scenes[1].transition=SceneTransition::Crossfade;s.production.scenes[1].transitionMs=500;})&&
        wrong("first-production",7,"playedLate",[](auto &s,auto &m){s.playing=m.played=true;s.shownScene=1;})&&
        wrong("first-production",7,"stoppedEarly",[](auto&,auto &m){m.played=m.first=true;})&&
        wrong("first-keyframes",1,"sceneKeys",[](auto &s,auto&){s.ofScene=true;s.production.scenes[0].environment.animation=twoKeys();})&&
        wrong("first-keyframes",1,"panelClosed",[](auto &s,auto&){s.panel=false;})&&
        wrong("first-keyframes",2,"wrongKey",[](auto &s,auto&){s.key=1;})&&
        wrong("first-keyframes",3,"lastKeyTurned",[&](auto &s,auto&){s.key=1;track(s)[1].pose.ry=50;})&&
        wrong("first-keyframes",3,"layerTurned",[&](auto &s,auto&){layers(s)[0].transform.ry=50;})&&
        wrong("first-keyframes",3,"firstKeyOther",[&](auto &s,auto&){track(s)[0].pose.zoom=50;})&&
        wrong("first-keyframes",4,"nearKey",[](auto&,auto&){})&&
        wrong("first-keyframes",5,"endKeyChanged",[&](auto &s,auto&){s.key=0;track(s)[0].pose.zoom=50;})&&
        wrong("first-keyframes",5,"layerSized",[&](auto &s,auto&){layers(s)[0].transform.width=50;})&&
        wrong("first-keyframes",5,"notMiddle",[](auto &s,auto&){s.key=0;})&&
        wrong("first-keyframes",6,"middleKeyMovedLittle",[&](auto &s,auto&){track(s)[1].pose.time+=10;})&&
        wrong("first-keyframes",6,"endKeyMoved",[&](auto &s,auto&){track(s)[2].pose.time=900;})&&
        wrong("first-keyframes",7,"easeOnLast",[&](auto &s,auto&){s.key=2;track(s)[2].easing=TrackEase::Smooth;})&&
        wrong("first-keyframes",7,"lastOrNoKey",[](auto &s,auto&){s.key=-1;})&&
        wrong("first-keyframes",9,"sceneTimelineSeen",[](auto &s,auto&){++s.sceneTimelines;})&&
        wrong("first-keyframes",8,"playedShort",[](auto&,auto &m){m.played=true;})&&
        wrong("saving",0,"textEmpty",[](auto &s,auto&){setProductionText(s.art," ");})&&
        wrong("saving",1,"changedInstead",[](auto &s,auto&){setProductionText(s.art,"MORE");})&&
        wrong("saving",2,"undoRedo",[](auto &s,auto &m){++s.undos;++s.redos;m.undone=m.redone=true;})&&
        wrong("saving",2,"changedInstead",[](auto &s,auto&){setProductionText(s.art,"MORE");s.file=File::Unsaved;})&&
        wrong("saving",3,"redoGone",[](auto &s,auto&){setProductionText(s.art,"MORE");s.redoable=false;})&&
        wrong("saving",4,"savedChange",[](auto &s,auto&){setProductionText(s.art,"MORE");s.file=File::Saved;})&&
        wrong("saving",5,"nothingUnsaved",[](auto &s,auto&){s.file=File::Saved;})&&
        wrong("saving",7,"changedInstead",[](auto &s,auto&){setProductionText(s.art,"MORE");})&&
        wrong("timing",1,"otherLengthChanged",[](auto &s,auto&){s.scene=1;s.production.scenes[1].durationMs=2000;})&&
        wrong("timing",1,"notFirstScene",[](auto &s,auto&){s.scene=1;})&&
        wrong("timing",2,"transitionOnLast",[](auto &s,auto&){s.scene=1;s.production.scenes[1].transition=SceneTransition::Crossfade;s.production.scenes[1].transitionMs=500;})&&
        wrong("timing",2,"notFirstScene",[](auto &s,auto&){s.scene=1;})&&
        wrong("timing",3,"noTransition",[](auto &s,auto&){s.production.scenes[0].transition=SceneTransition::Cut;s.production.scenes[0].transitionMs=1500;})&&
        wrong("timing",3,"lengthInstead",[](auto &s,auto&){s.production.scenes[0].durationMs=1000;})&&
        wrong("timing",3,"notFirstScene",[](auto &s,auto&){s.scene=1;s.production.scenes[1].transitionMs=900;})&&
        wrong("timing",4,"pastTransition",[](auto &s,auto&){s.shownScene=1;s.moment=1800;})&&
        wrong("timing",4,"beforeTransition",[](auto &s,auto&){s.moment=600;})&&
        wrong("timing",5,"playedLate",[](auto &s,auto &m){s.playing=m.played=true;s.shownScene=1;})&&
        wrong("timing",5,"stoppedEarly",[](auto &s,auto &m){s.shownScene=0;m.played=m.first=true;})&&
        wrong("smoother",0,"playedShort",[](auto&,auto &m){m.played=true;})&&
        wrong("smoother",1,"panelClosed",[](auto &s,auto&){s.panel=false;})&&
        wrong("smoother",1,"sceneChosen",[](auto &s,auto&){s.ofScene=true;s.key=0;})&&
        wrong("smoother",1,"wrongKey",[](auto &s,auto&){s.key=1;})&&
        wrong("smoother",2,"easeOnLast",[&](auto &s,auto&){s.key=1;track(s)[1].easing=TrackEase::EaseOut;})&&
        wrong("smoother",2,"lastOrNoKey",[](auto &s,auto&){s.key=1;})&&
        wrong("smoother",3,"sceneKeys",[](auto &s,auto&){s.ofScene=true;s.production.scenes[0].environment.animation=twoKeys();})&&
        wrong("smoother",3,"sceneChosen",[](auto &s,auto&){s.ofScene=true;})&&
        wrong("smoother",4,"firstTrackChanged",[&](auto &s,auto&){s.track=0;track(s)[0].pose.y=60;})&&
        wrong("smoother",4,"layerMovedAll",[&](auto &s,auto&){layers(s)[0].transform.y=60;})&&
        wrong("smoother",4,"newKeyLost",[](auto &s,auto&){s.key=1;})&&
        wrong("smoother",5,"playedShort",[](auto&,auto &m){m.played=true;})&&
        wrong("camera",0,"cameraTurnedLittle",[](auto &s,auto&){auto &a=s.production.scenes[0].environment.angles;a.setY(a.y()+2);})&&
        wrong("camera",0,"layerTurned",[&](auto &s,auto&){layers(s)[0].transform.ry=25;})&&
        wrong("camera",3,"keysStarted",[&](auto &s,auto&){s.ofScene=false;layers(s)[0].art.animation=twoKeys();})&&
        wrong("camera",3,"panelClosed",[](auto &s,auto&){s.panel=false;})&&
        wrong("camera",3,"layerChosen",[](auto &s,auto&){s.ofScene=false;})&&
        wrong("camera",4,"layerChosen",[](auto &s,auto&){s.ofScene=false;s.key=0;})&&
        wrong("camera",4,"wrongKey",[](auto &s,auto&){s.key=1;})&&
        wrong("camera",5,"layerSized",[&](auto &s,auto&){layers(s)[0].transform.width=50;})&&
        wrong("camera",5,"layerChosen",[](auto &s,auto&){s.ofScene=false;})&&
        wrong("camera",5,"noKey",[](auto &s,auto&){s.key=-1;})&&
        wrong("camera",6,"otherTrackAdded",[](auto &s,auto&){s.production.scenes[0].environment.animation.tracks.append(newTrack(TrackTarget::Artwork));})&&
        wrong("camera",6,"layerChosen",[](auto &s,auto&){s.ofScene=false;})&&
        wrong("camera",7,"cameraMoved",[](auto &s,auto&){s.track=0;s.production.scenes[0].environment.animation.tracks[0].keys[0].pose.zoom=70;})&&
        wrong("camera",7,"newKeyLost",[](auto &s,auto&){s.track=0;})&&
        wrong("camera",8,"playedShort",[](auto&,auto &m){m.played=true;})&&
        wrong("export-video",1,"playedLate",[](auto &s,auto &m){s.playing=m.played=true;s.shownScene=1;})&&
        wrong("export-video",1,"stoppedEarly",[](auto&,auto &m){m.played=m.first=true;})&&
        wrong("export-video",2,"productionChanged",[](auto &s,auto&){s.production.fps=60;})&&
        wrong("export-video",4,"exportStopped",[](auto &s,auto&){++s.stopped;});
    if(!good)return fail("wrong actions");
    // Undoing what finished a step takes that back: it is only the state.
    // Progress: kept, checked when read, and never written by the practice window.
    const QString id="first-text";const int count=int(findLesson(id)->steps.size());
    if(LessonProgress::of(id).step!=-1||LessonProgress::offered())return fail("progress before the first lesson");
    LessonProgress::recordStep(id,3,true);auto p=LessonProgress::of(id);if(p.step!=3||!p.assisted||p.finished)return fail("progress not kept");
    LessonProgress::recordFinished(id,true);p=LessonProgress::of(id);if(!p.finished||!p.withHelp||p.step!=-1)return fail("finished with help");
    LessonProgress::recordFinished(id,false);LessonProgress::recordFinished(id,true);if(LessonProgress::of(id).withHelp)return fail("finished without help forgotten");
    for(const auto &bad:{QVariant("x"),QVariant(-5),QVariant(count),QVariant(99)}){store().setValue("learning/"+id+"/step",bad);if(LessonProgress::of(id).step!=-1)return fail("damaged progress used");}
    // The Learning Centre shows it, also when it is opened for the first time
    // after a new start, and while it is open.
    {
        store().remove("learning/"+id);Practice::Session session;
        const auto state=[&](LearningCentre &c){return c.findChild<QLabel*>("lessonState-"+id)->text();};
        LearningCentre open(nullptr,&session,[]{});if(state(open).contains("✓"))return fail("a tick before the lesson");
        for(const bool help:{true,false}){
            LessonProgress::recordFinished(id,help);emit session.changed();LearningCentre later(nullptr,&session,[]{});
            const QString wanted=help?"✓ Completed with help":"✓ Completed";
            if(state(open)!=wanted||state(later)!=wanted||!later.findChild<QLabel*>("learningCount")->text().startsWith("1 of"))return fail("no tick in the Learning Centre: "+state(later));
        }
        LessonProgress::recordStep(id,2,false);LearningCentre again(nullptr,&session,[]{});if(!state(again).startsWith("✓ Completed"))return fail("the tick is lost when the lesson is repeated");
    }
    // Categories and search: every word must be found, in any order, and what is
    // hidden keeps its progress.
    {
        for(const auto &[words,wanted]:QVector<QPair<QString,QString>>{{"camera","camera"},{"  LIGHT   intensity ","camera"},{"mp4","export-video"},{"saved star","saving"},{"Bevel","first-text"},{"word track","smoother"}}){
            const auto found=findLessons(words);if(found.size()!=1||found[0]->id!=wanted)return fail(QString("search for %1: %2").arg(words).arg(found.size()));
        }
        if(findLessons("").size()!=lessons().size()||!findLessons("camera mp4").isEmpty()||!findLessons(".*").isEmpty()||!findLessons("camera","Export").isEmpty())return fail("search");
        if(lessonAreas()!=QStringList{"Start here","Production Studio","Export"}||findLessons("","Start here").size()!=2||findLessons("","Export").size()!=1)return fail("categories");
        Practice::Session session;LearningCentre c(nullptr,&session,[]{});auto *search=c.findChild<QLineEdit*>("learningSearch");auto *category=c.findChild<QComboBox*>("learningCategory");auto *none=c.findChild<QWidget*>("learningNone");
        const auto shown=[&]{QStringList all;for(const auto &l:lessons())if(!c.findChild<QWidget*>("lessonRow-"+l.id)->isHidden())all+=l.id;return all;};
        const auto headings=[&]{int n=0;for(int i=0;i<lessonAreas().size();++i)n+=!c.findChild<QWidget*>(QString("lessonArea-%1").arg(i))->isHidden();return n;};
        if(shown().size()!=lessons().size()||headings()!=3||!none->isHidden()||category->count()!=4)return fail("the whole list");
        search->setText("camera");if(shown()!=QStringList{"camera"}||headings()!=1)return fail("searching in the Learning Centre");
        category->setCurrentText("Export");if(!shown().isEmpty()||headings()||none->isHidden())return fail("nothing found");
        LessonProgress::recordFinished("camera",false);emit session.changed();if(!shown().isEmpty())return fail("progress shows what was hidden");
        c.findChild<QPushButton*>("learningShowAll")->click();if(shown().size()!=lessons().size()||category->currentIndex()||!none->isHidden())return fail("Show all lessons");
        if(!c.findChild<QLabel*>("lessonState-camera")->text().startsWith("✓")||!c.findChild<QLabel*>("lessonArea-1")->text().contains("1 of 5"))return fail("progress of a category");
        category->setCurrentText("Start here");if(shown()!=QStringList{"first-text","saving"})return fail("one category");
    }
    LessonProgress::setOffered();if(!LessonProgress::offered())return fail("offer not remembered");
    if(!LessonProgress::automatic())return fail("lessons do not go on by themselves at first");
    for(const bool on:{false,true}){LessonProgress::setAutomatic(on);if(LessonProgress::automatic()!=on)return fail("going on by itself not remembered");}
    qInfo()<<"Lessons passed:"<<lessons().size()<<"lessons,"<<rules.size()<<"rules; starting points, wrong actions, hints and progress.";
    return 0;
}
