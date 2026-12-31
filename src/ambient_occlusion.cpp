#include "ambient_occlusion.h"
#include "camera.h"
#include "mesh.h"
#include <QDebug>
#include <QVector2D>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {
const char *geometryVS=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
uniform mat4 mvp;
uniform mat3 normalMatrix;
out vec3 viewNormal;
void main(){gl_Position=mvp*vec4(position,1.0);viewNormal=normalMatrix*normal;}
)";
const char *geometryFS=R"(#version 330 core
in vec3 viewNormal;
out vec4 data;
void main(){data=vec4(normalize(viewNormal),gl_FragCoord.z);}
)";
const char *screenVS=R"(#version 330 core
void main(){gl_Position=vec4(gl_VertexID==1?3.0:-1.0,gl_VertexID==2?3.0:-1.0,0,1);}
)";
const char *estimateFS=R"(#version 330 core
uniform sampler2D geometryData;
uniform float worldPixel;
uniform float depthSpan;
uniform float radius;
out float occlusion;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy),size=textureSize(geometryData,0);
    vec4 center=texelFetch(geometryData,p,0);
    if(center.a>=1.0){occlusion=0.0;return;}
    vec3 n=normalize(center.xyz);
    float pixelRadius=radius/worldPixel;
    float bias=max(worldPixel*1.25,radius*.012);
    float sum=0.0;
    // Deterministic interleaving avoids concentric banding. Bilateral filtering
    // removes the small sampling pattern without smearing over depth edges.
    float phase=float((p.x&3)+4*(p.y&3))*.3926990817;
    const int taps=32;
    for(int i=0;i<taps;++i){
        float r=mix(.06,1.0,(float(i)+.5)/float(taps));
        float a=float(i)*2.39996323+phase;
        ivec2 offset=ivec2(round(vec2(cos(a),sin(a))*r*pixelRadius));
        if(all(equal(offset,ivec2(0))))continue;
        ivec2 q=p+offset;
        if(any(lessThan(q,ivec2(0)))||any(greaterThanEqual(q,size)))continue;
        vec4 sampleData=texelFetch(geometryData,q,0);
        if(sampleData.a>=1.0)continue;
        vec3 delta=vec3(vec2(offset)*worldPixel,(center.a-sampleData.a)*depthSpan);
        float d=length(delta);
        if(d<=bias||d>=radius)continue;
        float facing=max(0.0,(dot(n,delta)-bias)/d);
        float falloff=1.0-smoothstep(radius*.16,radius,d);
        sum+=facing*falloff;
    }
    // Bounded contact-darkening estimate, not a direct-light shadow.
    occlusion=clamp(sum*(4.0/float(taps)),0.0,.9);
}
)";
const char *blurFS=R"(#version 330 core
uniform sampler2D geometryData;
uniform sampler2D rawAO;
uniform float worldPixel;
uniform float depthSpan;
uniform float radius;
out float occlusion;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy),size=textureSize(geometryData,0);
    vec4 center=texelFetch(geometryData,p,0);
    if(center.a>=1.0){occlusion=0.0;return;}
    vec3 n=normalize(center.xyz);
    float threshold=max(worldPixel*3.0,radius*.075);
    float total=0.0,weight=0.0;
    for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){
        ivec2 q=p+ivec2(x,y);
        if(any(lessThan(q,ivec2(0)))||any(greaterThanEqual(q,size)))continue;
        vec4 other=texelFetch(geometryData,q,0);
        if(other.a>=1.0)continue;
        float dz=abs(other.a-center.a)*depthSpan;
        float w=exp(-float(x*x+y*y)*.28)*
            (1.0-smoothstep(threshold*.33,threshold,dz))*
            pow(max(0.0,dot(n,normalize(other.xyz))),6.0);
        total+=w*texelFetch(rawAO,q,0).r;weight+=w;
    }
    occlusion=total/max(weight,.00001);
}
)";
}
const char *AmbientOcclusionRenderer::materialGLSL(){
    return R"(
uniform bool aoEnabled;
uniform sampler2D aoGeometry;
uniform sampler2D aoField;
uniform mat4 aoClipMatrix;
uniform float aoWorldPixel;
uniform float aoDepthSpan;
uniform float aoStrength;
float contactOcclusion(vec3 localPosition){
    if(!aoEnabled)return 0.0;
    vec3 uv=(aoClipMatrix*vec4(localPosition,1.0)).xyz*.5+.5;
    if(any(lessThan(uv,vec3(0)))||any(greaterThan(uv,vec3(1))))return 0.0;
    ivec2 size=textureSize(aoField,0);
    vec2 pos=uv.xy*vec2(size)-.5;
    ivec2 low=ivec2(floor(pos));vec2 f=fract(pos);
    float sum=0.0,weight=0.0;
    // Depth-aware bilinear reconstruction keeps coarse AO out of silhouettes
    // and behind-surface fragments even in native 8K supersampled exports.
    for(int y=0;y<2;++y)for(int x=0;x<2;++x){
        ivec2 q=low+ivec2(x,y);
        if(any(lessThan(q,ivec2(0)))||any(greaterThanEqual(q,size)))continue;
        float z=texelFetch(aoGeometry,q,0).a;
        if(z>=1.0)continue;
        float dz=abs(z-uv.z)*aoDepthSpan;
        float w=(x==0?1.0-f.x:f.x)*(y==0?1.0-f.y:f.y)*
            (1.0-smoothstep(aoWorldPixel*1.5,aoWorldPixel*5.0,dz));
        sum+=w*texelFetch(aoField,q,0).r;weight+=w;
    }
    return weight>.0001?clamp(sum/weight,0.0,.9)*aoStrength:0.0;
}
)";
}
bool AmbientOcclusionRenderer::initialize(QString &error){
    if(!initializeOpenGLFunctions()){error="Ambient occlusion requires OpenGL 3.3.";return false;}
    initialized=true;
    auto link=[&](QOpenGLShaderProgram &p,const char *vs,const char *fs){
        if(p.addShaderFromSourceCode(QOpenGLShader::Vertex,vs)&&p.addShaderFromSourceCode(QOpenGLShader::Fragment,fs)&&p.link())return true;
        error=p.log();return false;
    };
    available=link(geometryProgram,geometryVS,geometryFS)&&link(estimateProgram,screenVS,estimateFS)&&
        link(blurProgram,screenVS,blurFS)&&vao.create();
    if(!available&&error.isEmpty())error="Unable to create ambient occlusion vertex array.";
    return available;
}
void AmbientOcclusionRenderer::destroy(){
    if(!initialized)return;
    glDeleteFramebuffers(3,fbo);glDeleteTextures(3,textures);glDeleteRenderbuffers(1,&depthBuffer);
    vao.destroy();geometryProgram.removeAllShaders();estimateProgram.removeAllShaders();blurProgram.removeAllShaders();
    ready=false;available=false;mapSize={};
}
bool AmbientOcclusionRenderer::allocate(QSize size){
    if(size==mapSize)return true;
    if(!fbo[0]){glGenFramebuffers(3,fbo);glGenTextures(3,textures);glGenRenderbuffers(1,&depthBuffer);}
    mapSize={};
    glActiveTexture(GL_TEXTURE5);
    for(int i=0;i<3;++i){
        glBindTexture(GL_TEXTURE_2D,textures[i]);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,i==0?GL_RGBA32F:GL_R16F,size.width(),size.height(),0,i==0?GL_RGBA:GL_RED,GL_FLOAT,nullptr);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,textures[i],0);
        if(i==0){
            glBindRenderbuffer(GL_RENDERBUFFER,depthBuffer);
            glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,size.width(),size.height());
            glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depthBuffer);
            glBindRenderbuffer(GL_RENDERBUFFER,0);
        }
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return false;
    }
    mapSize=size;return true;
}
bool AmbientOcclusionRenderer::prepare(QOpenGLBuffer &buffer,int count,QVector3D lo,QVector3D hi,
    QVector3D pose,quint64 meshVersion,const AmbientOcclusionSettings &settings,int maxSide,const QVector<MotionDraw> &draws){
    if(!settings.enabled||settings.strength==0||count==0){ready=false;return true;}
    if(!available)return false;
    if(ready&&cachedMesh==meshVersion&&cachedPose==pose&&cachedRadius==settings.radius&&cachedSide==maxSide)return true;
    ready=false;
    GLint draw=0,read=0,vp[4],maxTexture=0,maxRenderbuffer=0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    glGetIntegerv(GL_VIEWPORT,vp);glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTexture);glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE,&maxRenderbuffer);
    const int limit=std::min({maxSide,int(maxTexture),int(maxRenderbuffer)});
    if(limit<128)return false;
    const auto model=makeCameraFrame(lo,hi,pose,pose,QSize(1,1),1).model;
    QVector3D minP(1e20f,1e20f,1e20f),maxP(-1e20f,-1e20f,-1e20f);
    for(int i=0;i<8;++i){
        const auto p=model.map(QVector3D(i&1?lo.x():hi.x(),i&2?lo.y():hi.y(),i&4?lo.z():hi.z()));
        minP.setX(std::min(minP.x(),p.x()));minP.setY(std::min(minP.y(),p.y()));minP.setZ(std::min(minP.z(),p.z()));
        maxP.setX(std::max(maxP.x(),p.x()));maxP.setY(std::max(maxP.y(),p.y()));maxP.setZ(std::max(maxP.z(),p.z()));
    }
    const float w=std::max(.001f,maxP.x()-minP.x()),h=std::max(.001f,maxP.y()-minP.y()),maxExtent=std::max(w,h);
    const QSize size(std::clamp(qRound(limit*w/maxExtent),96,limit),std::clamp(qRound(limit*h/maxExtent),96,limit));
    const auto frame=makeCameraFrame(lo,hi,pose,pose,size,1);
    clipMatrix=frame.projection*frame.model;worldPixel=1.f/frame.pixelsPerUnit;
    depthSpan=std::abs(2.f/frame.projection(2,2));
    const float radius=std::max(worldPixel*2.f,(hi.y()-lo.y())*settings.radius/100.f);
    auto restore=[&](){
        glActiveTexture(GL_TEXTURE6);glBindTexture(GL_TEXTURE_2D,0);
        glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,0);glActiveTexture(GL_TEXTURE0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);glBindFramebuffer(GL_READ_FRAMEBUFFER,read);
        glViewport(vp[0],vp[1],vp[2],vp[3]);
    };
    if(!allocate(size)){restore();return false;}
    glViewport(0,0,size.width(),size.height());glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);glClearDepth(1.0);
    glEnable(GL_DEPTH_TEST);glBindFramebuffer(GL_FRAMEBUFFER,fbo[0]);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    QOpenGLVertexArrayObject::Binder binding(&vao);
    if(!buffer.bind()||!geometryProgram.bind()){restore();return false;}
    geometryProgram.setUniformValue("mvp",clipMatrix);geometryProgram.setUniformValue("normalMatrix",frame.model.normalMatrix());
    geometryProgram.enableAttributeArray(0);geometryProgram.setAttributeBuffer(0,GL_FLOAT,offsetof(Vertex,px),3,sizeof(Vertex));
    geometryProgram.enableAttributeArray(1);geometryProgram.setAttributeBuffer(1,GL_FLOAT,offsetof(Vertex,nx),3,sizeof(Vertex));
    if(draws.isEmpty())glDrawArrays(GL_TRIANGLES,0,count);
    else for(const auto &d:draws)if(d.visible){
        geometryProgram.setUniformValue("mvp",clipMatrix*d.transform);
        geometryProgram.setUniformValue("normalMatrix",(frame.model*d.transform).normalMatrix());
        glDrawArrays(GL_TRIANGLES,d.first,d.count);
    }
    geometryProgram.disableAttributeArray(0);geometryProgram.disableAttributeArray(1);
    geometryProgram.release();buffer.release();
    glDisable(GL_DEPTH_TEST);
    glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,textures[0]);
    glBindFramebuffer(GL_FRAMEBUFFER,fbo[1]);
    estimateProgram.bind();estimateProgram.setUniformValue("geometryData",5);
    estimateProgram.setUniformValue("worldPixel",worldPixel);estimateProgram.setUniformValue("depthSpan",depthSpan);estimateProgram.setUniformValue("radius",radius);
    glDrawArrays(GL_TRIANGLES,0,3);estimateProgram.release();
    glBindFramebuffer(GL_FRAMEBUFFER,fbo[2]);glActiveTexture(GL_TEXTURE6);glBindTexture(GL_TEXTURE_2D,textures[1]);
    blurProgram.bind();blurProgram.setUniformValue("geometryData",5);blurProgram.setUniformValue("rawAO",6);
    blurProgram.setUniformValue("worldPixel",worldPixel);blurProgram.setUniformValue("depthSpan",depthSpan);blurProgram.setUniformValue("radius",radius);
    glDrawArrays(GL_TRIANGLES,0,3);blurProgram.release();
    restore();cachedMesh=meshVersion;cachedPose=pose;cachedRadius=settings.radius;cachedSide=maxSide;ready=true;return true;
}
void AmbientOcclusionRenderer::bind(QOpenGLShaderProgram &p,const AmbientOcclusionSettings &settings){
    const bool active=ready&&settings.enabled&&settings.strength>0;
    p.setUniformValue("aoEnabled",active);
    p.setUniformValue("aoGeometry",5);p.setUniformValue("aoField",6);
    if(!initialized)return;
    glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,active?textures[0]:0);
    glActiveTexture(GL_TEXTURE6);glBindTexture(GL_TEXTURE_2D,active?textures[2]:0);
    glActiveTexture(GL_TEXTURE0);
    if(active){
        p.setUniformValue("aoClipMatrix",clipMatrix);p.setUniformValue("aoDepthSpan",depthSpan);
        p.setUniformValue("aoWorldPixel",worldPixel);p.setUniformValue("aoStrength",settings.strength/100.f);
    }
}
void AmbientOcclusionRenderer::unbind(){
    if(!initialized)return;
    glActiveTexture(GL_TEXTURE6);glBindTexture(GL_TEXTURE_2D,0);
    glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,0);glActiveTexture(GL_TEXTURE0);
}
