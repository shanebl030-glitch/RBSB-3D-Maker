#include "lesson_guide.h"
#include "app_info.h"
#include "practice.h"
#include <QtWidgets>

namespace {
QString rich(QString t){
    t=t.toHtmlEscaped();static const QRegularExpression bold("\\*\\*(.+?)\\*\\*");return t.replace(bold,"<b>\\1</b>");
}
QString plainWords(QString t){return t.remove("**");}
constexpr int Gap=10,Line=5;
constexpr int Pause=1500,LongPause=3000; // without input, before the next step
constexpr int Fresh=1200; // Next this soon was meant for the step before, which may just have ended by itself
}

LessonCard::LessonCard(QWidget *parent):QFrame(parent){
    setObjectName("lessonCard");setAttribute(Qt::WA_StyledBackground);setFixedWidth(344);setCursor(Qt::SizeAllCursor);
    const bool dark=palette().color(QPalette::Window).lightness()<128;
    const QString back_=dark?"#1f2936":"#ffffff",ink=dark?"#ecf0f5":"#14202b",soft=dark?"#b4bfcc":"#4a5867",box=dark?"#2b3745":"#e8eef4";
    setStyleSheet(QString("#lessonCard { background:%1; border:2px solid #38bfd8; border-radius:10px; } #lessonCard QLabel { color:%2; background:transparent; }"
        " #lessonCard QLabel#lessonWhy, #lessonCard QLabel#lessonKeys, #lessonCard QLabel#lessonCount, #lessonCard QLabel#lessonNote { color:%3; }"
        " #lessonCard QLabel#lessonStatus { background:%4; border-radius:5px; padding:6px 9px; }").arg(back_,ink,soft,box));
    auto *l=new QVBoxLayout(this);l->setContentsMargins(14,10,14,10);l->setSpacing(6);
    const auto label=[&](const char *name,bool wrap=true){auto *w=new QLabel;w->setObjectName(name);w->setWordWrap(wrap);w->setTextFormat(Qt::RichText);return w;};
    auto *top=new QHBoxLayout;l->addLayout(top);lesson=label("lessonName",false);count=label("lessonCount",false);top->addWidget(lesson);top->addStretch();top->addWidget(count);
    bar=new QProgressBar;bar->setObjectName("lessonBar");bar->setTextVisible(false);bar->setFixedHeight(5);l->addWidget(bar);
    title=label("lessonTitle");auto f=title->font();f.setPointSizeF(f.pointSizeF()*1.3);f.setBold(true);title->setFont(f);l->addWidget(title);
    text=label("lessonText");l->addWidget(text);keys=label("lessonKeys");l->addWidget(keys);why=label("lessonWhy");l->addWidget(why);
    status=label("lessonStatus");l->addWidget(status);
    auto *row=new QHBoxLayout;row->setSpacing(6);l->addLayout(row);
    const auto button=[&](const QString &words,const char *name){
        // A click leaves the focus where the learner is typing. Tab, F6 and
        // the Alt keys still reach the buttons.
        auto *b=new QPushButton(words);b->setObjectName(name);b->setFocusPolicy(Qt::TabFocus);b->setAutoDefault(false);b->setCursor(Qt::ArrowCursor);row->addWidget(b);return b;
    };
    back=button("&Back","lessonBack");doIt=button("Do &it for me","lessonDoIt");stay=button("&Stay here","lessonStay");stay->hide();more=button("⋯","lessonMore");more->setAccessibleName("More about this lesson");
    more->setStyleSheet("QPushButton::menu-indicator { image: none; width: 0px; } QPushButton { min-width: 0px; padding: 4px 9px; }");more->setFixedWidth(more->fontMetrics().horizontalAdvance("⋯")+24);
    close=button("Return to &Learning Centre","lessonClose");row->addStretch();next=button("&Next","lessonNext");
    explore=button("&Keep exploring","lessonExplore");row->removeWidget(explore);l->addWidget(explore,0,Qt::AlignLeft);
    menu=new QMenu(more);more->setMenu(menu);
    note=label("lessonNote");auto s=note->font();s.setPointSizeF(s.pointSizeF()*.88);note->setFont(s);keys->setFont(s);
    note->setText("Practice window: your own work is not open here.<br><b>F7</b> goes to the marked control, <b>F6</b> to this card.");l->addWidget(note);
    hide();
}
void LessonCard::compact(bool on){for(auto *w:{why,keys})w->setVisible(!on&&!w->text().isEmpty());}
void LessonCard::mousePressEvent(QMouseEvent *e){if(e->button()==Qt::LeftButton){dragging=true;from=e->position().toPoint();}e->accept();}
void LessonCard::mouseMoveEvent(QMouseEvent *e){
    if(!dragging)return;
    const auto room=parentWidget()->rect().adjusted(4,4,-4-width(),-4-height());const auto at=mapToParent(e->position().toPoint()-from);
    move(qBound(room.left(),at.x(),std::max(room.left(),room.right())),qBound(room.top(),at.y(),std::max(room.top(),room.bottom())));
}
void LessonCard::mouseReleaseEvent(QMouseEvent *){if(std::exchange(dragging,false)&&moved)moved();}

LessonOutline::LessonOutline(QWidget *parent):QWidget(parent){setObjectName("lessonOutline");setAttribute(Qt::WA_TransparentForMouseEvents);setAttribute(Qt::WA_NoSystemBackground);setFocusPolicy(Qt::NoFocus);hide();}
void LessonOutline::paintEvent(QPaintEvent *){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    // Dark under light, so that it shows on every background.
    p.setPen(QPen(QColor(0,0,0,150),5));p.drawRoundedRect(QRectF(rect()).adjusted(2.5,2.5,-2.5,-2.5),6,6);
    p.setPen(QPen(QColor("#ffb84d"),3));p.drawRoundedRect(QRectF(rect()).adjusted(2.5,2.5,-2.5,-2.5),6,6);
}

LessonGuide::LessonGuide(const Lesson &l,LessonSurface s,int at,bool withHelp,bool byItself):lesson(l),surface(std::move(s)),assisted(withHelp),automatic(byItself){
    card=new LessonCard(surface.window);outline=new LessonOutline(surface.window);plain=surface.state().art;
    card->lesson->setText("<b>"+lesson.title.toHtmlEscaped()+"</b>");card->bar->setRange(0,int(lesson.steps.size()));
    connect(card->next,&QPushButton::clicked,this,[this]{next();});connect(card->back,&QPushButton::clicked,this,[this]{back();});
    connect(card->doIt,&QPushButton::clicked,this,[this]{doIt();});connect(card->stay,&QPushButton::clicked,this,[this]{hold();});
    connect(card->close,&QPushButton::clicked,this,[this]{if(centre)centre();});
    connect(card->explore,&QPushButton::clicked,this,[this]{card->hide();outline->hide();tick.stop();});
    const auto command=[&](const QString &words,const char *name,std::function<void()> fn){auto *a=card->menu->addAction(words);a->setObjectName(name);connect(a,&QAction::triggered,this,std::move(fn));};
    command("Go to the next step automatically","lessonAutomatic",[this]{
        automatic=card->menu->actions().first()->isChecked();quiet.restart();Practice::Message m{Practice::Message::Automatic,lesson.id,{},0,false};m.on=automatic;Practice::send(m);update();
    });
    card->menu->actions().first()->setCheckable(true);card->menu->actions().first()->setChecked(automatic);card->menu->addSeparator();
    command("Restart lesson","lessonRestart",[this]{restart();});
    command("Read the Help article","lessonHelp",[this]{if(surface.help)surface.help(now().help);});
    command("Leave lesson","lessonLeave",[this]{if(leave)leave();});
    card->moved=[this]{if(place.adjusted(-Line,-Line,Line,Line).intersects(card->geometry()))position(true);}; // never over the control
    auto *key=new QShortcut(QKeySequence(Qt::Key_F6),surface.window);connect(key,&QShortcut::activated,this,[this]{toCard();});
    auto *there=new QShortcut(QKeySequence(Qt::Key_F7),surface.window);connect(there,&QShortcut::activated,this,[this]{toTarget();});
    Practice::onRefused([this](const QString &text){
        if(finished||!card->isVisible())QMessageBox::information(QApplication::activeModalWidget()?QApplication::activeModalWidget():surface.window,"Practice window",text);
        else{refusal=text;update();}
    });
    qApp->installEventFilter(this);
    tick.setObjectName("lessonTick");connect(&tick,&QTimer::timeout,this,[this]{update();});
    enter(qBound(0,at,int(lesson.steps.size())-1),true);tick.start(100);
}
LessonGuide::~LessonGuide(){qApp->removeEventFilter(this);Practice::onRefused({});delete card;delete outline;delete note;}

// What the learner made is kept from step to step, as long as the next step
// can work with it. Everything else begins from the built-in example.
bool LessonGuide::usable(const LessonState &s)const{
    const auto &id=now().id;
    using File=LessonState::File;
    if(!lesson.studio){
        if(s.art.text.trimmed().isEmpty())return false;
        if(lesson.id!="saving")return true;
        if(id=="save"||id=="copy"||id=="again")return s.file==File::Unsaved;
        return id=="undo"?s.undoable&&s.file==File::Saved:id!="redo"||s.redoable;
    }
    const auto &scenes=s.production.scenes;if(scenes.isEmpty())return false;
    if(lesson.id=="first-production"){
        if(id=="words"||id=="move")return s.scene==0&&scenes[0].layers.size()>1&&!scenes[0].layers.last().locked&&!scenes[0].layers.last().art.text.trimmed().isEmpty();
        return (id!="transition"&&id!="result")||scenes.size()>1;
    }
    if(lesson.id=="timing")return scenes.size()>1&&(step<3||scenes[0].transition!=SceneTransition::Cut);
    if(lesson.id=="export-video")return scenes.size()>1&&(id!="save"||s.file!=File::Saved);
    if(lesson.id=="camera"){
        if(s.scene!=0||scenes[0].layers.isEmpty())return false;
        if(step<3)return true;
        const auto &a=scenes[0].environment.animation;if(!s.ofScene)return false;
        if(step<4)return true;
        return a.mode==MotionMode::Timeline&&!a.tracks.isEmpty()&&a.tracks[0].target==TrackTarget::Camera&&a.tracks[0].keys.size()>1&&(id!="dark"||a.tracks.last().target==TrackTarget::Light);
    }
    if(lesson.id=="smoother"){
        if(s.ofScene||s.scene!=0||s.layer<0||s.layer>=scenes[0].layers.size()||scenes[0].layers[s.layer].locked)return false;
        const auto &a=scenes[0].layers[s.layer].art.animation;
        return a.mode==MotionMode::Timeline&&a.tracks.size()>(id=="word"?1:0)&&a.tracks[0].keys.size()>1;
    }
    if(step<2)return true;
    if(s.ofScene||s.track!=0||s.scene!=0||s.layer<0||s.layer>=scenes[0].layers.size()||scenes[0].layers[s.layer].locked)return false;
    const auto &a=scenes[0].layers[s.layer].art.animation;
    return a.mode==MotionMode::Timeline&&!a.tracks.isEmpty()&&a.tracks[0].keys.size()>=(id=="change"||id=="drag"||id=="ease"?3:2);
}
void LessonGuide::enter(int at,bool rebuild){
    step=at;done=finished=recorded=working=placed=acted=earned=helped=held=false;quiet.start();shown.start();seen={};refusal.clear();hint.clear();shownTarget.clear();
    bool example=rebuild;
    if(!rebuild&&!usable(surface.state()))example=true;
    if(example)surface.load(lessonStart(lesson,std::max(0,step-1),plain),lessonStart(lesson,step,plain));
    QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest); // new controls have a place before one is marked
    start=surface.state();
    if(lesson.id=="first-production"&&(now().id=="words"||now().id=="move"))start.layer=int(start.production.scenes[0].layers.size())-1;
    if(example&&!rebuild)refusal="The example was set up again for this step.";
    for(auto *w:{card->explore,card->close})w->hide();
    for(auto *w:{card->back,card->doIt,card->more})w->show();
    card->doIt->setVisible(now().rule!="always");card->back->setEnabled(step>0);card->next->setText(last()?"Fi&nish":"&Next");
    card->count->setText(QString("Step %1 of %2").arg(step+1).arg(lesson.steps.size()));card->bar->setValue(step+1);
    card->bar->setAccessibleName(QString("Step %1 of %2").arg(step+1).arg(lesson.steps.size()));
    card->title->setText(rich(now().title));card->text->setText(rich(now().text));card->keys->setText("Keyboard: "+rich(now().keys));card->why->setText(rich(now().why));
    card->compact(false);card->show();
    Practice::Message m{Practice::Message::Step,lesson.id,{},step,assisted};Practice::send(m);
    update();say();
}
void LessonGuide::next(){
    if(!card->next->isEnabled()||working||(shown.elapsed()<Fresh&&(finished||now().rule!="always")))return;
    if(!finished&&!satisfied()){update();return;} // the button may be a moment behind
    if(finished){
        const auto &all=lessons();for(int i=0;i+1<all.size();++i)if(all[i].id==lesson.id&&go)go(all[i+1].id);
        return;
    }
    if(step+1<lesson.steps.size())enter(step+1,false);else finish();
}
bool LessonGuide::satisfied(){
    const auto s=surface.state();seen.watch(start,s);return lessonRules().value(now().rule)(start,s,seen);
}
bool LessonGuide::goesOn()const{return automatic&&done&&earned&&!helped&&!held&&!working&&!finished&&refusal.isEmpty()&&now().rule!="always";}
void LessonGuide::complete(){
    if(std::exchange(recorded,true))return;
    Practice::send({Practice::Message::Finished,lesson.id,{},0,assisted});
}
bool LessonGuide::occupied()const{
    return QApplication::mouseButtons()!=Qt::NoButton||QApplication::activePopupWidget()||QApplication::activeModalWidget()!=(surface.window->isModal()?surface.window:nullptr)||
           QApplication::activeWindow()!=surface.window||!card->isVisible()||card->stay->hasFocus();
}
void LessonGuide::hold(){
    const bool focus=card->stay->hasFocus();held=true;update();if(focus)card->next->setFocus(Qt::OtherFocusReason);
}
void LessonGuide::back(){if(!working&&!finished&&step>0)enter(step-1,true);}
void LessonGuide::restart(){if(working)return;assisted=false;enter(0,true);}
void LessonGuide::doIt(){
    if(working||finished)return;
    working=assisted=helped=true;refusal.clear();update();Practice::send({Practice::Message::Step,lesson.id,{},step,assisted});say();
    QTimer::singleShot(1300,this,[this]{
        const auto from=lessonStart(lesson,step,plain),to=lessonStart(lesson,step+1,plain);
        surface.load(lessonStart(lesson,std::max(0,step-1),plain),from);start=surface.state();seen={};
        const auto after=[this]{working=false;update();say();};
        if(now().rule=="undoRedo"){
            surface.act("undo");update();
            QTimer::singleShot(1200,this,[this,after]{surface.act("redo");after();});
        }else if(now().rule=="playedStopped"){
            surface.act("play");QTimer::singleShot(2000,this,[this,after]{surface.act("stop");after();});
        }else if(now().rule=="undoneNow"){surface.act("undo");after();
        }else if(now().rule=="redoneNow"){surface.act("redo");after();
        }else if(now().rule.startsWith("played")){surface.act("play");after();}
        else{surface.load(from,to);after();}
    });
}
void LessonGuide::finish(){
    surface.act("stop");finished=true;shown.start();outline->hide();place={};hint.clear();refusal.clear();
    complete();
    card->bar->setValue(card->bar->maximum());card->count->setText(assisted?"✓ Completed with help":"✓ Completed");
    card->title->setText("✓ Tutorial completed");card->text->setText("Well done! You finished <b>"+lesson.title.toHtmlEscaped()+"</b>: "+rich(lesson.summary.left(1).toLower()+lesson.summary.mid(1)));
    card->keys->clear();card->why->setText(assisted?"Some steps were done for you. Try the lesson again whenever you like.":"Now try the same in your own work. This window is only for practice.");
    if(!lesson.own.isEmpty())card->keys->setText(rich(lesson.own));
    card->doIt->hide();card->stay->hide();card->more->hide();card->back->hide();card->explore->show();card->close->show();
    const auto &all=lessons();const bool last=all.last().id==lesson.id;card->next->setVisible(!last);card->next->setEnabled(!last);card->next->setText("Start &next tutorial");
    card->status->setText("<b>"+QString(CreatorCredit)+"</b>");card->compact(false);placed=false;position(true);say();report();
}
void LessonGuide::update(){
    if(!card)return;
    intoDialog();
    if(finished){if(surface.window->size()!=lastWindow)position(true);report();return;}
    if(!working){
        const auto s=surface.state();seen.watch(start,s);
        const auto rule=[&](const QString &name){return lessonRules().value(name)(start,s,seen);};
        const bool was=done;done=rule(now().rule);QString help;
        if(!done)for(const auto &h:now().hints)if(rule(h.when)){help=h.text;break;}
        if(done&&!was){refusal.clear();earned=acted;if(last())complete();}
        if(was!=done||help!=hint){hint=help;if(was!=done||!help.isEmpty())QTimer::singleShot(0,this,[this]{say();});}
    }
    const bool going=goesOn();
    if(!going||occupied())quiet.restart();
    else if(quiet.elapsed()>=(now().slow?LongPause:Pause)){next();return;}
    // Words, and not colour alone, tell what happened.
    const auto text=working?QString("Doing it for you…"):!refusal.isEmpty()?refusal:done?(now().rule=="always"?now().done:"✓ "+now().done+(going?(last()?" Finishing in a moment…":" Next step in a moment…"):last()?" Choose Finish when you are ready.":automatic?" Choose Next when you are ready.":"")):!hint.isEmpty()?hint:now().waiting;
    if(card->status->text()!=rich(text))card->status->setText(rich(text));
    card->next->setEnabled(done&&!working);card->doIt->setEnabled(!working&&!done);card->doIt->setVisible(now().rule!="always"&&!going);card->stay->setVisible(going);card->back->setEnabled(step>0&&!working);card->more->setEnabled(!working);
    if(done!=(card->next->property("ready").toBool())){card->next->setProperty("ready",done);auto f=card->next->font();f.setBold(done);card->next->setFont(f);}
    mark();position(false);report();
}
// For screen readers: what to do, where, and what is missing.
void LessonGuide::say(){
    if(!card)return;
    QString name;if(target){name=target->accessibleName();if(name.isEmpty())if(auto *b=qobject_cast<QAbstractButton*>(target.data()))name=b->text();if(name.isEmpty())name=target->toolTip();}
    card->setAccessibleName(finished?lesson.title+": finished":QString("%1, step %2 of %3: %4").arg(lesson.title).arg(step+1).arg(lesson.steps.size()).arg(now().title));
    QTextDocument d;d.setHtml(card->status->text());
    card->setAccessibleDescription(plainWords(finished?lesson.summary:now().text+" "+now().keys)+(name.isEmpty()?QString():" Marked control: "+name.remove('&')+".")+" "+d.toPlainText()+" F7 goes to the marked control, F6 to the card.");
    QAccessibleEvent e(card.data(),QAccessible::Alert);QAccessible::updateAccessibility(&e);
}
QRect LessonGuide::inWindow(QWidget *w,QRect r)const{
    for(QWidget *p=w;p&&p!=surface.window;p=p->parentWidget()){
        if(!p->isVisible()||p->isWindow())return {};
        r&=p->rect();r.translate(p->pos());
    }
    return r&surface.window->rect();
}
LessonGuide::Spot LessonGuide::pick(const QStringList &targets,bool scroll)const{
    const auto s=surface.state();
    for(const auto &t:targets){
        if(t.contains('?')&&!lessonRules().value(t.section('?',0,0))(start,s,seen))continue;
        const auto id=t.contains('?')?t.section('?',1):t;const auto at=surface.find(id);if(!at.first||!at.first->isVisible())continue;
        // Bring it into view once, and then leave the scroll bars alone.
        if(scroll&&id!=shownTarget)for(QWidget *p=at.first->parentWidget();p&&p!=surface.window;p=p->parentWidget())
            if(auto *a=qobject_cast<QScrollArea*>(p))if(a->widget()&&a->widget()->isAncestorOf(at.first))a->ensureWidgetVisible(at.first,10,10);
        const auto r=inWindow(at.first,at.second);if(r.width()>=6&&r.height()>=6)return {at.first,r,id};
    }
    return {};
}
void LessonGuide::mark(){
    const auto at=pick(now().targets,true);QWidget *found=at.widget;const QRect r=at.place;const QString name=at.name;
    if(name!=shownTarget){shownTarget=name;placed=false;if(found)QTimer::singleShot(0,this,[this]{say();});}
    target=found;
    if(r!=place){place=r;if(place.adjusted(-Line,-Line,Line,Line).intersects(card->geometry()))placed=false;}
    outline->setVisible(found);if(!found)return;
    const auto box=place.adjusted(-Line,-Line,Line,Line)&surface.window->rect();if(outline->geometry()!=box)outline->setGeometry(box);
    outline->raise();card->raise();
}
// The place that covers the least: never the control itself.
void LessonGuide::position(bool again){
    const auto window=surface.window->size();
    for(const bool small:{false,true}){
        if(!finished)card->compact(small);
        card->layout()->invalidate();card->layout()->activate();card->resize(card->width(),card->layout()->totalHeightForWidth(card->width()));const auto size=card->size();
        const bool over=place.adjusted(-Line,-Line,Line,Line).intersects(QRect(card->pos(),size));
        if(!again&&placed&&!over&&window==lastWindow&&(size==lastCard||surface.window->rect().contains(QRect(card->pos(),size)))){lastCard=size;return;} // longer words do not move it
        const QRect room(8,8,window.width()-size.width()-16,window.height()-size.height()-16);
        QVector<QPair<QRect,double>> others;double weight=3;
        for(const auto &n:surface.busy){const auto at=surface.find(n);if(at.first&&at.first->isVisible())others.append({inWindow(at.first,at.first->rect()),weight});weight*=.6;}
        const auto keep=place.adjusted(-Line-Gap,-Line-Gap,Line+Gap,Line+Gap);double best=-1;QPoint where;
        QVector<int> xs{room.left(),room.right(),room.center().x(),keep.right()+1,keep.left()-size.width(),place.left()},ys{room.top(),room.bottom(),room.center().y(),keep.bottom()+1,keep.top()-size.height(),place.top()};
        for(int i=1;i<8;++i){xs+=room.left()+room.width()*i/8;ys+=room.top()+room.height()*i/8;}
        for(int x:xs)for(int y:ys){
            const QRect r(QPoint(x,y),size);
            if(room.width()<0||room.height()<0||x<room.left()||x>room.left()+std::max(0,room.width())||y<room.top()||y>room.top()+std::max(0,room.height())||(!place.isEmpty()&&keep.intersects(r)))continue;
            double cost=1;for(const auto &o:others){const auto c=o.first&r;cost+=double(c.width())*c.height()*o.second;}
            if(!place.isEmpty())cost+=QLineF(r.center(),place.center()).length()*40;
            if(best<0||cost<best){best=cost;where=r.topLeft();}
        }
        if(best<0&&!small)continue;
        if(best>=0)card->move(where);
        lastWindow=window;lastCard=size;placed=true;return;
    }
}
// A window that the step opened blocks the one behind it. Say there what to
// do, in a place of its own, so that nothing of that window is covered.
void LessonGuide::intoDialog(){
    auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if(!d||d==surface.window||finished||qobject_cast<QMessageBox*>(d)||qobject_cast<QProgressDialog*>(d)||d->objectName()=="productionSaving"||!d->layout()||(note&&note->window()==d))return;
    delete note;
    auto *l=new QLabel("<b>"+QString("Step %1 of %2: ").arg(step+1).arg(lesson.steps.size())+rich(now().title)+"</b><br>"+rich(now().text)+"<br><small><b>F7</b> goes to OK.</small>");
    l->setObjectName("lessonDialogNote");l->setWordWrap(true);l->setTextFormat(Qt::RichText);l->setMinimumWidth(320);l->setMargin(8);
    l->setStyleSheet("border:2px solid #38bfd8; border-radius:6px;");l->setMinimumHeight(l->heightForWidth(320));
    if(auto *b=qobject_cast<QBoxLayout*>(d->layout()))b->insertWidget(0,l);
    else if(auto *f=qobject_cast<QFormLayout*>(d->layout()))f->insertRow(0,l);
    else if(auto *g=qobject_cast<QGridLayout*>(d->layout()))g->addWidget(l,g->rowCount(),0,1,-1);
    else{delete l;return;}
    auto *key=new QShortcut(QKeySequence(Qt::Key_F7),d);connect(key,&QShortcut::activated,l,[d]{
        for(auto *b:d->findChildren<QPushButton*>())if(b->isVisible()&&b->isDefault()){b->setFocus(Qt::TabFocusReason);return;}
    });
    note=l;d->layout()->activate();d->resize(d->size().expandedTo(d->sizeHint()).expandedTo(d->minimumSizeHint()));
    QAccessibleEvent e(l,QAccessible::Alert);QAccessible::updateAccessibility(&e);
}
void LessonGuide::toCard(){
    if(!card->isVisible())return;
    if(card->isAncestorOf(QApplication::focusWidget())){if(before)before->setFocus(Qt::ShortcutFocusReason);return;}
    before=QApplication::focusWidget();
    for(auto *b:{card->next,card->doIt,card->back,card->close})if(b->isVisible()&&b->isEnabled()){b->setFocus(Qt::ShortcutFocusReason);return;}
}
// Some controls of the designer have no keyboard way in. Here they do.
void LessonGuide::toTarget(){
    update();if(!card->isVisible()||finished||working)return;
    for(int i=0;i<2;++i){ // the first may be the button that opens the page of the second
        auto *w=now().keyTargets.isEmpty()?target.data():pick(now().keyTargets,false).widget;if(!w)return;
        if(auto *m=qobject_cast<QMenuBar*>(w)){
            for(auto *a:m->actions())if(a->menu()&&m->actionGeometry(a).intersects(place.translated(-m->mapTo(surface.window,QPoint())))){m->setActiveAction(a);return;}
        }
        auto *b=qobject_cast<QAbstractButton*>(w);
        if(!b||b->focusPolicy()!=Qt::NoFocus){
            if(w->focusPolicy()==Qt::NoFocus&&w->parentWidget()&&w->parentWidget()->focusPolicy()!=Qt::NoFocus)w=w->parentWidget(); // a list shows its rows in a part of itself
            w->setFocus(Qt::TabFocusReason);return;
        }
        b->click();update();
    }
}
bool LessonGuide::eventFilter(QObject *o,QEvent *e){
    // Any input starts the wait again, and so does reaching for the card.
    // Only input outside the card counts as an action of the learner.
    switch(e->type()){
    case QEvent::MouseButtonPress:case QEvent::MouseButtonDblClick:case QEvent::KeyPress:case QEvent::ShortcutOverride:case QEvent::InputMethod:case QEvent::Wheel:
        if(card&&o->isWidgetType()&&o!=card->menu&&o!=card&&!card->isAncestorOf(static_cast<QWidget*>(o)))acted=true;
        [[fallthrough]];
    case QEvent::MouseButtonRelease:case QEvent::KeyRelease:quiet.restart();break;
    case QEvent::Enter:if(card&&o->isWidgetType()&&(o==card||card->isAncestorOf(static_cast<QWidget*>(o))))quiet.restart();break;
    default:break;
    }
    if(o==surface.window&&e->type()==QEvent::Resize)QTimer::singleShot(0,this,[this]{placed=false;update();});
    // A message about something switched off stays until the next action.
    if((e->type()==QEvent::MouseButtonPress||e->type()==QEvent::KeyPress)&&!refusal.isEmpty()&&o->isWidgetType()&&!(card&&card->isAncestorOf(static_cast<QWidget*>(o))))refusal.clear();
    // A key of the card whose button is off must not type its letter into the artwork.
    if(card&&e->type()==QEvent::KeyPress&&o->isWidgetType()&&static_cast<QWidget*>(o)->window()==surface.window){
        const auto *key=static_cast<QKeyEvent*>(e);
        if(key->modifiers()==Qt::AltModifier)for(auto *b:card->findChildren<QAbstractButton*>())
            if(QKeySequence::mnemonic(b->text())==QKeySequence(int(Qt::ALT)|key->key()))return true;
    }
    return false;
}
// For the checks that use the real mouse and keyboard from outside.
void LessonGuide::report(){
    if(!qEnvironmentVariableIsSet("RBSB_PRACTICE_REPORT"))return;
    const double scale=surface.window->devicePixelRatioF();
    const auto box=[&](QWidget *w,QRect r){if(!w||!w->isVisible())return QJsonArray{};const auto p=w->mapToGlobal(r.topLeft());return QJsonArray{qRound(p.x()*scale),qRound(p.y()*scale),qRound(r.width()*scale),qRound(r.height()*scale)};};
    auto *w=surface.window;
    // What can be clicked in an open menu, list or window.
    QJsonObject open;
    if(auto *m=qobject_cast<QMenu*>(QApplication::activePopupWidget()))for(auto *a:m->actions()){if(!a->isSeparator())open[a->text().remove('&')]=box(m,m->actionGeometry(a));}
    else if(auto *p=QApplication::activePopupWidget())for(auto *v:p->findChildren<QAbstractItemView*>()){
        for(int i=0;v->model()&&i<v->model()->rowCount(v->rootIndex());++i){const auto at=v->model()->index(i,0,v->rootIndex());const auto r=v->visualRect(at)&v->viewport()->rect();if(r.height()>8&&open.size()<40)open[at.data().toString()]=box(v->viewport(),r);}
    }else if(auto *d=QApplication::activeModalWidget();d&&d!=w){
        for(auto *b:d->findChildren<QAbstractButton*>())if(b->isVisible())open[b->text().remove('&')]=box(b,b->rect());
        for(auto *c:d->findChildren<QComboBox*>())if(c->isVisible()&&!c->objectName().isEmpty())open[c->objectName()]=box(c,c->rect());
        for(auto *t:d->findChildren<QAbstractScrollArea*>())if(t->isVisible()&&(qobject_cast<QTextEdit*>(t)||qobject_cast<QPlainTextEdit*>(t)))open["text"]=box(t,t->rect());
    }
    QJsonArray handle;
    if(auto *bar=qobject_cast<QSlider*>(target.data())){
        QStyleOptionSlider option;option.initFrom(bar);option.orientation=bar->orientation();option.minimum=bar->minimum();option.maximum=bar->maximum();option.sliderPosition=bar->sliderPosition();option.sliderValue=bar->value();option.subControls=QStyle::SC_All;
        handle=box(bar,bar->style()->subControlRect(QStyle::CC_Slider,&option,QStyle::SC_SliderHandle,bar));
    }
    const QJsonObject o{{"open",open},{"handle",handle},{"lesson",lesson.id},{"step",step},{"id",now().id},{"done",done},{"finished",finished},{"working",working},{"going",goesOn()},{"automatic",automatic},{"slow",now().slow},{"stay",box(card->stay,card->stay->rect())},{"assisted",assisted},{"title",plainWords(card->title->text())},{"button",card->next->text().remove('&')},{"hint",hint},{"refused",refusal},
        {"target",place.isEmpty()?QJsonArray{}:box(w,place)},{"name",shownTarget},{"card",box(card,card->rect())},{"next",box(card->next,card->next->rect())},{"back",box(card->back,card->back->rect())},
        {"doIt",box(card->doIt,card->doIt->rect())},{"more",box(card->more,card->more->rect())},{"close",box(card->close,card->close->rect())},{"note",bool(note)},{"explore",box(card->explore,card->explore->rect())},{"focus",QApplication::focusWidget()?QApplication::focusWidget()->objectName():QString()},{"window",surface.window->windowTitle()}};
    const auto text=QJsonDocument(o).toJson(QJsonDocument::Compact);if(text==reported)return;
    reported=text;QSaveFile f(Practice::root()+"/report.json");if(f.open(QIODevice::WriteOnly)){f.write(text);f.commit();}
}
