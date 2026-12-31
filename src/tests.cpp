#include "tests.h"
#include "mesh.h"
#include "svg_library.h"
#include <QBuffer>
#include <QDebug>
#include <algorithm>
#include <limits>
#include <cmath>
#include <set>
#include <tuple>
#include <map>
#include <QElapsedTimer>

namespace {
int fail(const char *message){qCritical()<<message;return 1;}
struct Bounds {
    float left=1e5f,right=-1e5f,bottom=1e5f,top=-1e5f;
    float ratio()const{return (right-left)/(top-bottom);}
};
Bounds bounds(const std::vector<Vertex> &m,bool bottomOnly=false){
    Bounds b;for(const auto &v:m){if(bottomOnly&&v.py>=0)continue;
        b.left=std::min(b.left,v.px);b.right=std::max(b.right,v.px);
        b.bottom=std::min(b.bottom,v.py);b.top=std::max(b.top,v.py);}
    return b;
}
bool valid(const std::vector<Vertex> &m){
    if(m.empty()||m.size()%3)return false;
    for(const auto &v:m){
        for(float a:{v.px,v.py,v.pz,v.nx,v.ny,v.nz})if(!std::isfinite(a))return false;
        if(std::abs(v.nx*v.nx+v.ny*v.ny+v.nz*v.nz-1)>.01f)return false;
    }
    return true;
}
bool filledAtOrigin(const std::vector<Vertex> &m){
    for(size_t i=0;i+2<m.size();i+=3){
        const auto a=m[i],b=m[i+1],c=m[i+2];
        if(a.pz<0||b.pz<0||c.pz<0||a.side==1)continue;
        auto cross=[](Vertex u,Vertex v){return u.px*v.py-u.py*v.px;};
        float x=cross(a,b),y=cross(b,c),z=cross(c,a);
        if((x>1e-7f&&y>1e-7f&&z>1e-7f)||(x<-1e-7f&&y<-1e-7f&&z<-1e-7f))return true;
    }return false;
}
}
int bevelTest(){
    QFont f("DejaVu Sans",12,QFont::Bold);
    MeshOptions o;o.depth=.35f;o.bevelWidth=.025f;
    std::set<std::set<int>> profiles;
    for(int profile=1;profile<bevelProfiles().size();++profile){
        o.profile=profile;
        auto mesh=makeTextMesh("O",f,o);
        if(!valid(mesh.vertices)||mesh.effectiveBevel<=0||mesh.effectiveBevel>o.bevelWidth||filledAtOrigin(mesh.vertices)){
            qCritical()<<"Profile failed:"<<profile<<"width:"<<mesh.effectiveBevel;return 1;
        }
        std::set<int> heights;bool front=false,back=false,wall=false;
        for(auto v:mesh.vertices){
            if(v.side==.4f)heights.insert(qRound(v.pz*100000));
            if(v.side==0&&v.nz>0)front=true;
            if(v.side==0&&v.nz<0)back=true;
            if(v.side==1)wall=true;
        }
        if(heights.empty()||!front||!back||!wall)return fail("Missing bevel/caps/wall");
        profiles.insert(heights);
    }
    // Stepped profiles can share elevations but their cross sections differ.
    if(bevelProfiles().size()!=34||profiles.size()<31)return fail("Insufficient distinct bevel cross sections");
    o.profile=2;o.bevelWidth=.20f;
    auto narrow=makeTextMesh("i8@R",QFont("DejaVu Sans"),o);
    if(!valid(narrow.vertices)||narrow.effectiveBevel>o.bevelWidth)return fail("Narrow letter clamp");
    o.bevelWidth=.02f;o.depth=.01f;auto shallow=makeTextMesh("B",f,o);
    if(!valid(shallow.vertices))return fail("Shallow bevel");
    for(const auto &v:shallow.vertices)if(std::abs(v.pz)>.00501f)return fail("Bevel extends beyond depth");
    qInfo()<<bevelProfiles().size()-1<<"bevel profiles, valid normals, front/back/walls, O hole, narrow contours and shallow extrusion passed; distinct cross sections"<<profiles.size();
    return 0;
}
int typographyTest(){
    QFont f("DejaVu Sans",12,QFont::Bold);
    MeshOptions o;
    auto a=makeTextMesh("HELLO",f,o);
    o.tracking=170;auto b=makeTextMesh("HELLO",f,o);
    if(!valid(a.vertices)||!valid(b.vertices)||bounds(b.vertices).ratio()<=bounds(a.vertices).ratio()*1.05f)return fail("Tracking had no measurable effect");
    o.tracking=100;
    auto tight=makeTextMesh("WIDE\nWIDE",f,o);o.lineSpacing=180;auto wide=makeTextMesh("WIDE\nWIDE",f,o);
    if(!valid(tight.vertices)||!valid(wide.vertices)||bounds(wide.vertices).ratio()>=bounds(tight.vertices).ratio())return fail("Line spacing had no effect");
    o.lineSpacing=100;o.align=TextAlign::Left;auto left=makeTextMesh("WWWW\nI",f,o);
    o.align=TextAlign::Right;auto right=makeTextMesh("WWWW\nI",f,o);
    if(!valid(left.vertices)||!valid(right.vertices)||bounds(left.vertices,true).right>=bounds(right.vertices,true).right-.3f)return fail("Multiline alignment failed");
    o.align=TextAlign::Center;o.runs={{0,4,"DejaVu Sans",100,true,false},{5,4,"DejaVu Serif",45,false,true}};
    auto mixed=makeTextMesh("TEXT\nTEXT",f,o);o.runs.clear();auto plain=makeTextMesh("TEXT\nTEXT",f,o);
    if(!valid(mixed.vertices)||!valid(plain.vertices)||mixed.vertices.size()==plain.vertices.size())return fail("Rich glyph styles had no effect");
    for(const auto &unicode:{QString::fromUtf8(u8"Á café"),QString::fromUtf8(u8"سلام"),QString::fromUtf8(u8"ﬁ & Ω")}){
        if(!valid(makeTextMesh(unicode,f,o).vertices))return fail("Unicode shaping failed");
    }
    qInfo()<<"Tracking, line spacing, alignment, styled ranges and Unicode glyph tests passed";return 0;
}
int smoothTest(){
    if(!bevelFieldRegression())return fail("continuous miter normal field");
    QFont font("DejaVu Sans",12,QFont::Bold);
    MeshOptions options;options.depth=.28f;
    QElapsedTimer timer;timer.start();
    options.quality=MeshQuality::Preview;const auto draft=makeTextMesh("OS",font,options);
    options.quality=MeshQuality::High;const auto high=makeTextMesh("OS",font,options);
    options.quality=MeshQuality::Ultra;const auto ultra=makeTextMesh("OS",font,options);
    if(!valid(draft.vertices)||!valid(high.vertices)||!valid(ultra.vertices)||
        high.outlineVertices<=draft.outlineVertices*2||ultra.outlineVertices<=high.outlineVertices){
        qCritical()<<"Curve subdivision counts"<<draft.outlineVertices<<high.outlineVertices<<ultra.outlineVertices;
        return fail("adaptive curve detail");
    }
    using Key=std::tuple<int,int,int>;
    auto minSharedDot=[](const std::vector<Vertex> &vertices,float surface){
        std::map<Key,QVector3D> normals;float minDot=1;
        for(const auto &v:vertices){
            if(v.side!=surface)continue;
            const Key k{qRound(v.px*1000000),qRound(v.py*1000000),qRound(v.pz*1000000)};
            const QVector3D n(v.nx,v.ny,v.nz);auto [it,inserted]=normals.emplace(k,n);
            if(!inserted)minDot=std::min(minDot,QVector3D::dotProduct(n,it->second));
        }
        return minDot;
    };
    options.quality=MeshQuality::High;
    auto round=makeTextMesh("O",font,options),sharp=makeTextMesh("L",font,options);
    const auto roundDot=minSharedDot(round.vertices,1),sharpDot=minSharedDot(sharp.vertices,1);
    if(roundDot<.995f||sharpDot>.5f){qCritical()<<"Normal continuity:" <<roundDot<<sharpDot;return fail("smooth walls/retained corners");}
    options.profile=2;options.bevelWidth=.025f;
    auto rounded=makeTextMesh("O",font,options);
    if(!valid(rounded.vertices)||rounded.effectiveBevel<=0||filledAtOrigin(rounded.vertices))return fail("rounded bevel geometry");
    bool horizontal=false,vertical=false;
    for(const auto &v:rounded.vertices){
        if(v.side==0&&(std::abs(v.nx)>1e-6f||std::abs(v.ny)>1e-6f||std::abs(std::abs(v.nz)-1)>1e-6f))return fail("planar cap normal");
        if(v.side==.4f){horizontal|=std::abs(v.nz)<.001f;vertical|=std::abs(v.nz)>.9999f;}
    }
    const auto bevelDot=minSharedDot(rounded.vertices,.4f);
    if(!horizontal||!vertical||bevelDot<.995f){qCritical()<<"Bevel tangents:" <<horizontal<<vertical<<bevelDot;return fail("continuous rounded bevel normals");}
    // Sharp outline corners retain creases on the walls, but a rounded
    // bevel must not shade a shared vertex differently across tessellation.
    options.quality=MeshQuality::Ultra;
    auto mixedCorners=makeTextMesh("RBSB",font,options);
    const auto cornerBevelDot=minSharedDot(mixedCorners.vertices,.4f);
    if(!valid(mixedCorners.vertices)||mixedCorners.effectiveBevel<=0||cornerBevelDot<.995f){
        qCritical()<<"Shared corner bevel normal dot:"<<cornerBevelDot;
        return fail("bevel corner continuity");
    }
    // Validate the actual reported RBSB fixture at wider settings. The
    // front projection of caps plus bevel bands must cover the same area
    // as the original cap, with no overlapping bands or missing sections.
    auto projectedArea=[](const std::vector<Vertex> &verts){
        double sum=0;
        for(size_t i=0;i+2<verts.size();i+=3){
            const auto &a=verts[i],&b=verts[i+1],&c=verts[i+2];
            if(a.side==1||a.pz<0||b.pz<0||c.pz<0)continue;
            sum+=std::abs((double(b.px)-a.px)*(double(c.py)-a.py)-(double(b.py)-a.py)*(double(c.px)-a.px))*.5;
        }
        return sum;
    };
    double maxAreaError=0;
    for(auto quality:{MeshQuality::High,MeshQuality::Ultra}){
        MeshOptions plain;plain.depth=.28f;plain.quality=quality;
        const auto cap=makeTextMesh("RBSB",font,plain);
        const double baseline=projectedArea(cap.vertices);
        plain.profile=2;
        for(float width:{.028f,.056f}){
            plain.bevelWidth=width;
            const auto bevel=makeTextMesh("RBSB",font,plain);
            if(!valid(bevel.vertices)||bevel.effectiveBevel<=0||baseline<=0)return fail("RBSB rounded terminal mesh");
            qInfo()<<"Paired terminal bands"<<int(quality)<<width<<bevel.pairedBevelBands<<"/"<<bevel.bevelBands;
            const double areaError=std::abs(projectedArea(bevel.vertices)-baseline)/baseline;
            maxAreaError=std::max(maxAreaError,areaError);
            if(areaError>.002){qCritical()<<"Projected band area error"<<areaError;return fail("overlapping or missing bevel bands");}
        }
    }
    qInfo()<<"Adaptive outline points Preview/High/Ultra:"<<draft.outlineVertices<<high.outlineVertices<<ultra.outlineVertices
           <<"; rounded wall normal dot:"<<roundDot<<"; sharp wall dot:"<<sharpDot<<"; rounded bevel dot:"<<bevelDot
           <<"; corner bevel dot:"<<cornerBevelDot<<"; maximum projected bevel area error:"<<maxAreaError<<"; total test milliseconds:"<<timer.elapsed();
    return 0;
}

int partTest(){
    QFont font("DejaVu Sans",12,QFont::Bold);
    MeshOptions o;o.depth=.25f;o.profile=0;
    const auto ordinary=makeTextMesh("OO",font,o);
    if(!valid(ordinary.vertices)||ordinary.batches.size()!=1)return fail("Single batch regression");
    o.runs={{0,1,font.family(),100,true,false},{1,1,font.family(),100,true,false}};
    auto &a=o.runs[0].part;auto &b=o.runs[1].part;
    a.depth=40;a.width=0;a.profile=0;a.colours[0]=QColor("#cc2020");
    b.depth=10;b.width=0;b.profile=0;b.finish=6;b.colours[0]=QColor("#3030df");
    const auto mixed=makeTextMesh("OO",font,o);
    if(!valid(mixed.vertices)||mixed.batches.size()!=2)return fail("Independent batches");
    size_t n=0;float left=1e5f,right=-1e5f;
    for(size_t i=0;i<mixed.batches.size();++i){
        const auto &m=mixed.batches[i];
        if(m.first!=n||!m.count||m.count%3||m.first+m.count>mixed.vertices.size()||m.style!=(i?b:a))
            return fail("Batch material or draw range");
        float minZ=1e5f,maxZ=-1e5f,minX=1e5f,maxX=-1e5f;
        for(size_t k=m.first;k<m.first+m.count;++k){
            const auto v=mixed.vertices[k];minZ=std::min(minZ,v.pz);maxZ=std::max(maxZ,v.pz);
            minX=std::min(minX,v.px);maxX=std::max(maxX,v.px);
        }
        const float expected=i?.05f:.20f;
        if(std::abs(minZ+expected)>.00001f||std::abs(maxZ-expected)>.00001f)return fail("Independent extrusion depth");
        if((i==0&&maxX>=0)||(i==1&&minX<=0))return fail("Text positions changed");
        left=std::min(left,minX);right=std::max(right,maxX);n+=m.count;
    }
    const auto whole=bounds(ordinary.vertices);
    if(n!=mixed.vertices.size()||std::abs(left-whole.left)>.00001f||std::abs(right-whole.right)>.00001f)
        return fail("Shared layout or lost geometry");
    a.profile=2;a.width=28;b.profile=33;b.width=8;
    const auto bevelled=makeTextMesh("OO",font,o);
    if(!valid(bevelled.vertices)||bevelled.batches.size()!=2||
       bevelled.batches[0].effectiveBevel<=0||bevelled.batches[1].effectiveBevel<=0||
       bevelled.batches[0].effectiveBevel> .028001f||bevelled.batches[1].effectiveBevel>.008001f||
       bevelled.batches[0].profile!=2||bevelled.batches[1].profile!=33)return fail("Independent bevels");
    a=PartStyle{};b=PartStyle{};
    if(makeTextMesh("OO",font,o).batches.size()!=1)return fail("Clear overrides restores single batch");
    // Unicode with a selected range, including joining and shared ligatures.
    o.runs={{0,1,font.family(),100,true,false}};o.runs[0].part.depth=10;
    for(const auto &word:{QString::fromUtf8(u8"office"),QString::fromUtf8(u8"سلام"),QString::fromUtf8(u8"Á café")}){
        const auto mesh=makeTextMesh(word,font,o);if(!valid(mesh.vertices))return fail("Styled Unicode mesh");
    }
    qInfo()<<"Independent parts: depth, profile, bevel width, material assignment, shared layout, reset and Unicode passed.";
    return 0;
}

namespace {
bool capCovers(const MeshResult &mesh,const MeshBatch &batch,float x,float y,bool front){
    const auto cross=[&](const Vertex &a,const Vertex &b){
        return (a.px-x)*(b.py-y)-(a.py-y)*(b.px-x);
    };
    for(size_t i=batch.first;i+2<batch.first+batch.count;i+=3){
        const auto &a=mesh.vertices[i],&b=mesh.vertices[i+1],&c=mesh.vertices[i+2];
        if(a.side!=0||b.side!=0||c.side!=0||(front?a.nz<.99f:a.nz>-.99f))continue;
        const float u=cross(a,b),v=cross(b,c),w=cross(c,a);
        if((u>=-1e-8f&&v>=-1e-8f&&w>=-1e-8f)||(u<=1e-8f&&v<=1e-8f&&w<=1e-8f))return true;
    }
    return false;
}
}
int designTest(){
    QFont f("DejaVu Sans",12,QFont::Bold);
    MeshOptions o;o.quality=MeshQuality::Preview;o.design.bevel=0;o.design.thickness=18;
    if(designShapeNames().size()!=int(DesignShape::Count))return fail("shape name count");
    for(int shape=0;shape<int(DesignShape::Count);++shape)for(int mode=0;mode<5;++mode){
        o.design.shape=DesignShape(shape);o.design.mode=DesignMode(mode);
        const auto mesh=makeTextMesh("I",f,o);
        const size_t expected=mode==0||mode==3?1:2;
        if(!valid(mesh.vertices)||mesh.batches.size()!=expected){
            qCritical()<<"Design shape/mode mesh failed"<<shape<<mode;return 1;
        }
        if(mesh.batches.front().support!=(mode!=0))return fail("design batch roles");
        if(mode==0)continue;
        const auto &body=mesh.batches.front();
        const bool solid=mode==1||mode==2;
        if(capCovers(mesh,body,0,0,true)!=solid||capCovers(mesh,body,0,0,false)!=solid){
            qCritical()<<"Design front/rear coverage failed"<<shape<<mode;return 1;
        }
        bool wall=false;for(size_t i=body.first;i<body.first+body.count;++i)wall=wall||mesh.vertices[i].side==1;
        if(!wall||std::abs(body.depth-.18f)>.00001f)return fail("panel depth and walls");
        if(expected==2){
            const auto &letters=mesh.batches[1];
            if(letters.support||!capCovers(mesh,letters,0,0,true))return fail("letter batch");
            if(mode==1&&std::abs(letters.depth-.004f)>.00001f)return fail("flat button lettering");
            if(mode==2&&(letters.centreZ+letters.depth*.5f<.2f||letters.centreZ-letters.depth*.5f>0))
                return fail("raised lettering sits on board");
        }
    }
    // Verify different outlines and robust multiline fit under bevel,
    // including concave shapes and high frame-width settings.
    std::set<QString> outlines;
    for(int shape=0;shape<int(DesignShape::Count);++shape){
        const auto preview=designShapePreview(DesignShape(shape));QString key;
        for(const auto &p:preview)key+=QString::number(p.x(),'f',5)+","+QString::number(p.y(),'f',5)+";";
        if(preview.size()<3||!outlines.insert(key).second)return fail("unique shape outlines");
        o.design.shape=DesignShape(shape);o.design.padding=5;o.design.borderWidth=2;
        o.design.bevel=18;o.design.profile=2;o.profile=0;o.bevelWidth=0;
        for(auto mode:{DesignMode::Board,DesignMode::Cutout,DesignMode::Border}){
            o.design.mode=mode;const auto mesh=makeTextMesh("RBSB\nOO",f,o);
            if(!valid(mesh.vertices)||mesh.batches.empty()||!mesh.batches[0].support){
                qCritical()<<"Multiline bevelled shape failed"<<shape<<int(mode);return 1;
            }
            if(mode==DesignMode::Border&&capCovers(mesh,mesh.batches[0],0,0,true))return fail("open frame centre");
            // Blank shapes must still create a real extruded support.
            if(!valid(makeTextMesh("",f,o).vertices))return fail("blank expanded shape");
        }
        o.design.borderWidth=40;o.design.mode=DesignMode::Border;
        if(!valid(makeTextMesh("RBSB",f,o).vertices)){qCritical()<<"Wide frame failed"<<shape;return 1;}
    }
    o.design=DesignSettings{};o.design.bevel=0;o.design.thickness=18;
    o.design.mode=DesignMode::Text;
    const auto glyph=makeTextMesh("O",f,o);
    o.design.mode=DesignMode::Cutout;
    const auto cut=makeTextMesh("O",f,o);
    if(!valid(cut.vertices)||!capCovers(cut,cut.batches[0],0,0,true)||!capCovers(cut,cut.batches[0],0,0,false))
        return fail("cutout preserves enclosed counter island");
    bool tested=false;
    for(size_t i=0;i+2<glyph.vertices.size();i+=3){
        const auto &a=glyph.vertices[i],&b=glyph.vertices[i+1],&c=glyph.vertices[i+2];
        if(a.side!=0||a.nz<.99f)continue;
        const float x=(a.px+b.px+c.px)/3,y=(a.py+b.py+c.py)/3;
        if(capCovers(cut,cut.batches[0],x,y,true)||capCovers(cut,cut.batches[0],x,y,false))
            return fail("glyph stroke not removed on both caps");
        tested=true;
    }
    if(!tested)return fail("cutout stroke fixture");
    for(int mode=1;mode<=4;++mode){
        o.design.mode=DesignMode(mode);o.design.shape=DesignShape::Oval;o.design.bevel=18;
        o.profile=2;o.bevelWidth=.02f;
        const auto mesh=makeTextMesh("RBSB\nDesign",f,o);
        if(!valid(mesh.vertices)||mesh.batches.empty()||!mesh.batches.front().support||
           mesh.batches.front().effectiveBevel<=0)return fail("bevelled multiline design");
        const auto blank=makeTextMesh("",f,o);
        if(!valid(blank.vertices)||blank.batches.size()!=1||!blank.batches[0].support)return fail("blank design shape");
    }
    o.design.mode=DesignMode::Board;o.design.shape=DesignShape::RoundedRectangle;o.profile=2;o.bevelWidth=.02f;
    for(int profile:{0,1,5,12,33}){
        o.design.profile=profile;const auto mesh=makeTextMesh("RBSB",f,o);
        if(!valid(mesh.vertices)||mesh.batches.size()!=2||mesh.batches[0].profile!=profile||mesh.batches[1].profile!=2||
           (profile==0&&mesh.batches[0].effectiveBevel!=0))return fail("independent panel bevel profile");
    }
    o.design.profile=999;if(!makeTextMesh("I",f,o).vertices.empty())return fail("invalid panel profile");o.design.profile=2;
    o.design.padding=0;if(!makeTextMesh("I",f,o).vertices.empty())return fail("invalid design settings");
    qInfo()<<"Design geometry passed:" << int(DesignShape::Count)*5 << "shape/mode combinations, unique outlines, thin/wide frames, true front/back holes, enclosed counters, panel walls, flat and raised depth, bevelled multiline and blank shapes.";
    return 0;
}


int svgGeometryTest(){
    QFont f("DejaVu Sans",12,QFont::Bold);MeshOptions o;o.design.mode=DesignMode::Board;
    o.design.useCustomShape=true;o.design.bevel=0;o.design.padding=20;o.design.thickness=18;
    QString error;const QByteArray fixture=R"SVG(<svg><path fill-rule="evenodd" d="M0 0 H200 V100 H0 Z M15 35 H45 V65 H15 Z"/><rect x="180" y="0" width="20" height="100"/></svg>)SVG";
    if(!parseSvgShape(fixture,"fixture.svg",o.design.customShape,error)||!usableSvgShape(o.design.customShape))return fail("SVG fixture");
    for(auto q:{MeshQuality::Preview,MeshQuality::High,MeshQuality::Ultra}){
        o.quality=q;auto m=makeTextMesh("",f,o);
        if(!valid(m.vertices)||m.batches.size()!=1||!m.batches[0].support)return fail("SVG board mesh");
        float x=0,y=0;for(const auto &v:m.vertices){x=std::max(x,std::abs(v.px));y=std::max(y,std::abs(v.py));}
        if(std::abs(x/y-2.f)>.0001f)return fail("SVG aspect ratio");
        for(bool front:{true,false}){
            if(!capCovers(m,m.batches[0],0,0,front)||capCovers(m,m.batches[0],-.7f*x,0,front)||
               !capCovers(m,m.batches[0],.9f*x,0,front))return fail("SVG filled geometry, overlap and through-hole");
        }
    }
    // Anisotropic resize is applied to the silhouette, not the text or
    // extrusion. The actual through-hole must follow both transformed axes.
    for(auto q:{MeshQuality::Preview,MeshQuality::High,MeshQuality::Ultra}){
        o.quality=q;o.design.svgSize=SvgSizeSettings{};
        const auto normal=makeTextMesh("",f,o);const auto a=bounds(normal.vertices);
        o.design.svgSize={160,125,false};const auto resized=makeTextMesh("",f,o);
        if(!valid(resized.vertices)||resized.batches.size()!=1)return fail("resized SVG mesh");
        const auto b=bounds(resized.vertices);
        if(std::abs((b.right-b.left)/(a.right-a.left)-1.6f)>.0001f||
           std::abs((b.top-b.bottom)/(a.top-a.bottom)-1.25f)>.0001f||
           resized.batches[0].depth!=normal.batches[0].depth)return fail("independent SVG axis bounds/depth");
        for(bool front:{true,false}){
            if(!capCovers(resized,resized.batches[0],0,0,front)||
               capCovers(resized,resized.batches[0],-.7f*b.right,0,front))return fail("resized SVG through-hole");
        }
    }
    for(auto mode:{DesignMode::Button,DesignMode::Board,DesignMode::Cutout,DesignMode::Border}){
        o.design.mode=mode;o.quality=MeshQuality::High;
        const auto m=makeTextMesh("I",f,o);
        if(!valid(m.vertices)||m.batches.size()!=(mode==DesignMode::Cutout?1:2)||
           (mode==DesignMode::Border&&capCovers(m,m.batches[0],0,0,true))||
           (mode==DesignMode::Cutout&&capCovers(m,m.batches[0],0,0,true)))return fail("custom SVG design mode");
    }
    o.design.mode=DesignMode::Board;o.design.bevel=12;
    auto curved=makeTextMesh("RBSB",f,o);
    if(!valid(curved.vertices)||curved.batches[0].effectiveBevel<=0)return fail("custom SVG bevel");
    // Fixed, unrotated dimensions are world-space dimensions, independent
    // of auto padding and text layout. Translation/rotation must carry the
    // original SVG holes along with the plaque, but never the lettering.
    MeshOptions fixed=o;fixed.design.bevel=0;fixed.design.mode=DesignMode::Board;
    fixed.design.svgSize={180,70,false,true,18,-12,90};
    auto sameVertex=[](const Vertex &a,const Vertex &b){return a.px==b.px&&a.py==b.py&&a.pz==b.pz&&
        a.nx==b.nx&&a.ny==b.ny&&a.nz==b.nz&&a.side==b.side;};
    const auto close=[](float a,float b){return std::abs(a-b)<.0001f;};
    for(auto q:{MeshQuality::Preview,MeshQuality::High,MeshQuality::Ultra}){
        fixed.quality=q;
        const auto m=makeTextMesh("",f,fixed);const auto b=bounds(m.vertices);
        if(!valid(m.vertices)||!close(b.right-b.left,1.4f)||!close(b.top-b.bottom,3.6f)||
            !close((b.left+b.right)/2,.36f)||!close((b.top+b.bottom)/2,-.24f))
            return fail("fixed SVG rotated/translated bounds");
        for(bool front:{true,false}){
            if(!capCovers(m,m.batches[0],.36f,-.24f,front)||
                capCovers(m,m.batches[0],.36f,-.24f-1.26f,front))return fail("transformed SVG through-hole");
        }
        auto other=fixed;other.design.padding=99;
        const auto withText=makeTextMesh("RBSB",f,other);
        if(!valid(withText.vertices)||withText.batches.size()!=2||withText.batches[0].count!=m.vertices.size()||
            !std::equal(m.vertices.begin(),m.vertices.end(),withText.vertices.begin(),sameVertex))
            return fail("fixed SVG must ignore padding and text layout");
        other.design.svgSize={180,70,false,true,0,0,0};
        const auto untransformed=makeTextMesh("RBSB",f,other);
        if(!valid(untransformed.vertices)||untransformed.batches.size()!=2||untransformed.batches[1].count!=withText.batches[1].count||
           !std::equal(withText.vertices.begin()+withText.batches[1].first,withText.vertices.end(),
                       untransformed.vertices.begin()+untransformed.batches[1].first,sameVertex))
            return fail("SVG transforms must not alter lettering");
        // The text remains centred during the cutout operation; the
        // existing off-centre SVG hole moves independently.
        other.design.svgSize={260,120,false,true,10,5,25};
        for(auto mode:{DesignMode::Board,DesignMode::Button,DesignMode::Cutout,DesignMode::Border}){
            other.design.mode=mode;const auto transformed=makeTextMesh("I",f,other);
            if(!valid(transformed.vertices)||transformed.batches.size()!=(mode==DesignMode::Cutout?1:2)||
               (mode==DesignMode::Cutout&&capCovers(transformed,transformed.batches[0],0,0,true))||
               (mode==DesignMode::Border&&capCovers(transformed,transformed.batches[0],.20f,.10f,true)))
                return fail("transformed SVG design mode");
        }
    }
    auto badTransform=fixed;badTransform.design.svgSize.rotation=MaxSvgRotation+1;
    if(!makeTextMesh("I",f,badTransform).vertices.empty())return fail("invalid SVG rotation");
    badTransform=fixed;badTransform.design.svgSize.width=MaxSvgDimension+1;
    if(!makeTextMesh("I",f,badTransform).vertices.empty())return fail("invalid fixed SVG dimension");
    badTransform=fixed;badTransform.design.svgSize.offsetX=MaxSvgOffset+1;
    if(!makeTextMesh("I",f,badTransform).vertices.empty())return fail("invalid SVG offset");
    qInfo()<<"SVG transform geometry QA passed: absolute dimensions, padding and lettering independence, rotation/translation, transformed holes and four modes at every mesh quality.";
    // Reproduce the owner's two-line design and verify the subtitle is
    // entirely supported by the stretched arrow, not just its centre.
    MeshOptions arrow;arrow.quality=MeshQuality::High;arrow.design.mode=DesignMode::Board;
    arrow.design.useCustomShape=true;arrow.design.bevel=0;arrow.tracking=103;arrow.lineSpacing=84;
    const QString text="RBSB\nRespect Between Solid Brothers";
    arrow.runs={{0,4,f.family(),100,true,false},{5,int(text.size())-5,f.family(),19,true,false}};
    bool found=false;for(int i=0;i<svgArtworkLibrary().size();++i)if(svgArtworkLibrary()[i].name=="Arrowhead Sign"){
        found=loadSvgArtwork(i,arrow.design.customShape,error);break;
    }
    if(!found)return fail("arrow library fixture");
    const auto before=makeTextMesh(text,f,arrow);arrow.design.svgSize={160,150,false};const auto after=makeTextMesh(text,f,arrow);
    if(!valid(before.vertices)||!valid(after.vertices)||before.batches.size()!=2||after.batches.size()!=2||
       before.batches[1].count!=after.batches[1].count)return fail("arrow sizing lettering batches");
    size_t tested=0;
    for(size_t i=0;i<after.batches[1].count;++i){
        const auto &a=before.vertices[before.batches[1].first+i],&b=after.vertices[after.batches[1].first+i];
        if(a.px!=b.px||a.py!=b.py||a.pz!=b.pz||a.nx!=b.nx||a.ny!=b.ny||a.nz!=b.nz)
            return fail("SVG sizing altered lettering");
        if(b.side==0&&b.nz>.99f){
            ++tested;if(!capCovers(after,after.batches[0],b.px,b.py,true))return fail("fitted arrow must support every letter cap vertex");
        }
    }
    if(!tested)return fail("arrow glyph cap fixture");
    arrow.design.svgSize.width=MaxSvgScale+1;
    if(!makeTextMesh(text,f,arrow).vertices.empty())return fail("invalid SVG width");
    qInfo()<<"SVG sizing geometry QA passed: independent axis bounds, retained holes, unchanged text, all four modes and complete RBSB subtitle supported by fitted arrow ("<<tested<<"letter cap vertices).";
    // Lettering transforms are independent of both custom SVG and built-in
    // support dimensions, and operate in the same plane as the SVG.
    MeshOptions letters;letters.design.bevel=0;letters.profile=0;letters.bevelWidth=0;
    letters.design.customShape=arrow.design.customShape;
    letters.design.svgSize={160,150,false,false,0,0,13};
    const QString sample="HI";
    auto closePoint=[](QVector3D actual,QPointF expected){
        return std::abs(actual.x()-expected.x())<.00002&&std::abs(actual.y()-expected.y())<.00002;
    };
    for(auto q:{MeshQuality::Preview,MeshQuality::High,MeshQuality::Ultra}){
        letters.quality=q;letters.design.mode=DesignMode::Text;letters.lettering={};letters.design.customShape=arrow.design.customShape;letters.design.svgSize={160,150,false,false,0,0,13};
        const auto neutral=makeTextMesh(sample,f,letters,true,MotionScope::Character);
        const auto nb=bounds(neutral.vertices);
        letters.lettering={150,75,20,-10,90,false};
        const auto turned=makeTextMesh(sample,f,letters,true,MotionScope::Character);
        const auto tb=bounds(turned.vertices);
        if(!valid(turned.vertices)||!close(tb.right-tb.left,.75f*(nb.top-nb.bottom))||
           !close(tb.top-tb.bottom,1.5f*(nb.right-nb.left))||
           !close((tb.left+tb.right)/2,.4f-.75f*(nb.top+nb.bottom)/2)||!close((tb.top+tb.bottom)/2,-.2f+1.5f*(nb.left+nb.right)/2)||
           turned.cursorCells.size()!=neutral.cursorCells.size()||turned.batches.size()!=neutral.batches.size())
            return fail("lettering rotation, scale, translation or cursor layout");
        const auto matrix=letters.lettering.matrix();
        for(size_t i=0;i<neutral.batches.size();++i){
            const auto &a=neutral.batches[i],&b=turned.batches[i];
            auto mapped=[&](QVector3D v){return matrix.map(QPointF(v.x(),v.y()));};
            if(a.depth!=b.depth||a.motionGroup!=b.motionGroup||!closePoint(b.motionPivot,mapped(a.motionPivot))||
                !closePoint(b.wordPivot,mapped(a.wordPivot))||!closePoint(b.linePivot,mapped(a.linePivot)))
                return fail("lettering motion pivot or extrusion");
        }
        for(bool custom:{false,true})for(auto mode:{DesignMode::Button,DesignMode::Board,DesignMode::Border}){
            letters.design.useCustomShape=custom;letters.design.mode=mode;
            letters.lettering={};const auto original=makeTextMesh(sample,f,letters);
            letters.lettering={125,80,-7,4,13,false};const auto changed=makeTextMesh(sample,f,letters);
            if(!valid(changed.vertices)||original.batches.size()!=2||changed.batches.size()!=2||
               original.batches[0].count!=changed.batches[0].count||changed.batches[1].depth!=original.batches[1].depth||
               !std::equal(original.vertices.begin(),original.vertices.begin()+original.batches[0].count,changed.vertices.begin(),sameVertex))
                return fail("lettering transform changed support geometry");
        }
        letters.design.mode=DesignMode::Cutout;letters.design.useCustomShape=true;
        if(!parseSvgShape("<svg><rect width='200' height='100'/></svg>","rectangle",letters.design.customShape,error))return fail("lettering cutout fixture");
        letters.design.svgSize={300,200,false,true,0,0,0};
        letters.lettering={70,50,35,20,90,false};const auto cut=makeTextMesh("I",f,letters);
        if(!valid(cut.vertices)||cut.batches.size()!=1||!cut.batches[0].support)return fail("lettering cutout mesh");
        for(bool front:{false,true})if(capCovers(cut,cut.batches[0],.7f,.4f,front)||!capCovers(cut,cut.batches[0],0,0,front))
            return fail("lettering cutout hole must move and rotate");
    }
    letters.lettering.width=MaxLetteringScale+1;
    if(!makeTextMesh(sample,f,letters).vertices.empty())return fail("invalid lettering transform");
    qInfo()<<"Lettering geometry QA passed: independent scale/rotation/translation, unchanged panel/frame, depth, transformed animation pivots and cut-out holes at all mesh qualities.";
    qInfo()<<"SVG geometry QA passed: all mesh qualities, aspect, overlap union, through-hole, four modes and bevel.";
    return 0;
}

int svgLibraryTest(){
    const auto &catalog=svgArtworkLibrary();const auto categories=svgArtworkCategories();
    if(catalog.size()!=24||categories.size()!=4)return fail("SVG library catalog count");
    std::set<QString> names,groups;std::set<QByteArray> digests;
    QFont font("DejaVu Sans",12,QFont::Bold);
    MeshOptions o;o.design.useCustomShape=true;o.design.bevel=12;o.design.padding=65;o.design.thickness=18;
    o.profile=2;o.bevelWidth=.015;
    int meshes=0;
    for(int i=0;i<catalog.size();++i){
        const auto &entry=catalog[i];QString error;
        if(!categories.contains(entry.category)||!names.insert(entry.name).second||
           !loadSvgArtwork(i,o.design.customShape,error)||!usableSvgShape(o.design.customShape)||
           !digests.insert(o.design.customShape.digest).second){
            qCritical()<<"Invalid or duplicated library entry"<<entry.name<<error;return 1;
        }
        groups.insert(entry.category);
        for(auto mode:{DesignMode::Button,DesignMode::Board,DesignMode::Cutout,DesignMode::Border}){
            o.design.mode=mode;o.quality=MeshQuality::Preview;
            const auto mesh=makeTextMesh("RBSB",font,o);
            if(!valid(mesh.vertices)||mesh.batches.size()!=(mode==DesignMode::Cutout?1:2)||!mesh.batches.front().support){
                qCritical()<<"SVG library artwork/mode failed"<<entry.name<<int(mode);return 1;
            }
            ++meshes;
        }
        // Open rings must remain genuinely open on both faces. Each
        // library shape is also exercised at the higher export quality.
        o.design.mode=DesignMode::Board;o.quality=MeshQuality::High;
        const auto blank=makeTextMesh("",font,o);
        if(!valid(blank.vertices)||blank.batches.size()!=1||!blank.batches[0].support||
           (entry.category=="Open frames"&&(capCovers(blank,blank.batches[0],0,0,true)||capCovers(blank,blank.batches[0],0,0,false)))){
            qCritical()<<"SVG library blank/export or hole failed"<<entry.name;return 1;
        }
        ++meshes;
    }
    SvgShape bad;QString error;
    if(int(groups.size())!=categories.size()||loadSvgArtwork(-1,bad,error)||loadSvgArtwork(catalog.size(),bad,error))return fail("SVG library categories/index validation");
    qInfo()<<"SVG library QA passed:"<<catalog.size()<<"unique original SVGs,"<<meshes<<"bevelled mesh cases and true open-frame holes.";
    return 0;
}
