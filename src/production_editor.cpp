#include "production_editor.h"
#include "lesson_guide.h"
#include "practice.h"
#include "timeline_editor.h"
#include "preview_scaler.h"
#include "production_recovery.h"
#include "recovery_dialog.h"
#include <QtWidgets>
#include <QElapsedTimer>
#include <QCloseEvent>
#include <QShortcut>
#include <QWindow>
#include <QPointer>
#include <QThread>
#include <QEventLoop>
#include <QCryptographicHash>
#include "production_widgets.h"
#include "keyframe_panel.h"
#include <QDebug>
#include <array>
#include <functional>

namespace {
// Shown while an action has to wait for a save. It closes by itself.
class SavingNotice final:public QDialog {
public:
    explicit SavingNotice(QWidget *parent):QDialog(parent,Qt::Dialog|Qt::CustomizeWindowHint|Qt::WindowTitleHint){
        setObjectName("productionSaving");setWindowTitle("Production Studio");setModal(true);
        auto *l=new QVBoxLayout(this);l->addWidget(new QLabel("Finishing save…\nYour production is being saved. This window closes by itself."));
        auto *bar=new QProgressBar;bar->setRange(0,0);l->addWidget(bar);
    }
    void reject()override{}
    void closeEvent(QCloseEvent *e)override{e->ignore();}
};
// What playback really achieved since Play was pressed.
struct PlaybackRecord {
    QVector<double> gaps,cost; // milliseconds
    int distinct=0,last=-1;qint64 passed=0;QSize least,most;QElapsedTimer clock,since;
    void frame(int at,double milliseconds,QSize size){
        if(!clock.isValid())clock.start();
        else if(gaps.size()<100000)gaps.append(double(since.nsecsElapsed())/1e6);
        since.start();passed=clock.elapsed();if(cost.size()<100000)cost.append(milliseconds);
        if(at!=last)++distinct;
        last=at;
        if(least.isEmpty()||size.width()<least.width())least=size;
        if(size.width()>most.width())most=size;
    }
};
class Studio final:public QDialog {
    static constexpr int HistorySteps=100;
    Production model;
    NativeProject initial;
    ProductionSceneRenderer render;
    QVector<Production> undoStack,redoStack;
    QByteArray savedState;
    QString path,graphics;
    // The first entry is being written, the others wait. Each holds exactly
    // what was on screen when Save was pressed.
    struct Save{Production content;QByteArray state;QString file;};
    QVector<Save> saves;
    QString saveError;QEventLoop *waiting=nullptr;QTimer failureTimer;
    // Consecutive changes of one control, such as a held arrow, are one step.
    const void *gesture=nullptr;QElapsedTimer gestureAge;
    PlaybackRecord playback;QTimer reportTimer;
    ProductionRecovery recovery;
    QTimer recoveryTimer;
    QLabel *recoveryStatus;
    QString recoveredSource,recoveredName;
    bool unsaved=false; // recovered work has no saved file to compare with
    quint64 edits=0,protectedEdits=0;
    SceneStrip *scenes;
    LayerList *layers;
    QLabel *preview,*status,*timeLabel;
    QSlider *scrub;
    QSpinBox *duration,*transitionDuration,*fps,*speed,*zoom;
    QComboBox *transition;
    QCheckBox *loop,*shadows,*reflection,*ao;
    QLineEdit *sceneName,*layerName;
    QWidget *layerInspector;
    Section *layerSection,*sceneSection,*keySection;
    KeyframePanel *keyframes;
    QScrollArea *properties;
    QAction *visible,*locked,*layerRename,*layerCopy,*layerDelete,*layerUp,*layerDown,*layerSave,*sceneRename,*sceneCopy,*sceneDelete,*sceneLeft,*sceneRight;
    QPushButton *undo,*redo,*play,*exportButton;
    QTimer timer,refreshTimer,settleTimer,pictureTimer;
    QHash<QByteArray,QPixmap> pictures; // by the content of the scene
    PreviewScaler scaler;
    QElapsedTimer elapsed;
    int selectedScene=0,selectedLayer=0,frame=0,origin=0;
    bool syncing=false,playing=false,exporting=false;
    int plays=0,undos=0,redos=0; // for lessons
    // The Keyframes panel can show the end of the selected scene, where the
    // next one already comes in. That frame otherwise belongs to the next.
    bool held=false;
    std::optional<Production> draft; // what a drag of a keyframe would do
    std::array<QSpinBox*,9> transform{};
    std::array<QSpinBox*,3> camera{};
    ProductionScene &scene(){return model.scenes[selectedScene];}
    ProductionLayer *layer(){return selectedLayer>=0&&selectedLayer<scene().layers.size()?&scene().layers[selectedLayer]:nullptr;}
    QPushButton *button(const QString &title,QBoxLayout *layout,std::function<void()> fn,const QString &name={}){
        auto *b=new QPushButton(title);if(!name.isEmpty())b->setObjectName(name);layout->addWidget(b);connect(b,&QPushButton::clicked,this,std::move(fn));return b;
    }
    // A button that opens a menu.
    QMenu *menu(const QString &title,QBoxLayout *layout,const QString &name,const QString &help={}){
        auto *b=new QPushButton(title);b->setObjectName(name);b->setToolTip(help);b->setAccessibleName(help.isEmpty()?title:help);layout->addWidget(b);
        auto *m=new QMenu(b);b->setMenu(m);
        if(title=="⋯"){b->setStyleSheet("QPushButton::menu-indicator { image: none; width: 0px; } QPushButton { min-width: 0px; padding: 4px 9px; }");b->setFixedWidth(b->fontMetrics().horizontalAdvance(title)+24);}
        return m;
    }
    QAction *command(QMenu *m,const QString &title,const QString &name,std::function<void()> fn){
        auto *a=m->addAction(title);a->setObjectName(name);connect(a,&QAction::triggered,this,std::move(fn));return a;
    }
    // A command of a list. Its keys work only while that list has the focus.
    QAction *command(QMenu *m,QWidget *list,const QString &title,const QString &name,const QKeySequence &keys,std::function<void()> fn){
        auto *a=command(m,title,name,std::move(fn));a->setShortcut(keys);a->setShortcutContext(Qt::WidgetShortcut);a->setShortcutVisibleInContextMenu(true);list->addAction(a);return a;
    }
    QSpinBox *spin(QFormLayout *f,const QString &label,int lo,int hi,const QString &suffix={}){
        auto *b=new QSpinBox;b->setRange(lo,hi);b->setSuffix(suffix);b->setKeyboardTracking(false);f->addRow(label,b);return b;
    }
    void warn(const QString &error){QMessageBox::warning(this,"Production Studio",error);}
    // Stops playback. The selected scene stays, so what follows (an edit, or a
    // dialog for it) still concerns the scene whose properties are shown.
    void pause(){reportTimer.stop();if(playing){settleTimer.start(120);pictureTimer.start(400);}playing=false;timer.stop();play->setText("Play");showPosition();}
    // Stops playback and selects the scene that the preview shows.
    void stop(){pause();if(!held)follow();}
    bool showsSelected()const{return held||productionSceneAt(model,frame)==selectedScene;}
    // Shows a moment of the selected scene, anywhere in its whole length.
    void place(double ms){
        pause();frame=productionFrameIn(model,selectedScene,ms);held=productionSceneAt(model,frame)!=selectedScene;
        {QSignalBlocker block(scrub);scrub->setValue(frame);}showPosition();queuePreview();
    }
    double momentShown()const{return productionTimeIn(model,selectedScene,frame);}
    void follow(){
        held=false;if(const int at=productionSceneAt(model,frame);at!=selectedScene){endGesture();selectedScene=at;selectedLayer=0;sync();}
    }
    // Before something that uses the selected scene: show that scene.
    void showSelected(){
        pause();if(!showsSelected()){frame=productionSceneFrame(model,selectedScene);sync();}
    }
    // What a window was opened for. Playback is paused first, so the selection
    // cannot move on behind the window. Use the result only if it still holds.
    struct Target { quint64 edits;QUuid scene;int layer; };
    Target target(){showSelected();return {edits,scene().id,selectedLayer};}
    bool holds(const Target &t){
        if(t.edits==edits&&t.scene==scene().id&&t.layer==selectedLayer)return true;
        warn("The production changed while this window was open. Nothing was changed; please try again.");return false;
    }
    void editText(){
        const auto at=target();if(!layer()||layer()->locked)return;
        bool ok=false;const auto t=QInputDialog::getMultiLineText(this,"Edit layer lettering","Text",layer()->art.text,&ok);
        if(!ok||!holds(at)||t==layer()->art.text)return;
        if(t.size()>2000){warn("Text is limited to 2000 characters.");return;}
        if(layer()->art.geometry.runs.size()>1&&(QMessageBox::question(this,"Replace lettering","Changing text here resets rich text formatting. Continue?")!=QMessageBox::Yes||!holds(at)))return;
        layerChange([&](auto &l){setProductionText(l.art,t);},true);
    }
    void editFont(){
        const auto at=target();if(!layer()||layer()->locked)return;
        bool ok=false;const auto f=QFontDialog::getFont(&ok,layer()->art.font,this);if(!ok||!holds(at)||f==layer()->art.font)return;
        layerChange([&](auto &l){l.art.font=f;for(auto &r:l.art.geometry.runs){r.family=f.family();r.bold=f.bold();r.italic=f.italic();}},true);
    }
    void editColour(){
        const auto at=target();if(!layer()||layer()->locked)return;
        const auto &a=layer()->art;const auto c=QColorDialog::getColor(a.geometry.design.mode==DesignMode::Text?a.look.front:a.geometry.design.colour,this);if(!c.isValid()||!holds(at))return;
        layerChange([&](auto &l){if(l.art.geometry.design.mode==DesignMode::Text){l.art.look.front=c;for(auto &r:l.art.geometry.runs)r.part.colours[0]=QColor{};}else l.art.geometry.design.colour=c;},true);
    }
    void importSvg(){
        if(Practice::refused("Importing SVG artwork"))return;
        const auto at=target();const auto file=QFileDialog::getOpenFileName(this,"Import SVG layer",QDir::homePath(),"SVG artwork (*.svg)");if(file.isEmpty())return;
        SvgShape asset;QString error;if(!importSvgShape(file,asset,error)||!usableSvgShape(asset)){warn(error.isEmpty()?"The SVG cannot form a solid shape.":error);return;}
        if(!holds(at))return;
        NativeProject a=initial;setProductionText(a,{});a.geometry.design=DesignSettings{};a.geometry.design.mode=DesignMode::Board;a.geometry.design.customShape=asset;a.geometry.design.useCustomShape=true;a.animation=AnimationSettings{};
        appendLayer(a,QFileInfo(file).baseName());
    }
    void importArtwork(){
        if(Practice::refused("Importing artwork"))return;
        const auto at=target();const auto file=QFileDialog::getOpenFileName(this,"Import artwork layer",QDir::homePath(),"RBSB artwork (*.rbsb3d)");if(file.isEmpty())return;
        NativeProject art;QString error;if(!readNativeProject(file,art,error)){warn(error);return;}
        if(holds(at))appendLayer(art,QFileInfo(file).baseName());
    }
    void selectScene(int i){endGesture();pause();held=false;selectedScene=i;selectedLayer=0;frame=productionSceneFrame(model,i);sync();}
    static QString number(qsizetype n,const char *what){return QString("%1 %2%3").arg(n).arg(what,n==1?"":"s");}
    bool editing(QWidget *w)const{return w&&properties->isAncestorOf(w)&&(qobject_cast<QLineEdit*>(w)||qobject_cast<QAbstractSpinBox*>(w)||qobject_cast<QComboBox*>(w));}
    void showPosition(){
        // The scene that the strip highlights, which its commands act on.
        const int marked=playing?productionSceneAt(model,frame):selectedScene;
        sceneLeft->setEnabled(marked>0);sceneRight->setEnabled(marked+1<model.scenes.size());
        const int at=held?selectedScene:productionSceneAt(model,frame);const double length=model.scenes[at].durationMs;
        scenes->setPosition(at,qBound(0.,productionTimeIn(model,at,frame)/length,1.),playing);
        const auto shown=productionPosition(model,frame);const bool here=shown.first==selectedScene||shown.second==selectedScene;
        keyframes->showMoment(momentShown(),here,!playing&&here&&shown.second>=0?model.scenes[shown.first==selectedScene?shown.second:shown.first].name:QString());
        timeLabel->setText(QString("%1 / %2 s").arg(double(frame)/model.fps,0,'f',2).arg(double(productionFrameCount(model))/model.fps,0,'f',2));
        status->setText(QString("%1 · %2 in scene · frame %3 of %4").arg(number(model.scenes.size(),"scene"),number(scene().layers.size(),"layer")).arg(frame+1).arg(productionFrameCount(model)));
    }
    void startPlaying(){
        // Finishes what is being typed: playback can end in another scene.
        if(editing(focusWidget()))play->setFocus(Qt::OtherFocusReason);
        if(frame>=scrub->maximum())frame=0;
        ++plays;held=false;playing=true;play->setText("Pause");playback={};origin=frame;elapsed.restart();timer.start(33);queuePreview();
    }
    void endGesture(){gesture=nullptr;}
    void checkpoint(const void *control){
        ++edits;pause();redoStack.clear();
        const bool same=control&&control==gesture&&!undoStack.isEmpty()&&gestureAge.elapsed()<1000;
        gesture=control;gestureAge.start();
        if(same)return;
        undoStack.append(model);
    }
    void trimHistory(){trimProductionHistory(undoStack,redoStack,model,HistorySteps,productionHistoryLimit);}
    // `control` groups quick changes of that control into one Undo step.
    void change(std::function<void()> fn,bool rebuild=false,bool refresh=true,const void *control=nullptr){
        if(syncing||exporting)return;
        const auto id=scene().id;const bool here=showsSelected(),whole=held;const double time=momentShown();
        checkpoint(control);fn();trimHistory();if(rebuild)scene().touch();
        // The preview stays at the same time in the same scene, wherever that
        // scene is now. Another scene is shown from its first full frame.
        returnTo(here&&scene().id==id,whole,time);
        if(refresh)sync();else queuePreview();
    }
    void returnTo(bool same,bool whole,double time){
        frame=!same?productionSceneFrame(model,selectedScene):whole?productionFrameIn(model,selectedScene,time):productionFrameAt(model,selectedScene,time);
        held=same&&whole&&productionSceneAt(model,frame)!=selectedScene;
    }
    void layerChange(std::function<void(ProductionLayer&)> fn,bool rebuild=false,const void *control=nullptr){
        auto *l=layer();if(!l||l->locked)return;
        change([&]{fn(*layer());},rebuild,true,control);
    }
    void history(bool backwards){
        auto &from=backwards?undoStack:redoStack;auto &to=backwards?redoStack:undoStack;
        if(from.isEmpty())return;++edits;++(backwards?undos:redos);endGesture();pause();
        const auto id=scene().id;const bool here=showsSelected(),whole=held;const double time=momentShown();
        to.append(model);model=from.takeLast();trimHistory();
        int at=0;while(at<model.scenes.size()&&model.scenes[at].id!=id)++at;
        const bool same=at<model.scenes.size();selectedScene=same?at:qBound(0,selectedScene,int(model.scenes.size())-1);
        returnTo(same&&here,whole,time);sync();
    }
    void queuePreview(){if(!exporting){refreshTimer.start(25);pictureTimer.start(400);}}
    void sync(){
        syncing=true;selectedScene=qBound(0,selectedScene,int(model.scenes.size())-1);
        auto &s=scene();selectedLayer=qBound(-1,selectedLayer,int(s.layers.size())-1);
        const auto rows=[](QListWidget *list,qsizetype n){while(list->count()>n)delete list->takeItem(list->count()-1);while(list->count()<n)list->addItem(QString());};
        scenes->cancelDrag();layers->cancelDrag(); // the rows may now be others
        rows(scenes,model.scenes.size());
        for(int i=0;i<model.scenes.size();++i){
            const auto &c=model.scenes[i];const bool last=i+1==model.scenes.size();QString next;const char *shortNames[]={"Cut","Crossfade","Black","Slide"};
            const auto after=last?QString():transition->itemText(int(c.transition));
            if(!last)next=QString(shortNames[int(c.transition)])+(c.transition==SceneTransition::Cut?QString():QString(" %1 s").arg(c.transitionMs/1000.,0,'g',3));
            scenes->setScene(i,c.name,QString("%1 s · %2").arg(c.durationMs/1000.,0,'g',4).arg(number(c.layers.size(),"layer")),next,after,c.durationMs);
        }
        scenes->finish();scenes->setCurrentRow(selectedScene);scenes->scrollToItem(scenes->item(selectedScene));
        rows(layers,s.layers.size());for(int i=0;i<s.layers.size();++i)layers->setLayer(i,s.layers[i].name,s.layers[i].visible,s.layers[i].locked);
        layers->setCurrentRow(selectedLayer);sceneName->setText(s.name);duration->setValue(s.durationMs);transition->setCurrentIndex(int(s.transition));transitionDuration->setValue(s.transitionMs);
        transitionDuration->setEnabled(s.transition!=SceneTransition::Cut&&selectedScene+1<model.scenes.size());
        fps->setValue(model.fps);zoom->setValue(qRound(s.environment.zoom*100));
        for(int i=0;i<3;++i)camera[size_t(i)]->setValue(qRound(s.environment.angles[i]));
        shadows->setChecked(s.environment.lighting.shadows.enabled);reflection->setChecked(s.environment.lighting.reflection.enabled);ao->setChecked(s.environment.lighting.occlusion.enabled);
        const auto *l=layer();const bool free=l&&!l->locked;layerInspector->setEnabled(free);
        layerSection->setTitle(l?"Layer: "+l->name:QString("Layer"));sceneSection->setTitle("Scene: "+s.name);
        visible->setEnabled(l);locked->setEnabled(l);visible->setChecked(l&&l->visible);locked->setChecked(l&&l->locked);
        layerRename->setEnabled(free);layerDelete->setEnabled(free);layerSave->setEnabled(l);layerCopy->setEnabled(l&&s.layers.size()<ProductionMaxLayers);
        layerUp->setEnabled(free&&selectedLayer>0);layerDown->setEnabled(free&&selectedLayer+1<s.layers.size());
        sceneDelete->setEnabled(model.scenes.size()>1);
        layerName->setText(l?l->name:QString());const auto t=l?l->transform:ObjectTransform{};
        const int values[]={t.x,t.y,t.z,t.width,t.height,t.depth,t.rx,t.ry,t.rz};for(int i=0;i<9;++i)transform[size_t(i)]->setValue(values[i]);
        undo->setEnabled(!undoStack.isEmpty());redo->setEnabled(!redoStack.isEmpty());
        scrub->setRange(0,std::max(0,productionFrameCount(model)-1));frame=qBound(0,frame,scrub->maximum());scrub->setValue(frame);
        showKeyframes();showTitle();syncing=false;showPosition();queuePreview();
    }
    // The animation that the Keyframes panel edits.
    AnimationSettings *keyedAnimation(){return keyframes->ofScene()?&scene().environment.animation:layer()?&layer()->art.animation:nullptr;}
    TimelineTargets timelineTargets(bool ofScene){
        TimelineTargets targets;
        if(ofScene)targets.allowed={TrackTarget::Artwork,TrackTarget::Camera,TrackTarget::Light};
        else{const auto &art=layer()->art;auto options=art.geometry;options.quality=MeshQuality::Preview;
            targets=makeTextMesh(art.text,art.font,options,false,MotionScope::Character).timelineTargets;
            targets.allowed={TrackTarget::Artwork,TrackTarget::Lettering,TrackTarget::Support,TrackTarget::Character,TrackTarget::Word,TrackTarget::Line};
        }
        return targets;
    }
    void showKeyframes(){
        KeyframePanel::View v;v.ofScene=keyframes->ofScene();const auto *l=layer();v.present=v.ofScene||l;v.locked=!v.ofScene&&l&&l->locked;
        if(const auto *a=keyedAnimation())v.animation=*a;
        v.id=QString("%1/%2").arg(scene().id.toString()).arg(v.ofScene?-1:selectedLayer);v.content=v.id+QString("/%1").arg(scene().revision);
        v.title=v.ofScene?QString("Camera, lights and whole scene"):l?l->name:QString("No layer");v.scene=scene().name;
        if(selectedScene+1<model.scenes.size())v.next=model.scenes[selectedScene+1].name;
        v.fps=model.fps;v.length=scene().durationMs;v.tail=productionTail(model,selectedScene);if(v.next.isEmpty())v.tail=v.length;
        v.targets=[this,ofScene=v.ofScene]{return timelineTargets(ofScene);};
        keyframes->show(v);showKeySection();
    }
    void showKeySection(){
        const bool any=keyframes->keySelected();if(any&&keySection->isHidden())properties->verticalScrollBar()->setValue(0);
        keySection->setVisible(any);keySection->setTitle(keyframes->keyTitle());
    }
    void editKeyframes(const std::function<void(AnimationSettings&)> &fn,const void *control){
        if(!keyedAnimation()||(!keyframes->ofScene()&&layer()->locked))return;
        change([&]{fn(*keyedAnimation());},false,true,control);
    }
    void showTitle(){setWindowTitle(Practice::title("Production Studio — "+(!path.isEmpty()?QFileInfo(path).fileName():recoveredName.isEmpty()?QString("Untitled"):recoveredName+" (recovered)")+(dirty()?" *":"")));}
    bool dirty()const{return unsaved||productionState(model)!=savedState;}
    QString protectionName()const{return !path.isEmpty()?QFileInfo(path).completeBaseName():recoveredName.isEmpty()?QString("Untitled"):recoveredName;}
    QString protectionSource()const{return path.isEmpty()?recoveredSource:path;}
    QString protectionText,protectionDetail;
    void showProtection(const QString &text,const QString &detail){protectionText=text;protectionDetail=detail;showStatus();}
    void showStatus(){
        if(saves.isEmpty()){recoveryStatus->setText("Recovery: "+protectionText);recoveryStatus->setToolTip(protectionDetail);}
        else{recoveryStatus->setText("Saving…");recoveryStatus->setToolTip("Saving "+QFileInfo(saves.first().file).fileName()+". You can keep working; later changes are not part of this save.");}
    }
    void copyFailed(const QString &error){
        qWarning()<<"Production recovery copy failed:"<<error;
        showProtection("failed",error+"\nSave your production manually. Any previous recovery copy has been kept.");
    }
    void copyWritten(){showProtection(QTime::currentTime().toString("hh:mm:ss"),"Latest automatic recovery copy. Your saved production has not been changed.");}
    void clearProtection(){
        QString error;protectedEdits=edits;
        if(recovery.clear(error))showProtection("ready","Automatic local recovery copies every 30 seconds for unsaved work.");
        else{qWarning()<<error;showProtection("cleanup failed",error);}
    }
    void protect(){
        if(edits==protectedEdits||recovery.busy()||!saves.isEmpty())return;
        const auto at=edits;
        recovery.start(model,unsaved?QByteArray{}:savedState,protectionSource(),protectionName(),this,[this,at](ProductionRecovery::Outcome outcome,const QString &error){
            if(outcome==ProductionRecovery::Outcome::Failed){copyFailed(error);return;} // retried at the next interval
            if(outcome==ProductionRecovery::Outcome::Clean){clearProtection();protectedEdits=at;return;}
            protectedEdits=at;copyWritten();
        });
    }
    // Everything a replaced document resets: history, selection and recovery.
    void replaceModel(Production next,const QString &file){
        pause();model=std::move(next);path=file;savedState=productionState(model);unsaved=false;endGesture();recoveredSource.clear();recoveredName.clear();
        undoStack.clear();redoStack.clear();selectedScene=selectedLayer=frame=0;pictures.clear();clearProtection();sync();
    }
    void browseRecovery(){
        if(Practice::refused("Recovery"))return;
        stop();
        for(;;){
            QString warning,error;const auto entries=recovery.store().entries(true,&warning);
            if(entries.isEmpty()){showNoRecovery(this,recovery.store().directory(),warning);return;}
            const auto choice=chooseRecovery(this,entries,false,warning);
            if(choice.action==RecoveryAction::Close)return;
            if(choice.action==RecoveryAction::Restore){if(discard())restore(entries.at(choice.row));return;}
            std::unique_ptr<QLockFile> claim;
            if(confirmRecoveryDiscard(this)&&!recovery.remove(entries.at(choice.row),claim,error))warn(error);
        }
    }
    // A moving frame (playback, or the first response to an edit) may use a
    // lower resolution; it is always followed by a settled native one.
    void display(bool moving=false){
        if(exporting)return;
        if(moving&&!playing)settleTimer.start(150);
        else if(!moving)settleTimer.stop();
        RasterOptions opt;opt.size=scaler.size(preview,moving);opt.meshQuality=int(MeshQuality::Preview);
        QElapsedTimer cost;cost.start();
        QString error;const auto image=renderProductionFrame(draft?*draft:model,frame,opt,render,error);
        if(image.isNull()){preview->setPixmap(QPixmap{});preview->setText(error.isEmpty()?"Preview unavailable":error);pause();}
        else{
            scaler.rendered(moving,cost.elapsed());PreviewScaler::show(preview,image);
            if(playing&&moving)playback.frame(frame,double(cost.nsecsElapsed())/1e6,opt.size);
        }
        showPosition();
    }
    // Draws one missing scene picture when nothing else needs the graphics
    // card, then waits before the next.
    void drawPicture(){
        const auto *front=QApplication::activeModalWidget();
        if(!isVisible())return;
        if(playing||exporting||waiting||draft||!saves.isEmpty()||refreshTimer.isActive()||settleTimer.isActive()||(front&&front!=this)){pictureTimer.start(500);return;}
        const double scale=devicePixelRatioF();
        // The selected scene last, because its shapes then stay ready for use.
        QVector<int> order;for(int i=0;i<model.scenes.size();++i)if(i!=selectedScene)order.append(i);
        order.append(selectedScene);
        for(const int i:order){
            Production one;one.fps=model.fps;one.scenes={model.scenes[i]};auto &s=one.scenes[0];
            s.name="Scene";s.transition=SceneTransition::Cut;s.transitionMs=0;
            for(auto &l:s.layers){l.name="Layer";l.locked=false;} // none of these can be seen
            const auto key=QCryptographicHash::hash(productionState(one)+QByteArray::number(scale),QCryptographicHash::Sha256);
            auto *item=scenes->item(i);
            if(!pictures.contains(key)){
                if(pictures.size()>=64)pictures.clear();
                // Twice the size, then made smaller: smoother, and the renderer's least is 64 pixels.
                const auto size=(QSizeF(SceneStrip::pictureSize())*scale).toSize();
                RasterOptions o;o.size=size*2;o.meshQuality=int(MeshQuality::Preview);QString error;QPixmap picture;
                const auto image=render(model.scenes[i],model.scenes[i].durationMs/2,o,error);
                if(!image.isNull()){picture=QPixmap::fromImage(image.scaled(size,Qt::IgnoreAspectRatio,Qt::SmoothTransformation));picture.setDevicePixelRatio(scale);}
                pictures.insert(key,picture);item->setData(Qt::DecorationRole,picture);pictureTimer.start(30);return;
            }
            const auto &known=pictures[key];
            if(qvariant_cast<QPixmap>(item->data(Qt::DecorationRole)).cacheKey()!=known.cacheKey())item->setData(Qt::DecorationRole,known);
        }
    }
    void moveScene(int from,int to){if(from!=to&&to>=0&&to<model.scenes.size())change([&]{model.scenes.move(from,to);selectedScene=to;});}
    void moveLayer(int from,int to){
        auto &l=scene().layers;if(from==to||from<0||from>=l.size()||to<0||to>=l.size()||l[from].locked)return;
        change([&]{scene().layers.move(from,to);selectedLayer=to;},true);
    }
    void rename(Section *section,QLineEdit *name){section->open();QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);properties->ensureWidgetVisible(name);name->setFocus(Qt::OtherFocusReason);name->selectAll();}
    void appendLayer(NativeProject art,QString name,bool subtitle=false){
        if(scene().layers.size()>=ProductionMaxLayers){warn("A scene can contain up to 12 layers.");return;}
        change([&]{ProductionLayer l;l.art=std::move(art);l.name=name.left(128);if(subtitle&&!scene().layers.isEmpty()){l.transform.y=-55;l.transform.width=65;l.transform.height=65;}scene().layers.append(l);selectedLayer=int(scene().layers.size())-1;},true);
    }
    void newScene(bool duplicate){
        if(model.scenes.size()>=ProductionMaxScenes){warn("A production can contain up to 8 scenes.");return;}
        int total=0;for(const auto &s:model.scenes)total+=s.durationMs;
        const int ms=duplicate?scene().durationMs:4000;if(total+ms>ProductionMaxDurationMs){warn("Combined scene duration is limited to 60 seconds.");return;}
        change([&]{auto s=duplicate?scene():newProductionScene(initial,QString("Scene %1").arg(model.scenes.size()+1));
            if(duplicate)s.name=(s.name+" copy").left(128);s.id=QUuid::createUuid();s.touch();
            model.scenes.insert(selectedScene+1,s);++selectedScene;selectedLayer=s.layers.isEmpty()?-1:0;
        });
    }
    void saveLayer(){
        showSelected();if(!layer())return;
        const auto art=layer()->art; // what was chosen, whatever happens meanwhile
        auto target=Practice::active()?Practice::workFile("Layer.rbsb3d"):QFileDialog::getSaveFileName(this,"Save editable artwork",QDir::home().filePath("Layer.rbsb3d"),"RBSB artwork (*.rbsb3d)");if(target.isEmpty())return;
        if(!target.endsWith(".rbsb3d",Qt::CaseInsensitive))target+=".rbsb3d";QString error;if(!writeNativeProject(target,art,error))warn(error);
    }
    QString suggestedFile()const{
        if(!path.isEmpty())return path;
        if(recoveredName.isEmpty())return QDir::home().filePath("Production.rbsbshow");
        const QFileInfo original(recoveredSource);
        return (recoveredSource.isEmpty()||!original.dir().exists()?QDir::home():original.dir()).filePath(recoveredName+" (recovered).rbsbshow");
    }
    // Saves in the background. True once the save is under way or not needed.
    bool save(bool choose=false){
        stop();endGesture();QString file=saves.isEmpty()?path:saves.last().file;
        if(Practice::active()){if(file.isEmpty())file=Practice::workFile("Production.rbsbshow");}
        else if(choose||file.isEmpty())file=QFileDialog::getSaveFileName(this,"Save production",suggestedFile(),"RBSB production (*.rbsbshow)");
        if(file.isEmpty())return false;if(!file.endsWith(".rbsbshow",Qt::CaseInsensitive))file+=".rbsbshow";
        const Save next{model,productionState(model),file};
        if(!saves.isEmpty()&&saves.last().file==file){
            if(saves.last().state==next.state)return true;
            if(saves.size()>1)saves.removeLast(); // not begun, so the newer one replaces it
        }
        saves.append(next);if(saves.size()==1)writeNext();
        return true;
    }
    void writeNext(){
        showStatus();
        recovery.startSave(saves.first().file,saves.first().content,this,[this](const QString &error){saveFinished(error);});
    }
    void saveFinished(const QString &error){
        const auto done=saves.takeFirst();
        if(error.isEmpty()){
            // Later edits stay unsaved: only the saved content is compared.
            savedState=done.state;path=done.file;unsaved=false;recoveredSource.clear();recoveredName.clear();
            if(!dirty())clearProtection();
        }else{
            qWarning()<<"Production not saved:"<<error;
            saveError+=(saveError.isEmpty()?"":"\n\n")+error;
            // Saves of the same file would only fail again.
            for(int i=int(saves.size())-1;i>=0;--i)if(saves.at(i).file==done.file)saves.removeAt(i);
        }
        showTitle();showStatus();
        if(!saves.isEmpty()){writeNext();return;}
        // The earlier copy may be older than the file now. Replace it at once.
        if(dirty()&&error.isEmpty())protectedEdits=edits-1;
        if(dirty())protect();
        if(waiting)waiting->quit();
        else if(!saveError.isEmpty())reportSaveFailure();
    }
    // Returns true if the user chose to save somewhere else.
    bool reportSaveFailure(){
        const auto *front=QApplication::activeModalWidget();
        if(saveError.isEmpty())return false;
        if(!waiting&&(exporting||(front&&front!=this))){failureTimer.start(200);return false;}
        const auto error=std::exchange(saveError,{});
        QMessageBox box(QMessageBox::Warning,"Production not saved",error,QMessageBox::Cancel,this);box.setObjectName("productionSaveFailed");
        auto *other=box.addButton("Save As…",QMessageBox::AcceptRole);other->setObjectName("productionSaveElsewhere");box.setDefaultButton(other);box.exec();
        return box.clickedButton()==other&&save(true);
    }
    // For actions that replace, close or export the production. The window
    // keeps responding; false means the save failed and the user was told.
    bool finishSaving(){
        if(waiting)return false; // another action, such as closing, already waits
        for(;;){
            if(!saves.isEmpty()){
                // Most saves end before a notice could be read.
                QElapsedTimer t;t.start();QEventLoop loop;waiting=&loop;
                while(!saves.isEmpty()&&t.elapsed()<250)QApplication::processEvents(QEventLoop::ExcludeUserInputEvents,10);
                if(!saves.isEmpty()){SavingNotice notice(this);notice.show();while(!saves.isEmpty())loop.exec();notice.hide();}
                waiting=nullptr;
            }
            failureTimer.stop();
            if(saveError.isEmpty())return true;
            if(!reportSaveFailure())return false;
        }
    }
    bool discard(){
        stop();if(!finishSaving())return false;
        if(Practice::active()||!dirty())return true; // practice is never kept
        switch(QMessageBox::question(this,"Unsaved production","Save changes to this production?",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save)){
            case QMessageBox::Save:return save()&&finishSaving();case QMessageBox::Discard:return true;default:return false;
        }
    }
    QString playbackText()const{
        auto cost=playback.cost,gaps=playback.gaps;std::sort(cost.begin(),cost.end());std::sort(gaps.begin(),gaps.end());
        const auto at=[](const QVector<double> &v,double part){return v.isEmpty()?0.:v[std::min(int(v.size())-1,int(double(v.size())*part))];};
        const double seconds=std::max(.001,double(playback.passed)/1000),wanted=std::min(30.,model.fps*speed->value()/100.);
        int layerCount=0;for(const auto &s:model.scenes)layerCount+=int(s.layers.size());
        const int late=int(std::count_if(gaps.cbegin(),gaps.cend(),[](double g){return g>50;}));
        return QString("RBSB 3D Text Maker " RBSB_VERSION " — Production Studio playback report\n%1\n\n").arg(graphics.isEmpty()?"Graphics: not reported":graphics)+
            QString("Scenes: %1, layers: %2, %3 frames per second, speed %4%\n").arg(model.scenes.size()).arg(layerCount).arg(model.fps).arg(speed->value())+
            QString("Preview area: %1 × %2 pixels\n\n").arg(PreviewScaler::area(preview).width()).arg(PreviewScaler::area(preview).height())+
            QString("Measured: %1 seconds\n").arg(seconds,0,'f',1)+
            QString("Different frames shown: %1 per second (best possible %2)\n").arg(double(playback.distinct)/seconds,0,'f',1).arg(wanted,0,'f',1)+
            QString("Time to draw a frame: middle %1 ms, 95% within %2 ms, slowest %3 ms\n").arg(at(cost,.5),0,'f',1).arg(at(cost,.95),0,'f',1).arg(at(cost,1),0,'f',1)+
            QString("Time between frames: middle %1 ms, 95% within %2 ms, longest %3 ms\n").arg(at(gaps,.5),0,'f',1).arg(at(gaps,.95),0,'f',1).arg(at(gaps,1),0,'f',1)+
            QString("Late frames (over 50 ms): %1 of %2\n").arg(late).arg(gaps.size())+
            QString("Drawn at: %1 × %2 to %3 × %4 pixels\n\n").arg(playback.least.width()).arg(playback.least.height()).arg(playback.most.width()).arg(playback.most.height())+
            "The preview shows at most 30 frames per second and may lower its resolution while moving. Exports are not affected.\nCreated By Shane BlackbuRn\n";
    }
    void showPlaybackReport(){
        QDialog d(this);d.setObjectName("playbackReport");d.setWindowTitle("Playback report");d.resize(620,400);
        auto *l=new QVBoxLayout(&d);auto *text=new QPlainTextEdit(playbackText());text->setReadOnly(true);text->setObjectName("playbackReportText");l->addWidget(text);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close);auto *copy=buttons->addButton("Copy report",QDialogButtonBox::ActionRole);copy->setObjectName("playbackReportCopy");l->addWidget(buttons);
        connect(copy,&QPushButton::clicked,&d,[text]{QGuiApplication::clipboard()->setText(text->toPlainText());});
        connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);d.exec();
    }
    void load(){
        if(Practice::refused("Opening a production"))return;
        if(!discard())return;const auto name=QFileDialog::getOpenFileName(this,"Open production",path,"RBSB production (*.rbsbshow)");if(name.isEmpty())return;
        Production p;QString error;if(!loadProduction(name,p,error)){warn(error);return;}
        replaceModel(std::move(p),name);
    }
    void motion(bool sceneMotion,bool timeline){
        const auto at=target();if(!sceneMotion&&(!layer()||layer()->locked))return;
        auto a=sceneMotion?scene().environment.animation:layer()->art.animation;
        if(timeline){
            const auto targets=timelineTargets(sceneMotion);
            // The preview draws a copy made now, and never what is selected later.
            // The copy keeps the scene's identity, so cached meshes are used.
            const auto opened=scene();const int index=selectedLayer;
            const bool accepted=editProfessionalTimeline(this,a,targets,[this,opened,index,sceneMotion](const AnimationSettings &draft,int at,QSize size){
                auto s=opened;(sceneMotion?s.environment:s.layers[index].art).animation=draft;
                RasterOptions o;o.size=size;o.meshQuality=0;QString error;return render(s,qRound(at*1000./draft.fps),o,error);
            });
            ++(sceneMotion?sceneTimelines:layerTimelines);if(!accepted)return;
        }else{
            QStringList names{"No motion"};QVector<AnimationSettings> options{AnimationSettings{}};
            for(const auto &p:animationPresets()){
                if(sceneMotion&&(p.settings.scope!=MotionScope::Artwork||animationRequiresGroups(p.settings.mode)))continue;
                if(!sceneMotion&&(animationIsCrawl(p.settings.mode)||p.settings.mode==MotionMode::Shimmer||p.settings.mode==MotionMode::ColourCycle||p.settings.mode==MotionMode::Spotlight))continue;
                names.append(p.name);options.append(p.settings);
            }
            bool ok=false;const auto name=QInputDialog::getItem(this,"Motion template","Choose a motion",names,0,false,&ok);if(!ok)return;a=options[names.indexOf(name)];
        }
        if(!holds(at))return;
        change([&]{if(sceneMotion)scene().environment.animation=a;else layer()->art.animation=a;},false);
    }
    bool exportTo(const QString &target,const AnimationExportOptions &options,QString &error,const AnimationExportProgress &progress={}){
        const auto frozen=model;const auto settings=productionExportSettings(frozen);
        if(!validProduction(frozen,error)||animationExportFrames(settings)!=productionFrameCount(frozen)){if(error.isEmpty())error="Invalid production frame count.";return false;}
        return writeAnimation(target,settings,options,[&](int i,QString &e){return renderProductionFrame(frozen,i,options.raster,render,e);},progress,error);
    }
    void exportMovie(){
        stop();if(!finishSaving())return;
        refreshTimer.stop();settleTimer.stop();AnimationExportDialog d(this,productionExportSettings(model));if(d.exec()!=Accepted){++exportsStopped;return;}
        auto o=d.options();QString target;
        if(o.format==AnimationFormat::PNGSequence){
            auto folder=Practice::active()?QDir::currentPath():QFileDialog::getExistingDirectory(this,"Choose parent folder",QDir::homePath());if(folder.isEmpty())return;
            bool ok=false;auto name=QInputDialog::getText(this,"PNG sequence","New folder name:",QLineEdit::Normal,"RBSB-production-frames",&ok).trimmed();
            if(!ok)return;if(name.isEmpty()||name=="."||name==".."||name.contains('/')||name.contains('\\')){warn("Enter a simple new folder name.");return;}target=QDir(folder).filePath(name);
        }else{
            QFileDialog d(this,"Save production animation",QDir::homePath(),animationFormatFilter(o.format));d.setAcceptMode(QFileDialog::AcceptSave);d.setDefaultSuffix(animationExtension(o.format));
            d.selectFile("RBSB-production."+animationExtension(o.format));if(!Practice::active()&&d.exec()!=Accepted)return;target=Practice::active()?Practice::workFile("RBSB-production."+animationExtension(o.format)):d.selectedFiles().value(0);
        }
        if(!runExport(target,o))return;
        QMessageBox::information(this,"Export complete",Practice::active()?"Production exported successfully.\n\nThis was practice, so the file is deleted when the practice window closes.":"Production exported successfully.");
    }
    // With its progress window. Says what went wrong, but not that it worked.
    bool runExport(const QString &target,const AnimationExportOptions &o){
        exporting=true;QProgressDialog progress("Rendering production…","Cancel",0,productionFrameCount(model),this);progress.setWindowModality(Qt::ApplicationModal);progress.setMinimumDuration(0);progress.setAutoClose(false);progress.show();
        QString error;const bool ok=exportTo(target,o,error,[&](int i,int n,const QString &message){progress.setLabelText(QString("%1\n%2 / %3").arg(message).arg(i).arg(n));progress.setValue(i);QApplication::processEvents();return !progress.wasCanceled();});
        progress.close();exporting=false;++(ok?exports:exportsStopped);queuePreview();
        if(!ok&&error!="Export cancelled.")warn(error);
        return ok;
    }
public:
    std::function<void(QWidget*)> learn;
    LessonState::File fileNow=LessonState::File::None;int exports=0,exportsStopped=0,layerTimelines=0,sceneTimelines=0;
    // Saves a lesson's example in the practice folder, at once.
    void keepExample(){
        const auto file=Practice::workFile("Production.rbsbshow");QString error;
        if(!Practice::active()||!saveProduction(file,model,error)){warn("The example could not be saved. "+error);return;}
        path=file;savedState=productionState(model);unsaved=false;showTitle();
    }
    LessonSurface lessonSurface(){
        LessonSurface s;s.window=this;
        s.state=[this]{
            LessonState now;now.art=initial;now.production=model;now.scene=selectedScene;now.layer=selectedLayer;now.track=keyframes->selectedTrack();now.key=keyframes->selectedKey();
            now.panel=keyframes->opened();now.ofScene=keyframes->ofScene();now.playing=playing;now.shownScene=held?selectedScene:productionSceneAt(model,frame);
            now.moment=held?momentShown():productionTimeIn(model,now.shownScene,frame);now.plays=plays;now.undos=undos;now.redos=redos;
            if(!playing)fileNow=dirty()?LessonState::File::Unsaved:path.isEmpty()?LessonState::File::None:LessonState::File::Saved; // cannot change while it plays
            now.file=fileNow;now.exports=exports;now.stopped=exportsStopped;now.timelines=layerTimelines;now.sceneTimelines=sceneTimelines;now.undoable=!undoStack.isEmpty();now.redoable=!redoStack.isEmpty();now.blending=productionPosition(model,frame).second>=0;return now;
        };
        s.load=[this](const LessonState &before,const LessonState &now){
            replaceModel(before.production,{});if(before.file==LessonState::File::Saved)keepExample();
            if(productionState(before.production)!=productionState(now.production))change([&]{model=now.production;});
            if(now.file==LessonState::File::Unsaved){unsaved=true;showTitle();}
            if(now.file==LessonState::File::Saved&&dirty()){unsaved=false;keepExample();}
            else if(now.file==LessonState::File::Saved&&path.isEmpty())keepExample();
            selectedScene=now.scene;selectedLayer=now.layer;endGesture();sync();keyframes->showLesson(now.panel,now.ofScene,now.track,now.key);
            if(now.moment>0)place(now.moment);else{pause();held=false;frame=productionSceneFrame(model,selectedScene);if(!selectedScene)frame=0;sync();}
            if(now.timelines>before.timelines)++layerTimelines; // Do it for me
            if(now.exports>before.exports){ // Do it for me: small and quick, as the step says
                AnimationExportOptions o;o.raster.size={854,480};o.raster.meshQuality=int(MeshQuality::Preview);o.raster.antialias=true;o.raster.fit=true;runExport(Practice::workFile("RBSB-production.mp4"),o);
            }
        };
        s.act=[this](const QString &action){
            if(action=="undo")history(true);
            else if(action=="redo")history(false);
            else if(action=="stop")pause();
            else if(action=="play"){pause();frame=0;held=false;startPlaying();}
        };
        s.find=[this](const QString &name)->std::pair<QWidget*,QRect>{
            const int n=name.section(':',1).toInt();
            if(name.startsWith("key:"))return {keyframes->opened()?keyframes->keys():nullptr,keyframes->keyArea(0,n)};
            if(name.startsWith("lastkey:"))return {keyframes->opened()?keyframes->keys():nullptr,keyframes->keyArea(-1,n)};
            if(name.startsWith("ruler:"))return {keyframes->opened()?keyframes->keys():nullptr,keyframes->momentArea(n)};
            QListWidget *list=name.startsWith("scene:")?static_cast<QListWidget*>(scenes):name.startsWith("layer:")?static_cast<QListWidget*>(layers):nullptr;
            if(list){auto *item=list->item(name=="layer:new"?list->count()-1:n);return {item?list->viewport():nullptr,item?list->visualItemRect(item):QRect()};}
            auto *w=findChild<QWidget*>(name);if(!w)return {};
            // The middle of the picture is enough to point at.
            return {w,w==preview?w->rect().adjusted(w->width()/4,w->height()/4,-w->width()/4,-w->height()/4):w->rect()};
        };
        s.busy=QStringList{"productionProperties","productionPreview","keyframesPanel","productionScenes"};return s;
    }
    Studio(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,const QString &protectionRoot,const QString &graphicsName={}):QDialog(parent),model(newProduction(source)),initial(source),render(renderer),graphics(graphicsName),recovery(protectionRoot),recoveryTimer(this){
        setWindowTitle("Production Studio");setObjectName("productionStudio");resize(1280,820);setMinimumSize(1040,660);
        auto *root=new QVBoxLayout(this);root->setContentsMargins(6,6,6,6);root->setSpacing(6);auto *bar=new QHBoxLayout;root->addLayout(bar);
        auto *fileMenu=menu("File",bar,"productionFileMenu");
        command(fileMenu,"New","productionNew",[&]{if(!Practice::refused("New")&&discard())replaceModel(newProduction(initial),{});});
        command(fileMenu,"Open…","productionOpen",[&]{load();});fileMenu->addSeparator();
        command(fileMenu,"Save\tCtrl+S","productionSaveMenu",[&]{save();}); // the button owns the key
        command(fileMenu,"Save as…","productionSaveAs",[&]{if(!Practice::refused("Save as"))save(true);});fileMenu->addSeparator();
        command(fileMenu,"Recovery && backups…","productionRecovery",[&]{browseRecovery();});
        button("Save",bar,[&]{save();},"productionSave")->setShortcut(QKeySequence::Save);
        undo=button("Undo",bar,[&]{history(true);},"productionUndo");undo->setShortcut(QKeySequence::Undo);redo=button("Redo",bar,[&]{history(false);},"productionRedo");redo->setShortcut(QKeySequence("Ctrl+Shift+Z"));auto *redoAlternate=new QShortcut(QKeySequence("Ctrl+Y"),this);connect(redoAlternate,&QShortcut::activated,this,[&]{history(false);});
        bar->addStretch();button("Learn",bar,[&]{if(!Practice::refused("Another lesson")&&learn)learn(this);},"productionLearn")->setToolTip("Guided lessons in a separate practice window");
        exportButton=button("Export production…",bar,[&]{exportMovie();},"exportProduction");
        auto *split=new QSplitter;split->setChildrenCollapsible(false);root->addWidget(split,1);

        // Layers of the selected scene.
        auto *left=new QWidget;left->setMinimumWidth(182);left->setMaximumWidth(320);auto *leftLayout=new QVBoxLayout(left);leftLayout->setContentsMargins(0,0,0,0);split->addWidget(left);
        auto *layerBar=new QHBoxLayout;leftLayout->addLayout(layerBar);auto *layerHeading=new QLabel("<b>Layers</b>");layerBar->addWidget(layerHeading);layerBar->addStretch();
        layers=new LayerList;layers->setObjectName("productionLayers");layers->setAccessibleName("Layers in the selected scene");leftLayout->addWidget(layers,1);
        auto *addMenu=menu("+ Add",layerBar,"productionAddMenu","Add a layer");
        command(addMenu,"Text","addText",[&]{NativeProject a=initial;a.geometry.design=DesignSettings{};a.animation=AnimationSettings{};setProductionText(a,"New text");appendLayer(a,"Text",true);});
        command(addMenu,"SVG…","addSvg",[&]{importSvg();});
        command(addMenu,"Artwork…","addArtwork",[&]{importArtwork();});
        command(addMenu,"Current designer artwork","addDesignerArtwork",[&]{appendLayer(initial,"Designer artwork");});
        auto *layerMenu=menu("⋯",layerBar,"productionLayerMenu","Selected layer");
        layerRename=command(layerMenu,layers,"Rename","renameLayer",Qt::Key_F2,[&]{showSelected();rename(layerSection,layerName);});
        layerCopy=command(layerMenu,layers,"Copy","copyLayer",Qt::CTRL|Qt::Key_D,[&]{if(layer()&&scene().layers.size()<ProductionMaxLayers)change([&]{auto l=*layer();l.name=(l.name+" copy").left(128);l.locked=false;scene().layers.insert(selectedLayer+1,l);++selectedLayer;},true);});
        layerDelete=command(layerMenu,layers,"Delete","deleteLayer",QKeySequence::Delete,[&]{if(layer()&&!layer()->locked)change([&]{scene().layers.removeAt(selectedLayer);selectedLayer=std::min(selectedLayer,int(scene().layers.size())-1);},true);});layerMenu->addSeparator();
        layerUp=command(layerMenu,layers,"Move up","layerUp",Qt::ALT|Qt::Key_Up,[&]{moveLayer(selectedLayer,selectedLayer-1);});
        layerDown=command(layerMenu,layers,"Move down","layerDown",Qt::ALT|Qt::Key_Down,[&]{moveLayer(selectedLayer,selectedLayer+1);});layerMenu->addSeparator();
        visible=command(layerMenu,"Visible","layerVisible",[]{});visible->setCheckable(true);locked=command(layerMenu,"Locked","layerLocked",[]{});locked->setCheckable(true);layerMenu->addSeparator();
        layerSave=command(layerMenu,"Save artwork…","saveLayerArtwork",[&]{saveLayer();});
        layers->setContextMenuPolicy(Qt::CustomContextMenu);connect(layers,&QWidget::customContextMenuRequested,this,[this,layerMenu](const QPoint &at){if(layers->itemAt(at))layerMenu->popup(layers->viewport()->mapToGlobal(at));});
        layers->moved=[&](int from,int to){moveLayer(from,to);};
        layers->toggleVisible=[&](int i){change([&]{auto &l=scene().layers[i];l.visible=!l.visible;});};
        layers->toggleLocked=[&](int i){change([&]{auto &l=scene().layers[i];l.locked=!l.locked;});};

        preview=new QLabel;preview->setObjectName("productionPreview");preview->setAlignment(Qt::AlignCenter);preview->setMinimumSize(400,225);preview->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);preview->setStyleSheet("background:#080a0d;color:#d8e5e9;border:1px solid #344554;");split->addWidget(preview);

        // Properties, in sections that fold away.
        properties=new QScrollArea;properties->setObjectName("productionProperties");properties->setWidgetResizable(true);properties->setFrameShape(QFrame::NoFrame);properties->setMaximumWidth(440);properties->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);split->addWidget(properties);
        auto *right=new QWidget;properties->setWidget(right);auto *rightLayout=new QVBoxLayout(right);rightLayout->setContentsMargins(2,0,4,0);rightLayout->setSpacing(4);
        const auto section=[&](const QString &id,const QString &heading,bool open){auto *s=new Section(id,heading,open);rightLayout->addWidget(s);return s;};
        const auto form=[](QWidget *w){auto *f=new QFormLayout(w);f->setContentsMargins(0,2,0,6);return f;};
        keySection=section("Keyframe","Keyframe",true);
        layerSection=section("Layer","Layer",true);layerInspector=layerSection->contents();auto *of=form(layerInspector);
        layerName=new QLineEdit;layerName->setObjectName("layerName");layerName->setMaxLength(128);of->addRow("Name",layerName);
        auto *grid=new QGridLayout;grid->setHorizontalSpacing(4);grid->setVerticalSpacing(2);of->addRow(grid);
        const char *labels[]={"Position X","Position Y","Position Z","Width","Height","Depth","Rotate X","Rotate Y","Rotate Z"};const char *groups[]={"Position","Size","Rotate"};
        for(int i=0;i<9;++i){
            auto *b=new QSpinBox;b->setRange(i<3?-500:i<6?5:-720,i<3?500:i<6?400:720);b->setSuffix(i<6?"%":"°");b->setKeyboardTracking(false);
            b->setObjectName(QString("objectTransform%1").arg(i));b->setAccessibleName(labels[i]);b->setToolTip(labels[i]);transform[size_t(i)]=b;
            const int row=i/3*2,column=i%3+1;
            if(!(i%3))grid->addWidget(new QLabel(groups[i/3]),row+1,0);
            auto *heading=new QLabel(i/3==1?labels[i]:QString(labels[i]).right(1));heading->setForegroundRole(QPalette::PlaceholderText);grid->addWidget(heading,row,column);
            grid->addWidget(b,row+1,column);grid->setColumnStretch(column,1);
        }
        auto *textRow=new QHBoxLayout;of->addRow(textRow);
        button("Text…",textRow,[&]{editText();},"layerText");
        button("Font…",textRow,[&]{editFont();},"layerFont");
        button("Colour…",textRow,[&]{editColour();},"layerColour");
        auto *layerMotion=new QHBoxLayout;of->addRow(layerMotion);button("Motion…",layerMotion,[&]{motion(false,false);},"layerMotion");button("Timeline / Keyframes…",layerMotion,[&]{motion(false,true);},"layerTimeline")->setToolTip("Move this layer over time with keyframes (◆), in a window of its own.\nKeyframes below Play shows the same ones here.");

        sceneSection=section("Scene","Scene",true);auto *sf=form(sceneSection->contents());
        sceneName=new QLineEdit;sceneName->setObjectName("sceneName");sceneName->setMaxLength(128);sf->addRow("Name",sceneName);duration=spin(sf,"Length",250,60000," ms");duration->setObjectName("sceneDuration");duration->setSingleStep(250);
        transition=new QComboBox;transition->setObjectName("sceneTransition");transition->addItems({"Cut","Crossfade","Fade through black","Slide left"});sf->addRow("To next scene",transition);transitionDuration=spin(sf,"Overlap",0,30000," ms");transitionDuration->setObjectName("sceneOverlap");transitionDuration->setSingleStep(250);
        auto *sceneMotion=new QHBoxLayout;sf->addRow(sceneMotion);button("Motion…",sceneMotion,[&]{motion(true,false);},"sceneMotion");button("Timeline / Keyframes…",sceneMotion,[&]{motion(true,true);},"sceneTimeline")->setToolTip("Move the camera, the lights or the whole scene over time with keyframes (◆)");
        auto *cf=form(section("Camera","Camera",false)->contents());
        for(int i=0;i<3;++i)camera[size_t(i)]=spin(cf,QString("Camera %1").arg(QChar(ushort('X'+i))),-180,180,"°");
        for(int i=0;i<3;++i)camera[size_t(i)]->setObjectName(QString("cameraAngle%1").arg(i));
        zoom=spin(cf,"Stage zoom",30,400,"%");zoom->setObjectName("cameraZoom");
        auto *ef=form(section("Effects","Shadows and effects",false)->contents());
        shadows=new QCheckBox("Cast shadows");reflection=new QCheckBox("Floor reflection");ao=new QCheckBox("Ambient occlusion");shadows->setObjectName("castShadows");reflection->setObjectName("floorReflection");ao->setObjectName("ambientOcclusion");ef->addRow(shadows);ef->addRow(reflection);ef->addRow(ao);
        auto *pf=form(section("Production","Production",false)->contents());fps=spin(pf,"Frames per second",1,60);fps->setObjectName("productionFps");
        rightLayout->addStretch();split->setStretchFactor(0,0);split->setStretchFactor(1,1);split->setStretchFactor(2,0);
        auto *transport=new QHBoxLayout;root->addLayout(transport);button("Restart",transport,[&]{pause();frame=0;scrub->setValue(0);follow();queuePreview();},"productionRestart");
        play=button("Play",transport,[&]{if(playing)stop();else startPlaying();},"productionPlay");
        loop=new QCheckBox("Loop");loop->setChecked(true);transport->addWidget(loop);
        transport->addWidget(new QLabel("Speed"));speed=new QSpinBox;speed->setRange(25,200);speed->setValue(100);speed->setSingleStep(25);speed->setSuffix("%");speed->setAccessibleName("Playback speed");transport->addWidget(speed);
        scrub=new QSlider(Qt::Horizontal);scrub->setObjectName("productionScrub");scrub->setAccessibleName("Position");transport->addWidget(scrub,1);
        timeLabel=new QLabel;timeLabel->setObjectName("productionTime");transport->addWidget(timeLabel);
        auto *more=menu("⋯",transport,"productionMoreMenu","More playback options");more->setToolTipsVisible(true);
        command(more,"Playback report…","productionPlaybackReport",[&]{pause();frame=0;startPlaying();reportTimer.start(10000);})->setToolTip("Plays the production for 10 seconds, then shows how smoothly it ran. Press Pause to stop.");

        // The keyframes of what is selected.
        KeyframePanel::Host host;host.ready=[&]{showSelected();};host.edit=[&](const auto &fn,const void *control){editKeyframes(fn,control);};
        host.draft=[&](const AnimationSettings *a){
            if(!a||!keyedAnimation()){draft.reset();queuePreview();return;}
            draft=model;auto &s=draft->scenes[selectedScene];(keyframes->ofScene()?s.environment:s.layers[selectedLayer].art).animation=*a;queuePreview();
        };
        host.place=[&](double ms){place(ms);};host.moment=[&]{return momentShown();};
        host.guard=[&]{const auto at=target();const bool ofScene=keyframes->ofScene();return [this,at,ofScene]{return ofScene==keyframes->ofScene()&&holds(at);};};
        host.timeline=[&]{motion(keyframes->ofScene(),true);};host.changed=[&]{showKeyframes();};host.warn=[&](const QString &text){warn(text);};
        keyframes=new KeyframePanel(host,keySection->contents());root->addWidget(keyframes);

        // Wide enough for every section, folded or not, next to the scroll bar.
        int widest=0;for(const char *id:{"Keyframe","Layer","Scene","Camera","Effects","Production"}){auto *w=right->findChild<QWidget*>(QString("section%1Body").arg(id));w->ensurePolished();for(auto *c:w->findChildren<QWidget*>())c->ensurePolished();w->layout()->activate();widest=std::max(widest,w->layout()->minimumSize().width());}
        properties->setMinimumWidth(widest+6+properties->verticalScrollBar()->sizeHint().width());
        split->setSizes({182,1280,properties->minimumWidth()});
        // Scenes in order, with what comes between them.
        auto *stripRow=new QHBoxLayout;root->addLayout(stripRow);scenes=new SceneStrip;scenes->setObjectName("productionScenes");scenes->setAccessibleName("Scenes");stripRow->addWidget(scenes,1,Qt::AlignTop);
        button("+ Scene",stripRow,[&]{stop();newScene(false);},"addScene");
        auto *sceneMenu=menu("⋯",stripRow,"productionSceneMenu","Selected scene");
        sceneRename=command(sceneMenu,scenes,"Rename","renameScene",Qt::Key_F2,[&]{stop();rename(sceneSection,sceneName);});
        sceneCopy=command(sceneMenu,scenes,"Copy","copyScene",Qt::CTRL|Qt::Key_D,[&]{stop();newScene(true);});
        sceneDelete=command(sceneMenu,scenes,"Delete","deleteScene",QKeySequence::Delete,[&]{stop();if(model.scenes.size()>1)change([&]{model.scenes.removeAt(selectedScene);selectedScene=std::min(selectedScene,int(model.scenes.size())-1);selectedLayer=0;});});sceneMenu->addSeparator();
        sceneLeft=command(sceneMenu,scenes,"Move left","sceneUp",Qt::ALT|Qt::Key_Left,[&]{stop();moveScene(selectedScene,selectedScene-1);});
        sceneRight=command(sceneMenu,scenes,"Move right","sceneDown",Qt::ALT|Qt::Key_Right,[&]{stop();moveScene(selectedScene,selectedScene+1);});
        // While playing, the strip highlights the scene shown, which need not be
        // the selected one. Its commands and a click act on what is highlighted.
        connect(sceneMenu,&QMenu::aboutToShow,this,[&]{stop();});
        // Layer commands and properties act on the selected scene, so they show
        // it: playback must not end, and select another, while they are in use.
        for(auto *m:{addMenu,layerMenu})connect(m,&QMenu::aboutToShow,this,[&]{showSelected();});
        connect(qApp,&QApplication::focusChanged,this,[&](QWidget *,QWidget *now){if(playing&&editing(now))showSelected();});
        connect(scenes,&QListWidget::itemPressed,this,[&](QListWidgetItem *i){if(playing)selectScene(scenes->row(i));});
        scenes->setContextMenuPolicy(Qt::CustomContextMenu);connect(scenes,&QWidget::customContextMenuRequested,this,[this,sceneMenu](const QPoint &at){if(scenes->itemAt(at))sceneMenu->popup(scenes->viewport()->mapToGlobal(at));});
        scenes->moved=[&](int from,int to){moveScene(from,to);};
        auto *statusRow=new QHBoxLayout;root->addLayout(statusRow);status=new QLabel;statusRow->addWidget(status);statusRow->addStretch();
        recoveryStatus=new QLabel;recoveryStatus->setObjectName("productionRecoveryStatus");statusRow->addWidget(recoveryStatus);
        // Return in a field must not press a button, and no button is special.
        for(auto *b:findChildren<QPushButton*>())b->setAutoDefault(false);

        connect(scenes,&QListWidget::currentRowChanged,this,[&](int i){if(!syncing&&i>=0)selectScene(i);});
        connect(layers,&QListWidget::currentRowChanged,this,[&](int i){if(syncing)return;endGesture();showSelected();selectedLayer=i;sync();});
        connect(sceneName,&QLineEdit::editingFinished,this,[&]{auto n=sceneName->text().trimmed();if(!syncing&&!n.isEmpty()&&n!=scene().name)change([&]{scene().name=n;});});
        connect(layerName,&QLineEdit::editingFinished,this,[&]{auto n=layerName->text().trimmed();if(!syncing&&layer()&&!n.isEmpty()&&n!=layer()->name)layerChange([&](auto &l){l.name=n;});});
        connect(duration,&QSpinBox::valueChanged,this,[&](int v){if(syncing)return;int total=v;for(int i=0;i<model.scenes.size();++i)if(i!=selectedScene)total+=model.scenes[i].durationMs;if(total>ProductionMaxDurationMs){sync();warn("Combined scene duration is limited to 60 seconds.");return;}change([&]{scene().durationMs=v;},false,true,duration);});
        connect(transition,&QComboBox::currentIndexChanged,this,[&](int v){change([&]{scene().transition=SceneTransition(v);if(v&&scene().transitionMs==0)scene().transitionMs=500;});});
        connect(transitionDuration,&QSpinBox::valueChanged,this,[&](int v){change([&]{scene().transitionMs=v;},false,true,transitionDuration);});
        connect(fps,&QSpinBox::valueChanged,this,[&](int v){change([&]{model.fps=v;},false,true,fps);});
        connect(zoom,&QSpinBox::valueChanged,this,[&](int v){change([&]{scene().environment.zoom=v/100.f;},false,true,zoom);});
        for(int i=0;i<3;++i)connect(camera[size_t(i)],&QSpinBox::valueChanged,this,[&,i](int v){change([&]{scene().environment.angles[i]=v;},false,true,camera[size_t(i)]);});
        connect(shadows,&QCheckBox::toggled,this,[&](bool b){change([&]{scene().environment.lighting.shadows.enabled=b;});});
        connect(reflection,&QCheckBox::toggled,this,[&](bool b){change([&]{scene().environment.lighting.reflection.enabled=b;});});
        connect(ao,&QCheckBox::toggled,this,[&](bool b){change([&]{scene().environment.lighting.occlusion.enabled=b;});});
        connect(visible,&QAction::toggled,this,[&](bool b){if(layer())change([&]{layer()->visible=b;});});
        connect(locked,&QAction::toggled,this,[&](bool b){if(layer())change([&]{layer()->locked=b;});});
        for(int i=0;i<9;++i)connect(transform[size_t(i)],&QSpinBox::valueChanged,this,[&,i](int v){layerChange([&](auto &l){auto &t=l.transform;int *fields[]={&t.x,&t.y,&t.z,&t.width,&t.height,&t.depth,&t.rx,&t.ry,&t.rz};*fields[i]=v;},false,transform[size_t(i)]);});
        connect(scrub,&QSlider::valueChanged,this,[&](int v){if(syncing)return;frame=v;if(playing){origin=frame;elapsed.restart();}else follow();showPosition();queuePreview();});
        connect(speed,&QSpinBox::valueChanged,this,[&]{if(playing){origin=frame;elapsed.restart();}});
        connect(&timer,&QTimer::timeout,this,[&]{const qint64 next=origin+elapsed.elapsed()*model.fps*speed->value()/100000;const int count=productionFrameCount(model);
            if(next>=count&&!loop->isChecked()&&!reportTimer.isActive()){frame=count-1;stop();}else frame=int(next%count);
            {QSignalBlocker block(scrub);scrub->setValue(frame);}display(playing);
        });
        refreshTimer.setSingleShot(true);connect(&refreshTimer,&QTimer::timeout,this,[&]{display(playing||scaler.draftFirst());});
        settleTimer.setSingleShot(true);connect(&settleTimer,&QTimer::timeout,this,[&]{if(!playing)display();});
        pictureTimer.setSingleShot(true);connect(&pictureTimer,&QTimer::timeout,this,[&]{drawPicture();});
        failureTimer.setSingleShot(true);connect(&failureTimer,&QTimer::timeout,this,[&]{reportSaveFailure();});
        reportTimer.setSingleShot(true);connect(&reportTimer,&QTimer::timeout,this,[&]{stop();showPlaybackReport();});
        preview->installEventFilter(this);
        recoveryTimer.setObjectName("productionRecoveryTimer");connect(&recoveryTimer,&QTimer::timeout,this,[&]{protect();});recoveryTimer.start(30000);
        savedState=productionState(model);clearProtection();sync();
    }
    // Opens a protection copy as unsaved work. The old crash copy is removed
    // only after this session has written its own.
    bool restore(const RecoveryEntry &entry){
        Production p;QString error;std::unique_ptr<QLockFile> claim;
        if(!recovery.read(entry,p,claim,error)){warn("This copy could not be opened: "+error);return false;}
        replaceModel(std::move(p),{});
        savedState.clear();unsaved=true;recoveredSource=entry.source;recoveredName=entry.name;++edits;sync();
        if(!recovery.snapshot(model,recoveredSource,recoveredName,error)){
            copyFailed(error);warn("The production is open, but a new recovery copy could not be written. The original copy remains; use Save as now.");return true;
        }
        protectedEdits=edits;copyWritten();
        if(!entry.backup&&!recovery.remove(entry,claim,error))warn(error);
        return true;
    }
    bool eventFilter(QObject *object,QEvent *event)override{
        if(object==preview&&event->type()==QEvent::Resize)queuePreview();
        return QDialog::eventFilter(object,event);
    }
    void resizeEvent(QResizeEvent *e)override{QDialog::resizeEvent(e);keyframes->fit(height());}
    void showEvent(QShowEvent *e)override{
        QDialog::showEvent(e);
        // Another monitor can have a different scaling.
        if(windowHandle())connect(windowHandle(),&QWindow::screenChanged,this,&Studio::queuePreview,Qt::UniqueConnection);
    }
    // Escape is easily pressed once too often: it does not end a lesson.
    void reject()override{if(!Practice::active()&&!exporting&&discard()){clearProtection();QDialog::reject();}}
    void closeEvent(QCloseEvent *e)override{if(exporting||!discard()){e->ignore();return;}clearProtection();e->accept();QDialog::reject();}
    bool selfTest(const QString &folder){
        // Extended checklist: drives the actual controls and dialogs.
        const auto at=[&](const QString &name){return QDir(folder).absoluteFilePath(name);};
        auto fail=[](const QString &what){qCritical()<<"CHECKLIST FAIL:"<<what;return false;};
        auto pass=[](const QString &what){qInfo()<<"CHECKLIST PASS:"<<what;};
        auto click=[&](const char *name){
            if(auto *a=findChild<QAction*>(name)){if(!a->isEnabled())return false;a->trigger();return true;} // in a menu
            auto *b=findChild<QPushButton*>(name);if(!b||!b->isEnabled())return false;b->click();return true;
        };
        auto pauseRefresh=[&]{refreshTimer.stop();settleTimer.stop();pictureTimer.stop();};
        auto paint=[&](const ProductionScene &s,int ms=0){RasterOptions o;o.size={640,360};o.meshQuality=0;QString error;auto im=render(s,ms,o,error);if(!error.isEmpty())qWarning()<<error;return im;};
        auto layerBytes=[&](const ProductionLayer &l){Production p;auto s=newProductionScene(initial,"Isolation");s.layers.append(l);p.scenes.append(s);return encodeProduction(p);};
        auto modal=[&](const std::function<void()> &action,const QVector<std::function<bool(QDialog*)>> &handlers){
            int handled=0;bool ok=true;QPointer<QDialog> previous;QElapsedTimer limit,open;limit.start();open.start();QTimer driver;
            connect(&driver,&QTimer::timeout,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d==this)return;
                if(d==previous){
                    // Never hang on a dialog that did not accept its input.
                    if(open.elapsed()>15000){qCritical()<<"CHECKLIST: dialog did not close:"<<d->windowTitle();ok=false;d->reject();}
                    return;
                }
                if(qobject_cast<QProgressDialog*>(d))return; // exporter has its own progress and cancellation
                previous=d;open.restart();
                if(handled>=handlers.size()||limit.elapsed()>60000){ok=false;d->reject();return;}
                if(!handlers[handled++](d)){ok=false;d->reject();}
            });
            driver.start(20);action();driver.stop();
            return ok&&handled==handlers.size();
        };
        const auto fileDialog=[&](const QString &filename){return [filename](QDialog *d){
            auto *f=qobject_cast<QFileDialog*>(d);if(!f)return false;
            // Type the path as a user would. QFileDialog::selectFile() silently
            // ignores the name while this field has focus, which depends on
            // window activation timing and made the checklist unreliable.
            auto *name=f->findChild<QLineEdit*>("fileNameEdit");if(!name)return false;
            name->setText(filename);return QMetaObject::invokeMethod(f,"accept",Qt::QueuedConnection);
        };};
        const auto motionDialog=[](const QString &label){return [label](QDialog *d){
            auto *in=qobject_cast<QInputDialog*>(d);if(!in||in->windowTitle()!="Motion template"||!in->comboBoxItems().contains(label))return false;
            in->setTextValue(label);in->accept();return true;
        };};
        qApp->setAttribute(Qt::AA_DontUseNativeDialogs,true);
        // A stable GUI fixture with actual text and an original, asymmetric SVG.
        if(!click("addText")||scene().layers.size()!=2)return fail("add text control");
        auto svgPath=at("checklist-shape.svg");
        {QFile f(svgPath);if(!f.open(QIODevice::WriteOnly)||f.write("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 70'><path d='M 0 0 L 100 0 L 100 35 L 65 35 L 65 70 L 0 70 Z'/></svg>")<0)return fail("SVG fixture");}
        if(!modal([&]{click("addSvg");},{fileDialog(svgPath)})||scene().layers.size()!=3||
           !layer()->art.geometry.design.customShape.valid())return fail("SVG file chooser/import");
        pass("add independent text and SVG via actual controls");
        // Test UI controls with the actual renderer, and verify that a background
        // layer is byte-for-byte identical while the selected object is edited.
        camera[0]->setValue(14);camera[1]->setValue(-18);pauseRefresh();
        const auto untouched=layerBytes(scene().layers[0]);
        const auto textUntouched=layerBytes(scene().layers[1]);
        if(untouched.isEmpty()||textUntouched.isEmpty())return fail("fixture serialization");
        const int values[]={55,-20,65,80,65,150,24,-31,43};
        const char *labels[]={"position X","position Y","position Z","width","height","depth","rotate X","rotate Y","rotate Z"};
        auto selectedImage=[&]{auto s=scene();for(int k=0;k<s.layers.size();++k)s.layers[k].visible=(k==selectedLayer);return paint(s);};
        auto otherImage=[&]{auto s=scene();s.layers[selectedLayer].visible=false;return paint(s);};
        auto previousImage=selectedImage();const auto others=otherImage();
        if(previousImage.isNull()||others.isNull())return fail("initial graphics");
        for(int k=0;k<9;++k){
            transform[size_t(k)]->setValue(values[k]);pauseRefresh();
            const auto &t=layer()->transform;const int actual[]={t.x,t.y,t.z,t.width,t.height,t.depth,t.rx,t.ry,t.rz};
            const auto changed=selectedImage();
            if(actual[k]!=values[k]||changed.isNull()||changed==previousImage||layerBytes(scene().layers[0])!=untouched||
               layerBytes(scene().layers[1])!=textUntouched||otherImage()!=others)return fail(QString("independent %1").arg(labels[k]));
            previousImage=changed;pass(QString("independent %1 changes rendered pixels but not other layers").arg(labels[k]));
        }
        // Real hide and copy/delete, locked edits/deletion protection, order and undo/redo.
        visible->setChecked(false);pauseRefresh();if(layer()->visible||paint(scene())!=others)return fail("hide control");
        visible->setChecked(true);pauseRefresh();
        const auto beforeLock=layerBytes(*layer());
        locked->setChecked(true);const auto lockedBytes=layerBytes(*layer());if(layerInspector->isEnabled())return fail("lock did not disable inspector");
        const int count=scene().layers.size();transform[0]->setValue(-77);click("deleteLayer");pauseRefresh();
        if(scene().layers.size()!=count||layerBytes(*layer())!=lockedBytes)return fail("lock did not protect object");
        locked->setChecked(false);if(layerBytes(*layer())!=beforeLock)return fail("lock toggle changed other properties");
        if(!click("copyLayer")||scene().layers.size()!=4||layer()->name!="checklist-shape copy")return fail("copy layer");
        if(!click("layerUp")||selectedLayer!=2||layer()->name!="checklist-shape copy")return fail("layer reorder up");
        if(!click("layerDown")||selectedLayer!=3)return fail("layer reorder down");
        if(!click("deleteLayer")||scene().layers.size()!=3)return fail("delete copy");
        undo->click();if(scene().layers.size()!=4)return fail("undo deletion");
        redo->click();if(scene().layers.size()!=3)return fail("redo deletion");
        pass("hide/show, lock, copy, reorder, delete, undo/redo");
        // Pick different actual animation presets through both layer selectors.
        layers->setCurrentRow(0);
        if(!modal([&]{click("layerMotion");},{motionDialog("Classic turntable")})||layer()->art.animation.mode!=MotionMode::RotateY)return fail("first layer motion dialog");
        layers->setCurrentRow(1);
        if(!modal([&]{click("layerMotion");},{motionDialog("Vertical roll")})||layer()->art.animation.mode!=MotionMode::RotateX||
           scene().layers[0].art.animation.mode!=MotionMode::RotateY||scene().layers[2].art.animation.mode!=MotionMode::None)return fail("second independent layer motion");
        if(!modal([&]{click("sceneMotion");},{motionDialog("Horizontal showcase")})||scene().environment.animation.mode!=MotionMode::SwingY)return fail("scene motion dialog");
        auto still=paint(scene(),0),moving=paint(scene(),900);
        if(still.isNull()||moving.isNull()||moving==still)return fail("animation did not render");
        pass("two independent layer animations and shared camera motion");
        // Two distinctly different scenes; duplicate/reorder/delete a temporary third.
        duration->setValue(1000);fps->setValue(8);
        if(!click("addScene")||model.scenes.size()!=2||!scene().layers.isEmpty())return fail("new scene");
        duration->setValue(1000);if(!click("addText")||scene().layers.size()!=1)return fail("add second scene artwork");
        if(!click("copyScene")||model.scenes.size()!=3||scene().layers.size()!=1)return fail("copy scene");
        if(!click("sceneUp")||selectedScene!=1||!click("sceneDown")||selectedScene!=2||!click("deleteScene")||model.scenes.size()!=2)return fail("scene reorder/delete");
        scenes->setCurrentRow(0);pauseRefresh();
        RasterOptions o;o.size={640,360};o.meshQuality=0;QString error;
        for(int mode=0;mode<4;++mode){
            transition->setCurrentIndex(mode);transitionDuration->setValue(500);pauseRefresh();
            const int total=productionFrameCount(model);const auto pos=productionPosition(model,6);
            if(total!=(mode?12:16)||pos.first!=0||(mode?pos.second!=1:pos.second!=-1))return fail("transition overlap timing");
            auto blended=renderProductionFrame(model,6,o,render,error);
            if(blended.isNull()||!blended.save(at(QString("checklist-transition-%1.png").arg(mode))))return fail("transition real render "+error);
            if(mode){
                auto first=paint(model.scenes[pos.first],pos.firstMs),second=paint(model.scenes[pos.second],pos.secondMs);
                if(first.isNull()||second.isNull()||blended!=transitionImage(first,second,pos.blend,SceneTransition(mode)))return fail("transition frame did not match expected blend");
            }
            pass(QString("transition %1").arg(transition->currentText()));
        }
        // Test playback using real elapsed time and the actual timer slot;
        // avoid relying on hardware-specific rendering speed or timing sleeps.
        transition->setCurrentIndex(int(SceneTransition::Crossfade));pauseRefresh();
        const auto tick=[&](qint64 milliseconds){
            // real elapsed timer remains in use; let it run for requested time without
            // processing events, then invoke actual transport timeout synchronously.
            QThread::msleep(static_cast<unsigned long>(milliseconds));
            return QMetaObject::invokeMethod(&timer,"timeout",Qt::DirectConnection);
        };
        if(!click("productionRestart")||frame!=0||playing||scrub->value()!=0)return fail("restart control");
        loop->setChecked(false);speed->setValue(100);if(!click("productionPlay")||!playing||!tick(300)||frame<2||frame>5)return fail("play at normal speed");
        play->click();const int pausedFrame=frame;if(playing||timer.isActive()||pausedFrame!=scrub->value())return fail("pause state");
        if(!click("productionRestart")||frame!=0)return fail("second restart");
        speed->setValue(200);click("productionPlay");if(!tick(300)||frame<4)return fail("double speed");
        play->click();click("productionRestart");speed->setValue(100);loop->setChecked(false);scrub->setValue(scrub->maximum()-1);play->click();
        if(!tick(400)||playing||frame!=scrub->maximum())return fail("non-loop playback ends");
        click("productionRestart");loop->setChecked(true);scrub->setValue(scrub->maximum()-1);play->click();
        if(!tick(400)||!playing||frame>=scrub->maximum()-1)return fail("loop wraps");
        play->click();scrub->setValue(5);display();if(frame!=5||preview->pixmap().isNull())return fail("scrub preview");
        pass("play, pause, restart, loop, end, scrub and speed");
        // Save and reopen using the actual file dialogs; ensure imported SVG remains
        // embedded after deleting its external source.
        const auto savedBytes=encodeProduction(model);const auto project=at("checklist.rbsbshow");
        if(!modal([&]{click("productionSave");},{fileDialog(project)})||!finishSaving()||dirty()||!QFileInfo(project).isFile())return fail("save dialog");
        if(!QFile::remove(svgPath))return fail("remove source fixture");
        transform[0]->setValue(12);
        if(!modal([&]{click("productionOpen");},{[](QDialog *d){auto *m=qobject_cast<QMessageBox*>(d);if(!m||!m->button(QMessageBox::Discard))return false;m->button(QMessageBox::Discard)->click();return true;},fileDialog(project)})||
           dirty()||encodeProduction(model)!=savedBytes)return fail("open dialog restores all editable data");
        pass("save/open with embedded SVG, transforms, motion and scenes");
        // Full MP4 interaction including export settings, file chooser and success dialog.
        const auto movie=at("checklist-ui.mp4");
        if(!modal([&]{click("exportProduction");},{
            [](QDialog *d){if(d->objectName()!="animationExportDialog")return false;auto *format=d->findChild<QComboBox*>("animationExportFormat");
                auto *resolution=d->findChild<QComboBox*>("animationExportResolution");auto *quality=d->findChild<QComboBox*>("animationExportMesh");
                auto *w=d->findChild<QSpinBox*>("animationExportWidth"),*h=d->findChild<QSpinBox*>("animationExportHeight");
                if(!format||!resolution||!quality||!w||!h)return false;
                format->setCurrentIndex(0);resolution->setCurrentIndex(5);quality->setCurrentIndex(1);w->setValue(320);h->setValue(180);
                auto *bb=d->findChild<QDialogButtonBox*>();if(!bb||!bb->button(QDialogButtonBox::Ok)->isEnabled())return false;bb->button(QDialogButtonBox::Ok)->click();return true;},
            fileDialog(movie),
            [](QDialog *d){auto *m=qobject_cast<QMessageBox*>(d);if(!m||m->windowTitle()!="Export complete")return false;m->accept();return true;}
        })||QFileInfo(movie).size()<1000||encodeProduction(model)!=savedBytes)return fail("MP4 export through UI");
        pass("entire production MP4 export via dialogs and unchanged saved state");
        // The settled preview must hold one rendered pixel per screen pixel,
        // never an enlarged small frame, at any window size and scaling.
        const auto wait=[&](int ms){QElapsedTimer t;t.start();while(t.elapsed()<ms)QApplication::processEvents(QEventLoop::AllEvents,10);};
        const auto fitted=[](const QLabel *label){
            const QSize area=((QSizeF(label->size())-QSizeF(2,2))*label->devicePixelRatioF()).toSize();
            return QSize(16,9).scaled(area,Qt::KeepAspectRatio);
        };
        const auto sharp=[&](const QString &when){
            wait(700);const auto shown=preview->pixmap();const auto want=fitted(preview);
            if(std::abs(shown.width()-want.width())>1||std::abs(shown.height()-want.height())>1||!qFuzzyCompare(shown.devicePixelRatio(),preview->devicePixelRatioF()))
                return fail(QString("preview %1: %2x%3 pixels for a %4x%5 area").arg(when).arg(shown.width()).arg(shown.height()).arg(want.width()).arg(want.height()));
            RasterOptions native;native.size=shown.size();native.meshQuality=0;QString why;
            const auto direct=renderProductionFrame(model,frame,native,render,why);
            if(direct.isNull()||shown.toImage().convertToFormat(QImage::Format_RGB32)!=direct.convertToFormat(QImage::Format_RGB32))return fail("preview was enlarged or differs from a direct render "+when);
            pass(QString("preview %1 is native: %2x%3").arg(when).arg(shown.width()).arg(shown.height()));return true;
        };
        const auto original=size();const auto beforePreview=encodeProduction(model);const int undoBefore=undoStack.size();
        scrub->setValue(5);if(!sharp("at the default size"))return false;
        for(const auto &window:{QSize(1880,1000),QSize(1040,660),QSize(1500,900)}){resize(window);if(!sharp(QString("at window %1x%2").arg(window.width()).arg(window.height())))return false;}
        for(int k=0;k<40;++k){resize(1100+k*10,700+k*5);QApplication::processEvents();}
        if(!sharp("after 40 rapid resizes"))return false;
        play->click();wait(400);if(!playing||preview->pixmap().isNull())return fail("playback with responsive preview");
        play->click();if(!sharp("when paused"))return false;
        scenes->setCurrentRow(1);if(!sharp("after changing scene"))return false;
        scenes->setCurrentRow(0);layers->setCurrentRow(0);resize(original);
        if(encodeProduction(model)!=beforePreview||undoStack.size()!=undoBefore)return fail("preview changed the production or its history");
        QImage timelineShown;QSize timelineWant;
        if(!modal([&]{click("layerTimeline");},{[&](QDialog *d){
            auto *p=d->findChild<QLabel*>("timelinePreview");if(!p)return false;
            wait(900);timelineShown=p->pixmap().toImage();timelineWant=fitted(p);d->reject();return true;
        }})||std::abs(timelineShown.width()-timelineWant.width())>1||std::abs(timelineShown.height()-timelineWant.height())>1)
            return fail(QString("timeline preview: %1x%2 pixels for a %3x%4 area").arg(timelineShown.width()).arg(timelineShown.height()).arg(timelineWant.width()).arg(timelineWant.height()));
        // Size alone cannot reveal an enlarged small frame, so compare pixels.
        auto timelineScene=scene();timelineScene.layers[selectedLayer].art.animation=timelineFromAnimation(layer()->art.animation);
        RasterOptions timelineOptions;timelineOptions.size=timelineShown.size();timelineOptions.meshQuality=0;
        const auto timelineDirect=render(timelineScene,0,timelineOptions,error);
        if(timelineDirect.isNull()||timelineShown.convertToFormat(QImage::Format_RGB32)!=timelineDirect.convertToFormat(QImage::Format_RGB32))
            return fail("timeline preview was enlarged or differs from a direct render "+error);
        pass("timeline preview is native");
        // Measure actual preview render time on CI software renderer (not an RTX benchmark).
        QElapsedTimer bench;bench.start();for(int k=0;k<productionFrameCount(model);++k)if(renderProductionFrame(model,k,o,render,error).isNull())return fail("preview timing "+error);
        const auto ms=bench.elapsed();qInfo()<<"CHECKLIST METRIC: rendered"<<productionFrameCount(model)<<"640x360 fast preview frames in"<<ms<<"ms (offscreen render time, not interactive FPS)";
        // Cost and memory of native previews: first frame, then repeats.
        const auto resident=[]{QFile f("/proc/self/status");if(!f.open(QIODevice::ReadOnly))return qint64(0);
            for(const auto &line:f.readAll().split('\n'))if(line.startsWith("VmRSS:"))return line.mid(6).simplified().split(' ').value(0).toLongLong()/1024;return qint64(0);};
        o.size=PreviewScaler::area(preview);scene().touch();QElapsedTimer cost;cost.start();
        if(render(scene(),0,o,error).isNull())return fail("native preview timing "+error);
        const double cold=cost.nsecsElapsed()/1e6;cost.restart();
        for(int k=0;k<10;++k)if(render(scene(),k*50,o,error).isNull())return fail("native preview timing "+error);
        const double warm=cost.nsecsElapsed()/1e7;const auto memory=resident();
        for(int k=0;k<60;++k){o.size=QSize(640+k*16,360+k*9);if(render(scene(),0,o,error).isNull())return fail("repeated preview sizes "+error);}
        const auto growth=resident()-memory;
        qInfo()<<"CHECKLIST METRIC: native preview"<<PreviewScaler::area(preview)<<"first"<<cold<<"ms, warm"<<warm<<"ms; memory growth after 60 sizes"<<growth<<"MiB";
        if(growth>200)return fail("preview memory growth");
        scenes->setCurrentRow(0);layers->setCurrentRow(2);display();if(preview->pixmap().isNull())return fail("final preview");
        if(!grab().save(at("production-studio.png")))return fail("screenshot");
        pass("all production checklist controls (physical GPU test excluded)");return true;
    }
};
}
void openProductionEditor(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,
                          const QString &protectionRoot,const RecoveryEntry *recovered,const QString &graphics,
                          const std::function<void(QWidget*)> &learn,const std::function<void(const LessonSurface&)> &lesson){
    Studio d(parent,source,renderer,protectionRoot,graphics);d.learn=learn;
    if(lesson)QTimer::singleShot(0,&d,[&]{lesson(d.lessonSurface());});
    if(!recovered||d.restore(*recovered))d.exec();
}
int productionEditorTest(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,const QString &folder){
    QTemporaryDir protection;if(!protection.isValid())return 1;
    Studio d(parent,source,renderer,protection.path());d.show();QApplication::processEvents();return d.selfTest(folder)?0:1;
}
