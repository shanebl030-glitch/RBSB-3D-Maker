#include "timeline_editor.h"
#include "preview_scaler.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QLabel>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QScrollArea>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QPixmap>
#include <QPolygon>
#include <QMouseEvent>
#include <QTimer>
#include <QElapsedTimer>
#include <QColorDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QStandardPaths>
#include <QDir>
#include <QSaveFile>
#include <QFileInfo>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QFontMetrics>
#include <utility>

namespace {
constexpr int Header=32,RowHeight=32,NameWidth=205,RightPad=30;
class CurveView final:public QWidget{
public:
    TrackEase easing=TrackEase::Linear;int a=25,b=75;
    explicit CurveView(QWidget *p=nullptr):QWidget(p){setMinimumHeight(64);setMaximumHeight(100);}
protected:
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(),QColor("#111c28"));
        const QRectF plot=QRectF(rect()).adjusted(8,8,-8,-8);
        auto point=[&](double x,double y){return QPointF(plot.left()+x*plot.width(),plot.bottom()-std::clamp(y,-.2,1.3)*plot.height()/1.3);};
        p.setPen(QColor("#38495b"));p.drawLine(point(0,0),point(1,0));p.drawLine(point(0,1),point(1,1));p.drawLine(point(0,0),point(0,1));p.drawLine(point(1,0),point(1,1));
        p.setPen(QPen(QColor("#53dae4"),2));QPainterPath path;path.moveTo(point(0,0));
        for(int i=1;i<=100;++i)path.lineTo(point(i/100.,trackEasing(easing,i/100.,a,b)));
        p.drawPath(path);
    }
};
class TrackCanvas final:public QWidget{
    AnimationSettings &settings;const TimelineTargets &targets;
    int selectedTrack=0,selectedKey=-1,playhead=0,dragTrack=-1,dragKey=-1;
    int trackWidth()const{return std::max(1,width()-NameWidth-RightPad);}
    int xpos(int time)const{return NameWidth+qRound(time*trackWidth()/1000.);}
    int timeAt(int x)const{return qBound(0,qRound((x-NameWidth)*1000./trackWidth()),1000);}
public:
    std::function<void(int,int)> select;
    std::function<void(int)> scrub;
    std::function<void(int,int,int)> moveKey;
    TrackCanvas(AnimationSettings &s,const TimelineTargets &t):settings(s),targets(t){setObjectName("timelineCanvas");setMinimumWidth(650);setMouseTracking(true);setToolTip("Click ruler to scrub; drag a diamond to move a keyframe. Select a row to edit its track.");}
    void refresh(int track,int key,int pos){selectedTrack=track;selectedKey=key;playhead=pos;setMinimumHeight(Header+RowHeight*int(settings.tracks.size())+3);update();}
protected:
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),QColor("#101924"));
        p.fillRect(0,0,width(),Header,QColor("#263645"));
        p.setPen(QColor("#c2d0db"));p.drawText(QRect(10,0,NameWidth-20,Header),Qt::AlignVCenter,"TRACK");
        for(int i=0;i<=10;++i){
            int x=xpos(i*100);p.setPen(QColor("#435365"));p.drawLine(x,Header-5,x,height());
            if(i%2==0){p.setPen(QColor("#a8bac9"));p.drawText(QRect(x-30,0,60,Header-2),Qt::AlignCenter,QString::number(settings.durationMs*i/10000.,'f',1)+"s");}
        }
        for(int i=0;i<settings.tracks.size();++i){
            const auto &t=settings.tracks[i];const int y=Header+i*RowHeight;
            p.fillRect(0,y,NameWidth,RowHeight,i==selectedTrack?QColor("#244b59"):QColor(i%2?"#1a2633":"#202e3c"));
            if(i==selectedTrack)p.fillRect(NameWidth,y,trackWidth(),RowHeight,QColor(49,122,143,40));
            p.setPen(t.enabled?QColor("#e2ecf5"):QColor("#7a8792"));
            p.drawText(QRect(10,y,NameWidth-16,RowHeight),Qt::AlignVCenter,fontMetrics().elidedText(timelineTrackName(t.target,t.index,targets),Qt::ElideRight,NameWidth-18));
            p.setPen(QColor("#324354"));p.drawLine(0,y+RowHeight-1,width(),y+RowHeight-1);
            const int mid=y+RowHeight/2;
            if(!t.keys.isEmpty()){
                p.setPen(QPen(t.enabled?QColor("#387c90"):QColor("#525e68"),3));p.drawLine(xpos(t.keys.first().pose.time),mid,xpos(t.keys.last().pose.time),mid);
            }
            for(int k=0;k<t.keys.size();++k){
                int x=xpos(t.keys[k].pose.time);bool active=i==selectedTrack&&k==selectedKey;
                p.setBrush(active?QColor("#ffcb70"):t.enabled?QColor("#52d4e1"):QColor("#71818c"));p.setPen(QPen(active?Qt::white:QColor("#172632"),1));
                QPolygon diamond;diamond<<QPoint(x,mid-7)<<QPoint(x+7,mid)<<QPoint(x,mid+7)<<QPoint(x-7,mid);p.drawPolygon(diamond);
            }
        }
        p.setPen(QPen(QColor("#ffb75e"),2));p.drawLine(xpos(playhead),0,xpos(playhead),height());
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton)return;
        const int x=qRound(e->position().x()),y=qRound(e->position().y());
        if(y<Header){if(x>=NameWidth&&scrub)scrub(timeAt(x));return;}
        const int row=(y-Header)/RowHeight;if(row<0||row>=settings.tracks.size())return;
        int key=-1,best=11;
        if(x>=NameWidth)for(int k=0;k<settings.tracks[row].keys.size();++k){
            const int dist=std::abs(x-xpos(settings.tracks[row].keys[k].pose.time));if(dist<best){key=k;best=dist;}
        }
        if(select)select(row,key);
        if(key>=0){dragTrack=row;dragKey=key;if(scrub)scrub(settings.tracks[row].keys[key].pose.time);}
        else if(x>=NameWidth&&scrub)scrub(timeAt(x));
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(dragTrack>=0&&dragKey>=0&&(e->buttons()&Qt::LeftButton)&&moveKey)moveKey(dragTrack,dragKey,timeAt(qRound(e->position().x())));
    }
    void mouseReleaseEvent(QMouseEvent *)override{dragTrack=dragKey=-1;}
};
class TimelineDialog final:public QDialog{
    AnimationSettings draft;TimelineTargets targets;TimelineRenderer renderer;
    int track=0,key=0,pos=0;bool syncing=false,playing=false;
    QColor keyColour=Qt::white;
    QDoubleSpinBox *duration=nullptr;QSpinBox *fps=nullptr;QCheckBox *loop=nullptr,*enabled=nullptr;
    QPushButton *play=nullptr,*addTrack=nullptr,*removeTrack=nullptr,*addKey=nullptr,*removeKey=nullptr,*insertMotion=nullptr,*colourButton=nullptr;
    QLabel *preview=nullptr,*readout=nullptr,*selected=nullptr;TrackCanvas *canvas=nullptr;CurveView *curve=nullptr;
    QComboBox *ease=nullptr;QSpinBox *time=nullptr,*x=nullptr,*y=nullptr,*zoom=nullptr,*rx=nullptr,*ry=nullptr,*rz=nullptr,*opacity=nullptr,*intensity=nullptr,*perspective=nullptr,*curveA=nullptr,*curveB=nullptr;
    QFormLayout *form=nullptr;QTimer clock,renderTimer,settleTimer;PreviewScaler scaler;QElapsedTimer elapsed;int originFrame=0;
    TimelineTrack *currentTrack(){return track>=0&&track<draft.tracks.size()?&draft.tracks[track]:nullptr;}
    TimelineKey *currentKey(){auto *t=currentTrack();return t&&key>=0&&key<t->keys.size()?&t->keys[key]:nullptr;}
    int currentFrame()const{return qRound(pos*animationIntervals(draft)/1000.);}
    void setPos(int value){pos=qBound(0,value,1000);canvas->refresh(track,key,pos);readout->setText(QString("%1 / %2  ·  %3 s").arg(currentFrame()).arg(animationIntervals(draft)).arg(double(currentFrame())/draft.fps,0,'f',2));queueRender();}
    void queueRender(){if(!renderTimer.isActive())renderTimer.start(30);}
    void renderNow(bool moving=false){
        if(!renderer){preview->setText("3D preview unavailable");return;}
        // Reduced resolution only while moving; a native frame always follows.
        if(moving&&!playing)settleTimer.start(150);
        else if(!moving)settleTimer.stop();
        QElapsedTimer cost;cost.start();
        auto image=renderer(draft,currentFrame(),scaler.size(preview,moving));
        if(image.isNull()){preview->setText("3D preview unavailable for this artwork");return;}
        scaler.rendered(moving,cost.elapsed());PreviewScaler::show(preview,image);
    }
    void pause(){if(playing){settleTimer.start(120);playing=false;clock.stop();play->setText("Play");}}
    void startPlayback(){
        if(playing){pause();return;}if(pos>=1000)setPos(0);
        originFrame=currentFrame();elapsed.start();playing=true;play->setText("Pause");clock.start(35);
    }
    void tick(){
        const int f=animationFrameAt(draft,originFrame,elapsed.elapsed());
        setPos(qRound(f*1000./animationIntervals(draft)));
        if(!draft.loop&&f>=animationIntervals(draft))pause();
    }
    void showField(QWidget *w,bool show){w->setVisible(show);if(auto *l=form->labelForField(w))l->setVisible(show);}
    void sync(){
        syncing=true;auto *t=currentTrack();auto *k=currentKey();
        enabled->setEnabled(t);enabled->setChecked(t&&t->enabled);
        selected->setText(t?timelineTrackName(t->target,t->index,targets):"Select a track");
        removeTrack->setEnabled(t&&draft.tracks.size()>1);addTrack->setEnabled(draft.tracks.size()<64);
        addKey->setEnabled(t&&t->keys.size()<64);removeKey->setEnabled(k&&t->keys.size()>1);insertMotion->setEnabled(t&&t->target!=TrackTarget::Light);
        const bool light=t&&t->target==TrackTarget::Light,cam=t&&t->target==TrackTarget::Camera;
        for(auto *w:{time,x,y,zoom,rx,ry,rz,opacity,intensity,perspective,curveA,curveB})w->setEnabled(k);
        ease->setEnabled(k);colourButton->setEnabled(k);
        showField(x,!light);showField(y,!light);showField(zoom,!light);showField(rz,!light);showField(opacity,!light&&!cam);
        showField(intensity,light);showField(colourButton,light);showField(perspective,cam);
        if(auto *l=qobject_cast<QLabel*>(form->labelForField(rx)))l->setText(light?"Elevation offset":"Rotate X");
        if(auto *l=qobject_cast<QLabel*>(form->labelForField(ry)))l->setText(light?"Azimuth offset":"Rotate Y");
        if(k){
            time->setRange(key>0?t->keys[key-1].pose.time+1:0,key+1<t->keys.size()?t->keys[key+1].pose.time-1:1000);
            time->setValue(k->pose.time);x->setValue(k->pose.x);y->setValue(k->pose.y);zoom->setValue(k->pose.zoom);rx->setValue(k->pose.rx);
            ry->setValue(k->pose.ry);rz->setValue(k->pose.rz);opacity->setValue(k->pose.opacity);ease->setCurrentIndex(int(k->easing));
            curveA->setValue(k->curveA);curveB->setValue(k->curveB);intensity->setValue(k->intensity);perspective->setValue(k->perspective);keyColour=k->colour;
        }
        colourButton->setText(keyColour.name());colourButton->setStyleSheet(QString("QPushButton { background:%1; color:%2; }").arg(keyColour.name(),keyColour.lightness()>130?"#111111":"#ffffff"));
        showField(curveA,k&&k->easing==TrackEase::Custom);showField(curveB,k&&k->easing==TrackEase::Custom);
        curve->easing=k?k->easing:TrackEase::Linear;curve->a=k?k->curveA:25;curve->b=k?k->curveB:75;curve->update();
        canvas->refresh(track,key,pos);syncing=false;setPos(pos);
    }
    void changeKey(){
        if(syncing)return;auto *k=currentKey();if(!k)return;pause();
        const int oldTime=k->pose.time;
        k->pose={time->value(),x->value(),y->value(),zoom->value(),rx->value(),ry->value(),rz->value(),opacity->value()};
        k->easing=TrackEase(ease->currentIndex());k->curveA=curveA->value();k->curveB=curveB->value();k->intensity=intensity->value();k->perspective=perspective->value();k->colour=keyColour;
        if(oldTime!=k->pose.time)pos=k->pose.time;
        sync();
    }
    void chooseTrack(){
        pause();QDialog d(this);d.setWindowTitle("Add animation track");QFormLayout f(&d);
        auto *target=new QComboBox;const QStringList labels={"Whole artwork","All lettering","Board / frame","Character","Word","Line","Camera","Light"};for(int i=0;i<labels.size();++i)if(targets.allowed.isEmpty()||targets.allowed.contains(TrackTarget(i)))target->addItem(labels[i],i);f.addRow("Target",target);
        auto *part=new QComboBox;f.addRow("Object",part);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);f.addRow(buttons);
        auto refresh=[&]{
            part->clear();const auto type=TrackTarget(target->currentData().toInt());
            QStringList list;
            switch(type){case TrackTarget::Character:list=targets.characters;break;case TrackTarget::Word:list=targets.words;break;case TrackTarget::Line:list=targets.lines;break;case TrackTarget::Light:list={"Light 1","Light 2","Light 3"};break;default:list={type==TrackTarget::Support&&!targets.support?"Board / frame (not present)":timelineTrackName(type)};break;}
            for(int i=0;i<list.size();++i){
                bool exists=false;for(const auto &t:draft.tracks)if(t.target==type&&t.index==i){exists=true;break;}
                if(!exists)part->addItem((type==TrackTarget::Character||type==TrackTarget::Word||type==TrackTarget::Line)?QString("%1 · %2").arg(i+1).arg(list[i]):list[i],i);
            }
            buttons->button(QDialogButtonBox::Ok)->setEnabled(part->count()>0);
        };
        connect(target,&QComboBox::currentIndexChanged,&d,[&]{refresh();});connect(buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        refresh();if(d.exec()!=QDialog::Accepted||part->currentIndex()<0)return;
        TimelineTrack t;t.target=TrackTarget(target->currentData().toInt());t.index=part->currentData().toInt();TimelineKey first,last;last.pose.time=1000;t.keys={first,last};
        draft.tracks.append(t);track=int(draft.tracks.size())-1;key=0;pos=0;sync();
    }
    void insertKey(){
        pause();auto *t=currentTrack();if(!t)return;
        for(int i=0;i<t->keys.size();++i)if(t->keys[i].pose.time==pos){key=i;sync();return;}
        if(t->keys.size()>=64)return;
        auto k=timelineKeyAt(*t,pos);int i=0;while(i<t->keys.size()&&t->keys[i].pose.time<pos)++i;
        t->keys.insert(i,k);key=i;sync();
    }
    void motionDialog(){
        auto *t=currentTrack();if(!t||t->target==TrackTarget::Light)return;pause();
        QDialog d(this);d.setWindowTitle("Insert motion into selected track");QFormLayout f(&d);
        auto *presets=new QComboBox;for(int i=0;i<animationPresets().size();++i){
            const auto &preset=animationPresets()[i];TimelineTrack test;
            if(insertTimelineMotion(test,preset.settings,0,1000))presets->addItem(preset.name,i);
        }f.addRow("Motion",presets);
        auto *start=new QSpinBox,*end=new QSpinBox;start->setRange(0,984);end->setRange(16,1000);start->setValue(std::min(pos,750));end->setValue(std::min(1000,start->value()+250));f.addRow("Start (0–1000)",start);f.addRow("End (0–1000)",end);
        auto *note=new QLabel("Samples the chosen motion into 17 editable keyframes. Existing keys inside the selected interval are replaced.");note->setWordWrap(true);f.addRow(note);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);f.addRow(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        if(d.exec()!=QDialog::Accepted)return;
        if(presets->currentIndex()<0||!insertTimelineMotion(*t,animationPresets()[presets->currentData().toInt()].settings,start->value(),end->value())){QMessageBox::warning(this,"Cannot insert motion","Choose a range at least 16 units long and keep the track within 64 keys.");return;}
        pos=start->value();key=0;while(key<t->keys.size()-1&&t->keys[key].pose.time<pos)++key;sync();
    }
    QString presetFolder(){const auto dir=QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("Animation Presets");QDir().mkpath(dir);return dir;}
    void savePreset(){
        pause();auto path=QFileDialog::getSaveFileName(this,"Save animation preset",QDir(presetFolder()).filePath("My animation.rbsbanim"),"RBSB animation preset (*.rbsbanim)");
        if(path.isEmpty())return;if(!path.endsWith(".rbsbanim",Qt::CaseInsensitive))path+=".rbsbanim";
        const auto bytes=encodeTimelinePreset(draft);QSaveFile file(path);file.setDirectWriteFallback(false);
        if(bytes.isEmpty()||!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())QMessageBox::warning(this,"Save failed","The animation preset could not be saved.");
    }
    void loadPreset(){
        pause();const auto path=QFileDialog::getOpenFileName(this,"Open animation preset",presetFolder(),"RBSB animation preset (*.rbsbanim)");if(path.isEmpty())return;
        QFile file(path);AnimationSettings a;QString error;
        if(!file.open(QIODevice::ReadOnly)||file.size()>1024*1024||!decodeTimelinePreset(file.readAll(),a,error)){QMessageBox::warning(this,"Open failed",error.isEmpty()?"Unable to read the animation preset.":error);return;}
        a.previewSpeed=draft.previewSpeed;draft=a;track=0;key=0;pos=0;syncing=true;duration->setValue(draft.durationMs/1000.);fps->setValue(draft.fps);loop->setChecked(draft.loop);syncing=false;sync();
    }
public:
    TimelineDialog(QWidget *parent,const AnimationSettings &a,const TimelineTargets &names,const TimelineRenderer &render):QDialog(parent),draft(timelineFromAnimation(a)),targets(names),renderer(render){
        setObjectName("timelineEditorDialog");setWindowTitle("Professional animation timeline");resize(1220,830);setMinimumSize(860,660);
        auto *layout=new QVBoxLayout(this);layout->setSpacing(8);
        auto *top=new QHBoxLayout;layout->addLayout(top);
        play=new QPushButton("Play");play->setObjectName("timelinePlay");top->addWidget(play);
        auto *first=new QPushButton("First frame"),*last=new QPushButton("Last frame");top->addWidget(first);top->addWidget(last);
        top->addWidget(new QLabel("Duration"));duration=new QDoubleSpinBox;duration->setRange(.25,60);duration->setDecimals(3);duration->setSuffix(" s");duration->setValue(draft.durationMs/1000.);top->addWidget(duration);
        top->addWidget(new QLabel("FPS"));fps=new QSpinBox;fps->setRange(1,60);fps->setValue(draft.fps);top->addWidget(fps);
        loop=new QCheckBox("Loop");loop->setChecked(draft.loop);top->addWidget(loop);top->addStretch();readout=new QLabel;top->addWidget(readout);
        auto *main=new QHBoxLayout;layout->addLayout(main,2);
        auto *previewBox=new QVBoxLayout;main->addLayout(previewBox,3);preview=new QLabel("Rendering…");preview->setObjectName("timelinePreview");preview->setAlignment(Qt::AlignCenter);preview->setMinimumSize(330,200);preview->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);preview->setStyleSheet("background:#0a111b;border:1px solid #344656;");previewBox->addWidget(preview,1);
        auto *note=new QLabel(a.mode==MotionMode::Timeline||a.mode==MotionMode::None?"Real 3D preview · Preview mesh · export quality remains independent":
            "Real 3D preview · Compatible whole-artwork presets are sampled as editable keys; other presets start a new timeline. Cancel preserves existing motion.");note->setWordWrap(true);previewBox->addWidget(note);
        auto *properties=new QVBoxLayout;main->addLayout(properties,2);selected=new QLabel;selected->setStyleSheet("font-weight:bold;");selected->setWordWrap(true);properties->addWidget(selected);
        form=new QFormLayout;form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);properties->addLayout(form);
        auto spin=[&](QString label,int lo,int hi,QString suffix={}){auto *s=new QSpinBox;s->setRange(lo,hi);s->setSuffix(suffix);s->setKeyboardTracking(false);form->addRow(label,s);return s;};
        time=spin("Key time",0,1000);time->setObjectName("timelineKeyTime");x=spin("Move X",-250,250,"%");y=spin("Move Y",-250,250,"%");zoom=spin("Scale / zoom",5,300,"%");
        rx=spin("Rotate X",-720,720,"°");ry=spin("Rotate Y",-720,720,"°");rz=spin("Rotate Z",-720,720,"°");opacity=spin("Opacity",0,100,"%");opacity->setObjectName("timelineKeyOpacity");
        intensity=spin("Intensity",0,200,"%");perspective=spin("Perspective",0,45,"%");colourButton=new QPushButton;form->addRow("Light colour",colourButton);
        ease=new QComboBox;ease->addItems(trackEasingNames());form->addRow("Ease to next key",ease);curveA=spin("Curve control 1",0,100,"%");curveB=spin("Curve control 2",0,100,"%");curve=new CurveView;properties->addWidget(curve);properties->addStretch();
        auto *bar=new QHBoxLayout;layout->addLayout(bar);
        auto btn=[&](QString text,const char *name){auto *b=new QPushButton(text);b->setObjectName(name);bar->addWidget(b);return b;};
        addTrack=btn("Add track…","timelineAddTrack");removeTrack=btn("Remove track","timelineRemoveTrack");enabled=new QCheckBox("Track enabled");bar->addWidget(enabled);bar->addStretch();
        addKey=btn("Add key","timelineAddKey");removeKey=btn("Delete key","timelineDeleteKey");insertMotion=btn("Insert motion…","timelineInsertMotion");
        auto *scroller=new QScrollArea;scroller->setWidgetResizable(true);scroller->setMinimumHeight(150);canvas=new TrackCanvas(draft,targets);scroller->setWidget(canvas);layout->addWidget(scroller,1);
        auto *bottom=new QHBoxLayout;layout->addLayout(bottom);auto *load=new QPushButton("Open preset…"),*save=new QPushButton("Save preset…");bottom->addWidget(load);bottom->addWidget(save);
        auto *hint=new QLabel("Drag keys or edit values · Times 0–1000");bottom->addWidget(hint,1);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Apply timeline");buttons->button(QDialogButtonBox::Ok)->setObjectName("timelineApply");bottom->addWidget(buttons);
        clock.setTimerType(Qt::PreciseTimer);renderTimer.setSingleShot(true);
        connect(&clock,&QTimer::timeout,this,[this]{tick();});connect(&renderTimer,&QTimer::timeout,this,[this]{renderNow(playing||scaler.draftFirst());});
        settleTimer.setSingleShot(true);connect(&settleTimer,&QTimer::timeout,this,[this]{if(!playing)renderNow();});
        connect(play,&QPushButton::clicked,this,[this]{startPlayback();});connect(first,&QPushButton::clicked,this,[this]{pause();setPos(0);});connect(last,&QPushButton::clicked,this,[this]{pause();setPos(1000);});
        connect(duration,&QDoubleSpinBox::valueChanged,this,[this](double v){if(!syncing){pause();draft.durationMs=qRound(v*1000);setPos(pos);}});
        connect(fps,&QSpinBox::valueChanged,this,[this](int v){if(!syncing){pause();draft.fps=v;setPos(pos);}});connect(loop,&QCheckBox::toggled,this,[this](bool b){if(!syncing){pause();draft.loop=b;}});
        for(auto *s:{time,x,y,zoom,rx,ry,rz,opacity,intensity,perspective,curveA,curveB})connect(s,&QSpinBox::valueChanged,this,[this]{changeKey();});
        connect(ease,&QComboBox::currentIndexChanged,this,[this]{changeKey();});connect(colourButton,&QPushButton::clicked,this,[this]{const auto c=QColorDialog::getColor(keyColour,this,"Light colour");if(c.isValid()){keyColour=c;changeKey();}});
        connect(addTrack,&QPushButton::clicked,this,[this]{chooseTrack();});
        connect(removeTrack,&QPushButton::clicked,this,[this]{pause();if(draft.tracks.size()<=1||!currentTrack())return;draft.tracks.removeAt(track);track=std::min(track,int(draft.tracks.size())-1);key=0;sync();});
        connect(enabled,&QCheckBox::toggled,this,[this](bool b){if(!syncing)if(auto *t=currentTrack()){pause();t->enabled=b;sync();}});
        connect(addKey,&QPushButton::clicked,this,[this]{insertKey();});
        connect(removeKey,&QPushButton::clicked,this,[this]{pause();auto *t=currentTrack();if(!t||!currentKey()||t->keys.size()<=1)return;t->keys.removeAt(key);key=std::min(key,int(t->keys.size())-1);sync();});
        connect(insertMotion,&QPushButton::clicked,this,[this]{motionDialog();});
        connect(load,&QPushButton::clicked,this,[this]{loadPreset();});connect(save,&QPushButton::clicked,this,[this]{savePreset();});
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);connect(buttons,&QDialogButtonBox::accepted,this,[this]{if(validAnimation(draft))accept();else QMessageBox::warning(this,"Invalid timeline","Check keyframe ranges and track limits.");});
        canvas->select=[this](int t,int k){pause();track=t;key=k;sync();};
        canvas->scrub=[this](int p){pause();setPos(p);};
        canvas->moveKey=[this](int t,int k,int to){pause();auto &keys=draft.tracks[t].keys;keys[k].pose.time=qBound(k>0?keys[k-1].pose.time+1:0,to,k+1<keys.size()?keys[k+1].pose.time-1:1000);track=t;key=k;pos=keys[k].pose.time;sync();};
        sync();
    }
    const AnimationSettings &timelineSettings()const{return draft;}
protected:
    void resizeEvent(QResizeEvent *e)override{QDialog::resizeEvent(e);queueRender();}
};
}
bool editProfessionalTimeline(QWidget *parent,AnimationSettings &settings,const TimelineTargets &targets,const TimelineRenderer &render){
    TimelineDialog dialog(parent,settings,targets,render);
    if(dialog.exec()!=QDialog::Accepted)return false;
    settings=dialog.timelineSettings();return true;
}
