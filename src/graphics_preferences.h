#pragma once
#include <QString>
#include <QStringList>
#include <QProcessEnvironment>
#include <QList>

enum class GraphicsPreference { Automatic, HighPerformance, PowerSaving, SystemDefault };
struct GraphicsAdapter {
    QString pci, vendor, driver;
    bool boot=false;
};
struct GraphicsPlan {
    QProcessEnvironment environment;
    QString targetVendor, target, explanation;
    bool requested=false;
};
struct GraphicsLaunch {
    GraphicsPreference preference=GraphicsPreference::Automatic;
    QString requestedDevice, outcome;
};
QString graphicsPreferenceName(GraphicsPreference preference);
GraphicsPreference savedGraphicsPreference();
bool saveGraphicsPreference(GraphicsPreference preference);
QList<GraphicsAdapter> detectedGraphicsAdapters(const QString &root="/sys/bus/pci/devices");
GraphicsPlan planGraphics(GraphicsPreference preference,const QList<GraphicsAdapter> &adapters,const QProcessEnvironment &original);
bool softwareGraphicsRenderer(const QString &renderer);
bool matchesGraphicsVendor(const QString &expected,const QString &vendor,const QString &renderer);
const GraphicsLaunch &graphicsLaunch();
QProcessEnvironment graphicsOriginalEnvironment();
QString graphicsRecommendationDescription();
bool clearGraphicsRecommendation();
bool saveGraphicsRecommendation(GraphicsPreference preference,const GraphicsPlan &high,const GraphicsPlan &low,
                                const QString &renderer,const QString &driver);
void prepareGraphicsLaunch(const QString &executable,bool testSession);
int graphicsProbe(); // QApplication already constructed; never opens an artwork.
int graphicsPolicyTest();
