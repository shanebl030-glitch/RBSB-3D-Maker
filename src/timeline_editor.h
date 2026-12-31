#pragma once
#include "animation.h"
#include <QImage>
#include <functional>
class QWidget;
using TimelineRenderer=std::function<QImage(const AnimationSettings &,int)>;
bool editProfessionalTimeline(QWidget *parent,AnimationSettings &settings,const TimelineTargets &targets,const TimelineRenderer &render);
