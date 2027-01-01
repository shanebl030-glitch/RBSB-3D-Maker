#pragma once
#include "animation.h"
#include <QImage>
#include <functional>
class QWidget;
// Settings, frame and the size to render in real pixels.
using TimelineRenderer=std::function<QImage(const AnimationSettings &,int,QSize)>;
bool editProfessionalTimeline(QWidget *parent,AnimationSettings &settings,const TimelineTargets &targets,const TimelineRenderer &render);
// The windows that the Timeline window and the Keyframes panel share. Each
// returns false, and changes nothing, if it was cancelled or not possible.
bool chooseTimelineTrack(QWidget *parent,const AnimationSettings &settings,const TimelineTargets &targets,TimelineTrack &track);
// `pos` is where the motion begins. With a length in milliseconds the window
// uses seconds.
bool chooseTimelineMotion(QWidget *parent,TimelineTrack &track,int &pos,double length=0);
void saveTimelinePreset(QWidget *parent,const AnimationSettings &settings);
bool openTimelinePreset(QWidget *parent,AnimationSettings &settings);
