#include "model_export.h"
#include "practice.h"
#include "svg_library.h"
#include <QComboBox>
#include <QApplication>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QProcess>
#include <QStandardPaths>
#include <QElapsedTimer>
#include <QXmlStreamWriter>
#include <QDataStream>
#include <QTextStream>
#include <QLocale>
#include <QRegularExpression>
#include <QUuid>
#include <QDebug>
#include <unordered_map>
#include <cmath>
#include <limits>
#include <zlib.h>

namespace {
constexpr size_t maxModelTriangles=1500000;
constexpr double weldScale=5000000.;
struct Key {
    qint64 x,y,z;
    bool operator==(const Key &o)const{return x==o.x&&y==o.y&&z==o.z;}
};
struct Hash {
    size_t operator()(const Key &k)const{
        size_t h=std::hash<qint64>{}(k.x);
        for(auto v:{k.y,k.z})h^=std::hash<qint64>{}(v)+size_t(0x9e3779b9)+(h<<6)+(h>>2);
        return h;
    }
};
struct EdgeInfo {int count=0,balance=0;};
using Edges=std::unordered_map<quint64,EdgeInfo>;
quint64 edgeKey(quint32 a,quint32 b){return (quint64(std::min(a,b))<<32)|std::max(a,b);}
Edges edgesOf(const ModelPart &p){
    Edges edges;edges.reserve(p.faces.size()*2);
    for(const auto &t:p.faces)for(int i=0;i<3;++i){
        const auto a=t.v[i],b=t.v[(i+1)%3];auto &e=edges[edgeKey(a,b)];
        ++e.count;e.balance+=a<b?1:-1;
    }
    return edges;
}
QVector3D normal(const QVector3D &v){
    const auto n=v.length();return n>1e-15f?v/n:QVector3D(0,0,1);
}
bool finite(const QVector3D &v){return std::isfinite(v.x())&&std::isfinite(v.y())&&std::isfinite(v.z());}
QVector3D vertexPos(const Vertex &v){return {v.px,v.py,v.pz};}
QVector3D vertexNormal(const Vertex &v){return {v.nx,v.ny,v.nz};}
QVector3D oriented(QVector3D v,bool upright){return upright?QVector3D(v.x(),-v.z(),v.y()):v;}
QString number(double n){return QString::number(n,'g',9);}
QString colourHex(const QColor &c){return c.name(QColor::HexRgb).toUpper()+"FF";}
QString safeStem(QString s){s.replace(QRegularExpression("[^a-zA-Z0-9_-]"),"_");return s.left(70);}
bool stopped(const ModelProgress &progress,QString &error,const QString &step){
    if(progress&&!progress(step)){error="Export cancelled.";return true;}return false;
}

// Tessellated caps sometimes omit a collinear contour vertex that a wall
// retains. Split the open long edge at the existing boundary vertex rather
// than filling glyph holes or remeshing artistic bevels. Changes are limited
// to boundary faces and preserve their original plane and materials.
void stitchTJunctions(ModelPart &p){
    auto edges=edgesOf(p);
    std::vector<quint32> candidates;
    std::vector<bool> boundary(p.vertices.size());
    for(const auto &e:edges)if(e.second.count==1){
        const quint32 a=e.first>>32,b=quint32(e.first);
        for(auto i:{a,b})if(!boundary[i]){boundary[i]=true;candidates.push_back(i);}
    }
    if(candidates.empty()||candidates.size()>120000)return;
    std::array<std::vector<quint32>,3> sorted;
    for(int k=0;k<3;++k){
        sorted[k]=candidates;
        std::sort(sorted[k].begin(),sorted[k].end(),[&](auto a,auto b){return p.vertices[a][k]<p.vertices[b][k];});
    }
    std::vector<ModelTriangle> result;result.reserve(p.faces.size());
    constexpr float tolerance=4.e-7f;
    for(const auto &face:p.faces){
        std::vector<std::pair<quint32,QVector3D>> polygon;
        bool split=false;
        for(int k=0;k<3;++k){
            const quint32 a=face.v[k],b=face.v[(k+1)%3];polygon.push_back({a,face.normals[k]});
            const auto e=edges.find(edgeKey(a,b));
            if(e==edges.end()||e->second.count!=1)continue;
            const QVector3D pa=p.vertices[a],pb=p.vertices[b],d=pb-pa;
            const float len2=d.lengthSquared();if(len2<1e-12f)continue;
            int axis=0;if(std::abs(d.y())>std::abs(d[axis]))axis=1;if(std::abs(d.z())>std::abs(d[axis]))axis=2;
            const float low=std::min(pa[axis],pb[axis])-tolerance,high=std::max(pa[axis],pb[axis])+tolerance;
            auto begin=std::lower_bound(sorted[axis].begin(),sorted[axis].end(),low,[&](auto i,float x){return p.vertices[i][axis]<x;});
            std::vector<std::pair<float,quint32>> hits;
            for(auto it=begin;it!=sorted[axis].end()&&p.vertices[*it][axis]<=high;++it){
                const auto i=*it;if(i==a||i==b||i==face.v[(k+2)%3])continue;
                const auto v=p.vertices[i]-pa;const float t=QVector3D::dotProduct(v,d)/len2;
                if(t>1e-5f&&t<1-1e-5f&&(v-t*d).lengthSquared()<tolerance*tolerance)hits.push_back({t,i});
            }
            std::sort(hits.begin(),hits.end());
            for(auto h:hits){polygon.push_back({h.second,normal(face.normals[k]*(1-h.first)+face.normals[(k+1)%3]*h.first)});split=true;}
        }
        if(!split){result.push_back(face);continue;}
        const quint32 centre=quint32(p.vertices.size());
        p.vertices.push_back((p.vertices[face.v[0]]+p.vertices[face.v[1]]+p.vertices[face.v[2]])/3.f);
        const auto n=normal(face.normals[0]+face.normals[1]+face.normals[2]);
        for(size_t k=0;k<polygon.size();++k){
            const auto a=polygon[k],b=polygon[(k+1)%polygon.size()];
            if(a.first!=b.first)result.push_back({{a.first,b.first,centre},{a.second,b.second,n},face.material});
        }
    }
    p.faces=std::move(result);
}
// The paired bevel tessellator samples contours at integer microunits.
// A seam can have an edge just one such unit long where a zero-area
// display triangle was omitted. Collapse only actual open micro-edges,
// not every nearby solid vertex (which could erase a deliberate counter).
size_t collapseMicroSeams(ModelPart &p){
    // A few microunits is below the contour tessellation's visible
    // resolution. Restrict welding to vertices on unpaired edges, so
    // valid nearby surfaces and real lettering holes are untouched.
    constexpr float tol=5.e-6f;
    const auto edges=edgesOf(p);
    std::vector<quint32> parent(p.vertices.size());
    std::vector<bool> boundary(p.vertices.size());
    for(size_t i=0;i<parent.size();++i)parent[i]=quint32(i);
    for(const auto &e:edges)if(e.second.count==1){
        boundary[quint32(e.first>>32)]=true;boundary[quint32(e.first)]=true;
    }
    auto root=[&](quint32 i){while(parent[i]!=i){parent[i]=parent[parent[i]];i=parent[i];}return i;};
    std::unordered_map<Key,std::vector<quint32>,Hash> cells;
    size_t collapsed=0;
    for(quint32 i=0;i<p.vertices.size();++i)if(boundary[i]){
        const auto v=p.vertices[i];
        const Key key{qint64(std::floor(v.x()/tol)),qint64(std::floor(v.y()/tol)),qint64(std::floor(v.z()/tol))};
        quint32 best=i;float distance=tol*tol;
        for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z){
            const auto it=cells.find({key.x+x,key.y+y,key.z+z});
            if(it==cells.end())continue;
            for(auto j:it->second){
                const auto r=root(j);const float d=(v-p.vertices[r]).lengthSquared();
                if(d<distance){best=r;distance=d;}
            }
        }
        if(best!=i){parent[i]=best;++collapsed;}
        else cells[key].push_back(i);
    }
    if(!collapsed)return 0;
    std::vector<ModelTriangle> faces;faces.reserve(p.faces.size());
    for(auto t:p.faces){
        for(auto &i:t.v)i=root(i);
        if(t.v[0]==t.v[1]||t.v[0]==t.v[2]||t.v[1]==t.v[2])continue;
        faces.push_back(t);
    }
    p.faces=std::move(faces);return collapsed;
}
quint32 materialIndex(ExportModel &out,const ModelMaterial &m){
    for(size_t i=0;i<out.materials.size();++i){
        const auto &v=out.materials[i];
        if(v.colour==m.colour&&v.roughness==m.roughness&&v.metallic==m.metallic&&v.transmission==m.transmission&&v.ior==m.ior)return quint32(i);
    }
    out.materials.push_back(m);return quint32(out.materials.size()-1);
}
ModelMaterial surfaceMaterial(const MeshBatch &b,const MeshOptions &o,const SurfaceLook &look,const Vertex &v){
    const int slot=v.side>.75f?1:v.side>.1f?2:v.nz<0?3:0;
    const std::array<QColor,4> defaults{look.front,look.sides,look.bevel,look.back};
    QColor c=b.support?o.design.surfaceColour(slot):b.style.colours[slot].isValid()?b.style.colours[slot]:defaults[slot];
    if(!c.isValid())c=QColor("#888888");c.setAlpha(255);
    const auto finish=SurfaceFinish(b.support?o.design.finish:b.style.finish>=0?b.style.finish:int(look.finish));
    const auto &a=b.support?o.design.advanced:look.advanced;
    ModelMaterial m;m.colour=c;m.ior=a.ior/100.f;
    switch(finish){
    case SurfaceFinish::StudioMetal:case SurfaceFinish::SatinMetal:case SurfaceFinish::PolishedGold:
    case SurfaceFinish::PolishedSilver:case SurfaceFinish::Chrome:case SurfaceFinish::BrushedMetal:
        m.metallic=a.metalness/100.f;m.roughness=std::clamp(a.roughness/100.f,.04f,1.f);break;
    case SurfaceFinish::Gloss:m.roughness=.16f;break;
    case SurfaceFinish::Matte:m.roughness=.8f;break;
    case SurfaceFinish::Glass:m.transmission=a.transmission/100.f;m.roughness=std::clamp(a.roughness/100.f,.04f,1.f);break;
    default:break;
    }
    return m;
}
bool commit(QSaveFile &file,QString &error){
    if(file.error()!=QFileDevice::NoError||!file.commit()){error="Unable to finish writing the model.";return false;}return true;
}
void streamSetup(QDataStream &s){s.setByteOrder(QDataStream::LittleEndian);s.setFloatingPointPrecision(QDataStream::SinglePrecision);}
void xyz(QDataStream &s,const QVector3D &v){s<<v.x()<<v.y()<<v.z();}
bool writeStl(const ExportModel &m,const QString &path,QString &error){
    QSaveFile f(path);if(!f.open(QIODevice::WriteOnly)){error=f.errorString();return false;}
    auto header=QByteArray("RBSB 3D Text Maker - mm").leftJustified(80,'\0');f.write(header);
    QDataStream s(&f);streamSetup(s);s<<quint32(m.triangles);
    for(const auto &p:m.parts)for(const auto &t:p.faces){
        const auto a=p.vertices[t.v[0]],b=p.vertices[t.v[1]],c=p.vertices[t.v[2]];
        xyz(s,normal(QVector3D::crossProduct(b-a,c-a)));xyz(s,a);xyz(s,b);xyz(s,c);s<<quint16(0);
    }
    if(s.status()!=QDataStream::Ok){error="STL write failed.";return false;}return commit(f,error);
}
bool writePly(const ExportModel &m,const QString &path,QString &error){
    QSaveFile f(path);if(!f.open(QIODevice::WriteOnly)){error=f.errorString();return false;}
    size_t count=0;for(const auto &p:m.parts)count+=p.vertices.size();
    const auto header=QString("ply\nformat binary_little_endian 1.0\ncomment RBSB 3D Text Maker coordinates in millimetres\nelement vertex %1\nproperty float x\nproperty float y\nproperty float z\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nelement face %2\nproperty list uchar uint vertex_indices\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nend_header\n").arg(count).arg(m.triangles).toLatin1();
    if(f.write(header)!=header.size()){error="PLY header write failed.";return false;}
    QDataStream s(&f);streamSetup(s);
    for(const auto &p:m.parts){
        // Vertex colour for common viewers; exact per-face colour also
        // supplied for readers that support it. No duplicate seam vertices.
        std::vector<std::array<quint64,4>> sums(p.vertices.size());
        for(const auto &t:p.faces){const auto c=m.materials[t.material].colour;for(auto i:t.v){auto &v=sums[i];v[0]+=c.red();v[1]+=c.green();v[2]+=c.blue();++v[3];}}
        for(size_t i=0;i<p.vertices.size();++i){xyz(s,p.vertices[i]);const auto &v=sums[i];const auto k=std::max(quint64(1),v[3]);s<<quint8(v[0]/k)<<quint8(v[1]/k)<<quint8(v[2]/k);}
    }
    quint32 offset=0;for(const auto &p:m.parts){
        for(const auto &t:p.faces){const auto c=m.materials[t.material].colour;s<<quint8(3)<<quint32(offset+t.v[0])<<quint32(offset+t.v[1])<<quint32(offset+t.v[2])<<quint8(c.red())<<quint8(c.green())<<quint8(c.blue());}
        offset+=quint32(p.vertices.size());
    }
    if(s.status()!=QDataStream::Ok){error="PLY write failed.";return false;}return commit(f,error);
}
bool writeObj(const ExportModel &m,const QString &path,QString &error,QString *sidecar){
    const QFileInfo fi(path);QDir dir(fi.absolutePath());
    auto stem=safeStem(fi.completeBaseName());if(stem.isEmpty())stem="rbsb-model";
    QString name=stem+".mtl";
    if(dir.exists(name))name=stem+"-"+QUuid::createUuid().toString(QUuid::Id128)+".mtl";
    const auto materialPath=dir.filePath(name);
    // Never overwrite a possibly shared existing MTL when replacing an OBJ.
    QFile mat(materialPath);if(!mat.open(QIODevice::WriteOnly|QIODevice::NewOnly)){error=mat.errorString();return false;}
    QTextStream a(&mat);a.setLocale(QLocale::c());a.setRealNumberPrecision(9);
    a<<"# RBSB 3D Text Maker base materials\n";
    for(size_t i=0;i<m.materials.size();++i){const auto &v=m.materials[i];a<<"newmtl RBSB_"<<i<<"\nKd "<<v.colour.redF()<<' '<<v.colour.greenF()<<' '<<v.colour.blueF()<<"\nKa 0 0 0\nKs "<<v.metallic<<' '<<v.metallic<<' '<<v.metallic<<"\nNs "<<(1-v.roughness)*300<<"\nd 1\nillum 2\n\n";}
    a.flush();const bool materialOk=a.status()==QTextStream::Ok&&mat.flush();mat.close();
    if(!materialOk){QFile::remove(materialPath);error="Material file write failed.";return false;}
    QSaveFile f(path);if(!f.open(QIODevice::WriteOnly)){QFile::remove(materialPath);error=f.errorString();return false;}
    QTextStream s(&f);s.setLocale(QLocale::c());s.setRealNumberPrecision(9);
    s<<"# RBSB 3D Text Maker | vertices in millimetres\nmtllib "<<name<<"\n";
    quint64 offset=1,ni=1;
    for(const auto &p:m.parts){
        s<<"o "<<p.name<<'\n';
        for(const auto &v:p.vertices)s<<"v "<<v.x()<<' '<<v.y()<<' '<<v.z()<<'\n';
        for(const auto &t:p.faces)for(const auto &n:t.normals)s<<"vn "<<n.x()<<' '<<n.y()<<' '<<n.z()<<'\n';
        int prior=-1;
        for(const auto &t:p.faces){
            if(prior!=int(t.material)){s<<"usemtl RBSB_"<<t.material<<'\n';prior=int(t.material);}
            s<<"f";for(int k=0;k<3;++k)s<<' '<<offset+t.v[k]<<"//"<<ni++;
            s<<'\n';
        }
        offset+=p.vertices.size();
    }
    s.flush();if(s.status()!=QTextStream::Ok||!commit(f,error)){QFile::remove(materialPath);if(error.isEmpty())error="OBJ write failed.";return false;}
    if(sidecar)*sidecar=materialPath;return true;
}
struct ZipEntry{QByteArray name,data;quint32 offset=0,crc=0;};
bool zipStore(std::vector<ZipEntry> &entries,const QString &path,QString &error){
    QSaveFile f(path);if(!f.open(QIODevice::WriteOnly)){error=f.errorString();return false;}
    QDataStream s(&f);streamSetup(s);
    for(auto &e:entries){
        if(e.data.size()>std::numeric_limits<quint32>::max()||f.pos()>std::numeric_limits<quint32>::max()){error="3MF archive too large.";return false;}
        e.offset=quint32(f.pos());e.crc=quint32(crc32(0,reinterpret_cast<const Bytef*>(e.data.constData()),uInt(e.data.size())));
        const auto n=quint32(e.data.size());
        s<<quint32(0x04034b50)<<quint16(20)<<quint16(0)<<quint16(0)<<quint16(0)<<quint16(33)<<e.crc<<n<<n<<quint16(e.name.size())<<quint16(0);
        if(s.writeRawData(e.name.constData(),int(e.name.size()))!=e.name.size()||s.writeRawData(e.data.constData(),int(e.data.size()))!=e.data.size()){error="3MF ZIP write failed.";return false;}
    }
    const auto central=quint32(f.pos());
    for(const auto &e:entries){
        const auto n=quint32(e.data.size());
        s<<quint32(0x02014b50)<<quint16(20)<<quint16(20)<<quint16(0)<<quint16(0)<<quint16(0)<<quint16(33)<<e.crc<<n<<n
         <<quint16(e.name.size())<<quint16(0)<<quint16(0)<<quint16(0)<<quint16(0)<<quint32(0)<<e.offset;
        s.writeRawData(e.name.constData(),int(e.name.size()));
    }
    const auto length=quint32(f.pos())-central;
    s<<quint32(0x06054b50)<<quint16(0)<<quint16(0)<<quint16(entries.size())<<quint16(entries.size())<<length<<central<<quint16(0);
    if(s.status()!=QDataStream::Ok){error="3MF ZIP write failed.";return false;}return commit(f,error);
}
bool write3mf(const ExportModel &m,const QString &path,QString &error){
    QByteArray xml;QXmlStreamWriter w(&xml);w.writeStartDocument();
    w.writeStartElement("model");w.writeDefaultNamespace("http://schemas.microsoft.com/3dmanufacturing/core/2015/02");w.writeAttribute("unit","millimeter");w.writeAttribute("xml:lang","en-US");
    w.writeStartElement("metadata");w.writeAttribute("name","Application");w.writeCharacters("RBSB 3D Text Maker");w.writeEndElement();
    w.writeStartElement("resources");w.writeStartElement("basematerials");w.writeAttribute("id","1");
    for(size_t i=0;i<m.materials.size();++i){w.writeEmptyElement("base");w.writeAttribute("name",QString("Surface %1").arg(i+1));w.writeAttribute("displaycolor",colourHex(m.materials[i].colour));}
    w.writeEndElement();
    for(size_t i=0;i<m.parts.size();++i){
        const auto &p=m.parts[i];w.writeStartElement("object");w.writeAttribute("id",QString::number(i+2));w.writeAttribute("type","model");w.writeAttribute("name",p.name);w.writeAttribute("pid","1");w.writeAttribute("pindex","0");
        w.writeStartElement("mesh");w.writeStartElement("vertices");
        for(const auto &v:p.vertices){w.writeEmptyElement("vertex");w.writeAttribute("x",number(v.x()));w.writeAttribute("y",number(v.y()));w.writeAttribute("z",number(v.z()));}
        w.writeEndElement();w.writeStartElement("triangles");
        for(const auto &t:p.faces){w.writeEmptyElement("triangle");for(int k=0;k<3;++k)w.writeAttribute(QString("v%1").arg(k+1),QString::number(t.v[k]));w.writeAttribute("pid","1");const auto material=QString::number(t.material);w.writeAttribute("p1",material);w.writeAttribute("p2",material);w.writeAttribute("p3",material);}
        w.writeEndElement();w.writeEndElement();w.writeEndElement();
    }
    w.writeEndElement();w.writeStartElement("build");
    for(size_t i=0;i<m.parts.size();++i){w.writeEmptyElement("item");w.writeAttribute("objectid",QString::number(i+2));}
    w.writeEndElement();w.writeEndElement();w.writeEndDocument();
    if(w.hasError()){error="3MF XML write failed.";return false;}
    std::vector<ZipEntry> entries{
        {"[Content_Types].xml","<?xml version=\"1.0\" encoding=\"UTF-8\"?><Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\"><Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"model\" ContentType=\"application/vnd.ms-package.3dmanufacturing-3dmodel+xml\"/></Types>"},
        {"_rels/.rels","<?xml version=\"1.0\" encoding=\"UTF-8\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rel0\" Type=\"http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel\" Target=\"/3D/3dmodel.model\"/></Relationships>"},
        {"3D/3dmodel.model",std::move(xml)}};
    return zipStore(entries,path,error);
}
bool writeBlend(const ExportModel &m,const QString &path,QString &error,const ModelProgress &progress){
    const auto blender=QStandardPaths::findExecutable("blender");
    if(blender.isEmpty()){error="Native BLEND export needs Blender installed locally (sudo apt install blender).";return false;}
    QTemporaryDir temp(QFileInfo(path).absolutePath()+"/.rbsb-model-XXXXXX");
    if(!temp.isValid()){error="Unable to stage Blender export.";return false;}
    QFile data(temp.filePath("model.bin"));if(!data.open(QIODevice::WriteOnly)){error=data.errorString();return false;}
    QDataStream s(&data);streamSetup(s);s<<quint32(m.materials.size())<<quint32(m.parts.size());
    for(const auto &mat:m.materials)s<<float(mat.colour.redF())<<float(mat.colour.greenF())<<float(mat.colour.blueF())<<mat.roughness<<mat.metallic<<mat.transmission<<mat.ior;
    for(const auto &p:m.parts){
        const auto name=p.name.toUtf8();s<<quint32(name.size());s.writeRawData(name.constData(),int(name.size()));
        s<<quint32(p.vertices.size())<<quint32(p.faces.size());
        for(const auto &v:p.vertices)xyz(s,v);
        for(const auto &t:p.faces){s<<t.v[0]<<t.v[1]<<t.v[2]<<t.material;for(const auto &n:t.normals)xyz(s,n);}
    }
    if(s.status()!=QDataStream::Ok||!data.flush()){error="Unable to stage Blender geometry.";return false;}data.close();
    // Use Blender's own native scene writer, with no downloaded scripts,
    // plugins, user startup file or automatic script execution.
    static const char script[]=R"PY(
import bpy, sys, struct
from mathutils import Quaternion
source, destination = sys.argv[sys.argv.index("--")+1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
def read(fmt):
    st=struct.Struct("<"+fmt)
    return st.unpack(f.read(st.size))
def linear(c):
    return c/12.92 if c<=0.04045 else ((c+0.055)/1.055)**2.4
with open(source,"rb") as f:
    nm,np=read("II")
    materials=[]
    for i in range(nm):
        r,g,b,rough,metal,trans,ior=read("7f")
        col=(linear(r),linear(g),linear(b),1)
        mat=bpy.data.materials.new("RBSB Surface %d"%(i+1))
        mat.diffuse_color=col
        mat.use_nodes=True
        shader=mat.node_tree.nodes.get("Principled BSDF")
        shader.inputs["Base Color"].default_value=col
        shader.inputs["Roughness"].default_value=rough
        shader.inputs["Metallic"].default_value=metal
        shader.inputs["IOR"].default_value=ior
        key="Transmission Weight" if "Transmission Weight" in shader.inputs else "Transmission"
        shader.inputs[key].default_value=trans
        materials.append(mat)
    for i in range(np):
        ln,=read("I")
        name=f.read(ln).decode("utf-8")
        nv,nf=read("II")
        verts=[read("3f") for _ in range(nv)]
        faces=[]; ids=[]; normals=[]
        for _ in range(nf):
            a,b,c,mat=read("4I")
            faces.append((a,b,c));ids.append(mat)
            normals.extend([read("3f"),read("3f"),read("3f")])
        mesh=bpy.data.meshes.new(name)
        mesh.from_pydata(verts,[],faces)
        mesh.update()
        if mesh.validate(verbose=False):
            raise RuntimeError("Blender modified invalid mesh")
        obj=bpy.data.objects.new(name,mesh)
        bpy.context.collection.objects.link(obj)
        for mat in materials:
            mesh.materials.append(mat)
        mesh.polygons.foreach_set("material_index",ids)
        for poly in mesh.polygons:
            poly.use_smooth=True
        mesh.normals_split_custom_set(normals)
        if hasattr(mesh,"use_auto_smooth"):
            mesh.use_auto_smooth=True
        obj.select_set(True)
        bpy.context.view_layer.objects.active=obj
scene=bpy.context.scene
scene.unit_settings.system="METRIC"
scene.unit_settings.scale_length=0.001
scene.unit_settings.length_unit="MILLIMETERS"
# Set a useful initial material-colour view, without adding camera/light
# geometry or changing the physical size of the model.
from mathutils import Vector
positions=[v.co for obj in scene.objects if obj.type=="MESH" for v in obj.data.vertices]
if positions:
    lo=Vector(tuple(min(v[k] for v in positions) for k in range(3)))
    hi=Vector(tuple(max(v[k] for v in positions) for k in range(3)))
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=="VIEW_3D":
                space=area.spaces.active
                space.shading.color_type="MATERIAL"
                space.region_3d.view_location=(lo+hi)*0.5
                space.region_3d.view_distance=max((hi-lo).length*1.6,1)
                space.clip_end=max(10000,(hi-lo).length*10)
bpy.ops.wm.save_as_mainfile(filepath=destination,compress=True)
)PY";
    QFile py(temp.filePath("write.py"));if(!py.open(QIODevice::WriteOnly)||py.write(script,sizeof(script)-1)!=qint64(sizeof(script)-1)){error="Unable to stage Blender writer.";return false;}py.close();
    const auto staged=temp.filePath("result.blend");
    QProcess process;process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(blender,{"--background","--factory-startup","--disable-autoexec","--python-exit-code","1","--python",py.fileName(),"--",data.fileName(),staged});
    if(!process.waitForStarted(10000)){error="Unable to start Blender: "+process.errorString();return false;}
    QElapsedTimer elapsed;elapsed.start();QByteArray log;
    while(process.state()!=QProcess::NotRunning){
        if(stopped(progress,error,"Creating native Blender scene…")||elapsed.elapsed()>180000){
            process.kill();process.waitForFinished(5000);if(error.isEmpty())error="Blender export timed out.";return false;
        }
        process.waitForFinished(100);log+=process.readAll();if(log.size()>16000)log=log.right(16000);
    }
    log+=process.readAll();
    if(process.exitStatus()!=QProcess::NormalExit||process.exitCode()!=0||QFileInfo(staged).size()<12){error="Blender could not save the native scene.\n"+QString::fromUtf8(log.right(2500));return false;}
    QFile in(staged);QSaveFile out(path);
    if(!in.open(QIODevice::ReadOnly)||!out.open(QIODevice::WriteOnly)){error="Unable to save Blender file.";return false;}
    while(!in.atEnd()){
        if(stopped(progress,error,"Saving Blender scene…")){out.cancelWriting();return false;}
        const auto bytes=in.read(1024*1024);
        if(bytes.isEmpty()||out.write(bytes)!=bytes.size()){error="Error writing Blender file.";return false;}
    }
    return commit(out,error);
}
} // namespace

QString modelExtension(ModelFormat f){
    switch(f){case ModelFormat::ThreeMF:return "3mf";case ModelFormat::STL:return "stl";case ModelFormat::OBJ:return "obj";case ModelFormat::PLY:return "ply";case ModelFormat::Blend:return "blend";}
    return {};
}
QString modelFilter(ModelFormat f){
    switch(f){case ModelFormat::ThreeMF:return "3D Manufacturing Format (*.3mf)";case ModelFormat::STL:return "Binary STL (*.stl)";case ModelFormat::OBJ:return "Wavefront OBJ (*.obj)";case ModelFormat::PLY:return "Polygon File Format (*.ply)";case ModelFormat::Blend:return "Blender project (*.blend)";}
    return {};
}
bool prepareExportModel(const MeshResult &mesh,const MeshOptions &geometry,const SurfaceLook &look,
                        const ModelExportOptions &options,ExportModel &out,QString &error){
    out={};error.clear();
    if(mesh.vertices.empty()||mesh.batches.empty()||mesh.vertices.size()%3){error="No valid 3D artwork to export.";return false;}
    if(mesh.effectiveQuality!=options.quality){error="The artwork exceeds the selected mesh quality budget. Choose a lower quality.";return false;}
    if(mesh.vertices.size()/3>maxModelTriangles){error="Model is too complex (1.5 million triangle export limit). Select a lower mesh quality.";return false;}
    if(!std::isfinite(options.widthMm)||options.widthMm<1||options.widthMm>10000){error="Model width must be between 1 and 10000 mm.";return false;}
    size_t expected=0;
    for(const auto &batch:mesh.batches){
        if(batch.first!=expected||batch.count%3||batch.count>mesh.vertices.size()-expected){error="Invalid mesh batch.";return false;}
        expected+=batch.count;
        ModelPart part;part.name=batch.support?QString("Design_%1").arg(out.parts.size()+1):QString("Lettering_%1").arg(out.parts.size()+1);
        std::unordered_map<Key,quint32,Hash> index;
        index.reserve(batch.count/2);
        auto vertexIndex=[&](const QVector3D &p){
            const Key key{qint64(std::llround(p.x()*weldScale)),qint64(std::llround(p.y()*weldScale)),qint64(std::llround(p.z()*weldScale))};
            auto it=index.find(key);if(it!=index.end())return it->second;
            // Points on opposite sides of the hash-cell boundary can still
            // be the same float vertex. Only weld at sub-contour precision.
            for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z){
                if(x==0&&y==0&&z==0)continue;
                auto neighbour=index.find({key.x+x,key.y+y,key.z+z});
                if(neighbour!=index.end()&&(part.vertices[neighbour->second]-p).lengthSquared()<9e-14f){
                    const auto j=neighbour->second;index.emplace(key,j);return j;
                }
            }
            const auto i=quint32(part.vertices.size());part.vertices.push_back(p);index.emplace(key,i);return i;
        };
        std::array<int,4> materials{-1,-1,-1,-1};
        for(size_t i=batch.first;i<expected;i+=3){
            const auto &v=mesh.vertices[i];
            const int slot=v.side>.75f?1:v.side>.1f?2:v.nz<0?3:0;
            if(materials[slot]<0)materials[slot]=int(materialIndex(out,surfaceMaterial(batch,geometry,look,v)));
            ModelTriangle t;t.material=quint32(materials[slot]);
            for(int k=0;k<3;++k){
                const auto &a=mesh.vertices[i+k];const auto p=vertexPos(a),n=vertexNormal(a);
                if(!finite(p)||!finite(n)||p.lengthSquared()>1e8f){error="Non-finite or invalid model geometry.";return false;}
                t.v[k]=vertexIndex(p);t.normals[k]=normal(n);
            }
            const auto a=part.vertices[t.v[0]],b=part.vertices[t.v[1]],c=part.vertices[t.v[2]];
            const auto cross=QVector3D::crossProduct(b-a,c-a);
            if(t.v[0]==t.v[1]||t.v[0]==t.v[2]||t.v[1]==t.v[2]||cross.lengthSquared()<1e-22f){++out.discarded;continue;}
            // The display mesh already has outward winding. Its analytic
            // shading normals can intentionally disagree near sharp tips.
            part.faces.push_back(t);
        }
        if(part.faces.empty())continue;
        stitchTJunctions(part);
        for(int pass=0;pass<2;++pass){
            if(!collapseMicroSeams(part))break;
            stitchTJunctions(part);
        }
        // Remove unused vertices after discarding zero-area triangles.
        std::vector<quint32> remap(part.vertices.size(),std::numeric_limits<quint32>::max());
        std::vector<QVector3D> compact;compact.reserve(part.vertices.size());
        for(auto &t:part.faces)for(auto &i:t.v){if(remap[i]==std::numeric_limits<quint32>::max()){remap[i]=quint32(compact.size());compact.push_back(part.vertices[i]);}i=remap[i];}
        part.vertices=std::move(compact);
        for(const auto &e:edgesOf(part)){
            if(e.second.count==1)++out.openEdges;
            else if(e.second.count!=2||e.second.balance!=0)++out.badEdges;
        }
        out.triangles+=part.faces.size();
        if(out.triangles>maxModelTriangles){error="Stitched mesh exceeds the model triangle limit.";return false;}
        out.parts.push_back(std::move(part));
    }
    if(expected!=mesh.vertices.size()||out.triangles==0){error="No complete model geometry.";return false;}
    QVector3D lo(1e10f,1e10f,1e10f),hi(-1e10f,-1e10f,-1e10f);
    for(auto &part:out.parts)for(auto &p:part.vertices){p=oriented(p,options.upright);for(int k=0;k<3;++k){lo[k]=std::min(lo[k],p[k]);hi[k]=std::max(hi[k],p[k]);}}
    if(hi.x()-lo.x()<1e-8){error="The artwork has no measurable width.";return false;}
    const float scale=float(options.widthMm/(hi.x()-lo.x()));
    const QVector3D origin((lo.x()+hi.x())*.5f,(lo.y()+hi.y())*.5f,lo.z());
    for(auto &part:out.parts){
        for(auto &p:part.vertices)p=(p-origin)*scale;
        for(auto &t:part.faces)for(auto &n:t.normals)n=oriented(n,options.upright);
    }
    out.dimensions=(hi-lo)*scale;
    out.overlappingPartsPossible=out.parts.size()>1;
    return true;
}
bool writeExportModel(const ExportModel &model,const ModelExportOptions &options,const QString &path,QString &error,const ModelProgress &progress,QString *sidecar){
    if(!Practice::mayWrite(path,error))return false;
    error.clear();if(sidecar)sidecar->clear();
    if(!model.triangles||model.parts.empty()||model.materials.empty()||modelExtension(options.format).isEmpty()||
       QFileInfo(path).suffix().toLower()!=modelExtension(options.format)){error="Choose a valid model and the selected file extension.";return false;}
    if(stopped(progress,error,"Writing model…"))return false;
    if(options.format==ModelFormat::ThreeMF&&!model.closed()){
        error=QString("3MF requires closed, consistently oriented mesh surfaces. This model has %1 boundary edges and %2 other edge defects. Try a simpler bevel or export OBJ for repair.").arg(model.openEdges).arg(model.badEdges);return false;
    }
    switch(options.format){
    case ModelFormat::ThreeMF:return write3mf(model,path,error);
    case ModelFormat::STL:return writeStl(model,path,error);
    case ModelFormat::OBJ:return writeObj(model,path,error,sidecar);
    case ModelFormat::PLY:return writePly(model,path,error);
    case ModelFormat::Blend:return writeBlend(model,path,error,progress);
    }
    error="Unsupported model format.";return false;
}

ModelExportDialog::ModelExportDialog(QWidget *parent):QDialog(parent){
    setWindowTitle("Export 3D model");setObjectName("modelExportDialog");
    auto *layout=new QVBoxLayout(this);auto *form=new QFormLayout;layout->addLayout(form);
    format=new QComboBox;format->setObjectName("modelExportFormat");
    format->addItems({"3MF · 3D printing with colours","STL · binary mesh","OBJ · mesh + MTL materials","PLY · coloured mesh","BLEND · native Blender scene"});
    form->addRow("Format",format);
    mesh=new QComboBox;mesh->setObjectName("modelExportQuality");mesh->addItems({"Preview (Fast)","High","Ultra"});mesh->setCurrentIndex(1);form->addRow("Mesh quality",mesh);
    width=new QDoubleSpinBox;width->setObjectName("modelExportWidth");width->setRange(1,10000);width->setDecimals(2);width->setValue(100);width->setSuffix(" mm");form->addRow("Model width",width);
    orientation=new QComboBox;orientation->setObjectName("modelExportOrientation");orientation->addItems({"Face up (XY plane, Z depth)","Upright (Z up, Y depth)"});form->addRow("Orientation",orientation);
    details=new QLabel;details->setWordWrap(true);details->setMinimumWidth(330);layout->addWidget(details);
    buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Export…");layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(format,&QComboBox::currentIndexChanged,this,[this]{refresh();});refresh();
}
ModelExportOptions ModelExportDialog::options()const{return {ModelFormat(format->currentIndex()),MeshQuality(mesh->currentIndex()),width->value(),orientation->currentIndex()==1};}
void ModelExportDialog::refresh(){
    const auto f=options().format;
    QString info;
    switch(f){
    case ModelFormat::ThreeMF:info="Millimetre units and base surface colours. Requires closed meshes. Separate or intersecting parts may need union/repair before printing.";break;
    case ModelFormat::STL:info="Geometry only (millimetre coordinates). No colours or textures; separate or intersecting parts may need union/repair before printing.";break;
    case ModelFormat::OBJ:info="Mesh, shading normals and base colours. Keep the companion MTL file beside the OBJ.";break;
    case ModelFormat::PLY:info="Indexed mesh with vertex and face colours. Reader support for face colours varies.";break;
    case ModelFormat::Blend:info="Native editable Blender mesh objects with basic materials. Requires Blender installed locally.";break;
    }
    const bool available=f!=ModelFormat::Blend||!QStandardPaths::findExecutable("blender").isEmpty();
    if(!available)info+="\nBlender was not found. Install blender and reopen this dialog.";
    details->setText(info+"\nExports static geometry, not camera, lighting, textures or animation.");
    buttons->button(QDialogButtonBox::Ok)->setEnabled(available);
}
int modelExportTest(const QString &directory,bool blenderRequired){
    auto fail=[](const QString &s){qCritical()<<"3D model export QA:"<<s;return 1;};
    QTemporaryDir scratch;
    const QString folder=directory.isEmpty()?scratch.path():directory;
    if(folder.isEmpty()||!QDir().mkpath(folder))return fail("output directory");
    auto path=[&](const QString &name){return QDir(folder).filePath(name);};
    QFont font("DejaVu Sans",12,QFont::Bold);
    MeshOptions g;g.quality=MeshQuality::High;g.depth=.2f;g.profile=0;g.bevelWidth=0;
    SurfaceLook look;look.front=QColor("#27a6c0");look.sides=QColor("#134c62");look.bevel=QColor("#e8b85e");look.back=QColor("#b94237");
    ModelExportOptions o;ExportModel model;QString error;
    auto build=[&](const QString &text){return prepareExportModel(makeTextMesh(text,font,g),g,look,o,model,error);};
    if(!build("O")||!model.closed()||std::abs(model.dimensions.x()-100)>.001f)return fail(QString("closed O: %1, %2 boundary / %3 other").arg(error).arg(model.openEdges).arg(model.badEdges));
    // Check the counter (hole) is not covered on the front or back.
    for(const auto &p:model.parts)for(const auto &t:p.faces){
        const auto a=p.vertices[t.v[0]],b=p.vertices[t.v[1]],c=p.vertices[t.v[2]];
        if(std::abs(a.z()-b.z())>1e-5||std::abs(a.z()-c.z())>1e-5)continue;
        const auto d=[](QVector3D u,QVector3D v){return u.x()*v.y()-u.y()*v.x();};
        const float x=d(a,b),y=d(b,c),z=d(c,a);
        if((x>.001&&y>.001&&z>.001)||(x<-.001&&y<-.001&&z<-.001))return fail("O counter filled");
    }
    g.profile=2;g.bevelWidth=.012f;g.design.mode=DesignMode::Border;g.design.shape=DesignShape::RoundedRectangle;
    g.design.colour=QColor("#bd851d");g.design.thickness=14;g.design.bevel=4;g.design.profile=2;
    g.runs={{0,1,font.family(),100,true,false}};g.runs[0].part.colours[0]=QColor("#ff4040");
    if(!build("RBSB")||model.parts.size()<2)return fail("bevelled frame artwork: "+error);
    qInfo()<<"Rounded frame geometry audit"<<model.triangles<<"triangles,"<<model.openEdges<<"boundary,"<<model.badEdges<<"other";
    if(!model.closed()){
        for(const auto &p:model.parts){
            size_t count=0;const auto edges=edgesOf(p);
            for(const auto &e:edges)if(e.second.count==1){
                if(count<24){const auto a=p.vertices[quint32(e.first>>32)],b=p.vertices[quint32(e.first)];
                    qInfo()<<"Open edge"<<p.name<<a<<b<<"length mm"<<(a-b).length();}
                ++count;
            }
            qInfo()<<"Part audit"<<p.name<<count;
        }
        return fail(QString("rounded frame mesh not closed: %1/%2").arg(model.openEdges).arg(model.badEdges));
    }
    const auto width=model.dimensions.x();
    for(auto f:{ModelFormat::ThreeMF,ModelFormat::STL,ModelFormat::OBJ,ModelFormat::PLY,ModelFormat::Blend}){
        if(f==ModelFormat::Blend&&QStandardPaths::findExecutable("blender").isEmpty()){
            if(blenderRequired)return fail("Blender required");continue;
        }
        o.format=f;QString sidecar;
        if(!writeExportModel(model,o,path("model."+modelExtension(f)),error,{},&sidecar))return fail(modelExtension(f)+": "+error);
        if(QFileInfo(path("model."+modelExtension(f))).size()<=80)return fail("empty export");
        if(f==ModelFormat::OBJ&&!QFileInfo::exists(sidecar))return fail("missing MTL");
    }
    QFile stl(path("model.stl"));if(!stl.open(QIODevice::ReadOnly)||stl.size()!=84+qint64(model.triangles)*50)return fail("binary STL exact size");
    if(!stl.seek(80))return fail("STL seek");
    QDataStream st(&stl);streamSetup(st);quint32 count;st>>count;if(count!=model.triangles)return fail("STL triangle count");
    const auto cancelled=path("cancelled.stl");o.format=ModelFormat::STL;
    if(writeExportModel(model,o,cancelled,error,[](const QString&){return false;})||QFileInfo::exists(cancelled)||error!="Export cancelled.")return fail("cancel");
    const auto modelBytes=stl.size();stl.close();
    o.upright=true;o.widthMm=240;
    if(!build("RBSB")||std::abs(model.dimensions.x()-240)>.002f||std::abs(width-100)>.002f)return fail("orientation / scale");
    if(!writeExportModel(model,o,path("upright.stl"),error)||QFileInfo(path("upright.stl")).size()!=modelBytes)return fail("upright export");
    o.upright=false;o.widthMm=100;g.design.mode=DesignMode::Cutout;g.design.shape=DesignShape::Rectangle;g.profile=0;g.design.bevel=0;g.runs.clear();
    if(!build("O")||model.parts.size()!=1||!model.closed())return fail("cutout solid");
    o.format=ModelFormat::ThreeMF;if(!writeExportModel(model,o,path("cutout.3mf"),error))return fail(error);
    int arrowIndex=-1;const auto &library=svgArtworkLibrary();
    for(int i=0;i<library.size();++i)if(library[i].name=="Arrowhead Sign"){arrowIndex=i;break;}
    if(arrowIndex<0||!loadSvgArtwork(arrowIndex,g.design.customShape,error))return fail("SVG asset: "+error);
    g.design.mode=DesignMode::Board;g.design.useCustomShape=true;
    g.design.svgSize.fixedSize=true;g.design.svgSize.width=160;g.design.svgSize.height=85;
    if(!build("RBSB")||model.parts.size()<2||!model.closed())return fail(QString("independently sized SVG board edge audit: %1/%2").arg(model.openEdges).arg(model.badEdges));
    if(!writeExportModel(model,o,path("svg-board.3mf"),error))return fail(error);
    ModelExportDialog dialog(nullptr);
    if(dialog.options().quality!=MeshQuality::High||dialog.options().widthMm!=100||dialog.options().format!=ModelFormat::ThreeMF)return fail("dialog defaults");
    dialog.show();QApplication::processEvents();dialog.grab().save(path("model-export-dialog.png"));
    qInfo()<<"Model export QA passed: indexed closed meshes, counter, rounded border, independent colours, millimetres, orientation, cancellation and native file formats.";
    return 0;
}
