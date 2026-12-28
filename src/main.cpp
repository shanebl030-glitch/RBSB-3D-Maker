#include "mesh.h"
#include "xara_import.h"
#include "tests.h"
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
#include <QTextEdit>
#include <QTextBlock>
#include <QTextFragment>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QScrollArea>
#include <QComboBox>
#include <QCheckBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QSignalBlocker>
#include <QToolBar>
#include <functional>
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
    QColor color=QColor("#37b9d1"), flank=QColor("#278399"), background=QColor("#0e131a");
    MeshOptions geometry;
    float rx=15, ry=-25, rz=0, zoom=1;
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
    void geometryChanged(float effective,int vertices);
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
uniform vec3 flank;
out vec4 FragColor;
void main(){
vec3 n=normalize(N);
vec3 l=normalize(vec3(-0.5,0.9,1.8));
float key=max(dot(n,l),0.0);
float fill=max(dot(n,normalize(vec3(1,-0.4,0.8))),0.0);
float spec=pow(max(dot(n,normalize(l+vec3(0,0,1))),0.0),28.0);
vec3 c=mix(base,flank,S)*(0.22+0.65*key+0.25*fill)+vec3(spec*0.25);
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
        glClearColor(background.redF(),background.greenF(),background.blueF(),1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        const float aspect=float(width())/float(std::max(height(),1));
        QMatrix4x4 projection,model;
        const float half=1.43f/std::max(zoom,.1f);
        projection.ortho(-half*std::max(aspect,1.0f),half*std::max(aspect,1.0f),
                        -half/std::min(aspect,1.0f),half/std::min(aspect,1.0f),-8,8);
        model.rotate(rx,1,0,0);model.rotate(ry,0,1,0);model.rotate(rz,0,0,1);
        QOpenGLVertexArrayObject::Binder binding(&vao); buffer.bind();
        if(dirty) {
            auto mesh=makeTextMesh(text,font,geometry);
            count=int(mesh.vertices.size());
            buffer.allocate(mesh.vertices.data(),int(mesh.vertices.size()*sizeof(Vertex)));
            dirty=false;
            emit geometryChanged(mesh.effectiveBevel,count);
        }
        program.bind();
        program.setUniformValue("mvp",projection*model);
        program.setUniformValue("normalMatrix",model.normalMatrix());
        program.setUniformValue("base",QVector3D(color.redF(),color.greenF(),color.blueF()));
        program.setUniformValue("flank",QVector3D(flank.redF(),flank.greenF(),flank.blueF()));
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
namespace {
constexpr int FAMILY=QTextFormat::UserProperty+1,SIZE=FAMILY+1;
QTextCharFormat charFormat(const TextStyleRun &style){
    QTextCharFormat fmt;
    fmt.setProperty(FAMILY,style.family);fmt.setProperty(SIZE,style.sizePercent);
    fmt.setFontFamilies({style.family});fmt.setFontPointSize(std::clamp(style.sizePercent*0.12,8.0,24.0));
    fmt.setFontWeight(style.bold?QFont::Bold:QFont::Normal);fmt.setFontItalic(style.italic);
    return fmt;
}
}
class Window final : public QMainWindow {
public:
    Viewport *view;
    Window(){
        setWindowTitle("RBSB 3D Maker • Development 0.2.0");
        resize(1240,800);
        auto *root=new QWidget;auto *layout=new QVBoxLayout(root);
        layout->setContentsMargins(16,14,16,12);layout->setSpacing(10);
        auto *head=new QHBoxLayout;layout->addLayout(head);
        auto *headline=new QLabel("RBSB 3D Maker");headline->setStyleSheet("font-size:22px;font-weight:700;");
        head->addWidget(headline);head->addStretch();
        auto *open=new QPushButton("Open Xara project…");head->addWidget(open);
        connect(open,&QPushButton::clicked,this,[this]{
            const auto path=QFileDialog::getOpenFileName(this,"Open Xara project",{},"Xara 3D Maker (*.x3d)");
            if(!path.isEmpty())loadProject(path,true);
        });
        auto *work=new QHBoxLayout;layout->addLayout(work,1);
        auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFixedWidth(320);
        scroll->setFrameShape(QFrame::NoFrame);work->addWidget(scroll);
        auto *left=new QWidget;scroll->setWidget(left);auto *panel=new QVBoxLayout(left);
        panel->setContentsMargins(8,8,10,8);panel->setSpacing(10);
        view=new Viewport;work->addWidget(view,1);
        auto section=[&](const QString &name){auto *label=new QLabel(name);label->setStyleSheet("font-size:15px;font-weight:bold;");panel->addWidget(label);};
        section("Typography");
        edit=new QTextEdit;edit->setAcceptRichText(false);edit->setPlaceholderText("Enter text");edit->setMinimumHeight(92);edit->setMaximumHeight(110);panel->addWidget(edit);
        fonts=new QFontComboBox;fonts->setCurrentFont(view->font);panel->addWidget(fonts);
        auto *styles=new QHBoxLayout;panel->addLayout(styles);
        bold=new QCheckBox("Bold");bold->setChecked(true);italic=new QCheckBox("Italic");styles->addWidget(bold);styles->addWidget(italic);styles->addStretch();
        auto *textForm=new QFormLayout;panel->addLayout(textForm);
        auto slider=[&](QFormLayout *form,const QString &label,int min,int max,int value){
            auto *s=new QSlider(Qt::Horizontal);s->setRange(min,max);s->setValue(value);
            auto *readout=new QLabel(QString::number(value));readout->setMinimumWidth(32);readout->setAlignment(Qt::AlignRight);
            auto *row=new QHBoxLayout;row->addWidget(s,1);row->addWidget(readout);form->addRow(label,row);
            connect(s,&QSlider::valueChanged,readout,[=](int n){readout->setText(QString::number(n));});return s;
        };
        size=slider(textForm,"Size (%)",10,300,100);
        track=slider(textForm,"Tracking (%)",50,200,100);
        spacing=slider(textForm,"Line gap (%)",50,250,100);
        align=new QComboBox;align->addItems({"Left","Center","Right"});align->setCurrentIndex(1);textForm->addRow("Alignment",align);
        auto *tip=new QLabel("Select text to style individual characters, or leave unselected to style all text.");tip->setWordWrap(true);panel->addWidget(tip);
        auto initial=TextStyleRun{};initial.family=view->font.family();initial.bold=true;
        edit->textCursor().insertText(view->text,charFormat(initial));syncText();
        connect(edit,&QTextEdit::textChanged,this,[this]{syncText();});
        connect(edit,&QTextEdit::cursorPositionChanged,this,[this]{refreshStyleControls();});
        connect(fonts,&QFontComboBox::currentFontChanged,this,[this](const QFont &f){QTextCharFormat fmt;fmt.setProperty(FAMILY,f.family());fmt.setFontFamilies({f.family()});applyFormat(fmt);});
        connect(bold,&QCheckBox::toggled,this,[this](bool b){QTextCharFormat fmt;fmt.setFontWeight(b?QFont::Bold:QFont::Normal);applyFormat(fmt);});
        connect(italic,&QCheckBox::toggled,this,[this](bool b){QTextCharFormat fmt;fmt.setFontItalic(b);applyFormat(fmt);});
        connect(size,&QSlider::valueChanged,this,[this](int v){QTextCharFormat fmt;fmt.setProperty(SIZE,v);fmt.setFontPointSize(std::clamp(v*.12,8.0,24.0));applyFormat(fmt);});
        connect(track,&QSlider::valueChanged,this,[this](int v){view->geometry.tracking=v;view->rebuild();});
        connect(spacing,&QSlider::valueChanged,this,[this](int v){view->geometry.lineSpacing=v;view->rebuild();});
        connect(align,&QComboBox::currentIndexChanged,this,[this](int v){view->geometry.align=TextAlign(v);view->rebuild();});
        section("Geometry");
        auto *geo=new QFormLayout;panel->addLayout(geo);
        depth=slider(geo,"Depth",1,100,22);
        profiles=new QComboBox;profiles->addItems(bevelProfiles());profiles->setCurrentIndex(2);geo->addRow("Bevel profile",profiles);
        bevel=slider(geo,"Bevel width",0,150,35);
        view->geometry.profile=2;view->geometry.bevelWidth=.035f;
        effective=new QLabel;effective->setWordWrap(true);panel->addWidget(effective);
        connect(depth,&QSlider::valueChanged,this,[this](int v){view->geometry.depth=v/100.f;view->rebuild();});
        connect(profiles,&QComboBox::currentIndexChanged,this,[this](int v){view->geometry.profile=v;view->rebuild();});
        connect(bevel,&QSlider::valueChanged,this,[this](int v){view->geometry.bevelWidth=v/1000.f;view->rebuild();});
        connect(view,&Viewport::geometryChanged,this,[this](float width,int vertices){
            if(!vertices){effective->setText("No outline to display");return;}
            const bool limited=view->geometry.profile&&view->geometry.bevelWidth>width+.0001f;
            effective->setText(QString("Actual bevel: %1%2").arg(width,0,'f',4).arg(limited?" (limited to protect contours)":""));
            statusBar()->showMessage(QString("%1 triangles • OpenGL 3.3").arg(vertices/3));
        });
        section("Surface colours");
        faceButton=new QPushButton;sideButton=new QPushButton;bgButton=new QPushButton;for(auto *b:{faceButton,sideButton,bgButton})panel->addWidget(b);
        auto connectColour=[this](QPushButton *b,QColor *c){connect(b,&QPushButton::clicked,this,[this,c]{auto selected=QColorDialog::getColor(*c,this);if(selected.isValid()){*c=selected;updateSwatches();view->update();}});};
        connectColour(faceButton,&view->color);connectColour(sideButton,&view->flank);connectColour(bgButton,&view->background);updateSwatches();
        section("View");
        auto *transforms=new QFormLayout;panel->addLayout(transforms);
        x=slider(transforms,"Tilt (X)",-180,180,15);y=slider(transforms,"Turn (Y)",-180,180,-25);z=slider(transforms,"Roll (Z)",-180,180,0);zoom=slider(transforms,"Zoom",30,400,100);
        connect(x,&QSlider::valueChanged,this,[this](int v){view->rx=v;view->update();});
        connect(y,&QSlider::valueChanged,this,[this](int v){view->ry=v;view->update();});
        connect(z,&QSlider::valueChanged,this,[this](int v){view->rz=v;view->update();});
        connect(zoom,&QSlider::valueChanged,this,[this](int v){view->zoom=v/100.f;view->update();});
        connect(view,&Viewport::orientationChanged,this,[this]{refreshAngles();});
        auto *reset=new QPushButton("Reset view");panel->addWidget(reset);connect(reset,&QPushButton::clicked,view,&Viewport::reset);
        panel->addStretch();auto *hint=new QLabel("Drag to rotate • Scroll to zoom");hint->setWordWrap(true);panel->addWidget(hint);
        setCentralWidget(root);statusBar()->showMessage("Development preview • OpenGL 3.3");
        QTimer::singleShot(600,this,[this]{if(!view->ready)statusBar()->showMessage("Graphics initialization failed: "+view->failure);});
    }
    bool loadProject(const QString &path,bool interactive){
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)){
            if(interactive)QMessageBox::warning(this,"Open failed",file.errorString());
            return false;
        }
        auto project=importXara3D(file);
        if(!project.ok){
            qWarning()<<project.error;
            if(interactive)QMessageBox::warning(this,"Unable to open Xara project",project.error);
            return false;
        }
        edit->blockSignals(true);edit->clear();
        auto cursor=edit->textCursor();
        for(const auto &r:project.geometry.runs)cursor.insertText(project.text.mid(r.start,r.length),charFormat(r));
        edit->setTextCursor(cursor);edit->blockSignals(false);
        view->font=project.font;view->geometry=project.geometry;
        depth->setValue(qRound(project.geometry.depth*100));profiles->setCurrentIndex(project.geometry.profile);bevel->setValue(qRound(project.geometry.bevelWidth*1000));
        spacing->setValue(qRound(project.geometry.lineSpacing));track->setValue(qRound(project.geometry.tracking));align->setCurrentIndex(int(project.geometry.align));
        view->rx=project.rx;view->ry=project.ry;view->rz=project.rz;view->zoom=1;
        view->color=project.face;view->flank=project.side;view->background=project.background;
        refreshAngles();updateSwatches();refreshStyleControls();syncText();
        setWindowTitle("RBSB 3D Maker • Imported "+QFileInfo(path).fileName());
        if(interactive&&!project.warnings.isEmpty())QMessageBox::information(this,"Xara import — development preview",
             "The text and supported settings are editable. These properties are approximate or unavailable:\n\n"+project.warnings.join("\n"));
        return true;
    }
private:
    QTextEdit *edit;QFontComboBox *fonts;QCheckBox *bold,*italic;
    QSlider *size,*track,*spacing,*depth,*bevel,*x,*y,*z,*zoom;
    QComboBox *align,*profiles;QLabel *effective;
    QPushButton *faceButton,*sideButton,*bgButton;
    bool styleSync=false;
    void applyFormat(const QTextCharFormat &fmt){
        if(styleSync)return;
        const auto prev=edit->textCursor();auto cursor=prev;
        if(!cursor.hasSelection())cursor.select(QTextCursor::Document);
        cursor.mergeCharFormat(fmt);edit->setTextCursor(prev);syncText();
    }
    void refreshStyleControls(){
        if(styleSync)return;
        styleSync=true;
        auto fmt=edit->currentCharFormat();
        const auto family=fmt.property(FAMILY).toString();
        if(!family.isEmpty())fonts->setCurrentFont(QFont(family));
        bold->setChecked(fmt.fontWeight()>=QFont::Bold);italic->setChecked(fmt.fontItalic());
        size->setValue(fmt.hasProperty(SIZE)?fmt.property(SIZE).toInt():100);
        styleSync=false;
    }
    void syncText(){
        view->text=edit->toPlainText();view->geometry.runs.clear();
        for(auto block=edit->document()->begin();block.isValid();block=block.next()){
            for(auto it=block.begin();!it.atEnd();++it){
                const auto frag=it.fragment();if(!frag.isValid())continue;
                auto fmt=frag.charFormat();TextStyleRun r;
                r.start=frag.position();r.length=frag.length();r.family=fmt.property(FAMILY).toString();
                r.sizePercent=fmt.hasProperty(SIZE)?fmt.property(SIZE).toInt():100;
                r.bold=fmt.fontWeight()>=QFont::Bold;r.italic=fmt.fontItalic();view->geometry.runs.push_back(r);
            }
        }
        view->rebuild();
    }
    void refreshAngles(){
        // Signal values are connected to readouts too; view is updated from the exact imported angles afterward.
        const float rx=view->rx,ry=view->ry,rz=view->rz;
        x->setValue(qRound(rx));y->setValue(qRound(ry));z->setValue(qRound(rz));zoom->setValue(qRound(view->zoom*100));
        view->rx=rx;view->ry=ry;view->rz=rz;
    }
    void updateSwatches(){
        auto set=[](QPushButton *b,QString label,QColor c){b->setText(label+"  "+c.name().toUpper());
            b->setStyleSheet("background:"+c.name()+";color:"+(c.lightness()>130?QString("#101820"):QString("#ffffff"))+";padding:6px;");};
        set(faceButton,"Face",view->color);set(sideButton,"Sides",view->flank);set(bgButton,"Background",view->background);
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
    if(app.arguments().contains("--bevel-test"))return bevelTest();
    if(app.arguments().contains("--typography-test"))return typographyTest();
    if(app.arguments().contains("--import-test"))return importTest();
    Window w;
    const auto args=app.arguments();
    if(args.contains("--open-xara")){const int i=args.indexOf("--open-xara");if(i+1>=args.size()||!w.loadProject(args.at(i+1),false))return 4;}
    w.show();
    if(args.contains("--smoke")){
        const auto idx=args.indexOf("--smoke");
        QTimer::singleShot(1200,&app,[&]{
            auto *v=w.view;
            if(!v->ready){qCritical()<<v->failure;app.exit(1);return;}
            auto im=v->grabFramebuffer();
            int visible=0;
            for(int y=0;y<im.height();y+=3)for(int x=0;x<im.width();x+=3){
                auto p=im.pixelColor(x,y);auto bg=v->background;
                if(std::abs(p.red()-bg.red())+std::abs(p.green()-bg.green())+std::abs(p.blue()-bg.blue())>55)++visible;
            }
            if(im.isNull()||visible<50){qCritical()<<"No rendered geometry";app.exit(2);return;}
            if(idx+1<args.size()&&!w.grab().save(args.at(idx+1))){app.exit(3);return;}
            qInfo()<<"OpenGL preview smoke passed; visible samples:"<<visible;app.exit(0);
        });
    }
    return app.exec();
}
#include "main.moc"
