#pragma once
#include <QColor>
#include <QVector3D>
#include <array>
#include <algorithm>
#include <cmath>

struct DirectionalLight {
    float azimuth=0, elevation=0, intensity=.5f;
    QColor colour=Qt::white;
    bool enabled=true;
    QVector3D direction()const{
        constexpr float rad=.017453292519943295f;
        const float a=azimuth*rad,e=elevation*rad;
        return {std::sin(a)*std::cos(e),std::sin(e),std::cos(a)*std::cos(e)};
    }
    void setDirection(QVector3D d){
        if(d.lengthSquared()<1e-8f)return;
        d.normalize();constexpr float deg=57.29577951308232f;
        azimuth=std::atan2(d.x(),d.z())*deg;
        elevation=std::asin(std::clamp(d.y(),-1.f,1.f))*deg;
    }
    QVector3D energy()const{
        return enabled?QVector3D(colour.redF(),colour.greenF(),colour.blueF())*intensity:QVector3D();
    }
};
// Directional shadow source, in camera space like the existing light rig.
struct ShadowSettings {
    bool enabled=false, backdrop=true;
    int opacity=65, softness=30, distance=12, azimuth=-32, elevation=28;
    QColor colour=QColor("#101018");
    QVector3D direction()const{
        return DirectionalLight{float(azimuth),float(elevation),1,Qt::white,true}.direction();
    }
    bool operator==(const ShadowSettings &o)const{
        return enabled==o.enabled&&backdrop==o.backdrop&&opacity==o.opacity&&softness==o.softness&&
            distance==o.distance&&azimuth==o.azimuth&&elevation==o.elevation&&colour==o.colour;
    }
};
// A view-aligned mirrored artwork effect, separate from metallic surface reflectivity.
struct ReflectionSettings {
    bool enabled=false;
    int opacity=48, length=48, gap=2, fade=100;
    bool operator==(const ReflectionSettings &o)const{
        return enabled==o.enabled&&opacity==o.opacity&&length==o.length&&gap==o.gap&&fade==o.fade;
    }
};
// Depth/normal-based contact shading, independent of cast shadows.
struct AmbientOcclusionSettings {
    bool enabled=false;
    int strength=75,radius=25;
    bool operator==(const AmbientOcclusionSettings &o)const{
        return enabled==o.enabled&&strength==o.strength&&radius==o.radius;
    }
};
struct LightingRig {
    std::array<DirectionalLight,3> lights;
    float ambient=.22f;
    ShadowSettings shadows;
    ReflectionSettings reflection;
    AmbientOcclusionSettings occlusion;
};
inline LightingRig defaultLighting(){
    LightingRig r;
    r.lights[0]={0,0,.65f,QColor("#ffffff"),true};r.lights[0].setDirection({-.5f,.9f,1.8f});
    r.lights[1]={0,0,.25f,QColor("#ffffff"),true};r.lights[1].setDirection({1.f,-.4f,.8f});
    r.lights[2]={145,37,.30f,QColor("#ffffff"),false};
    return r;
}
inline bool sameLighting(const LightingRig &a,const LightingRig &b){
    if(a.ambient!=b.ambient||!(a.shadows==b.shadows)||!(a.reflection==b.reflection)||!(a.occlusion==b.occlusion))return false;
    for(size_t i=0;i<a.lights.size();++i){
        const auto &x=a.lights[i],&y=b.lights[i];
        if(x.azimuth!=y.azimuth||x.elevation!=y.elevation||x.intensity!=y.intensity||x.colour!=y.colour||x.enabled!=y.enabled)return false;
    }
    return true;
}

