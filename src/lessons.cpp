#include "lessons.h"
#include "learning_centre.h"
#include <QLabel>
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
    s.production.scenes.reserve(2);s.production.scenes.append(opening(plain,lesson.id=="first-production"));auto &first=s.production.scenes[0];
    if(lesson.id=="first-production"){
        if(step>2){first.layers.append(subtitle(plain,step>3?"Season one":"New text"));s.layer=1;}
        if(step>4)first.layers[1].transform.y=-38;
        if(step>5){auto second=newProductionScene(plain,"Scene 2");second.layers.append(layerOf(plain,"Text","THE END"));s.production.scenes.append(second);s.scene=1;s.layer=0;}
        if(step>6){first.transition=SceneTransition::Crossfade;first.transitionMs=500;s.scene=0;s.layer=0;}
    }else{
        s.panel=step>0;auto &a=first.layers[0].art.animation;
        if(step>1)a=twoKeys();
        if(step>2)s.key=0;
        if(step>3)a.tracks[0].keys[0].pose.ry=-80;
        if(step>4){insertTimelineKey(a.tracks[0],500);s.key=1;s.moment=1500;}
        if(step>5)a.tracks[0].keys[1].pose.zoom=130;
        if(step>6){a.tracks[0].keys[1].pose.time=600;s.moment=1800;}
        if(step>7)a.tracks[0].keys[1].easing=TrackEase::Smooth;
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
            const auto o=v.toObject();Lesson l{text(o,"id"),text(o,"title"),text(o,"area"),text(o,"summary"),text(o,"help"),o.value("minutes").toInt(),o.value("studio").toBool(),{}};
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
    if(lessons().size()!=3)return fail("lessons missing");
    const auto &rules=lessonRules();QStringList ids,usedRules;NativeProject plain;setProductionText(plain,"RBSB");
    for(const auto &l:lessons()){
        if(l.id.isEmpty()||ids.contains(l.id)||l.title.isEmpty()||l.area.isEmpty()||l.summary.isEmpty()||l.minutes<1||l.steps.isEmpty()||!topics.contains(l.help))return fail("lesson "+l.id);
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
        wrong("first-keyframes",8,"playedShort",[](auto&,auto &m){m.played=true;});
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
    LessonProgress::setOffered();if(!LessonProgress::offered())return fail("offer not remembered");
    if(!LessonProgress::automatic())return fail("lessons do not go on by themselves at first");
    for(const bool on:{false,true}){LessonProgress::setAutomatic(on);if(LessonProgress::automatic()!=on)return fail("going on by itself not remembered");}
    qInfo()<<"Lessons passed:"<<lessons().size()<<"lessons,"<<rules.size()<<"rules; starting points, wrong actions, hints and progress.";
    return 0;
}
