#include "keyframe_panel.h"
#include "timeline_editor.h"
#include <QtWidgets>

namespace {
// One line that shortens itself instead of making the window wider.
class ShortText final:public QWidget {
    QString text;
public:
    ShortText(){setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);setMinimumWidth(40);}
    void setText(const QString &t){if(t==text)return;text=t;setToolTip(t);setAccessibleName(t);update();}
    QSize sizeHint()const override{return {200,fontMetrics().height()+4};}
protected:
    void paintEvent(QPaintEvent *)override{QPainter p(this);p.setPen(palette().color(QPalette::WindowText));p.drawText(rect(),Qt::AlignVCenter|Qt::AlignLeft,fontMetrics().elidedText(text,Qt::ElideRight,width()));}
};
QSettings store(){return QSettings(QSettings::IniFormat,QSettings::UserScope,"RBSB","RBSB 3D Maker");}
QString motionName(const AnimationSettings &a){return animationMotionNames().value(int(a.mode),"a ready-made motion");}
QString seconds(double ms){return QString::number(ms/1000,'f',3)+" s";}
}

KeyframePanel::KeyframePanel(const Host &h,QWidget *keyForm,QWidget *parent):QWidget(parent),host(h),form(keyForm){
    setObjectName("keyframesPanel");
    auto *root=new QVBoxLayout(this);root->setContentsMargins(0,0,0,0);root->setSpacing(3);
    auto *bar=new QHBoxLayout;bar->setSpacing(6);root->addLayout(bar);
    toggle=new QToolButton;toggle->setObjectName("keyframesToggle");toggle->setText("Keyframes");toggle->setCheckable(true);toggle->setAutoRaise(true);toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto f=toggle->font();f.setBold(true);toggle->setFont(f);toggle->setToolTip("Show or hide the keyframes (◆) of the selected layer or scene");bar->addWidget(toggle);
    target=new QComboBox;target->setObjectName("keyframesTarget");target->addItems({"Selected layer","Scene, camera and lights"});target->setAccessibleName("What to animate");bar->addWidget(target);
    line=new ShortText;line->setObjectName("keyframesInfo");bar->addWidget(line,1);
    const auto button=[&](const QString &text,const char *name,const QString &help){auto *b=new QPushButton(text);b->setObjectName(name);b->setToolTip(help);bar->addWidget(b);return b;};
    addTrack=button("+ Track…","keyframesAddTrack","Animate a part of it separately");
    addKey=button("◆ Add key","keyframesAddKey","Add a keyframe at the moment shown");
    removeKey=button("Delete key","keyframesDeleteKey","Delete the selected keyframe");
    more=button("⋯","keyframesMenu","More keyframe commands");more->setAccessibleName("More keyframe commands");
    more->setStyleSheet("QPushButton::menu-indicator { image: none; width: 0px; } QPushButton { min-width: 0px; padding: 4px 9px; }");more->setFixedWidth(more->fontMetrics().horizontalAdvance("⋯")+24);
    auto *menu=new QMenu(more);more->setMenu(menu);
    const auto command=[&](const QString &text,const char *name,std::function<void()> fn){auto *a=menu->addAction(text);a->setObjectName(name);connect(a,&QAction::triggered,this,std::move(fn));return a;};
    insertMotion=command("Insert motion…","keyframesInsertMotion",[this]{insert();});
    trackOn=menu->addAction("Track on");trackOn->setObjectName("keyframesTrackOn");trackOn->setCheckable(true);
    removeTrack=command("Remove track","keyframesRemoveTrack",[this]{begin();const int at=track;edit([at](auto &a){if(a.tracks.size()>1)a.tracks.removeAt(at);});});
    menu->addSeparator();
    length=command("Animation length…","keyframesLength",[this]{setLength();});
    repeat=menu->addAction("Repeat");repeat->setObjectName("keyframesRepeat");repeat->setCheckable(true);
    menu->addSeparator();
    command("Open preset…","keyframesOpenPreset",[this]{openPreset();});
    savePreset=command("Save preset…","keyframesSavePreset",[this]{begin();saveTimelinePreset(this,shown);});
    menu->addSeparator();command("Timeline window…","keyframesTimeline",[this]{host.timeline();});
    connect(menu,&QMenu::aboutToShow,this,[this]{begin();});
    connect(trackOn,&QAction::triggered,this,[this](bool on){begin();const int at=track;edit([=](auto &a){a.tracks[at].enabled=on;});});
    connect(repeat,&QAction::triggered,this,[this](bool on){begin();edit([on](auto &a){a.loop=on;});});

    body=new QWidget;root->addWidget(body);auto *bodyLayout=new QVBoxLayout(body);bodyLayout->setContentsMargins(0,0,0,0);pages=new QStackedWidget;bodyLayout->addWidget(pages);
    auto *empty=new QWidget;auto *emptyLayout=new QVBoxLayout(empty);emptyLayout->setContentsMargins(12,6,12,6);
    message=new QLabel;message->setObjectName("keyframesMessage");message->setWordWrap(true);emptyLayout->addStretch();emptyLayout->addWidget(message);
    auto *startRow=new QHBoxLayout;start=new QPushButton;start->setObjectName("keyframesStart");startRow->addWidget(start);startRow->addStretch();emptyLayout->addLayout(startRow);emptyLayout->addStretch();pages->addWidget(empty);
    scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);scroll->setFocusPolicy(Qt::NoFocus);
    canvas=new TrackCanvas(shown,true);scroll->setWidget(canvas);pages->addWidget(scroll);connect(scroll->verticalScrollBar(),&QScrollBar::valueChanged,canvas,qOverload<>(&QWidget::update));

    // The values of the selected key, in the properties.
    auto *column=new QVBoxLayout(form);column->setContentsMargins(0,2,0,6);rows=new QFormLayout;rows->setContentsMargins(0,0,0,0);rows->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);column->addLayout(rows);
    time=new QDoubleSpinBox;time->setObjectName("keyTime");time->setDecimals(3);time->setSuffix(" s");time->setKeyboardTracking(false);time->setRange(0,60);rows->addRow("Time",time);
    shownAt=new QLabel;shownAt->setObjectName("keyShownAt");shownAt->setForegroundRole(QPalette::PlaceholderText);rows->addRow("Preview at",shownAt);
    const auto spin=[&](const QString &label,const char *name,int least,int most,const QString &unit){auto *s=new QSpinBox;s->setObjectName(name);s->setRange(least,most);s->setSuffix(unit);s->setKeyboardTracking(false);rows->addRow(label,s);return s;};
    x=spin("Move X","keyX",-250,250,"%");y=spin("Move Y","keyY",-250,250,"%");zoom=spin("Scale","keyScale",5,300,"%");
    rx=spin("Rotate X","keyRotateX",-720,720,"°");ry=spin("Rotate Y","keyRotateY",-720,720,"°");rz=spin("Rotate Z","keyRotateZ",-720,720,"°");opacity=spin("Opacity","keyOpacity",0,100,"%");
    intensity=spin("Intensity","keyIntensity",0,200,"%");perspective=spin("Perspective","keyPerspective",0,45,"%");
    colourButton=new QPushButton;colourButton->setObjectName("keyColour");rows->addRow("Light colour",colourButton);
    ease=new QComboBox;ease->setObjectName("keyEase");ease->addItems(trackEasingNames());rows->addRow("To next key",ease);
    curveA=spin("Curve start","keyCurveA",0,100,"%");curveB=spin("Curve end","keyCurveB",0,100,"%");curve=new CurveView;column->addWidget(curve);

    const struct { QSpinBox *field;int MotionKey::*value; } poses[]={{x,&MotionKey::x},{y,&MotionKey::y},{zoom,&MotionKey::zoom},{rx,&MotionKey::rx},{ry,&MotionKey::ry},{rz,&MotionKey::rz},{opacity,&MotionKey::opacity}};
    for(const auto &p:poses)connect(p.field,&QSpinBox::valueChanged,this,[this,p](int v){changeKey([=](auto &k){k.pose.*p.value=v;},p.field);});
    const struct { QSpinBox *field;int TimelineKey::*value; } others[]={{intensity,&TimelineKey::intensity},{perspective,&TimelineKey::perspective},{curveA,&TimelineKey::curveA},{curveB,&TimelineKey::curveB}};
    for(const auto &p:others)connect(p.field,&QSpinBox::valueChanged,this,[this,p](int v){changeKey([=](auto &k){k.*p.value=v;},p.field);});
    connect(ease,&QComboBox::currentIndexChanged,this,[this](int v){changeKey([=](auto &k){k.easing=TrackEase(v);},nullptr);});
    connect(time,&QDoubleSpinBox::valueChanged,this,[this](double v){
        if(syncing||!currentKey())return;
        int to=qRound(v*1e6/timelineLength(shown));const int was=currentKey()->pose.time;
        // A step that is smaller than the saved precision still moves the key.
        if(to==was&&std::abs(v*1000-moment(was))>.6)to+=v*1000>moment(was)?1:-1;
        host.ready();moveKeyTo(to,time);
    });
    connect(colourButton,&QPushButton::clicked,this,[this]{
        begin();if(!currentKey())return;const auto valid=guardKey();const auto c=QColorDialog::getColor(currentKey()->colour,this,"Light colour");
        if(c.isValid()&&valid())changeKey([c](auto &k){k.colour=c;},nullptr);
    });

    canvas->name=[this](const TimelineTrack &t){return nameOf(t);};
    canvas->begin=[this]{begin();};
    canvas->select=[this](int t,int k){choose(t,k);};
    canvas->scrub=[this](double t){host.place(moment(t));};
    canvas->toggleTrack=[this](int t){if(editable())edit([t](auto &a){a.tracks[t].enabled=!a.tracks[t].enabled;});};
    canvas->moveKey=[this](int t,int k,double to){
        if(!editable())return;
        if(!draft){draft=shown;dragFrom=draft->tracks[t].keys[k].pose.time;}
        // Lands on a frame of the production, as near as key times allow.
        const auto [least,most]=timelineKeyRange(draft->tracks[t],k);const double step=frameStep();
        draft->tracks[t].keys[k].pose.time=qBound(least,qRound(std::round(to/step)*step),most);
        shown=*draft;host.draft(&*draft);host.place(moment(shown.tracks[t].keys[k].pose.time));refreshKey();
    };
    canvas->dropped=[this]{
        if(!draft)return;
        const auto result=*draft;draft.reset();host.draft(nullptr);shown=view.animation;
        if(result==view.animation)refresh();else edit([&](auto &a){a=result;});
    };
    canvas->cancelled=[this]{const double from=dragFrom;const bool any=draft.has_value();draft.reset();host.draft(nullptr);shown=view.animation;if(any)host.place(moment(from));refresh();};
    canvas->command=[this](QKeyEvent *e){return keyCommand(e);};
    connect(addTrack,&QPushButton::clicked,this,[this]{newTrack();});
    connect(addKey,&QPushButton::clicked,this,[this]{addKeyHere();});
    connect(removeKey,&QPushButton::clicked,this,[this]{deleteKey();});
    connect(start,&QPushButton::clicked,this,[this]{startKeys();});
    connect(target,&QComboBox::activated,this,[this]{begin();track=0;key=-1;host.changed();});
    const auto open=[this](bool on){toggle->setArrowType(on?Qt::DownArrow:Qt::RightArrow);body->setVisible(on);for(QWidget *w:{static_cast<QWidget*>(target),static_cast<QWidget*>(addTrack),static_cast<QWidget*>(addKey),static_cast<QWidget*>(removeKey),static_cast<QWidget*>(more)})w->setVisible(on);};
    toggle->setChecked(store().value("studio/keyframes",false).toBool());open(toggle->isChecked());
    connect(toggle,&QToolButton::toggled,this,[this,open](bool on){open(on);auto s=store();s.setValue("studio/keyframes",on);host.changed();});
}
void KeyframePanel::showLesson(bool on,bool ofScene,int t,int k){target->setCurrentIndex(ofScene);toggle->setChecked(on);host.changed();track=t;key=k;host.changed();}
QWidget *KeyframePanel::keys()const{return canvas;}
QRect KeyframePanel::keyArea(int t,int k)const{
    if(t<0)t=int(shown.tracks.size())-1;
    if(!keyed()||t<0||t>=shown.tracks.size()||k<0||k>=shown.tracks[t].keys.size())return {};
    return QRect(-TrackCanvas::Reach,-TrackCanvas::Reach,2*TrackCanvas::Reach+1,2*TrackCanvas::Reach+1).translated(canvas->keyAt(t,shown.tracks[t].keys[k].pose.time));
}
QRect KeyframePanel::momentArea(double time)const{return keyed()?QRect(-26,-canvas->headerHeight()/2,52,canvas->headerHeight()).translated(canvas->rulerAt(time)):QRect();}
bool KeyframePanel::ofScene()const{return target->currentIndex()==1;}
bool KeyframePanel::opened()const{return toggle->isChecked();}
const TimelineTrack *KeyframePanel::currentTrack()const{return keyed()&&track>=0&&track<shown.tracks.size()?&shown.tracks[track]:nullptr;}
const TimelineKey *KeyframePanel::currentKey()const{const auto *t=currentTrack();return t&&key>=0&&key<t->keys.size()?&t->keys[key]:nullptr;}
double KeyframePanel::frameStep()const{return 1e6/view.fps/timelineLength(shown);}
void KeyframePanel::fit(int windowHeight){
    // Three tracks, and more in a tall window. The others scroll.
    const int lines=qBound(3,3+(windowHeight-820)/90,8);body->setFixedHeight(canvas->headerHeight()+lines*canvas->rowHeight()+3);
}
QString KeyframePanel::nameOf(const TimelineTrack &t){
    const bool group=t.target==TrackTarget::Character||t.target==TrackTarget::Word||t.target==TrackTarget::Line;
    if(!view.ofScene&&(group||t.target==TrackTarget::Support)&&namesFor!=view.content){names=view.targets();namesFor=view.content;}
    if(t.target==TrackTarget::Artwork)return view.ofScene?"Whole scene":"Whole layer";
    const auto text=timelineTrackName(t.target,t.index,names);if(view.ofScene)return text;
    const auto count=t.target==TrackTarget::Character?names.characters.size():t.target==TrackTarget::Word?names.words.size():t.target==TrackTarget::Line?names.lines.size():t.target==TrackTarget::Support?qsizetype(names.support):qsizetype(1);
    if(t.target==TrackTarget::Camera||t.target==TrackTarget::Light)return text+" (not used)";
    return t.index<count?text:text+(group?" (not in this text)":" (none here)");
}
QString KeyframePanel::keyTitle()const{
    const auto *t=currentTrack();if(!currentKey())return "Keyframe";
    return QString("Keyframe %1 of %2: %3").arg(key+1).arg(t->keys.size()).arg(const_cast<KeyframePanel*>(this)->nameOf(*t));
}
void KeyframePanel::show(const View &v){
    if(canvas->dragging()||draft){canvas->cancelDrag();draft.reset();host.draft(nullptr);}
    if(v.id!=view.id){track=0;key=-1;}
    view=v;shown=view.animation;refresh();
}
void KeyframePanel::refresh(){
    const int count=keyed()?int(shown.tracks.size()):0;track=qBound(0,track,std::max(0,count-1));
    if(!currentKey())key=-1;
    int keys=0;for(const auto &t:shown.tracks)keys+=int(t.keys.size());
    const auto *t=currentTrack();const bool change=editable(),timeline=view.present&&keyed();
    pages->setCurrentIndex(timeline?1:0);
    if(!view.present){message->setText("This scene has no layers. Add one to animate it, or choose the scene above.");start->hide();}
    else if(shown.mode==MotionMode::None){message->setText("No motion yet. Start keyframes puts a diamond (◆) at each end. Click a diamond to change how it looks at that moment, and use ◆ Add key for more.");start->setText("Start keyframes");start->show();}
    else{message->setText(QString("Uses the ready-made motion \"%1\". It keeps working as it is.").arg(motionName(shown)));start->setText("Turn into keyframes…");start->show();}
    start->setEnabled(change);
    addTrack->setEnabled(timeline&&change&&count<64);insertMotion->setEnabled(change&&t&&t->target!=TrackTarget::Light);
    removeTrack->setEnabled(change&&count>1);trackOn->setEnabled(change&&t);trackOn->setChecked(t&&t->enabled);
    length->setEnabled(timeline&&change);repeat->setEnabled(timeline&&change);repeat->setChecked(timeline&&shown.loop);savePreset->setEnabled(timeline);
    if(auto *a=findChild<QAction*>("keyframesOpenPreset"))a->setEnabled(change);
    if(auto *a=findChild<QAction*>("keyframesTimeline"))a->setEnabled(change);
    QString text=view.title;
    if(!opened())text+=timeline?QString(": %1 track%2, %3 key%4").arg(count).arg(count==1?"":"s").arg(keys).arg(keys==1?"":"s"):!view.present?QString():shown.mode==MotionMode::None?QString(": no movement yet. Open Keyframes to add some."):": "+motionName(shown);
    else{
        text+=" · in "+view.scene;if(view.locked)text+=" · locked";
        if(!blending.isEmpty())text+=" · preview blends with "+blending;
        if(timeline&&change&&!currentKey())text+=" · each ◆ is a keyframe: click one to change it";
    }
    static_cast<ShortText*>(line)->setText(text);
    TrackCanvas::Scene scene;scene.end=view.length;scene.length=timeline?std::max(view.length,timelineLength(shown)):view.length;scene.tail=view.tail;scene.tailText="next: "+view.next;canvas->setScene(scene);
    canvas->setToolTip(change?"Drag a diamond to move a keyframe. Click the seconds to show a moment.\nArrows select, Alt+arrows move a key by one frame, Insert adds and Delete deletes.":"Unlock the layer to change its keyframes.");
    showMoment(host.moment(),true,blending);refreshKey();
}
void KeyframePanel::showMoment(double ms,bool visible,const QString &blend){
    if(blend!=blending){blending=blend;if(visible){refresh();return;}}
    if(!opened())return;
    canvas->refresh(track,key,visible&&view.length>0?ms/timelineLength(shown)*1000:-1);
    // A key beyond the end of an animation would not be at the moment shown.
    const auto *t=currentTrack();const bool after=!shown.loop&&ms>timelineLength(shown)+1e-6;
    addKey->setEnabled(editable()&&t&&visible&&!after);removeKey->setEnabled(editable()&&currentKey()&&t->keys.size()>1);
    if(currentKey())shownAt->setText(seconds(ms));
}
void KeyframePanel::refreshKey(){
    if(!opened())return;
    syncing=true;const auto *t=currentTrack();const auto *k=currentKey();form->setEnabled(editable()&&k);
    const bool light=t&&t->target==TrackTarget::Light,camera=t&&t->target==TrackTarget::Camera;
    for(auto *w:{x,y,zoom,rz})rows->setRowVisible(w,!light);
    rows->setRowVisible(opacity,!light&&!camera);rows->setRowVisible(intensity,light);rows->setRowVisible(colourButton,light);rows->setRowVisible(perspective,camera);
    if(auto *l=qobject_cast<QLabel*>(rows->labelForField(rx)))l->setText(light?"Up / down":"Rotate X");
    if(auto *l=qobject_cast<QLabel*>(rows->labelForField(ry)))l->setText(light?"Around":"Rotate Y");
    if(auto *l=qobject_cast<QLabel*>(rows->labelForField(zoom)))l->setText(camera?"Zoom":"Scale");
    rows->setRowVisible(curveA,k&&k->easing==TrackEase::Custom);rows->setRowVisible(curveB,k&&k->easing==TrackEase::Custom);
    if(k){
        const auto [least,most]=timelineKeyRange(*t,key);time->setRange(moment(least)/1000,moment(most)/1000);time->setSingleStep(1./view.fps);time->setValue(moment(k->pose.time)/1000);
        x->setValue(k->pose.x);y->setValue(k->pose.y);zoom->setValue(k->pose.zoom);rx->setValue(k->pose.rx);ry->setValue(k->pose.ry);rz->setValue(k->pose.rz);opacity->setValue(k->pose.opacity);
        intensity->setValue(k->intensity);perspective->setValue(k->perspective);ease->setCurrentIndex(int(k->easing));curveA->setValue(k->curveA);curveB->setValue(k->curveB);
        colourButton->setText(k->colour.name());colourButton->setStyleSheet(QString("QPushButton { background:%1; color:%2; }").arg(k->colour.name(),k->colour.lightness()>130?"#111111":"#ffffff"));
        curve->easing=k->easing;curve->a=k->curveA;curve->b=k->curveB;curve->update();
        canvas->setAccessibleDescription(QString("%1, keyframe %2 of %3, %4").arg(nameOf(*t)).arg(key+1).arg(t->keys.size()).arg(seconds(moment(k->pose.time))));
    }else canvas->setAccessibleDescription(t?nameOf(*t):QString());
    syncing=false;canvas->update();
}
void KeyframePanel::begin(){host.ready();}
std::function<bool()> KeyframePanel::guardKey(){
    return [this,same=host.guard(),t=track,k=key]{
        if(!same())return false; // has told why
        if(t==track&&k==key)return true;
        host.warn("Another keyframe was selected while this window was open. Nothing was changed; please try again.");return false;
    };
}
void KeyframePanel::choose(int t,int k){track=t;key=k;refresh();canvas->showTrack(track);host.changed();}
void KeyframePanel::edit(const std::function<void(AnimationSettings&)> &change,const void *control){
    if(!editable())return;
    auto next=view.animation;change(next);if(next==view.animation){refresh();return;}
    if(!validAnimation(next)){host.warn("The keyframes would not be valid. Nothing was changed.");refresh();return;}
    host.edit(change,control);
}
void KeyframePanel::changeKey(const std::function<void(TimelineKey&)> &change,const void *control){
    if(syncing||!currentKey())return;host.ready();const int t=track,k=key;
    edit([&](auto &a){change(a.tracks[t].keys[k]);},control);
}
void KeyframePanel::moveKeyTo(int to,const void *control){
    const auto *t=currentTrack();if(!currentKey()||!editable())return;
    const auto [least,most]=timelineKeyRange(*t,key);to=qBound(least,to,most);const int at=track,k=key;
    edit([=](auto &a){a.tracks[at].keys[k].pose.time=to;},control);host.place(moment(to));
}
void KeyframePanel::nudge(int frames){
    const auto *k=currentKey();if(!k)return;const double step=frameStep();const int was=k->pose.time;
    int to=qRound((std::round(was/step)+frames)*step);if(to==was)to+=frames>0?1:-1;
    moveKeyTo(to,canvas);
}
void KeyframePanel::addKeyHere(){
    begin();const auto *t=currentTrack();if(!t||!editable()||!addKey->isEnabled())return;
    const int at=track,when=qRound(timelineTimeAt(shown,host.moment()));auto copy=*t;const int place=insertTimelineKey(copy,when);
    if(place<0){host.warn("A track holds at most 64 keyframes.");return;}
    key=place;edit([&](auto &a){insertTimelineKey(a.tracks[at],when);});host.changed();
}
void KeyframePanel::deleteKey(){
    begin();const auto *t=currentTrack();if(!currentKey()||!editable()||t->keys.size()<=1)return;
    const int at=track,k=key;key=std::min(key,int(t->keys.size())-2);edit([=](auto &a){a.tracks[at].keys.removeAt(k);});host.changed();
}
void KeyframePanel::newTrack(){
    begin();if(!editable()||!keyed())return;const auto valid=host.guard();auto targets=view.targets();TimelineTrack t;
    if(!chooseTimelineTrack(this,shown,targets,t)||!valid())return;
    track=int(shown.tracks.size());key=0;edit([&](auto &a){a.tracks.append(t);});canvas->showTrack(track);host.changed();
}
void KeyframePanel::insert(){
    begin();const auto *t=currentTrack();if(!t||!editable()||t->target==TrackTarget::Light)return;
    const auto valid=guardKey();auto next=*t;const int at=track;int from=qRound(timelineTimeAt(shown,host.moment()));
    if(!chooseTimelineMotion(this,next,from,timelineLength(shown))||!valid())return;
    key=0;while(key+1<next.keys.size()&&next.keys[key].pose.time<from)++key;
    edit([&](auto &a){a.tracks[at]=next;});host.changed();
}
void KeyframePanel::openPreset(){
    begin();if(!editable())return;const auto valid=host.guard();auto next=shown;
    if(!openTimelinePreset(this,next)||!valid())return;
    track=0;key=-1;edit([&](auto &a){a=next;});host.changed();
}
void KeyframePanel::setLength(){
    begin();if(!editable()||!keyed())return;const auto valid=host.guard();
    bool ok=false;const double v=QInputDialog::getDouble(this,"Animation length","Seconds. The keyframes are stretched to fit.",shown.durationMs/1000.,.25,60,3,&ok,{},.5);
    if(ok&&valid())edit([v](auto &a){a.durationMs=qRound(v*1000);});
}
void KeyframePanel::startKeys(){
    begin();if(!editable()||keyed())return;
    AnimationSettings next;const auto kind=timelineConversion(shown,view.ofScene,next);
    if(shown.mode==MotionMode::None){
        // As long as the scene, one key at each end.
        next.durationMs=qBound(250,qRound(view.length),60000);next.fps=view.fps;next.loop=false;if(view.ofScene)next.tracks[0].target=TrackTarget::Camera;
    }else{
        const auto valid=host.guard();const auto name=motionName(shown);
        const auto text=kind==TimelineConversion::Exact?QString("\"%1\" will look the same as keyframes.").arg(name):
            kind==TimelineConversion::Close?QString("\"%1\" will look similar, but not exactly the same: fast or curved movement is simplified.").arg(name):
            QString("\"%1\" cannot be turned into keyframes. Continuing removes it and starts new keyframes without movement.").arg(name);
        QMessageBox box(QMessageBox::Question,"Turn into keyframes",text+"\n\nUndo brings the motion back.",QMessageBox::Cancel,this);box.setObjectName("keyframesConvertQuestion");
        auto *yes=box.addButton(kind==TimelineConversion::Impossible?"Replace motion":"Turn into keyframes",QMessageBox::AcceptRole);box.setDefaultButton(QMessageBox::Cancel);box.exec();
        if(box.clickedButton()!=yes||!valid())return;
    }
    track=0;key=-1;edit([&](auto &a){a=next;});host.changed();
}
bool KeyframePanel::keyCommand(QKeyEvent *e){
    const auto *t=currentTrack();if(!t)return false;const int k=e->key();
    if(e->modifiers()==Qt::AltModifier&&(k==Qt::Key_Left||k==Qt::Key_Right)){begin();nudge(k==Qt::Key_Left?-1:1);return true;}
    if(e->modifiers()&~Qt::KeypadModifier)return false;
    if(k==Qt::Key_Delete){deleteKey();return true;}
    if(k==Qt::Key_Insert){addKeyHere();return true;}
    int toTrack=track,toKey=key;
    if(k==Qt::Key_Left)toKey=key<0?int(t->keys.size())-1:std::max(0,key-1);
    else if(k==Qt::Key_Right)toKey=std::min(int(t->keys.size())-1,key+1);
    else if(k==Qt::Key_Home)toKey=0;
    else if(k==Qt::Key_End)toKey=int(t->keys.size())-1;
    else if(k==Qt::Key_Up||k==Qt::Key_Down){toTrack=qBound(0,track+(k==Qt::Key_Up?-1:1),int(shown.tracks.size())-1);toKey=-1;}
    else return false;
    begin();choose(toTrack,toKey);if(currentKey())host.place(moment(currentKey()->pose.time));return true;
}
