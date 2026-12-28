#include "mesh.h"
#include <QApplication>
#include <QMainWindow>
#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QSurfaceFormat>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QPlainTextEdit>
#include <QFontComboBox>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QColorDialog>
#include <QTimer>
#include <QImage>
#include <QStatusBar>
#include <QFileInfo>
#include <QDir>
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <cstddef>

class Viewport final : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core {
    Q_OBJECT
public:
    QString text="RBSB";
    QFont font=QFont("DejaVu Sans",12,QFont::Bold);
    QColor color=QColor("#37b9d1");
    float depth=.22f, rx=15, ry=-25, rz=0, zoom=1;
    bool ready=false, dirty=true;
    QString failure;
    explicit Viewport(QWidget *parent=nullptr):QOpenGLWidget(parent) {
        setMinimumSize(420,300); setFocusPolicy(Qt::StrongFocus);
    }
    ~Viewport() override {
        if(ready && context() && context()->isValid()) {
            makeCurrent(); vao.destroy(); buffer.destroy(); program.removeAllShaders(); doneCurrent();
        }
    }
    void rebuild(){dirty=true;update();}
    void reset(){rx=15;ry=-25;rz=0;zoom=1;emit orientationChanged();update();}
signals:
    void orientationChanged();
protected:
    void initializeGL() override {
        if(!initializeOpenGLFunctions()) {failure="OpenGL 3.3 Core unavailable";return;}
        const char *vs=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in float side;
uniform mat4 mvp;
uniform mat3 normalMatrix;
out vec3 N;
out float S;
void main(){gl_Position=mvp*vec4(position,1);N=normalize(normalMatrix*normal);S=side;}
)";
        const char *fs=R"(#version 330 core
in vec3 N;
in float S;
uniform vec3 base;
out vec4 FragColor;
void main(){
vec3 n=normalize(N);
vec3 l=normalize(vec3(-0.5,0.9,1.8));
float key=max(dot(n,l),0.0);
float fill=max(dot(n,normalize(vec3(1,-0.4,0.8))),0.0);
float spec=pow(max(dot(n,normalize(l+vec3(0,0,1))),0.0),28.0);
vec3 c=base*(0.2+0.65*key+0.25*fill)*(1.0-0.22*S)+vec3(spec*0.25);
FragColor=vec4(c,1);
}
)";
        if(!program.addShaderFromSourceCode(QOpenGLShader::Vertex,vs) ||
           !program.addShaderFromSourceCode(QOpenGLShader::Fragment,fs) || !program.link()){
            failure=program.log();return;
        }
        if(!vao.create() || !buffer.create()){failure="Could not allocate OpenGL buffers";return;}
        ready=true;dirty=true;glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    }
    void paintGL() override {
        if(!ready)return;
        glClearColor(.055f,.073f,.10f,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        const float aspect=float(width())/float(std::max(height(),1));
        QMatrix4x4 projection,model;
        const float half=1.43f/std::max(zoom,.1f);
        projection.ortho(-half*std::max(aspect,1.0f),half*std::max(aspect,1.0f),
                        -half/std::min(aspect,1.0f),half/std::min(aspect,1.0f),-8,8);
        model.rotate(rx,1,0,0);model.rotate(ry,0,1,0);model.rotate(rz,0,0,1);
        QOpenGLVertexArrayObject::Binder binding(&vao); buffer.bind();
        if(dirty) {
            auto vertices=textMesh(text,font,depth);
            count=int(vertices.size());
            buffer.allocate(vertices.data(),int(vertices.size()*sizeof(Vertex)));
            dirty=false;
        }
        program.bind();
        program.setUniformValue("mvp",projection*model);
        program.setUniformValue("normalMatrix",model.normalMatrix());
        program.setUniformValue("base",QVector3D(color.redF(),color.greenF(),color.blueF()));
        program.enableAttributeArray(0);program.setAttributeBuffer(0,GL_FLOAT,offsetof(Vertex,px),3,sizeof(Vertex));
        program.enableAttributeArray(1);program.setAttributeBuffer(1,GL_FLOAT,offsetof(Vertex,nx),3,sizeof(Vertex));
        program.enableAttributeArray(2);program.setAttributeBuffer(2,GL_FLOAT,offsetof(Vertex,side),1,sizeof(Vertex));
        if(count>0)glDrawArrays(GL_TRIANGLES,0,count);
        program.release();buffer.release();
    }
    void mousePressEvent(QMouseEvent *e) override {last=e->position();}
    void mouseMoveEvent(QMouseEvent *e) override {
        if(e->buttons()&Qt::LeftButton) {
            auto delta=e->position()-last;
            rx=std::remainder(rx+float(delta.y())*.5f,360.f);
            ry=std::remainder(ry+float(delta.x())*.5f,360.f);
            emit orientationChanged();update();
        }
        last=e->position();
    }
    void wheelEvent(QWheelEvent *e) override {
        zoom=std::clamp(zoom*std::pow(1.0015f,float(e->angleDelta().y())),.3f,4.f);
        emit orientationChanged();update();e->accept();
    }
private:
    QOpenGLShaderProgram program;
    QOpenGLBuffer buffer{QOpenGLBuffer::VertexBuffer};
    QOpenGLVertexArrayObject vao;
    int count=0;
    QPointF last;
};
class Window final : public QMainWindow {
public:
    Viewport *view;
    Window(){
        setWindowTitle("RBSB 3D Maker • Development 0.1.0");
        resize(1120,720);
        auto *root=new QWidget;auto *layout=new QVBoxLayout(root);
        layout->setContentsMargins(16,16,16,12);layout->setSpacing(12);
        auto *headline=new QLabel("RBSB 3D Maker");headline->setStyleSheet("font-size:22px;font-weight:700;");
        layout->addWidget(headline);
        auto *work=new QHBoxLayout;layout->addLayout(work,1);
        auto *left=new QWidget;left->setFixedWidth(275);auto *panel=new QVBoxLayout(left);
        panel->setContentsMargins(8,8,8,8);panel->setSpacing(12);work->addWidget(left);
        view=new Viewport;work->addWidget(view,1);
        auto *title=new QLabel("Text & geometry");title->setStyleSheet("font-size:15px;font-weight:bold;");panel->addWidget(title);
        auto *edit=new QPlainTextEdit(view->text);edit->setMaximumHeight(96);edit->setPlaceholderText("Enter text");
        panel->addWidget(edit);connect(edit,&QPlainTextEdit::textChanged,this,[=]{view->text=edit->toPlainText().left(4000);view->rebuild();});
        auto *fonts=new QFontComboBox;fonts->setCurrentFont(view->font);panel->addWidget(fonts);
        connect(fonts,&QFontComboBox::currentFontChanged,this,[=](const QFont &f){view->font=f;view->rebuild();});
        auto *form=new QFormLayout;panel->addLayout(form);
        auto slider=[&](QString label,int min,int max,int value){
            auto *s=new QSlider(Qt::Horizontal);s->setRange(min,max);s->setValue(value);form->addRow(label,s);return s;};
        auto *depth=slider("Depth",1,100,22);
        connect(depth,&QSlider::valueChanged,this,[=](int v){view->depth=float(v)/100;view->rebuild();});
        auto *col=new QPushButton("Change text colour");panel->addWidget(col);
        auto swatch=[=]{col->setStyleSheet("background:"+view->color.name()+";color:#101820;padding:8px;");};swatch();
        connect(col,&QPushButton::clicked,this,[=]{auto c=QColorDialog::getColor(view->color,this);if(c.isValid()){view->color=c;swatch();view->update();}});
        auto *heading=new QLabel("View");heading->setStyleSheet("font-size:15px;font-weight:bold;");panel->addWidget(heading);
        auto *transforms=new QFormLayout;panel->addLayout(transforms);
        auto add=[&](QString label,int min,int max,int v){
            auto *s=new QSlider(Qt::Horizontal);s->setRange(min,max);s->setValue(v);transforms->addRow(label,s);return s;};
        auto *x=add("Tilt (X)",-180,180,15),*y=add("Turn (Y)",-180,180,-25),*z=add("Roll (Z)",-180,180,0),*zoom=add("Zoom",30,400,100);
        connect(x,&QSlider::valueChanged,this,[=](int v){view->rx=v;view->update();});
        connect(y,&QSlider::valueChanged,this,[=](int v){view->ry=v;view->update();});
        connect(z,&QSlider::valueChanged,this,[=](int v){view->rz=v;view->update();});
        connect(zoom,&QSlider::valueChanged,this,[=](int v){view->zoom=v/100.f;view->update();});
        connect(view,&Viewport::orientationChanged,this,[=]{
            for(auto *s:{x,y,z,zoom})s->blockSignals(true);
            x->setValue(qRound(view->rx));y->setValue(qRound(view->ry));z->setValue(qRound(view->rz));zoom->setValue(qRound(view->zoom*100));
            for(auto *s:{x,y,z,zoom})s->blockSignals(false);
        });
        auto *reset=new QPushButton("Reset view");panel->addWidget(reset);connect(reset,&QPushButton::clicked,view,&Viewport::reset);
        panel->addStretch();
        auto *hint=new QLabel("Drag to rotate • Scroll to zoom");hint->setWordWrap(true);panel->addWidget(hint);
        setCentralWidget(root);statusBar()->showMessage("Development preview • OpenGL 3.3");
        QTimer::singleShot(600,this,[=]{if(!view->ready)statusBar()->showMessage("Graphics initialization failed: "+view->failure);});
    }
};
static int geometryTest(){
    QFont f("DejaVu Sans",12,QFont::Bold);
    auto fail=[](const char*s){qCritical()<<s;return 1;};
    if(!textMesh(" ",f,.2f).empty())return fail("Blank text");
    if(!textMesh("A",f,0).empty())return fail("Invalid depth");
    for(const auto &s:{"RBSB","O","B8","First\nSecond","i","@","A & Z"}){
        auto m=textMesh(QString::fromUtf8(s),f,.4f);
        if(m.empty()||m.size()%3)return fail("Invalid triangle count");
        bool front=false,back=false,side=false;
        for(auto v:m){
            for(float n:{v.px,v.py,v.pz,v.nx,v.ny,v.nz})if(!std::isfinite(n))return fail("Non-finite vertex");
            if(std::abs(std::abs(v.pz)-.2f)>1e-5f)return fail("Wrong depth");
            if(v.side==1)side=true;else if(v.nz>0)front=true;else back=true;
        }
        if(!front||!back||!side)return fail("Missing surface");
    }
    auto o=textMesh("O",f,.2f);
    for(size_t i=0;i+2<o.size();i+=3){
        auto a=o[i],b=o[i+1],c=o[i+2];
        if(a.side || a.nz<0)continue;
        auto cross=[](Vertex u,Vertex v){return u.px*v.py-u.py*v.px;};
        float x=cross(a,b),y=cross(b,c),z=cross(c,a);
        if((x>1e-6&&y>1e-6&&z>1e-6)||(x<-1e-6&&y<-1e-6&&z<-1e-6))return fail("O hole filled");
    }
    qInfo()<<"Geometry tests passed: blank, invalid depth, glyphs, depth, surfaces and hole preservation";
    return 0;
}
int main(int argc,char **argv){
    QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);format.setSamples(4);QSurfaceFormat::setDefaultFormat(format);
    QApplication app(argc,argv);
    if(app.arguments().contains("--geometry-test"))return geometryTest();
    Window w;w.show();
    const auto args=app.arguments();
    if(args.contains("--smoke")){
        const auto idx=args.indexOf("--smoke");
        QTimer::singleShot(1200,&app,[&]{
            auto *v=w.view;
            if(!v->ready){qCritical()<<v->failure;app.exit(1);return;}
            auto im=v->grabFramebuffer();
            int visible=0;
            for(int y=0;y<im.height();y+=3)for(int x=0;x<im.width();x+=3){
                auto p=im.pixelColor(x,y);if(p.green()>p.red()+20&&p.blue()>p.red()+20)++visible;
            }
            if(im.isNull()||visible<50){qCritical()<<"No rendered geometry";app.exit(2);return;}
            if(idx+1<args.size()&&!w.grab().save(args.at(idx+1))){app.exit(3);return;}
            qInfo()<<"OpenGL preview smoke passed; visible samples:"<<visible;app.exit(0);
        });
    }
    return app.exec();
}
#include "main.moc"
