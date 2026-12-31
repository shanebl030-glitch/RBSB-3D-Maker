#include "animation_panel.h"
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QTableWidget>
#include <QHeaderView>
#include <QMessageBox>
#include <QSet>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>


namespace {
bool wholeOnly(MotionMode m){
    return animationIsCrawl(m)||m==MotionMode::CustomKeys||m==MotionMode::Timeline||m==MotionMode::Shimmer||m==MotionMode::ColourCycle||m==MotionMode::Spotlight||m==MotionMode::None;
}
struct PreviewSessionGuard{
    std::function<void()> end;
    ~PreviewSessionGuard(){if(end)end();}
};
QString scopeLabel(MotionScope s){return QStringList{"Whole artwork","Characters","Words","Lines"}.value(int(s));}
class TemplatePreview final:public QWidget{
    AnimationSettings motion;QElapsedTimer clock;QTimer timer;TimelineRenderer renderer;QImage rendered;int lastFrame=-1;
public:
    explicit TemplatePreview(const TimelineRenderer &r,QWidget *p=nullptr):QWidget(p),renderer(r){
        setMinimumSize(320,210);clock.start();timer.setInterval(renderer?70:33);
        connect(&timer,&QTimer::timeout,this,[this]{
            if(renderer){const int n=animationIntervals(motion);const int f=std::clamp(int((clock.elapsed()%(motion.durationMs+600))*n/std::max(1,motion.durationMs)),0,n);
                if(f!=lastFrame){rendered=renderer(motion,f,QSize(480,270));lastFrame=f;}}
            update();
        });timer.start();
    }
    void setMotion(const AnimationSettings &s){motion=s;clock.restart();lastFrame=-1;rendered=QImage{};update();}
protected:
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::TextAntialiasing);
        p.fillRect(rect(),QColor("#0a121c"));
        if(!rendered.isNull()){
            const QSize fitted=rendered.size().scaled(size(),Qt::KeepAspectRatio);const QRect area(QPoint((width()-fitted.width())/2,(height()-fitted.height())/2),fitted);
            p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawImage(area,rendered);return;
        }
        p.setPen(QColor("#243b4b"));
        for(int x=0;x<width();x+=24)p.drawLine(x,0,x,height());
        for(int y=0;y<height();y+=24)p.drawLine(0,y,width(),y);
        const int n=animationIntervals(motion);
        const int frame=int((clock.elapsed()%(motion.durationMs+600))*n/std::max(1,motion.durationMs));
        const auto whole=animationSample(motion,frame);
        const auto scope=animationScope(motion);
        const QStringList lines={"RBSB 3D","MOTION STUDIO"};
        struct Token{QString text;QPointF pos;int group;};QVector<Token> tokens;
        const qreal unit=std::min(width()/13.,height()/8.);
        QFont f=font();f.setBold(true);f.setPixelSize(int(unit*.83));p.setFont(f);QFontMetricsF fm(f);
        int groups=0;
        for(int line=0;line<lines.size();++line){
            const auto str=lines[line];qreal x=-fm.horizontalAdvance(str)/2;
            if(scope==MotionScope::Line||scope==MotionScope::Artwork){
                tokens.push_back({str,{0,(line-.5)*1.55*unit},scope==MotionScope::Line?groups++:-1});continue;
            }
            const auto words=scope==MotionScope::Word?str.split(' '):QStringList{};
            if(scope==MotionScope::Word){for(const auto &w:words){qreal wdx=fm.horizontalAdvance(w);tokens.push_back({w,{x+wdx/2,(line-.5)*1.55*unit},groups++});x+=wdx+fm.horizontalAdvance(" ");}}
            else for(const QChar c:str){QString w(c);qreal wdx=fm.horizontalAdvance(w);if(!c.isSpace())tokens.push_back({w,{x+wdx/2,(line-.5)*1.55*unit},groups++});x+=wdx;}
        }
        p.translate(width()/2.,height()/2.);
        auto pose=[&](const AnimationSample &a,qreal travel){
            p.translate(a.x*travel,-a.y*travel);p.rotate(-a.angles.z());
            p.scale(a.scale*std::cos(a.angles.y()*3.14159265/180),a.scale*std::cos(a.angles.x()*3.14159265/180));
        };
        if(!whole.grouped){pose(whole,unit*4);p.setOpacity(whole.opacity);}
        for(const auto &t:tokens){
            p.save();p.translate(t.pos);
            const auto local=groupAnimationSample(whole,t.group,groups);
            if(whole.grouped){pose(local,unit*1.6);p.setOpacity(local.opacity);}
            const QRectF r(-fm.horizontalAdvance(t.text)/2,-fm.height()/2,fm.horizontalAdvance(t.text),fm.height());
            QColor colour("#52d2eb");if(motion.mode==MotionMode::ColourCycle)colour=QColor::fromHsvF(std::fmod(whole.hue+1.f,1.f),.65,.93);
            p.setPen(QColor("#153747"));p.drawText(r.translated(2,3),Qt::AlignCenter,t.text);
            p.setPen(colour.lighter(int(100+whole.lightSweep*35)));p.drawText(r,Qt::AlignCenter,t.text);p.restore();
        }
    }
};
int chooseTemplate(QWidget *parent,int current,const TimelineRenderer &renderer){
    QDialog dlg(parent);dlg.setObjectName("animationLibraryDialog");dlg.setWindowTitle("Animation library");dlg.resize(850,530);
    auto *layout=new QVBoxLayout(&dlg);auto *filters=new QHBoxLayout;layout->addLayout(filters);
    auto *search=new QLineEdit;search->setPlaceholderText("Search motions…");search->setObjectName("animationLibrarySearch");filters->addWidget(search,1);
    auto *cat=new QComboBox;cat->addItem("All categories");QSet<QString> seen;
    for(const auto &item:animationPresets())if(!seen.contains(item.category)){seen.insert(item.category);cat->addItem(item.category);}filters->addWidget(cat);
    auto *body=new QHBoxLayout;layout->addLayout(body,1);auto *list=new QListWidget;list->setObjectName("animationLibraryList");body->addWidget(list,1);
    auto *right=new QVBoxLayout;body->addLayout(right,1);auto *preview=new TemplatePreview(renderer);preview->setObjectName("animation3DPreview");right->addWidget(preview,1);
    auto *caption=new QLabel("Live 3D artwork preview · motion diagram fallback if graphics are unavailable");caption->setWordWrap(true);right->addWidget(caption);
    auto *details=new QLabel;details->setWordWrap(true);right->addWidget(details);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Apply template");layout->addWidget(buttons);
    auto refresh=[&]{
        list->clear();const auto query=search->text().trimmed();
        for(int i=0;i<animationPresets().size();++i){
            const auto &v=animationPresets()[i];
            if(cat->currentIndex()!=0&&v.category!=cat->currentText())continue;
            if(!query.isEmpty()&&!(v.name+" "+v.description+" "+v.category).contains(query,Qt::CaseInsensitive))continue;
            auto *item=new QListWidgetItem(v.name,list);item->setData(Qt::UserRole,i);if(i==current)list->setCurrentItem(item);
        }
        if(!list->currentItem()&&list->count())list->setCurrentRow(0);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(list->currentItem()!=nullptr);
        if(!list->currentItem())details->setText("No matching templates.");
    };
    QObject::connect(list,&QListWidget::currentItemChanged,&dlg,[&](QListWidgetItem *item){if(!item)return;const auto &v=animationPresets()[item->data(Qt::UserRole).toInt()];preview->setMotion(v.settings);details->setText(v.description+"\n"+scopeLabel(animationScope(v.settings))+" · "+QString::number(v.settings.durationMs/1000.)+" s");});
    QObject::connect(search,&QLineEdit::textChanged,&dlg,[&]{refresh();});QObject::connect(cat,&QComboBox::currentIndexChanged,&dlg,[&]{refresh();});
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);QObject::connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
    QObject::connect(list,&QListWidget::itemDoubleClicked,&dlg,[&]{dlg.accept();});
    refresh();search->setFocus();return dlg.exec()==QDialog::Accepted&&list->currentItem()?list->currentItem()->data(Qt::UserRole).toInt():-1;
}
bool editMotionSettings(QWidget *parent,AnimationSettings &a){
    QDialog d(parent);d.setWindowTitle("Advanced motion settings");auto *form=new QFormLayout(&d);
    auto *scope=new QComboBox;scope->addItems({"Whole artwork","Characters","Words","Lines"});scope->setCurrentIndex(int(animationScope(a)));scope->setEnabled(!wholeOnly(a.mode));form->addRow("Animate",scope);
    auto spin=[&](QString label,int min,int max,int value,QString suffix=QString()){auto *w=new QSpinBox;w->setRange(min,max);w->setValue(value);w->setSuffix(suffix);form->addRow(label,w);return w;};
    auto *stagger=spin("Stagger",0,90,a.stagger,"%");auto *cycles=spin("Cycles",1,8,a.cycles);
    auto *reverse=new QCheckBox("Reverse motion / group order");reverse->setChecked(a.reverse);form->addRow(reverse);
    auto *alternate=new QCheckBox("Alternate adjacent groups");alternate->setChecked(a.alternate);form->addRow(alternate);
    auto *tilt=spin("Crawl tilt",0,75,a.crawlTilt,"°");auto *perspective=spin("Crawl perspective",0,45,a.crawlPerspective,"%");
    auto *fade=new QCheckBox("Fade receding titles");fade->setChecked(a.crawlFade);form->addRow(fade);
    auto *note=new QLabel("Stagger and alternation affect grouped motion. Cycles affect repeating effects; crawl controls affect perspective titles. Cut-out lettering moves as a single board.");note->setWordWrap(true);form->addRow(note);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);form->addRow(buttons);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);QObject::connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    if(d.exec()!=QDialog::Accepted)return false;
    a.scope=wholeOnly(a.mode)?MotionScope::Artwork:MotionScope(scope->currentIndex());a.stagger=stagger->value();a.cycles=cycles->value();a.reverse=reverse->isChecked();a.alternate=alternate->isChecked();a.crawlTilt=tilt->value();a.crawlPerspective=perspective->value();a.crawlFade=fade->isChecked();return validAnimation(a);
}
QVector<MotionKey> defaultKeys(){return {{0,0,0,100,0,0,0,100},{1000,0,0,100,0,360,0,100}};}
bool editKeys(QWidget *parent,AnimationSettings &a){
    QDialog d(parent);d.resize(880,420);d.setWindowTitle("Whole-artwork keyframes");auto *layout=new QVBoxLayout(&d);
    auto *note=new QLabel("Time is 0–1000 (0–100% of clip). X/Y and zoom are percentages; rotations are degrees. Use strictly increasing times, starting at 0 and ending at 1000.");note->setWordWrap(true);layout->addWidget(note);
    auto *table=new QTableWidget(0,8);table->setHorizontalHeaderLabels({"Time","X %","Y %","Zoom %","Rotate X","Rotate Y","Rotate Z","Opacity %"});table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);layout->addWidget(table,1);
    auto add=[&](MotionKey k,int row){table->insertRow(row);int vs[]={k.time,k.x,k.y,k.zoom,k.rx,k.ry,k.rz,k.opacity};int lo[]={0,-250,-250,5,-720,-720,-720,0};int hi[]={1000,250,250,300,720,720,720,100};for(int c=0;c<8;c++){auto *w=new QSpinBox;w->setRange(lo[c],hi[c]);w->setValue(vs[c]);table->setCellWidget(row,c,w);}};
    auto val=[&](int r,int c){return static_cast<QSpinBox*>(table->cellWidget(r,c))->value();};
    for(const auto &k:a.keys.isEmpty()?defaultKeys():a.keys)add(k,table->rowCount());
    auto *bar=new QHBoxLayout;layout->addLayout(bar);auto *insert=new QPushButton("Insert key");auto *remove=new QPushButton("Remove key");bar->addWidget(insert);bar->addWidget(remove);bar->addStretch();
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);bar->addWidget(buttons);
    QObject::connect(insert,&QPushButton::clicked,&d,[&]{if(table->rowCount()>=64)return;int r=std::clamp(table->currentRow(),0,table->rowCount()-2);if(val(r+1,0)-val(r,0)>1){add({(val(r,0)+val(r+1,0))/2},r+1);table->selectRow(r+1);}});
    QObject::connect(remove,&QPushButton::clicked,&d,[&]{int r=table->currentRow();if(r>0&&r<table->rowCount()-1)table->removeRow(r);});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&d,[&]{auto next=a;next.mode=MotionMode::CustomKeys;next.scope=MotionScope::Artwork;next.keys.clear();for(int r=0;r<table->rowCount();++r)next.keys.push_back({val(r,0),val(r,1),val(r,2),val(r,3),val(r,4),val(r,5),val(r,6),val(r,7)});
        if(!validAnimation(next)){QMessageBox::warning(&d,"Invalid keyframes","Keyframe times must be strictly increasing from 0 to 1000.");return;}a=next;d.accept();});
    return d.exec()==QDialog::Accepted;
}
}

AnimationPanel::AnimationPanel(QWidget *parent):QWidget(parent){
    setObjectName("animationPanel");
    auto *layout=new QVBoxLayout(this);layout->setContentsMargins(10,5,10,8);layout->setSpacing(6);
    auto *controls=new QGridLayout;controls->setHorizontalSpacing(9);controls->setVerticalSpacing(5);layout->addLayout(controls);
    auto field=[&](const QString &label,QWidget *w,int row,int col){
        auto *l=new QLabel(label);l->setBuddy(w);controls->addWidget(l,row,col);controls->addWidget(w,row,col+1);
    };
    presets=new QComboBox;presets->setObjectName("animationPresets");presets->setMaxVisibleItems(16);
    presets->addItem("Custom motion");
    for(const auto &p:animationPresets()){
        presets->addItem(p.name);presets->setItemData(presets->count()-1,p.description,Qt::ToolTipRole);
    }
    presets->setToolTip("Choose one of the built-in animation templates. The template changes motion settings only.");
    field("Template",presets,0,0);
    mode=new QComboBox;mode->setObjectName("animationMode");mode->addItems(animationMotionNames());
    field("Motion",mode,0,2);
    duration=new QDoubleSpinBox;duration->setObjectName("animationDuration");duration->setRange(.25,60);duration->setDecimals(3);
    duration->setSingleStep(.25);duration->setSuffix(" s");duration->setKeyboardTracking(false);
    duration->setToolTip("Requested cycle duration; rounded to the nearest complete frame interval.");
    field("Duration",duration,0,4);
    fps=new QSpinBox;fps->setObjectName("animationFPS");fps->setRange(1,60);fps->setSuffix(" fps");fps->setKeyboardTracking(false);
    field("Frame rate",fps,1,0);
    auto angle=[&](const char *name){auto *box=new QSpinBox;box->setObjectName(name);box->setRange(-720,720);box->setSuffix("°");box->setSingleStep(5);box->setKeyboardTracking(false);box->setToolTip("Angle offset relative to the current View settings.");return box;};
    start=angle("animationStart");end=angle("animationEnd");field("Start angle",start,1,2);field("End angle",end,1,4);
    speed=new QSpinBox;speed->setObjectName("animationSpeed");speed->setRange(25,200);speed->setSuffix("%");speed->setSingleStep(25);speed->setKeyboardTracking(false);
    speed->setToolTip("Preview playback only. Does not change the animation's frame timing.");
    field("Preview speed",speed,2,0);
    strength=new QSpinBox;strength->setObjectName("animationStrength");strength->setRange(25,200);strength->setSuffix("%");
    strength->setSingleStep(5);strength->setKeyboardTracking(false);strength->setToolTip("Adjust the effect's travel, tilt or scale where applicable.");
    field("Effect strength",strength,2,2);
    easing=new QComboBox;easing->setObjectName("animationEasing");easing->addItems({"Linear","Smooth in/out","Ease in","Ease out"});
    field("Easing",easing,2,4);
    controls->setColumnStretch(1,2);controls->setColumnStretch(3,1);controls->setColumnStretch(5,1);
    auto *studio=new QHBoxLayout;layout->addLayout(studio);
    auto *library=new QPushButton("Browse animations…");library->setObjectName("animationLibrary");studio->addWidget(library);
    advancedButton=new QPushButton("Motion settings…");advancedButton->setObjectName("animationAdvanced");studio->addWidget(advancedButton);
    keysButton=new QPushButton("Keyframes…");keysButton->setObjectName("animationKeyframes");studio->addWidget(keysButton);
    auto *professional=new QPushButton("Professional timeline…");professional->setObjectName("animationProfessionalTimeline");studio->addWidget(professional);
    auto *count=new QLabel(QString("%1 native templates").arg(animationPresets().size()));studio->addWidget(count);studio->addStretch();
    connect(library,&QPushButton::clicked,this,[this]{pause();int i=-1;{
        const bool session=beginPreviewSession&&beginPreviewSession();
        PreviewSessionGuard guard{session?endPreviewSession:std::function<void()>{}};
        i=chooseTemplate(this,presets->currentIndex()-1,session?renderPreviewFrame:TimelineRenderer{});
    }if(i>=0)applyPreset(i);});
    auto commitStudio=[this](const AnimationSettings &next){const auto old=settings_;stop();settings_=next;syncControls();if(!(old==settings_)&&settingsChanged)settingsChanged();};
    connect(advancedButton,&QPushButton::clicked,this,[this,commitStudio]{pause();auto next=settings_;if(editMotionSettings(this,next))commitStudio(next);});
    connect(keysButton,&QPushButton::clicked,this,[this,commitStudio]{pause();auto next=settings_;if(editKeys(this,next))commitStudio(next);});
    connect(professional,&QPushButton::clicked,this,[this]{openProfessionalTimeline();});
    auto *transport=new QHBoxLayout;transport->setSpacing(6);layout->addLayout(transport);
    auto button=[&](const QString &label,const char *name,QStyle::StandardPixmap icon){
        auto *b=new QPushButton(style()->standardIcon(icon),label);b->setObjectName(name);transport->addWidget(b);return b;
    };
    playButton=button("Play","animationPlay",QStyle::SP_MediaPlay);
    pauseButton=button("Pause","animationPause",QStyle::SP_MediaPause);
    stopButton=button("Stop","animationStop",QStyle::SP_MediaStop);
    firstButton=button("","animationFirst",QStyle::SP_MediaSkipBackward);firstButton->setToolTip("First frame");firstButton->setAccessibleName("First frame");
    prevButton=button("","animationPrev",QStyle::SP_ArrowLeft);prevButton->setToolTip("Previous frame");prevButton->setAccessibleName("Previous frame");
    nextButton=button("","animationNext",QStyle::SP_ArrowRight);nextButton->setToolTip("Next frame");nextButton->setAccessibleName("Next frame");
    lastButton=button("","animationLast",QStyle::SP_MediaSkipForward);lastButton->setToolTip("Last frame");lastButton->setAccessibleName("Last frame");
    timeline=new QSlider(Qt::Horizontal);timeline->setObjectName("animationTimeline");timeline->setAccessibleName("Animation timeline");
    timeline->setToolTip("Scrub the preview one frame at a time. Stop restores the original view.");transport->addWidget(timeline,1);
    readout=new QLabel;readout->setObjectName("animationReadout");readout->setAlignment(Qt::AlignRight|Qt::AlignVCenter);readout->setMinimumWidth(128);transport->addWidget(readout);
    loop=new QCheckBox("Loop");loop->setObjectName("animationLoop");loop->setToolTip("Repeat the animation continuously.");transport->addWidget(loop);
    exportButton=button("Export animation…","animationExport",QStyle::SP_DialogSaveButton);
    exportButton->setToolTip("Render the complete animation to a video, GIF or PNG sequence.");
    timer=new QTimer(this);timer->setTimerType(Qt::PreciseTimer);timer->setInterval(8);
    connect(timer,&QTimer::timeout,this,[this]{tick();});
    connect(playButton,&QPushButton::clicked,this,[this]{play();});
    connect(pauseButton,&QPushButton::clicked,this,[this]{pause();});
    connect(stopButton,&QPushButton::clicked,this,[this]{stop();});
    connect(firstButton,&QPushButton::clicked,this,[this]{seek(0);});
    connect(lastButton,&QPushButton::clicked,this,[this]{seek(animationIntervals(settings_));});
    connect(exportButton,&QPushButton::clicked,this,[this]{if(exportRequested)exportRequested();});
    connect(prevButton,&QPushButton::clicked,this,[this]{seek(frame_-1);});
    connect(nextButton,&QPushButton::clicked,this,[this]{seek(frame_+1);});
    connect(timeline,&QSlider::sliderPressed,this,[this]{pause();seek(timeline->value());});
    connect(timeline,&QSlider::valueChanged,this,[this](int n){if(!syncing)seek(n);});
    connect(presets,&QComboBox::activated,this,[this](int i){if(i>0)applyPreset(i-1);});
    connect(mode,&QComboBox::currentIndexChanged,this,[this](int){readSettings();});
    connect(easing,&QComboBox::currentIndexChanged,this,[this](int){readSettings();});
    connect(duration,&QDoubleSpinBox::valueChanged,this,[this](double){readSettings();});
    for(auto *spin:{fps,start,end,speed,strength})connect(spin,&QSpinBox::valueChanged,this,[this](int){readSettings();});
    connect(loop,&QCheckBox::toggled,this,[this](bool){readSettings();});
    syncControls();
}
bool AnimationPanel::playing()const{return timer->isActive();}
void AnimationPanel::setSettings(const AnimationSettings &s){
    stop();settings_=s;syncControls();
}
void AnimationPanel::syncControls(){
    syncing=true;
    mode->setCurrentIndex(int(settings_.mode));duration->setValue(settings_.durationMs/1000.);
    fps->setValue(settings_.fps);start->setValue(settings_.startAngle);end->setValue(settings_.endAngle);
    speed->setValue(settings_.previewSpeed);loop->setChecked(settings_.loop);
    strength->setValue(settings_.strength);easing->setCurrentIndex(int(settings_.easing));
    int match=0;
    for(int i=0;i<animationPresets().size();++i){
        auto candidate=animationPresets()[i].settings;candidate.previewSpeed=settings_.previewSpeed;
        if(candidate==settings_){match=i+1;break;}
    }
    presets->setCurrentIndex(match);
    timeline->setRange(0,animationIntervals(settings_));timeline->setValue(frame_);
    syncing=false;refreshTransport();
}
void AnimationPanel::applyPreset(int index){
    if(index<0||index>=animationPresets().size())return;
    const auto old=settings_;stop();settings_=animationPresets()[index].settings;
    settings_.previewSpeed=old.previewSpeed;syncControls();
    if(!(settings_==old)&&settingsChanged)settingsChanged();
}
void AnimationPanel::openProfessionalTimeline(){
    pause();auto next=settings_;bool applied=false;
    const auto names=timelineTargets?timelineTargets():TimelineTargets{};
    {
        const bool session=beginPreviewSession&&beginPreviewSession();
        PreviewSessionGuard guard{session?endPreviewSession:std::function<void()>{}};
        applied=editProfessionalTimeline(this,next,names,session?renderPreviewFrame:TimelineRenderer{});
    }
    if(applied){const auto old=settings_;stop();settings_=next;syncControls();if(!(old==settings_)&&settingsChanged)settingsChanged();}
}
void AnimationPanel::readSettings(){
    if(syncing)return;
    const auto old=settings_;const bool hadPreview=preview_;const int oldFrame=frame_;
    pause();
    if(MotionMode(mode->currentIndex())==MotionMode::Timeline&&old.mode!=MotionMode::Timeline){syncControls();openProfessionalTimeline();return;}
    settings_.mode=MotionMode(mode->currentIndex());settings_.durationMs=qRound(duration->value()*1000);settings_.fps=fps->value();
    settings_.startAngle=start->value();settings_.endAngle=end->value();settings_.loop=loop->isChecked();settings_.previewSpeed=speed->value();settings_.strength=strength->value();settings_.easing=MotionEasing(easing->currentIndex());
    if(old.mode==MotionMode::Timeline&&settings_.mode!=MotionMode::Timeline)settings_.tracks.clear();
    if(wholeOnly(settings_.mode))settings_.scope=MotionScope::Artwork;
    if(settings_.mode==MotionMode::CustomKeys&&settings_.keys.isEmpty())settings_.keys=defaultKeys();
    if(old.mode==MotionMode::CustomKeys&&settings_.mode!=old.mode)settings_.keys.clear();
    const bool swing=settings_.mode==MotionMode::SwingX||settings_.mode==MotionMode::SwingY||settings_.mode==MotionMode::SwingZ;
    const bool wasSwing=old.mode==MotionMode::SwingX||old.mode==MotionMode::SwingY||old.mode==MotionMode::SwingZ;
    // Switching the default turn into a swing gets sensible travel. Explicitly
    // customised angles remain untouched, even when switching axes.
    if(swing&&!wasSwing&&old.startAngle==0&&old.endAngle==360){settings_.startAngle=-45;settings_.endAngle=45;}
    if(!swing&&wasSwing&&old.startAngle==-45&&old.endAngle==45){settings_.startAngle=0;settings_.endAngle=360;}
    if(settings_.mode==MotionMode::None)stop();
    else if(hadPreview)showFrame(oldFrame);
    syncControls();
    if(!(settings_==old)&&settingsChanged)settingsChanged();
}
void AnimationPanel::refreshTransport(){
    const bool enabled=settings_.mode!=MotionMode::None;
    const bool run=playing();const int count=animationIntervals(settings_);
    for(QWidget *w:{static_cast<QWidget*>(duration),static_cast<QWidget*>(fps),static_cast<QWidget*>(start),
                    static_cast<QWidget*>(end),static_cast<QWidget*>(speed),static_cast<QWidget*>(loop),static_cast<QWidget*>(timeline)})w->setEnabled(enabled);
    const bool angles=animationUsesAngles(settings_.mode);
    start->setEnabled(enabled&&angles);end->setEnabled(enabled&&angles);
    const bool professional=settings_.mode==MotionMode::Timeline;
    strength->setEnabled(enabled&&!angles&&!professional);easing->setEnabled(enabled&&!professional);
    advancedButton->setEnabled(!professional);keysButton->setEnabled(!professional);
    firstButton->setEnabled(enabled);lastButton->setEnabled(enabled);
    exportButton->setEnabled(enabled);
    playButton->setEnabled(enabled&&!run);
    pauseButton->setEnabled(enabled&&run);
    stopButton->setEnabled(enabled&&preview_);
    prevButton->setEnabled(enabled&&frame_>0);nextButton->setEnabled(enabled&&frame_<count);
    readout->setText(enabled?QString("%1 / %2 · %3 s").arg(frame_).arg(count).arg(double(frame_)/settings_.fps,0,'f',2):QString("Still artwork"));
    readout->setToolTip(preview_?QString("Frame %1 at %2 s").arg(frame_).arg(double(frame_)/settings_.fps,0,'f',3):"Stopped — showing original view");
}
void AnimationPanel::showFrame(int frame){
    frame_=std::clamp(frame,0,animationIntervals(settings_));
    preview_=true;
    {const QSignalBlocker b(timeline);timeline->setValue(frame_);}
    if(poseChanged)poseChanged(animationSample(settings_,frame_));
    refreshTransport();
}
void AnimationPanel::play(){
    if(settings_.mode==MotionMode::None||playing())return;
    if(frame_>=animationIntervals(settings_))frame_=0;
    showFrame(frame_);origin_=frame_;elapsed.start();timer->start();refreshTransport();
}
void AnimationPanel::pause(){
    if(!playing())return;
    tick();timer->stop();refreshTransport();
}
void AnimationPanel::stop(){
    timer->stop();frame_=0;preview_=false;
    {const QSignalBlocker b(timeline);timeline->setValue(0);}
    if(poseChanged)poseChanged({});
    refreshTransport();
}
void AnimationPanel::seek(int frame){
    if(settings_.mode==MotionMode::None)return;
    timer->stop();showFrame(frame);
}
void AnimationPanel::tick(){
    const int n=animationFrameAt(settings_,origin_,elapsed.elapsed());
    if(n!=frame_)showFrame(n);
    if(!settings_.loop&&n>=animationIntervals(settings_)){timer->stop();refreshTransport();}
}
