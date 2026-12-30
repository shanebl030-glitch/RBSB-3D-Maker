#include "animation_panel.h"
#include <QCheckBox>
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
void AnimationPanel::readSettings(){
    if(syncing)return;
    const auto old=settings_;const bool hadPreview=preview_;const int oldFrame=frame_;
    pause();
    settings_={MotionMode(mode->currentIndex()),qRound(duration->value()*1000),fps->value(),
               start->value(),end->value(),loop->isChecked(),speed->value(),strength->value(),MotionEasing(easing->currentIndex())};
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
    strength->setEnabled(enabled&&!angles);easing->setEnabled(enabled);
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
