#include "production_recovery_checks.h"
#include "production_check_tools.h"
#include "timeline_canvas.h"

using namespace StudioChecks;

namespace {
// The controls of an open Studio, used as a person would.
struct Keys {
    QDialog *d;const QString file;
    QListWidget *scenes,*layers;QSlider *scrub;QPushButton *undo,*redo,*play;QToolButton *toggle;QComboBox *target;TrackCanvas *canvas;QLabel *preview;QCheckBox *loop=nullptr;QWidget *info;
    Keys(QDialog *studio,const QString &f):d(studio),file(f){
        scenes=d->findChild<QListWidget*>("productionScenes");layers=d->findChild<QListWidget*>("productionLayers");scrub=d->findChild<QSlider*>("productionScrub");
        undo=d->findChild<QPushButton*>("productionUndo");redo=d->findChild<QPushButton*>("productionRedo");play=d->findChild<QPushButton*>("productionPlay");
        toggle=d->findChild<QToolButton*>("keyframesToggle");target=d->findChild<QComboBox*>("keyframesTarget");canvas=static_cast<TrackCanvas*>(d->findChild<QWidget*>("keyframesCanvas"));
        preview=d->findChild<QLabel*>("productionPreview");info=d->findChild<QWidget*>("keyframesInfo");
        for(auto *b:d->findChildren<QCheckBox*>())if(b->text()=="Loop")loop=b;
    }
    bool open(const Production &p){
        QString error;if(!saveProduction(file,p,error))return check(false,"fixture: "+error);
        QVector<Step> s;if(dirty())s+=answer(QMessageBox::Discard);
        s+=StudioChecks::file(file);return answers([&]{press(d,"productionOpen");},s);
    }
    bool dirty()const{return d->windowTitle().endsWith("*");}
    // What is open now, read back from a real save.
    Production content(){
        Production q;QString error;if(!press(d,"productionSave")||!settled(d)||!loadProduction(file,q,error))check(false,"save and read back: "+error);return q;
    }
    AnimationSettings layerKeys(int scene=0,int layer=0){const auto q=content();return q.scenes.value(scene).layers.value(layer).art.animation;}
    void choose(bool scene){target->setCurrentIndex(scene);emit target->activated(scene);}
    template<class T> T *field(const char *n){return d->findChild<T*>(n);}
    int value(const char *n){return field<QSpinBox>(n)->value();}
    double time(){return field<QDoubleSpinBox>("keyTime")->value();}
    bool selected(){return !d->findChild<QWidget*>("sectionKeyframe")->parentWidget()->isHidden();}
    QString title(){return d->findChild<QToolButton*>("sectionKeyframe")->accessibleName();}
    void click(QPoint at){clickAt(canvas,at);QApplication::processEvents();}
    void down(int track,double at){mouse(canvas,QEvent::MouseButtonPress,canvas->keyAt(track,at),Qt::LeftButton,Qt::LeftButton);}
    void move(int track,double from,double to){for(int i=1;i<=8;++i)mouse(canvas,QEvent::MouseMove,canvas->keyAt(track,from+(to-from)*i/8),Qt::NoButton,Qt::LeftButton);}
    void up(int track,double at){mouse(canvas,QEvent::MouseButtonRelease,canvas->keyAt(track,at),Qt::LeftButton,Qt::NoButton);QApplication::processEvents();}
    void drag(int track,double from,double to){down(track,from);move(track,from,to);up(track,to);}
    // Counts the Undo steps, then returns to the key that was selected. The
    // fixtures that use this last 2 seconds.
    int steps(){
        const double was=selected()?time():-1;int n=0;while(undo->isEnabled()){undo->click();++n;}for(int i=0;i<n;++i)redo->click();
        if(was>=0&&was<=2)click(canvas->keyAt(0,was*500));
        return n;
    }
    QImage picture(){wait(450);return preview->pixmap().toImage();}
};
TimelineKey at(int time,int opacity=100){TimelineKey k;k.pose.time=time;k.pose.opacity=opacity;return k;}
TimelineTrack track(TrackTarget t,int index,QVector<TimelineKey> keys){TimelineTrack r;r.target=t;r.index=index;r.keys=keys;return r;}
AnimationSettings timeline(int ms,int fps,bool loop,QVector<TimelineTrack> tracks){AnimationSettings a;a.mode=MotionMode::Timeline;a.durationMs=ms;a.fps=fps;a.loop=loop;a.tracks=tracks;return a;}
Production production(int fps,QVector<int> lengths,int layers=2,int overlap=0){
    NativeProject art;setProductionText(art,"AB CD");auto p=newProduction(art);p.fps=fps;const auto layer=p.scenes[0].layers[0];p.scenes.clear();const char *names[]={"One","Two","Three","Four","Five","Six","Seven","Eight"};
    for(int i=0;i<lengths.size();++i){
        auto s=newProductionScene(art,names[i]);s.durationMs=lengths[i];if(overlap){s.transition=SceneTransition::Crossfade;s.transitionMs=overlap;}
        for(int k=0;k<layers;++k){auto l=layer;l.name=QString("%1 layer %2").arg(s.name).arg(k+1);s.layers+=l;}
        p.scenes+=s;
    }
    return p;
}
QString text(const AnimationSettings &a){QStringList s;for(const auto &t:a.tracks){QStringList k;for(const auto &x:t.keys)k+=QString::number(x.pose.time);s+=k.join(",");}return QString("%1 ms %2 fps [%3]").arg(a.durationMs).arg(a.fps).arg(s.join(" | "));}
}

// In two parts that can run at the same time: editing, and everything that
// happens while the production moves or changes.
static bool checkKeyframes(const ProductionRecoveryHooks &hooks,const QString &folder,bool moving){
    problem.clear();if(!QDir().mkpath(folder))return false;
    qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
    const auto path=[&](const QString &n){return QDir(folder).absoluteFilePath(n);};
    const auto done=[](const QString &what){if(problem.isEmpty())qInfo().noquote()<<"Studio keyframes passed:"<<what;return problem.isEmpty();};
    bool was=false;
    answers(hooks.openStudio,{[&](QDialog *d){
        copyTimer(d)->stop();Keys k(d,path(QString("keyframes-%1.rbsbshow").arg(QCoreApplication::applicationPid())));
        if(!check(k.toggle&&k.target&&k.canvas&&k.info&&k.preview&&k.loop,"controls of the panel"))return false;
        was=k.toggle->isChecked();k.toggle->setChecked(false);

        auto p=production(10,{2000,2000},2);AnimationSettings a;const auto info=[&]{return k.info->accessibleName();};
        const auto newTrack=[](TrackTarget t,int part){return Step([=](QDialog *q){auto *a=q->findChild<QComboBox*>("timelineTrackTarget"),*b=q->findChild<QComboBox*>("timelineTrackPart");if(!a||!b)return false;a->setCurrentIndex(a->findData(int(t)));b->setCurrentIndex(b->findData(part));q->accept();return true;});};
        const auto sized=[](double v){return Step([v](QDialog *q){auto *i=qobject_cast<QInputDialog*>(q);if(!i)return false;i->setDoubleValue(v);i->accept();return true;});};
        if(!moving){
        // Looking changes nothing, whatever the layer uses, and nothing is lost.
        QVector<AnimationSettings> kinds{AnimationSettings{}};
        for(const auto &x:animationPresets())if(x.name=="Classic turntable"||x.settings.mode==MotionMode::Typewriter)kinds+=x.settings;
        kinds+=timeline(1370,23,true,{track(TrackTarget::Word,1,{at(0),at(700)}),track(TrackTarget::Word,7,{at(3),at(999,40)}),track(TrackTarget::Character,40,{at(500)}),track(TrackTarget::Support,0,{at(0)}),track(TrackTarget::Camera,0,{at(0)})});
        for(const auto &a:kinds)for(const bool ofScene:{false,true}){
            if(ofScene&&a.mode==MotionMode::Typewriter)continue;
            auto q=p;(ofScene?q.scenes[0].environment:q.scenes[0].layers[0].art).animation=a;if(!k.open(q))return false;
            const auto before=productionState(q);k.toggle->setChecked(true);k.choose(ofScene);QApplication::processEvents();k.layers->setCurrentRow(1);k.layers->setCurrentRow(0);k.choose(ofScene);
            if(a.mode==MotionMode::Timeline){for(int i=0;i<a.tracks.size();++i)key(k.canvas,Qt::Key_Down);k.click(k.canvas->rulerAt(300));}
            d->grab();k.toggle->setChecked(false);k.toggle->setChecked(true);
            if(!check(!k.dirty()&&!k.undo->isEnabled()&&productionState(k.content())==before,QString("looking changed the production: motion %1").arg(int(a.mode))))return false;
        }
        k.choose(false);const auto named=[&](int i,const QString &part){auto q=p;q.scenes[0].layers[0].art.animation=kinds.last();const auto n=k.canvas->name(kinds.last().tracks[i]);return check(n.contains(part),"name of a track: "+n);};
        if(!named(0,"CD")||!named(1,"not in this text")||!named(2,"not in this text")||!named(3,"none here")||!named(4,"not used"))return false;
        if(!done("looking changes nothing, and tracks without their text are kept and marked"))return false;

        // Starting, adding, changing and deleting, with mouse and keyboard.
        if(!k.open(p))return false;
        if(!check(press(d,"keyframesStart"),"no start button"))return false;
        if(auto a=k.layerKeys();!check(a==timeline(2000,10,false,{track(TrackTarget::Artwork,0,{at(0),at(1000)})}),"new keyframes: "+text(a)))return false;
        k.click(k.canvas->rulerAt(300));if(!check(k.scrub->value()==6&&!k.selected(),"the ruler did not show its moment: "+QString::number(k.scrub->value())))return false;
        press(d,"keyframesAddKey");if(!check(k.selected()&&qFuzzyCompare(k.time(),.6)&&k.title().startsWith("Keyframe 2 of 3"),"add a key: "+k.title()+" at "+QString::number(k.time())))return false;
        press(d,"keyframesAddKey");if(!check(k.layerKeys().tracks[0].keys.size()==3&&k.steps()==2,"a second key at the same time"))return false;
        for(const auto &[name,v]:{QPair<const char*,int>("keyX",12),{"keyY",-8},{"keyScale",110},{"keyRotateX",5},{"keyRotateY",35},{"keyRotateZ",-6},{"keyOpacity",70}})k.field<QSpinBox>(name)->setValue(v);
        k.field<QComboBox>("keyEase")->setCurrentIndex(int(TrackEase::Custom));k.field<QSpinBox>("keyCurveA")->setValue(10);k.field<QSpinBox>("keyCurveB")->setValue(90);
        TimelineKey want;want.pose={300,12,-8,110,5,35,-6,70};want.easing=TrackEase::Custom;want.curveA=10;want.curveB=90;
        if(!check(k.layerKeys().tracks[0].keys[1]==want&&k.scrub->value()==6,"values of a key"))return false;
        int before=k.steps();k.drag(0,300,700);if(auto a=k.layerKeys();!check(a.tracks[0].keys[1].pose.time==700&&k.steps()==before+1&&k.scrub->value()==14&&qFuzzyCompare(k.time(),1.4),"drag a key: "+text(a)))return false;
        k.undo->click();if(!check(k.layerKeys().tracks[0].keys[1]==want&&k.redo->isEnabled(),"undo a drag"))return false;
        // A drag that is cancelled, or ends where it began, was never there.
        k.down(0,300);k.move(0,300,800);if(!check(qFuzzyCompare(k.time(),1.6)&&k.scrub->value()==16,"a drag is not shown"))return false;
        if(!answers([&]{key(k.canvas,Qt::Key_Escape);},{}))return false;k.up(0,800);
        if(!check(k.layerKeys().tracks[0].keys[1]==want&&k.redo->isEnabled()&&k.steps()==before&&k.scrub->value()==6&&qFuzzyCompare(k.time(),.6),"Escape during a drag"))return false;
        k.down(0,300);k.move(0,300,800);k.move(0,800,300);k.up(0,300);k.down(0,300);mouse(k.canvas,QEvent::MouseMove,k.canvas->keyAt(0,300)+QPoint(2,0),Qt::NoButton,Qt::LeftButton);k.up(0,300);
        if(!check(k.redo->isEnabled()&&k.steps()==before&&!k.dirty(),"a drag to the same place added a step"))return false;
        // Keys never cross, meet or leave the animation.
        k.drag(0,300,1000);if(!check(k.layerKeys().tracks[0].keys[1].pose.time==999,"a key was dragged onto the next: "+text(k.layerKeys())))return false;
        k.drag(0,999,0);if(!check(k.layerKeys().tracks[0].keys[1].pose.time==1,"a key was dragged onto the one before"))return false;
        k.undo->click();k.undo->click();k.drag(0,0,200);k.drag(0,1000,600);if(auto a=k.layerKeys();!check(a.tracks[0].keys[0].pose.time==200&&a.tracks[0].keys[2].pose.time==600,"move the first and last key: "+text(a)))return false;
        k.undo->click();k.undo->click();
        // Keyboard: select, step by one frame, add, delete. Nothing else reacts.
        key(k.canvas,Qt::Key_Home);key(k.canvas,Qt::Key_Right);if(!check(k.title().startsWith("Keyframe 2 of 3")&&k.scrub->value()==6,"select with the arrows: "+k.title()))return false;
        key(k.canvas,Qt::Key_Right,Qt::AltModifier);if(!check(k.layerKeys().tracks[0].keys[1].pose.time==350&&k.scrub->value()==7&&names(k.scenes)==QStringList({"One","Two"}),"Alt+Right: "+text(k.layerKeys())))return false;
        key(k.canvas,Qt::Key_Left,Qt::AltModifier);key(k.canvas,Qt::Key_Left,Qt::AltModifier);if(!check(k.layerKeys().tracks[0].keys[1].pose.time==250,"Alt+Left: "+text(k.layerKeys())))return false;
        key(k.canvas,Qt::Key_Delete);if(!check(k.layerKeys().tracks[0].keys.size()==2&&k.layers->count()==2&&k.scenes->count()==2,"Delete"))return false;
        k.click(k.canvas->rulerAt(500));key(k.canvas,Qt::Key_Insert);if(!check(k.layerKeys().tracks[0].keys.size()==3&&qFuzzyCompare(k.time(),1.),"Insert"))return false;
        // The same keys while typing belong to the field.
        auto *opacity=k.field<QSpinBox>("keyOpacity");before=k.steps();
        for(const auto &[code,mod]:{QPair<int,Qt::KeyboardModifiers>(Qt::Key_Delete,Qt::NoModifier),{Qt::Key_Left,Qt::AltModifier},{Qt::Key_Right,Qt::AltModifier},{Qt::Key_D,Qt::ControlModifier},{Qt::Key_Home,Qt::NoModifier}})key(opacity,code,mod);
        if(!check(k.layers->count()==2&&names(k.scenes)==QStringList({"One","Two"})&&k.layerKeys().tracks[0].keys.size()==3&&k.steps()==before,"a key typed in a field did something else"))return false;
        // And with the focus in the lists, they are for the lists.
        key(k.layers,Qt::Key_D,Qt::ControlModifier);if(!check(k.layers->count()==3&&k.layerKeys().tracks[0].keys.size()==3,"copy a layer"))return false;k.undo->click();k.layers->setCurrentRow(0);
        key(k.canvas,Qt::Key_Home);press(d,"keyframesDeleteKey");press(d,"keyframesDeleteKey");if(!check(k.layerKeys().tracks[0].keys.size()==1&&!k.field<QPushButton>("keyframesDeleteKey")->isEnabled(),"delete down to one key"))return false;
        key(k.canvas,Qt::Key_Delete);if(!check(k.layerKeys().tracks[0].keys.size()==1,"the last key was deleted"))return false;
        if(!done("add, change, drag, keyboard, delete and limits"))return false;

        // Tracks and the menu, and the same keys entered in the Timeline window.
        const auto exported=[&](const QString &name,QVector<QImage> &frames){
            QDir(path(name)).removeRecursively();
            if(!answers([&]{press(d,"exportProduction");},{[](QDialog *e){
                    auto *format=e->findChild<QComboBox*>("animationExportFormat"),*size=e->findChild<QComboBox*>("animationExportResolution");if(!format||!size)return false;
                    for(int i=0;i<format->count();++i)if(format->itemText(i).contains("PNG"))format->setCurrentIndex(i);
                    size->setCurrentIndex(size->count()-1);e->findChild<QSpinBox*>("animationExportWidth")->setValue(320);e->findChild<QSpinBox*>("animationExportHeight")->setValue(180);
                    auto *ok=e->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);if(!ok->isEnabled())return false;ok->click();return true;},
                file(QDir(folder).absolutePath()),[name](QDialog *q){auto *i=qobject_cast<QInputDialog*>(q);if(!i)return false;i->setTextValue(name);i->accept();return true;},answer(QMessageBox::Ok)}))return false;
            QDir made(path(name));for(const auto &f:made.entryList({"*.png"},QDir::Files,QDir::Name))frames+=QImage(made.filePath(f));
            made.removeRecursively();return check(!frames.isEmpty()&&!frames.contains(QImage()),"no exported frames");
        };
        auto both=p;for(auto &s:both.scenes){s.transition=SceneTransition::Crossfade;s.transitionMs=500;}
        Production results[2];QImage pictures[2];
        for(const bool ofScene:{false,true}){
            const auto second=ofScene?TrackTarget::Light:TrackTarget::Word;const int part=1;
            if(!k.open(both))return false;k.choose(ofScene);press(d,"keyframesStart");
            if(!answers([&]{press(d,"keyframesAddTrack");},{newTrack(second,part)}))return false;
            k.click(k.canvas->rulerAt(600));press(d,"keyframesAddKey");k.field<QSpinBox>("keyRotateY")->setValue(45);if(!ofScene)k.field<QSpinBox>("keyOpacity")->setValue(30);else{k.field<QSpinBox>("keyIntensity")->setValue(180);if(!answers([&]{press(d,"keyColour");},{[](QDialog *q){auto *c=qobject_cast<QColorDialog*>(q);if(!c)return false;c->setCurrentColor(QColor("#ff2200"));c->accept();return true;}}))return false;}
            k.field<QComboBox>("keyEase")->setCurrentIndex(int(TrackEase::Smooth));k.click(k.canvas->keyAt(0,1000));k.field<QSpinBox>("keyScale")->setValue(140);if(ofScene)k.field<QSpinBox>("keyPerspective")->setValue(20);
            k.scrub->setValue(13);results[0]=k.content();pictures[0]=k.picture();
            if(!k.open(both))return false;
            // The window makes a track for the whole scene; the panel one for the camera.
            auto seed=both;if(ofScene){seed.scenes[0].environment.animation=timeline(2000,10,false,{track(TrackTarget::Camera,0,{at(0),at(1000)})});if(!k.open(seed))return false;}
            if(!answers([&]{press(d,ofScene?"sceneTimeline":"layerTimeline");},{[&](QDialog *q){
                const auto set=[&](const char *label,int v){for(auto *f:q->findChildren<QFormLayout*>())for(int i=0;i<f->rowCount();++i){auto *l=f->itemAt(i,QFormLayout::LabelRole);auto *w=f->itemAt(i,QFormLayout::FieldRole);if(l&&w&&qobject_cast<QLabel*>(l->widget())&&qobject_cast<QLabel*>(l->widget())->text()==label)if(auto *s=qobject_cast<QSpinBox*>(w->widget())){s->setValue(v);return;}}check(false,QString("no field ")+label);};
                for(auto *s:q->findChildren<QDoubleSpinBox*>())s->setValue(2);
                for(auto *s:q->findChildren<QSpinBox*>())if(s->objectName().isEmpty()&&s->maximum()==60&&s->minimum()==1)s->setValue(10);
                for(auto *b:q->findChildren<QCheckBox*>())if(b->text()=="Loop")b->setChecked(false);
                auto *c=static_cast<TrackCanvas*>(q->findChild<QWidget*>("timelineCanvas"));
                clickAt(c,c->keyAt(0,1000));set("Scale / zoom",140);if(ofScene)set("Perspective",20);
                if(!answers([&]{press(q,"timelineAddTrack");},{newTrack(second,part)}))return false;
                clickAt(c,c->rulerAt(600));press(q,"timelineAddKey");q->findChild<QSpinBox*>("timelineKeyTime")->setValue(600);set(ofScene?"Azimuth offset":"Rotate Y",45);
                if(ofScene){set("Intensity",180);for(auto *b:q->findChildren<QPushButton*>())if(b->text().startsWith('#'))if(!answers([&]{b->click();},{[](QDialog *x){auto *v=qobject_cast<QColorDialog*>(x);if(!v)return false;v->setCurrentColor(QColor("#ff2200"));v->accept();return true;}}))return false;}
                else q->findChild<QSpinBox*>("timelineKeyOpacity")->setValue(30);
                for(auto *b:q->findChildren<QComboBox*>())b->setCurrentIndex(int(TrackEase::Smooth));
                return press(q,"timelineApply");
            }}))return false;
            k.scrub->setValue(13);results[1]=k.content();pictures[1]=k.picture();
            if(!check(productionState(results[0])==productionState(results[1]),QString("the panel and the Timeline window differ: %1 / %2").arg(text(ofScene?results[0].scenes[0].environment.animation:results[0].scenes[0].layers[0].art.animation),text(ofScene?results[1].scenes[0].environment.animation:results[1].scenes[0].layers[0].art.animation)))||
               !check(!pictures[0].isNull()&&pictures[0]==pictures[1],"the same keys are drawn differently"))return false;
            // The exported frames as well, through the real export window.
            QVector<QImage> frames[2];
            for(int i=0;i<2;++i)if(!k.open(results[i])||!exported(QString("frames-%1").arg(i),frames[i]))return false;
            if(!check(frames[0].size()==35&&frames[0]==frames[1],QString("exported frames differ: %1 and %2").arg(frames[0].size()).arg(frames[1].size())))return false;
            if(!check(frames[0].first()!=frames[0][12]&&frames[0][16]!=frames[0][12],"exported frames do not move"))return false;
        }
        k.choose(false);if(!k.open(results[0]))return false;k.choose(true);
        k.click(k.canvas->eyeAt(1)+QPoint(60,0));k.click(k.canvas->eyeAt(1));if(!check(!k.content().scenes[0].environment.animation.tracks[1].enabled&&!k.field<QAction>("keyframesTrackOn")->isChecked(),"the eye did not turn the track off"))return false;
        press(d,"keyframesTrackOn");press(d,"keyframesRemoveTrack");if(!check(k.content().scenes[0].environment.animation.tracks.size()==1&&!k.field<QAction>("keyframesRemoveTrack")->isEnabled()&&k.steps()==3,"turn a track on, remove a track"))return false;
        if(!done("tracks, and the same file and picture as the Timeline window"))return false;
        // Motion, length, repeat and presets.
        k.choose(false);if(!k.open(p))return false;press(d,"keyframesStart");k.click(k.canvas->rulerAt(0));
        if(!answers([&]{press(d,"keyframesInsertMotion");},{[](QDialog *q){auto *a=q->findChild<QDoubleSpinBox*>("timelineMotionStart"),*b=q->findChild<QDoubleSpinBox*>("timelineMotionEnd");if(!a||!b||b->maximum()!=2)return false;a->setValue(.4);b->setValue(1.2);q->accept();return true;}}))return false;
        a=k.layerKeys();if(!check(a.tracks[0].keys.size()==19&&a.tracks[0].keys[1].pose.time==200&&a.tracks[0].keys[17].pose.time==600&&qFuzzyCompare(k.time(),.4),"insert motion: "+text(a)))return false;
        if(!answers([&]{press(d,"keyframesLength");},{sized(5)}))return false;press(d,"keyframesRepeat");auto b=k.layerKeys();
        if(!check(b.durationMs==5000&&b.loop&&b.tracks==a.tracks&&b.fps==10&&k.steps()==4,"length and repeat: "+text(b)))return false;
        const auto preset=path("keys.rbsbanim");if(!answers([&]{press(d,"keyframesSavePreset");},{file(preset)}))return false;
        k.layers->setCurrentRow(1);if(!answers([&]{press(d,"keyframesOpenPreset");},{file(preset)})||!check(k.layerKeys(0,1)==b&&k.layerKeys(0,0)==b,"preset to another layer"))return false;
        if(!answers([&]{press(d,"keyframesOpenPreset");},{[](QDialog *q){q->reject();return true;}})||!check(!k.dirty(),"a cancelled preset changed something"))return false;
        QFile::remove(preset);if(!done("insert motion, length, repeat and presets"))return false;

        // Ready-made motions change only after the question, which tells how well.
        for(const auto &[name,part,button]:{std::tuple<QString,QString,QString>("Classic turntable","similar, but not exactly","Turn into keyframes"),{"Typewriter","cannot be turned","Replace motion"}}){
            AnimationSettings motion;for(const auto &x:animationPresets())if(x.name==name||(name=="Typewriter"&&x.settings.mode==MotionMode::Typewriter)){motion=x.settings;break;}
            auto q=p;q.scenes[0].layers[0].art.animation=motion;if(!k.open(q))return false;setX(d,7);k.undo->click(); // leaves a Redo step to lose
            for(const bool yes:{false,true}){
                if(!answers([&]{press(d,"keyframesStart");},{[&](QDialog *x){auto *m=qobject_cast<QMessageBox*>(x);if(!m||!check(m->text().contains(part),"question: "+m->text()))return false;
                    if(!yes){m->button(QMessageBox::Cancel)->click();return true;}for(auto *v:m->buttons())if(v->text().remove('&')==button){v->click();return true;}return false;}}))return false;
                if(!yes&&!check(!k.dirty()&&!k.undo->isEnabled()&&k.redo->isEnabled()&&productionState(k.content())==productionState(q),"a cancelled conversion changed something"))return false;
            }
            const auto made=k.layerKeys();if(!check(made.mode==MotionMode::Timeline&&made.durationMs==motion.durationMs&&made.fps==motion.fps&&made.loop==motion.loop,"converted: "+text(made)))return false;
            k.undo->click();if(!check(!k.undo->isEnabled()&&productionState(k.content())==productionState(q),"undo of a conversion"))return false;
        }
        if(!done("conversion is asked for, described, cancelled and undone"))return false;

        // An animation that is shorter or longer than its scene, repeats, or has
        // another frame rate. The scene is 2 seconds of 10 frames.
        struct Fit { int ms,fps;bool loop;double click;int frame,key; }; // click: key time where the ruler is pressed
        // (1370 ms at 23 frames per second really lasts 32 frames, or 1391 ms.)
        for(const auto &f:{Fit{1000,10,false,500,5,500},{1000,10,true,1500,15,500},{1000,10,true,500,5,500},{4000,10,false,250,10,250},{4000,10,true,250,10,250},{2000,10,false,1000,19,950},{2000,10,false,0,0,0},{1000,7,false,500,5,500},{2000,23,false,500,10,500},{1370,23,true,1000,14,6}}){
            const auto what=QString("%1 ms, %2 fps%3, at %4").arg(f.ms).arg(f.fps).arg(f.loop?", repeating":"").arg(f.click);
            auto q=p;const auto set=timeline(f.ms,f.fps,f.loop,{track(TrackTarget::Artwork,0,{at(100),at(900,50)})});q.scenes[0].layers[0].art.animation=set;if(!k.open(q))return false;
            k.click(k.canvas->rulerAt(f.click));if(!check(k.scrub->value()==f.frame&&k.scenes->currentRow()==0,what+": frame "+QString::number(k.scrub->value())))return false;
            press(d,"keyframesAddKey");a=k.layerKeys();int found=-1;for(const auto &x:a.tracks[0].keys)if(x.pose.time!=100&&x.pose.time!=900)found=x.pose.time;
            if(!check(a.durationMs==f.ms&&a.fps==f.fps&&a.loop==f.loop&&a.tracks[0].keys.size()==3&&std::abs(found-f.key)<=0,what+": key at "+text(a)))return false;
            k.click(k.canvas->keyAt(0,900));if(!check(k.title().startsWith("Keyframe 3 of 3")||f.key>900,what+": select the last key, "+k.title()))return false;
        }
        {
            // The first key lies on the edge of the names. All of it can be
            // clicked, here and in the Timeline window, and a click moves nothing.
            auto q=p;q.scenes[0].layers[0].art.animation=timeline(2000,10,false,{track(TrackTarget::Artwork,0,{at(0),at(1000)})});if(!k.open(q))return false;
            const auto before=k.layerKeys();
            for(const int x:{-10,-7,-1,0,1,7,10}){
                k.click(k.canvas->keyAt(0,1000));if(!check(k.title().startsWith("Keyframe 2 of 2"),"the last key"))return false;
                for(int i=0;i<2;++i){k.click(k.canvas->keyAt(0,0)+QPoint(x,0));if(!check(k.title().startsWith("Keyframe 1 of 2")&&k.scrub->value()==0,QString("the first key, clicked at %1: ").arg(x)+k.title()))return false;}
            }
            k.click(k.canvas->keyAt(0,0)-QPoint(60,0));if(!check(!k.selected(),"the name of a track is not a key"))return false;
            if(!check(k.layerKeys()==before,"clicking changed the keys"))return false;
            if(!answers([&]{press(d,"layerTimeline");},{[&](QDialog *t){
                auto *c=static_cast<TrackCanvas*>(t->findChild<QWidget*>("timelineCanvas"));auto *time=t->findChild<QSpinBox*>("timelineKeyTime");
                clickAt(c,c->keyAt(0,1000));if(!check(time->value()==1000,"Timeline window: the last key"))return false;
                clickAt(c,c->keyAt(0,0)-QPoint(7,0));if(!check(time->value()==0&&time->isEnabled(),"Timeline window: the left half of the first key"))return false;
                t->reject();return true;
            }}))return false;
        }
        {
            // A repeat shows the same key; keys after the scene can be reached.
            auto q=p;q.scenes[0].layers[0].art.animation=timeline(1000,10,true,{track(TrackTarget::Artwork,0,{at(100),at(700)})});if(!k.open(q))return false;
            k.click(k.canvas->keyAt(0,1700));if(!check(k.title().startsWith("Keyframe 2 of 2")&&k.scrub->value()==17,"a repeated key"))return false;
            mouse(k.canvas,QEvent::MouseButtonPress,k.canvas->keyAt(0,1700),Qt::LeftButton,Qt::LeftButton);k.move(0,1700,1500);k.up(0,1500);if(!check(!k.dirty()&&k.layerKeys().tracks[0].keys.size()==2,"a repeat was dragged"))return false;
            q.scenes[0].layers[0].art.animation=timeline(4000,10,false,{track(TrackTarget::Artwork,0,{at(0),at(800)})});if(!k.open(q))return false;
            k.click(k.canvas->keyAt(0,800));k.field<QSpinBox>("keyOpacity")->setValue(20);if(!check(k.scrub->value()==19&&k.scenes->currentRow()==0&&k.layerKeys().tracks[0].keys[1]==at(800,20),"a key after the end of the scene"))return false;
            // After the end of an animation nothing can be added by mistake.
            q.scenes[0].layers[0].art.animation=timeline(1000,10,false,{track(TrackTarget::Artwork,0,{at(0)})});if(!k.open(q))return false;
            k.click(k.canvas->rulerAt(1500));if(!check(!k.field<QPushButton>("keyframesAddKey")->isEnabled(),"Add key after the end of the animation"))return false;
        }
        {
            // Saved times are coarser than frames in a long animation: a step
            // still moves, never onto another key, and the saved time is shown.
            auto q=production(30,{50000},1);q.scenes[0].layers[0].art.animation=timeline(50000,30,false,{track(TrackTarget::Artwork,0,{at(0),at(500),at(502),at(1000)})});if(!k.open(q))return false;
            k.click(k.canvas->keyAt(0,0));key(k.canvas,Qt::Key_Right);key(k.canvas,Qt::Key_Right,Qt::AltModifier);if(!check(k.layerKeys().tracks[0].keys[1].pose.time==501&&qFuzzyCompare(k.time(),25.05),"step in a long animation: "+text(k.layerKeys())))return false;
            key(k.canvas,Qt::Key_Right,Qt::AltModifier);if(!check(k.layerKeys().tracks[0].keys[1].pose.time==501,"a step onto another key"))return false;
            auto *t=k.field<QDoubleSpinBox>("keyTime");t->setValue(10.01);if(!check(k.layerKeys().tracks[0].keys[1].pose.time==200&&qFuzzyCompare(t->value(),10.),"typed time: "+QString::number(t->value(),'f',3)))return false;
            t->stepUp();if(!check(k.layerKeys().tracks[0].keys[1].pose.time==201,"step in the time field"))return false;
            t->setValue(49);if(!check(k.layerKeys().tracks[0].keys[1].pose.time==501,"typed time beyond the next key"))return false;
        }
        if(!done("shorter, longer, repeating, other frame rates and long animations"))return false;

        }else{
        k.toggle->setChecked(true);k.choose(false);
        // Both transitions of a scene: the preview blends, the scene stays.
        for(const auto kind:{SceneTransition::Crossfade,SceneTransition::FadeThroughBlack,SceneTransition::SlideLeft}){
            auto q=production(10,{1000,1000,1000},1,500);for(auto &s:q.scenes){s.transition=kind;s.layers[0].art.animation=timeline(1000,10,false,{track(TrackTarget::Artwork,0,{at(0),at(1000)})});}
            if(!k.open(q))return false;k.scenes->setCurrentRow(1);if(!check(info().contains("in Two"),"which scene: "+info()))return false; // Two is frames 5 to 14
            for(int f=0;f<10;++f){
                k.click(k.canvas->rulerAt(f*100));const auto other=f<5?"blends with One":"blends with Three";
                if(!check(k.scenes->currentRow()==1&&k.scrub->value()==5+f&&info().contains("in Two")&&info().contains(other),QString("moment %1: frame %2, scene %3, %4").arg(f).arg(k.scrub->value()).arg(k.scenes->currentRow()).arg(info())))return false;
            }
            const auto shown=k.picture();k.scrub->setValue(13);if(!check(k.scenes->currentRow()==2,"the slider did not select the next scene"))return false;k.scrub->setValue(14);
            if(!check(k.picture()==shown,"the blend differs from the production"))return false;
            // An edit there is for Two, and keeps the moment; so does Undo.
            k.scenes->setCurrentRow(1);k.click(k.canvas->rulerAt(800));press(d,"keyframesAddKey");k.field<QSpinBox>("keyOpacity")->setValue(10);
            if(!check(k.scrub->value()==13&&k.scenes->currentRow()==1&&k.layerKeys(1).tracks[0].keys.value(1)==at(800,10)&&k.layerKeys(2)==q.scenes[2].layers[0].art.animation,"edit in the next transition"))return false;
            k.undo->click();if(!check(k.scrub->value()==13&&k.scenes->currentRow()==1,"undo in the next transition: "+QString::number(k.scrub->value())))return false;k.undo->click();
            setX(d,33);if(!check(k.content().scenes[1].layers[0].transform.x==33&&k.scenes->currentRow()==1,"another property in the next transition"))return false;
            // Commands of scenes, and playback, still go by what is highlighted.
            if(!press(d,"copyScene")||!check(names(k.scenes).value(2).startsWith("Two"),"copy the highlighted scene: "+names(k.scenes).join(", ")))return false;
        }
        if(!done("both transitions of a scene, with the right scene"))return false;

        // Every action while another scene plays, until after the natural end.
        for(const bool full:{true,false}){
            auto q=production(10,{1000,1000,500},2,0);q.scenes[0].transition=SceneTransition::Crossfade;q.scenes[0].transitionMs=500;
            const auto keys=timeline(1000,10,false,{track(TrackTarget::Artwork,0,{at(0),at(500),at(1000)}),track(TrackTarget::Lettering,0,{at(0)})});
            for(auto &s:q.scenes)for(auto &l:s.layers)l.art.animation=keys;
            if(!full)q.scenes[2].layers.clear();
            for(auto *s:d->findChildren<QSpinBox*>())if(s->accessibleName()=="Playback speed")s->setValue(200);
            struct Act { QString name;std::function<void()> run;QVector<Step> windows; };
            const Step waits=[](QDialog *){wait(1100);return true;};
            const auto accepted=[](Step s){return Step([s](QDialog *w){wait(1100);return s(w);});};
            const QVector<Act> acts{
                {"Add key",[&]{press(d,"keyframesAddKey");},{}},{"Delete key",[&]{press(d,"keyframesDeleteKey");},{}},{"eye",[&]{k.click(k.canvas->eyeAt(0));},{}},
                {"Alt+Right",[&]{key(k.canvas,Qt::Key_Right,Qt::AltModifier);},{}},{"Delete",[&]{key(k.canvas,Qt::Key_Delete);},{}},{"a value",[&]{k.field<QSpinBox>("keyOpacity")->setValue(33);},{}},
                {"a slow drag",[&]{k.down(0,500);k.move(0,500,300);wait(1100);k.move(0,300,700);k.up(0,700);},{}},
                {"Add track",[&]{press(d,"keyframesAddTrack");},{accepted(newTrack(TrackTarget::Word,0))}},{"Insert motion",[&]{press(d,"keyframesInsertMotion");},{accepted([](QDialog *w){w->accept();return true;})}},
                {"Length",[&]{press(d,"keyframesLength");},{accepted(sized(3))}},{"Repeat",[&]{press(d,"keyframesRepeat");},{}},{"Remove track",[&]{press(d,"keyframesRemoveTrack");},{}},
                {"Timeline window",[&]{press(d,"keyframesTimeline");},{accepted([](QDialog *w){w->findChild<QSpinBox*>("timelineKeyOpacity")->setValue(40);return press(w,"timelineApply");})}}};
            for(const auto &act:acts)for(const bool accept:{true,false}){
                if(!accept&&act.windows.isEmpty())continue;
                const auto what=act.name+(accept?"":" cancelled")+(full?"":" (empty last scene)");
                if(!k.open(q))return false;k.loop->setChecked(false);k.scenes->setCurrentRow(0);k.layers->setCurrentRow(1);k.click(k.canvas->keyAt(0,500));
                k.scrub->setValue(3);k.play->click();if(!check(until([&]{return k.scrub->value()>=6;},5000)&&k.play->text()=="Pause"&&k.scenes->currentRow()==0,"play on"))return false;
                if(!answers(act.run,accept?act.windows:QVector<Step>{[](QDialog *w){wait(1100);w->reject();return true;}}))return false;
                if(!check(k.play->text()=="Play"&&k.scenes->currentRow()==0&&k.layers->currentRow()==1,what+": not at the layer it is for"))return false;
                wait(accept&&act.windows.isEmpty()?300:0);auto after=k.content();const bool changed=!(after.scenes[0].layers[1].art.animation==keys);
                // Add key finds the moment of the scene's own first frame, where a key is.
                if(!check(changed==(accept&&act.name!="Add key")&&k.undo->isEnabled()==changed,what+": "+text(after.scenes[0].layers[1].art.animation)))return false;
                after.scenes[0].layers[1].art.animation=keys;if(!check(productionState(after)==productionState(q),what+": something else changed"))return false;
                if(changed){k.undo->click();if(!check(productionState(k.content())==productionState(q)&&!k.undo->isEnabled(),what+": Undo"))return false;}
            }
            if(!done(QString("every action during playback%1").arg(full?"":", with an empty last scene")))return false;
        }

        // While playing only the marker is drawn again. What is on screen must be
        // the same as a complete drawing, wherever the marker has been.
        {
            auto q=production(10,{2000,1000},1);q.scenes[0].layers[0].art.animation=timeline(1000,10,true,{track(TrackTarget::Artwork,0,{at(0),at(500),at(1000)}),track(TrackTarget::Word,0,{at(200)})});
            if(!k.open(q))return false;k.loop->setChecked(true);k.click(k.canvas->keyAt(0,500));
            // Painted over what was there before, as a window on the screen is.
            struct Screen final:QObject {TrackCanvas *c;QImage kept;qint64 pixels=0;int times=0;bool busy=false;
                bool eventFilter(QObject *,QEvent *e)override{
                    if(busy||e->type()!=QEvent::Paint)return false;busy=true;const auto region=static_cast<QPaintEvent*>(e)->region();
                    for(const auto &r:region){QPixmap part(r.size());c->render(&part,{},r,QWidget::DrawWindowBackground);QPainter p(&kept);p.drawPixmap(r.topLeft(),part);pixels+=qint64(r.width())*r.height();}
                    ++times;busy=false;return false;
                }} screen;
            const auto whole=[&]{QPixmap m(k.canvas->size());screen.busy=true;k.canvas->render(&m,{},k.canvas->rect(),QWidget::DrawWindowBackground);screen.busy=false;return m.toImage().convertToFormat(QImage::Format_RGB32);};
            wait(500);screen.c=k.canvas;screen.kept=whole();k.canvas->installEventFilter(&screen);k.scrub->setValue(0);QApplication::processEvents();
            screen.pixels=0;screen.times=0;k.play->click();
            bool same=true;for(int i=0;i<25&&same;++i){wait(70);QApplication::sendPostedEvents(d,QEvent::UpdateRequest);same=screen.kept==whole();}
            const double share=double(screen.pixels)/std::max(1,screen.times)/(double(k.canvas->width())*k.canvas->height());
            k.play->click();k.canvas->removeEventFilter(&screen);
            if(!same){screen.kept.save(path("kept.png"));whole().save(path("whole.png"));}
            if(!check(same,"the marker left something behind")||!check(screen.times>10&&share<.1,QString("%1 drawings of %2 of the panel while playing").arg(screen.times).arg(share)))return false;
        }
        if(!done("only the time marker is drawn during playback"))return false;

        // If the production changes behind a window or a drag, nothing is guessed.
        {
            auto q=production(10,{1000,1000},2);const auto keys=timeline(1000,10,false,{track(TrackTarget::Artwork,0,{at(0),at(500),at(1000)})});for(auto &s:q.scenes)for(auto &l:s.layers)l.art.animation=keys;
            struct Win { const char *name;Step ok; };
            const QVector<Win> windows{{"keyframesAddTrack",newTrack(TrackTarget::Word,0)},{"keyframesInsertMotion",[](QDialog *w){w->accept();return true;}},{"keyframesLength",sized(3)},{"keyframesTimeline",[](QDialog *w){w->findChild<QSpinBox*>("timelineKeyOpacity")->setValue(40);return press(w,"timelineApply");}}};
            const QVector<std::function<void()>> changes{[&]{k.undo->click();},[&]{press(d,"deleteScene");},[&]{press(d,"deleteLayer");},[&]{k.scenes->setCurrentRow(1);},[&]{k.layers->setCurrentRow(1);}};
            for(const auto &w:windows)for(int c=0;c<changes.size();++c){
                if(!k.open(q))return false;setX(d,30);
                if(!answers([&]{press(d,w.name);},{[&](QDialog *x){changes[c]();return w.ok(x);},answer(QMessageBox::Ok)}))return false;
                for(const auto &s:k.content().scenes)for(const auto &l:s.layers)if(!check(l.art.animation==keys,QString("%1 used a changed production (%2)").arg(w.name).arg(c)))return false;
            }
            for(int c=0;c<changes.size();++c){
                if(!k.open(q))return false;setX(d,30);k.down(0,500);k.move(0,500,700);changes[c]();
                if(!check(!k.canvas->dragging(),"a drag went on after a change"))return false;k.move(0,700,800);k.up(0,800);
                for(const auto &s:k.content().scenes)for(const auto &l:s.layers)if(!check(l.art.animation==keys,QString("a drag used a changed production (%1)").arg(c)))return false;
            }
            // Saving and recovery copies never contain a drag that is not done.
            if(!k.open(q))return false;setX(d,30);k.down(0,500);k.move(0,500,700);press(d,"productionSave");if(!settled(d))return false;
            Production saved;QString error;if(!check(loadProduction(k.file,saved,error)&&saved.scenes[0].layers[0].art.animation==keys&&saved.scenes[0].layers[0].transform.x==30,"a save during a drag"))return false;
            k.up(0,700);
        }
        if(!done("a change behind a window or a drag"))return false;

        // The preview of the Timeline window goes on showing what it was opened
        // for, also when that is deleted or another scene is selected behind it.
        {
            auto q=production(10,{1000,1000},1);q.scenes[1].layers.clear();auto without=q;without.scenes[0].layers.clear();
            for(const bool ofScene:{false,true}){
                QImage undisturbed;
                for(const int behind:{0,1,2})for(const bool accept:{false,true}){
                    const auto what=QString("%1 Timeline, %2, %3").arg(ofScene?"scene":"layer",behind==0?"nothing behind it":behind==1?"its only layer deleted":"an empty scene selected",accept?"accepted":"cancelled");
                    if(!k.open(q))return false;QImage shown;
                    QVector<Step> steps{[&](QDialog *w){
                        wait(300);if(behind==1)press(d,"deleteLayer");if(behind==2)k.scenes->setCurrentRow(1);
                        w->findChild<QSpinBox*>("timelineKeyOpacity")->setValue(60);wait(900);shown=w->findChild<QLabel*>("timelinePreview")->pixmap().toImage();
                        if(accept)return press(w,"timelineApply");w->reject();return true;}};
                    if(accept&&behind)steps+=answer(QMessageBox::Ok);
                    if(!answers([&]{press(d,ofScene?"sceneTimeline":"layerTimeline");},steps))return false;
                    if(undisturbed.isNull())undisturbed=shown;
                    if(!check(!shown.isNull()&&shown==undisturbed,what+": the preview shows something else"))return false;
                    const auto now=k.content();if(!check((productionState(now)==productionState(behind==1?without:q))==(behind||!accept),what+": wrong result"))return false;
                }
            }
        }
        if(!done("the preview of the Timeline window keeps to its own scene and layer"))return false;
        // Another key or track selected behind a window is not used instead.
        {
            auto q=production(10,{1000},1);const auto keys=timeline(1000,10,false,{track(TrackTarget::Light,0,{at(0),at(500),at(1000)}),track(TrackTarget::Camera,0,{at(0)})});q.scenes[0].environment.animation=keys;
            const Step red=[](QDialog *x){auto *v=qobject_cast<QColorDialog*>(x);if(!v)return false;v->setCurrentColor(QColor("#ff2200"));v->accept();return true;};
            for(const bool other:{false,true}){
                if(!k.open(q))return false;k.choose(true);k.click(k.canvas->keyAt(0,500));
                QVector<Step> steps{[&](QDialog *x){if(other)k.canvas->select(0,2);return red(x);}};if(other)steps+=answer(QMessageBox::Ok);
                if(!answers([&]{press(d,"keyColour");},steps))return false;
                auto want=keys;if(!other)want.tracks[0].keys[1].colour=QColor("#ff2200");
                if(!check(k.content().scenes[0].environment.animation==want,QString("light colour, %1").arg(other?"another key selected":"the same key")))return false;
            }
            if(!k.open(q))return false;k.choose(true);k.canvas->select(1,0);
            if(!answers([&]{press(d,"keyframesInsertMotion");},{[&](QDialog *x){k.canvas->select(0,0);x->accept();return true;},answer(QMessageBox::Ok)}))return false;
            if(!check(k.content().scenes[0].environment.animation==keys,"insert motion with another track selected"))return false;
            k.choose(false);
        }
        if(!done("another key or track selected behind a window"))return false;

        // A locked layer is shown, not changed.
        {
            auto q=production(10,{1000},1);auto &l=q.scenes[0].layers[0];l.locked=true;l.art.animation=timeline(1000,10,false,{track(TrackTarget::Artwork,0,{at(0),at(500)})});if(!k.open(q))return false;
            k.click(k.canvas->keyAt(0,500));if(!check(k.title().startsWith("Keyframe 2 of 2")&&k.scrub->value()==5&&!k.field<QSpinBox>("keyOpacity")->isEnabled()&&info().contains("locked"),"a locked layer is not shown"))return false;
            k.drag(0,500,800);k.click(k.canvas->eyeAt(0));for(const int x:{int(Qt::Key_Delete),int(Qt::Key_Insert)})key(k.canvas,x);key(k.canvas,Qt::Key_Right,Qt::AltModifier);
            for(const char *n:{"keyframesAddKey","keyframesDeleteKey","keyframesAddTrack","keyframesLength","keyframesRepeat","keyframesInsertMotion","keyframesOpenPreset","keyframesTimeline"})if(!check(!press(d,n),QString("works on a locked layer: ")+n))return false;
            if(!check(!k.dirty()&&!k.undo->isEnabled(),"a locked layer was changed"))return false;
        }
        if(!done("locked layers"))return false;

        }if(!moving){
        // As many tracks and keys as there can be: reachable, readable, quick.
        {
            auto q=production(10,QVector<int>(8,2000),12);QVector<TimelineTrack> many;for(int t=0;t<64;++t){QVector<TimelineKey> x;for(int i=0;i<64;++i)x+=at(i*15+t%10);many+=track(TrackTarget::Character,t,x);}
            q.scenes[0].layers[0].art.animation=timeline(2000,10,false,many);if(!k.open(q))return false;k.layers->setCurrentRow(0);
            if(!check(!k.field<QPushButton>("keyframesAddTrack")->isEnabled(),"a 65th track"))return false;
            for(const QSize size:{d->minimumSize(),QSize(1280,820)}){
                d->resize(size);wait(150);k.click(k.canvas->rulerAt(500));key(k.canvas,Qt::Key_Up);for(int i=0;i<70;++i)key(k.canvas,Qt::Key_Down);key(k.canvas,Qt::Key_End);
                const auto *view=k.canvas->parentWidget();const int y=k.canvas->keyAt(63,0).y()+k.canvas->y();
                if(!check(k.title().startsWith("Keyframe 64 of 64")&&y>k.canvas->headerHeight()&&y<view->height(),"the last track is not in view: "+k.title()))return false;
                // The seconds stay on top of the scrolled tracks.
                k.click(k.canvas->rulerAt(250));if(!check(k.scrub->value()==5,"the seconds after scrolling"))return false;
                key(k.canvas,Qt::Key_Home);
                if(const auto fault=layoutFault(d);!check(fault.isEmpty(),QString("layout at %1 x %2: ").arg(size.width()).arg(size.height())+fault))return false;
                // Every property can be scrolled into view.
                auto *area=d->findChild<QScrollArea*>("productionProperties");if(area){for(const char *n:{"keyTime","keyOpacity","keyEase"}){auto *w=d->findChild<QWidget*>(n);area->ensureWidgetVisible(w);if(!check(!w->visibleRegion().isEmpty(),QString("cannot be reached: ")+n))return false;}area->verticalScrollBar()->setValue(0);}
                wait(400);d->grab().save(path(QString("keyframes-%1.png").arg(size.width())));
            }
            if(!answers([&]{press(d,"keyframesAddKey");},{answer(QMessageBox::Ok)})||!check(k.layerKeys()==q.scenes[0].layers[0].art.animation,"a 65th key"))return false;
            // Work of an edit, a selection and Undo, without the drawing after it.
            QVector<double> edit,select,back;QElapsedTimer t;auto *opacity=k.field<QSpinBox>("keyOpacity");key(k.canvas,Qt::Key_Home);
            for(int i=0;i<40;++i){t.start();opacity->setValue(10+i);edit+=double(t.nsecsElapsed())/1e6;t.start();k.click(k.canvas->keyAt(63,(i%60)*15+3));select+=double(t.nsecsElapsed())/1e6;t.start();k.undo->click();back+=double(t.nsecsElapsed())/1e6;k.redo->click();}
            const auto p95=[](QVector<double> v){std::sort(v.begin(),v.end());return v[int(v.size()*.95)];};const double limit=30*std::max(1.,qEnvironmentVariable("RBSB_SPEED_ALLOWANCE","1").toDouble());
            qInfo().noquote()<<QString("Keyframes speed, 96 layers, 64 tracks of 64 keys: edit %1 ms; select %2 ms; undo %3 ms (95%)").arg(p95(edit),0,'f',1).arg(p95(select),0,'f',1).arg(p95(back),0,'f',1);
            if(!check(p95(edit)<limit&&p95(select)<limit&&p95(back)<limit,"too slow"))return false;
        }
        if(!done("64 tracks of 64 keys"))return false;
        // A scene without layers, then layouts of the other states.
        {
            auto q=production(10,{1000},0);if(!k.open(q))return false;if(!check(!k.field<QPushButton>("keyframesStart")->isVisible(),"keyframes without a layer"))return false;
            k.choose(true);if(!check(press(d,"keyframesStart")&&k.content().scenes[0].environment.animation.tracks[0].target==TrackTarget::Camera,"keyframes of an empty scene"))return false;
            k.click(k.canvas->keyAt(0,0));d->resize(d->minimumSize());wait(150);if(const auto f=layoutFault(d);!check(f.isEmpty(),"layout of camera keys: "+f))return false;
            k.choose(false);if(const auto f=layoutFault(d);!check(f.isEmpty(),"layout without a layer: "+f))return false;
            k.toggle->setChecked(false);if(const auto f=layoutFault(d);!check(f.isEmpty(),"layout of the closed panel: "+f))return false;
        }
        done("other states and their layout");}k.toggle->setChecked(was);close(d,k.dirty()?QMessageBox::Discard:QMessageBox::NoButton);return problem.isEmpty();
    }});
    // The choice of a person who runs this is kept, also after a failure.
    QSettings(QSettings::IniFormat,QSettings::UserScope,"RBSB","RBSB 3D Maker").setValue("studio/keyframes",was);
    QFile::remove(path(QString("keyframes-%1.rbsbshow").arg(QCoreApplication::applicationPid())));return report("Studio keyframes");
}
bool checkStudioKeyframes(const ProductionRecoveryHooks &hooks,const QString &folder){return checkKeyframes(hooks,folder,false);}
bool checkStudioKeyframesMoving(const ProductionRecoveryHooks &hooks,const QString &folder){return checkKeyframes(hooks,folder,true);}
