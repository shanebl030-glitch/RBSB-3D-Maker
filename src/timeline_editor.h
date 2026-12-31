#pragma once
#include "animation.h"
#include <QImage>
#include <functional>
class QWidget;
// Settings, frame and the size to render in real pixels.
using TimelineRenderer=std::function<QImage(const AnimationSettings &,int,QSize)>;
bool editProfessionalTimeline(QWidget *parent,AnimationSettings &settings,const TimelineTargets &targets,const TimelineRenderer &render);
