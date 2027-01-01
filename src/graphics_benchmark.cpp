#include "graphics_benchmark.h"
#include <QJsonArray>
#include <QDebug>
#include <cmath>
#include <algorithm>

QList<GraphicsBenchmarkCase> graphicsBenchmarkCases(bool smoke){
    // Smoke still renders the exact native dimensions and quality. Reduced
    // counts make it distinct from, and ineligible for, scored comparisons.
    return {{"1080p","1080p animation",{1920,1080},smoke?3:24,1},
            {"4k","4K ultra animation",{3840,2160},smoke?2:4,2},
            {"8k","8K ultra still",{7680,4320},1,2}};
}
int graphicsBenchmarkFrameCount(bool smoke){int n=0;for(const auto &c:graphicsBenchmarkCases(smoke))n+=c.frames;return n;}
QString graphicsBenchmarkProfile(bool smoke){return smoke?"advanced-v2-qa":"advanced-v2";}
static bool finitePositive(double n){return std::isfinite(n)&&n>0;}
bool validateGraphicsBenchmark(const QJsonObject &r,bool smoke,QString &error){
    auto fail=[&](const QString &why){error=why;return false;};
    if(r.value("profile").toString()!=graphicsBenchmarkProfile(smoke)||!r.value("complete").toBool()||
       !r.value("error").toString().isEmpty()||r.value("renderer").toString().isEmpty()||
       r.value("vendor").toString().isEmpty()||r.value("driver").toString().isEmpty())return fail("Incomplete or incompatible run.");
    const auto cases=graphicsBenchmarkCases(smoke);const auto rows=r.value("cases").toArray();
    if(rows.size()!=cases.size())return fail("Missing benchmark cases.");
    for(int i=0;i<cases.size();++i){
        const auto c=cases[i];const auto row=rows[i].toObject();
        if(row.value("id").toString()!=c.id||row.value("width").toInt()!=c.size.width()||
           row.value("height").toInt()!=c.size.height()||row.value("quality").toInt(-1)!=c.quality||
           row.value("frames").toInt()!=c.frames||row.value("meshUploads").toInt()!=1||
           row.value("minSamples").toInt()<2||row.value("maxSamples").toInt()<row.value("minSamples").toInt()||
           row.value("maxTiles").toInt()<1||(c.id=="8k"&&row.value("maxTiles").toInt()<2))
            return fail("Incomplete render or quality mismatch for "+c.name+".");
        const double first=row.value("firstMs").toDouble(-1),warm=row.value("warmMs").toDouble(-1);
        if(!finitePositive(first)||!std::isfinite(warm)||(c.frames==1?warm!=0:warm<=0))
            return fail("Invalid render timing for "+c.name+".");
    }
    error.clear();return true;
}
double graphicsBenchmarkTotal(const QJsonObject &r){
    double total=0;for(const auto &v:r.value("cases").toArray()){
        const auto row=v.toObject();total+=row.value("firstMs").toDouble()+row.value("warmMs").toDouble();
    }return total;
}
QString formatGraphicsBenchmark(const QJsonObject &r){
    QString out="RBSB 3D Text Maker " RBSB_VERSION " — Advanced graphics benchmark v2\n";
    out+="Profile: "+r.value("profile").toString()+"\nRenderer: "+r.value("renderer").toString()+
        "\nOpenGL: "+r.value("driver").toString()+"\n";
    const auto mem=r.value("memory").toObject();
    if(mem.contains("dedicatedKiB"))
        out+=QString("Driver-reported dedicated VRAM: %1 MiB\nAvailable before test: %2 MiB (approximate)\n")
            .arg(mem.value("dedicatedKiB").toInt()/1024.).arg(mem.value("availableKiB").toInt()/1024.);
    else out+="Dedicated VRAM telemetry: unavailable (shared or not exposed by driver)\n";
    out+=QString("Maximum texture / renderbuffer: %1 / %2 px; MSAA capacity: %3\n")
        .arg(mem.value("textureLimit").toInt()).arg(mem.value("renderbufferLimit").toInt()).arg(mem.value("sampleLimit").toInt());
    const auto cases=graphicsBenchmarkCases(r.value("profile").toString()==graphicsBenchmarkProfile(true));
    const auto rows=r.value("cases").toArray();
    for(int i=0;i<rows.size()&&i<cases.size();++i){
        const auto c=cases[i];const auto row=rows[i].toObject();
        const double first=row.value("firstMs").toDouble(),warm=row.value("warmMs").toDouble();
        const int samples=row.value("minSamples").toInt(),maxSamples=row.value("maxSamples").toInt();
        out+=QString("\n%1 — %2 × %3, %4 mesh\nFrames: %5/%6; render time: %7 ms (first %8 ms; warm %9 ms)\n"
                     "Effective AA samples: %10; max tiles/frame: %11; output RGBA buffer: %12 MiB\n")
            .arg(c.name).arg(c.size.width()).arg(c.size.height()).arg(c.quality==2?"Ultra":"High")
            .arg(row.value("frames").toInt()).arg(c.frames).arg(first+warm,0,'f',1).arg(first,0,'f',1).arg(warm,0,'f',1)
            .arg(samples==maxSamples?QString::number(samples):QString("%1–%2").arg(samples).arg(maxSamples))
            .arg(row.value("maxTiles").toInt()).arg(double(c.size.width())*c.size.height()*4/(1024*1024),0,'f',1);
        if(c.frames>1&&warm>0)out+=QString("Mean warm rate: %1 frames/s\n").arg(1000.*(c.frames-1)/warm,0,'f',2);
    }
    if(r.value("complete").toBool())out+=QString("\nCombined render time: %1 ms\n").arg(graphicsBenchmarkTotal(r),0,'f',1);
    else out+="\nINCOMPLETE: "+r.value("error").toString()+"\n";
    return out+"Timings include mesh setup, shader rendering, anti-aliasing and readback, not file encoding or interactive FPS. "
        "Output buffer is CPU image storage only, not total GPU consumption. Compare identical full profiles and effective AA; power and load affect results.";
}
BenchmarkRecommendation recommendGraphicsBenchmark(const QJsonObject &high,const GraphicsPlan &hp,
                                                   const QJsonObject &low,const GraphicsPlan &lp){
    BenchmarkRecommendation out;QString why;
    if(!hp.requested||!lp.requested||hp.target==lp.target||!validateGraphicsBenchmark(high,false,why)||
       !validateGraphicsBenchmark(low,false,why)){
        out.message="No recommendation: both distinct adapters must complete the full v2 suite.";return out;
    }
    const QString hr=high.value("renderer").toString(),lr=low.value("renderer").toString();
    if(hr==lr||!matchesGraphicsVendor(hp.targetVendor,high.value("vendor").toString(),hr)||
       !matchesGraphicsVendor(lp.targetVendor,low.value("vendor").toString(),lr)){
        out.message="No recommendation: actual renderers could not be confirmed as different requested devices.";return out;
    }
    // Do not treat a different anti-aliasing path as an equal quality test.
    const auto a=high.value("cases").toArray(),b=low.value("cases").toArray();
    for(int i=0;i<a.size();++i){
        const auto x=a[i].toObject(),y=b[i].toObject();
        if(x.value("minSamples")!=y.value("minSamples")||x.value("maxSamples")!=y.value("maxSamples")||
           x.value("maxTiles")!=y.value("maxTiles")){
            out.message="No recommendation: the effective AA or tiling differs; compare the individual results.";return out;
        }
    }
    const double h=graphicsBenchmarkTotal(high),l=graphicsBenchmarkTotal(low);
    const double gap=100.*std::abs(h-l)/std::max(h,l);
    if(gap<5){out.message=QString("Within %1% for the combined suite; no clear winner (5% margin).").arg(gap,0,'f',1);return out;}
    const bool fasterHigh=h<l;
    out.valid=true;out.preference=fasterHigh?GraphicsPreference::HighPerformance:GraphicsPreference::PowerSaving;
    out.message=QString("Recommended for this suite: %1 (%2% less combined render time).")
        .arg(fasterHigh?hr:lr).arg(gap,0,'f',1);
    return out;
}
bool validDedicatedMemoryTelemetry(const QString &renderer,int dedicatedKiB,int availableKiB){
    // Mesa software paths can expose the NVX query while returning tiny
    // synthetic values. Do not describe those as real dedicated VRAM.
    return !renderer.isEmpty()&&renderer!="Unavailable"&&!softwareGraphicsRenderer(renderer)&&
        dedicatedKiB>=32*1024&&availableKiB>=0&&availableKiB<=dedicatedKiB;
}
int graphicsBenchmarkTest(){
    if(validDedicatedMemoryTelemetry("llvmpipe",92,0)||validDedicatedMemoryTelemetry("Intel Arc",92,0)||
       validDedicatedMemoryTelemetry("NVIDIA RTX",8192*1024,9000*1024)||
       !validDedicatedMemoryTelemetry("NVIDIA RTX",8192*1024,5200*1024))return 1;
    auto fixture=[](QString vendor,QString renderer,double ms,bool smoke=false){
        QJsonArray a;for(const auto &c:graphicsBenchmarkCases(smoke))a.append(QJsonObject{
            {"id",c.id},{"width",c.size.width()},{"height",c.size.height()},{"quality",c.quality},{"frames",c.frames},
            {"meshUploads",1},{"minSamples",c.id=="8k"?16:4},{"maxSamples",c.id=="8k"?16:4},{"maxTiles",c.id=="8k"?40:1},
            {"firstMs",ms},{"warmMs",ms*(c.frames-1)}});
        return QJsonObject{{"profile",graphicsBenchmarkProfile(smoke)},{"complete",true},{"vendor",vendor},{"renderer",renderer},
            {"driver","4.6 test"},{"cases",a}};
    };
    GraphicsPlan hp,lp;hp.requested=lp.requested=true;hp.target="NVIDIA A";lp.target="Intel B";hp.targetVendor="NVIDIA";lp.targetVendor="Intel";
    const auto high=fixture("NVIDIA","NVIDIA RTX",100),low=fixture("Intel","Intel Arc",70);
    QString err;auto rec=recommendGraphicsBenchmark(high,hp,low,lp);
    if(!validateGraphicsBenchmark(high,false,err)||graphicsBenchmarkFrameCount()!=29||graphicsBenchmarkTotal(high)!=2900||
       !rec.valid||rec.preference!=GraphicsPreference::PowerSaving)return 1;
    if(!recommendGraphicsBenchmark(fixture("NVIDIA","NVIDIA RTX",45),hp,low,lp).valid ||
       recommendGraphicsBenchmark(high,hp,fixture("Intel","Intel Arc",99),lp).valid ||
       recommendGraphicsBenchmark(high,hp,fixture("Mesa","llvmpipe",10),lp).valid ||
       recommendGraphicsBenchmark(high,hp,fixture("Intel","Intel Arc",10,true),lp).valid ||
       recommendGraphicsBenchmark(high,hp,high,lp).valid)return 1;
    auto invalid=low;auto rows=invalid.value("cases").toArray();auto row=rows[2].toObject();row["maxTiles"]=1;rows[2]=row;invalid["cases"]=rows;
    if(validateGraphicsBenchmark(invalid,false,err)||recommendGraphicsBenchmark(high,hp,invalid,lp).valid)return 1;
    invalid=low; rows=invalid.value("cases").toArray();row=rows[0].toObject();row["minSamples"]=2;rows[0]=row;invalid["cases"]=rows;
    if(recommendGraphicsBenchmark(high,hp,invalid,lp).valid)return 1;
    qInfo()<<"Advanced benchmark policy passed: strict fixture/quality, timings, both winners, tie, incomplete, duplicate/software and quality mismatch.";
    return 0;
}
