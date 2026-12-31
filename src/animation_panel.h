#pragma once
#include "animation.h"
#include "timeline_editor.h"
#include <QWidget>
#include <QElapsedTimer>
#include <functional>
class QComboBox;
class QDoubleSpinBox;
class QSpinBox;
class QCheckBox;
class QSlider;
class QPushButton;
class QLabel;
class QTimer;
class AnimationPanel final:public QWidget{
public:
    explicit AnimationPanel(QWidget *parent=nullptr);
    std::function<void()> settingsChanged;
    std::function<void(AnimationSample)> poseChanged;
    std::function<void()> exportRequested;
    std::function<bool()> beginPreviewSession;
    std::function<void()> endPreviewSession;
    TimelineRenderer renderPreviewFrame;
    std::function<TimelineTargets()> timelineTargets;
    void openProfessionalTimeline();
    const AnimationSettings &settings()const{return settings_;}
    void setSettings(const AnimationSettings &s);
    void play();
    void pause();
    void stop();
    void seek(int frame);
    int frame()const{return frame_;}
    bool playing()const;
    bool previewing()const{return preview_;}
private:
    AnimationSettings settings_;
    QComboBox *mode=nullptr,*presets=nullptr,*easing=nullptr;
    QDoubleSpinBox *duration=nullptr;
    QSpinBox *fps=nullptr,*start=nullptr,*end=nullptr,*speed=nullptr,*strength=nullptr;
    QCheckBox *loop=nullptr;
    QSlider *timeline=nullptr;
    QPushButton *playButton=nullptr,*pauseButton=nullptr,*stopButton=nullptr,*prevButton=nullptr,*nextButton=nullptr,*firstButton=nullptr,*lastButton=nullptr,*exportButton=nullptr,*advancedButton=nullptr,*keysButton=nullptr;
    QLabel *readout=nullptr;
    QTimer *timer=nullptr;
    QElapsedTimer elapsed;
    int frame_=0,origin_=0;
    bool preview_=false,syncing=false;
    void applyPreset(int index);
    void readSettings();
    void syncControls();
    void refreshTransport();
    void showFrame(int frame);
    void tick();
};
