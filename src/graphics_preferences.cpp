#include "graphics_preferences.h"
#include <QCoreApplication>
#include <QSettings>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QProcess>
#include <QStandardPaths>
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QOpenGLContext>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QVariantMap>
#include <cstdio>
#include <algorithm>

namespace {
GraphicsLaunch launch;
QProcessEnvironment originalEnvironment;
QString readValue(const QString &p){
    QFile file(p);if(!file.open(QIODevice::ReadOnly))return {};
    return QString::fromLatin1(file.read(128)).trimmed().toLower();
}
QString vendorName(const QString &v){
    if(v=="0x10de")return "NVIDIA";
    if(v=="0x8086")return "Intel";
    if(v=="0x1002")return "AMD";
    return v;
}
QStringList overrideKeys(){
    return {"DRI_PRIME","__NV_PRIME_RENDER_OFFLOAD","__NV_PRIME_RENDER_OFFLOAD_PROVIDER",
            "__GLX_VENDOR_LIBRARY_NAME","__EGL_VENDOR_LIBRARY_FILENAMES","__EGL_VENDOR_LIBRARY_DIRS",
            "LIBGL_ALWAYS_SOFTWARE","MESA_LOADER_DRIVER_OVERRIDE","GALLIUM_DRIVER","MESA_VK_DEVICE_SELECT",
            "QT_OPENGL","QT_XCB_GL_INTEGRATION","LIBGL_ALWAYS_INDIRECT"};
}
bool proprietary(const GraphicsAdapter &a){return a.vendor=="0x10de"&&a.driver=="nvidia";}
QString pciSelector(QString pci){return "pci-"+pci.replace(':','_').replace('.','_');}
QString preferenceKey(GraphicsPreference p){
    switch(p){
    case GraphicsPreference::HighPerformance:return "high-performance";
    case GraphicsPreference::PowerSaving:return "power-saving";
    case GraphicsPreference::SystemDefault:return "system-default";
    default:return "automatic";
    }
}
// The application's former name: renaming this file would lose saved preferences.
QSettings settings(){return QSettings(QSettings::IniFormat,QSettings::UserScope,"RBSB","RBSB 3D Maker");}
}
QString graphicsPreferenceName(GraphicsPreference p){
    switch(p){
    case GraphicsPreference::HighPerformance:return "High Performance";
    case GraphicsPreference::PowerSaving:return "Power Saving";
    case GraphicsPreference::SystemDefault:return "System Default";
    default:return "Automatic (Recommended)";
    }
}
GraphicsPreference savedGraphicsPreference(){
    const auto key=settings().value("graphics/preference","automatic").toString();
    if(key=="high-performance")return GraphicsPreference::HighPerformance;
    if(key=="power-saving")return GraphicsPreference::PowerSaving;
    if(key=="system-default")return GraphicsPreference::SystemDefault;
    return GraphicsPreference::Automatic;
}
bool saveGraphicsPreference(GraphicsPreference p){
    auto s=settings();s.setValue("graphics/preference",preferenceKey(p));s.sync();return s.status()==QSettings::NoError;
}
QList<GraphicsAdapter> detectedGraphicsAdapters(const QString &root){
    QList<GraphicsAdapter> out;const QDir dir(root);
    const QRegularExpression pci("^[0-9a-f]{4}:[0-9a-f]{2}:[0-9a-f]{2}\\.[0-7]$");
    for(const auto &name:dir.entryList(QDir::Dirs|QDir::NoDotAndDotDot,QDir::Name)){
        if(!pci.match(name).hasMatch())continue;
        const auto path=dir.filePath(name)+"/";
        if(!readValue(path+"class").startsWith("0x03"))continue;
        const auto v=readValue(path+"vendor");const auto d=QFileInfo(path+"driver").symLinkTarget();
        const auto driver=QFileInfo(d).fileName();
        // Only known graphics drivers; never request an unbound (e.g. VFIO) device.
        if(!QStringList{"i915","xe","amdgpu","radeon","nouveau","nvidia"}.contains(driver))continue;
        if(vendorName(v)==v)continue;
        out.append({name,v,driver,readValue(path+"boot_vga")=="1"});
    }
    return out;
}
GraphicsPlan planGraphics(GraphicsPreference p,const QList<GraphicsAdapter> &a,const QProcessEnvironment &original){
    GraphicsPlan result;result.environment=original;
    if(p==GraphicsPreference::SystemDefault){result.explanation="System default; no application GPU override.";return result;}
    for(const auto &key:overrideKeys())if(original.contains(key)){
        result.explanation="Explicit launch environment ("+key+") respected; no application override.";return result;
    }
    if(a.size()<2){result.explanation="No supported hybrid pair detected; system default.";return result;}
    // Boot VGA and Intel alongside another vendor are useful hints, not a
    // universal iGPU/dGPU classification. Same-vendor hybrid systems use the
    // boot adapter as the low-power hint and another adapter as the high hint.
    const GraphicsAdapter *low=nullptr,*high=nullptr;
    for(const auto &g:a)if(g.vendor=="0x8086"&&g.boot){low=&g;break;}
    if(!low)for(const auto &g:a)if(g.boot&&!proprietary(g)){low=&g;break;}
    if(!low)for(const auto &g:a)if(g.vendor=="0x8086"){low=&g;break;}
    if(!low)for(const auto &g:a)if(g.boot){low=&g;break;}
    if(!low){result.explanation="No reliable default/low-power adapter hint; system default.";return result;}
    for(const auto &g:a)if(&g!=low&&proprietary(g)){high=&g;break;}
    if(!high)for(const auto &g:a)if(&g!=low&&(g.vendor=="0x10de"||g.vendor=="0x1002")){high=&g;break;}
    if(!high)for(const auto &g:a)if(&g!=low&&g.vendor=="0x8086"){high=&g;break;}
    const auto *target=p==GraphicsPreference::PowerSaving?low:high;
    if(!target){result.explanation="No alternative adapter identified; system default.";return result;}
    result.requested=true;result.targetVendor=vendorName(target->vendor);
    result.target=result.targetVendor+" ("+target->pci+", "+target->driver+")";
    if(proprietary(*target)){
        result.environment.insert("__NV_PRIME_RENDER_OFFLOAD","1");
        result.environment.insert("__GLX_VENDOR_LIBRARY_NAME","nvidia");
        result.explanation="NVIDIA PRIME render offload request.";
    }else{
        result.environment.insert("DRI_PRIME",pciSelector(target->pci));
        result.explanation="Mesa PCI adapter preference (best effort).";
    }
    return result;
}
bool softwareGraphicsRenderer(const QString &renderer){
    const auto r=renderer.toLower();
    return r.contains("llvmpipe")||r.contains("softpipe")||r.contains("swrast")||
           r.contains("software rasterizer")||r.contains("swiftshader")||r.contains("lavapipe");
}
bool matchesGraphicsVendor(const QString &expected,const QString &vendor,const QString &renderer){
    if(softwareGraphicsRenderer(renderer)||renderer.isEmpty()||renderer=="Unavailable")return false;
    const auto r=(vendor+" "+renderer).toLower();
    if(expected=="NVIDIA")return r.contains("nvidia")||r.contains("nouveau");
    if(expected=="Intel")return r.contains("intel");
    if(expected=="AMD")return r.contains("amd")||r.contains("radeon")||r.contains("ati technologies");
    return false;
}
const GraphicsLaunch &graphicsLaunch(){return launch;}
QProcessEnvironment graphicsOriginalEnvironment(){return originalEnvironment;}
namespace {
QVariantMap measuredRecommendation(){return settings().value("graphics/measuredV2").toMap();}
bool sameHardware(const QVariantMap &r,const GraphicsPlan &high,const GraphicsPlan &low){
    return high.requested&&low.requested&&high.target!=low.target&&r.value("high").toString()==high.target&&
        r.value("low").toString()==low.target&&!r.value("renderer").toString().isEmpty()&&!r.value("driver").toString().isEmpty();
}
QJsonObject runAdapterProbe(const QString &exe,const GraphicsPlan &plan,QString &error){
    QProcess probe;probe.setProcessEnvironment(plan.environment);probe.setProgram(exe);probe.setArguments({"--graphics-probe"});probe.start();
    if(!probe.waitForStarted(1500)||!probe.waitForFinished(7000)){
        if(probe.state()!=QProcess::NotRunning){probe.kill();probe.waitForFinished(1000);}
        error="Preferred adapter probe could not start or timed out";return {};
    }
    const auto json=QJsonDocument::fromJson(probe.readAllStandardOutput()).object();
    if(probe.exitStatus()!=QProcess::NormalExit||probe.exitCode()!=0||!json.value("ready").toBool()||
       !matchesGraphicsVendor(plan.targetVendor,json.value("vendor").toString(),json.value("renderer").toString())){
        error="Preferred adapter probe failed or returned a different vendor";return {};
    }
    error.clear();return json;
}
}
QString graphicsRecommendationDescription(){
    const auto r=measuredRecommendation();
    return r.isEmpty()?"No saved benchmark recommendation.":"Saved v2 recommendation: "+r.value("renderer").toString()+
        " (Automatic verifies adapter and driver on launch).";
}
bool clearGraphicsRecommendation(){
    auto s=settings();s.remove("graphics/measuredV2");s.sync();return s.status()==QSettings::NoError;
}
bool saveGraphicsRecommendation(GraphicsPreference p,const GraphicsPlan &high,const GraphicsPlan &low,
                                const QString &renderer,const QString &driver){
    if((p!=GraphicsPreference::HighPerformance&&p!=GraphicsPreference::PowerSaving)||!high.requested||!low.requested||
       high.target==low.target||renderer.isEmpty()||driver.isEmpty()||softwareGraphicsRenderer(renderer))return false;
    auto s=settings();
    s.setValue("graphics/measuredV2",QVariantMap{{"high",high.target},{"low",low.target},{"mode",preferenceKey(p)},
        {"renderer",renderer},{"driver",driver}});
    s.setValue("graphics/preference","automatic");s.sync();return s.status()==QSettings::NoError;
}
void prepareGraphicsLaunch(const QString &executable,bool testSession){
    launch.preference=testSession?GraphicsPreference::SystemDefault:savedGraphicsPreference();
    originalEnvironment=QProcessEnvironment::systemEnvironment();
    const auto adapters=detectedGraphicsAdapters();
    const auto originalPlan=planGraphics(launch.preference,adapters,originalEnvironment);
    auto plan=originalPlan;
    launch.requestedDevice=plan.target.isEmpty()?"System/launch environment":plan.target;
    launch.outcome=plan.explanation;
    if(!plan.requested)return; // preserves explicit overrides and single/unsupported adapters.
    const auto recommended=measuredRecommendation();
    bool useMeasured=false;
    if(launch.preference==GraphicsPreference::Automatic&&!recommended.isEmpty()){
        const auto high=planGraphics(GraphicsPreference::HighPerformance,adapters,originalEnvironment);
        const auto low=planGraphics(GraphicsPreference::PowerSaving,adapters,originalEnvironment);
        if(sameHardware(recommended,high,low)){
            const auto mode=recommended.value("mode").toString();
            if(mode=="power-saving"||mode=="high-performance"){plan=mode=="power-saving"?low:high;useMeasured=true;}
        }
    }
    const auto exe=QFileInfo(executable).isAbsolute()||executable.contains('/')?
        QFileInfo(executable).absoluteFilePath():QStandardPaths::findExecutable(executable);
    QString error;
    auto json=runAdapterProbe(exe,plan,error);
    QString measuredNote;
    if(useMeasured&&(json.isEmpty()||json.value("renderer").toString()!=recommended.value("renderer").toString()||
       json.value("driver").toString()!=recommended.value("driver").toString())){
        // A stale recommendation never changes the ordinary Automatic policy.
        measuredNote="Saved recommendation no longer matches the render device/driver; ";
        if(plan.target!=originalPlan.target||json.isEmpty())json=runAdapterProbe(exe,originalPlan,error);
        plan=originalPlan;useMeasured=false;
    }
    launch.requestedDevice=plan.target;
    if(json.isEmpty()){
        launch.outcome=measuredNote+error+"; using original system environment.";return;
    }
    for(const auto &key:plan.environment.keys())if(!originalEnvironment.contains(key)||originalEnvironment.value(key)!=plan.environment.value(key))
        qputenv(key.toUtf8().constData(),plan.environment.value(key).toUtf8());
    launch.outcome=measuredNote+(useMeasured?QString("Using measured v2 benchmark recommendation. "):QString())+
        plan.explanation+" Probe succeeded: "+json.value("renderer").toString()+
        ". Active adapter is confirmed below; exact PCI selection depends on the driver.";
}
namespace {
class ProbeWidget final:public QOpenGLWidget {
public:
    using QOpenGLWidget::QOpenGLWidget;
    bool ready=false;QString vendor,renderer,driver;
protected:
    void initializeGL() override{
        if(!context()||!context()->isValid()||context()->isOpenGLES())return;
        const auto fmt=context()->format();
        if(fmt.majorVersion()<3||(fmt.majorVersion()==3&&fmt.minorVersion()<3))return;
        auto *gl=context()->functions();if(!gl)return;
        auto get=[&](GLenum n){auto v=gl->glGetString(n);return v?QString::fromLatin1(reinterpret_cast<const char*>(v)):QString();};
        vendor=get(GL_VENDOR);renderer=get(GL_RENDERER);driver=get(GL_VERSION);ready=!renderer.isEmpty()&&!vendor.isEmpty();
    }
};
}
int graphicsProbe(){
    ProbeWidget widget;widget.resize(64,64);widget.setAttribute(Qt::WA_DontShowOnScreen);widget.show();
    // Some window systems defer initialization until a paint; force it.
    QCoreApplication::processEvents();widget.grabFramebuffer();
    const QJsonObject json{{"ready",widget.ready},{"vendor",widget.vendor},{"renderer",widget.renderer},{"driver",widget.driver}};
    const auto data=QJsonDocument(json).toJson(QJsonDocument::Compact);
    std::fwrite(data.constData(),1,size_t(data.size()),stdout);std::fflush(stdout);
    return widget.ready?0:1;
}
int graphicsPolicyTest(){
    auto check=[](bool ok,const char *name){if(!ok)qCritical()<<"Graphics policy test failed:"<<name;return ok;};
    const QList<GraphicsAdapter> hybrid{{"0000:00:02.0","0x8086","i915",true},
        {"0000:01:00.0","0x10de","nvidia",false}};
    QProcessEnvironment clean;clean.insert("OTHER","keep");
    auto automatic=planGraphics(GraphicsPreference::Automatic,hybrid,clean);
    auto high=planGraphics(GraphicsPreference::HighPerformance,hybrid,clean);
    auto low=planGraphics(GraphicsPreference::PowerSaving,hybrid,clean);
    if(!check(automatic.requested&&automatic.targetVendor=="NVIDIA"&&automatic.environment.value("__NV_PRIME_RENDER_OFFLOAD")=="1"&&
       automatic.environment.value("__GLX_VENDOR_LIBRARY_NAME")=="nvidia"&&automatic.environment.value("OTHER")=="keep"&&high.target==automatic.target,"NVIDIA hybrid"))return 1;
    if(!check(low.requested&&low.targetVendor=="Intel"&&low.environment.value("DRI_PRIME")=="pci-0000_00_02_0"&&!low.environment.contains("__GLX_VENDOR_LIBRARY_NAME"),"integrated preference"))return 1;
    auto mesa=hybrid;mesa[1]={"0000:03:00.0","0x1002","amdgpu",false};
    auto amd=planGraphics(GraphicsPreference::Automatic,mesa,clean);
    if(!check(amd.requested&&amd.targetVendor=="AMD"&&amd.environment.value("DRI_PRIME")=="pci-0000_03_00_0","Mesa AMD hybrid"))return 1;
    for(auto p:{GraphicsPreference::Automatic,GraphicsPreference::HighPerformance,GraphicsPreference::PowerSaving}){
        if(!check(!planGraphics(p,{hybrid[0]},clean).requested&&!planGraphics(p,{},clean).requested,"single/no adapter fallback"))return 1;
        for(const auto &key:overrideKeys()){auto env=clean;env.insert(key,"");auto plan=planGraphics(p,hybrid,env);
            if(!check(!plan.requested&&plan.environment==env,"explicit override untouched"))return 1;}
    }
    if(!check(!planGraphics(GraphicsPreference::SystemDefault,hybrid,clean).requested,"system default")||
       !check(matchesGraphicsVendor("NVIDIA","NVIDIA Corporation","NVIDIA GeForce RTX 4060")&&
              matchesGraphicsVendor("Intel","Intel","Mesa Intel Arc")&&matchesGraphicsVendor("AMD","AMD","Radeon")&&
              !matchesGraphicsVendor("NVIDIA","Intel","Mesa Intel Arc")&&!matchesGraphicsVendor("Intel","Intel","llvmpipe"),"probe matching"))return 1;
    const QVariantMap measured{{"high",high.target},{"low",low.target},{"renderer","Intel Arc"},{"driver","4.6"}};
    if(!check(sameHardware(measured,high,low)&&!sameHardware(measured,amd,low),"measured hardware fingerprint"))return 1;
    qInfo()<<"Graphics policy tests passed: hybrid NVIDIA/AMD, integrated, system default, explicit overrides and probe vendor validation.";
    return 0;
}
