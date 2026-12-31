#pragma once
#include <QString>
#include <QSize>
#include <QJsonObject>
#include <QList>
#include "graphics_preferences.h"

struct GraphicsBenchmarkCase {
    QString id,name;
    QSize size;
    int frames,quality;
};
QList<GraphicsBenchmarkCase> graphicsBenchmarkCases(bool smoke=false);
int graphicsBenchmarkFrameCount(bool smoke=false);
QString graphicsBenchmarkProfile(bool smoke=false);
bool validateGraphicsBenchmark(const QJsonObject &report,bool smoke,QString &error);
double graphicsBenchmarkTotal(const QJsonObject &report);
QString formatGraphicsBenchmark(const QJsonObject &report);
struct BenchmarkRecommendation {
    bool valid=false;
    GraphicsPreference preference=GraphicsPreference::Automatic;
    QString message;
};
BenchmarkRecommendation recommendGraphicsBenchmark(const QJsonObject &high,const GraphicsPlan &highPlan,
                                                   const QJsonObject &low,const GraphicsPlan &lowPlan);
bool validDedicatedMemoryTelemetry(const QString &renderer,int dedicatedKiB,int availableKiB);
int graphicsBenchmarkTest();
