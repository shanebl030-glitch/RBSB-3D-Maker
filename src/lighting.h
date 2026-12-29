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
struct LightingRig {
    std::array<DirectionalLight,3> lights;
    float ambient=.22f;
};
inline LightingRig defaultLighting(){
    LightingRig r;
    r.lights[0]={0,0,.65f,QColor("#ffffff"),true};r.lights[0].setDirection({-.5f,.9f,1.8f});
    r.lights[1]={0,0,.25f,QColor("#ffffff"),true};r.lights[1].setDirection({1.f,-.4f,.8f});
    r.lights[2]={145,37,.30f,QColor("#ffffff"),false};
    return r;
}
inline bool sameLighting(const LightingRig &a,const LightingRig &b){
    if(a.ambient!=b.ambient)return false;
    for(size_t i=0;i<a.lights.size();++i){
        const auto &x=a.lights[i],&y=b.lights[i];
        if(x.azimuth!=y.azimuth||x.elevation!=y.elevation||x.intensity!=y.intensity||x.colour!=y.colour||x.enabled!=y.enabled)return false;
    }
    return true;
}
