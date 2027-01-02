#include "app_info.h"
#include "production.h"
#include "production_editor.h"
#include "mesh.h"
#include "svg_library.h"
#include "tests.h"
#include "colour_inspector.h"
#include "image_export.h"
#include "camera.h"
#include "ambient_occlusion.h"
#include "style_presets.h"
#include "project_io.h"
#include "animation_panel.h"
#include "animation_export.h"
#include "model_export.h"
#include "help_center.h"
#include "lessons.h"
#include "practice.h"
#include "lesson_guide.h"
#include "learning_centre.h"
#include "recovery_store.h"
#include "single_instance.h"
#include "production_recovery.h"
#include "production_recovery_checks.h"
#include "recovery_dialog.h"
#include "graphics_preferences.h"
#include "graphics_benchmark.h"
#include <QTemporaryDir>
#include <QTime>
#include <QElapsedTimer>
#include <QClipboard>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QIcon>
#include <QMainWindow>
#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLFramebufferObject>
#include <QOpenGLContext>
#include <QSurfaceFormat>
#include <QMatrix4x4>
#include <QVector4D>
#include <QVector2D>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QEvent>
#include <QWheelEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QTextEdit>
#include <QTextBlock>
#include <QTextFragment>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QScrollArea>
#include <QComboBox>
#include <QCheckBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QInputDialog>
#include <QProcess>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QColorDialog>
#include <QProgressDialog>
#include <QMessageBox>
#include <QFile>
#include <QBuffer>
#include <QSignalBlocker>
#include <QToolBar>
#include <QDockWidget>
#include <QToolBox>
#include <QTextBrowser>
#include <QToolButton>
#include <QButtonGroup>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QTabWidget>
#include <QPixmap>
#include <QPolygonF>
#include <QLineF>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QStyleFactory>
#include <QStyle>
#include <QPalette>
#include <QPainter>
#include <QKeySequence>
#include <QSizePolicy>
#include <functional>
#include <QFontComboBox>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <unistd.h>
#include <QTimer>
#include <QEventLoop>
#include <QImage>
#include <QImageReader>
#include <QColorSpace>
#include <QStatusBar>
#include <QFileInfo>
#include <QCloseEvent>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QSet>
#include <QDir>
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>
#include <limits>
#include <new>
#include <cstdio>

// Both the compact picker and the visual gallery reference the same
// append-only shape IDs and model outline generator.
static QIcon shapeIcon(DesignShape shape,const QPalette &palette,QSize size){
    QPixmap pix(size);pix.fill(Qt::transparent);QPainter painter(&pix);painter.setRenderHint(QPainter::Antialiasing);
    const auto polygon=designShapePreview(shape);const auto rect=polygon.boundingRect();
    if(rect.isEmpty())return QIcon(pix);
    const qreal scale=std::min((size.width()-8)/rect.width(),(size.height()-8)/rect.height());
    painter.translate(size.width()/2.,size.height()/2.);painter.scale(scale,scale);painter.translate(-rect.center());
    QPen pen(palette.color(QPalette::Highlight));pen.setCosmetic(true);pen.setWidthF(1.5);
    QColor fill=palette.color(QPalette::Highlight);fill.setAlpha(75);
    painter.setPen(pen);painter.setBrush(fill);painter.drawPolygon(polygon);painter.end();
    return QIcon(pix);
}
static QIcon svgShapeIcon(const SvgShape &asset,const QPalette &palette,QSize size){
    QPixmap pix(size);pix.fill(Qt::transparent);
    if(!asset.valid())return QIcon(pix);
    QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);
    const auto b=asset.bounds;const qreal scale=std::min((size.width()-6)/b.width(),(size.height()-6)/b.height());
    p.translate(size.width()/2.,size.height()/2.);p.scale(scale,scale);p.translate(-b.center());
    p.setPen(Qt::NoPen);p.setBrush(palette.color(QPalette::Highlight));
    for(const auto &path:asset.paths)p.drawPath(path);
    p.end();return QIcon(pix);
}
class ShapeGallery final:public QDialog{
public:
    ShapeGallery(QWidget *parent,DesignShape selected):QDialog(parent){
        setObjectName("shapeGallery");setWindowTitle("Choose design shape");resize(790,760);
        auto *layout=new QVBoxLayout(this);
        search=new QLineEdit;search->setPlaceholderText("Search shapes…");search->setClearButtonEnabled(true);
        search->setObjectName("shapeSearch");layout->addWidget(search);
        shapes=new QListWidget;shapes->setObjectName("shapeTiles");shapes->setViewMode(QListView::IconMode);
        shapes->setMovement(QListView::Static);shapes->setResizeMode(QListView::Adjust);shapes->setWrapping(true);
        shapes->setIconSize(QSize(92,60));shapes->setGridSize(QSize(145,94));shapes->setWordWrap(true);
        layout->addWidget(shapes,1);
        const auto names=designShapeNames();
        for(int i=0;i<names.size();++i){
            auto *item=new QListWidgetItem(shapeIcon(DesignShape(i),palette(),QSize(92,60)),names[i],shapes);
            item->setData(Qt::UserRole,i);item->setTextAlignment(Qt::AlignHCenter);item->setFlags(Qt::ItemIsEnabled|Qt::ItemIsSelectable);
        }
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        auto *ok=buttons->button(QDialogButtonBox::Ok);ok->setText("Apply shape");layout->addWidget(buttons);
        auto refresh=[this,ok]{ok->setEnabled(shapes->currentItem()&&!shapes->currentItem()->isHidden());};
        connect(shapes,&QListWidget::currentItemChanged,this,[refresh]{refresh();});
        connect(search,&QLineEdit::textChanged,this,[this,refresh](const QString &query){
            for(int i=0;i<shapes->count();++i){auto *item=shapes->item(i);item->setHidden(!item->text().contains(query.trimmed(),Qt::CaseInsensitive));}
            if(!shapes->currentItem()||shapes->currentItem()->isHidden()){
                shapes->setCurrentItem(nullptr);
                for(int i=0;i<shapes->count();++i)if(!shapes->item(i)->isHidden()){shapes->setCurrentRow(i);break;}
            }
            refresh();
        });
        connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(shapes,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem *item){if(item&&!item->isHidden())accept();});
        shapes->setCurrentRow(int(selected));refresh();
    }
    int selected()const{return shapes->currentItem()&&!shapes->currentItem()->isHidden()?shapes->currentItem()->data(Qt::UserRole).toInt():-1;}
private:
    QLineEdit *search=nullptr;QListWidget *shapes=nullptr;
};

// Offline SVG artwork library. These previews come from the same source
// vectors we apply to the real mesh, including compound-path openings.
class SvgArtworkGallery final:public QDialog{
public:
    SvgArtworkGallery(QWidget *parent,const SvgShape &current):QDialog(parent){
        setObjectName("svgArtworkGallery");setWindowTitle("SVG artwork library");resize(880,680);
        auto *layout=new QVBoxLayout(this);
        auto *filters=new QHBoxLayout;
        category=new QComboBox;category->setObjectName("svgLibraryCategory");category->addItem("All artwork");category->addItems(svgArtworkCategories());
        search=new QLineEdit;search->setObjectName("svgLibrarySearch");search->setPlaceholderText("Search artwork…");search->setClearButtonEnabled(true);
        filters->addWidget(category);filters->addWidget(search,1);layout->addLayout(filters);
        tiles=new QListWidget;tiles->setObjectName("svgLibraryTiles");tiles->setViewMode(QListView::IconMode);
        tiles->setMovement(QListView::Static);tiles->setResizeMode(QListView::Adjust);tiles->setWrapping(true);
        tiles->setWordWrap(true);tiles->setUniformItemSizes(true);tiles->setIconSize(QSize(118,72));tiles->setGridSize(QSize(164,112));
        layout->addWidget(tiles,1);
        count=new QLabel;count->setObjectName("svgLibraryCount");layout->addWidget(count);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        auto *ok=buttons->button(QDialogButtonBox::Ok);ok->setText("Use artwork");ok->setObjectName("svgLibraryApply");
        layout->addWidget(buttons);
        const auto &catalog=svgArtworkLibrary();int selectedRow=0;
        for(int i=0;i<catalog.size();++i){
            SvgShape asset;QString error;
            if(!loadSvgArtwork(i,asset,error))continue;
            auto *item=new QListWidgetItem(svgShapeIcon(asset,palette(),QSize(118,72)),catalog[i].name,tiles);
            item->setData(Qt::UserRole,i);item->setData(Qt::UserRole+1,catalog[i].category);
            item->setToolTip(catalog[i].name+" — "+catalog[i].category+(catalog[i].category=="Open frames"?"\nUse Board for the original open silhouette.":""));
            item->setTextAlignment(Qt::AlignHCenter);item->setFlags(Qt::ItemIsEnabled|Qt::ItemIsSelectable);
            if(current.valid()&&current.digest==asset.digest)selectedRow=tiles->count()-1;
        }
        auto selectionChanged=[this,ok]{ok->setEnabled(selected()>=0);};
        auto updateFilter=[this,selectionChanged]{
            int visible=0;QListWidgetItem *first=nullptr;const QString query=search->text().trimmed();
            for(int i=0;i<tiles->count();++i){
                auto *item=tiles->item(i);const auto group=item->data(Qt::UserRole+1).toString();
                const bool match=(category->currentIndex()==0||group==category->currentText())&&
                    (item->text().contains(query,Qt::CaseInsensitive)||group.contains(query,Qt::CaseInsensitive));
                item->setHidden(!match);
                if(match){++visible;if(!first)first=item;}
            }
            if(!tiles->currentItem()||tiles->currentItem()->isHidden())tiles->setCurrentItem(first);
            count->setText(visible?QString("%1 artwork%2").arg(visible).arg(visible==1?"":"s"):"No matching artwork");
            selectionChanged();
        };
        connect(category,&QComboBox::currentIndexChanged,this,[updateFilter]{updateFilter();});
        connect(search,&QLineEdit::textChanged,this,[updateFilter]{updateFilter();});
        connect(tiles,&QListWidget::currentItemChanged,this,[selectionChanged]{selectionChanged();});
        connect(buttons,&QDialogButtonBox::accepted,this,[this]{if(selected()>=0)accept();});
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(tiles,&QListWidget::itemDoubleClicked,this,[this](QListWidgetItem *item){if(item&&!item->isHidden())accept();});
        if(tiles->count())tiles->setCurrentRow(selectedRow);
        updateFilter();
    }
    int selected()const{
        auto *item=tiles->currentItem();return item&&!item->isHidden()?item->data(Qt::UserRole).toInt():-1;
    }
private:
    QComboBox *category=nullptr;QLineEdit *search=nullptr;QListWidget *tiles=nullptr;QLabel *count=nullptr;
};

struct RasterRenderResult{
    QImage image;
    QString error;
    int samples=0; // effective subpixel samples (spatial supersampling × hardware MSAA)
    int tiles=1;
    MeshQuality quality=MeshQuality::High;
};
class LightOverlay final : public QWidget {
public:
    LightOverlay(QWidget *parent,std::function<void(QPainter&)> draw):QWidget(parent),paint(std::move(draw)){
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);setAttribute(Qt::WA_TranslucentBackground);
        setAutoFillBackground(false);hide();
    }
protected:
    void paintEvent(QPaintEvent*)override{QPainter p(this);paint(p);}
private:
    std::function<void(QPainter&)> paint;
};
class Viewport final : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core {
    Q_OBJECT
public:
    QString text="RBSB";
    QFont font=QFont("DejaVu Sans",12,QFont::Bold);
    QColor color=QColor("#37b9d1"), flank=QColor("#278399"), edgeColour=QColor("#309eb5"), backColour=QColor("#37b9d1"), background=QColor("#0e131a");
    QColor gradientEnd=QColor("#ffd64a");
    SurfaceFinish finish=SurfaceFinish::Classic;
    AdvancedMaterial advanced;
    TextureSet textures{};
    LightingRig lighting=defaultLighting();
    BackgroundSettings backdrop;
    bool showLightHandles=false;
    int selectedLight=0;
    void refreshLights(){if(lightOverlay)lightOverlay->update();update();}
    void setLighting(const LightingRig &r){lighting=r;emit lightingChanged();refreshLights();}
    void setLightHandles(bool on){
        showLightHandles=on;if(!on)dragLight=-1;
        if(lightOverlay){lightOverlay->setVisible(on);if(on)lightOverlay->raise();}
        refreshLights();
    }
    QPointF lightHandlePosition(int i)const{
        const auto d=lighting.lights[size_t(i)].direction();
        return lightCenter()+QPointF(d.x(),-d.y())*lightRadius();
    }
    SurfaceLook look() const {return {color,flank,edgeColour,backColour,background,gradientEnd,finish,advanced,textures};}
    void applyLook(const SurfaceLook &style){
        color=style.front;flank=style.sides;edgeColour=style.bevel;backColour=style.back;
        background=style.background;gradientEnd=style.gradientEnd;finish=style.finish;advanced=style.advanced;textures=style.textures;update();
    }
    QColor &surface(ColourTarget target){
        switch(target){
        case ColourTarget::All:
        case ColourTarget::Front:return color;
        case ColourTarget::Sides:return flank;
        case ColourTarget::Bevel:return edgeColour;
        case ColourTarget::Back:return backColour;
        case ColourTarget::GradientEnd:return gradientEnd;
        default:return background;
        }
    }
    MeshOptions geometry;
    float rx=15, ry=-25, rz=0, zoom=1;
    bool ready=false, dirty=true;
    QString failure,previewProblem;
    // Counters count actual successful work, not repaint requests.
    struct RenderCounters {
        quint64 previewUploads=0, stillUploads=0, animationUploads=0, animationFrames=0,
            shadowBuilds=0, shadowHits=0;
    };
    RenderCounters renderCounters() const{return counters;}
    QString activeGraphicsName() const{
        if(!ready)return "Not ready";
        return softwareRenderer?"Software (CPU)":glRenderer;
    }
    QJsonObject graphicsIdentity() const{return {{"vendor",glVendor},{"renderer",glRenderer},{"driver",glVersion}};}
    QJsonObject graphicsMemorySnapshot(){
        QJsonObject r{{"textureLimit",int(glTextureLimit)},{"renderbufferLimit",int(glRenderbufferLimit)},
                      {"sampleLimit",int(glSampleLimit)}};
        if(ready&&!softwareRenderer&&context()&&context()->isValid()&&context()->hasExtension(QByteArrayLiteral("GL_NVX_gpu_memory_info"))){
            makeCurrent();
            if(QOpenGLContext::currentContext()==context()){
                GLint dedicated=0,available=-1;
                glGetIntegerv(0x9047,&dedicated);glGetIntegerv(0x9049,&available);
                if(validDedicatedMemoryTelemetry(glRenderer,int(dedicated),int(available))){r["dedicatedKiB"]=int(dedicated);r["availableKiB"]=int(available);}
                doneCurrent();
            }
        }
        return r;
    }
    QString graphicsSummary()const{return QString("Graphics: %1, %2 (OpenGL %3)").arg(glVendor,softwareRenderer?"software rendering (CPU)":glRenderer,glVersion);}
    QString graphicsDiagnostics() const{
        const QString quality=QStringList{"Preview (Fast)","High","Ultra"}.value(int(geometry.quality),"Unknown");
        return QString("RBSB 3D Text Maker " RBSB_VERSION "\n"
                       "Graphics status: %1\nVendor: %2\nRenderer: %3\nOpenGL: %4\n"
                       "Shading language: %5\nRendering path: %6\n"
                       "Maximum texture size: %7 px\nMaximum renderbuffer size: %8 px\n"
                       "Maximum MSAA samples: %9\nViewport limits: %10 × %11 px\n"
                       "Display scaling: %12%\nEditor mesh quality: %13\n"
                       "Preview mesh uploads: %14\nStill-image mesh uploads: %15\n"
                       "Animation mesh uploads: %16\nAnimation frames rendered: %17\n"
                       "Shadow maps generated: %18\nShadow cache hits: %19\n"
                       "")
            .arg(ready?"Ready":failure.isEmpty()?"Not initialized":failure)
            .arg(glVendor,glRenderer,glVersion,glShading)
            .arg(softwareRenderer?"Software rendering (CPU)":"OpenGL driver (see renderer above)")
            .arg(glTextureLimit).arg(glRenderbufferLimit).arg(glSampleLimit)
            .arg(glViewportLimit.width()).arg(glViewportLimit.height())
            .arg(qRound(devicePixelRatioF()*100)).arg(quality)
            .arg(counters.previewUploads).arg(counters.stillUploads).arg(counters.animationUploads).arg(counters.animationFrames)
            .arg(counters.shadowBuilds).arg(counters.shadowHits)
            +"\nStartup preference: "+graphicsPreferenceName(graphicsLaunch().preference)
            +"\nSaved preference (next launch): "+graphicsPreferenceName(savedGraphicsPreference())
            +"\n"+graphicsRecommendationDescription()
            +"\nRequested adapter: "+graphicsLaunch().requestedDevice+"\nStartup outcome: "+graphicsLaunch().outcome
            +"\nThe active renderer above is authoritative. Adapter preference is best effort; no system settings are changed."; 
    }
    bool beginAnimationRender(NativeProject project){
        if(!ready||!context()||!context()->isValid()||animationProject)return false;
        animationProject=std::make_unique<NativeProject>(std::move(project));
        return true;
    }
    void endAnimationRender(){
        if(!animationProject)return;
        // Release the sole cached export buffer with its owning context
        // active, even after encoder cancellation or an exception.
        if(context()&&context()->isValid()){
            makeCurrent();animationBuffer.destroy();doneCurrent();
        }else animationBuffer.destroy();
        animationScene=SceneGeometry{};animationProject.reset();update();
    }
    explicit Viewport(QWidget *parent=nullptr):QOpenGLWidget(parent) {
        // Default interactive artwork to the faster mesh; saved projects restore their own quality.
        geometry.quality=MeshQuality::Preview;
        setMinimumSize(320,240); setFocusPolicy(Qt::StrongFocus);
        textOverlay=new LightOverlay(this,[this](QPainter &p){paintTextCursor(p);});textOverlay->setGeometry(rect());
        lightOverlay=new LightOverlay(this,[this](QPainter &p){paintLightHandles(p);});lightOverlay->setGeometry(rect());
    }
    ~Viewport() override {
        endAnimationRender();releaseProduction();
        if(ready && context() && context()->isValid()) {
            makeCurrent(); glDeleteTextures(2*TextureCount,textureIds.data()); for(const auto &t:gpuTextures)glDeleteTextures(1,&t.id); glDeleteTextures(1,&shadowTexture);glDeleteTextures(1,&backgroundTexture); glDeleteFramebuffers(1,&shadowFbo); depthProgram.removeAllShaders(); backdropProgram.removeAllShaders(); backgroundProgram.removeAllShaders(); ambientOcclusion.destroy(); vao.destroy(); buffer.destroy(); program.removeAllShaders(); doneCurrent();
        }
    }
    void rebuild(){dirty=true;update();}
    void setTextCursorVisible(bool on){
        showTextCursor=on;
        if(!on&&dragMode==DragMode::Text)endDrag();
        if(textOverlay){textOverlay->setVisible(on);textOverlay->update();}
        if(lightOverlay&&showLightHandles)lightOverlay->raise();
    }
    bool textCursorVisible()const{return showTextCursor;}
    void setTextCursorRange(int anchor,int position){
        textAnchor=anchor;textPosition=position;
        if(textOverlay&&showTextCursor)textOverlay->update();
    }
    // Logical position projected using the same camera as the preview.
    // Also used by the mouse/keyboard integration regression.
    QPointF cursorScreenPosition(int pos)const{
        const auto marker=cursorSegment(pos);
        return marker.isNull()?QPointF(-10000,-10000):marker.center();
    }
    QWidget *textCursorOverlay()const{return textOverlay;}
    float appliedBevel(bool panel)const{
        float width=0;bool first=true;
        for(const auto &batch:cached.batches)if(batch.support==panel){
            width=first?batch.effectiveBevel:std::min(width,batch.effectiveBevel);first=false;
        }
        return width;
    }
    QVector3D angles()const{return {rx,ry,rz};}
    QVector3D motionOffset; // retained for the original rotation QA
    AnimationSample motionSample;
    QVector3D renderAngles()const{
        if(motionSample.absolutePose)return motionSample.angles;
        if(motionOffset.isNull())return angles();
        const auto pose=angles()+motionOffset;
        return {std::remainder(pose.x(),360.f),std::remainder(pose.y(),360.f),std::remainder(pose.z(),360.f)};
    }
    void setAnimationSample(const AnimationSample &sample){
        const auto old=motionSample.grouped?animationScope(motionSample.local):MotionScope::Artwork;
        const auto next=sample.grouped?animationScope(sample.local):MotionScope::Artwork;
        if(old!=next)dirty=true;
        motionSample=sample;motionOffset=sample.angles;update();
    }
    QVector3D motionReference(QVector3D requested)const{return motionSample.absolutePose?QVector3D{}:requested;}
    QVector3D fitAngles()const{return fitReference;}
    void restoreCamera(const NativeProject &p){
        rx=p.angles.x();ry=p.angles.y();rz=p.angles.z();fitReference=p.fitAngles;zoom=p.zoom;panOffset=p.pan;
        emit orientationChanged();update();
    }
    QPointF positionOffset()const{return panOffset;}
    void setPanOffset(QPointF offset){
        if(!std::isfinite(offset.x())||!std::isfinite(offset.y()))return;
        panOffset=QPointF(std::clamp(offset.x(),-1.0,1.0),std::clamp(offset.y(),-1.0,1.0));
        emit orientationChanged();update();
    }
    void reset(){rx=15;ry=-25;rz=0;fitReference=angles();zoom=1;panOffset={};emit orientationChanged();update();}
    void fit(){fitReference=angles();zoom=1;panOffset={};emit orientationChanged();update();}
    RasterRenderResult renderExport(const RasterOptions &o,const StylePreset *preset=nullptr,int forcedTileEdge=0,const AnimationSample *animationFrame=nullptr,bool quickPreview=false){
        RasterRenderResult result;
        if(!ready||!context()||!context()->isValid()){result.error="Graphics engine is not ready.";return result;}
        if(animationFrame&&(!animationProject||preset)){result.error="No active animation render session.";return result;}
        if(!validRasterSize(o.size)){result.error="The selected image size exceeds the export limit.";return result;}
        makeCurrent();
        if(QOpenGLContext::currentContext()!=context()){result.error="Unable to activate the OpenGL context.";return result;}
        GLint viewport[4]={0,0,1,1};glGetIntegerv(GL_VIEWPORT,viewport);
        try{
            result=[&](){
                RasterRenderResult r;
                GLint maxTexture=0,maxRenderbuffer=0,maxSamples=0,maxViewport[2]={0,0};
                glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTexture);
                glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE,&maxRenderbuffer);
                glGetIntegerv(GL_MAX_SAMPLES,&maxSamples);
                glGetIntegerv(GL_MAX_VIEWPORT_DIMS,maxViewport);
                const int limit=std::min({maxTexture,maxRenderbuffer,maxViewport[0],maxViewport[1]});
                if(limit<64){r.error="Graphics hardware cannot allocate an export tile.";return r;}
                const auto *frozen=animationFrame?animationProject.get():nullptr;
                MeshOptions opts=preset?presetMesh(*preset):frozen?frozen->geometry:geometry;
                if(o.meshQuality>=0)opts.quality=MeshQuality(std::clamp(o.meshQuality,0,2));
                const auto motion=preset?AnimationSample{}:animationFrame?*animationFrame:motionSample;
                const auto scope=motion.grouped?animationScope(motion.local):MotionScope::Artwork;
                QOpenGLBuffer singleBuffer(QOpenGLBuffer::VertexBuffer);
                SceneGeometry singleScene;
                auto &exportBuffer=frozen?animationBuffer:singleBuffer;
                auto &scene=frozen?animationScene:singleScene;
                if(!frozen||!scene.count||animationRequestedQuality!=opts.quality||scene.scope!=scope){
                    if((!exportBuffer.isCreated()&&!exportBuffer.create())||
                        !uploadMesh(exportBuffer,opts,scene,preset?preset->sample:frozen?frozen->text:text,
                                    preset?presetFont(*preset):frozen?frozen->font:font,false,scope)||scene.count==0){
                        scene=SceneGeometry{};r.error="No artwork could be rendered, or graphics memory is insufficient.";return r;
                    }
                    if(frozen){animationRequestedQuality=opts.quality;++counters.animationUploads;}
                    else ++counters.stillUploads;
                }
                r.quality=scene.quality;
                if(o.meshQuality>=0&&scene.quality!=opts.quality){
                    r.error="The artwork exceeds the requested mesh detail budget. Select High or Match editor explicitly, or simplify the artwork.";return r;
                }
                const auto baseAngles=frozen?frozen->angles:angles();
                auto pose=preset?preset->angles:renderAngles();
                if(frozen){
                    pose=motion.absolutePose?motion.angles:baseAngles;
                    if(!motion.absolutePose&&!motion.angles.isNull()){
                        pose+=motion.angles;
                        pose={std::remainder(pose.x(),360.f),std::remainder(pose.y(),360.f),std::remainder(pose.z(),360.f)};
                    }
                }
                const auto reference=preset?pose:motion.absolutePose?QVector3D{}:
                    o.fit?(motion.active?baseAngles:pose):frozen?frozen->fitAngles:fitReference;
                const auto pan=preset||o.fit?QPointF{}:frozen?frozen->pan:panOffset;
                const float zoomFactor=preset||o.fit?1.f:frozen?frozen->zoom:zoom;
                const auto style=preset?preset->look:frozen?frozen->look:look();
                const auto rig=animatedLighting(preset?preset->lighting:frozen?frozen->lighting:lighting,motion);
                const auto bg=preset?BackgroundSettings{}:frozen?frozen->backdrop:backdrop;
                if(!o.transparent&&!prepareBackground(bg)){
                    r.error="Unable to allocate the background image on this graphics device.";return r;
                }
                const auto draws=motionDraws(scene,motion);
                auto mapScene=motionMapScene(scene,draws);
                if(!prepareShadowMap(exportBuffer,mapScene,pose,rig.shadows,quickPreview?1024:4096,draws)){
                    r.error="Unable to allocate the shadow map. Disable cast shadows or try another graphics driver.";return r;
                }
                if(!ambientOcclusion.prepare(exportBuffer,mapScene.count,mapScene.minCorner,mapScene.maxCorner,pose,mapScene.version,rig.occlusion,quickPreview?512:2048,draws)){
                    r.error="Unable to allocate the ambient occlusion buffers. Disable ambient occlusion or try another graphics driver.";return r;
                }
                auto allocate=[&](QSize size,int requested,bool requireMSAA){
                    std::unique_ptr<QOpenGLFramebufferObject> fb;
                    for(int n=requested;;n=n>2?2:0){
                        if(n==0&&requireMSAA)return fb;
                        QOpenGLFramebufferObjectFormat format;
                        format.setInternalTextureFormat(GL_RGBA8);
                        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
                        format.setSamples(n);
                        fb=std::make_unique<QOpenGLFramebufferObject>(size,format);
                        if(fb->isValid()&&fb->bind()&&(!requireMSAA||fb->format().samples()>1))return fb;
                        fb.reset();if(n==0)return fb;
                    }
                };
                const qint64 pixels=qint64(o.size.width())*o.size.height();
                const int requested=o.antialias?std::min(4,std::max(0,int(maxSamples))):0;
                // Preserve the efficient native MSAA path for smaller images.
                // Never silently fall back to a single sample when smoothing
                // is enabled: use bounded tiles with spatial supersampling.
                if(forcedTileEdge<=0&&pixels<=8500000&&o.size.width()<=limit&&o.size.height()<=limit){
                    auto fb=allocate(o.size,requested,o.antialias);
                    if(fb){
                        r.samples=std::max(1,fb->format().samples());
                        drawScene(exportBuffer,scene,opts,o.size,zoomFactor,o.transparent,reference,pose,style,rig,pan,bg,{},{},motion,draws);
                        r.image=fb->toImage(true);
                    }
                }
                if(r.image.isNull()){
                    // 2x2 real subpixel rendering plus up to 4x hardware
                    // MSAA. A single reusable tile caps GPU memory even at
                    // 8K. If MSAA is unavailable, spatial AA still works.
                    const int ss=o.antialias?2:1;
                    int edge=std::min(forcedTileEdge>0?forcedTileEdge:1024,limit/ss);
                    QSize tileSize;
                    std::unique_ptr<QOpenGLFramebufferObject> fb;
                    while(edge>=32){
                        tileSize={std::min(edge,o.size.width()),std::min(edge,o.size.height())};
                        fb=allocate(tileSize*ss,requested,false);
                        if(fb)break;
                        edge/=2;
                    }
                    if(!fb){r.error="Unable to allocate even a small offscreen export tile.";return r;}
                    const int hw=std::max(1,fb->format().samples());
                    r.samples=ss*ss*hw;r.tiles=0;
                    r.image=QImage(o.size,QImage::Format_ARGB32_Premultiplied);
                    if(r.image.isNull()){r.error="Not enough memory for the output image.";return r;}
                    for(int y=0;y<o.size.height();y+=tileSize.height()){
                        for(int x=0;x<o.size.width();x+=tileSize.width()){
                            const QRect tile(QPoint(x,y),tileSize);
                            if(!fb->bind()){r.image={};r.error="Unable to bind an export tile.";return r;}
                            drawScene(exportBuffer,scene,opts,tileSize*ss,zoomFactor,o.transparent,reference,pose,style,rig,pan,bg,o.size,tile,motion,draws);
                            // The shader writes premultiplied RGB and alpha.
                            // Downsample within the *same output pixel*, not
                            // across tile boundaries or in straight alpha.
                            const auto high=fb->toImage(true).convertToFormat(QImage::Format_ARGB32_Premultiplied);
                            if(high.size()!=tileSize*ss){r.image={};r.error="Graphics engine failed to return an export tile.";return r;}
                            const int w=std::min(tileSize.width(),o.size.width()-x);
                            const int h=std::min(tileSize.height(),o.size.height()-y);
                            for(int row=0;row<h;++row){
                                auto *dst=reinterpret_cast<QRgb*>(r.image.scanLine(y+row))+x;
                                const auto *a=reinterpret_cast<const QRgb*>(high.constScanLine(row*ss));
                                if(ss==1){std::memcpy(dst,a,size_t(w)*sizeof(QRgb));continue;}
                                const auto *b=reinterpret_cast<const QRgb*>(high.constScanLine(row*ss+1));
                                for(int col=0;col<w;++col){
                                    const int k=col*2;const QRgb p=a[k],q=a[k+1],s=b[k],t=b[k+1];
                                    dst[col]=qRgba((qRed(p)+qRed(q)+qRed(s)+qRed(t)+2)/4,
                                                   (qGreen(p)+qGreen(q)+qGreen(s)+qGreen(t)+2)/4,
                                                   (qBlue(p)+qBlue(q)+qBlue(s)+qBlue(t)+2)/4,
                                                   (qAlpha(p)+qAlpha(q)+qAlpha(s)+qAlpha(t)+2)/4);
                                }
                            }
                            ++r.tiles;
                        }
                    }
                }
                if(r.image.isNull()||r.image.size()!=o.size){r.image={};r.error="The graphics engine did not return the requested image.";}
                else{
                    r.image.setColorSpace(QColorSpace(QColorSpace::SRgb));
                    if(o.transparent&&!r.image.hasAlphaChannel()){r.image={};r.error="The graphics engine did not provide an alpha channel.";}
                }
                return r;
            }();
        }catch(const std::bad_alloc &){result.image={};result.error="Not enough memory for this export. Try reducing the dimensions.";}
        // QOpenGLWidget uses its own nonzero framebuffer. Restore it and the
        // viewport explicitly so offscreen exports cannot disturb the editor.
        glBindFramebuffer(GL_FRAMEBUFFER,defaultFramebufferObject());
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        doneCurrent();
        if(animationFrame){if(result.error.isEmpty()&&!result.image.isNull())++counters.animationFrames;}
        else update();
        return result;
    }
    QImage renderProductionScene(const ProductionScene &production,int ms,const RasterOptions &o,QString &error){
        RasterRenderResult result;
        if(!ready||!context()||!context()->isValid()){error="Graphics engine is not ready.";return {};}
        if(!validRasterSize(o.size)){error="Invalid output dimensions.";return {};}
        makeCurrent();
        if(QOpenGLContext::currentContext()!=context()){error="Unable to activate the OpenGL context.";return {};}
        GLint viewport[4]={0,0,1,1};glGetIntegerv(GL_VIEWPORT,viewport);
        try{
            result=[&](){
                RasterRenderResult r;
                GLint maxTexture=0,maxRenderbuffer=0,maxSamples=0,maxViewport[2]={0,0};
                glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTexture);
                glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE,&maxRenderbuffer);
                glGetIntegerv(GL_MAX_SAMPLES,&maxSamples);
                glGetIntegerv(GL_MAX_VIEWPORT_DIMS,maxViewport);
                const int limit=std::min({maxTexture,maxRenderbuffer,maxViewport[0],maxViewport[1]});
                if(limit<64){r.error="Graphics hardware cannot allocate an export tile.";return r;}
                const auto &environment=production.environment;
                const auto motion=productionSample(environment.animation,ms);
                const auto quality=MeshQuality(o.meshQuality<0?int(environment.geometry.quality):std::clamp(o.meshQuality,0,2));
                auto *cache=productionMesh(production,quality,r.error);
                if(!cache)return r;
                auto &exportBuffer=cache->buffer;auto &scene=cache->scene;
                const auto &opts=environment.geometry;
                r.quality=quality;
                auto pose=motion.absolutePose?motion.angles:environment.angles+motion.angles;
                const auto reference=environment.fitAngles;
                const auto pan=environment.pan;
                const float zoomFactor=environment.zoom;
                const auto style=environment.look;
                const auto rig=animatedLighting(environment.lighting,motion);
                const auto bg=environment.backdrop;
                const bool quickPreview=quality==MeshQuality::Preview;
                const int forcedTileEdge=0;
                if(!o.transparent&&!prepareBackground(bg)){
                    r.error="Unable to allocate the background image on this graphics device.";return r;
                }
                const auto draws=productionDraws(production,*cache,ms,motion);
                auto mapScene=motionMapScene(scene,draws);
                if(!prepareShadowMap(exportBuffer,mapScene,pose,rig.shadows,quickPreview?1024:4096,draws)){
                    r.error="Unable to allocate the shadow map. Disable cast shadows or try another graphics driver.";return r;
                }
                if(!ambientOcclusion.prepare(exportBuffer,mapScene.count,mapScene.minCorner,mapScene.maxCorner,pose,mapScene.version,rig.occlusion,quickPreview?512:2048,draws)){
                    r.error="Unable to allocate the ambient occlusion buffers. Disable ambient occlusion or try another graphics driver.";return r;
                }
                auto allocate=[&](QSize size,int requested,bool requireMSAA){
                    std::unique_ptr<QOpenGLFramebufferObject> fb;
                    for(int n=requested;;n=n>2?2:0){
                        if(n==0&&requireMSAA)return fb;
                        QOpenGLFramebufferObjectFormat format;
                        format.setInternalTextureFormat(GL_RGBA8);
                        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
                        format.setSamples(n);
                        fb=std::make_unique<QOpenGLFramebufferObject>(size,format);
                        if(fb->isValid()&&fb->bind()&&(!requireMSAA||fb->format().samples()>1))return fb;
                        fb.reset();if(n==0)return fb;
                    }
                };
                const qint64 pixels=qint64(o.size.width())*o.size.height();
                const int requested=o.antialias?std::min(4,std::max(0,int(maxSamples))):0;
                // Preserve the efficient native MSAA path for smaller images.
                // Never silently fall back to a single sample when smoothing
                // is enabled: use bounded tiles with spatial supersampling.
                if(forcedTileEdge<=0&&pixels<=8500000&&o.size.width()<=limit&&o.size.height()<=limit){
                    auto fb=allocate(o.size,requested,o.antialias);
                    if(fb){
                        r.samples=std::max(1,fb->format().samples());
                        drawScene(exportBuffer,scene,opts,o.size,zoomFactor,o.transparent,reference,pose,style,rig,pan,bg,{},{},motion,draws,&production,cache);
                        r.image=fb->toImage(true);
                    }
                }
                if(r.image.isNull()){
                    // 2x2 real subpixel rendering plus up to 4x hardware
                    // MSAA. A single reusable tile caps GPU memory even at
                    // 8K. If MSAA is unavailable, spatial AA still works.
                    const int ss=o.antialias?2:1;
                    int edge=std::min(forcedTileEdge>0?forcedTileEdge:1024,limit/ss);
                    QSize tileSize;
                    std::unique_ptr<QOpenGLFramebufferObject> fb;
                    while(edge>=32){
                        tileSize={std::min(edge,o.size.width()),std::min(edge,o.size.height())};
                        fb=allocate(tileSize*ss,requested,false);
                        if(fb)break;
                        edge/=2;
                    }
                    if(!fb){r.error="Unable to allocate even a small offscreen export tile.";return r;}
                    const int hw=std::max(1,fb->format().samples());
                    r.samples=ss*ss*hw;r.tiles=0;
                    r.image=QImage(o.size,QImage::Format_ARGB32_Premultiplied);
                    if(r.image.isNull()){r.error="Not enough memory for the output image.";return r;}
                    for(int y=0;y<o.size.height();y+=tileSize.height()){
                        for(int x=0;x<o.size.width();x+=tileSize.width()){
                            const QRect tile(QPoint(x,y),tileSize);
                            if(!fb->bind()){r.image={};r.error="Unable to bind an export tile.";return r;}
                            drawScene(exportBuffer,scene,opts,tileSize*ss,zoomFactor,o.transparent,reference,pose,style,rig,pan,bg,o.size,tile,motion,draws,&production,cache);
                            // The shader writes premultiplied RGB and alpha.
                            // Downsample within the *same output pixel*, not
                            // across tile boundaries or in straight alpha.
                            const auto high=fb->toImage(true).convertToFormat(QImage::Format_ARGB32_Premultiplied);
                            if(high.size()!=tileSize*ss){r.image={};r.error="Graphics engine failed to return an export tile.";return r;}
                            const int w=std::min(tileSize.width(),o.size.width()-x);
                            const int h=std::min(tileSize.height(),o.size.height()-y);
                            for(int row=0;row<h;++row){
                                auto *dst=reinterpret_cast<QRgb*>(r.image.scanLine(y+row))+x;
                                const auto *a=reinterpret_cast<const QRgb*>(high.constScanLine(row*ss));
                                if(ss==1){std::memcpy(dst,a,size_t(w)*sizeof(QRgb));continue;}
                                const auto *b=reinterpret_cast<const QRgb*>(high.constScanLine(row*ss+1));
                                for(int col=0;col<w;++col){
                                    const int k=col*2;const QRgb p=a[k],q=a[k+1],s=b[k],t=b[k+1];
                                    dst[col]=qRgba((qRed(p)+qRed(q)+qRed(s)+qRed(t)+2)/4,
                                                   (qGreen(p)+qGreen(q)+qGreen(s)+qGreen(t)+2)/4,
                                                   (qBlue(p)+qBlue(q)+qBlue(s)+qBlue(t)+2)/4,
                                                   (qAlpha(p)+qAlpha(q)+qAlpha(s)+qAlpha(t)+2)/4);
                                }
                            }
                            ++r.tiles;
                        }
                    }
                }
                if(r.image.isNull()||r.image.size()!=o.size){r.image={};r.error="The graphics engine did not return the requested image.";}
                else{
                    r.image.setColorSpace(QColorSpace(QColorSpace::SRgb));
                    if(o.transparent&&!r.image.hasAlphaChannel()){r.image={};r.error="The graphics engine did not provide an alpha channel.";}
                }
                return r;
            }();
        }catch(const std::bad_alloc &){result.image={};result.error="Not enough memory for this export. Try reducing the dimensions.";}
        // QOpenGLWidget uses its own nonzero framebuffer. Restore it and the
        // viewport explicitly so offscreen exports cannot disturb the editor.
        glBindFramebuffer(GL_FRAMEBUFFER,defaultFramebufferObject());
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        doneCurrent();
        error=result.error;return result.image;
    }
    void releaseProduction(){
        if(context()&&context()->isValid())makeCurrent();
        productionCache={};
        if(context()&&context()->isValid())doneCurrent();
        update();
    }

signals:
    void orientationChanged();
    void lightingChanged();
    void lightSelected(int index);
    void textPositionPicked(int position,bool extend,bool word);
    void canvasTextKey(QKeyEvent *event);
    void geometryChanged(float effective,int vertices,int effectiveQuality,int outlineVertices);
protected:
    void initializeGL() override {
        if(!initializeOpenGLFunctions()) {failure="OpenGL 3.3 Core unavailable";return;}
        auto glText=[&](GLenum name){const auto *value=glGetString(name);return value?QString::fromLatin1(reinterpret_cast<const char*>(value)):QString("Unavailable");};
        glVendor=glText(GL_VENDOR);glRenderer=glText(GL_RENDERER);glVersion=glText(GL_VERSION);glShading=glText(GL_SHADING_LANGUAGE_VERSION);
        softwareRenderer=softwareGraphicsRenderer(glRenderer);
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&glTextureLimit);glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE,&glRenderbufferLimit);
        glGetIntegerv(GL_MAX_SAMPLES,&glSampleLimit);GLint viewportLimit[2]{};
        glGetIntegerv(GL_MAX_VIEWPORT_DIMS,viewportLimit);glViewportLimit={viewportLimit[0],viewportLimit[1]};
        qInfo()<<"Active OpenGL device:"<<glVendor<<glRenderer<<glVersion;
        const char *vs=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in float side;
uniform mat4 mvp;
uniform mat4 partTransform;
uniform mat3 normalMatrix;
out vec3 N;
out float S;
out vec2 contourDir;
out float localZ;
out vec3 localPosition;
out vec3 motionPosition;
flat out float backSurface;
void main(){
  vec4 moved=partTransform*vec4(position,1);gl_Position=mvp*moved;motionPosition=moved.xyz;N=normalize(normalMatrix*normal);S=side;
  float h=length(normal.xy);
  contourDir=h>0.000001?normal.xy/h:vec2(0);
  localZ=position.z;localPosition=position;
  backSurface=(side<0.1&&normal.z<0.0)?1.0:0.0;
}
)";
        const QByteArray shadowGLSL=R"(
uniform sampler2DShadow shadowDepth;
uniform float shadowRadius;
uniform int shadowSamples;
uniform vec3 shadowKernel[96];
uniform float shadowOpacity;
uniform vec3 shadowTint;
float shadowCoverage(vec3 clip,float bias){
    vec3 p=clip*.5+.5;
    // Border depth is 1; clamp the receiver beyond the caster bounds so
    // an empty light ray stays lit even for a distant backdrop.
    float z=min(p.z-bias,.999999);
    if(shadowRadius<=0.0)return z<=0.0?0.0:1.0-texture(shadowDepth,vec3(p.xy,z));
    // Receiver-plane depth correction: a sloped board must not shadow
    // itself merely because the soft kernel touches a different depth on
    // that same plane. Use local screen derivatives in light space.
    vec3 dx=dFdx(p),dy=dFdy(p);
    if(z<=0.0)return 0.0;
    float det=dx.x*dy.y-dx.y*dy.x;
    vec2 slope=vec2(0);
    if(abs(det)>1e-12){
        slope=vec2(dx.z*dy.y-dy.z*dx.y,dx.x*dy.z-dy.x*dx.z)/det;
        float mag=length(slope);
        if(mag>8.0)slope*=8.0/mag;
    }
    // A radially distributed Gaussian-weighted disk avoids stepped
    // rectangular bands. Offsets are fixed in light space, tile invariant.
    float sum=0.0,weight=0.0;
    for(int i=0;i<shadowSamples;++i){
        vec3 tap=shadowKernel[i];
        vec2 offset=tap.xy*shadowRadius;
        float reference=clamp(p.z+dot(slope,offset)-bias,0.0,.999999);
        sum+=tap.z*(1.0-texture(shadowDepth,vec3(p.xy+offset,reference)));
        weight+=tap.z;
    }
    return sum/max(weight,.00001);
}
)";
        const char *fs=R"(#version 330 core
in vec3 N;
in float S;
in vec2 contourDir;
in float localZ;
in vec3 localPosition;
in vec3 motionPosition;
uniform float animationOpacity;
uniform bool layeredMotion;
flat in float backSurface;
uniform mat3 normalMatrix;
uniform bool roundedBevel;
uniform float batchCentreZ;
uniform bool useSurfaceTextures;
uniform float bevelShoulder;
uniform float bevelHeight;
uniform float bevelRatio;
uniform vec3 base;
uniform vec3 flank;
uniform vec3 edgeColour;
uniform vec3 backColour;
uniform vec3 gradientEnd;
uniform vec3 localMin;
uniform vec3 localSpan;
uniform int finish;
uniform float roughness;
uniform float metalness;
uniform float reflections;
uniform float transmission;
uniform float indexOfRefraction;
uniform bool transparentOutput;
uniform bool reflectionPass;
uniform bool reflectionDepthOnly;
uniform vec3 reflectionYAxis;
uniform vec2 reflectionRange;
uniform float reflectionOpacity;
uniform float reflectionFade;
// BG_HELPER
uniform sampler2D textureFront;
uniform sampler2D textureBack;
uniform sampler2D textureBevel;
uniform sampler2D textureSide;
uniform vec4 textureTransform[4]; // tile size, rotation, X/Y offset
uniform vec4 textureSettings[4];  // enabled, bump, image H/W aspect, tint flag
uniform vec3 lightDirection[3];
uniform vec3 lightEnergy[3];
uniform float ambient;
uniform bool shadowsEnabled;
uniform mat4 shadowMatrix;
uniform vec3 shadowDirection;
// SHADOW_HELPER
// AO_HELPER
out vec4 FragColor;
float softBand(float x,float center,float width){
    float d=(x-center)/width;return exp(-d*d);
}
// Procedural studio softboxes, independent of object zoom and output size.
// View-space reflection directions give rounded edges real moving highlights;
// a broad height falloff across the artwork simulates large studio panels.
float studio(vec3 r,vec3 uv,vec3 dir,vec3 reference){
    // Moving the light shifts the reflection bands and softbox direction.
    vec3 delta=dir-reference;
    float t=clamp(uv.y*.73+.13+r.y*.24+r.x*.12+dot(delta,vec3(.20,.24,.10)),0.0,1.0);
    float broad=softBand(t,.76,.16);
    float lower=softBand(t,.23,.10);
    float stripe=softBand(t,.46,.025);
    float rim=softBand(t,.94,.038);
    vec3 box=vec3(-.65,.35,.7)+delta*.55;
    float sidePanel=pow(max(dot(r,normalize(box)),0.0),22.0);
    return .12+.95*broad+.60*lower+.70*stripe+.65*rim+.65*sidePanel;
}
// A roughness-filtered studio environment. Direction comes from the
// reflected/refracted ray, with original procedural softbox illumination.
float filteredStudio(vec3 r,vec3 uv,vec3 l,vec3 ref,float rough){
    float detailed=studio(r,uv,l,ref);
    float broad=.18+.85*softBand(r.y+.2*r.x,.3,.85)+.22*max(dot(r,l),0.0);
    return mix(detailed,broad,smoothstep(.08,1.0,rough));
}
float ggx(float ndh,float rough){
    float a2=pow(max(rough,.075),4.0);
    float d=ndh*ndh*(a2-1.0)+1.0;
    return a2/max(3.14159*d*d,.00001);
}
vec2 textureUV(int index,vec2 uv){
    vec4 t=textureTransform[index];
    float c=cos(t.y),s=sin(t.y);
    uv=mat2(c,s,-s,c)*(uv-vec2(.5))/max(t.x,.1);
    uv.x*=textureSettings[index].z;
    return uv+vec2(.5)+t.zw;
}
vec4 tile(int index, vec2 coordinates){
    vec2 uv=textureUV(index,coordinates);
    // Fixed sampler branches keep the shader portable to GLSL 3.30.
    if(index==0)return texture(textureFront,uv);
    if(index==1)return texture(textureBack,uv);
    if(index==2)return texture(textureBevel,uv);
    return texture(textureSide,uv);
}
vec4 surfaceTile(int index,vec3 localNormal){
    vec3 p=(localPosition-localMin)/max(localSpan.y,.00001);
    if(index==0)return tile(index,p.xy);
    if(index==1)return tile(index,vec2(-p.x,p.y));
    // Smooth object-space triplanar blending on curved bevels and walls.
    vec3 w=pow(abs(localNormal),vec3(4.0));w/=max(w.x+w.y+w.z,.00001);
    return tile(index,p.zy)*w.x+tile(index,p.xz)*w.y+tile(index,p.xy)*w.z;
}
vec3 perturbedNormal(vec3 n, float height, float strength){
    vec3 pos=normalMatrix*localPosition;
    vec3 dx=dFdx(pos),dy=dFdy(pos),r1=cross(dy,n),r2=cross(n,dx);
    float det=dot(dx,r1);
    if(abs(det)<1e-12)return n;
    vec3 grad=sign(det)*(r1*dFdx(height)+r2*dFdy(height))/abs(det);
    grad*=strength*max(localSpan.y,.00001)*.012;
    // The cap prevents a tiny texel, silhouette derivative or sharp edge
    // from flipping a normal; bump changes lighting, not the mesh.
    float mag=length(grad);
    if(mag>2.0)grad*=2.0/mag;
    return normalize(n-grad);
}
void main(){
if(reflectionDepthOnly){FragColor=vec4(0);return;}
vec3 n=normalize(N);
// The rounded profile is a quarter-ellipse. Evaluate its normal from
// the interpolated local height per fragment instead of interpolating
// angles across thin ring triangles; this keeps highlights continuous.
if(roundedBevel&&S>0.2&&S<0.8&&length(contourDir)>0.000001){
    float relativeZ=localZ-batchCentreZ;
    float h=clamp((abs(relativeZ)-bevelShoulder)/bevelHeight,0.0,1.0);
    vec2 d=normalize(contourDir);
    vec3 localN=normalize(vec3(d*bevelRatio*sqrt(max(0.0,1.0-h*h)),sign(relativeZ)*h));
    n=normalize(normalMatrix*localN);
}
vec3 diffuse=S>0.8?flank:(S>0.2?edgeColour:(backSurface>0.5?backColour:base));
int textureIndex=S>0.8?3:(S>0.2?2:(backSurface>0.5?1:0));
vec4 texel=vec4(0);
if(useSurfaceTextures&&textureSettings[textureIndex].x>.5){
    vec3 localNormal=normalize(transpose(normalMatrix)*n);
    texel=surfaceTile(textureIndex,localNormal);
    diffuse=mix(diffuse,textureSettings[textureIndex].w>.5?diffuse*texel.rgb:texel.rgb,texel.a);
    float bump=textureSettings[textureIndex].y;
    if(bump>0.0){
        float height=dot(texel.rgb,vec3(.2126,.7152,.0722))*texel.a;
        n=perturbedNormal(n,height,bump);
    }
}
vec3 direct=vec3(0),spec=vec3(0),energy=vec3(0);
for(int i=0;i<3;++i){
    vec3 l=lightDirection[i],e=lightEnergy[i];
    direct+=e*max(dot(n,l),0.0);
    vec3 h=l+vec3(0,0,1);
    if(length(h)>0.00001)spec+=e*pow(max(dot(n,normalize(h)),0.0),28.0)*(i==0?.384615:.15);
    energy+=e;
}
vec3 c=diffuse*(vec3(ambient)+direct)+spec;
float alpha=1.0;
if(finish!=0){
    vec3 uv=clamp((localPosition-localMin)/max(localSpan,vec3(.00001)),0.0,1.0);
    vec3 r=reflect(vec3(0,0,-1),n);
    vec3 env=vec3(0),glint=vec3(0);
    vec3 refs[3]=vec3[3](normalize(vec3(-.5,.9,1.8)),normalize(vec3(1,-.4,.8)),normalize(vec3(.46,.60,-.65)));
    for(int i=0;i<3;++i){
        vec3 l=lightDirection[i],e=lightEnergy[i];
        env+=e*studio(r,uv,l,refs[i])/0.90;
        glint+=e*pow(max(dot(r,l),0.0),65.0)*.80;
    }
    float fresnel=pow(1.0-abs(n.z),2.1);
    bool frontFace=S<0.2&&backSurface<0.5;
    if(finish==1){
        vec3 tint=diffuse;
        c=tint*(vec3(ambient*.25)+env*.92)+glint+spec*.48;
        c+=mix(tint,vec3(1),.48)*fresnel*.17*energy/.90;
    }else if(finish==2){
        if(frontFace){
            vec3 gradient=mix(gradientEnd,base,smoothstep(0.0,1.0,uv.y));
            diffuse=mix(gradient,textureSettings[textureIndex].w>.5?gradient*texel.rgb:texel.rgb,texel.a);
        }
        c=diffuse*(vec3(ambient*1.636)+direct*.91)+spec*.64;
    }else if(finish==3){
        float phase=6.2831853*(r.x*.72+r.y*.54+uv.y*.42+uv.x*.18);
        vec3 spectral=.5+.5*cos(phase+vec3(0.0,2.0944,4.1888));
        float edge=S>.2?(.48+.52*fresnel):(.09+.55*fresnel);
        vec3 reflection=clamp(env*.68,0.0,1.4);
        c=diffuse*(vec3(ambient*.91)+direct*.56)+spectral*reflection*edge+diffuse*reflection*.55+glint;
    }else if(finish==5){
        if(S<0.2){
            // Low gloss satin faces remain solid gold without mirror stripes.
            c=diffuse*(vec3(ambient)+direct*.83)+spec*.04;
        }else{
            // Polished bronze bevel and walls respond to the real light
            // directions and colour, with broad highlights on curved edges.
            vec3 reflected=vec3(0);
            for(int i=0;i<3;++i){
                vec3 l=lightDirection[i],e=lightEnergy[i];
                float a=max(dot(r,l),0.0);
                reflected+=e*(.08+.78*pow(a,3.0)+1.48*pow(a,14.0));
            }
            c=diffuse*(vec3(ambient*.42)+direct*.54+reflected*.70)
                +mix(diffuse,vec3(1),.73)*reflected*.39+spec*.45;
        }
    }else if(finish>=7){
        // These new materials leave all seven legacy shader branches intact.
        // The studio is analytic, not an external HDR image. Use the actual
        // normal and reflection direction, including the curved extrusion.
        vec3 v=vec3(0,0,1);
        vec3 normalView=dot(n,v)<0.0?-n:n;
        vec3 reflected=reflect(-v,normalView);
        float ndv=clamp(dot(normalView,v),0.0,1.0);
        float rough=clamp(roughness,.035,1.0);
        vec3 tint=diffuse;
        if(finish==7)tint=mix(vec3(1.0,.69,.23),diffuse,.10);
        if(finish==8)tint=mix(vec3(.91,.94,.97),diffuse,.08);
        if(finish==9)tint=mix(vec3(.74,.80,.88),diffuse,.04);
        if(finish>=7&&finish<=9)tint=mix(tint,tint*mix(vec3(.18),vec3(1),texel.rgb),texel.a);
        if(finish==10){
            // Directional reflection broadening and antialiased fine grooves.
            rough=max(rough,.25);
            vec3 axis=normalize(normalMatrix*vec3(1,0,0));
            reflected=normalize(reflected+axis*dot(reflected,axis)*(.40+.45*rough));
            float grainCoordinate=localPosition.y*720.0;
            float fade=1.0-smoothstep(.45,2.4,fwidth(grainCoordinate));
            tint*=1.0+.045*sin(grainCoordinate)*fade;
        }
        vec3 f0=mix(vec3(.04),tint,metalness);
        vec3 F=f0+(1.0-f0)*pow(1.0-ndv,5.0);
        vec3 reflectedEnergy=vec3(0),highlights=vec3(0),through=vec3(0);
        vec3 refracted=refract(-v,normalView,1.0/indexOfRefraction);
        float dielectric=pow((indexOfRefraction-1.0)/(indexOfRefraction+1.0),2.0);
        float glassF=dielectric+(1.0-dielectric)*pow(1.0-ndv,5.0);
        for(int i=0;i<3;++i){
            vec3 l=lightDirection[i],e=lightEnergy[i];
            reflectedEnergy+=e*filteredStudio(reflected,uv,l,refs[i],rough);
            vec3 h=l+v;
            if(length(h)>.00001){
                float ndh=max(dot(normalView,normalize(h)),0.0);
                highlights+=e*min(ggx(ndh,rough),8.0)*max(dot(normalView,l),0.0)*.13;
            }
            if(finish==11){
                // Snell-law direction through the single visible interface;
                // sample the opposite hemisphere of the studio environment.
                through+=e*filteredStudio(-refracted,uv,l,refs[i],rough);
            }
        }
        if(finish==11){
            // A depth-tested nearest interface avoids draw-order dependent
            // blending for overlapping text triangles. Export RGB is written
            // premultiplied with partial alpha, exactly once per pixel.
            vec3 glassTint=mix(vec3(1),diffuse,.30);
            alpha=clamp(1.0-transmission*(1.0-glassF),.04,1.0);
            c=glassTint*(vec3(ambient*.22)+direct*.20*(1.0-transmission)+
                through*.26*transmission)+reflections*(reflectedEnergy*(.20+.80*glassF)+highlights);
        }else{
            vec3 matte=tint*(vec3(ambient)+direct)*(.82*(1.0-metalness));
            c=matte+(F*reflectedEnergy*.95+F*highlights)*reflections+tint*ambient*.18;
        }
        // Gentle compression retains bright highlight detail.
        c=max(c,vec3(0));c=c/(vec3(.72)+c*.55);
    }else if(finish==6){
        // Matte surfaces intentionally suppress specular reflections.
        c=diffuse*(vec3(ambient)+direct*.94)+spec*.025;
    }else{
        if(frontFace){
            vec3 gradient=mix(gradientEnd,base,smoothstep(0.0,1.0,uv.y));
            diffuse=mix(gradient,textureSettings[textureIndex].w>.5?gradient*texel.rgb:texel.rgb,texel.a);
        }
        c=diffuse*(vec3(ambient*1.27)+direct*.89)+spec*.92+env*.13;
        c+=energy*fresnel*.14/.90;
    }
}
c=clamp(c,0.0,1.0);
// The depth/normal contact estimate is independent of the directional
// light, background, alpha and the decorative mirror. It only darkens RGB.
if(aoEnabled)c*=1.0-contactOcclusion(motionPosition);
if(shadowsEnabled){
    vec3 lightClip=(shadowMatrix*vec4(motionPosition,1.0)).xyz;
    // Slope bias limits self-shadowing artifacts along shallow bevels.
    float bias=.00035+.0011*(1.0-max(dot(normalize(N),shadowDirection),0.0));
    float amount=shadowCoverage(lightClip,bias)*shadowOpacity;
    c=mix(c,c*.25+shadowTint*.55,amount);
}
alpha*=animationOpacity;
if(reflectionPass){
    // A single premultiplied reflection contribution per visible sample.
    // Fade from the bottom of the original object towards its top.
    float t=clamp((dot(reflectionYAxis,motionPosition)-reflectionRange.x)/reflectionRange.y,0.0,1.0);
    float fade=mix(1.0,pow(max(0.0,1.0-t),1.35),reflectionFade);
    alpha*=reflectionOpacity*fade;
    FragColor=vec4(c*alpha,alpha);
}else if(transparentOutput||layeredMotion)FragColor=vec4(c*alpha,alpha);
else FragColor=vec4(mix(canvasColour(),c,alpha),1.0);
}
)";
        if(!program.addShaderFromSourceCode(QOpenGLShader::Vertex,vs) ||
           !program.addShaderFromSourceCode(QOpenGLShader::Fragment,QByteArray(fs).replace("// SHADOW_HELPER",shadowGLSL).replace("// AO_HELPER",AmbientOcclusionRenderer::materialGLSL()).replace("// BG_HELPER",backgroundGLSL())) || !program.link()){
            failure=program.log();return;
        }
        const char *depthVS=R"(#version 330 core
layout(location=0) in vec3 position;
uniform mat4 shadowMatrix;
void main(){gl_Position=shadowMatrix*vec4(position,1.0);}
)";
        const char *depthFS="#version 330 core\nvoid main(){}";
        const char *backdropVS=R"(#version 330 core
out vec2 ndc;
void main(){ndc=vec2((gl_VertexID==1)?3.0:-1.0,(gl_VertexID==2)?3.0:-1.0);gl_Position=vec4(ndc,0.0,1.0);}
)";
        const QByteArray backdropFS=QByteArray(R"(#version 330 core
in vec2 ndc;
uniform mat4 inverseProjection;
uniform mat4 receiverMatrix;
uniform float receiverZ;
uniform bool transparentOutput;
// BG_HELPER
out vec4 FragColor;
// SHADOW_HELPER
void main(){
  vec4 h=inverseProjection*vec4(ndc,0.0,1.0);
  vec3 p=h.xyz/max(h.w,0.00001);p.z=receiverZ;
  float a=shadowCoverage((receiverMatrix*vec4(p,1.0)).xyz,.0002)*shadowOpacity;
  FragColor=transparentOutput?vec4(shadowTint*a,a):vec4(mix(canvasColour(),shadowTint,a),1.0);
}
)").replace("// SHADOW_HELPER",shadowGLSL).replace("// BG_HELPER",backgroundGLSL());
        if(!depthProgram.addShaderFromSourceCode(QOpenGLShader::Vertex,depthVS)||
           !depthProgram.addShaderFromSourceCode(QOpenGLShader::Fragment,depthFS)||!depthProgram.link()||
           !backdropProgram.addShaderFromSourceCode(QOpenGLShader::Vertex,backdropVS)||
           !backdropProgram.addShaderFromSourceCode(QOpenGLShader::Fragment,backdropFS)||!backdropProgram.link()){
            failure=depthProgram.log()+backdropProgram.log();return;
        }
        const QByteArray bgFS=QByteArray("#version 330 core\nout vec4 FragColor;\n")+backgroundGLSL()+"\nvoid main(){FragColor=vec4(canvasColour(),1.0);}";
        if(!backgroundProgram.addShaderFromSourceCode(QOpenGLShader::Vertex,backdropVS)||
           !backgroundProgram.addShaderFromSourceCode(QOpenGLShader::Fragment,bgFS)||!backgroundProgram.link()){
            failure=backgroundProgram.log();return;
        }
        QString aoError;if(!ambientOcclusion.initialize(aoError))qWarning()<<"Ambient occlusion unavailable:"<<aoError;
        if(!vao.create() || !buffer.create()){failure="Could not allocate OpenGL buffers";return;}
        glGenTextures(2*TextureCount,textureIds.data());
        for(int i=0;i<2*TextureCount;++i){
            glActiveTexture(GL_TEXTURE0+(i%TextureCount));glBindTexture(GL_TEXTURE_2D,textureIds[size_t(i)]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            const unsigned char white[]={255,255,255,255};
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,white);
            glGenerateMipmap(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,0);
        }
        glActiveTexture(GL_TEXTURE0);
        ready=true;dirty=true;glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    }
    void paintGL() override {
        if(!ready)return;
        if(dirty){
            previewProblem.clear();
            try{
                if(!uploadMesh(buffer,geometry,cached,text,font,true,motionSample.grouped?animationScope(motionSample.local):MotionScope::Artwork)){
                    cached=SceneGeometry{};previewProblem="Unable to upload preview mesh. Reduce mesh quality or simplify the artwork.";
                }else if(cached.count>0)++counters.previewUploads;
            }catch(const std::bad_alloc &){
                cached=SceneGeometry{};previewProblem="Insufficient memory for preview mesh. Reduce mesh quality or simplify the artwork.";
            }
            if(!previewProblem.isEmpty())qWarning()<<previewProblem;
            dirty=false;
            emit geometryChanged(cached.effectiveWidth,cached.count,int(cached.quality),int(cached.outlineVertices));
        }
        const qreal dpr=devicePixelRatioF();
        const auto draws=motionDraws(cached,motionSample);
        const auto rig=animatedLighting(lighting,motionSample);
        const auto mapScene=motionMapScene(cached,draws);
        if(!prepareShadowMap(buffer,mapScene,renderAngles(),rig.shadows,1024,draws))
            qWarning()<<"Shadow framebuffer unavailable; showing unshadowed preview";
        if(!ambientOcclusion.prepare(buffer,mapScene.count,mapScene.minCorner,mapScene.maxCorner,renderAngles(),mapScene.version,rig.occlusion,1024,draws))
            qWarning()<<"Ambient occlusion buffers unavailable; showing unoccluded preview";
        auto bg=backdrop;
        if(!prepareBackground(bg)){
            bg.mode=BackgroundMode::Solid;qWarning()<<"Background image unavailable; using solid preview";
        }
        drawScene(buffer,cached,geometry,QSize(qRound(width()*dpr),qRound(height()*dpr)),zoom,false,motionReference(fitReference),renderAngles(),look(),rig,panOffset,bg,{},{},motionSample,draws);
        if(textOverlay&&showTextCursor)textOverlay->update();
    }
    void resizeEvent(QResizeEvent *e) override{
        QOpenGLWidget::resizeEvent(e);
        if(textOverlay){textOverlay->setGeometry(rect());textOverlay->update();}
        if(lightOverlay){lightOverlay->setGeometry(rect());lightOverlay->raise();}
    }
    void mousePressEvent(QMouseEvent *e) override {
        if(dragButton!=Qt::NoButton){e->accept();return;}
        last=e->position();
        const bool pan=e->button()==Qt::MiddleButton||e->button()==Qt::RightButton||
            (e->button()==Qt::LeftButton&&e->modifiers().testFlag(Qt::ControlModifier));
        if(pan){
            dragButton=e->button();dragMode=DragMode::Pan;setCursor(Qt::ClosedHandCursor);e->accept();return;
        }
        if(e->button()==Qt::LeftButton&&showLightHandles){
            int hit=-1;double dist=25;
            for(int i=0;i<3;++i){
                const auto v=e->position()-lightHandlePosition(i);const double d=std::hypot(v.x(),v.y());
                if(d<dist){dist=d;hit=i;}
            }
            if(hit>=0){
                selectedLight=dragLight=hit;dragRear=lighting.lights[size_t(hit)].direction().z()<0;
                dragMode=DragMode::Light;dragButton=Qt::LeftButton;
                emit lightSelected(hit);refreshLights();e->accept();return;
            }
        }
        if(e->button()==Qt::LeftButton&&showTextCursor){
            const int hit=pickTextPosition(e->position(),false,false);
            if(hit>=0){
                dragMode=DragMode::Text;dragButton=Qt::LeftButton;setCursor(Qt::IBeamCursor);setFocus(Qt::MouseFocusReason);
                emit textPositionPicked(hit,e->modifiers().testFlag(Qt::ShiftModifier),false);
                e->accept();return;
            }
        }
        if(e->button()==Qt::LeftButton){dragMode=DragMode::Orbit;dragButton=Qt::LeftButton;e->accept();return;}
        QOpenGLWidget::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(dragButton==Qt::NoButton||!e->buttons().testFlag(dragButton)){
            if(dragButton!=Qt::NoButton)endDrag();
            QOpenGLWidget::mouseMoveEvent(e);return;
        }
        const auto delta=e->position()-last;
        last=e->position();
        const bool fine=e->modifiers().testFlag(Qt::ShiftModifier);
        if(dragMode==DragMode::Light){
            if(dragLight>=0&&showLightHandles){
                const auto v=(e->position()-lightCenter())/lightRadius();
                float sx=float(v.x()),sy=float(-v.y());
                const float d=std::hypot(sx,sy);
                if(d>.999f){sx*=.999f/d;sy*=.999f/d;}
                const bool rear=dragRear!=bool(e->modifiers()&Qt::ShiftModifier);
                const float sz=std::sqrt(std::max(0.f,1.f-sx*sx-sy*sy))*(rear?-1.f:1.f);
                lighting.lights[size_t(dragLight)].setDirection({sx,sy,sz});
                emit lightingChanged();refreshLights();
            }
        }else if(dragMode==DragMode::Text){
            const int hit=pickTextPosition(e->position(),true,false);
            if(hit>=0)emit textPositionPicked(hit,true,false);
        }else if(dragMode==DragMode::Orbit){
            const float speed=fine?.025f:.25f;
            rx=std::remainder(rx+float(delta.y())*speed,360.f);
            ry=std::remainder(ry+float(delta.x())*speed,360.f);
            emit orientationChanged();update();
        }else if(dragMode==DragMode::Pan){
            const double speed=fine?.1:1.;
            setPanOffset(panOffset+QPointF(delta.x()*speed/std::max(1,width()),delta.y()*speed/std::max(1,height())));
        }
        e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if(e->button()==dragButton){endDrag();e->accept();return;}
        QOpenGLWidget::mouseReleaseEvent(e);
    }
    void mouseDoubleClickEvent(QMouseEvent *e)override{
        if(showTextCursor&&e->button()==Qt::LeftButton&&!e->modifiers().testFlag(Qt::ControlModifier)){
            const int hit=pickTextPosition(e->position(),false,true);
            if(hit>=0){endDrag();setFocus(Qt::MouseFocusReason);emit textPositionPicked(hit,false,true);e->accept();return;}
        }
        QOpenGLWidget::mouseDoubleClickEvent(e);
    }
    void keyPressEvent(QKeyEvent *e)override{
        // The original QTextEdit remains the single source of truth for
        // styled text, grapheme navigation, clipboard and keyboard edits.
        if(showTextCursor&&e->key()!=Qt::Key_Tab&&e->key()!=Qt::Key_Backtab){
            emit canvasTextKey(e);if(e->isAccepted())return;
        }
        QOpenGLWidget::keyPressEvent(e);
    }
    void wheelEvent(QWheelEvent *e) override {
        zoom=std::clamp(zoom*std::pow(1.0015f,float(e->angleDelta().y())),.3f,4.f);
        emit orientationChanged();update();e->accept();
    }
private:
    LightOverlay *lightOverlay=nullptr,*textOverlay=nullptr;
    bool showTextCursor=false;
    int textAnchor=0,textPosition=0;
    int dragLight=-1;
    bool dragRear=false;
    enum class DragMode { None, Orbit, Pan, Light, Text };
    DragMode dragMode=DragMode::None;
    Qt::MouseButton dragButton=Qt::NoButton;
    QPointF panOffset; // fraction of canvas width/height, positive right/down
    void endDrag(){dragMode=DragMode::None;dragButton=Qt::NoButton;dragLight=-1;unsetCursor();}
    QPointF lightCenter()const{return QPointF(width()*.5,height()*.5);}
    qreal lightRadius()const{return std::max(20.,std::min(width()*.43,height()*.43));}
    void paintLightHandles(QPainter &painter){
        // A transparent native child widget is composited over the GL view.
        // It never paints into the artwork's framebuffer.
        if(!showLightHandles)return;
        painter.setRenderHint(QPainter::Antialiasing);
        const QPointF center=lightCenter();const qreal radius=lightRadius();
        painter.setPen(QPen(QColor(130,170,185,75),1,Qt::DashLine));
        painter.setBrush(Qt::NoBrush);painter.drawEllipse(center,radius,radius);
        // Draw the selected handle last, so it remains available when lights overlap.
        for(int n=0;n<3;++n){
            const int i=(selectedLight+1+n)%3;
            const auto &light=lighting.lights[size_t(i)];
            const auto pos=lightHandlePosition(i);
            const bool rear=light.direction().z()<0,active=i==selectedLight;
            const QColor tint=light.enabled?light.colour:QColor("#83929c");
            QColor outline=active?QColor("#44e2ed"):tint;
            QPointF toward=center-pos;const qreal len=std::hypot(toward.x(),toward.y());
            if(len>1)toward/=len;else toward=QPointF(0,1);
            const QPointF tip=pos+toward*43,base=tip-toward*12,perp(-toward.y(),toward.x());
            // Contrast border prevents a white/yellow light vanishing on bright text.
            painter.setPen(QPen(QColor("#10161d"),6,Qt::SolidLine,Qt::RoundCap));
            painter.drawLine(pos+toward*13,tip);
            painter.setPen(QPen(tint,2.5,rear?Qt::DashLine:Qt::SolidLine,Qt::RoundCap));
            painter.drawLine(pos+toward*13,base);
            painter.setBrush(tint);painter.setPen(QPen(QColor("#10161d"),1));
            painter.drawPolygon(QPolygonF({tip,base+perp*6,base-perp*6}));
            painter.setBrush(QColor("#19232d"));painter.setPen(QPen(outline,active?3:2,rear?Qt::DashLine:Qt::SolidLine));
            painter.drawEllipse(pos,14,14);
            painter.setPen(tint);
            painter.drawText(QRectF(pos.x()-14,pos.y()-14,28,28),Qt::AlignCenter,QString::number(i+1));
        }
    }
    struct SceneGeometry{
        quint64 version=0;
        int count=0;
        float effectiveWidth=0;
        MeshQuality quality=MeshQuality::High;
        size_t outlineVertices=0;
        std::vector<MeshBatch> batches;
        std::vector<TextCursorCell> cursorCells;
        MotionScope scope=MotionScope::Artwork;
        int motionGroups=0;
        std::vector<std::pair<QVector3D,QVector3D>> batchBounds;
        QVector3D minCorner{-1,-1,-.5f},maxCorner{1,1,.5f};
    };
    static LightingRig animatedLighting(LightingRig rig,const AnimationSample &s){
        if(s.lightSweep!=0)rig.lights[0].azimuth=std::clamp(rig.lights[0].azimuth+90*s.lightSweep,-180.f,180.f);
        if(s.hue!=0)rig.lights[0].colour=QColor::fromHsvF(std::fmod(s.hue,1.f),.70,1.);
        for(const auto &p:s.timelinePoses)if(p.target==TrackTarget::Light&&p.index>=0&&p.index<3){
            auto &light=rig.lights[size_t(p.index)];light.azimuth=std::remainder(light.azimuth+p.angles.y(),360.f);
            light.elevation=std::clamp(light.elevation+p.angles.x(),-90.f,90.f);
            light.intensity=p.intensity;light.colour=p.colour;light.enabled=p.intensity>0;
        }
        const auto *whole=findTimelinePose(s,TrackTarget::Artwork);
        rig.shadows.opacity=qRound(rig.shadows.opacity*s.opacity*(whole?whole->opacity:1.f));
        return rig;
    }
    static QVector<MotionDraw> motionDraws(const SceneGeometry &s,const AnimationSample &sample){
        QVector<MotionDraw> draws;
        if(!sample.grouped)return draws;
        if(sample.local.mode==MotionMode::Timeline&&std::none_of(sample.timelinePoses.begin(),sample.timelinePoses.end(),[](const auto &p){return p.target!=TrackTarget::Camera&&p.target!=TrackTarget::Light;}))return draws;
        int batchIndex=0;
        for(const auto &batch:s.batches){
            MotionDraw d;d.first=int(batch.first);d.count=int(batch.count);
            if(sample.local.mode==MotionMode::Timeline){
                auto add=[&](TrackTarget target,int index,QVector3D pivot){
                    if(index<0)return;
                    if(const auto *p=findTimelinePose(sample,target,index)){d.transform*=timelineTransform(*p,pivot);d.opacity*=p->opacity;}
                };
                add(TrackTarget::Artwork,0,{});
                if(batch.support){
                    const auto &bounds=s.batchBounds[size_t(batchIndex)];
                    add(TrackTarget::Support,0,(bounds.first+bounds.second)*.5f);
                }else{
                    add(TrackTarget::Lettering,0,{});
                    add(TrackTarget::Line,batch.motionLine,batch.linePivot);
                    add(TrackTarget::Word,batch.motionWord,batch.wordPivot);
                    add(TrackTarget::Character,batch.motionGroup,batch.motionPivot);
                }
            }else{
                auto part=groupAnimationSample(sample,batch.motionGroup,s.motionGroups);
                d.transform=groupAnimationTransform(part,batch.motionPivot,.38f);d.opacity=part.opacity;
            }
            d.visible=d.opacity>.0001f;draws.append(d);++batchIndex;
        }
        return draws;
    }
    SceneGeometry motionMapScene(const SceneGeometry &base,const QVector<MotionDraw> &draws){
        SceneGeometry s;s.count=base.count;s.version=draws.isEmpty()?base.version:++geometryVersion;
        s.minCorner=base.minCorner;s.maxCorner=base.maxCorner;
        for(int i=0;i<draws.size();++i)if(draws[i].visible){
            const auto &b=base.batchBounds[size_t(i)];
            for(int k=0;k<8;++k){
                const auto v=draws[i].transform.map(QVector3D(k&1?b.first.x():b.second.x(),k&2?b.first.y():b.second.y(),k&4?b.first.z():b.second.z()));
                for(int c=0;c<3;++c){s.minCorner[c]=std::min(s.minCorner[c],v[c]);s.maxCorner[c]=std::max(s.maxCorner[c],v[c]);}
            }
        }
        return s;
    }
    struct ScreenCell {
        int start=0,end=0;
        QLineF leading,trailing;
        QPolygonF polygon;
    };
    std::vector<ScreenCell> projectedTextCells()const{
        std::vector<ScreenCell> cells;
        if(motionSample.grouped||dirty||cached.cursorCells.empty()||width()<=0||height()<=0)return cells;
        const qreal dpr=devicePixelRatioF();
        const auto frame=makeCameraFrame(cached.minCorner,cached.maxCorner,renderAngles(),motionReference(fitReference),
            QSize(qRound(width()*dpr),qRound(height()*dpr)),zoom,panOffset,lighting.reflection);
        const float face=frame.model.mapVector(QVector3D(0,0,1)).z();
        // Edge-on projected cells collapse; leave the artwork orbitable.
        // Text on a solid board/button is not editable from its hidden rear.
        if(std::abs(face)<.075f||(face<0&&(geometry.design.mode==DesignMode::Board||geometry.design.mode==DesignMode::Button)))return cells;
        const auto mvp=animationProjection(motionSample)*frame.projection*frame.model;
        const auto letteringMatrix=geometry.lettering.matrix();
        auto point=[&](float x,float y,float z){
            const auto p=letteringMatrix.map(QPointF(x,y));
            const auto ndc=mvp.map(QVector3D(float(p.x()),float(p.y()),z));
            return QPointF((ndc.x()+1)*width()*.5,(1-ndc.y())*height()*.5);
        };
        cells.reserve(cached.cursorCells.size());
        for(const auto &cell:cached.cursorCells){
            const float z=face>=0?cell.frontZ:cell.backZ;
            const auto lt=point(cell.x0,cell.top,z),lb=point(cell.x0,cell.bottom,z);
            const auto rt=point(cell.x1,cell.top,z),rb=point(cell.x1,cell.bottom,z);
            cells.push_back({cell.start,cell.end,QLineF(lt,lb),QLineF(rt,rb),QPolygonF({lt,rt,rb,lb})});
        }
        return cells;
    }
    static qreal segmentDistance(const QPointF &p,const QLineF &line){
        const auto delta=line.p2()-line.p1();
        const qreal len=QPointF::dotProduct(delta,delta);
        const qreal t=len>0?std::clamp(QPointF::dotProduct(p-line.p1(),delta)/len,0.,1.):0.;
        const QPointF gap=p-(line.p1()+t*delta);
        return std::hypot(gap.x(),gap.y());
    }
    QLineF cursorSegment(int position)const{
        const auto cells=projectedTextCells();
        for(const auto &cell:cells)if(cell.start==position)return cell.leading;
        for(const auto &cell:cells)if(cell.end==position)return cell.trailing;
        for(const auto &cell:cells)if(cell.start<position&&position<cell.end)return cell.leading;
        return {};
    }
    int pickTextPosition(const QPointF &point,bool clamp,bool word)const{
        const auto cells=projectedTextCells();
        int hit=-1;double best=std::numeric_limits<double>::infinity();
        for(const auto &cell:cells){
            const auto a=segmentDistance(point,cell.leading),b=segmentDistance(point,cell.trailing);
            const bool inside=cell.polygon.containsPoint(point,Qt::OddEvenFill);
            const qreal edge=std::min({a,b,segmentDistance(point,QLineF(cell.leading.p1(),cell.trailing.p1())),
                segmentDistance(point,QLineF(cell.leading.p2(),cell.trailing.p2()))});
            if(!clamp&&!inside&&edge>10.)continue;
            // Prefer the closest interior or boundary. Midpoint distance
            // disambiguates overlapping line cells without changing caret order.
            const auto mid=(cell.leading.center()+cell.trailing.center())*.5;
            const auto delta=point-mid;
            const double score=(inside?0.:edge)+.0001*QPointF::dotProduct(delta,delta)/(1.+QPointF::dotProduct(delta,delta));
            if(score<best){best=score;hit=word?cell.start:(a<=b?cell.start:cell.end);}
        }
        return hit;
    }
    void paintTextCursor(QPainter &p){
        if(!showTextCursor)return;
        const auto cells=projectedTextCells();if(cells.empty())return;
        p.setRenderHint(QPainter::Antialiasing);
        const int from=std::min(textAnchor,textPosition),to=std::max(textAnchor,textPosition);
        if(from!=to){
            // A translucent, original editor-only highlight follows the
            // shaped front plane, while leaving the material visible.
            p.setPen(Qt::NoPen);p.setBrush(QColor(52,178,224,76));
            for(const auto &cell:cells)if(cell.start<to&&cell.end>from)p.drawPolygon(cell.polygon);
            p.setPen(QPen(QColor(68,220,244,230),2,Qt::SolidLine,Qt::RoundCap));
            for(const auto &cell:cells)if(cell.start<to&&cell.end>from)p.drawLine(cell.leading.p2(),cell.trailing.p2());
        }
        QLineF caret;
        for(const auto &cell:cells)if(cell.start==textPosition){caret=cell.leading;break;}
        if(caret.isNull())for(const auto &cell:cells)if(cell.end==textPosition){caret=cell.trailing;break;}
        if(caret.isNull())for(const auto &cell:cells)if(cell.start<textPosition&&textPosition<cell.end){caret=cell.leading;break;}
        if(!caret.isNull()){
            p.setPen(QPen(QColor(9,16,23,210),5,Qt::SolidLine,Qt::RoundCap));p.drawLine(caret);
            p.setPen(QPen(QColor("#e2fbff"),2.5,Qt::SolidLine,Qt::RoundCap));p.drawLine(caret);
        }
    }
    QOpenGLShaderProgram program,depthProgram,backdropProgram,backgroundProgram;
    GLuint backgroundTexture=0;
    QByteArray backgroundDigest;
    bool prepareBackground(const BackgroundSettings &bg){
        if(bg.mode!=BackgroundMode::Image||bg.image.image.isNull())return true;
        if(backgroundTexture&&backgroundDigest==bg.image.digest)return true;
        const auto &im=bg.image.image;GLint maxSize=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxSize);
        if(im.width()>maxSize||im.height()>maxSize)return false;
        if(!backgroundTexture)glGenTextures(1,&backgroundTexture);
        glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,backgroundTexture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        auto pixels=im.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);
        for(int i=0;i<16&&glGetError()!=GL_NO_ERROR;++i){}
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,pixels.width(),pixels.height(),0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.constBits());
        glGenerateMipmap(GL_TEXTURE_2D);
        const bool ok=glGetError()==GL_NO_ERROR;
        glBindTexture(GL_TEXTURE_2D,0);glActiveTexture(GL_TEXTURE0);
        backgroundDigest=ok?bg.image.digest:QByteArray{};return ok;
    }
    void bindBackground(QOpenGLShaderProgram &shader,const BackgroundSettings &bg,const QColor &primary,QSize pixels,QSize fullOutput,QRect tile,bool transparent){
        auto rgb=[](const QColor &c){return QVector3D(c.redF(),c.greenF(),c.blueF());};
        const QSize full=fullOutput.isValid()?fullOutput:pixels;
        const QRect area=tile.isValid()?tile:QRect(QPoint(),full);
        const bool picture=!transparent&&bg.mode==BackgroundMode::Image&&bg.image.active()&&backgroundTexture&&backgroundDigest==bg.image.digest;
        const int mode=transparent?0:bg.mode==BackgroundMode::Image&&!picture?0:int(bg.mode);
        shader.setUniformValue("bgMode",mode);
        shader.setUniformValue("background",rgb(primary));
        shader.setUniformValue("bgSecondary",rgb(bg.secondary));
        shader.setUniformValue("bgMap",QVector4D(float(area.x())/full.width(),float(area.y()+area.height())/full.height(),
            float(area.width())/(float(pixels.width())*full.width()),-float(area.height())/(float(pixels.height())*full.height())));
        shader.setUniformValue("bgFullSize",QVector2D(full.width(),full.height()));
        const float radians=bg.angle*3.14159265358979323846f/180.f;
        shader.setUniformValue("bgDirection",QVector2D(std::cos(radians),std::sin(radians)));
        shader.setUniformValue("bgCenter",QVector2D(bg.centerX/100.f,bg.centerY/100.f));
        shader.setUniformValue("bgRadius",bg.radius/100.f);shader.setUniformValue("bgOpacity",bg.opacity/100.f);
        shader.setUniformValue("bgFit",int(bg.fit));
        shader.setUniformValue("bgImageSize",QVector2D(std::max(1,bg.image.image.width()),std::max(1,bg.image.image.height())));
        shader.setUniformValue("bgImage",7);
        glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,picture?backgroundTexture:0);glActiveTexture(GL_TEXTURE0);
    }
    GLuint shadowTexture=0,shadowFbo=0;
    int shadowSize=0;
    bool shadowReady=false;
    quint64 shadowMesh=0;
    QVector3D shadowPose;
    int shadowAzimuth=0,shadowElevation=0,shadowDistance=0,shadowRequested=0;
    QMatrix4x4 shadowMatrix,receiverMatrix;
    float receiverZ=0;
    bool prepareShadowMap(QOpenGLBuffer &target,const SceneGeometry &scene,QVector3D pose,const ShadowSettings &settings,int requested,const QVector<MotionDraw> &draws={}){
        if(!settings.enabled||settings.opacity==0||scene.count<=0){shadowReady=false;return true;}
        // Colour, softness, opacity, other lights, pan and zoom only affect
        // shading. The depth texture can be reused if its projection and mesh
        // are identical. Export sizes are keyed separately from preview.
        if(shadowReady&&shadowMesh==scene.version&&shadowPose==pose&&shadowRequested==requested&&
           shadowAzimuth==settings.azimuth&&shadowElevation==settings.elevation&&shadowDistance==settings.distance){
            ++counters.shadowHits;return true;
        }
        shadowReady=false;
        GLint previousFbo=0,previousRead=0,vp[4],limit=0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&previousFbo);glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&previousRead);
        glGetIntegerv(GL_VIEWPORT,vp);glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
        int size=std::min(requested,int(limit));
        if(size<256)return false;
        if(!shadowFbo)glGenFramebuffers(1,&shadowFbo);
        if(!shadowTexture)glGenTextures(1,&shadowTexture);
        glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,shadowTexture);
        if(size!=shadowSize){
            glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,size,size,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_BORDER);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_BORDER);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
            const GLfloat border[]={1,1,1,1};glTexParameterfv(GL_TEXTURE_2D,GL_TEXTURE_BORDER_COLOR,border);
        }
        glBindFramebuffer(GL_FRAMEBUFFER,shadowFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shadowTexture,0);
        glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
        const bool complete=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        if(complete){
            shadowSize=size;
            const auto model=makeCameraFrame(scene.minCorner,scene.maxCorner,pose,pose,QSize(1,1),1).model;
            const auto dir=settings.direction();
            const float span=std::max(.01f,(scene.maxCorner-scene.minCorner).length());
            const auto center=model.map((scene.minCorner+scene.maxCorner)*.5f);
            QMatrix4x4 light;light.lookAt(center+dir*span*2,center,QVector3D(0,1,0));
            const auto combined=light*model;
            QVector3D lo(1e10f,1e10f,1e10f),hi(-1e10f,-1e10f,-1e10f);
            float lowest=1e10f;
            for(int i=0;i<8;++i){
                const QVector3D p(i&1?scene.minCorner.x():scene.maxCorner.x(),i&2?scene.minCorner.y():scene.maxCorner.y(),i&4?scene.minCorner.z():scene.maxCorner.z());
                const auto v=combined.map(p);lowest=std::min(lowest,model.map(p).z());
                lo.setX(std::min(lo.x(),v.x()));lo.setY(std::min(lo.y(),v.y()));lo.setZ(std::min(lo.z(),v.z()));
                hi.setX(std::max(hi.x(),v.x()));hi.setY(std::max(hi.y(),v.y()));hi.setZ(std::max(hi.z(),v.z()));
            }
            const float pad=span*.06f;
            // Fit a square light frustum: equal texel scale on both axes.
            const float half=std::max(hi.x()-lo.x(),hi.y()-lo.y())*.5f+pad;
            const auto c=(lo+hi)*.5f;
            QMatrix4x4 projection;projection.ortho(c.x()-half,c.x()+half,c.y()-half,c.y()+half,-hi.z()-pad,-lo.z()+pad);
            receiverMatrix=projection*light;shadowMatrix=receiverMatrix*model;
            receiverZ=lowest-span*(.008f+.18f*settings.distance/100.f);
            glViewport(0,0,size,size);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);
            glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);glDisable(GL_CULL_FACE);
            glClearDepth(1.0);glClear(GL_DEPTH_BUFFER_BIT);
            QOpenGLVertexArrayObject::Binder binding(&vao);
            if(target.bind()&&depthProgram.bind()){
                depthProgram.setUniformValue("shadowMatrix",shadowMatrix);
                glDisableVertexAttribArray(1);glDisableVertexAttribArray(2);
                depthProgram.enableAttributeArray(0);depthProgram.setAttributeBuffer(0,GL_FLOAT,offsetof(Vertex,px),3,sizeof(Vertex));
                glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.f,2.f);
                if(draws.isEmpty())glDrawArrays(GL_TRIANGLES,0,scene.count);
                else for(const auto &d:draws)if(d.visible){
                    depthProgram.setUniformValue("shadowMatrix",shadowMatrix*d.transform);
                    glDrawArrays(GL_TRIANGLES,d.first,d.count);
                }
                glDisable(GL_POLYGON_OFFSET_FILL);
                depthProgram.release();target.release();shadowReady=true;
            }
        }else shadowSize=0;
        glBindTexture(GL_TEXTURE_2D,0);glActiveTexture(GL_TEXTURE0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(previousFbo));glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(previousRead));
        glViewport(vp[0],vp[1],vp[2],vp[3]);
        if(shadowReady){
            shadowMesh=scene.version;shadowPose=pose;shadowRequested=requested;
            shadowAzimuth=settings.azimuth;shadowElevation=settings.elevation;shadowDistance=settings.distance;
            ++counters.shadowBuilds;
        }
        return shadowReady;
    }
    void bindShadowUniforms(QOpenGLShaderProgram &shader,const ShadowSettings &s){
        glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,shadowReady?shadowTexture:0);glActiveTexture(GL_TEXTURE0);
        shader.setUniformValue("shadowDepth",4);
        shader.setUniformValue("shadowRadius",s.softness==0?0.f:.025f*s.softness/100.f);
        if(shadowReady&&s.softness>0){
            // Precalculate the Vogel disk once per quality, rather than
            // calculating trigonometry for every raster fragment.
            auto kernel=[](int count){
                std::array<QVector3D,96> taps{};
                for(int i=0;i<count;++i){
                    const float r=std::sqrt((i+.5f)/count),a=i*2.39996323f;
                    taps[size_t(i)]={r*std::cos(a),r*std::sin(a),std::exp(-2.f*r*r)};
                }
                return taps;
            };
            static const auto preview=kernel(48),exported=kernel(96);
            const bool high=shadowSize>1024;
            shader.setUniformValue("shadowSamples",high?96:48);
            shader.setUniformValueArray("shadowKernel",(high?exported:preview).data(),high?96:48);
        }
        shader.setUniformValue("shadowOpacity",s.opacity/100.f);
        shader.setUniformValue("shadowTint",QVector3D(s.colour.redF(),s.colour.greenF(),s.colour.blueF()));
    }
    QOpenGLBuffer buffer{QOpenGLBuffer::VertexBuffer};
    QOpenGLVertexArrayObject vao;
    std::array<GLuint,2*TextureCount> textureIds{};
    struct GpuTexture{QByteArray digest;GLuint id=0;qint64 bytes=0;quint64 used=0;};
    std::vector<GpuTexture> gpuTextures;
    quint64 textureClock=0;
    qint64 gpuTextureBytes=0;
    GLuint cachedTexture(const SurfaceTexture &t,const std::array<GLuint,TextureCount> &protectedIds){
        for(auto &item:gpuTextures)if(item.digest==t.digest){item.used=++textureClock;return item.id;}
        const qint64 bytes=qint64(t.image.width())*t.image.height()*4*4/3;
        constexpr qint64 limit=128ll*1024*1024;
        while((gpuTextureBytes+bytes>limit||gpuTextures.size()>=32)&&!gpuTextures.empty()){
            auto oldest=gpuTextures.end();
            for(auto it=gpuTextures.begin();it!=gpuTextures.end();++it){
                if(std::find(protectedIds.begin(),protectedIds.end(),it->id)!=protectedIds.end())continue;
                if(oldest==gpuTextures.end()||it->used<oldest->used)oldest=it;
            }
            if(oldest==gpuTextures.end())break;
            glDeleteTextures(1,&oldest->id);gpuTextureBytes-=oldest->bytes;gpuTextures.erase(oldest);
        }
        GLuint id=0;glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        const auto image=t.image.convertToFormat(QImage::Format_RGBA8888).mirrored();
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,image.width(),image.height(),0,GL_RGBA,GL_UNSIGNED_BYTE,image.constBits());
        glGenerateMipmap(GL_TEXTURE_2D);
        gpuTextures.push_back({t.digest,id,bytes,++textureClock});gpuTextureBytes+=bytes;return id;
    }
    void bindSurfaceTextures(const TextureSet &textures,bool panel){
        static const char *names[]={"textureFront","textureBack","textureBevel","textureSide"};
        std::array<QVector4D,TextureCount> transform,settings;std::array<GLuint,TextureCount> protectedIds{};
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        for(int i=0;i<TextureCount;++i){
            const auto &t=textures[size_t(i)];const size_t slot=size_t(i+(panel?TextureCount:0));
            glActiveTexture(GL_TEXTURE0+i);
            const auto id=t.active()?cachedTexture(t,protectedIds):textureIds[slot];
            protectedIds[size_t(i)]=id;glBindTexture(GL_TEXTURE_2D,id);
            program.setUniformValue(names[i],i);
            transform[size_t(i)]=QVector4D(t.scale/100.f,t.rotation*.017453292519943295f,t.offsetX/100.f,t.offsetY/100.f);
            settings[size_t(i)]=QVector4D(t.active()?1.f:0.f,t.bump/100.f,
                t.image.isNull()?1.f:float(t.image.height())/t.image.width(),t.tint?1.f:0.f);
        }
        program.setUniformValueArray("textureTransform",transform.data(),TextureCount);
        program.setUniformValueArray("textureSettings",settings.data(),TextureCount);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);glActiveTexture(GL_TEXTURE0);
    }
    void unbindSurfaceTextures(){
        for(int i=0;i<TextureCount;++i){glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,0);}
        glActiveTexture(GL_TEXTURE0);
    }
    SceneGeometry cached;
    // Exactly one immutable clip snapshot and one transient export VBO.
    // Still exports, template thumbnails and the interactive preview always
    // use independent buffers. Nothing is retained after the clip ends.
    std::unique_ptr<NativeProject> animationProject;
    QOpenGLBuffer animationBuffer{QOpenGLBuffer::VertexBuffer};
    SceneGeometry animationScene;
    MeshQuality animationRequestedQuality=MeshQuality::Preview;
    RenderCounters counters;
    QString glVendor="Unavailable",glRenderer="Unavailable",glVersion="Unavailable",glShading="Unavailable";
    bool softwareRenderer=false;
    GLint glTextureLimit=0,glRenderbufferLimit=0,glSampleLimit=0;
    QSize glViewportLimit;
    quint64 geometryVersion=0;
    AmbientOcclusionRenderer ambientOcclusion;
    QVector3D fitReference{15,-25,0};
    QPointF last;
    bool uploadMesh(QOpenGLBuffer &target,const MeshOptions &options,SceneGeometry &scene,const QString &wording,const QFont &typeface,bool includeCursor=false,MotionScope scope=MotionScope::Artwork){
        const auto mesh=makeTextMesh(wording,typeface,options,includeCursor,scope);
        scene=SceneGeometry{};scene.version=++geometryVersion;
        if(mesh.vertices.size()>size_t(std::numeric_limits<int>::max()/sizeof(Vertex)))return false;
        scene.count=int(mesh.vertices.size());scene.effectiveWidth=mesh.effectiveBevel;
        scene.quality=mesh.effectiveQuality;scene.outlineVertices=mesh.outlineVertices;scene.batches=mesh.batches;scene.cursorCells=mesh.cursorCells;
        scene.scope=scope;scene.motionGroups=mesh.motionGroups;
        for(const auto &b:scene.batches){
            const auto &v=mesh.vertices[b.first];QVector3D lo(v.px,v.py,v.pz),hi=lo;
            for(size_t i=b.first;i<b.first+b.count;++i){
                const auto &p=mesh.vertices[i];const QVector3D pos(p.px,p.py,p.pz);
                for(int c=0;c<3;++c){lo[c]=std::min(lo[c],pos[c]);hi[c]=std::max(hi[c],pos[c]);}
            }
            scene.batchBounds.push_back({lo,hi});
        }
        if(!scene.count)return true;
        const auto first=mesh.vertices.front();scene.minCorner=scene.maxCorner=QVector3D(first.px,first.py,first.pz);
        for(const auto &p:mesh.vertices){
            scene.minCorner.setX(std::min(scene.minCorner.x(),p.px));scene.minCorner.setY(std::min(scene.minCorner.y(),p.py));scene.minCorner.setZ(std::min(scene.minCorner.z(),p.pz));
            scene.maxCorner.setX(std::max(scene.maxCorner.x(),p.px));scene.maxCorner.setY(std::max(scene.maxCorner.y(),p.py));scene.maxCorner.setZ(std::max(scene.maxCorner.z(),p.pz));
        }
        if(!target.bind())return false;
        const int bytes=int(mesh.vertices.size()*sizeof(Vertex));
        target.allocate(mesh.vertices.data(),bytes);
        const bool ok=target.size()==bytes;
        target.release();return ok;
    }
    struct ProductionMesh {
        QUuid id;quint64 revision=0;MeshQuality quality=MeshQuality::Preview;
        QVector<MotionScope> scopes;
        SceneGeometry scene;
        std::vector<SceneGeometry> layers;
        std::vector<int> batchLayers;
        QOpenGLBuffer buffer{QOpenGLBuffer::VertexBuffer};
    };
    std::array<std::unique_ptr<ProductionMesh>,2> productionCache;
    ProductionMesh *productionMesh(const ProductionScene &p,MeshQuality quality,QString &error){
        QVector<MotionScope> scopes;
        for(const auto &l:p.layers)scopes.append(animationScope(l.art.animation));
        for(auto &c:productionCache)if(c&&c->id==p.id&&c->revision==p.revision&&c->quality==quality&&c->scopes==scopes){
            if(&c!=&productionCache[0])std::swap(productionCache[0],productionCache[1]);
            return productionCache[0].get();
        }
        auto c=std::make_unique<ProductionMesh>();c->id=p.id;c->revision=p.revision;c->quality=quality;c->scopes=scopes;
        auto &scene=c->scene;scene.version=++geometryVersion;
        scene.minCorner={-1.5f,-.85f,-.55f};scene.maxCorner={1.5f,.85f,.55f};
        std::vector<Vertex> vertices;
        constexpr size_t maxVertices=6000000;
        for(int i=0;i<p.layers.size();++i){
            const auto &art=p.layers[i].art;auto opts=art.geometry;opts.quality=quality;
            const auto mesh=makeTextMesh(art.text,art.font,opts,false,scopes[i]);
            if(!mesh.vertices.empty()&&mesh.effectiveQuality!=quality){error="A layer exceeds the requested detail budget.";return nullptr;}
            if(vertices.size()+mesh.vertices.size()>maxVertices){error="Scene exceeds the six-million-vertex budget. Reduce mesh quality or simplify its layers.";return nullptr;}
            SceneGeometry local;local.quality=quality;local.scope=scopes[i];local.motionGroups=mesh.motionGroups;
            if(!mesh.vertices.empty()){
                const auto &v=mesh.vertices.front();local.minCorner=local.maxCorner={v.px,v.py,v.pz};
            }
            for(auto batch:mesh.batches){
                const auto &v=mesh.vertices[batch.first];QVector3D lo(v.px,v.py,v.pz),hi=lo;
                for(size_t j=batch.first;j<batch.first+batch.count;++j){
                    const auto &v=mesh.vertices[j];const QVector3D pos(v.px,v.py,v.pz);
                    for(int a=0;a<3;++a){lo[a]=std::min(lo[a],pos[a]);hi[a]=std::max(hi[a],pos[a]);}
                }
                for(int a=0;a<3;++a){local.minCorner[a]=std::min(local.minCorner[a],lo[a]);local.maxCorner[a]=std::max(local.maxCorner[a],hi[a]);}
                batch.first+=vertices.size();local.batches.push_back(batch);scene.batches.push_back(batch);
                local.batchBounds.push_back({lo,hi});scene.batchBounds.push_back({lo,hi});c->batchLayers.push_back(i);
            }
            vertices.insert(vertices.end(),mesh.vertices.begin(),mesh.vertices.end());c->layers.push_back(std::move(local));
        }
        scene.count=int(vertices.size());
        if(scene.count){
            if(!c->buffer.create()||!c->buffer.bind()){error="Cannot allocate the scene mesh.";return nullptr;}
            const int bytes=int(vertices.size()*sizeof(Vertex));c->buffer.allocate(vertices.data(),bytes);
            const bool ok=c->buffer.size()==bytes;c->buffer.release();
            if(!ok){error="Scene mesh exceeds available graphics memory.";return nullptr;}
        }
        productionCache[1]=std::move(productionCache[0]);productionCache[0]=std::move(c);
        return productionCache[0].get();
    }
    QVector<MotionDraw> productionDraws(const ProductionScene &p,const ProductionMesh &c,int ms,const AnimationSample &sceneMotion){
        QVector<MotionDraw> result;QMatrix4x4 root;float opacity=1;
        if(const auto *whole=findTimelinePose(sceneMotion,TrackTarget::Artwork)){root=timelineTransform(*whole);opacity=whole->opacity;}
        for(int i=0;i<p.layers.size();++i){
            const auto &l=p.layers[i];const auto &local=c.layers[size_t(i)];
            const auto sample=productionSample(l.art.animation,ms);
            const auto parts=motionDraws(local,sample);
            const auto base=root*l.transform.matrix()*(sample.grouped?QMatrix4x4{}:groupAnimationTransform(sample,{},.9f));
            for(int j=0;j<int(local.batches.size());++j){
                MotionDraw d;if(!parts.isEmpty())d=parts[j];
                else{d.first=int(local.batches[size_t(j)].first);d.count=int(local.batches[size_t(j)].count);}
                d.transform=base*d.transform;d.opacity*=opacity*(sample.grouped?1.f:sample.opacity);
                d.visible=l.visible&&d.visible&&d.opacity>.0001f;result.append(d);
            }
        }return result;
    }
    void drawScene(QOpenGLBuffer &target,const SceneGeometry &scene,const MeshOptions &opts,QSize pixels,float viewZoom,bool transparent,QVector3D referenceAngles,QVector3D pose,const SurfaceLook &style,const LightingRig &rig,QPointF pan,const BackgroundSettings &bg,QSize fullOutput={},QRect tile={},const AnimationSample &motion={},const QVector<MotionDraw> &draws={},const ProductionScene *production=nullptr,const ProductionMesh *productionData=nullptr){
        glViewport(0,0,pixels.width(),pixels.height());
        // Qt's widget compositor and screenshot capture may leave state behind.
        // Establish the same drawing state for the viewport and all offscreen exports.
        glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_FRAMEBUFFER_SRGB);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glClearDepth(1.0);glDepthMask(GL_TRUE);
        glEnable(GL_MULTISAMPLE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
        if(transparent)glClearColor(0,0,0,0);
        else glClearColor(style.background.redF(),style.background.greenF(),style.background.blueF(),1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        QOpenGLVertexArrayObject::Binder binding(&vao);
        if(!transparent&&bg.mode!=BackgroundMode::Solid){
            glDisable(GL_DEPTH_TEST);glDisableVertexAttribArray(0);glDisableVertexAttribArray(1);glDisableVertexAttribArray(2);
            backgroundProgram.bind();bindBackground(backgroundProgram,bg,style.background,pixels,fullOutput,tile,false);
            glDrawArrays(GL_TRIANGLES,0,3);backgroundProgram.release();glEnable(GL_DEPTH_TEST);
        }
        if(scene.count<=0){glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,0);glActiveTexture(GL_TEXTURE0);return;}
        const auto frame=makeCameraFrame(scene.minCorner,scene.maxCorner,pose,referenceAngles,fullOutput.isValid()?fullOutput:pixels,viewZoom,pan,rig.reflection);
        if(!target.bind())return;
        auto posedProjection=animationProjection(motion)*frame.projection;
        // Group motion keeps fixed X/Y framing; allow a conservative depth
        // range so independently rotating and translating glyphs don't clip.
        if(!draws.isEmpty()){for(int col=0;col<4;++col)posedProjection(2,col)*=production?.04f:.18f;}
        const auto projection=tile.isValid()?exportTileProjection(fullOutput,tile)*posedProjection:posedProjection;
        if(shadowReady&&rig.shadows.backdrop){
            glDisable(GL_DEPTH_TEST);
            glDisableVertexAttribArray(0);glDisableVertexAttribArray(1);glDisableVertexAttribArray(2);
            backdropProgram.bind();bindShadowUniforms(backdropProgram,rig.shadows);
            backdropProgram.setUniformValue("inverseProjection",projection.inverted());
            backdropProgram.setUniformValue("receiverMatrix",receiverMatrix);
            backdropProgram.setUniformValue("receiverZ",receiverZ);
            backdropProgram.setUniformValue("transparentOutput",transparent);
            bindBackground(backdropProgram,bg,style.background,pixels,fullOutput,tile,transparent);
            glDrawArrays(GL_TRIANGLES,0,3);backdropProgram.release();glEnable(GL_DEPTH_TEST);
        }
        program.bind();
        bindShadowUniforms(program,rig.shadows);
        ambientOcclusion.bind(program,rig.occlusion);
        program.setUniformValue("shadowsEnabled",shadowReady);
        program.setUniformValue("shadowMatrix",shadowMatrix);
        program.setUniformValue("shadowDirection",rig.shadows.direction());
        program.setUniformValue("normalMatrix",frame.model.normalMatrix());
        program.setUniformValue("partTransform",QMatrix4x4{});
        program.setUniformValue("animationOpacity",motion.opacity);
        program.setUniformValue("layeredMotion",false);
        auto rgb=[](const QColor &c){return QVector3D(c.redF(),c.greenF(),c.blueF());};
        program.setUniformValue("localMin",scene.minCorner);
        program.setUniformValue("localSpan",scene.maxCorner-scene.minCorner);
        std::array<QVector3D,3> directions,energies;
        for(size_t i=0;i<rig.lights.size();++i){directions[i]=rig.lights[i].direction();energies[i]=rig.lights[i].energy();}
        program.setUniformValueArray("lightDirection",directions.data(),int(directions.size()));
        program.setUniformValueArray("lightEnergy",energies.data(),int(energies.size()));
        program.setUniformValue("ambient",rig.ambient);
        program.setUniformValue("transparentOutput",transparent);
        bindBackground(program,bg,style.background,pixels,fullOutput,tile,transparent);
        program.enableAttributeArray(0);program.setAttributeBuffer(0,GL_FLOAT,offsetof(Vertex,px),3,sizeof(Vertex));
        program.enableAttributeArray(1);program.setAttributeBuffer(1,GL_FLOAT,offsetof(Vertex,nx),3,sizeof(Vertex));
        program.enableAttributeArray(2);program.setAttributeBuffer(2,GL_FLOAT,offsetof(Vertex,side),1,sizeof(Vertex));
        // Share the exact material/texture/lighting path between the main
        // artwork and its reflected silhouette, including per-letter overrides.
        auto drawBatches=[&](int only=-1,int opacityMode=0){
        int boundTarget=-1,boundLayer=-2;TextureSet boundTextures;bool texturesBound=false;
        int motionIndex=0;
        for(const auto &batch:scene.batches){
            const int batchIndex=motionIndex++;
            if(only>=0&&only!=batchIndex)continue;
            if(!draws.isEmpty()){
                const auto &d=draws[batchIndex];
                if(!d.visible||(opacityMode==1&&d.opacity<.9999f))continue;
                program.setUniformValue("partTransform",d.transform);
                program.setUniformValue("normalMatrix",(frame.model*d.transform).normalMatrix());
                program.setUniformValue("animationOpacity",motion.opacity*d.opacity);
            }
            const int layer=productionData?productionData->batchLayers[size_t(batchIndex)]:-1;
            const auto &batchOptions=production?production->layers[layer].art.geometry:opts;
            const auto &batchLook=production?production->layers[layer].art.look:style;
            if(layer!=boundLayer){
                boundTarget=-1;texturesBound=false;boundLayer=layer;
                if(productionData){
                    const auto &bounds=productionData->layers[size_t(layer)];
                    program.setUniformValue("localMin",bounds.minCorner);
                    program.setUniformValue("localSpan",bounds.maxCorner-bounds.minCorner);
                }
            }
            const int targetIndex=batch.support?1:0;
            if(boundTarget!=targetIndex){
                const auto &material=batch.support?batchOptions.design.advanced:batchLook.advanced;
                program.setUniformValue("roughness",material.roughness/100.f);
                program.setUniformValue("metalness",material.metalness/100.f);
                program.setUniformValue("reflections",material.reflections/100.f);
                program.setUniformValue("transmission",material.transmission/100.f);
                program.setUniformValue("indexOfRefraction",material.ior/100.f);
                boundTarget=targetIndex;
            }
            auto effectiveTextures=batch.support?batchOptions.design.textures:batchLook.textures;
            if(!batch.support)for(int i=0;i<TextureCount;++i){
                const auto &o=batch.style.textures[size_t(i)];if(o.assigned)effectiveTextures[size_t(i)]=o.texture;
            }
            if(!texturesBound||effectiveTextures!=boundTextures){
                bindSurfaceTextures(effectiveTextures,batch.support);boundTextures=std::move(effectiveTextures);texturesBound=true;
            }
            const float height=std::min(batch.effectiveBevel,batch.depth*.45f);
            program.setUniformValue("roundedBevel",batch.profile==2&&height>0);
            program.setUniformValue("bevelShoulder",batch.depth*.5f-height);
            program.setUniformValue("bevelHeight",std::max(height,1e-7f));
            program.setUniformValue("bevelRatio",height/std::max(batch.effectiveBevel,1e-7f));
            program.setUniformValue("batchCentreZ",batch.centreZ);
            program.setUniformValue("useSurfaceTextures",true);
            const auto &p=batch.style;
            auto colour=[&](int i,const QColor &fallback){
                if(batch.support)return rgb(batchOptions.design.surfaceColour(i));
                return rgb(p.colours[size_t(i)].isValid()?p.colours[size_t(i)]:fallback);
            };
            program.setUniformValue("base",colour(0,batchLook.front));
            program.setUniformValue("flank",colour(1,batchLook.sides));
            program.setUniformValue("edgeColour",colour(2,batchLook.bevel));
            program.setUniformValue("backColour",colour(3,batchLook.back));
            program.setUniformValue("gradientEnd",colour(4,batchLook.gradientEnd));
            program.setUniformValue("finish",batch.support?batchOptions.design.finish:p.finish>=0?p.finish:int(batchLook.finish));
            glDrawArrays(GL_TRIANGLES,GLint(batch.first),GLsizei(batch.count));
        }
        };
        const auto &refl=rig.reflection;
        program.setUniformValue("reflectionPass",false);
        program.setUniformValue("reflectionDepthOnly",false);
        if(refl.enabled&&refl.opacity>0){
            program.setUniformValue("mvp",projection*frame.reflectionModel);
            program.setUniformValue("reflectionPass",true);
            program.setUniformValue("reflectionDepthOnly",true);
            program.setUniformValue("reflectionYAxis",QVector3D(frame.model(1,0),frame.model(1,1),frame.model(1,2)));
            program.setUniformValue("reflectionRange",QVector2D(frame.reflectionLowY,frame.reflectionSpan));
            program.setUniformValue("reflectionOpacity",refl.opacity/100.f);
            program.setUniformValue("reflectionFade",refl.fade/100.f);
            // Depth prepass resolves overlapping bevels and extrusion before
            // blending. Stencil prevents double blending at coplanar joins.
            // The same vertex program and projection are used in both passes.
            glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
            if(draws.isEmpty())glDrawArrays(GL_TRIANGLES,0,scene.count);
            else drawBatches();
            glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
            program.setUniformValue("reflectionDepthOnly",false);
            glDepthFunc(GL_EQUAL);glDepthMask(GL_FALSE);
            glStencilMask(0xff);glClearStencil(0);glClear(GL_STENCIL_BUFFER_BIT);
            glEnable(GL_STENCIL_TEST);glStencilFunc(GL_EQUAL,0,0xff);glStencilOp(GL_KEEP,GL_KEEP,GL_INCR);
            glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
            drawBatches();
            // The reflection lies below the posed object and is not a
            // real scene occluder. Restore the depth state for the artwork.
            glDisable(GL_BLEND);glDisable(GL_STENCIL_TEST);
            glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);glClear(GL_DEPTH_BUFFER_BIT);
            program.setUniformValue("reflectionPass",false);
        }
        program.setUniformValue("mvp",projection*frame.model);
        bool fractional=false;
        if(production||motion.local.mode==MotionMode::Timeline)for(const auto &d:draws)if(d.visible&&d.opacity<.9999f){fractional=true;break;}
        if(!fractional)drawBatches();
        else{
            // Draw opaque surfaces first. Each translucent batch gets its own
            // front-surface depth and stencil pass, composited far to near.
            drawBatches(-1,1);
            std::vector<std::pair<float,int>> ordered;
            for(int i=0;i<draws.size();++i)if(draws[i].visible&&draws[i].opacity<.9999f){
                const auto &b=scene.batchBounds[size_t(i)];const auto center=(frame.model*draws[i].transform).map((b.first+b.second)*.5f);
                ordered.emplace_back(center.z(),i);
            }
            std::sort(ordered.begin(),ordered.end());
            program.setUniformValue("layeredMotion",true);
            for(const auto &item:ordered){
                glDisable(GL_BLEND);glDisable(GL_STENCIL_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
                glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);drawBatches(item.second);
                glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthFunc(GL_EQUAL);glDepthMask(GL_FALSE);
                glStencilMask(0xff);glClearStencil(0);glClear(GL_STENCIL_BUFFER_BIT);
                glEnable(GL_STENCIL_TEST);glStencilFunc(GL_EQUAL,0,0xff);glStencilOp(GL_KEEP,GL_KEEP,GL_INCR);
                glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
                drawBatches(item.second);
            }
            glDisable(GL_BLEND);glDisable(GL_STENCIL_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
            program.setUniformValue("layeredMotion",false);
        }
        unbindSurfaceTextures();ambientOcclusion.unbind();glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,0);glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,0);glActiveTexture(GL_TEXTURE0);program.release();target.release();
    }
};
namespace {
constexpr int FAMILY=QTextFormat::UserProperty+1,SIZE=FAMILY+1;
constexpr int PART_DEPTH=SIZE+1,PART_WIDTH=PART_DEPTH+1,PART_PROFILE=PART_WIDTH+1,PART_FINISH=PART_PROFILE+1,PART_COLOUR=PART_FINISH+1;
constexpr int PART_TEXTURE=PART_COLOUR+5;
constexpr int MaxBevelWidth=36; // UI units; 36.0 corresponds to .036 mesh units.
QTextCharFormat charFormat(const TextStyleRun &style){
    QTextCharFormat fmt;
    fmt.setProperty(FAMILY,style.family);fmt.setProperty(SIZE,style.sizePercent);
    fmt.setFontFamilies({style.family});fmt.setFontPointSize(std::clamp(style.sizePercent*0.12,8.0,24.0));
    fmt.setFontWeight(style.bold?QFont::Bold:QFont::Normal);fmt.setFontItalic(style.italic);
    if(style.part.depth>=0)fmt.setProperty(PART_DEPTH,style.part.depth);
    if(style.part.width>=0)fmt.setProperty(PART_WIDTH,style.part.width);
    if(style.part.profile>=0)fmt.setProperty(PART_PROFILE,style.part.profile);
    if(style.part.finish>=0)fmt.setProperty(PART_FINISH,style.part.finish);
    for(int i=0;i<5;++i)if(style.part.colours[size_t(i)].isValid())fmt.setProperty(PART_COLOUR+i,style.part.colours[size_t(i)]);
    for(int i=0;i<TextureCount;++i)if(style.part.textures[size_t(i)].assigned)
        fmt.setProperty(PART_TEXTURE+i,QVariant::fromValue(style.part.textures[size_t(i)]));
    return fmt;
}
PartStyle partFormat(const QTextCharFormat &fmt){
    PartStyle p;
    auto value=[&](int key){return fmt.hasProperty(key)?fmt.property(key).toInt():-1;};
    p.depth=value(PART_DEPTH);p.width=value(PART_WIDTH);p.profile=value(PART_PROFILE);p.finish=value(PART_FINISH);
    for(int i=0;i<5;++i)p.colours[size_t(i)]=fmt.property(PART_COLOUR+i).value<QColor>();
    for(int i=0;i<TextureCount;++i)p.textures[size_t(i)]=fmt.property(PART_TEXTURE+i).value<TextureOverride>();
    return p;
}
}

// Advanced benchmarks run in a dedicated process. They use precisely the
// existing offscreen raster renderer, not a screen-scaled preview or encoder.
static QJsonObject advancedWorkerReport(Viewport &view,bool smoke,const std::function<void(int,const QString&)> &progress){
    QJsonObject result=view.graphicsIdentity();
    result["profile"]=graphicsBenchmarkProfile(smoke);result["complete"]=false;
    result["memory"]=view.graphicsMemorySnapshot();
    QJsonArray rows;
    auto fail=[&](const QString &why){result["error"]=why;result["cases"]=rows;return result;};
    if(!view.ready)return fail("Graphics context failed: "+view.failure);
    NativeProject fixture;fixture.text="RBSB 3D\nBENCHMARK";
    fixture.geometry.design.mode=DesignMode::Board;fixture.geometry.design.shape=DesignShape::RoundedRectangle;
    fixture.geometry.depth=.12f;fixture.geometry.bevelWidth=.012f;fixture.geometry.profile=2;
    fixture.geometry.design.bevel=20;fixture.geometry.design.finish=int(SurfaceFinish::BrushedMetal);
    fixture.geometry.design.colour=QColor("#37485d");fixture.look.finish=SurfaceFinish::PolishedSilver;
    fixture.look.front=QColor("#d4e6fa");fixture.look.sides=QColor("#8799a8");fixture.look.bevel=QColor("#e6f4ff");
    fixture.look.background=QColor("#090e17");fixture.backdrop.mode=BackgroundMode::Radial;
    fixture.backdrop.secondary=QColor("#263c58");
    fixture.lighting.shadows.enabled=true;fixture.lighting.reflection.enabled=true;fixture.lighting.occlusion.enabled=true;
    fixture.lighting.lights[2].enabled=true;
    QString err;SurfaceTexture metal,weave;
    if(!makeTexturePreset(2,metal,err)||!makeTexturePreset(3,weave,err))return fail("Benchmark texture: "+err);
    metal.enabled=true;metal.bump=25;metal.scale=80;metal.rotation=18;
    weave.enabled=true;weave.bump=35;weave.scale=60;
    fixture.look.textures[0]=metal;fixture.look.textures[2]=metal;
    fixture.geometry.design.textures[0]=weave;fixture.geometry.design.textures[3]=weave;
    AnimationSettings motion;motion.mode=MotionMode::SwingY;motion.startAngle=-32;motion.endAngle=32;motion.durationMs=1000;motion.fps=24;
    int done=0;
    for(const auto &c:graphicsBenchmarkCases(smoke)){
        fixture.geometry.quality=MeshQuality(c.quality);
        if(!view.beginAnimationRender(fixture))return fail("Could not begin benchmark render.");
        struct Cleanup{Viewport &view;~Cleanup(){view.endAnimationRender();}} cleanup{view};
        RasterOptions opt;opt.size=c.size;opt.antialias=true;opt.transparent=false;opt.fit=true;opt.meshQuality=c.quality;
        double first=0,warm=0;int minSamples=std::numeric_limits<int>::max(),maxSamples=0,maxTiles=0;
        const auto before=view.renderCounters();
        for(int i=0;i<c.frames;++i){
            if(progress)progress(done,c.name);
            // Every scenario traverses the same motion, sampling fewer poses
            // for the expensive stages. 8K is a full single still frame.
            const int frameIndex=c.frames==1?6:i*24/c.frames;
            const auto sample=animationSample(motion,frameIndex);
            QElapsedTimer timer;timer.start();
            const auto frame=view.renderExport(opt,nullptr,0,&sample);
            const double ms=std::max(.001,timer.nsecsElapsed()/1000000.);
            if(!frame.error.isEmpty()||frame.image.size()!=c.size||int(frame.quality)!=c.quality||frame.samples<2)
                return fail(c.name+": "+(frame.error.isEmpty()?QString("unexpected quality, AA or image dimensions"):frame.error));
            // A completely uniform raster is a rendering failure, not a fast result.
            const auto base=frame.image.pixel(0,0);bool varied=false;
            for(int y=1;y<8&&!varied;++y)for(int x=1;x<8&&!varied;++x)
                varied=frame.image.pixel(x*c.size.width()/8,y*c.size.height()/8)!=base;
            if(!varied)return fail(c.name+": uniform image returned.");
            if(i==0)first=ms;else warm+=ms;
            minSamples=std::min(minSamples,frame.samples);maxSamples=std::max(maxSamples,frame.samples);
            maxTiles=std::max(maxTiles,frame.tiles);
            ++done;if(progress)progress(done,c.name);
        }
        const auto after=view.renderCounters();
        rows.append(QJsonObject{{"id",c.id},{"width",c.size.width()},{"height",c.size.height()},
            {"quality",c.quality},{"frames",int(after.animationFrames-before.animationFrames)},
            {"meshUploads",int(after.animationUploads-before.animationUploads)},{"minSamples",minSamples},
            {"maxSamples",maxSamples},{"maxTiles",maxTiles},{"firstMs",first},{"warmMs",warm}});
    }
    result["cases"]=rows;result["complete"]=true;
    QString why;if(!validateGraphicsBenchmark(result,smoke,why)){result["complete"]=false;result["error"]=why;}
    return result;
}
static int runAdvancedWorker(bool smoke){
    Viewport view;view.setAttribute(Qt::WA_DontShowOnScreen);view.resize(320,240);view.show();
    QApplication::processEvents();view.grabFramebuffer();
    auto emitLine=[](const QJsonObject &o){
        const auto bytes=QJsonDocument(o).toJson(QJsonDocument::Compact)+"\n";
        std::fwrite(bytes.constData(),1,size_t(bytes.size()),stdout);std::fflush(stdout);
    };
    const auto report=advancedWorkerReport(view,smoke,[&](int n,const QString &name){emitLine({{"progress",n},{"stage",name}});});
    emitLine({{"report",report}});
    return report.value("complete").toBool()?0:1;
}
struct AdvancedProcessResult{QJsonObject report;QString error;bool cancelled=false;};
static AdvancedProcessResult runBenchmarkProcess(const QProcessEnvironment &environment,bool smoke,
                    const std::function<bool(int,const QString&)> &progress){
    AdvancedProcessResult result;QProcess process;process.setProcessEnvironment(environment);
    process.setProgram(QCoreApplication::applicationFilePath());
    process.setArguments({smoke?"--advanced-benchmark-worker-smoke":"--advanced-benchmark-worker"});
    if(progress&&!progress(0,"Starting isolated OpenGL renderer…")){result.cancelled=true;return result;}
    process.start();
    if(!process.waitForStarted(2000)){result.error="Could not start the benchmark process: "+process.errorString();return result;}
    QElapsedTimer timeout;timeout.start();QByteArray pending,stderrTail;
    int last=0;QString stage="Starting isolated OpenGL renderer…";
    auto consume=[&]{
        pending+=process.readAllStandardOutput();stderrTail+=process.readAllStandardError();stderrTail=stderrTail.right(2048);
        if(pending.size()>256*1024){result.error="Benchmark process returned oversized data.";return;}
        qsizetype newline;
        while((newline=pending.indexOf('\n'))>=0){
            const auto line=pending.left(newline);pending.remove(0,newline+1);
            const auto object=QJsonDocument::fromJson(line).object();
            if(object.contains("report"))result.report=object.value("report").toObject();
            else if(object.contains("progress")){
                last=std::clamp(object.value("progress").toInt(),0,graphicsBenchmarkFrameCount(smoke));
                stage=object.value("stage").toString();
            }
        }
    };
    while(process.state()!=QProcess::NotRunning){
        process.waitForReadyRead(80);consume();
        if(progress&&!progress(last,stage)){result.cancelled=true;break;}
        if(timeout.elapsed()>12*60*1000){result.error="Benchmark timed out after 12 minutes.";break;}
        if(!result.error.isEmpty())break;
    }
    if(process.state()!=QProcess::NotRunning){process.kill();process.waitForFinished(2000);}
    consume();
    if(result.cancelled)return result;
    if(!result.error.isEmpty())return result;
    QString why;
    if(process.exitStatus()!=QProcess::NormalExit||process.exitCode()!=0||
       !validateGraphicsBenchmark(result.report,smoke,why)){
        result.error=result.report.value("error").toString();
        if(result.error.isEmpty())result.error=why.isEmpty()?"Benchmark process failed or exited early. "+QString::fromLocal8Bit(stderrTail):why;
    }
    return result;
}

// Knows whether any event handler is still running: an open dialog, or a long
// task that keeps the window painted. Another file must not open inside one.
class Application final : public QApplication {
public:
    using QApplication::QApplication;
    static bool busy(){return depth>1;}
    bool notify(QObject *receiver,QEvent *event) override {
        struct Level{Level(){++depth;}~Level(){--depth;}} level;
        return QApplication::notify(receiver,event);
    }
private:
    static inline thread_local int depth=0;
};

static const QString noGraphics="The practice window could not start its 3D graphics. Your own work is not affected.";
class Window final : public QMainWindow {
public:
    Viewport *view;
    explicit Window(const QString &protectionRoot={}) : recovery(protectionRoot) {
        setWindowTitle("RBSB 3D Text Maker • Development " RBSB_VERSION "");
        resize(1280,800);
        setMinimumSize(760,460);
        setDockNestingEnabled(false);
        setAnimated(false);
        setTabPosition(Qt::LeftDockWidgetArea|Qt::RightDockWidgetArea,QTabWidget::North);
        view=new Viewport;view->setObjectName("canvas");setCentralWidget(view);
        view->background=QColor("#080a0d");

        auto *file=menuBar()->addMenu("&File");
        auto *newAction=file->addAction(style()->standardIcon(QStyle::SP_FileIcon),"New project");
        newAction->setShortcut(QKeySequence::New);
        connect(newAction,&QAction::triggered,this,[this]{if(!Practice::refused("New")&&maybeSaveChanges())startNewProject();});
        auto *open=file->addAction(style()->standardIcon(QStyle::SP_DialogOpenButton),"Open project…");
        open->setShortcut(QKeySequence::Open);
        connect(open,&QAction::triggered,this,[this]{
            if(Practice::refused("Opening a project"))return;
            const auto path=QFileDialog::getOpenFileName(this,"Open RBSB project",projectPath,
                "RBSB 3D Text Maker projects (*.rbsb3d)");
            if(!path.isEmpty())openNative(path,true);
        });
        auto *save=file->addAction(style()->standardIcon(QStyle::SP_DialogSaveButton),"Save project");
        save->setShortcut(QKeySequence::Save);
        connect(save,&QAction::triggered,this,[this]{saveProject(false);});
        auto *saveAs=file->addAction("Save project as…");saveAs->setShortcut(QKeySequence::SaveAs);
        connect(saveAs,&QAction::triggered,this,[this]{saveProject(true);});
        auto *recoveryNow=file->addAction("Create recovery copy now");
        recoveryNow->setObjectName("recoveryNowAction");
        connect(recoveryNow,&QAction::triggered,this,[this]{const bool unsaved=hasUnsavedChanges();if(autoRecovery(true)&&unsaved)++lessonCopies;}); // stays in the practice folder in a lesson
        auto *recoveryCentre=file->addAction("Recovery && backups…");
        recoveryCentre->setObjectName("recoveryCentreAction");
        connect(recoveryCentre,&QAction::triggered,this,[this]{showRecovery(false);});
        file->addSeparator();
        auto *templates=file->addAction(style()->standardIcon(QStyle::SP_FileDialogDetailedView),"Templates…");
        templates->setShortcut(QKeySequence("Ctrl+Shift+T"));
        connect(templates,&QAction::triggered,this,[this]{chooseTemplate();});
        auto *exportAction=file->addAction(style()->standardIcon(QStyle::SP_DialogSaveButton),"Export image…");
        exportAction->setShortcut(QKeySequence("Ctrl+Shift+E"));
        connect(exportAction,&QAction::triggered,this,[this]{exportArtwork();});
        auto *exportMotion=file->addAction(style()->standardIcon(QStyle::SP_MediaPlay),"Export animation…");
        exportMotion->setObjectName("exportAnimationAction");exportMotion->setShortcut(QKeySequence("Ctrl+Shift+A"));
        connect(exportMotion,&QAction::triggered,this,[this]{exportAnimation();});
        auto *exportModel=file->addAction(style()->standardIcon(QStyle::SP_DialogSaveButton),"Export 3D model…");
        exportModel->setObjectName("exportModelAction");exportModel->setShortcut(QKeySequence("Ctrl+Shift+M"));
        connect(exportModel,&QAction::triggered,this,[this]{exportModelArtwork();});
        file->addSeparator();auto *quit=file->addAction("Quit");quit->setShortcut(QKeySequence::Quit);connect(quit,&QAction::triggered,this,&QWidget::close);
        auto *editMenu=menuBar()->addMenu("&Edit");
        undoAction=editMenu->addAction(QIcon::fromTheme("edit-undo"),"&Undo");
        undoAction->setShortcut(QKeySequence("Ctrl+Z"));
        undoAction->setToolTip("Undo artwork edit (Ctrl+Z)");
        redoAction=editMenu->addAction(QIcon::fromTheme("edit-redo"),"&Redo");
        redoAction->setShortcuts({QKeySequence("Ctrl+Shift+Z"),QKeySequence("Ctrl+Y")});
        redoAction->setToolTip("Redo artwork edit (Ctrl+Shift+Z or Ctrl+Y)");
        undoAction->setEnabled(false);redoAction->setEnabled(false);
        connect(undoAction,&QAction::triggered,this,[this]{stepHistory(-1);});
        connect(redoAction,&QAction::triggered,this,[this]{stepHistory(1);});
        auto *viewMenu=menuBar()->addMenu("&View");
        auto *fit=viewMenu->addAction("Fit artwork");fit->setShortcut(QKeySequence("Ctrl+0"));connect(fit,&QAction::triggered,view,&Viewport::fit);
        auto *reset=viewMenu->addAction("Reset view");connect(reset,&QAction::triggered,view,&Viewport::reset);
        cursorAction=viewMenu->addAction("Show / hide text cursor");
        QPixmap cursorIcon(48,48);cursorIcon.fill(Qt::transparent);
        {QPainter painter(&cursorIcon);painter.setRenderHint(QPainter::Antialiasing);
         painter.setPen(QPen(QColor("#38bfd8"),3,Qt::SolidLine,Qt::RoundCap));
         painter.drawRoundedRect(QRectF(5,11,12,26),2,2);painter.drawLine(24,6,24,42);
         painter.drawLine(19,6,29,6);painter.drawLine(19,42,29,42);painter.drawRoundedRect(QRectF(31,11,12,26),2,2);}
        cursorAction->setIcon(QIcon(cursorIcon));
        cursorAction->setIconText("Text cursor");cursorAction->setCheckable(true);
        cursorAction->setShortcut(QKeySequence("Ctrl+E"));
        cursorAction->setToolTip("Show / hide text cursor (Ctrl+E). Click or drag lettering to select; drag empty canvas to rotate.");
        connect(cursorAction,&QAction::toggled,this,[this](bool on){
            view->setTextCursorVisible(on);syncCanvasCursor();
            if(on){view->setFocus(Qt::ShortcutFocusReason);statusBar()->showMessage("Text cursor on · Click/drag letters, double-click a word · Ctrl+E hides",5000);}
            else statusBar()->showMessage("Text cursor hidden",1800);
        });
        viewMenu->addSeparator();
        auto *gpuPreference=viewMenu->addAction("Graphics preference…");gpuPreference->setObjectName("graphicsPreferenceAction");
        connect(gpuPreference,&QAction::triggered,this,[this]{showGraphicsPreference();});
        auto *light=viewMenu->addAction("Light interface");light->setCheckable(true);
        connect(light,&QAction::toggled,this,[](bool on){applyTheme(on);});
        auto *help=menuBar()->addMenu("&Help");
        auto *helpAction=help->addAction("Help Centre…");
        helpAction->setObjectName("helpCentreAction");helpAction->setShortcut(QKeySequence("F1"));
        connect(helpAction,&QAction::triggered,this,[this]{showHelp();});
        auto *learningAction=help->addAction("Learning Centre…");learningAction->setObjectName("learningCentreAction");
        connect(learningAction,&QAction::triggered,this,[this]{showLearning(this);});
        auto *shortcuts=help->addAction("Keyboard shortcuts");
        connect(shortcuts,&QAction::triggered,this,[this]{showHelp("shortcuts");});
        auto *printing=help->addAction("3D models and printing");
        connect(printing,&QAction::triggered,this,[this]{showHelp("printing");});
        auto *diagnostics=help->addAction("Graphics diagnostics…");
        diagnostics->setObjectName("graphicsDiagnosticsAction");
        connect(diagnostics,&QAction::triggered,this,[this]{showGraphicsDiagnostics();});
        auto *benchmark=help->addAction("Graphics benchmark…");benchmark->setObjectName("graphicsBenchmarkAction");
        connect(benchmark,&QAction::triggered,this,[this]{showGraphicsBenchmark();});
        auto *advancedBenchmark=help->addAction("Advanced graphics benchmark…");advancedBenchmark->setObjectName("advancedGraphicsBenchmarkAction");
        connect(advancedBenchmark,&QAction::triggered,this,[this]{showAdvancedGraphicsBenchmark();});
        help->addSeparator();auto *about=help->addAction("About RBSB 3D Text Maker");about->setObjectName("aboutAction");
        connect(about,&QAction::triggered,this,[this]{QMessageBox::about(this,"About RBSB 3D Text Maker",QString("<h3>RBSB 3D Text Maker</h3><p>Version %1 (development preview)</p><p>Original offline 3D typography editor for Linux Mint.</p><p><b>%2</b></p>").arg(AppVersion,CreatorCredit));});

        commands=new QToolBar("Workspace");commands->setObjectName("workspaceToolbar");commands->setMovable(false);
        commands->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);commands->setIconSize(QSize(19,19));
        addToolBar(Qt::TopToolBarArea,commands);commands->addAction(newAction);commands->addAction(open);commands->addAction(save);commands->addSeparator();commands->addAction(templates);commands->addAction(exportAction);
        commands->addSeparator();auto *editAction=commands->addAction(toolIcon(0),"Edit text");editAction->setShortcut(QKeySequence("Ctrl+T"));
        connect(editAction,&QAction::triggered,this,[this]{selectInspector(0);edit->setFocus();});
        commands->addAction(cursorAction);commands->addAction(fit);commands->addAction(reset);
        addToolBarBreak(Qt::TopToolBarArea);
        typebar=new QToolBar("Typography");typebar->setObjectName("typographyToolbar");typebar->setMovable(false);
        addToolBar(Qt::TopToolBarArea,typebar);
        fonts=new QFontComboBox;fonts->setObjectName("fontFamily");fonts->setMinimumWidth(170);fonts->setMaximumWidth(230);fonts->setCurrentFont(view->font);fonts->setToolTip("Font family");
        typebar->addWidget(fonts);
        bold=new QToolButton;bold->setText("B");bold->setCheckable(true);bold->setChecked(true);bold->setToolTip("Bold");bold->setAccessibleName("Bold");
        QFont bf=bold->font();bf.setBold(true);bold->setFont(bf);typebar->addWidget(bold);
        italic=new QToolButton;italic->setText("I");italic->setCheckable(true);italic->setToolTip("Italic");italic->setAccessibleName("Italic");
        QFont itf=italic->font();itf.setItalic(true);italic->setFont(itf);typebar->addWidget(italic);
        typebar->addSeparator();typebar->addWidget(new QLabel("Size "));
        size=new QSpinBox;size->setRange(10,300);size->setValue(100);size->setSuffix("%");size->setToolTip("Relative character size");typebar->addWidget(size);
        typebar->addSeparator();typebar->addWidget(new QLabel("Align "));
        align=new QComboBox;align->addItems({"Left","Center","Right"});align->setCurrentIndex(1);align->setToolTip("Text alignment");typebar->addWidget(align);
        typebar->addSeparator();typebar->addWidget(new QLabel("Tracking "));
        track=new QSpinBox;track->setRange(50,200);track->setValue(100);track->setSuffix("%");track->setToolTip("Character spacing");typebar->addWidget(track);
        typebar->addWidget(new QLabel(" Line gap "));
        spacing=new QSpinBox;spacing->setRange(50,250);spacing->setValue(100);spacing->setSuffix("%");spacing->setToolTip("Line spacing");typebar->addWidget(spacing);

        dock=new QDockWidget("Properties",this);dock->setObjectName("propertiesDock");
        dock->setAllowedAreas(Qt::LeftDockWidgetArea|Qt::RightDockWidgetArea);dock->setFeatures(QDockWidget::DockWidgetClosable|QDockWidget::DockWidgetMovable);
        dock->setMinimumWidth(245);
        toolbox=new QToolBox;toolbox->setObjectName("propertiesPages");
        // Qt sizes these headings without the style sheet: vertical padding
        // would only shrink the text area and clip letters such as g and p.
        toolbox->setStyleSheet("QToolBox::tab { background: palette(button); color: palette(button-text); border: none; border-radius: 3px; padding: 0px 10px; } QToolBox::tab:selected { border-left: 3px solid palette(highlight); font-weight: bold; }");
        auto *inspector=new QWidget;auto *inspectorLayout=new QVBoxLayout(inspector);inspectorLayout->setContentsMargins(0,0,0,0);inspectorLayout->setSpacing(4);
        objectTargetRow=new QWidget;auto *objectLayout=new QHBoxLayout(objectTargetRow);objectLayout->setContentsMargins(8,4,8,3);
        objectLayout->addWidget(new QLabel("Edit object"));objectTarget=new QComboBox;objectTarget->addItems({"Lettering","Panel / Frame"});
        objectTarget->setToolTip("Choose which object the Extrusion, Bevel, Colours, Materials and Textures tools edit.");
        objectLayout->addWidget(objectTarget,1);inspectorLayout->addWidget(objectTargetRow);objectTargetRow->hide();
        inspectorLayout->addWidget(toolbox,1);dock->setWidget(inspector);addDockWidget(Qt::RightDockWidgetArea,dock);
        resizeDocks({dock},{300},Qt::Horizontal);
        auto *toggle=dock->toggleViewAction();toggle->setText("Properties");commands->addSeparator();commands->addAction(toggle);viewMenu->addAction(toggle);
        viewMenu->addAction(typebar->toggleViewAction());
        rail=new QToolBar("Tool access");rail->setObjectName("toolRail");rail->setMovable(false);
        rail->setOrientation(Qt::Vertical);rail->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);rail->setIconSize(QSize(23,23));
        addToolBar(Qt::LeftToolBarArea,rail);viewMenu->addAction(rail->toggleViewAction());
        auto *designGroup=new QWidget;
        auto *designLayout=new QVBoxLayout(designGroup);designLayout->setContentsMargins(3,4,3,4);designLayout->setSpacing(2);
        auto *designLabel=new QLabel("DESIGN");designLabel->setAlignment(Qt::AlignCenter);designLayout->addWidget(designLabel);
        auto *designChoice=new QButtonGroup(this);designChoice->setExclusive(true);
        const QStringList modeNames{"Text only","Button","Board","Cut-out","Border"};
        const QStringList modeTips{"Free-standing 3D lettering","Flat lettering on a solid button","Raised lettering on a solid plaque",
                                  "Letter-shaped holes through a solid plaque","Free-standing lettering inside an open frame"};
        for(int i=0;i<modeNames.size();++i){
            auto *button=new QToolButton;button->setText(modeNames[i]);button->setIcon(designIcon(i));
            button->setIconSize(QSize(19,19));button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            button->setToolTip(modeTips[i]);button->setAccessibleName(modeNames[i]);button->setCheckable(true);
            button->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            button->setStyleSheet("QToolButton { text-align: left; padding: 3px; border: 1px solid transparent; border-radius: 4px; } QToolButton:hover { border-color: palette(mid); } QToolButton:checked { border-color: palette(highlight); background: palette(alternate-base); }");
            designChoice->addButton(button,i);designButtons[size_t(i)]=button;designLayout->addWidget(button);
            connect(button,&QToolButton::clicked,this,[this,i]{setDesignMode(DesignMode(i),true);});
        }
        svgLibraryRail=new QToolButton;svgLibraryRail->setText("SVG library");svgLibraryRail->setIcon(toolIcon(9));
        svgLibraryRail->setIconSize(QSize(19,19));svgLibraryRail->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        svgLibraryRail->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        svgLibraryRail->setToolTip("Browse built-in SVG artwork");svgLibraryRail->setAccessibleName("SVG artwork library");
        svgLibraryRail->setObjectName("svgLibraryRail");designLayout->addWidget(svgLibraryRail);
        connect(svgLibraryRail,&QToolButton::clicked,this,[this]{showSvgLibrary();});
        designButtons[0]->setChecked(true);rail->addWidget(designGroup);rail->addSeparator();
        auto *group=new QActionGroup(this);group->setExclusive(true);
        const QStringList names{"Text","Extrude","Bevel","Colour","View","Lighting","Selection","Materials","Textures","Design","Shadows","Reflection","Occlusion","Background"};
        for(int i=0;i<names.size();++i){
            auto *a=rail->addAction(toolIcon(i),names[i]);a->setCheckable(true);group->addAction(a);quick.push_back(a);
            if(auto *b=rail->widgetForAction(a))b->setObjectName("tool"+names[i]);
            a->setToolTip(names[i]+" properties");connect(a,&QAction::triggered,this,[this,i]{selectInspector(i);});
        }

        auto page=[&](int index,const QString &title){
            auto *scroll=new QScrollArea;scroll->setFrameShape(QFrame::NoFrame);scroll->setWidgetResizable(true);
            auto *panel=new QWidget;auto *layout=new QVBoxLayout(panel);layout->setContentsMargins(12,14,12,12);layout->setSpacing(12);
            scroll->setWidget(panel);toolbox->addItem(scroll,toolIcon(index),title);return layout;
        };
        auto slider=[&](QFormLayout *form,const QString &label,int min,int max,int val,int decimals=0,QLabel **out=nullptr){
            auto *s=new QSlider(Qt::Horizontal);s->setRange(min,max);s->setValue(val);
            auto format=[decimals](int n){return QString::number(double(n),'f',decimals);};
            auto *readout=new QLabel(format(val));readout->setMinimumWidth(decimals?44:32);readout->setAlignment(Qt::AlignRight);
            if(out)*out=readout;
            auto *row=new QHBoxLayout;row->addWidget(s,1);row->addWidget(readout);form->addRow(label,row);
            connect(s,&QSlider::valueChanged,readout,[=](int n){readout->setText(format(n));});return s;
        };
        auto *textPanel=page(0,"Text editing");
        edit=new QTextEdit;edit->setObjectName("artworkText");edit->setAccessibleName("Artwork text");edit->setAcceptRichText(false);edit->setPlaceholderText("Enter text");edit->setMinimumHeight(150);
        // A single artwork history replaces QTextDocument's separate undo stack.
        edit->setUndoRedoEnabled(false);
        edit->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(edit,&QWidget::customContextMenuRequested,this,[this](const QPoint &pos){
            checkpointHistory();
            QMenu menu(this);menu.addAction(undoAction);menu.addAction(redoAction);menu.addSeparator();
            const bool selected=edit->textCursor().hasSelection();
            menu.addAction("Cut",edit,&QTextEdit::cut)->setEnabled(selected);
            menu.addAction("Copy",edit,&QTextEdit::copy)->setEnabled(selected);
            menu.addAction("Paste",edit,&QTextEdit::paste)->setEnabled(edit->canPaste());
            auto *remove=menu.addAction("Delete");remove->setEnabled(selected);
            connect(remove,&QAction::triggered,this,[this]{auto c=edit->textCursor();c.removeSelectedText();});
            menu.addSeparator();menu.addAction("Select all",edit,&QTextEdit::selectAll)->setEnabled(!edit->toPlainText().isEmpty());
            menu.exec(edit->viewport()->mapToGlobal(pos));queueHistoryCheckpoint();
        });
        textPanel->addWidget(edit,1);
        auto *tip=new QLabel("Select characters here, then use Extrude for their depth or Selection for independent bevel and material.");tip->setWordWrap(true);textPanel->addWidget(tip);
        auto initial=TextStyleRun{};initial.family=view->font.family();initial.bold=true;
        edit->textCursor().insertText(view->text,charFormat(initial));syncText();
        connect(edit,&QTextEdit::textChanged,this,[this]{syncText();});
        connect(edit,&QTextEdit::cursorPositionChanged,this,[this]{refreshStyleControls();refreshPartControls();syncColourControls();syncTextureControls();syncCanvasCursor();});
        connect(edit,&QTextEdit::selectionChanged,this,[this]{refreshPartControls();syncColourControls();syncTextureControls();syncCanvasCursor();});
        connect(view,&Viewport::textPositionPicked,this,[this](int position,bool extend,bool word){
            auto c=edit->textCursor();
            const int end=std::max(0,edit->document()->characterCount()-1);
            c.setPosition(std::clamp(position,0,end),extend?QTextCursor::KeepAnchor:QTextCursor::MoveAnchor);
            if(word)c.select(QTextCursor::WordUnderCursor);
            edit->setTextCursor(c);
            // Selecting the artwork's lettering chooses the lettering target,
            // including when the Frame inspector was previously active.
            if(panelTarget())objectTarget->setCurrentIndex(0);
            syncCanvasCursor();checkpointHistory();
        });
        connect(view,&Viewport::canvasTextKey,this,[this](QKeyEvent *event){
            QKeyEvent forwarded(QEvent::KeyPress,event->key(),event->modifiers(),event->text(),event->isAutoRepeat(),event->count());
            forwarded.setAccepted(false);QApplication::sendEvent(edit,&forwarded);event->setAccepted(forwarded.isAccepted());
            syncCanvasCursor();
        });
        connect(fonts,&QFontComboBox::currentFontChanged,this,[this](const QFont &f){QTextCharFormat fmt;fmt.setProperty(FAMILY,f.family());fmt.setFontFamilies({f.family()});applyFormat(fmt);});
        connect(bold,&QToolButton::toggled,this,[this](bool b){QTextCharFormat fmt;fmt.setFontWeight(b?QFont::Bold:QFont::Normal);applyFormat(fmt);});
        connect(italic,&QToolButton::toggled,this,[this](bool b){QTextCharFormat fmt;fmt.setFontItalic(b);applyFormat(fmt);});
        connect(size,&QSpinBox::valueChanged,this,[this](int v){QTextCharFormat fmt;fmt.setProperty(SIZE,v);fmt.setFontPointSize(std::clamp(v*.12,8.0,24.0));applyFormat(fmt);});
        connect(track,&QSpinBox::valueChanged,this,[this](int v){view->geometry.tracking=v;view->rebuild();});
        connect(spacing,&QSpinBox::valueChanged,this,[this](int v){view->geometry.lineSpacing=v;view->rebuild();});
        connect(align,&QComboBox::currentIndexChanged,this,[this](int v){view->geometry.align=TextAlign(v);view->rebuild();});

        auto *meshPanel=page(1,"Extrusion");
        depthScope=new QLabel;depthScope->setTextFormat(Qt::PlainText);depthScope->setWordWrap(true);
        meshPanel->addWidget(depthScope);
        auto *geo=new QFormLayout;meshPanel->addLayout(geo);depth=slider(geo,"Depth",1,100,22,0,&depthReadout);
        depthReadout->setMinimumWidth(depthReadout->fontMetrics().horizontalAdvance("Mixed")+4);
        depth->setObjectName("extrusionDepth");depth->setAccessibleName("Depth");
        depth->setToolTip("Lettering: highlighted text or the artwork default. Panel / Frame: independent panel depth.");
        inheritDepth=new QPushButton("Inherit artwork depth");meshPanel->addWidget(inheritDepth);meshPanel->addStretch();
        connect(depth,&QSlider::valueChanged,this,[this](int v){editExtrusionDepth(v);});
        // Releasing the slider at its displayed position is also an explicit
        // choice when a selection initially contains different depths.
        connect(depth,&QSlider::sliderReleased,this,[this]{if(depthMixed)editExtrusionDepth(depth->value());});
        connect(inheritDepth,&QPushButton::clicked,this,[this]{if(!panelTarget())setPartProperty(PART_DEPTH,-1);});
        refreshExtrusionControl();
        auto *bevelPanel=page(2,"Bevel profile");
        profiles=new QComboBox;profiles->setObjectName("bevelProfile");profiles->setAccessibleName("Bevel shape");profiles->addItems(bevelProfiles());profiles->setCurrentIndex(2);
        bevelPanel->addWidget(profiles);
        auto *bfm=new QFormLayout;bevelPanel->addLayout(bfm);bevel=slider(bfm,"Width",0,MaxBevelWidth,35,1,&bevelReadout);
        bevel->setObjectName("bevelWidth");bevel->setAccessibleName("Bevel width");
        bevel->setToolTip("Bevel width: 0.0–36.0. Thin contours are protected automatically.");
        view->geometry.profile=2;view->geometry.bevelWidth=.035f;
        effective=new QLabel;effective->setWordWrap(true);effective->setAlignment(Qt::AlignTop|Qt::AlignLeft);
        effective->setMinimumHeight(effective->fontMetrics().lineSpacing()+4);
        effective->setToolTip("The bevel is safely reduced when the requested width would collapse a glyph's outline or holes.");
        bevelPanel->addWidget(effective);bevelPanel->addStretch();
        connect(profiles,&QComboBox::currentIndexChanged,this,[this](int v){
            if(panelTarget()){view->geometry.design.profile=v;syncDesignControls();}
            else view->geometry.profile=v;
            view->rebuild();queueHistoryCheckpoint();
        });
        connect(bevel,&QSlider::valueChanged,this,[this](int v){
            if(panelTarget()){view->geometry.design.bevel=v;syncDesignControls();}
            else view->geometry.bevelWidth=v/1000.f;
            view->rebuild();queueHistoryCheckpoint();
        });
        connect(view,&Viewport::geometryChanged,this,[this](float width,int vertices,int usedQuality,int outlineVertices){
            if(!vertices){
                effective->setText(view->previewProblem.isEmpty()?"No outline to display":view->previewProblem);
                statusBar()->showMessage(view->previewProblem.isEmpty()?"No geometry":view->previewProblem);return;
            }
            // Keep topology protection in the mesh engine. Report the actual
            // width calmly rather than displaying a warning during editing.
            if(panelTarget()){
                if(!view->geometry.design.profile)effective->setText("No panel bevel applied.");
                else effective->setText(QString("Applied panel width: %1").arg(view->appliedBevel(true)*1000,0,'f',1));
            }else if(std::any_of(view->geometry.runs.begin(),view->geometry.runs.end(),[](const TextStyleRun &r){return r.part.overridden();}))effective->setText("Per-part settings active.");
            else if(!view->geometry.profile)effective->setText("No bevel applied.");
            else effective->setText(QString("Applied width: %1").arg((view->geometry.design.mode==DesignMode::Text?width:view->appliedBevel(false))*1000,0,'f',1));
            const QStringList qualityNames{"Preview","High","Ultra"};
            const QString used=qualityNames.value(usedQuality,"Unknown");
            const QString reduced=usedQuality<int(view->geometry.quality)?" (reduced for long text)":"";
            statusBar()->showMessage(QString("%1 triangles • %2 outline points • %3%4 • OpenGL 3.3").arg(vertices/3).arg(outlineVertices).arg(used).arg(reduced));
        });
        auto *colourPanel=page(3,"Surface colours");
        auto *finishForm=new QFormLayout;colourPanel->addLayout(finishForm);
        finishBox=new QComboBox;finishBox->addItems(surfaceFinishNames());finishForm->addRow("Finish",finishBox);
        finishBox->setToolTip("Gradient and Gloss use Front face and Gradient end. Studio metal and Iridescent use the surface colours with procedural reflections.");
        connect(finishBox,&QComboBox::currentIndexChanged,this,[this](int i){
            if(panelTarget()){view->geometry.design.finish=i;syncDesignControls();}
            else view->finish=SurfaceFinish(i);
            if(materialFinishBox){const QSignalBlocker block(materialFinishBox);materialFinishBox->setCurrentIndex(i);}
            view->update();queueHistoryCheckpoint();});
        colourScope=new QComboBox;colourScope->addItems({"Automatic","Selected text only","All lettering","All"});
        colourScope->setToolTip("Automatic: current object or highlighted text. All lettering: shared defaults. All: every letter and panel/frame.");
        finishForm->addRow("Apply to",colourScope);
        colourScopeLabel=new QLabel;colourScopeLabel->setWordWrap(true);colourScopeLabel->setTextFormat(Qt::PlainText);
        colourPanel->addWidget(colourScopeLabel);
        colourInspector=new ColourInspector;colourInspector->setObjectName("surfaceColours");colourPanel->addWidget(colourInspector,1);
        connect(colourScope,&QComboBox::currentIndexChanged,this,[this]{syncColourControls();});
        syncColours();
        connect(colourInspector,&ColourInspector::colourEdited,this,[this](int target,const QColor &c){
            if(target<0||target>=int(ColourTarget::Count))return;
            setEditingColour(ColourTarget(target),c);
            view->update();queueHistoryCheckpoint();
        });

        auto *viewPanel=page(4,"View settings");auto *transforms=new QFormLayout;viewPanel->addLayout(transforms);
        quality=new QComboBox;quality->addItems({"Preview (Fast)","High (smooth)","Ultra (close-up)"});quality->setCurrentIndex(int(view->geometry.quality));
        quality->setToolTip("Higher quality subdivides curved outlines and bevels more finely. All modes use smooth normals.");
        transforms->addRow("Mesh quality",quality);
        connect(quality,&QComboBox::currentIndexChanged,this,[this](int i){view->geometry.quality=MeshQuality(i);view->rebuild();});
        auto angleControl=[&](const QString &name,float *value,QSlider *&bar,QDoubleSpinBox *&number){
            bar=new QSlider(Qt::Horizontal);bar->setRange(-180,180);bar->setValue(qRound(*value));
            number=new QDoubleSpinBox;number->setRange(-180,180);number->setDecimals(2);number->setSingleStep(.1);
            number->setSuffix("°");number->setKeyboardTracking(false);number->setValue(*value);
            auto *row=new QHBoxLayout;row->addWidget(bar,1);row->addWidget(number);transforms->addRow(name,row);
            connect(bar,&QSlider::valueChanged,this,[this,value](int v){if(!viewSync){*value=v;refreshAngles();view->update();}});
            connect(number,&QDoubleSpinBox::valueChanged,this,[this,value](double v){if(!viewSync){*value=float(v);refreshAngles();view->update();}});
            bar->setToolTip("Rotate without changing camera scale.");
            number->setToolTip("Enter the exact angle in degrees.");
        };
        angleControl("Tilt X",&view->rx,x,angleX);angleControl("Turn Y",&view->ry,y,angleY);angleY->setObjectName("turnY");angleControl("Roll Z",&view->rz,z,angleZ);
        zoom=slider(transforms,"Zoom %",30,400,100);
        connect(zoom,&QSlider::valueChanged,this,[this](int v){if(!viewSync){view->zoom=v/100.f;view->update();}});
        auto *positionForm=new QFormLayout;viewPanel->addLayout(positionForm);
        auto offsetBox=[&](const QString &label){
            auto *box=new QDoubleSpinBox;box->setRange(-100,100);box->setDecimals(2);box->setSingleStep(.1);
            box->setSuffix("%");box->setKeyboardTracking(false);positionForm->addRow(label,box);
            box->setToolTip("Offset from centre as a percentage of the canvas size.");
            return box;
        };
        positionX=offsetBox("Horizontal");positionY=offsetBox("Vertical");
        connect(positionX,&QDoubleSpinBox::valueChanged,this,[this](double v){if(!viewSync)view->setPanOffset({v/100.,view->positionOffset().y()});});
        connect(positionY,&QDoubleSpinBox::valueChanged,this,[this](double v){if(!viewSync)view->setPanOffset({view->positionOffset().x(),v/100.});});
        auto *centreButton=new QPushButton("Centre artwork");viewPanel->addWidget(centreButton);
        connect(centreButton,&QPushButton::clicked,this,[this]{view->setPanOffset({});});
        auto *viewHint=new QLabel("Left drag: rotate. Middle/right drag or Ctrl+left drag: move. Hold Shift for finer adjustments.");
        viewHint->setWordWrap(true);viewPanel->addWidget(viewHint);
        connect(view,&Viewport::orientationChanged,this,[this]{refreshAngles();});
        auto *fitButton=new QPushButton("Fit artwork");fitButton->setToolTip("Centre and fit the artwork at this angle. Rotation keeps this scale until you refit or zoom.");viewPanel->addWidget(fitButton);connect(fitButton,&QPushButton::clicked,view,&Viewport::fit);
        auto *resetButton=new QPushButton("Reset view");viewPanel->addWidget(resetButton);connect(resetButton,&QPushButton::clicked,view,&Viewport::reset);
        viewPanel->addStretch();

        auto *lightPanel=page(5,"Lighting");
        auto *lightForm=new QFormLayout;lightPanel->addLayout(lightForm);
        lightSelector=new QComboBox;lightSelector->addItems({"1 · Key light","2 · Fill light","3 · Rim light"});
        lightForm->addRow("Light",lightSelector);
        lightEnabled=new QCheckBox("Enabled");lightForm->addRow(lightEnabled);
        lightColour=new QPushButton;lightForm->addRow("Colour",lightColour);
        lightPower=slider(lightForm,"Intensity %",0,200,65);
        lightAzimuth=slider(lightForm,"Azimuth °",-180,180,-16);
        lightElevation=slider(lightForm,"Elevation °",-90,90,26);
        lightAzimuth->setToolTip("Horizontal direction around the artwork; ±180° is behind.");
        lightElevation->setToolTip("Positive values light from above.");
        ambientPower=slider(lightForm,"Ambient %",0,100,22);
        ambientPower->setToolTip("Even base light throughout the scene, independent of the three directional lights.");
        handles=new QCheckBox("Show light direction handles");handles->setChecked(true);
        lightPanel->addWidget(handles);
        auto *hint=new QLabel("Drag a numbered handle to aim its light. Hold Shift on a handle to switch front/rear; on empty space Shift makes rotation finer. Ctrl+left or middle/right drag moves artwork.");
        hint->setWordWrap(true);lightPanel->addWidget(hint);
        auto *resetLights=new QPushButton("Reset lighting");lightPanel->addWidget(resetLights);
        lightPanel->addStretch();
        auto *shadowScroll=new QScrollArea;shadowScroll->setFrameShape(QFrame::NoFrame);shadowScroll->setWidgetResizable(true);
        auto *shadowWidget=new QWidget;auto *shadowPanel=new QVBoxLayout(shadowWidget);
        shadowPanel->setContentsMargins(12,14,12,12);shadowPanel->setSpacing(12);shadowScroll->setWidget(shadowWidget);
        auto *shadowForm=new QFormLayout;shadowPanel->addLayout(shadowForm);
        shadowEnabled=new QCheckBox("Enable cast shadows");shadowForm->addRow(shadowEnabled);
        shadowBackdrop=new QCheckBox("Cast onto background");shadowForm->addRow(shadowBackdrop);
        shadowColour=new QPushButton;shadowForm->addRow("Shadow colour",shadowColour);
        shadowOpacity=slider(shadowForm,"Opacity %",0,100,65);
        shadowSoftness=slider(shadowForm,"Softness %",0,100,30);
        shadowDistance=slider(shadowForm,"Distance %",0,100,12);
        shadowDistance->setToolTip("Distance between the artwork and the backdrop. Does not move the text or panel.");
        shadowAzimuth=slider(shadowForm,"Azimuth °",-75,75,-32);
        shadowElevation=slider(shadowForm,"Elevation °",-75,75,28);
        auto *shadowHint=new QLabel("A separate directional shadow source casts from the actual 3D mesh, including onto boards and through holes. Background shadows retain alpha when exported.");
        shadowHint->setWordWrap(true);shadowPanel->addWidget(shadowHint);
        auto *resetShadows=new QPushButton("Reset shadows");shadowPanel->addWidget(resetShadows);shadowPanel->addStretch();
        auto bindShadow=[&](QSlider *control,int ShadowSettings::*member){
            connect(control,&QSlider::valueChanged,this,[this,member](int value){
                if(lightSync)return;
                view->lighting.shadows.*member=value;view->update();queueHistoryCheckpoint();
            });
        };
        bindShadow(shadowOpacity,&ShadowSettings::opacity);bindShadow(shadowSoftness,&ShadowSettings::softness);
        bindShadow(shadowDistance,&ShadowSettings::distance);bindShadow(shadowAzimuth,&ShadowSettings::azimuth);
        bindShadow(shadowElevation,&ShadowSettings::elevation);
        connect(shadowEnabled,&QCheckBox::toggled,this,[this](bool on){
            if(lightSync)return;
            view->lighting.shadows.enabled=on;refreshLighting();view->update();queueHistoryCheckpoint();
        });
        connect(shadowBackdrop,&QCheckBox::toggled,this,[this](bool on){
            if(lightSync)return;
            view->lighting.shadows.backdrop=on;refreshLighting();view->update();queueHistoryCheckpoint();
        });
        connect(shadowColour,&QPushButton::clicked,this,[this]{
            const QColor c=QColorDialog::getColor(view->lighting.shadows.colour,this,"Shadow colour");
            if(c.isValid()){view->lighting.shadows.colour=QColor(c.name());refreshLighting();view->update();queueHistoryCheckpoint();}
        });
        connect(resetShadows,&QPushButton::clicked,this,[this]{view->lighting.shadows=ShadowSettings{};refreshLighting();view->update();queueHistoryCheckpoint();});
        connect(lightSelector,&QComboBox::currentIndexChanged,this,[this](int i){
            if(i<0)return;
            view->selectedLight=i;refreshLighting();view->refreshLights();
        });
        connect(lightEnabled,&QCheckBox::toggled,this,[this](bool enabled){
            if(lightSync)return;
            currentLight().enabled=enabled;view->refreshLights();
        });
        connect(lightPower,&QSlider::valueChanged,this,[this](int value){
            if(lightSync)return;
            currentLight().intensity=value/100.f;view->refreshLights();
        });
        connect(lightAzimuth,&QSlider::valueChanged,this,[this](int value){
            if(lightSync)return;
            currentLight().azimuth=value;view->refreshLights();
        });
        connect(lightElevation,&QSlider::valueChanged,this,[this](int value){
            if(lightSync)return;
            currentLight().elevation=value;view->refreshLights();
        });
        connect(ambientPower,&QSlider::valueChanged,this,[this](int value){
            if(lightSync)return;
            view->lighting.ambient=value/100.f;view->refreshLights();
        });
        connect(lightColour,&QPushButton::clicked,this,[this]{
            const QColor chosen=QColorDialog::getColor(currentLight().colour,this,"Light colour",QColorDialog::DontUseNativeDialog);
            if(chosen.isValid())setLightColour(chosen);
        });
        connect(handles,&QCheckBox::toggled,this,[this](bool on){view->setLightHandles(on&&toolbox->currentIndex()==5&&dock->isVisible());});
        connect(resetLights,&QPushButton::clicked,this,[this]{auto rig=defaultLighting();rig.shadows=view->lighting.shadows;rig.reflection=view->lighting.reflection;rig.occlusion=view->lighting.occlusion;view->setLighting(rig);queueHistoryCheckpoint();});
        connect(view,&Viewport::lightSelected,this,[this](int i){lightSelector->setCurrentIndex(i);refreshLighting();});
        connect(view,&Viewport::lightingChanged,this,[this]{refreshLighting();});
        refreshLighting();
        auto *partPanel=page(6,"Selection properties");
        partHeading=new QLabel;partHeading->setTextFormat(Qt::PlainText);partHeading->setWordWrap(true);partPanel->addWidget(partHeading);
        auto *pickText=new QPushButton("Select text…");partPanel->addWidget(pickText);
        connect(pickText,&QPushButton::clicked,this,[this]{selectInspector(0);edit->setFocus();});
        auto *guide=new QLabel("Overrides apply only to the selected characters. Inherit follows the artwork's normal settings.");
        guide->setWordWrap(true);partPanel->addWidget(guide);
        partSettings=new QWidget;auto *partLayout=new QVBoxLayout(partSettings);partLayout->setContentsMargins(0,0,0,0);
        auto *partForm=new QFormLayout;partLayout->addLayout(partForm);partPanel->addWidget(partSettings);
        partDepth=new QSpinBox;partDepth->setRange(0,100);partDepth->setSpecialValueText("Inherit");partForm->addRow("Depth",partDepth);
        partWidth=new QSpinBox;partWidth->setRange(-1,MaxBevelWidth);partWidth->setSpecialValueText("Inherit");partForm->addRow("Bevel width",partWidth);
        partProfile=new QComboBox;partProfile->addItem("Inherit");partProfile->addItems(bevelProfiles());partForm->addRow("Bevel profile",partProfile);
        partFinish=new QComboBox;partFinish->addItem("Inherit");partFinish->addItems(surfaceFinishNames());partForm->addRow("Finish",partFinish);
        partTarget=new QComboBox;partTarget->addItems({"Front face","Extrusion","Bevel","Back face","Gradient end"});partForm->addRow("Surface",partTarget);
        partColour=new QPushButton;partForm->addRow("Colour",partColour);
        auto *inheritColour=new QPushButton("Inherit surface colour");partLayout->addWidget(inheritColour);
        auto *clearPart=new QPushButton("Clear selection overrides");partLayout->addWidget(clearPart);
        partPanel->addStretch();
        connect(partDepth,&QSpinBox::valueChanged,this,[this](int v){setPartProperty(PART_DEPTH,v?v:-1);});
        connect(partWidth,&QSpinBox::valueChanged,this,[this](int v){setPartProperty(PART_WIDTH,v);});
        connect(partProfile,&QComboBox::currentIndexChanged,this,[this](int v){setPartProperty(PART_PROFILE,v-1);});
        connect(partFinish,&QComboBox::currentIndexChanged,this,[this](int v){setPartProperty(PART_FINISH,v-1);});
        connect(partTarget,&QComboBox::currentIndexChanged,this,[this]{refreshPartControls();});
        connect(partColour,&QPushButton::clicked,this,[this]{
            const auto current=selectedPart();const int index=partTarget->currentIndex();
            if(index<0||!edit->textCursor().hasSelection())return;
            const auto colour=QColorDialog::getColor(partDisplayColour(current,index),this,"Selection colour",QColorDialog::DontUseNativeDialog);
            if(colour.isValid())setPartProperty(PART_COLOUR+index,colour.toRgb());
        });
        connect(inheritColour,&QPushButton::clicked,this,[this]{setPartProperty(PART_COLOUR+partTarget->currentIndex(),QColor());});
        connect(clearPart,&QPushButton::clicked,this,[this]{
            QTextCharFormat fmt;for(int k=PART_DEPTH;k<=PART_FINISH;++k)fmt.setProperty(k,-1);
            for(int k=0;k<5;++k)fmt.setProperty(PART_COLOUR+k,QColor());
            for(int k=0;k<TextureCount;++k)fmt.setProperty(PART_TEXTURE+k,QVariant::fromValue(TextureOverride{}));
            applyPartFormat(fmt);
        });
        auto *materialsPanel=page(7,"Advanced materials");
        auto *materialInfo=new QLabel("Advanced settings apply to the selected object. Lettering settings also apply to selected-character finish overrides. Lighting and background stay scene-wide.");
        materialInfo->setWordWrap(true);materialsPanel->addWidget(materialInfo);
        auto *matForm=new QFormLayout;materialsPanel->addLayout(matForm);
        materialFinishBox=new QComboBox;materialFinishBox->addItems(surfaceFinishNames());matForm->addRow("Finish",materialFinishBox);
        connect(materialFinishBox,&QComboBox::currentIndexChanged,finishBox,&QComboBox::setCurrentIndex);
        auto number=[&](const QString &name,int min,int max,const QString &suffix){
            auto *spin=new QSpinBox;spin->setRange(min,max);spin->setSuffix(suffix);matForm->addRow(name,spin);return spin;
        };
        materialRoughness=number("Roughness",0,100,"%");
        materialGloss=number("Gloss",0,100,"%");
        materialMetalness=number("Metallic",0,100,"%");
        materialReflections=number("Reflections",0,100,"%");
        materialTransmission=number("Transmission",0,100,"%");
        materialIor=new QDoubleSpinBox;materialIor->setDecimals(2);materialIor->setRange(1.00,2.50);materialIor->setSingleStep(.01);
        matForm->addRow("Refraction (IOR)",materialIor);
        materialRoughness->setToolTip("Lower roughness gives sharper reflections. Gloss is its inverse.");
        materialMetalness->setToolTip("Metal vs dielectric balance, for metal finishes only.");
        materialTransmission->setToolTip("Glass light transmission, visible in transparent PNG exports.");
        materialIor->setToolTip("Index of refraction, used for glass studio-environment ray bending.");
        connect(materialRoughness,&QSpinBox::valueChanged,this,[this](int value){
            editingMaterial().roughness=value;const QSignalBlocker block(materialGloss);materialGloss->setValue(100-value);view->update();queueHistoryCheckpoint();
        });
        connect(materialGloss,&QSpinBox::valueChanged,this,[this](int value){materialRoughness->setValue(100-value);});
        connect(materialMetalness,&QSpinBox::valueChanged,this,[this](int value){editingMaterial().metalness=value;view->update();queueHistoryCheckpoint();});
        connect(materialReflections,&QSpinBox::valueChanged,this,[this](int value){editingMaterial().reflections=value;view->update();queueHistoryCheckpoint();});
        connect(materialTransmission,&QSpinBox::valueChanged,this,[this](int value){editingMaterial().transmission=value;view->update();queueHistoryCheckpoint();});
        connect(materialIor,&QDoubleSpinBox::valueChanged,this,[this](double value){editingMaterial().ior=qRound(value*100);view->update();queueHistoryCheckpoint();});
        auto *resetMaterial=new QPushButton("Reset advanced settings");materialsPanel->addWidget(resetMaterial);
        connect(resetMaterial,&QPushButton::clicked,this,[this]{editingMaterial()=AdvancedMaterial{};syncAdvancedMaterial();view->update();queueHistoryCheckpoint();});
        materialsPanel->addStretch();syncAdvancedMaterial();
        auto *texturesPanel=page(8,"Surface textures");
        auto *textureForm=new QFormLayout;texturesPanel->addLayout(textureForm);
        textureScope=new QComboBox;textureScope->addItems({"Automatic","Selected text only","All lettering","All"});
        textureScope->setToolTip("Automatic: current object or highlighted text. All lettering: shared defaults. All: every letter and panel/frame.");
        textureForm->addRow("Apply to",textureScope);
        textureScopeLabel=new QLabel;textureScopeLabel->setWordWrap(true);textureScopeLabel->setTextFormat(Qt::PlainText);
        texturesPanel->addWidget(textureScopeLabel);
        connect(textureScope,&QComboBox::currentIndexChanged,this,[this]{syncTextureControls();});
        textureTarget=new QComboBox;textureTarget->addItems({"Front face","Back face","Bevel","Extrusion","All"});
        textureForm->addRow("Surface",textureTarget);
        auto *textureChecks=new QHBoxLayout;
        textureEnabled=new QCheckBox("Texture");textureChecks->addWidget(textureEnabled);
        textureTint=new QCheckBox("Tint");textureTint->setToolTip("Blend the texture with the surface colour instead of replacing it.");textureChecks->addWidget(textureTint);
        texturesPanel->addLayout(textureChecks);
        textureThumbnail=new QLabel;textureThumbnail->setMinimumHeight(100);textureThumbnail->setAlignment(Qt::AlignCenter);
        texturesPanel->addWidget(textureThumbnail);
        textureName=new QLabel;textureName->setTextFormat(Qt::PlainText);textureName->setWordWrap(true);texturesPanel->addWidget(textureName);
        textureImportButton=new QPushButton("Load texture…");texturesPanel->addWidget(textureImportButton);
        texturePresets=new QComboBox;texturePresets->addItems(texturePresetNames());textureForm->addRow("Preset",texturePresets);
        textureApplyButton=new QPushButton("Apply preset");texturesPanel->addWidget(textureApplyButton);
        textureRemoveButton=new QPushButton("Remove texture");texturesPanel->addWidget(textureRemoveButton);
        textureInheritButton=new QPushButton("Use all-lettering texture");texturesPanel->addWidget(textureInheritButton);
        textureInheritButton->setToolTip("Remove the selected characters’ override and restore the shared lettering texture.");
        auto *textureOptions=new QFormLayout;texturesPanel->insertLayout(3,textureOptions);
        auto spin=[&](const QString &label,int min,int max,const QString &suffix){
            auto *field=new QSpinBox;field->setRange(min,max);field->setSuffix(suffix);field->setKeyboardTracking(false);textureOptions->addRow(label,field);return field;
        };
        textureScale=spin("Tile size",10,400,"%");textureRotation=spin("Angle",-180,180,"°");
        textureX=spin("Offset X",-200,200,"%");textureY=spin("Offset Y",-200,200,"%");
        textureBump=spin("Bump",0,100,"%");
        textureScale->setToolTip("100% uses one texture tile per artwork height. Lower values repeat more often.");
        textureRotation->setToolTip("Texture rotation in degrees. The image preview rotates with this value.");
        textureBump->setToolTip("Brightness-based surface relief. Does not change the text geometry.");
        connect(textureTarget,&QComboBox::currentIndexChanged,this,[this]{syncTextureControls();});
        connect(textureEnabled,&QCheckBox::toggled,this,[this](bool on){
            if(!textureSync)mutateTexture([on](SurfaceTexture &t){if(!t.image.isNull())t.enabled=on;},true);
        });
        connect(textureTint,&QCheckBox::toggled,this,[this](bool on){
            if(!textureSync)mutateTexture([on](SurfaceTexture &t){t.tint=on;},true);
        });
        connect(textureImportButton,&QPushButton::clicked,this,[this]{
            if(Practice::refused("Importing a texture"))return;
            const auto path=QFileDialog::getOpenFileName(this,"Import raster texture",{},"Images (*.png *.jpg *.jpeg *.bmp *.webp *.tif *.tiff)");
            if(!path.isEmpty()&&!loadTextureFile(path))QMessageBox::warning(this,"Texture import",textureError);
        });
        connect(textureApplyButton,&QPushButton::clicked,this,[this]{
            if(!applyTexturePreset(texturePresets->currentIndex()))QMessageBox::warning(this,"Texture preset",textureError);
        });
        connect(textureRemoveButton,&QPushButton::clicked,this,[this]{mutateTexture([](SurfaceTexture &t){t=SurfaceTexture{};});});
        connect(textureInheritButton,&QPushButton::clicked,this,[this]{mutateTexture([](SurfaceTexture &){},false,true);});
        auto editTexture=[this](QSpinBox *field,int SurfaceTexture::*member){
            connect(field,&QSpinBox::valueChanged,this,[this,member](int v){
                if(!textureSync)mutateTexture([member,v](SurfaceTexture &t){t.*member=v;},true);
            });
        };
        editTexture(textureScale,&SurfaceTexture::scale);editTexture(textureRotation,&SurfaceTexture::rotation);
        editTexture(textureX,&SurfaceTexture::offsetX);editTexture(textureY,&SurfaceTexture::offsetY);
        editTexture(textureBump,&SurfaceTexture::bump);
        texturesPanel->addStretch();syncTextureControls();
        auto *designPanel=page(9,"Design settings");
        designHint=new QLabel;designHint->setWordWrap(true);designPanel->addWidget(designHint);
        auto *designForm=new QFormLayout;designPanel->addLayout(designForm);
        designModeBox=new QComboBox;designModeBox->addItems({"Text only","Button","Board","Board with cut-outs","Border"});
        designForm->addRow("Design",designModeBox);
        designShapeBox=new QComboBox;designShapeBox->setIconSize(QSize(28,22));designShapeBox->setMaxVisibleItems(14);
        designShapeBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);designShapeBox->setMinimumContentsLength(12);
        const auto shapeNames=designShapeNames();
        for(int i=0;i<shapeNames.size();++i)designShapeBox->addItem(shapeIcon(DesignShape(i),palette(),QSize(28,22)),shapeNames[i]);
        designForm->addRow("Shape",designShapeBox);
        browseShapes=new QPushButton("Browse shapes…");designForm->addRow("",browseShapes);
        connect(browseShapes,&QPushButton::clicked,this,[this]{
            ShapeGallery gallery(this,view->geometry.design.shape);
            if(gallery.exec()==QDialog::Accepted&&gallery.selected()>=0)designShapeBox->setCurrentIndex(gallery.selected());
        });
        svgLibraryButton=new QPushButton("SVG artwork library…");svgLibraryButton->setObjectName("svgLibraryButton");designForm->addRow("",svgLibraryButton);
        connect(svgLibraryButton,&QPushButton::clicked,this,[this]{showSvgLibrary();});
        svgImport=new QPushButton("Import SVG…");designForm->addRow("",svgImport);
        svgRemove=new QPushButton("Remove custom SVG");designForm->addRow("",svgRemove);
        svgName=new QLabel;svgName->setTextFormat(Qt::PlainText);svgName->setWordWrap(true);designForm->addRow(svgName);
        connect(svgImport,&QPushButton::clicked,this,[this]{
            if(Practice::refused("Importing SVG artwork"))return;
            const auto path=QFileDialog::getOpenFileName(this,"Import filled SVG shape",QDir::homePath(),"SVG vector artwork (*.svg)");
            if(!path.isEmpty()&&!loadSvgFile(path))QMessageBox::warning(this,"SVG shape import",svgError);
        });
        connect(svgRemove,&QPushButton::clicked,this,[this]{
            checkpointHistory();auto &d=view->geometry.design;
            d.useCustomShape=false;d.customShape=SvgShape{};d.svgSize=SvgSizeSettings{};syncDesignControls();view->rebuild();checkpointHistory();
        });
        svgSizeControls=new QGroupBox("SVG transform");svgSizeControls->setObjectName("svgSizeControls");
        auto *svgSizeForm=new QFormLayout(svgSizeControls);svgSizeForm->setContentsMargins(8,9,8,8);
        svgSizeReference=new QComboBox;svgSizeReference->setObjectName("svgSizeReference");
        svgSizeReference->addItems({"Relative to SVG","Fixed artwork size"});
        svgSizeReference->setToolTip("Relative: scale the original SVG and padding. Fixed: set actual width and height as percentages of the neutral artwork span, independent of padding.");
        svgSizeForm->addRow("Size reference",svgSizeReference);
        auto svgSpin=[&](const QString &label,const char *name,const QString &tip,int low,int high,int initial,const QString &suffix){
            auto *field=new QSpinBox;field->setObjectName(name);field->setRange(low,high);
            field->setValue(initial);field->setSingleStep(1);field->setSuffix(suffix);field->setKeyboardTracking(false);
            field->setToolTip(tip);svgSizeForm->addRow(label,field);return field;
        };
        svgWidth=svgSpin("Width (length)","svgWidth","Stretch or shrink the SVG horizontally without resizing the lettering.",MinSvgScale,MaxSvgScale,100," %");
        svgHeight=svgSpin("Height","svgHeight","Stretch or shrink the SVG vertically without resizing the lettering.",MinSvgScale,MaxSvgScale,100," %");
        svgLock=new QCheckBox("Lock original proportions");svgLock->setObjectName("svgLock");
        svgSizeForm->addRow(svgLock);
        svgPosX=svgSpin("X offset","svgPosX","Move only the SVG left or right. Positive values move right in its local plane.",-MaxSvgOffset,MaxSvgOffset,0," %");
        svgPosY=svgSpin("Y offset","svgPosY","Move only the SVG up or down. Positive values move up in its local plane.",-MaxSvgOffset,MaxSvgOffset,0," %");
        svgRotation=svgSpin("Rotation","svgRotation","Rotate the SVG around its own centre, counterclockwise for positive angles. The lettering stays still.",-MaxSvgRotation,MaxSvgRotation,0,"°");
        svgSizeReset=new QPushButton("Reset size");svgSizeReset->setObjectName("svgSizeReset");svgSizeForm->addRow(svgSizeReset);
        svgTransformReset=new QPushButton("Reset transformations");svgTransformReset->setObjectName("svgTransformReset");
        svgSizeForm->addRow(svgTransformReset);designForm->insertRow(2,svgSizeControls);
        connect(svgSizeReference,&QComboBox::currentIndexChanged,this,[this](int index){
            if(designSync)return;
            auto &d=view->geometry.design;auto &size=d.svgSize;
            const bool fixed=index==1;
            if(fixed==size.fixedSize||!d.customShape.valid())return;
            const auto dims=svgRelativeDimensions(d.customShape,d.padding);
            // Convert the unrotated dimensions, keeping the visible shape
            // as close as the integer controls and allowed ranges permit.
            if(fixed){
                size.width=qRound(std::clamp(size.width*dims.width()/100.,double(MinSvgDimension),double(MaxSvgDimension)));
                size.height=qRound(std::clamp(size.height*dims.height()/100.,double(MinSvgDimension),double(MaxSvgDimension)));
            }else{
                size.width=qRound(std::clamp(size.width*100./dims.width(),double(MinSvgScale),double(MaxSvgScale)));
                size.height=qRound(std::clamp(size.height*100./dims.height(),double(MinSvgScale),double(MaxSvgScale)));
                if(size.width!=size.height)size.lockOriginal=false;
            }
            size.fixedSize=fixed;syncDesignControls();view->rebuild();queueHistoryCheckpoint();
        });
        auto adjustSvgSize=[this](bool horizontal,int value){
            if(designSync)return;
            auto &size=view->geometry.design.svgSize;
            if(size.lockOriginal&&size.fixedSize){
                // Fixed dimensions link the current aspect ratio, not the
                // source dimensions. Constrain both together at the limits.
                const int old=horizontal?size.width:size.height,other=horizontal?size.height:size.width;
                const double ratio=double(other)/old;
                const int low=std::min(old,std::max(MinSvgDimension,int(std::ceil(MinSvgDimension/ratio))));
                const int high=std::max(old,std::min(MaxSvgDimension,int(std::floor(MaxSvgDimension/ratio))));
                const int target=std::clamp(value,low,high);
                const int linked=std::clamp(qRound(target*ratio),MinSvgDimension,MaxSvgDimension);
                if(horizontal){size.width=target;size.height=linked;}else{size.height=target;size.width=linked;}
            }else if(size.lockOriginal)size.width=size.height=value;
            else if(horizontal)size.width=value;else size.height=value;
            const QSignalBlocker a(svgWidth),b(svgHeight);svgWidth->setValue(size.width);svgHeight->setValue(size.height);
            view->rebuild();queueHistoryCheckpoint();
        };
        connect(svgWidth,&QSpinBox::valueChanged,this,[adjustSvgSize](int value){adjustSvgSize(true,value);});
        connect(svgHeight,&QSpinBox::valueChanged,this,[adjustSvgSize](int value){adjustSvgSize(false,value);});
        connect(svgLock,&QCheckBox::toggled,this,[this](bool lock){
            if(designSync)return;
            auto &size=view->geometry.design.svgSize;size.lockOriginal=lock;
            if(lock&&!size.fixedSize){size.height=size.width;const QSignalBlocker block(svgHeight);svgHeight->setValue(size.height);}
            view->rebuild();queueHistoryCheckpoint();
        });
        auto bindSvgTransform=[this](QSpinBox *field,int SvgSizeSettings::*member){
            connect(field,&QSpinBox::valueChanged,this,[this,member](int value){
                if(designSync)return;view->geometry.design.svgSize.*member=value;view->rebuild();queueHistoryCheckpoint();
            });
        };
        bindSvgTransform(svgPosX,&SvgSizeSettings::offsetX);bindSvgTransform(svgPosY,&SvgSizeSettings::offsetY);
        bindSvgTransform(svgRotation,&SvgSizeSettings::rotation);
        connect(svgSizeReset,&QPushButton::clicked,this,[this]{
            auto &d=view->geometry.design;auto &size=d.svgSize;
            if(size.fixedSize){
                const auto dims=svgRelativeDimensions(d.customShape,d.padding);
                size.width=std::clamp(qRound(dims.width()),MinSvgDimension,MaxSvgDimension);
                size.height=std::clamp(qRound(dims.height()),MinSvgDimension,MaxSvgDimension);
            }else size.width=size.height=100;
            syncDesignControls();view->rebuild();queueHistoryCheckpoint();
        });
        connect(svgTransformReset,&QPushButton::clicked,this,[this]{
            view->geometry.design.svgSize=SvgSizeSettings{};
            syncDesignControls();view->rebuild();queueHistoryCheckpoint();
        });
        auto *letteringGroup=new QGroupBox("Lettering transformations");letteringGroup->setObjectName("letteringTransformControls");
        auto *letteringForm=new QFormLayout(letteringGroup);letteringForm->setContentsMargins(8,9,8,8);
        auto letteringSpin=[&](const QString &label,const char *name,const QString &tip,int low,int high,int initial,const QString &suffix){
            auto *field=new QSpinBox;field->setObjectName(name);field->setRange(low,high);field->setValue(initial);
            field->setSuffix(suffix);field->setKeyboardTracking(false);field->setToolTip(tip);letteringForm->addRow(label,field);return field;
        };
        letterWidth=letteringSpin("Width (length)","letterWidth","Resize all lettering horizontally, independently of the panel.",MinLetteringScale,MaxLetteringScale,100," %");
        letterHeight=letteringSpin("Height","letterHeight","Resize all lettering vertically, independently of the panel.",MinLetteringScale,MaxLetteringScale,100," %");
        letterLock=new QCheckBox("Lock original proportions");letterLock->setObjectName("letterLock");
        letterLock->setToolTip("Restore the original text aspect ratio, then resize both dimensions together.");letteringForm->addRow(letterLock);
        letterX=letteringSpin("X position","letterX","Positive moves right in the artwork plane, as a percentage of the original artwork span.",-MaxLetteringOffset,MaxLetteringOffset,0," %");
        letterY=letteringSpin("Y position","letterY","Positive moves up in the artwork plane, as a percentage of the original artwork span.",-MaxLetteringOffset,MaxLetteringOffset,0," %");
        letterRotation=letteringSpin("Rotation","letterRotation","Rotate all lettering in its own plane. Positive is counterclockwise; the panel does not rotate.",-MaxLetteringRotation,MaxLetteringRotation,0,"°");
        letterMatchSvg=new QPushButton("Match SVG rotation");letterMatchSvg->setObjectName("letterMatchSvg");
        letterMatchSvg->setToolTip("Copy the current SVG angle once. Lettering and SVG remain independently editable.");letteringForm->addRow(letterMatchSvg);
        letterReset=new QPushButton("Reset lettering transformations");letterReset->setObjectName("letterReset");letteringForm->addRow(letterReset);
        designForm->insertRow(2,letteringGroup);
        auto adjustLettering=[this](bool horizontal,int value){
            if(designSync)return;
            auto &t=view->geometry.lettering;
            if(t.lockOriginal)t.width=t.height=value;
            else if(horizontal)t.width=value;else t.height=value;
            const QSignalBlocker a(letterWidth),b(letterHeight);letterWidth->setValue(t.width);letterHeight->setValue(t.height);
            view->rebuild();queueHistoryCheckpoint();
        };
        connect(letterWidth,&QSpinBox::valueChanged,this,[adjustLettering](int value){adjustLettering(true,value);});
        connect(letterHeight,&QSpinBox::valueChanged,this,[adjustLettering](int value){adjustLettering(false,value);});
        connect(letterLock,&QCheckBox::toggled,this,[this](bool lock){
            if(designSync)return;
            auto &t=view->geometry.lettering;t.lockOriginal=lock;
            if(lock){t.height=t.width;const QSignalBlocker b(letterHeight);letterHeight->setValue(t.height);}
            view->rebuild();queueHistoryCheckpoint();
        });
        auto bindLettering=[this](QSpinBox *field,int LetteringTransform::*member){
            connect(field,&QSpinBox::valueChanged,this,[this,member](int value){
                if(designSync)return;view->geometry.lettering.*member=value;view->rebuild();queueHistoryCheckpoint();
            });
        };
        bindLettering(letterX,&LetteringTransform::offsetX);bindLettering(letterY,&LetteringTransform::offsetY);
        bindLettering(letterRotation,&LetteringTransform::rotation);
        connect(letterMatchSvg,&QPushButton::clicked,this,[this]{letterRotation->setValue(view->geometry.design.svgSize.rotation);});
        connect(letterReset,&QPushButton::clicked,this,[this]{
            view->geometry.lettering=LetteringTransform{};syncDesignControls();view->rebuild();queueHistoryCheckpoint();
        });
        auto designSpin=[&](const QString &label,int low,int high,const QString &suffix){
            auto *field=new QSpinBox;field->setRange(low,high);field->setSuffix(suffix);
            field->setKeyboardTracking(false);designForm->addRow(label,field);return field;
        };
        designPadding=designSpin("Padding",5,100," %");
        designThickness=designSpin("Panel depth",2,100," %");
        designBorder=designSpin("Frame width",2,40," %");
        designBevel=designSpin("Edge bevel",0,36,"");
        designProfile=new QComboBox;designProfile->addItems(bevelProfiles());designForm->addRow("Edge profile",designProfile);
        designColour=new QPushButton;designForm->addRow("Panel front",designColour);
        designFinishBox=new QComboBox;designFinishBox->addItems(surfaceFinishNames());designForm->addRow("Panel finish",designFinishBox);
        connect(designModeBox,&QComboBox::currentIndexChanged,this,[this](int i){if(!designSync)setDesignMode(DesignMode(i),false);});
        connect(designShapeBox,&QComboBox::currentIndexChanged,this,[this](int i){
            if(designSync||i<0||i>int(DesignShape::Count))return;
            auto &d=view->geometry.design;
            if(i==int(DesignShape::Count)&&!d.customShape.valid())return;
            checkpointHistory();d.useCustomShape=i==int(DesignShape::Count);
            if(!d.useCustomShape)d.shape=DesignShape(i);
            syncDesignControls();view->rebuild();checkpointHistory();
        });
        auto bindDesign=[&](QSpinBox *field,int DesignSettings::*member){
            connect(field,&QSpinBox::valueChanged,this,[this,member](int n){
                if(!designSync){view->geometry.design.*member=n;view->rebuild();syncEditingTarget();queueHistoryCheckpoint();}
            });
        };
        bindDesign(designPadding,&DesignSettings::padding);bindDesign(designThickness,&DesignSettings::thickness);
        bindDesign(designBorder,&DesignSettings::borderWidth);bindDesign(designBevel,&DesignSettings::bevel);
        connect(designProfile,&QComboBox::currentIndexChanged,this,[this](int i){
            if(!designSync){view->geometry.design.profile=i;view->rebuild();syncEditingTarget();queueHistoryCheckpoint();}
        });
        connect(designFinishBox,&QComboBox::currentIndexChanged,this,[this](int i){
            if(!designSync){view->geometry.design.finish=i;syncEditingTarget();view->update();queueHistoryCheckpoint();}
        });
        connect(designColour,&QPushButton::clicked,this,[this]{
            const QColor c=QColorDialog::getColor(view->geometry.design.colour,this,"Panel colour");
            if(c.isValid()){view->geometry.design.colour=c;syncDesignControls();syncEditingTarget();view->update();queueHistoryCheckpoint();}
        });
        resetPanelColours=new QPushButton("Reset other panel colours");
        designPanel->addWidget(resetPanelColours);connect(resetPanelColours,&QPushButton::clicked,this,[this]{
            if(view->geometry.design.mode==DesignMode::Text)return;
            view->geometry.design.surfaceOverrides={};syncColours();view->update();queueHistoryCheckpoint();
        });
        auto *designToolsInfo=new QLabel("Choose Panel / Frame above, then open Extrusion, Bevel, Surface colours, Materials or Textures for full independent editing.");
        designToolsInfo->setWordWrap(true);designPanel->addWidget(designToolsInfo);
        designPanel->addStretch();syncDesignControls();refreshObjectTarget();syncEditingTarget();
        connect(objectTarget,&QComboBox::currentIndexChanged,this,[this](int){syncEditingTarget();});
        refreshPartControls();
        toolbox->addItem(shadowScroll,toolIcon(10),"Cast shadows");
        auto *reflectionPanel=page(11,"Floor reflection");
        auto *reflectionForm=new QFormLayout;reflectionPanel->addLayout(reflectionForm);
        reflectionEnabled=new QCheckBox("Enable floor reflection");reflectionForm->addRow(reflectionEnabled);
        reflectionOpacity=slider(reflectionForm,"Strength %",0,100,48);
        reflectionLength=slider(reflectionForm,"Length %",10,100,48);
        reflectionGap=slider(reflectionForm,"Gap %",0,30,2);
        reflectionFade=slider(reflectionForm,"Fade %",0,100,100);
        reflectionLength->setToolTip("Mirror height relative to the posed artwork. Fit artwork includes the reflection.");
        reflectionGap->setToolTip("Space between the artwork and its reflection, relative to artwork height.");
        reflectionFade->setToolTip("100% fades out the far end; 0% keeps the full reflection at even strength.");
        auto *reflectionHint=new QLabel("Reflects the actual lettering, board or frame below the artwork. The reflection matches surface colours, textures and lighting, including transparent exports.");
        reflectionHint->setWordWrap(true);reflectionPanel->addWidget(reflectionHint);
        auto *resetReflection=new QPushButton("Reset reflection");reflectionPanel->addWidget(resetReflection);reflectionPanel->addStretch();
        auto bindReflection=[&](QSlider *control,int ReflectionSettings::*member){
            connect(control,&QSlider::valueChanged,this,[this,member](int value){
                if(lightSync)return;
                view->lighting.reflection.*member=value;view->update();queueHistoryCheckpoint();
            });
        };
        bindReflection(reflectionOpacity,&ReflectionSettings::opacity);
        bindReflection(reflectionLength,&ReflectionSettings::length);
        bindReflection(reflectionGap,&ReflectionSettings::gap);
        bindReflection(reflectionFade,&ReflectionSettings::fade);
        connect(reflectionEnabled,&QCheckBox::toggled,this,[this](bool on){
            if(lightSync)return;
            view->lighting.reflection.enabled=on;refreshLighting();view->update();queueHistoryCheckpoint();
        });
        connect(resetReflection,&QPushButton::clicked,this,[this]{view->lighting.reflection=ReflectionSettings{};refreshLighting();view->update();queueHistoryCheckpoint();});
        auto *occlusionPanel=page(12,"Ambient occlusion");
        auto *occlusionForm=new QFormLayout;occlusionPanel->addLayout(occlusionForm);
        occlusionEnabled=new QCheckBox("Enable ambient occlusion");occlusionForm->addRow(occlusionEnabled);
        occlusionStrength=slider(occlusionForm,"Strength %",0,100,75);
        occlusionRadius=slider(occlusionForm,"Radius %",2,60,25);
        occlusionRadius->setToolTip("Contact shading radius as a percentage of the artwork height.");
        occlusionStrength->setToolTip("Adjust the amount of contact shading without changing the scene lights or alpha.");
        auto *aoHint=new QLabel("Adds depth where nearby surfaces block ambient light. Adjust radius for tight creases or broader contact shading.");
        aoHint->setWordWrap(true);occlusionPanel->addWidget(aoHint);
        auto *resetOcclusion=new QPushButton("Reset occlusion");occlusionPanel->addWidget(resetOcclusion);occlusionPanel->addStretch();
        auto bindOcclusion=[&](QSlider *control,int AmbientOcclusionSettings::*member){
            connect(control,&QSlider::valueChanged,this,[this,member](int value){
                if(lightSync)return;
                view->lighting.occlusion.*member=value;view->update();queueHistoryCheckpoint();
            });
        };
        bindOcclusion(occlusionStrength,&AmbientOcclusionSettings::strength);
        bindOcclusion(occlusionRadius,&AmbientOcclusionSettings::radius);
        connect(occlusionEnabled,&QCheckBox::toggled,this,[this](bool on){
            if(lightSync)return;
            view->lighting.occlusion.enabled=on;refreshLighting();view->update();queueHistoryCheckpoint();
        });
        connect(resetOcclusion,&QPushButton::clicked,this,[this]{view->lighting.occlusion=AmbientOcclusionSettings{};refreshLighting();view->update();queueHistoryCheckpoint();});
        auto *backgroundPanel=page(13,"Background settings");
        auto *bgForm=new QFormLayout;backgroundPanel->addLayout(bgForm);
        bgMode=new QComboBox;bgMode->addItems({"Solid colour","Linear gradient","Radial gradient","Image"});bgForm->addRow("Type",bgMode);
        bgPreset=new QComboBox;bgPreset->addItems({"Choose a studio preset…","Midnight spotlight","Silver studio","Warm champagne","Ocean blue","Deep violet","Soft daylight","Graphite"});bgForm->addRow("Presets",bgPreset);
        bgPrimary=new QPushButton;bgSecondary=new QPushButton;
        bgForm->addRow("Base / start",bgPrimary);bgForm->addRow("End colour",bgSecondary);
        bgAngle=slider(bgForm,"Angle °",0,360,90);bgCX=slider(bgForm,"Centre X %",0,100,50);
        bgCY=slider(bgForm,"Centre Y %",0,100,50);bgRadius=slider(bgForm,"Radius %",20,200,100);
        bgFit=new QComboBox;bgFit->addItems({"Fit (whole image)","Fill (crop to cover)","Stretch"});bgForm->addRow("Image fit",bgFit);
        bgOpacity=slider(bgForm,"Image opacity %",0,100,100);
        bgFile=new QLabel;bgFile->setWordWrap(true);backgroundPanel->addWidget(bgFile);
        bgLoad=new QPushButton("Load background image…");bgRemove=new QPushButton("Remove image");
        backgroundPanel->addWidget(bgLoad);backgroundPanel->addWidget(bgRemove);
        auto *bgHint=new QLabel("Backgrounds are scene-wide and stay fixed while you rotate the artwork. Transparent exports omit the backdrop. Studio presets are visual backgrounds, not lighting changes.");
        bgHint->setWordWrap(true);backgroundPanel->addWidget(bgHint);
        auto *bgReset=new QPushButton("Reset background");backgroundPanel->addWidget(bgReset);backgroundPanel->addStretch();
        connect(bgMode,&QComboBox::currentIndexChanged,this,[this](int i){
            if(bgSync)return;view->backdrop.mode=BackgroundMode(i);refreshBackground();view->update();queueHistoryCheckpoint();
        });
        connect(bgFit,&QComboBox::currentIndexChanged,this,[this](int i){
            if(bgSync)return;view->backdrop.fit=BackgroundFit(i);view->update();queueHistoryCheckpoint();
        });
        auto bindBg=[&](QSlider *control,int BackgroundSettings::*member){
            connect(control,&QSlider::valueChanged,this,[this,member](int value){
                if(bgSync)return;view->backdrop.*member=value;view->update();queueHistoryCheckpoint();
            });
        };
        bindBg(bgAngle,&BackgroundSettings::angle);bindBg(bgCX,&BackgroundSettings::centerX);bindBg(bgCY,&BackgroundSettings::centerY);
        bindBg(bgRadius,&BackgroundSettings::radius);bindBg(bgOpacity,&BackgroundSettings::opacity);
        auto chooseBg=[this](bool end){
            auto &c=end?view->backdrop.secondary:view->background;
            const auto chosen=QColorDialog::getColor(c,this,end?"Gradient end colour":"Background base colour",QColorDialog::DontUseNativeDialog);
            if(!chosen.isValid())return;checkpointHistory();c=chosen;refreshBackground();syncColourControls();view->update();queueHistoryCheckpoint();
        };
        connect(bgPrimary,&QPushButton::clicked,this,[chooseBg]{chooseBg(false);});
        connect(bgSecondary,&QPushButton::clicked,this,[chooseBg]{chooseBg(true);});
        connect(bgPreset,&QComboBox::activated,this,[this](int i){if(i>0){applyBackgroundPreset(i);bgPreset->setCurrentIndex(0);}});
        connect(bgLoad,&QPushButton::clicked,this,[this]{
            if(Practice::refused("Loading a picture"))return;
            const auto path=QFileDialog::getOpenFileName(this,"Load background image",QDir::homePath(),"Raster images (*.png *.jpg *.jpeg *.bmp *.webp *.tif *.tiff)");
            if(!path.isEmpty()&&!loadBackgroundFile(path))QMessageBox::warning(this,"Background import",bgError);
        });
        connect(bgRemove,&QPushButton::clicked,this,[this]{
            checkpointHistory();view->backdrop.image=SurfaceTexture{};refreshBackground();view->update();queueHistoryCheckpoint();
        });
        connect(bgReset,&QPushButton::clicked,this,[this]{
            checkpointHistory();view->backdrop=BackgroundSettings{};view->background=initialProject.look.background;refreshBackground();syncColourControls();view->update();queueHistoryCheckpoint();
        });
        refreshBackground();
        refreshLighting();
        connect(toolbox,&QToolBox::currentChanged,this,[this](int i){
            if(i>=0&&i<int(quick.size()))quick[size_t(i)]->setChecked(true);
            view->setLightHandles(i==5&&handles->isChecked()&&dock->isVisible());
            if(i==1||i==6)refreshPartControls();
        });
        connect(dock,&QDockWidget::visibilityChanged,this,[this](bool on){view->setLightHandles(on&&toolbox->currentIndex()==5&&handles->isChecked());});
        animationPanel=new AnimationPanel;
        animationDock=new QDockWidget("Animation timeline",this);
        animationDock->setObjectName("animationDock");
        animationDock->setAllowedAreas(Qt::BottomDockWidgetArea);
        animationDock->setFeatures(QDockWidget::DockWidgetClosable);
        animationDock->setWidget(animationPanel);
        addDockWidget(Qt::BottomDockWidgetArea,animationDock);
        animationDock->hide();
        auto *animationAction=animationDock->toggleViewAction();animationAction->setText("Animation");
        animationAction->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
        animationAction->setToolTip("Show or hide the animation timeline");
        auto *animationMenu=menuBar()->addMenu("&Animation");animationMenu->setToolTipsVisible(true);animationMenu->addAction(animationAction);
        auto *animatePlay=animationMenu->addAction("Play preview");
        auto *animatePause=animationMenu->addAction("Pause preview");
        auto *animateStop=animationMenu->addAction("Stop preview");
        connect(animatePlay,&QAction::triggered,this,[this]{animationDock->show();animationPanel->play();});
        connect(animatePause,&QAction::triggered,this,[this]{animationPanel->pause();});
        connect(animateStop,&QAction::triggered,this,[this]{animationPanel->stop();});
        auto *productionAction=animationMenu->addAction("Production Studio…");
        productionAction->setObjectName("productionStudioAction");
        connect(productionAction,&QAction::triggered,this,[this]{openProduction();});
        productionAction->setIcon(toolIcon(14));productionAction->setToolTip("Combine artwork, text and SVG layers in timed scenes, and animate them with keyframes");
        animationAction->setIcon(toolIcon(15));
        // One dropdown on the toolbar. The menu bar keeps its own names, so the
        // timeline entry here is a second action that follows the first.
        exportMotion->setIcon(toolIcon(16));
        exportMotion->setToolTip("Export the current artwork's animation as video, GIF or PNG frames");
        auto *animationDrop=new QMenu("Animation",this);animationDrop->setToolTipsVisible(true);
        auto *studioEntry=animationDrop->addAction(toolIcon(15),"Animation Studio");studioEntry->setCheckable(true);
        studioEntry->setToolTip(animationAction->toolTip());
        auto follow=[studioEntry,animationAction]{studioEntry->setChecked(animationAction->isChecked());studioEntry->setEnabled(animationAction->isEnabled());};
        connect(animationAction,&QAction::changed,studioEntry,follow);follow();
        connect(studioEntry,&QAction::triggered,animationAction,[animationAction]{animationAction->trigger();});
        animationDrop->addAction(productionAction);animationDrop->addSeparator();animationDrop->addAction(exportMotion);
        auto *dropAction=animationDrop->menuAction();dropAction->setObjectName("animationToolbarMenu");
        dropAction->setIconText("Animation ▾");dropAction->setIcon(toolIcon(15));dropAction->setToolTip("Animation Studio, Production Studio and animation export");
        commands->addAction(dropAction);
        if(auto *button=qobject_cast<QToolButton*>(commands->widgetForAction(dropAction))){
            button->setPopupMode(QToolButton::InstantPopup);button->setAccessibleName("Animation menu");
            // The arrow is in the text; the style's own is tiny and in a corner.
            button->setStyleSheet("QToolButton::menu-indicator { image: none; }");
        }
        animationMenu->addSeparator();animationMenu->addAction(exportMotion);
        auto *togglePreview=animationMenu->addAction("Play / pause preview");togglePreview->setShortcut(QKeySequence("Ctrl+Space"));
        connect(togglePreview,&QAction::triggered,this,[this]{animationDock->show();if(animationPanel->playing())animationPanel->pause();else animationPanel->play();});
        animationPanel->settingsChanged=[this]{queueHistoryCheckpoint();};
        animationPanel->poseChanged=[this](AnimationSample sample){view->setAnimationSample(sample);};
        animationPanel->exportRequested=[this]{exportAnimation();};
        animationPanel->beginPreviewSession=[this]{return view->beginAnimationRender(captureProject());};
        animationPanel->endPreviewSession=[this]{view->endAnimationRender();};
        animationPanel->renderPreviewFrame=[this](const AnimationSettings &a,int frame,QSize size){
            RasterOptions opt;opt.size=size;opt.meshQuality=0;opt.antialias=true;
            const auto sample=animationSample(a,frame);return view->renderExport(opt,nullptr,0,&sample,true).image;
        };
        animationPanel->timelineTargets=[this]{return makeTextMesh(view->text,view->font,view->geometry,false,MotionScope::Character).timelineTargets;};
        auto *professionalTimeline=animationMenu->addAction("Professional timeline…");professionalTimeline->setToolTip("Animate the current artwork with keyframes (◆)");
        connect(professionalTimeline,&QAction::triggered,this,[this]{animationDock->show();animationPanel->openProfessionalTimeline();});
        connect(animationDock,&QDockWidget::visibilityChanged,this,[this](bool on){if(!on)animationPanel->stop();});
        selectInspector(2);
        statusBar()->showMessage("Development preview • OpenGL 3.3");
        recoveryStatus=new QLabel("Recovery: ready");
        recoveryStatus->setObjectName("recoveryStatus");
        recoveryStatus->setToolTip("Automatic local recovery copies every 30 seconds for unsaved artwork.");
        statusBar()->addPermanentWidget(recoveryStatus);
        graphicsStatus=new QLabel("GPU: Initializing…");graphicsStatus->setObjectName("graphicsStatus");
        statusBar()->addPermanentWidget(graphicsStatus);
        statusBar()->addPermanentWidget(new QLabel("Drag to rotate · Shift: fine · Ctrl+drag: move · Wheel: zoom"));
        QTimer::singleShot(600,this,[this]{refreshGraphicsStatus();if(!view->ready)statusBar()->showMessage("Graphics initialization failed: "+view->failure);});
        connect(view,&Viewport::geometryChanged,this,[this]{refreshGraphicsStatus();});
        initialProject=captureProject();
        connect(&practice,&Practice::Session::changed,this,[this]{
            if(practice.problem().isEmpty()||(learning&&learning->isVisible()))return;
            auto *over=QApplication::activeModalWidget();showLearning(over&&over->objectName()=="productionStudio"?over:this); // says what went wrong
        });
        connect(&practice,&Practice::Session::returned,this,[this]{
            auto *over=QApplication::activeModalWidget(); // another open window is left alone
            if(!over||over->objectName()=="productionStudio")showLearning(over?over:this);
        });
        setProjectIdentity(QString(),false);
        // The document contains more than text: drag gestures, colour and
        // material controls also count as modifications. Compare the canonical
        // editable state for the title and always check synchronously before
        // a potentially destructive action.
        resetHistory();
        recoveryTimer=new QTimer(this);recoveryTimer->setInterval(30000);
        connect(recoveryTimer,&QTimer::timeout,this,[this]{autoRecovery(false);});recoveryTimer->start();
        qApp->installEventFilter(this);
        auto *dirtyTimer=new QTimer(this);dirtyTimer->setInterval(300);
        connect(dirtyTimer,&QTimer::timeout,this,[this]{
            if(historyMouse)updateDirtyIndicator();else checkpointHistory();
        });dirtyTimer->start();
    }
    ~Window() override {if(qApp)qApp->removeEventFilter(this);}
    static void applyTheme(bool light){
        if(light){qApp->setPalette(qApp->style()->standardPalette());return;}
        QPalette p;
        p.setColor(QPalette::Window,QColor("#232831"));p.setColor(QPalette::WindowText,QColor("#ecf0f5"));
        p.setColor(QPalette::Base,QColor("#171c23"));p.setColor(QPalette::AlternateBase,QColor("#2a313b"));
        p.setColor(QPalette::Text,QColor("#ecf0f5"));p.setColor(QPalette::Button,QColor("#303844"));
        p.setColor(QPalette::ButtonText,QColor("#ecf0f5"));p.setColor(QPalette::Highlight,QColor("#37b9d1"));
        p.setColor(QPalette::HighlightedText,QColor("#101820"));p.setColor(QPalette::ToolTipBase,QColor("#e7edf4"));
        p.setColor(QPalette::ToolTipText,QColor("#101820"));p.setColor(QPalette::PlaceholderText,QColor("#a1aab7"));
        p.setColor(QPalette::Disabled,QPalette::Text,QColor("#828b99"));p.setColor(QPalette::Disabled,QPalette::ButtonText,QColor("#828b99"));
        qApp->setPalette(p);
    }
    bool checkLayout(const QString &compact,const QString &large){
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::sendPostedEvents();QApplication::processEvents();};
        auto fail=[this](const char *reason){
            qCritical()<<"Workspace layout failed:"<<reason<<"window"<<sizeHint()<<width()<<height()<<"canvas"<<view->size()
                       <<"dock"<<dock->size()<<dock->isVisible()<<"page"<<toolbox->currentIndex();
            return false;
        };
        resize(1280,800);dock->show();selectInspector(2);settle();
        if(dockWidgetArea(dock)!=Qt::RightDockWidgetArea||toolBarArea(rail)!=Qt::LeftToolBarArea||
            commands->y()>=view->y()||view->width()<width()*.62||view->height()<height()*.72)return fail("compact canvas or docking");
        if(!compact.isEmpty()&&!grab().save(compact))return fail("save compact screenshot");
        for(int i=0;i<int(quick.size());++i){
            quick[size_t(i)]->trigger();settle();
            if(toolbox->currentIndex()!=i||!dock->isVisible()||!quick[size_t(i)]->isChecked())return fail("quick tool selection");
        }
        selectInspector(0);settle();
        const auto oldText=view->text;
        // Isolate this test edit from the initial document population.
        resetHistory();
        auto cur=edit->textCursor();cur.movePosition(QTextCursor::End);edit->setTextCursor(cur);
        edit->insertPlainText("!");settle();if(view->text!=oldText+"!")return fail("edit not reflected");
        stepHistory(-1);settle();if(view->text!=oldText)return fail("undo not reflected");
        const int before=view->width();dock->hide();settle();if(view->width()<=before)return fail("hiding inspector did not enlarge canvas");
        selectInspector(2);settle();if(!dock->isVisible()||toolbox->currentIndex()!=2)return fail("restoring inspector");
        resize(1920,1080);resizeDocks({dock},{300},Qt::Horizontal);settle();
        if(view->width()<width()*.73||view->height()<height()*.80)return fail("large canvas");
        if(!large.isEmpty()&&!grab().save(large))return fail("save large screenshot");
        qInfo()<<"Workspace layout passed: compact/large canvas, dock, rail, editing, hide/show";return true;
    }
    bool checkSmoothWorkspace(const QString &full,const QString &close){
        selectInspector(4);QApplication::processEvents();
        if(!view->ready)return false;
        // Original in-app headline with deliberately contrasting colours to
        // make surface discontinuities easy to inspect at high zoom.
        view->color=QColor("#c8a83c");view->flank=QColor("#8d6a39");view->edgeColour=QColor("#eeeeee");
        view->backColour=view->color;view->background=QColor("#080a0d");syncColours();
        quality->setCurrentIndex(1);view->rebuild();QApplication::processEvents();
        if(view->grabFramebuffer().isNull()||(!full.isEmpty()&&!grab().save(full)))return false;
        quality->setCurrentIndex(2);view->zoom=3.4f;refreshAngles();view->rebuild();QApplication::processEvents();
        const auto im=view->grabFramebuffer();
        if(im.isNull()||view->geometry.quality!=MeshQuality::Ultra)return false;
        int lit=0;
        for(int yy=0;yy<im.height();yy+=4)for(int xx=0;xx<im.width();xx+=4){
            const auto p=im.pixelColor(xx,yy);if(p.red()>90&&p.green()>50)++lit;
        }
        if(lit<100||(!close.isEmpty()&&!grab().save(close)))return false;
        qInfo()<<"High and Ultra render close-up passed; visible samples:"<<lit;
        return true;
    }
    bool checkUndoWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Artwork history QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output folder");
        auto state=[&]{return nativeProjectState(captureProject());};
        auto key=[&](QWidget *widget,int k,Qt::KeyboardModifiers mods,const QString &input=QString()){
            widget->setFocus();QKeyEvent event(QEvent::KeyPress,k,mods,input);
            QApplication::sendEvent(widget,&event);settle();
        };
        auto navigation=[&](QWidget *widget,int k,Qt::KeyboardModifiers mods){
            widget->setFocus();
            QKeyEvent overrideEvent(QEvent::ShortcutOverride,k,mods);
            overrideEvent.ignore();QApplication::sendEvent(widget,&overrideEvent);
            if(!overrideEvent.isAccepted())return false;
            key(widget,k,mods);return true;
        };
        auto undo=[&](QWidget *w){return navigation(w,Qt::Key_Z,Qt::ControlModifier);};
        auto redo=[&](QWidget *w,bool alt){return navigation(w,alt?Qt::Key_Y:Qt::Key_Z,
            alt?Qt::KeyboardModifiers(Qt::ControlModifier):Qt::KeyboardModifiers(Qt::ControlModifier|Qt::ShiftModifier));};
        std::vector<QByteArray> states;
        auto remember=[&](){
            checkpointHistory();settle();
            const auto now=state();
            if(!states.empty()&&now==states.back())return false;
            states.push_back(now);
            return history.size()==states.size()&&historyIndex+1==states.size();
        };
        resize(1600,900);selectInspector(0);settle();
        auto c=edit->textCursor();c.movePosition(QTextCursor::End);edit->setTextCursor(c);resetHistory();
        if(!remember()||undoAction->isEnabled()||redoAction->isEnabled()||edit->isUndoRedoEnabled())return fail("empty global history");
        if(!undo(edit)||state()!=states.front())return fail("undo with empty history");
        const auto initialText=view->text;
        key(edit,Qt::Key_X,Qt::NoModifier,"x");
        if(view->text!=initialText+"x"||!remember()||!undoAction->isEnabled())return fail("text keyboard edit");
        // Actual keyboard input must be recorded before any dirty timer ticks.
        selectInspector(1);depth->setValue(31);
        if(!remember()||std::abs(view->geometry.depth-.31f)>.00001f)return fail("global depth edit");
        selectInspector(0);c=edit->textCursor();c.setPosition(0);c.setPosition(1,QTextCursor::KeepAnchor);
        edit->setTextCursor(c);checkpointHistory();selectInspector(6);partDepth->setValue(47);
        if(!remember()||selectedPart().depth!=47)return fail("selection override");
        // Pure selection changes do not add history or clear redo.
        c=edit->textCursor();c.clearSelection();c.movePosition(QTextCursor::End);edit->setTextCursor(c);
        checkpointHistory();if(history.size()!=states.size())return fail("selection became artwork edit");
        profiles->setCurrentIndex(5);if(!remember())return fail("bevel profile edit");
        bevel->setValue(13);if(!remember())return fail("bevel edit");
        selectInspector(3);colourInspector->selectTarget(ColourTarget::Front);
        auto *hex=colourInspector->findChild<QLineEdit*>("hexColour");
        if(!hex)return fail("colour input");
        hex->setText("#E74391");QMetaObject::invokeMethod(hex,"textEdited",Qt::DirectConnection,Q_ARG(QString,QString("#E74391")));
        if(!remember()||view->color!=QColor("#e74391"))return fail("surface colour edit");
        selectInspector(7);materialFinishBox->setCurrentIndex(int(SurfaceFinish::Chrome));
        if(!remember())return fail("material finish");
        materialRoughness->setValue(63);if(!remember())return fail("advanced material edit");
        if(!undo(materialRoughness)||state()!=states[states.size()-2]||!redo(materialRoughness,true)||state()!=states.back())
            return fail("shortcut from a focused spin box");
        selectInspector(5);ambientPower->setValue(39);if(!remember())return fail("lighting edit");
        selectInspector(8);textureTarget->setCurrentIndex(0);
        // Import a real raster, delete its source, then prove Undo and Redo
        // carry the actual asset, not a filename or just a texture flag.
        const auto source=QDir(folder).filePath("undo-source.png");
        QImage image(128,64,QImage::Format_RGBA8888);image.fill(QColor(210,128,52,190));
        if(!image.save(source)||!loadTextureFile(source)||!QFile::remove(source)||!remember())return fail("texture import");
        const auto asset=view->textures[0].png;
        textureScale->setValue(155);if(!remember())return fail("texture transform");
        currentTexture()=SurfaceTexture{};syncTextureControls();view->update();
        if(!remember()||view->textures[0].active())return fail("remove texture");
        // A continuous drag must not generate one history entry per motion.
        selectInspector(4);settle();
        const QPointF p(view->width()*.5,view->height()*.5),q=p+QPointF(28,11),r=q+QPointF(25,14);
        const size_t beforeDrag=history.size();
        QMouseEvent press(QEvent::MouseButtonPress,p,QPointF(view->mapToGlobal(p.toPoint())),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent move1(QEvent::MouseMove,q,QPointF(view->mapToGlobal(q.toPoint())),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent move2(QEvent::MouseMove,r,QPointF(view->mapToGlobal(r.toPoint())),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,r,QPointF(view->mapToGlobal(r.toPoint())),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(view,&press);QApplication::sendEvent(view,&move1);checkpointHistory();settle();
        QApplication::sendEvent(view,&move2);checkpointHistory();settle();
        if(history.size()!=beforeDrag||!historyMouse)return fail("drag recorded intermediate values");
        QApplication::sendEvent(view,&release);settle();
        if(!remember()||history.size()!=beforeDrag+1)return fail("drag transaction");
        applyPreset(2,2);if(!remember())return fail("template single transaction");
        // All edited states must restore exactly, in order, including shared
        // assets, and keyboard focus must not affect the shortcuts.
        for(size_t i=states.size()-1;i>0;--i){
            QWidget *focus=(i%2)?static_cast<QWidget*>(edit):static_cast<QWidget*>(view);
            if(i%2)selectInspector(0);
            if(!undo(focus)||state()!=states[i-1])return fail("undo state "+QString::number(qulonglong(i-1)));
            if(view->textures[0].active()&&view->textures[0].png!=asset)return fail("undo lost texture data");
        }
        if(undoAction->isEnabled()||!redoAction->isEnabled()||!undo(view)||state()!=states.front())return fail("undo boundary");
        for(size_t i=1;i<states.size();++i){
            QWidget *focus=(i%2)?static_cast<QWidget*>(view):static_cast<QWidget*>(edit);
            if(!(i%2))selectInspector(0);
            if(!redo(focus,i%2)||state()!=states[i])return fail("redo state "+QString::number(qulonglong(i)));
            if(view->textures[0].active()&&view->textures[0].png!=asset)return fail("redo lost texture data");
        }
        if(!undoAction->isEnabled()||redoAction->isEnabled()||!redo(view,true)||state()!=states.back())return fail("redo boundary");
        const auto file=QDir(folder).filePath("history-saved.rbsb3d");
        if(!saveNativeTo(file,false)||hasUnsavedChanges()||!undoAction->isEnabled())return fail("save cleared history");
        if(!undo(view)||!hasUnsavedChanges()||!isWindowModified()||projectPath!=QFileInfo(file).absoluteFilePath())return fail("undo after save dirty state");
        if(!redo(view,false)||hasUnsavedChanges()||isWindowModified()||state()!=states.back())return fail("redo back to saved clean state");
        if(!undo(view)||!redoAction->isEnabled())return fail("branch setup");
        // A non-artwork navigation cannot invalidate redo, but a new edit must.
        selectInspector(0);c=edit->textCursor();c.movePosition(QTextCursor::End);edit->setTextCursor(c);checkpointHistory();
        if(!redoAction->isEnabled())return fail("navigation discarded redo");
        key(edit,Qt::Key_Q,Qt::NoModifier,"q");
        if(redoAction->isEnabled()||!hasUnsavedChanges())return fail("branch did not discard redo");
        if(!openNative(file,false)||undoAction->isEnabled()||redoAction->isEnabled()||state()!=states.back()||hasUnsavedChanges())return fail("open history boundary");
        for(int i=0;i<80;++i){view->setPanOffset({double(i+1)/100.,-.1});checkpointHistory();}
        if(history.size()!=HistoryLimit||historyIndex!=HistoryLimit-1||!undoAction->isEnabled())return fail("bounded history");
        startNewProject();settle();
        if(undoAction->isEnabled()||redoAction->isEnabled()||hasUnsavedChanges()||history.size()!=1||
           view->geometry.quality!=MeshQuality::Preview)return fail("new project history boundary");
        qInfo()<<"Artwork history passed: keyboard shortcuts, text and selection, geometry, colours, material, lights, embedded texture and mapping, grouped drag, template, branch, clean save, open/new and bounded history.";
        return true;
    }
    bool checkDesignWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Design UI QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output directory");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        auto state=[&]{return nativeProjectState(captureProject());};
        if(view->geometry.design.mode!=DesignMode::Text||!designButtons[0]->isChecked())return fail("default Text mode");
        applyPreset(stylePresets().size()-1,2);quality->setCurrentIndex(int(MeshQuality::Preview));
        resize(1600,900);settle();
        const auto original=view->text;
        RasterOptions opt;opt.size={800,480};opt.transparent=true;opt.fit=true;opt.meshQuality=0;
        QList<QImage> images;
        resetHistory();
        for(int i=0;i<5;++i){
            if(!designButtons[size_t(i)]->isVisible())return fail("left design choice hidden");
            designButtons[size_t(i)]->click();settle();
            if(view->geometry.design.mode!=DesignMode(i)||designModeBox->currentIndex()!=i||
               !designButtons[size_t(i)]->isChecked()||toolbox->currentIndex()!=9||view->text!=original)
                return fail("left selector synchronization");
            if(designShapeBox->isEnabled()!=(i>0)||designBorder->isEnabled()!=(i==4))return fail("controls enabled state");
            const auto render=view->renderExport(opt);
            if(!render.error.isEmpty()||render.image.isNull()||images.contains(render.image))return fail("distinct mode export: "+render.error);
            images.append(render.image);
            const auto name=QStringList{"text","button","board","cutout","border"}.at(i);
            if(!render.image.save(path(name+"-export.png"))||!grab().save(path(name+"-workspace.png")))return fail("save visual evidence");
        }
        checkpointHistory();const auto border=state();
        stepHistory(-1);settle();
        if(view->geometry.design.mode!=DesignMode::Cutout||!designButtons[3]->isChecked()||designModeBox->currentIndex()!=3)return fail("Undo mode");
        stepHistory(1);settle();
        if(state()!=border||!designButtons[4]->isChecked())return fail("Redo mode");
        designShapeBox->setCurrentIndex(1);designPadding->setValue(26);designThickness->setValue(19);
        designBorder->setValue(12);designBevel->setValue(13);designFinishBox->setCurrentIndex(7);settle();
        const auto &d=view->geometry.design;
        if(d.shape!=DesignShape::RoundedRectangle||d.padding!=26||d.thickness!=19||d.borderWidth!=12||d.bevel!=13||d.finish!=7)
            return fail("independent panel settings");
        const auto changed=state();const auto saved=view->renderExport(opt);
        const auto file=path("design-saved.rbsb3d");
        if(saved.image.isNull()||!saveNativeTo(file,false))return fail("save design");
        startNewProject();settle();
        if(view->geometry.design.mode!=DesignMode::Text||!designButtons[0]->isChecked())return fail("new project resets design");
        if(!openNative(file,false))return fail("reopen design file");
        settle();
        if(state()!=changed){
            QFile expected(path("expected-state.json"));if(expected.open(QIODevice::WriteOnly))expected.write(changed);
            QFile actual(path("actual-state.json"));if(actual.open(QIODevice::WriteOnly))actual.write(state());
            return fail("reopened design state differs");
        }
        if(!designButtons[4]->isChecked()||designShapeBox->currentIndex()!=1||designBorder->value()!=12)
            return fail("reopened design UI differs");
        const auto reopened=view->renderExport(opt);
        if(!reopened.error.isEmpty()||reopened.image.size()!=saved.image.size())return fail("reopened export");
        saved.image.save(path("saved-design-export.png"));reopened.image.save(path("reopened-design-export.png"));
        // Follow the established native-project rendering regression:
        // software GL may vary by edge samples; editable state is exact.
        qint64 different=0;const auto a=saved.image.convertToFormat(QImage::Format_ARGB32_Premultiplied),
            b=reopened.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        for(int y=0;y<a.height();++y)for(int x=0;x<a.width();++x){
            const QRgb l=a.pixel(x,y),r=b.pixel(x,y);
            if(std::max({std::abs(qRed(l)-qRed(r)),std::abs(qGreen(l)-qGreen(r)),std::abs(qBlue(l)-qBlue(r)),std::abs(qAlpha(l)-qAlpha(r))})>16)++different;
        }
        qInfo()<<"Reopened design pixel differences above 16:" << different;
        if(different*1000>qint64(a.width())*a.height()*2)return fail("reopened design rendered artwork differs");
        // Reuse the actual tools rather than a separate imitation of the text UI.
        designButtons[2]->click();settle();
        if(!objectTargetRow->isVisible()||!panelTarget()||objectTarget->currentText()!="Panel")return fail("panel object selector");
        auto textState=[&]{auto snapshot=captureProject();snapshot.geometry.design=DesignSettings{};return nativeProjectState(snapshot);};
        const auto unchangedText=textState();
        selectInspector(1);depth->setValue(27);settle();
        if(view->geometry.design.thickness!=27||designThickness->value()!=27||inheritDepth->isEnabled())return fail("panel extrusion tool");
        if(!grab().save(path("panel-extrusion.png")))return fail("extrusion evidence");
        selectInspector(2);profiles->setCurrentIndex(5);bevel->setValue(16);settle();
        if(view->geometry.design.profile!=5||view->geometry.design.bevel!=16||designProfile->currentIndex()!=5||designBevel->value()!=16)
            return fail("panel bevel controls");
        if(!grab().save(path("panel-bevel.png")))return fail("bevel evidence");
        selectInspector(3);finishBox->setCurrentIndex(int(SurfaceFinish::Classic));
        const auto noColours=view->renderExport(opt);
        auto *hex=colourInspector->findChild<QLineEdit*>("hexColour");
        if(!hex)return fail("panel colour input");
        auto setColour=[&](ColourTarget target,const QString &value){
            colourInspector->selectTarget(target);hex->setText(value);
            QMetaObject::invokeMethod(hex,"textEdited",Qt::DirectConnection,Q_ARG(QString,value));settle();
        };
        setColour(ColourTarget::Front,"#315B80");setColour(ColourTarget::Sides,"#9A532B");
        setColour(ColourTarget::Bevel,"#D1A75A");setColour(ColourTarget::Back,"#283B59");
        setColour(ColourTarget::GradientEnd,"#89B9D8");
        const auto panelLook=view->renderExport(opt);
        for(int i=0;i<5;++i){
            const QColor expected(QStringList{"#315B80","#9A532B","#D1A75A","#283B59","#89B9D8"}.at(i));
            const auto target=i==4?ColourTarget::GradientEnd:ColourTarget(i);
            if(view->geometry.design.surfaceColour(i)!=expected||colourInspector->colour(target)!=expected)
                return fail("independent panel surface colour");
        }
        if(noColours.image.isNull()||panelLook.image.isNull()||noColours.image==panelLook.image||textState()!=unchangedText)
            return fail("panel colours rendered, text unchanged");
        colourInspector->selectTarget(ColourTarget::Front);settle();
        if(!grab().save(path("panel-colours.png")))return fail("colour evidence");
        selectInspector(7);materialFinishBox->setCurrentIndex(int(SurfaceFinish::Chrome));materialRoughness->setValue(17);
        materialMetalness->setValue(84);materialReflections->setValue(76);materialTransmission->setValue(63);materialIor->setValue(1.92);
        settle();const auto metal=view->renderExport(opt);
        const auto &panelMaterial=view->geometry.design.advanced;
        if(view->geometry.design.finish!=int(SurfaceFinish::Chrome)||panelMaterial.roughness!=17||
           panelMaterial.metalness!=84||panelMaterial.reflections!=76||panelMaterial.transmission!=63||panelMaterial.ior!=192||
           textState()!=unchangedText||metal.image.isNull()||metal.image==panelLook.image)return fail("panel material isolation/render");
        if(!grab().save(path("panel-materials.png")))return fail("material evidence");
        // Panel and lettering have separate texture banks in the renderer
        // and in the portable project. Check all four panel assignments.
        selectInspector(8);checkpointHistory();
        for(int i=0;i<TextureCount;++i){
            textureTarget->setCurrentIndex(i);
            if(!applyTexturePreset(i)||!view->geometry.design.textures[size_t(i)].active()||
               view->textures[size_t(i)].active())return fail("panel texture target isolation");
            textureScale->setValue(80+10*i);textureRotation->setValue(15*i);textureBump->setValue(12+i);
            settle();checkpointHistory();
        }
        textureTarget->setCurrentIndex(0);settle();
        const auto panelTextured=view->renderExport(opt);
        if(panelTextured.image.isNull()||panelTextured.image==metal.image||textState()!=unchangedText||
           !grab().save(path("panel-textures.png")))return fail("panel texture render/evidence");
        const auto beforeSwitch=state();checkpointHistory();const auto historyCount=history.size();
        objectTarget->setCurrentIndex(0);settle();checkpointHistory();
        if(panelTarget()||state()!=beforeSwitch||history.size()!=historyCount||currentTexture().active())
            return fail("switching object is navigation, not artwork edit");
        if(profiles->currentIndex()!=view->geometry.profile||bevel->value()!=qRound(view->geometry.bevelWidth*1000)||
           finishBox->currentIndex()!=int(view->finish)||colourInspector->colour(ColourTarget::Front)!=view->color)
            return fail("lettering controls restored on target switch");
        auto panelState=[&]{auto snapshot=captureProject();NativeProject p;p.geometry.design=snapshot.geometry.design;return nativeProjectState(p);};
        const auto panelBefore=panelState();
        if(!applyTexturePreset(4)||!view->textures[0].active()||view->textures[0].digest==view->geometry.design.textures[0].digest)
            return fail("independent lettering texture");
        settle();checkpointHistory();const auto texturedBoth=state();
        const auto both=view->renderExport(opt);
        if(both.image.isNull()||both.image==panelTextured.image||panelState()!=panelBefore)return fail("both texture banks rendered independently");
        if(!both.image.save(path("both-textures-export.png")))return fail("two-target evidence");
        stepHistory(-1);settle();
        if(view->textures[0].active()||panelState()!=panelBefore)return fail("undo lettering texture retains panel");
        stepHistory(1);settle();
        if(state()!=texturedBoth)return fail("redo independent texture");
        objectTarget->setCurrentIndex(1);settle();checkpointHistory();
        const auto oldPanel=state();textureScale->setValue(143);settle();checkpointHistory();const auto newPanel=state();
        stepHistory(-1);settle();if(state()!=oldPanel||textureScale->value()!=80)return fail("undo panel texture transform");
        stepHistory(1);settle();if(state()!=newPanel||textureScale->value()!=143)return fail("redo panel texture transform");
        const auto combinedFile=path("independent-panel-surfaces.rbsb3d");const auto combinedState=state();
        const auto beforeCombined=view->renderExport(opt);
        if(!saveNativeTo(combinedFile,false))return fail("save both surface sets");
        startNewProject();settle();
        if(objectTargetRow->isVisible()||panelTarget()||view->geometry.design.textures[0].active())return fail("new resets panel surface settings");
        if(!openNative(combinedFile,false))return fail("open both surface sets");
        settle();
        if(state()!=combinedState||!panelTarget()||textureScale->value()!=143||
           !view->textures[0].active()||!view->geometry.design.textures[3].active())return fail("exact combined project/UI reopen");
        const auto combinedRender=view->renderExport(opt);
        if(combinedRender.image.isNull()||beforeCombined.image.size()!=combinedRender.image.size()||
           !combinedRender.image.save(path("independent-panel-reopened.png")))return fail("combined project export after reopen");
        qint64 combinedDifferent=0;const auto c1=beforeCombined.image.convertToFormat(QImage::Format_ARGB32_Premultiplied),
            c2=combinedRender.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        for(int y=0;y<c1.height();++y)for(int x=0;x<c1.width();++x){
            const QRgb l=c1.pixel(x,y),r=c2.pixel(x,y);
            if(std::max({std::abs(qRed(l)-qRed(r)),std::abs(qGreen(l)-qGreen(r)),std::abs(qBlue(l)-qBlue(r)),std::abs(qAlpha(l)-qAlpha(r))})>16)++combinedDifferent;
        }
        if(combinedDifferent*1000>qint64(c1.width())*c1.height()*2)return fail("combined project render match");
        qInfo()<<"Independent panel editing passed: full extrusion and bevel, five colours, independent advanced materials, eight texture slots, non-mutating target navigation, Undo/Redo and portable project.";
        // Front-on, opaque fixture: the centre of a single I is physically
        // absent in a cut-out, but opaque in the raised-board design.
        auto p=captureProject();p.text="I";p.font=QFont("DejaVu Sans",12,QFont::Bold);
        p.geometry.runs={{0,1,"DejaVu Sans",100,true,false,{}}};p.geometry.design=DesignSettings{};
        p.geometry.design.bevel=0;p.geometry.profile=0;p.geometry.quality=MeshQuality::Preview;
        p.look.finish=SurfaceFinish::Classic;p.look.textures={};p.angles=p.fitAngles={0,0,0};p.zoom=1;p.pan={};
        p.geometry.design.mode=DesignMode::Cutout;applyNativeState(p);settle();
        const auto hole=view->renderExport(opt);
        p.geometry.design.mode=DesignMode::Board;applyNativeState(p);settle();
        const auto solid=view->renderExport(opt);
        const QPoint centre(opt.size.width()/2,opt.size.height()/2);
        if(hole.image.isNull()||solid.image.isNull()||hole.image.pixelColor(centre).alpha()>5||solid.image.pixelColor(centre).alpha()<250)
            return fail("true transparent cut-out versus solid board");
        // Real gallery path: browse, cancel without mutation, search,
        // apply an octagonal frame and verify the history and native codec.
        designButtons[4]->click();settle();checkpointHistory();
        const auto beforeGallery=state();const auto beforeGalleryHistory=history.size();
        bool galleryOk=false;
        QTimer::singleShot(100,this,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog){if(auto *modal=qobject_cast<QDialog*>(QApplication::activeModalWidget()))modal->reject();return;}
            auto *tiles=dialog->findChild<QListWidget*>("shapeTiles");
            galleryOk=tiles&&tiles->count()==int(DesignShape::Count)&&dialog->grab().save(path("shape-gallery.png"));
            dialog->reject();
        });
        browseShapes->click();settle();
        if(!galleryOk||state()!=beforeGallery||history.size()!=beforeGalleryHistory)return fail("shape gallery evidence/cancel");
        galleryOk=false;
        QTimer::singleShot(100,this,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;
            auto *search=dialog->findChild<QLineEdit*>("shapeSearch");auto *tiles=dialog->findChild<QListWidget*>("shapeTiles");
            if(search&&tiles){
                search->setText("octagon");int visible=0;
                for(int i=0;i<tiles->count();++i)if(!tiles->item(i)->isHidden())++visible;
                galleryOk=visible==1&&tiles->currentItem()&&tiles->currentItem()->data(Qt::UserRole).toInt()==int(DesignShape::Octagon);
            }
            if(galleryOk)dialog->accept();else dialog->reject();
        });
        browseShapes->click();settle();
        if(!galleryOk||view->geometry.design.shape!=DesignShape::Octagon||designShapeBox->currentIndex()!=int(DesignShape::Octagon))return fail("gallery search and apply");
        const auto octagonState=state();stepHistory(-1);settle();
        if(state()!=beforeGallery)return fail("undo shape");
        stepHistory(1);settle();if(state()!=octagonState)return fail("redo shape");
        const auto shapeFile=path("octagon-frame.rbsb3d");
        if(!saveNativeTo(shapeFile,false)||!openNative(shapeFile,false))return fail("new shape project");
        settle();if(state()!=octagonState)return fail("new shape round trip");
        // Contact sheet of actual 3D exports for every shape, not icons.
        auto sample=captureProject();sample.text="RBSB";sample.font=QFont("DejaVu Sans",12,QFont::Bold);
        sample.geometry.runs={{0,4,"DejaVu Sans",100,true,false,{}}};sample.look.front=QColor("#E2BA67");
        sample.look.sides=QColor("#92612D");sample.look.bevel=QColor("#E8CA83");
        sample.geometry.design.bevel=15;sample.geometry.design.profile=2;sample.geometry.design.colour=QColor("#4B7791");
        sample.geometry.design.finish=int(SurfaceFinish::SatinMetal);sample.geometry.design.mode=DesignMode::Border;
        sample.geometry.profile=2;sample.geometry.bevelWidth=.015f;sample.angles=sample.fitAngles={-12,-18,0};
        RasterOptions tileOpt=opt;tileOpt.size={240,130};
        QImage sheet(1200,7*164,QImage::Format_ARGB32_Premultiplied);sheet.fill(QColor("#141B24"));
        QPainter painter(&sheet);painter.setPen(QColor("#F0F3F7"));painter.setFont(QFont("DejaVu Sans",10));
        const auto names=designShapeNames();QSet<QByteArray> renders;
        for(int i=0;i<int(DesignShape::Count);++i){
            designShapeBox->setCurrentIndex(i); // actual selector accepts every ID
            if(view->geometry.design.shape!=DesignShape(i))return fail("shape selector ID");
            sample.geometry.design.shape=DesignShape(i);applyNativeState(sample);settle();
            const auto image=view->renderExport(tileOpt);
            if(!image.error.isEmpty()||image.image.isNull())return fail("shape export "+names[i]+": "+image.error);
            QBuffer bytes;bytes.open(QIODevice::WriteOnly);image.image.save(&bytes,"PNG");
            if(renders.contains(bytes.data()))return fail("duplicate rendered shape "+names[i]);
            renders.insert(bytes.data());
            const int x=(i%5)*240,y=(i/5)*164;
            painter.drawImage(x,y,image.image);painter.drawText(QRect(x,y+130,240,28),Qt::AlignCenter,names[i]);
            if(i==int(DesignShape::Octagon)&&!grab().save(path("octagon-frame-workspace.png")))return fail("octagon screenshot");
        }
        painter.end();if(!sheet.save(path("shape-library-3d.png")))return fail("shape contact sheet");
        qInfo()<<"Shape gallery passed: "<<names.size()<<" actual previews, search/cancel/apply, exact shape save/reopen and Undo/Redo.";
        qInfo()<<"Design workspace passed: five left selectors, real distinct renders, transparent cut-out, settings, Undo/Redo, new and exact reopen.";
        return true;
    }
    bool checkProjectWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Project UI QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder)||hasUnsavedChanges())return fail("initial state");
        if(view->geometry.quality!=MeshQuality::Preview||quality->currentIndex()!=int(MeshQuality::Preview)||
           quality->currentText()!="Preview (Fast)")return fail("startup preview quality");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        const auto file=path("editable-artwork.rbsb3d"),copy=path("updated-copy.rbsb3d");
        // Start with a realistic two-line design and add distinct selection
        // geometry, colour, lighting and precision camera settings.
        resize(1600,900);applyPreset(stylePresets().size()-1,2);
        auto c=edit->textCursor();c.setPosition(5);c.movePosition(QTextCursor::End,QTextCursor::KeepAnchor);edit->setTextCursor(c);
        selectInspector(1);depth->setValue(7);partWidth->setValue(6);partProfile->setCurrentIndex(5);
        partFinish->setCurrentIndex(int(SurfaceFinish::SatinMetal)+1);
        setPartProperty(PART_COLOUR,QColor::fromRgba64(51000,45000,19000,65535));
        setPartProperty(PART_COLOUR+1,QColor("#bd713b"));
        c=edit->textCursor();c.clearSelection();c.movePosition(QTextCursor::End);edit->setTextCursor(c);
        // Preserve blank lines and Unicode along with edited runs, not just
        // the apparent text or a flattened image.
        c.insertText(QString::fromUtf8(u8"\n\nCafé 😀\n"),charFormat(TextStyleRun{0,0,"DejaVu Sans",16,true,true}));
        edit->setTextCursor(c);settle();
        track->setValue(104);spacing->setValue(94);quality->setCurrentIndex(int(MeshQuality::High));
        view->color=QColor("#c7b760");view->gradientEnd=QColor("#ecd09b");view->background=QColor("#080a0d");syncColours();
        view->lighting.lights[1]={42.125f,-18.125f,.457f,QColor("#bad8ff"),true};view->lighting.ambient=.264f;view->refreshLights();
        view->rx=0;view->ry=-18;view->rz=0;view->fit();
        NativeProject pose=captureProject();pose.angles={11.25f,-24.625f,2.125f};pose.zoom=.84f;pose.pan={.03625,-.0275};view->restoreCamera(pose);
        selectInspector(4);settle();
        const auto original=encodeNativeProject(captureProject());RasterOptions opt;opt.size={1024,576};opt.transparent=true;opt.fit=false;
        const auto oldRender=view->renderExport(opt);
        if(!oldRender.error.isEmpty()||oldRender.image.isNull()||!hasUnsavedChanges()||!saveNativeTo(file,false)||hasUnsavedChanges())
            return fail("first save or dirty flag");
        updateDirtyIndicator();if(isWindowModified()||!windowTitle().contains("editable-artwork.rbsb3d"))return fail("saved title");
        // A clean project must not prompt and opening a new blank project
        // clears filename, formatted content, undo stack and camera.
        if(!maybeSaveChanges())return fail("clean state");startNewProject();settle();
        if(!view->text.isEmpty()||!projectPath.isEmpty()||hasUnsavedChanges()||edit->document()->isUndoAvailable())
            return fail("new clean document");
        if(view->geometry.quality!=MeshQuality::Preview||quality->currentIndex()!=int(MeshQuality::Preview))
            return fail("new project did not reset to Preview (Fast)");
        if(!openNative(file,false)){return fail("reopen");}settle();
        if(view->geometry.quality!=MeshQuality::High||quality->currentIndex()!=int(MeshQuality::High))
            return fail("saved High mesh quality was not restored");
        qInfo()<<"Mesh quality defaults passed: startup and new project Preview (Fast), saved High restored.";
        const auto actual=encodeNativeProject(captureProject());
        if(actual!=original){
            QFile expected(path("expected-state.json"));if(expected.open(QIODevice::WriteOnly))expected.write(original);
            QFile got(path("actual-state.json"));if(got.open(QIODevice::WriteOnly))got.write(actual);
            return fail("reopened editable state differs");
        }
        if(hasUnsavedChanges()||edit->document()->isUndoAvailable()||view->fitAngles()!=pose.fitAngles||
           view->angles()!=pose.angles||view->positionOffset()!=pose.pan||view->zoom!=pose.zoom||
           profiles->currentIndex()!=view->geometry.profile||bevel->value()!=qRound(view->geometry.bevelWidth*1000)||
           colourInspector->colour(ColourTarget::Front)!=view->color)
            return fail("reopened UI or camera state");
        const auto newRender=view->renderExport(opt);
        if(!newRender.error.isEmpty()||newRender.image.size()!=oldRender.image.size())return fail("reopen export");
        // The software GL renderer can differ by edge samples. The entire
        // artwork and framing should agree, not just the bounding box.
        qint64 different=0;const auto a=oldRender.image.convertToFormat(QImage::Format_ARGB32_Premultiplied),
            b=newRender.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        for(int y=0;y<a.height();++y)for(int x=0;x<a.width();++x){
            const QRgb l=a.pixel(x,y),r=b.pixel(x,y);
            if(std::max({std::abs(qRed(l)-qRed(r)),std::abs(qGreen(l)-qGreen(r)),std::abs(qBlue(l)-qBlue(r)),std::abs(qAlpha(l)-qAlpha(r))})>16)++different;
        }
        if(different*1000>qint64(a.width())*a.height()*2)return fail("reopened rendered artwork differs");
        selectInspector(0);settle();
        if(!grab().save(path("reopened-workspace.png"))||!newRender.image.save(path("reopened-artwork.png")))return fail("reopen evidence");
        // Camera-only edits must trigger the same unsaved protection as edits
        // to text. Cancel must not discard and Save must update the same path.
        view->setPanOffset({.075,-.014});updateDirtyIndicator();
        if(!hasUnsavedChanges()||!isWindowModified()||resolveUnsavedChoice(QMessageBox::Cancel)||
           !resolveUnsavedChoice(QMessageBox::Discard)||!hasUnsavedChanges())return fail("unsaved choices");
        if(!resolveUnsavedChoice(QMessageBox::Save)||hasUnsavedChanges()||projectPath!=QFileInfo(file).absoluteFilePath())
            return fail("Save choice updates current file");
        NativeProject saved;QString error;
        if(!readNativeProject(file,saved,error)||saved.pan!=QPointF(.075,-.014))return fail("updated file missing camera edit");
        // Save As must make a separate file. A bad replacement must leave the
        // active document, identity and unsaved edits exactly as they were.
        c=edit->textCursor();c.movePosition(QTextCursor::End);edit->setTextCursor(c);edit->insertPlainText("Updated");settle();
        const auto updated=encodeNativeProject(captureProject());
        if(!saveNativeTo(copy,false)||hasUnsavedChanges()||projectPath!=QFileInfo(copy).absoluteFilePath()||
           !readNativeProject(file,saved,error)||saved.text.endsWith("Updated"))return fail("Save As changed original");
        edit->insertPlainText("!");settle();
        const auto unsaved=encodeNativeProject(captureProject());
        QFile bad(path("bad.rbsb3d"));if(!bad.open(QIODevice::WriteOnly)||bad.write("{broken")!=7)return fail("bad file setup");bad.close();
        if(openNative(bad.fileName(),false)||encodeNativeProject(captureProject())!=unsaved||!hasUnsavedChanges()||
           projectPath!=QFileInfo(copy).absoluteFilePath()||saveNativeTo(path("missing/fail.rbsb3d"),false))
            return fail("failed open or save changed active state");
        if(!openNative(copy,false)||encodeNativeProject(captureProject())!=updated||hasUnsavedChanges())return fail("copy reopen");
        // A new/imported design always gets its own native path. No attempt
        // Native save validation must never overwrite an unrelated export.
        if(saveNativeTo(path("source.x3d"),false))return fail("wrong file extension");
        qInfo()<<"Native project workspace passed: full editable round trip, render match, safe Save and Save As, dirty choices, New, corrupted-file protection and failed writes.";
        return true;
    }
    bool checkPartWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Selection QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output folder");
        auto select=[&](int start,int end){auto c=edit->textCursor();c.setPosition(start);c.setPosition(end,QTextCursor::KeepAnchor);edit->setTextCursor(c);refreshPartControls();};
        resize(1600,900);applyPreset(stylePresets().size()-1,2);selectInspector(6);settle();
        const auto original=view->geometry.runs;
        if(original.size()<2||original.front().part.depth!=18||original.back().part.depth!=4)return fail("Heritage sample depth overrides");
        select(5,view->text.size());settle();
        if(partDepth->value()!=4||partWidth->value()!=4||!partSettings->isEnabled())return fail("Selection displays subtitle overrides");
        RasterOptions full;full.size={1280,720};const auto heritage=view->renderExport(full);
        if(!heritage.error.isEmpty()||!heritage.image.save(QDir(folder).filePath("heritage-gold.png"))||
            !grab().save(QDir(folder).filePath("heritage-selection.png")))return fail("Heritage evidence");
        // Verify the actual UI updates only the selected subtitle.
        partDepth->setValue(8);partWidth->setValue(7);partProfile->setCurrentIndex(3);
        partFinish->setCurrentIndex(int(SurfaceFinish::Matte)+1);setPartProperty(PART_COLOUR,QColor("#fc4433"));settle();
        const auto after=view->geometry.runs;
        if(after.front().part!=original.front().part||after.back().part.depth!=8||after.back().part.width!=7||
           after.back().part.profile!=2||after.back().part.finish!=int(SurfaceFinish::Matte)||after.back().part.colours[0]!=QColor("#fc4433")||
           std::abs(view->geometry.depth-stylePresets().back().depth/100.f)>.00001f)return fail("Override scope");
        const auto export2=view->renderExport(full);
        if(!export2.error.isEmpty()||export2.image.isNull()||export2.image==heritage.image)return fail("Overrides missing from real export");
        int redPixels=0;for(int y=0;y<export2.image.height();y+=2)for(int x=0;x<export2.image.width();x+=2){
            auto c=export2.image.pixelColor(x,y);if(c.red()>90&&c.red()>2*c.green()&&c.red()>2*c.blue())++redPixels;
        }
        if(redPixels<100)return fail("Selected matte red face not rendered");
        if(!export2.image.save(QDir(folder).filePath("independent-material.png"))||
           !grab().save(QDir(folder).filePath("selection-workspace.png")))return fail("Styled evidence");
        // Clear the selected properties via the same format used by the UI.
        QTextCharFormat clear;for(int k=PART_DEPTH;k<=PART_FINISH;++k)clear.setProperty(k,-1);
        for(int k=0;k<5;++k)clear.setProperty(PART_COLOUR+k,QColor());applyPartFormat(clear);settle();
        if(view->geometry.runs.back().part.overridden()||view->geometry.runs.front().part!=original.front().part)return fail("Clear selected overrides");
        select(0,0);settle();if(partSettings->isEnabled())return fail("No-selection guard");
        setPartProperty(PART_DEPTH,100);
        if(view->geometry.runs.front().part!=original.front().part)return fail("Unselected text changed");
        // Main Extrude tool must follow the text selection, including the
        // focus change from the Text page to the rail action.
        applyPreset(stylePresets().size()-1,2);selectInspector(0);edit->setFocus();
        select(5,view->text.size());settle();quick[1]->trigger();settle();
        const float baseDepth=view->geometry.depth;
        const auto originalTitle=view->geometry.runs.front().part;
        const auto originalSubtitle=view->geometry.runs.back().part;
        if(!edit->textCursor().hasSelection()||toolbox->currentIndex()!=1||
           depth->value()!=4||depthMixed||!inheritDepth->isEnabled()||
           !depthScope->text().startsWith("Selected text:"))return fail("Extrude selection scope or readout");
        const auto beforeDepth=view->renderExport(full);
        depth->setValue(12);settle();
        PartStyle expectedSubtitle=originalSubtitle;expectedSubtitle.depth=12;
        if(view->geometry.depth!=baseDepth||view->geometry.runs.front().part!=originalTitle||
           view->geometry.runs.back().part!=expectedSubtitle||partDepth->value()!=12||
           depthReadout->text()!="12")return fail("Main Extrude modified unselected text or other properties");
        const auto afterDepth=view->renderExport(full);
        if(!beforeDepth.error.isEmpty()||!afterDepth.error.isEmpty()||beforeDepth.image==afterDepth.image||
           !afterDepth.image.save(QDir(folder).filePath("selected-extrusion.png"))||
           !grab().save(QDir(folder).filePath("extrusion-workspace.png")))return fail("Selected extrusion render");
        // Selection changes alone must never alter geometry or overrides.
        select(0,1);settle();
        if(depth->value()!=18||view->geometry.runs.front().part!=originalTitle||
           view->geometry.runs.back().part!=expectedSubtitle)return fail("Readout changed geometry");
        depth->setValue(27);settle();
        auto at=[&](int index){
            for(const auto &r:view->geometry.runs)if(index>=r.start&&index<r.start+r.length)return r.part;
            return PartStyle{};
        };
        if(at(0).depth!=27||at(1)!=originalTitle||at(5)!=expectedSubtitle||
           view->geometry.depth!=baseDepth)return fail("Single-letter Extrude scope");
        select(0,view->text.size());settle();
        if(!depthMixed||depthReadout->text()!="Mixed")return fail("Mixed selection readout");
        depth->setValue(9);settle();
        if(depthMixed||depthReadout->text()!="9"||at(0).depth!=9||at(1).depth!=9||at(5).depth!=9||
           view->geometry.depth!=baseDepth)return fail("Mixed range depth assignment");
        select(5,view->text.size());settle();inheritDepth->click();settle();
        if(at(5).depth!=-1||at(0).depth!=9||depth->value()!=qRound(baseDepth*100))
            return fail("Inherit selection depth");
        select(0,0);settle();
        if(inheritDepth->isEnabled()||depth->value()!=qRound(baseDepth*100)||
           !depthScope->text().startsWith("Artwork default"))return fail("No selection scope");
        depth->setValue(31);settle();
        if(std::abs(view->geometry.depth-.31f)>.00001f||at(5).depth!=-1||at(0).depth!=9||
           at(1).depth!=9||depthReadout->text()!="31")return fail("Artwork default or override preservation");
        // Changing templates while text is selected updates the default, not
        // the selected text's explicit depth.
        select(0,1);settle();applyPreset(0,0);settle();
        if(at(0).depth!=9||at(1).depth!=9||at(5).depth!=-1||
           std::abs(view->geometry.depth-stylePresets().front().depth/100.f)>.00001f||
           depth->value()!=9)return fail("Template applied via selection slider");
        qInfo()<<"Selection UI, isolated geometry and material, Heritage sample, clean export, clear and no-selection guard passed.";
        qInfo()<<"Main Extrude slider: scope survives tool switch, subtitle and single-letter isolation, mixed depth, inherit, artwork default, template isolation and live export passed.";
        return true;
    }
    bool checkTemplateWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Template QA failed:"<<why;return false;};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or evidence folder");
        resize(1280,800);selectInspector(3);QApplication::processEvents();
        const auto origText=edit->toPlainText();const auto origHtml=edit->document()->toHtml();
        const auto origAngles=view->angles();const auto origZoom=view->zoom;const auto origLighting=view->lighting;
        const auto original=view->grabFramebuffer();
        const auto &previews=templatePreviews();
        const auto &presets=stylePresets();
        QApplication::processEvents();
        if(previews.size()!=presets.size()||original.isNull()||view->grabFramebuffer()!=original||
           origText!=view->text||origHtml!=edit->document()->toHtml()||origAngles!=view->angles()||origZoom!=view->zoom||!sameLighting(origLighting,view->lighting))
            return fail("preview changed editor");
        auto coverage=[](const QImage &im,QColor bg){
            int visible=0;
            for(int y=0;y<im.height();y+=2)for(int x=0;x<im.width();x+=2){
                auto p=im.pixelColor(x,y);
                if(std::abs(p.red()-bg.red())+std::abs(p.green()-bg.green())+std::abs(p.blue()-bg.blue())>35)++visible;
            }
            return visible;
        };
        TemplateGallery dialog(this,previews);dialog.show();QApplication::processEvents();
        if(!dialog.grab().save(QDir(folder).filePath("template-gallery.png"))||!dialog.checkControls())return fail("gallery controls or screenshot");
        dialog.reject();QApplication::processEvents();
        if(view->text!=origText||view->angles()!=origAngles||view->grabFramebuffer()!=original)return fail("cancel changed editor");
        auto out=[&](QString file){return QDir(folder).filePath(file);};
        RasterOptions opt;opt.size={480,270};opt.meshQuality=int(MeshQuality::High);
        // Compare every actual template export to the thumbnail, and make
        // sure the preset reaches the real geometry and colour panel.
        for(int i=0;i<presets.size();++i){
            const auto &p=presets[i];
            if(previews[i].isNull()||coverage(previews[i],p.look.background)<1500)return fail(p.name+" blank preview");
            applyPreset(i,2);QApplication::processEvents();
            if(view->text!=p.sample||view->geometry.lineSpacing!=p.lineSpacing||view->finish!=p.look.finish||view->angles()!=p.angles||
                view->fitAngles()!=p.angles||view->zoom!=1.f||!sameLighting(view->lighting,p.lighting)||bevel->value()!=p.width||depth->value()!=p.depth||
                profiles->currentIndex()!=p.profile||view->color!=p.look.front||view->gradientEnd!=p.look.gradientEnd||
                colourInspector->colour(ColourTarget::GradientEnd)!=p.look.gradientEnd)
                return fail(p.name+" settings");
            if(!p.subtitleFamily.isEmpty()){
                bool subtitle=false;for(const auto &r:view->geometry.runs)
                    if(r.family==p.subtitleFamily&&r.sizePercent==p.subtitleSize)subtitle=true;
                if(!subtitle)return fail(p.name+" editable subtitle run");
            }
            auto rendered=view->renderExport(opt);
            if(!rendered.error.isEmpty()||rendered.image.isNull()||coverage(rendered.image,p.look.background)<1500)
                return fail(p.name+" export");
            // A few pixels can differ due to font shaping or multisampling.
            int similar=0,total=0;
            for(int y=0;y<opt.size.height();y+=2)for(int x=0;x<opt.size.width();x+=2){
                const auto a=rendered.image.pixelColor(x,y),b=previews[i].pixelColor(x,y);
                if(std::abs(a.red()-b.red())+std::abs(a.green()-b.green())+std::abs(a.blue()-b.blue())<45)++similar;
                ++total;
            }
            if(similar<total*.90)return fail(p.name+" preview/export mismatch");
            RasterOptions large=opt;large.size={1280,720};
            auto full=view->renderExport(large);
            if(!full.error.isEmpty()||!full.image.save(out(QString("template-%1.png").arg(i))))return fail(p.name+" evidence");
            qInfo()<<"Template verified:"<<p.name<<"; preview/export matching samples"<<similar<<"of"<<total;
        }
        // Applying a style only must not discard custom styled text.
        edit->blockSignals(true);edit->clear();auto c=edit->textCursor();
        c.insertText("My title\n",charFormat(TextStyleRun{0,9,"DejaVu Serif",100,true,false}));
        c.insertText("My tagline",charFormat(TextStyleRun{9,10,"DejaVu Sans",25,false,true}));
        edit->blockSignals(false);syncText();
        const auto myText=edit->toPlainText(),myHtml=edit->document()->toHtml();
        applyPreset(0,0);
        if(edit->toPlainText()!=myText||edit->document()->toHtml()!=myHtml||view->text!=myText)return fail("style-only destroyed text");
        applyPreset(2,1);
        if(view->text!=myText||view->geometry.runs.size()<2||
           view->geometry.runs.front().family!=presets[2].family||view->geometry.runs.back().sizePercent!=25)
            return fail("font-only mode destroyed size or text");
        // A fresh sample restores its own layout, even after unusual spacing.
        track->setValue(147);spacing->setValue(180);align->setCurrentIndex(int(TextAlign::Left));
        quality->setCurrentIndex(int(MeshQuality::Preview));
        applyPreset(2,2);selectInspector(3);QApplication::processEvents();
        if(track->value()!=100||spacing->value()!=100||align->currentIndex()!=int(TextAlign::Center)||
           quality->currentIndex()!=int(MeshQuality::High))return fail("sample did not restore layout");
        auto before=view->renderExport(opt).image;
        colourInspector->selectTarget(ColourTarget::GradientEnd);
        auto *hex=colourInspector->findChild<QLineEdit*>("hexColour");
        if(!hex)return fail("gradient colour control");
        hex->setText("#10FF82");QMetaObject::invokeMethod(hex,"textEdited",Qt::DirectConnection,Q_ARG(QString,QString("#10FF82")));
        auto after=view->renderExport(opt).image;
        if(view->gradientEnd!=QColor("#10ff82")||before.isNull()||before==after)return fail("gradient edit was not rendered");
        finishBox->setCurrentIndex(int(SurfaceFinish::Classic));auto classic=view->renderExport(opt).image;
        if(view->finish!=SurfaceFinish::Classic||classic==after)return fail("finish selection not rendered");
        applyPreset(0,2);QApplication::processEvents();
        opt.transparent=true;const auto alpha=view->renderExport(opt);
        if(!alpha.error.isEmpty()||alpha.image.isNull()||alpha.image.pixelColor(0,0).alpha()!=0)return fail("transparent metal export");
        qInfo()<<"Templates passed:"<<presets.size()<<"real previews and exports, category/search filters, gallery selection/cancel, style preservation, template font, gradient editing and transparency";
        return true;
    }
    bool checkSelectedTextureWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Selected texture QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        resize(1600,900);applyPreset(0,2);
        auto p=captureProject();p.text="RBSB";p.font=QFont("DejaVu Sans",12,QFont::Bold);
        p.geometry.runs={{0,4,"DejaVu Sans",100,true,false,{}}};p.geometry.design=DesignSettings{};
        p.geometry.profile=0;p.geometry.bevelWidth=0;p.geometry.tracking=125;
        p.look.front=QColor("#e7e7eb");p.look.sides=QColor("#81858d");p.look.finish=SurfaceFinish::Classic;
        p.look.textures=TextureSet{};p.angles={0,0,0};p.fitAngles=p.angles;p.zoom=1;p.pan={};
        applyNativeState(p);selectInspector(8);settle();resetHistory();
        textureTarget->setCurrentIndex(0);textureScope->setCurrentIndex(0);
        RasterOptions opt;opt.size={960,480};opt.transparent=true;opt.antialias=false;
        auto render=[&](const QString &name=QString()){
            auto r=view->renderExport(opt);if(!r.error.isEmpty()||r.image.isNull())return QImage{};
            if(!name.isEmpty()&&!r.image.save(path(name)))return QImage{};return r.image;
        };
        auto baseline=render("untextured.png");
        if(baseline.isNull())return fail("baseline");
        // Derive separate glyph spans from the baseline alpha. The controlled
        // non-overlapping font and straight camera let QA prove isolation
        // by checking the actual output pixels, not only the saved settings.
        std::vector<QPair<int,int>> spans;int start=-1;
        for(int x=0;x<baseline.width();++x){
            bool occupied=false;for(int y=0;y<baseline.height();++y)if(qAlpha(baseline.pixel(x,y))>0){occupied=true;break;}
            if(occupied&&start<0)start=x;
            if(!occupied&&start>=0){spans.push_back({start,x});start=-1;}
        }
        if(start>=0)spans.push_back({start,baseline.width()});
        if(spans.size()!=4)return fail("four isolated glyph spans");
        auto changes=[&](const QImage &a,const QImage &b,int index){
            if(a.isNull()||b.isNull()||a.size()!=b.size())return -1;
            int n=0;const auto span=spans[size_t(index)];
            for(int y=0;y<a.height();++y)for(int x=span.first;x<span.second;++x){
                const auto l=a.pixel(x,y),r=b.pixel(x,y);
                if(std::abs(qRed(l)-qRed(r))+std::abs(qGreen(l)-qGreen(r))+std::abs(qBlue(l)-qBlue(r))+std::abs(qAlpha(l)-qAlpha(r))>18)++n;
            }
            return n;
        };
        auto select=[&](int first,int last){
            auto c=edit->textCursor();c.setPosition(first);c.setPosition(last,QTextCursor::KeepAnchor);edit->setTextCursor(c);settle();checkpointHistory();
        };
        auto overrideAt=[&](int pos,int surface=0){
            for(const auto &r:view->geometry.runs)if(pos>=r.start&&pos<r.start+r.length)return r.part.textures[size_t(surface)];
            return TextureOverride{};
        };
        // Raster fixture with directional colour/alpha for angle/tint checks.
        QImage fixture(192,128,QImage::Format_RGBA8888);
        for(int y=0;y<fixture.height();++y)for(int x=0;x<fixture.width();++x)
            fixture.setPixelColor(x,y,QColor((x*3+y)%255,(x+y*4)%255,230,(x<18)?165:255));
        const auto source=path("selected-source.png");
        if(!fixture.save(source))return fail("texture fixture");
        select(0,1);if(!wantsTextureSelection()||!textureScopeLabel->text().contains("R"))return fail("automatic selected scope");
        const auto before=nativeProjectState(captureProject());
        if(!loadTextureFile(source)||!overrideAt(0).assigned||!overrideAt(0).texture.active()||view->textures[0].active()||
           overrideAt(1).assigned||overrideAt(2).assigned||overrideAt(3).assigned)return fail("selected assignment");
        settle();checkpointHistory();const auto assigned=nativeProjectState(captureProject());
        const auto first=render("first-letter-only.png");
        if(changes(baseline,first,0)<100||changes(baseline,first,1)>5||changes(baseline,first,2)>5||changes(baseline,first,3)>5)
            return fail("texture leaked beyond selected letter");
        stepHistory(-1);settle();if(nativeProjectState(captureProject())!=before||overrideAt(0).assigned)return fail("selected texture undo");
        stepHistory(1);settle();if(nativeProjectState(captureProject())!=assigned||!overrideAt(0).texture.active())return fail("selected texture redo");
        select(0,1);textureScale->setValue(130);textureRotation->setValue(18);textureX->setValue(21);textureY->setValue(-17);
        settle();const auto transformed=render();if(changes(first,transformed,0)<100||changes(first,transformed,1)>5||
            overrideAt(0).texture.rotation!=18||textureRotation->value()!=18)return fail("angle or mapping isolation");
        textureTint->setChecked(true);settle();const auto tinted=render();
        if(changes(transformed,tinted,0)<100||changes(transformed,tinted,1)>5||!overrideAt(0).texture.tint)return fail("tint");
        textureEnabled->setChecked(false);settle();
        if(changes(baseline,render(),0)>5||overrideAt(0).texture.enabled)return fail("disable selected texture");
        textureEnabled->setChecked(true);settle();
        select(2,3);if(!applyTexturePreset(2)||!overrideAt(2).texture.active()||overrideAt(2).texture.digest==overrideAt(0).texture.digest)
            return fail("second independent texture");
        const auto a=overrideAt(0).texture.digest,b=overrideAt(2).texture.digest;
        const auto two=render("two-independent-letters.png");
        if(changes(tinted,two,2)<100||changes(tinted,two,0)>5||changes(baseline,two,1)>5||changes(baseline,two,3)>5)
            return fail("second letter isolation");
        select(0,3);textureRotation->setValue(42);settle();
        if(overrideAt(0).texture.digest!=a||overrideAt(2).texture.digest!=b||overrideAt(0).texture.rotation!=42||
           overrideAt(2).texture.rotation!=42||overrideAt(1).assigned)return fail("mixed transform preserves distinct textures");
        // Global defaults must never overwrite independent per-letter settings.
        textureScope->setCurrentIndex(2);if(!applyTexturePreset(3)||!view->textures[0].active()||overrideAt(0).texture.digest!=a)
            return fail("explicit global scope");
        textureScope->setCurrentIndex(0);select(1,2);textureRemoveButton->click();settle();
        if(!overrideAt(1).assigned||overrideAt(1).texture.active()||!view->textures[0].active())return fail("explicit no-texture override");
        textureInheritButton->click();settle();if(overrideAt(1).assigned||!view->textures[0].active())return fail("restore inheritance");
        textureScope->setCurrentIndex(2);textureRemoveButton->click();settle();textureScope->setCurrentIndex(0);
        select(0,1);textureRotation->setValue(18);settle();
        const auto expected=encodeNativeProject(captureProject());
        const auto project=path("selected-textures.rbsb3d");
        const auto final=render("selected-textures-export.png");
        if(final.isNull()||!saveNativeTo(project,false)||!QFile::remove(source))return fail("embedded selected texture save");
        startNewProject();settle();
        if(!openNative(project,false)||encodeNativeProject(captureProject())!=expected)return fail("selected texture reopen");
        settle();
        const auto restored=render("selected-textures-reopened.png");
        if(restored.isNull()||restored.size()!=final.size())return fail("selected texture reopened export");
        bool matches=true;
        for(int i=0;i<4;++i){
            const auto n=changes(final,restored,i);
            const auto span=spans[size_t(i)];
            qInfo()<<"Reopened selected texture differences (glyph"<<i<<"):"<<n;
            // Match the established 0.2% native-project edge sampling
            // tolerance, independently for each glyph rather than the full canvas.
            if(n<0||qint64(n)*500>qint64(span.second-span.first)*final.height())matches=false;
        }
        if(!matches)return fail("selected texture render round trip");
        select(0,1);selectInspector(8);settle();
        if(textureRotation->value()!=18||!textureTint->isChecked()||!grab().save(path("selected-texture-workspace.png")))
            return fail("angle readout/selected workspace");
        textureScope->setCurrentIndex(1);select(0,0);
        if(textureImportButton->isEnabled()||textureApplyButton->isEnabled()||!textureScopeLabel->text().contains("Select text first"))
            return fail("selection-only safety");
        qInfo()<<"Selected texture QA passed: rendered pixel isolation, independent assets, exact angle, transforms, tint, disable, mixed edit, inheritance, undo/redo and embedded project reopen.";
        return true;
    }
    bool checkTextCursorWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Text cursor QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or evidence folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        resize(1600,900);applyPreset(0,2);
        auto p=captureProject();p.text="RBSB\nRespect Between Solid Brothers";
        p.font=QFont("DejaVu Sans",12,QFont::Bold);
        p.geometry.runs={{0,4,"DejaVu Sans",100,true,false,{}},{5,int(p.text.size())-5,"DejaVu Serif",20,true,false,{}}};
        p.geometry.design.mode=DesignMode::Border;p.geometry.design.shape=DesignShape::RoundedRectangle;
        p.geometry.design.padding=18;p.geometry.design.borderWidth=8;
        p.geometry.profile=2;p.geometry.bevelWidth=.016f;p.geometry.tracking=107;
        p.look.textures=TextureSet{};p.angles={-13,-19,7};p.fitAngles=p.angles;p.zoom=.94f;p.pan={.025,-.015};
        applyNativeState(p);selectInspector(3);colourScope->setCurrentIndex(0);settle();resetHistory();
        const auto begin=p.text.indexOf("Between"),end=begin+7;
        if(cursorAction->isChecked()||view->textCursorVisible()||begin<0)return fail("initial hidden cursor");
        const auto state=[&]{return nativeProjectState(captureProject());};
        const auto initial=state();
        auto key=[&](QWidget *widget,int k,Qt::KeyboardModifiers mods,const QString &input=QString()){
            widget->setFocus();QKeyEvent ev(QEvent::KeyPress,k,mods,input);QApplication::sendEvent(widget,&ev);settle();
        };
        auto toggle=[&](QWidget *widget){
            widget->setFocus();QKeyEvent ev(QEvent::ShortcutOverride,Qt::Key_E,Qt::ControlModifier);ev.ignore();
            QApplication::sendEvent(widget,&ev);if(!ev.isAccepted())return false;
            key(widget,Qt::Key_E,Qt::ControlModifier);return true;
        };
        auto mouse=[&](QEvent::Type type,QPointF pos,Qt::MouseButton button,Qt::MouseButtons buttons,Qt::KeyboardModifiers mods=Qt::NoModifier){
            QMouseEvent e(type,pos,QPointF(view->mapToGlobal(pos.toPoint())),button,buttons,mods);QApplication::sendEvent(view,&e);
        };
        auto select=[&](int a,int b){auto c=edit->textCursor();c.setPosition(a);c.setPosition(b,QTextCursor::KeepAnchor);
            edit->setTextCursor(c);settle();checkpointHistory();};
        auto cursorWithinView=[&](int pos){return QRectF(view->rect()).contains(view->cursorScreenPosition(pos));};
        auto selected=[&]{return edit->textCursor().selectedText();};
        RasterOptions opt;opt.size={960,540};opt.transparent=true;opt.fit=false;
        const auto clean=view->renderExport(opt).image;
        if(clean.isNull()||!toggle(edit)||!cursorAction->isChecked()||!view->textCursorVisible()||
           !view->textCursorOverlay()->isVisible()||state()!=initial||history.size()!=1)return fail("Ctrl+E toggle without artwork change");
        select(begin,end);if(selected()!="Between"||!cursorWithinView(begin)||!cursorWithinView(end))
            return fail("editor selection projected on mixed-size rotated line");
        if(!grab().save(path("editor-selection.png")))return fail("editor highlight screenshot");
        // Perform a real mouse drag between the projected insertion boundaries.
        select(0,0);
        const auto from=view->cursorScreenPosition(begin),to=view->cursorScreenPosition(end);
        if(QLineF(from,to).length()<10)return fail("subtitle projection too small");
        const auto pose=view->angles();
        mouse(QEvent::MouseButtonPress,from,Qt::LeftButton,Qt::LeftButton);
        mouse(QEvent::MouseMove,to,Qt::NoButton,Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease,to,Qt::LeftButton,Qt::NoButton);settle();
        if(selected()!="Between"||view->angles()!=pose||panelTarget()||!colourScopeLabel->text().contains("Between")){
            qInfo()<<"Picked selection:"<<selected()<<"anchor"<<edit->textCursor().anchor()<<"position"<<edit->textCursor().position()<<"expected"<<begin<<end;
            return fail("drag exact word and selected-colour scope");
        }
        if(!grab().save(path("canvas-selection.png")))return fail("canvas highlight screenshot");
        // Double-click within the word (not an edge) selects the same real
        // QTextDocument range. Keyboard navigation must edit that same range.
        select(0,0);const auto mid=(view->cursorScreenPosition(begin+2)+view->cursorScreenPosition(begin+3))*.5;
        mouse(QEvent::MouseButtonDblClick,mid,Qt::LeftButton,Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease,mid,Qt::LeftButton,Qt::NoButton);settle();
        if(selected()!="Between")return fail("double-click word");
        const auto marked=view->renderExport(opt).image;
        if(marked.isNull()||marked.size()!=clean.size())return fail("selected export");
        int significant=0;
        for(int y=0;y<clean.height();++y)for(int x=0;x<clean.width();++x){
            const auto a=clean.pixel(x,y),b=marked.pixel(x,y);
            if(std::max({std::abs(qRed(a)-qRed(b)),std::abs(qGreen(a)-qGreen(b)),std::abs(qBlue(a)-qBlue(b)),std::abs(qAlpha(a)-qAlpha(b))})>16)++significant;
        }
        if(qint64(significant)*500>qint64(clean.width())*clean.height()||!marked.save(path("clean-export.png")))
            return fail("cursor leaked into raster export");
        if(!toggle(view)||view->textCursorVisible()||view->textCursorOverlay()->isVisible()||selected()!="Between"||
           state()!=initial||history.size()!=1)return fail("hide preserves selection/state");
        if(!grab().save(path("hidden-cursor.png")))return fail("hidden capture");
        if(!toggle(view))return fail("show again");
        // Changed camera/pan and zoom must remap the same insertion range.
        view->rx=20;view->ry=-32;view->rz=-8;view->zoom=1.05f;view->setPanOffset({-.025,.03});settle();
        const auto a=view->cursorScreenPosition(begin),b=view->cursorScreenPosition(end);
        if(!cursorWithinView(begin)||!cursorWithinView(end)||a==from)return fail("updated camera projection");
        mouse(QEvent::MouseButtonPress,a,Qt::LeftButton,Qt::LeftButton);
        mouse(QEvent::MouseMove,b,Qt::NoButton,Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease,b,Qt::LeftButton,Qt::NoButton);settle();
        if(selected()!="Between")return fail("selection after camera movement");
        resetHistory();
        key(view,Qt::Key_X,Qt::NoModifier,"x");
        const auto edited=p.text.left(begin)+"x"+p.text.mid(end);
        if(edit->toPlainText()!=edited||view->text!=edited)return fail("canvas typing replaced selected word");
        stepHistory(-1);settle();if(view->text!=p.text||selected()!="Between")return fail("canvas typing undo and selection restore");
        stepHistory(1);settle();if(view->text!=edited)return fail("canvas typing redo");
        stepHistory(-1);settle();select(end,end);
        key(view,Qt::Key_Left,Qt::ShiftModifier);if(selected()!="n")return fail("shift arrow selection");
        select(begin,end);selectInspector(8);settle();
        if(!textureScopeLabel->text().contains("Between")||!view->textCursorVisible())return fail("texture inspector preserves canvas selection");
        if(!toggle(view))return fail("final hide");
        // When off, an ordinary left drag over text is again an orbit.
        const auto beforeOrbit=view->angles();
        const auto point=view->cursorScreenPosition(begin);
        mouse(QEvent::MouseButtonPress,point,Qt::LeftButton,Qt::LeftButton);
        mouse(QEvent::MouseMove,point+QPointF(40,16),Qt::NoButton,Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease,point+QPointF(40,16),Qt::LeftButton,Qt::NoButton);settle();
        if(view->angles()==beforeOrbit)return fail("hidden-mode drag orbit");
        // A blank new document still supports a canvas insertion caret.
        startNewProject();settle();if(!toggle(view)||!cursorWithinView(0))return fail("blank artwork cursor");
        key(view,Qt::Key_A,Qt::NoModifier,"a");if(view->text!="a")return fail("blank artwork typing");
        qInfo()<<"Text cursor QA passed: Ctrl+E, exact drag and double-click Between, mixed-size projected layout, camera/pan/zoom, typing and history, selection-aware colours/textures, hidden-mode orbit, blank document, overlay-free export significant pixels"<<significant;
        return true;
    }
    bool checkSurfaceScopeWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Surface scope QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        resize(1600,900);applyPreset(0,2);
        auto p=captureProject();p.text="RBSB";p.font=QFont("DejaVu Sans",12,QFont::Bold);
        p.geometry.runs={{0,4,"DejaVu Sans",100,true,false,{}}};p.geometry.design=DesignSettings{};
        p.geometry.profile=0;p.geometry.bevelWidth=0;p.geometry.tracking=125;
        p.look.front=QColor("#e7e7eb");p.look.finish=SurfaceFinish::Classic;p.look.textures=TextureSet{};
        p.angles={0,0,0};p.fitAngles=p.angles;p.zoom=1;p.pan={};applyNativeState(p);settle();
        colourScope->setCurrentIndex(0);textureScope->setCurrentIndex(0);selectInspector(3);resetHistory();
        auto *hex=colourInspector->findChild<QLineEdit*>("hexColour");
        auto *targets=colourInspector->findChild<QComboBox*>("colourTarget");
        if(!hex||!targets||targets->findText("All")<0||colourScope->findText("All")<0||textureScope->findText("All")<0||
           textureTarget->findText("All")<0)return fail("scope and surface dropdowns");
        auto select=[&](int first,int last){auto c=edit->textCursor();c.setPosition(first);c.setPosition(last,QTextCursor::KeepAnchor);
            edit->setTextCursor(c);settle();checkpointHistory();};
        auto paint=[&](ColourTarget target,const QString &value){colourInspector->selectTarget(target);hex->setText(value);
            QMetaObject::invokeMethod(hex,"textEdited",Qt::DirectConnection,Q_ARG(QString,value));settle();checkpointHistory();};
        auto partAt=[&](int pos){for(const auto &r:view->geometry.runs)if(pos>=r.start&&pos<r.start+r.length)return r.part;return PartStyle{};};
        auto state=[&]{return encodeNativeProject(captureProject());};
        RasterOptions opt;opt.size={960,480};opt.transparent=true;opt.antialias=false;
        auto render=[&](const QString &name=QString()){auto r=view->renderExport(opt);
            if(!r.error.isEmpty()||r.image.isNull()||(!name.isEmpty()&&!r.image.save(path(name))))return QImage{};return r.image;};
        const auto base=render();if(base.isNull())return fail("baseline");
        std::vector<QPair<int,int>> spans;int start=-1;
        for(int x=0;x<base.width();++x){bool occupied=false;for(int y=0;y<base.height();++y)if(qAlpha(base.pixel(x,y))>0){occupied=true;break;}
            if(occupied&&start<0)start=x;if(!occupied&&start>=0){spans.push_back({start,x});start=-1;}}
        if(start>=0)spans.push_back({start,base.width()});if(spans.size()!=4)return fail("four glyph spans");
        auto changes=[&](const QImage &a,const QImage &b,int index){
            if(a.isNull()||b.isNull()||a.size()!=b.size())return -1;
            int n=0;auto span=spans[size_t(index)];
            for(int y=0;y<a.height();++y)for(int x=span.first;x<span.second;++x){const auto l=a.pixel(x,y),r=b.pixel(x,y);
                if(std::abs(qRed(l)-qRed(r))+std::abs(qGreen(l)-qGreen(r))+std::abs(qBlue(l)-qBlue(r))+std::abs(qAlpha(l)-qAlpha(r))>18)++n;}
            return n;
        };
        select(0,1);const auto original=state();paint(ColourTarget::Front,"#E45345");
        const auto changed=state();const auto red=render();
        if(red.isNull()||partAt(0).colours[0]!=QColor("#e45345")||partAt(1).colours[0].isValid()||
           view->color!=p.look.front||changes(base,red,0)<100||changes(base,red,1)>5||
           changes(base,red,2)>5||changes(base,red,3)>5)return fail("selected colour pixel isolation");
        stepHistory(-1);settle();if(state()!=original)return fail("selected colour undo");
        stepHistory(1);settle();if(state()!=changed)return fail("selected colour redo");
        select(2,3);paint(ColourTarget::All,"#39ACA6");
        const auto two=render("selected-colours-export.png");
        if(changes(red,two,2)<100||changes(red,two,0)>5||changes(base,two,1)>5||changes(base,two,3)>5)return fail("second glyph pixel isolation");
        for(const auto &c:partAt(2).colours)if(c!=QColor("#39aca6"))return fail("selected all colour surfaces");
        if(view->background!=p.look.background||view->color!=p.look.front)return fail("selected all left scene defaults unchanged");
        if(!grab().save(path("selected-colours-workspace.png")))return fail("colour screenshot");
        colourScope->setCurrentIndex(1);select(0,0);colourInspector->selectTarget(ColourTarget::Front);
        const auto noSelection=state();if(hex->isEnabled())return fail("selection-only colour disabled");
        paint(ColourTarget::All,"#101010");if(state()!=noSelection)return fail("no selection colour safety");
        colourInspector->selectTarget(ColourTarget::Background);if(!hex->isEnabled())return fail("background separate");
        paint(ColourTarget::Background,"#181C26");if(view->background!=QColor("#181c26"))return fail("background scene-wide");
        setDesignMode(DesignMode::Border,true);settle();if(!panelTarget())return fail("frame target");
        auto oldPanel=view->geometry.design.colour;
        select(0,1);colourScope->setCurrentIndex(1);paint(ColourTarget::Sides,"#B56323");
        if(partAt(0).colours[1]!=QColor("#b56323")||view->geometry.design.colour!=oldPanel)return fail("explicit selection over frame target");
        colourScope->setCurrentIndex(2);paint(ColourTarget::Front,"#446688");
        if(view->color!=QColor("#446688")||partAt(0).colours[0]!=QColor("#e45345")||view->geometry.design.colour!=oldPanel)return fail("lettering defaults preserve overrides");
        colourScope->setCurrentIndex(3);paint(ColourTarget::Front,"#D8B650");
        if(view->color!=QColor("#d8b650")||view->geometry.design.colour!=QColor("#d8b650")||
           partAt(0).colours[0].isValid()||partAt(2).colours[0].isValid()||partAt(0).colours[1]!=QColor("#b56323"))
            return fail("All scope only clears chosen surface colour");
        selectInspector(8);textureScope->setCurrentIndex(1);textureTarget->setCurrentIndex(TextureCount);select(0,1);
        if(!applyTexturePreset(2))return fail("selected All surfaces texture");
        for(int i=0;i<TextureCount;++i)if(!partAt(0).textures[size_t(i)].texture.active()||partAt(1).textures[size_t(i)].assigned||
           view->textures[size_t(i)].active()||view->geometry.design.textures[size_t(i)].active())return fail("selected All texture surfaces isolated");
        textureRotation->setValue(18);settle();
        for(const auto &o:partAt(0).textures)if(o.texture.rotation!=18)return fail("selected all angle");
        select(2,3);textureTarget->setCurrentIndex(0);if(!applyTexturePreset(3))return fail("second texture");
        const auto originalR=partAt(0).textures[0].texture.digest,originalS=partAt(2).textures[0].texture.digest;
        textureScope->setCurrentIndex(3);textureRotation->setValue(42);settle();
        if(partAt(0).textures[0].texture.digest!=originalR||partAt(2).textures[0].texture.digest!=originalS||
           partAt(0).textures[0].texture.rotation!=42||partAt(2).textures[0].texture.rotation!=42)
            return fail("All transform preserves independent images");
        textureTarget->setCurrentIndex(TextureCount);if(!applyTexturePreset(1))return fail("All scope and All surfaces texture");
        for(int i=0;i<TextureCount;++i){
            auto def=view->textures[size_t(i)],panel=view->geometry.design.textures[size_t(i)];
            if(!def.active()||!panel.active()||def.digest!=panel.digest)return fail("All texture banks");
            for(const auto &run:view->geometry.runs)if(!effectiveTexture(run,i).active()||effectiveTexture(run,i).digest!=def.digest)return fail("All scope includes existing overrides");
        }
        const auto textured=render("all-surfaces-textures.png");if(textured.isNull()||!grab().save(path("all-surfaces-workspace.png")))return fail("all texture evidence");
        const auto old=state();settle();checkpointHistory();textureRemoveButton->click();settle();checkpointHistory();
        if(state()==old)return fail("all texture remove no edit");
        for(int i=0;i<TextureCount;++i){
            if(view->textures[size_t(i)].active()||view->geometry.design.textures[size_t(i)].active())return fail("all texture defaults removed");
            for(const auto &run:view->geometry.runs)if(effectiveTexture(run,i).active())return fail("all selected overrides removed");
        }
        stepHistory(-1);settle();if(state()!=old)return fail("all texture remove undo");
        const auto file=path("all-scope.rbsb3d");if(!saveNativeTo(file,false))return fail("save");
        startNewProject();settle();if(!openNative(file,false)||state()!=old)return fail("reopen all scope");
        settle();
        qInfo()<<"Surface scope QA passed: automatic selected colours, independent rendered glyph pixels, all colour surfaces, background isolation, no-selection guard, shared defaults, frame+lettering All, texture mapping preservation, All texture surfaces, undo/redo and exact project round trip.";
        return true;
    }
    bool checkTextureWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Texture workspace QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        resize(1600,900);applyPreset(0,2);selectInspector(8);settle();
        finishBox->setCurrentIndex(int(SurfaceFinish::Classic));
        view->rx=0;view->ry=0;view->rz=0;view->fit();
        RasterOptions opt;opt.size={800,480};opt.transparent=true;opt.antialias=false;
        auto render=[&](const QString &name=QString()){
            auto r=view->renderExport(opt);
            if(!r.error.isEmpty()||r.image.isNull())return QImage{};
            if(!name.isEmpty()&&!r.image.save(path(name)))return QImage{};
            return r.image;
        };
        auto differences=[](const QImage &a,const QImage &b,int threshold=12){
            if(a.isNull()||b.isNull()||a.size()!=b.size())return -1;
            int count=0;
            for(int y=0;y<a.height();y+=2)for(int x=0;x<a.width();x+=2){
                const auto p=a.pixelColor(x,y),q=b.pixelColor(x,y);
                if(std::abs(p.red()-q.red())+std::abs(p.green()-q.green())+
                   std::abs(p.blue()-q.blue())+std::abs(p.alpha()-q.alpha())>threshold)++count;
            }
            return count;
        };
        auto different=[&](const QImage &a,const QImage &b){return differences(a,b)>100;};
        const auto before=render();if(before.isNull())return fail("baseline");
        // Original, non-square, asymmetric fixture with varying colour/height
        // and fractional image alpha. It must enter through the actual loader.
        QImage custom(192,128,QImage::Format_RGBA8888);
        for(int y=0;y<custom.height();++y)for(int x=0;x<custom.width();++x){
            int r=std::clamp(130+int(85*std::sin(x*.11)),0,255);
            int g=std::clamp(120+int(100*std::sin(y*.17+x*.025)),0,255);
            int b=std::clamp(120+int(75*std::cos(x*.055+y*.080)),0,255);
            custom.setPixelColor(x,y,QColor(r,g,b,x<24?130:255));
        }
        const auto source=path("source.png");
        if(!custom.save(source)||textureTarget->count()!=TextureCount+1)return fail("custom source");
        textureTarget->setCurrentIndex(0);
        if(!loadTextureFile(source)||!view->textures[0].active()||view->textures[1].active()||
           view->textures[2].active()||view->textures[3].active())return fail("front import or isolation: "+textureError);
        const auto first=render("imported-front.png");if(!different(before,first))return fail("import did not render");
        textureEnabled->setChecked(false);
        if(differences(before,render())>5)return fail("disabling texture changed legacy rendering");
        textureEnabled->setChecked(true);
        textureScale->setValue(65);auto scaled=render();
        if(!different(first,scaled))return fail("tile scale");
        textureRotation->setValue(43);auto rotated=render();
        if(!different(scaled,rotated))return fail("rotation");
        textureX->setValue(33);auto shifted=render();
        if(!different(rotated,shifted))return fail("X offset");
        textureY->setValue(-27);auto shiftedY=render();
        if(!different(shifted,shiftedY))return fail("Y offset");
        textureBump->setValue(85);auto bump=render("bump.png");
        if(!different(shiftedY,bump))return fail("bump did not change normal lighting");
        // Exercise every original preset in the same real rendering pipeline.
        for(int i=0;i<texturePresetNames().size();++i){
            texturePresets->setCurrentIndex(i);
            if(!applyTexturePreset(i))return fail("preset: "+textureError);
            auto image=render(QString("preset-%1.png").arg(i));
            if(!different(before,image))return fail("preset did not render");
        }
        if(!loadTextureFile(source))return fail("restore imported front");
        const auto frontDigest=view->textures[0].digest;
        view->ry=180;view->fit();auto backBefore=render();
        textureTarget->setCurrentIndex(1);
        if(!applyTexturePreset(2)||!different(backBefore,render("back-marble.png")))return fail("back texture");
        if(view->textures[0].digest!=frontDigest)return fail("rear texture modified front");
        view->rx=15;view->ry=-34;view->rz=0;view->fit();auto bevelBefore=render();
        textureTarget->setCurrentIndex(2);if(!applyTexturePreset(1)||!different(bevelBefore,render("bevel.png")))
            return fail("independent bevel texture");
        auto sideBefore=render();
        textureTarget->setCurrentIndex(3);if(!applyTexturePreset(3)||!different(sideBefore,render("extrusion.png")))
            return fail("independent extrusion texture");
        // Preserve the imported picture and all transforms without relying on
        // the original file, even with several other independently assigned assets.
        textureTarget->setCurrentIndex(0);settle();
        if(textureScale->value()!=65||textureRotation->value()!=43||textureX->value()!=33||
           textureY->value()!=-27||textureBump->value()!=85)return fail("per-surface transforms lost");
        const auto final=render("mixed-surfaces.png");const auto state=encodeNativeProject(captureProject());
        if(final.isNull()||!saveNativeTo(path("embedded-textures.rbsb3d"),false)||!QFile::remove(source))
            return fail("save and remove source");
        if(hasUnsavedChanges())return fail("dirty state after save");
        startNewProject();settle();
        if(view->textures[0].active())return fail("new project kept textures");
        if(!openNative(path("embedded-textures.rbsb3d"),false))return fail("reopen embedded project");
        settle();auto restored=render("reopened.png");
        if(differences(final,restored)>5||encodeNativeProject(captureProject())!=state||
           hasUnsavedChanges()||view->textures[0].digest!=frontDigest||
           !view->textures[1].active()||!view->textures[2].active()||!view->textures[3].active())
            return fail("embedded image/render round trip");
        selectInspector(8);settle();
        if(!grab().save(path("textures-workspace.png")))return fail("workspace screenshot");
        qInfo()<<"Textures passed: real raster import, all five preset renders, four independent surfaces, tile transforms, bump lighting, disable, embedded-source removal and exact project reopen.";
        return true;
    }
    bool checkMaterialWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Advanced material QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        resize(1600,900);applyPreset(0,2);selectInspector(7);settle();
        if(toolbox->currentIndex()!=7||!materialFinishBox||materialFinishBox->count()!=12)return fail("material controls");
        RasterOptions opt;opt.size={800,480};opt.transparent=true;opt.antialias=false;
        auto render=[&](const QString &name=QString()){
            auto r=view->renderExport(opt);
            if(!r.error.isEmpty()||r.image.isNull())return QImage{};
            if(!name.isEmpty()&&!r.image.save(path(name)))return QImage{};
            return r.image;
        };
        auto changed=[](const QImage &a,const QImage &b){
            if(a.isNull()||b.isNull()||a.size()!=b.size())return false;
            int count=0;
            for(int y=0;y<a.height();y+=2)for(int x=0;x<a.width();x+=2){
                const auto p=a.pixelColor(x,y),q=b.pixelColor(x,y);
                if(std::abs(p.red()-q.red())+std::abs(p.green()-q.green())+
                   std::abs(p.blue()-q.blue())+std::abs(p.alpha()-q.alpha())>12)++count;
            }
            return count>100;
        };
        auto alphaCounts=[](const QImage &image){
            std::array<int,3> result{};
            for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x){
                const int a=image.pixelColor(x,y).alpha();
                ++result[a==0?0:a==255?2:1];
            }
            return result;
        };
        // Distinct real exports of each new finish. Metals remain opaque in
        // the artwork interior; glass must retain a partial-alpha interior.
        QList<QImage> finishes;
        const QStringList labels{"gold.png","silver.png","chrome.png","brushed.png","glass.png"};
        for(int i=0;i<labels.size();++i){
            materialFinishBox->setCurrentIndex(int(SurfaceFinish::PolishedGold)+i);settle();
            if(finishBox->currentIndex()!=materialFinishBox->currentIndex())return fail("finish selector sync");
            auto result=render(labels[i]);if(result.isNull())return fail(labels[i]);
            const auto alphas=alphaCounts(result);
            if(alphas[0]<100||(i<4?alphas[2]<1000:alphas[1]<1000))return fail("incorrect alpha: "+labels[i]);
            for(const auto &before:finishes)if(!changed(before,result))return fail("finishes are not visually distinct: "+labels[i]);
            finishes.append(result);
        }
        materialFinishBox->setCurrentIndex(int(SurfaceFinish::Chrome));
        materialRoughness->setValue(8);auto sharp=render("chrome-sharp.png");
        materialGloss->setValue(18);auto rough=render("chrome-rough.png");
        if(materialRoughness->value()!=82||view->advanced.roughness!=82||!changed(sharp,rough))return fail("roughness/gloss");
        materialReflections->setValue(0);auto flat=render();
        if(!changed(rough,flat))return fail("reflections control");
        materialReflections->setValue(100);materialMetalness->setValue(0);auto nonmetal=render();
        if(!changed(rough,nonmetal))return fail("metallic control");
        materialMetalness->setValue(100);materialRoughness->setValue(22);
        materialFinishBox->setCurrentIndex(int(SurfaceFinish::Glass));
        materialTransmission->setValue(0);auto solid=render();
        materialTransmission->setValue(92);materialIor->setValue(1.0);auto refractLow=render();
        materialIor->setValue(2.15);auto refractHigh=render("glass-refraction.png");
        if(!changed(solid,refractLow)||!changed(refractLow,refractHigh)||
           alphaCounts(solid)[2]<1000||alphaCounts(refractHigh)[1]<1000)return fail("glass transmission/refraction");
        const auto png=QImage(path("glass-refraction.png"));
        if(png.isNull()||alphaCounts(png)!=alphaCounts(refractHigh))return fail("glass PNG alpha round trip");
        // The editor's selected background is opaque. Export mode must not
        // accidentally retain the transparent alpha channel in the artwork.
        opt.transparent=false;auto composed=render("glass-background.png");
        if(composed.isNull()||alphaCounts(composed)[2]!=composed.width()*composed.height())
            return fail("opaque-background composite");
        opt.transparent=true;
        // The existing selection finish controls can mix legacy/new/transparent
        // surfaces. Global physical parameters must survive saving and loading.
        materialFinishBox->setCurrentIndex(int(SurfaceFinish::PolishedGold));
        auto cursor=edit->textCursor();cursor.setPosition(0);cursor.setPosition(1,QTextCursor::KeepAnchor);edit->setTextCursor(cursor);
        partFinish->setCurrentIndex(int(SurfaceFinish::Glass)+1);settle();
        auto mixed=render("mixed-gold-glass.png");
        if(mixed.isNull()||alphaCounts(mixed)[1]<300||alphaCounts(mixed)[2]<300)return fail("selected glass finish");
        cursor.clearSelection();edit->setTextCursor(cursor);settle();
        const auto state=encodeNativeProject(captureProject());
        if(!hasUnsavedChanges()||!saveNativeTo(path("advanced-materials.rbsb3d"),false))return fail("save");
        startNewProject();settle();
        if(!openNative(path("advanced-materials.rbsb3d"),false))return fail("reopen");
        settle();const auto reopened=render("reopened.png");
        if(reopened.isNull()||changed(mixed,reopened)||encodeNativeProject(captureProject())!=state||
           materialTransmission->value()!=92||materialIor->value()!=2.15||
           materialRoughness->value()!=22||hasUnsavedChanges())return fail("material persistence");
        selectInspector(7);settle();
        if(!grab().save(path("materials-workspace.png")))return fail("workspace screenshot");
        qInfo()<<"Advanced materials passed: five finishes, gloss/roughness, metallic and reflections, real partial-alpha PNG, refraction, mixed text and native file round trip.";
        return true;
    }
    bool checkShadowWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Shadow QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        resize(1600,900);applyPreset(1,0);designButtons[0]->click();selectInspector(10);
        if(toolbox->currentIndex()!=10||!quick[10]->isChecked()||!shadowEnabled->isVisible())return fail("dedicated shadow inspector");
        handles->setChecked(false);view->finish=SurfaceFinish::Classic;view->background=QColor("#d9dce3");
        view->rx=5;view->ry=-12;view->rz=0;view->fit();settle();checkpointHistory();
        RasterOptions opt;opt.size={960,540};opt.transparent=true;opt.meshQuality=int(MeshQuality::Ultra);
        const auto plain=view->renderExport(opt);
        if(!plain.error.isEmpty()||plain.image.isNull()||view->lighting.shadows.enabled)return fail("unshadowed export/default");
        const auto before=nativeProjectState(captureProject());
        shadowEnabled->setChecked(true);settle();checkpointHistory();
        const auto after=nativeProjectState(captureProject());
        if(before==after||!view->lighting.shadows.enabled||!undoAction->isEnabled())return fail("enable control/history");
        undoAction->trigger();settle();
        if(nativeProjectState(captureProject())!=before||shadowEnabled->isChecked())return fail("shadow undo");
        redoAction->trigger();settle();
        if(nativeProjectState(captureProject())!=after||!shadowEnabled->isChecked())return fail("shadow redo");
        shadowDistance->setValue(24);shadowAzimuth->setValue(-35);shadowElevation->setValue(23);
        shadowOpacity->setValue(82);shadowSoftness->setValue(36);settle();
        const auto soft=view->renderExport(opt);
        if(!soft.error.isEmpty()||soft.image.isNull()||soft.image==plain.image)return fail("soft shadows");
        int shadowPixels=0,clearPixels=0;float ma=0;
        for(int y=0;y<opt.size.height();++y)for(int x=0;x<opt.size.width();++x){
            const int a=qAlpha(soft.image.pixel(x,y));
            if(qAlpha(plain.image.pixel(x,y))==0&&a>8&&a<255){++shadowPixels;ma=std::max(ma,float(a));}
            if(a==0)++clearPixels;
        }
        if(shadowPixels<100||clearPixels<100||ma<50)return fail("transparent shadow coverage");
        if(!soft.image.save(path("soft-shadow-alpha.png")))return fail("alpha evidence");
        shadowAzimuth->setValue(35);settle();
        const auto reversed=view->renderExport(opt);
        if(!reversed.error.isEmpty()||reversed.image==soft.image)return fail("shadow direction");
        shadowSoftness->setValue(0);settle();
        const auto hard=view->renderExport(opt);
        if(!hard.error.isEmpty()||hard.image==reversed.image)return fail("hard/soft control");
        shadowOpacity->setValue(0);settle();
        const auto zero=view->renderExport(opt);
        if(!zero.error.isEmpty()||zero.image!=plain.image)return fail("zero opacity must preserve original");
        shadowOpacity->setValue(82);shadowSoftness->setValue(36);shadowBackdrop->setChecked(false);settle();
        const auto noBackdrop=view->renderExport(opt);
        if(!noBackdrop.error.isEmpty()||noBackdrop.image.isNull())return fail("no backdrop rendering");
        for(int y=0;y<opt.size.height();++y)for(int x=0;x<opt.size.width();++x)
            if(qAlpha(plain.image.pixel(x,y))==0&&qAlpha(noBackdrop.image.pixel(x,y))>0)return fail("backdrop toggle alpha");
        // Board shadows must remain even with the backdrop disabled.
        designButtons[2]->click();selectInspector(10);view->geometry.design.colour=QColor("#d9a750");
        view->geometry.design.finish=int(SurfaceFinish::Classic);view->color=QColor("#eae5d3");view->flank=QColor("#b4a38e");
        view->rebuild();view->fit();settle();shadowEnabled->setChecked(false);settle();
        const auto boardPlain=view->renderExport(opt);
        shadowEnabled->setChecked(true);settle();
        const auto board=view->renderExport(opt);
        if(!board.error.isEmpty()||board.image.isNull()||!boardPlain.error.isEmpty()||boardPlain.image.isNull())return fail("board rendering");
        int changedPixels=0;
        for(int y=0;y<opt.size.height();++y)for(int x=0;x<opt.size.width();++x){
            const auto a=boardPlain.image.pixel(x,y),b=board.image.pixel(x,y);
            if(qAlpha(a)==255&&qAlpha(b)==255&&qGray(a)-qGray(b)>12)++changedPixels;
        }
        if(changedPixels<100)return fail("no cast shadow on opaque surfaces");
        if(!board.image.save(path("raised-board-shadow.png")))return fail("board evidence");
        shadowBackdrop->setChecked(true);shadowAzimuth->setValue(-30);view->zoom=.78f;view->update();settle();
        // Tile partitions must not change the light projection / alpha.
        opt.size={1024,576};
        const auto tiledA=view->renderExport(opt,nullptr,256),tiledB=view->renderExport(opt,nullptr,512);
        if(!tiledA.error.isEmpty()||!tiledB.error.isEmpty()||tiledA.image.isNull()||tiledB.image.isNull())return fail("tiled shadow export");
        qint64 different=0;
        for(int y=0;y<opt.size.height();++y)for(int x=0;x<opt.size.width();++x){
            const auto a=tiledA.image.pixel(x,y),b=tiledB.image.pixel(x,y);
            if(std::max({std::abs(qRed(a)-qRed(b)),std::abs(qGreen(a)-qGreen(b)),std::abs(qBlue(a)-qBlue(b)),std::abs(qAlpha(a)-qAlpha(b))})>12)++different;
        }
        if(different*1000>qint64(opt.size.width())*opt.size.height()*3)return fail("tiled shadow continuity");
        const auto savedSoftness=shadowSoftness->value();
        shadowSoftness->setValue(0);settle();
        RasterOptions large=opt;large.size={7680,4320};
        const auto shadow8k=view->renderExport(large);
        if(!shadow8k.error.isEmpty()||shadow8k.image.size()!=large.size||shadow8k.samples<4||shadow8k.tiles<=1)
            return fail("8K shadow export dimensions, tiles or AA");
        qint64 alpha8k=0;
        for(int y=0;y<large.size.height();y+=8)for(int x=0;x<large.size.width();x+=8){
            const int a=qAlpha(shadow8k.image.pixel(x,y));if(a>0&&a<255)++alpha8k;
        }
        if(alpha8k<100)return fail("8K shadow alpha coverage");
        if(!shadow8k.image.save(path("8k-hard-shadow.png")))return fail("8K shadow evidence");
        shadowSoftness->setValue(savedSoftness);settle();
        const auto state=nativeProjectState(captureProject());
        const auto project=path("cast-shadows.rbsb3d");
        if(!saveNativeTo(project,false)||!openNative(project,false)||nativeProjectState(captureProject())!=state||
           !shadowEnabled->isChecked()||shadowAzimuth->value()!=-30||shadowSoftness->value()!=36)return fail("shadow project save/reopen");
        settle();
        if(!grab().save(path("shadow-workspace.png")))return fail("workspace evidence");
        qInfo()<<"Cast shadow QA passed: controls, undo/redo, transparency, direction, softness, zero opacity, board surfaces, tile continuity and project persistence."<<"Partial alpha pixels:"<<shadowPixels<<"Surface pixels:"<<changedPixels<<"Tile differences:"<<different;
        return true;
    }
    bool checkAnimationWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Animation workspace QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        auto wait=[](int ms){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        auto state=[&]{return nativeProjectState(captureProject());};
        if(!view->ready||!QDir().mkpath(folder)||animationDock->isVisible())return fail("graphics/default hidden timeline");
        resize(1600,900);
        auto p=captureProject();p.text="RBSB";p.geometry.runs.clear();TextStyleRun run;
        run.start=0;run.length=p.text.size();run.family="DejaVu Sans";run.bold=true;
        p.geometry.runs.push_back(run);p.geometry.quality=MeshQuality::Preview;
        p.geometry.design.mode=DesignMode::Border;p.geometry.design.shape=DesignShape::RoundedRectangle;
        p.geometry.design.colour=QColor("#d3a85a");p.geometry.depth=.18f;
        p.look.front=QColor("#4d9ccb");p.look.back=QColor("#a84d37");p.look.finish=SurfaceFinish::Chrome;
        p.angles=p.fitAngles=QVector3D(0,0,0);p.zoom=.7f;p.pan={};
        p.lighting.reflection.enabled=true;p.lighting.shadows.enabled=true;
        p.lighting.occlusion.enabled=true;QString error;
        if(!makeTexturePreset(0,p.look.textures[0],error))return fail(error);
        p.look.textures[0].enabled=true;applyNativeState(p);settle();resetHistory();
        animationDock->show();settle();
        auto *mode=animationPanel->findChild<QComboBox*>("animationMode");
        auto *duration=animationPanel->findChild<QDoubleSpinBox*>("animationDuration");
        auto *fps=animationPanel->findChild<QSpinBox*>("animationFPS");
        auto *start=animationPanel->findChild<QSpinBox*>("animationStart");
        auto *end=animationPanel->findChild<QSpinBox*>("animationEnd");
        auto *speed=animationPanel->findChild<QSpinBox*>("animationSpeed");
        auto *loop=animationPanel->findChild<QCheckBox*>("animationLoop");
        auto *slider=animationPanel->findChild<QSlider*>("animationTimeline");
        auto *play=animationPanel->findChild<QPushButton*>("animationPlay");
        auto *pause=animationPanel->findChild<QPushButton*>("animationPause");
        auto *stop=animationPanel->findChild<QPushButton*>("animationStop");
        if(!mode||!duration||!fps||!start||!end||!speed||!loop||!slider||!play||!pause||!stop||
           !animationDock->isVisible()||play->isEnabled()||!mode->isVisible())return fail("timeline controls");
        RasterOptions opt;opt.size={640,360};opt.transparent=true;opt.fit=false;opt.meshQuality=0;
        auto render=[&](){auto r=view->renderExport(opt);if(!r.error.isEmpty())qWarning()<<r.error;return r.image;};
        const auto original=render();if(original.isNull())return fail("original frame");
        const auto before=state();mode->setCurrentIndex(int(MotionMode::RotateY));settle();checkpointHistory();
        const auto rotary=state();
        if(!play->isEnabled()||slider->maximum()!=120||before==rotary)return fail("mode change");
        stepHistory(-1);settle();if(state()!=before||mode->currentIndex()!=0)return fail("undo animation");
        stepHistory(1);settle();if(state()!=rotary||mode->currentIndex()!=1)return fail("redo animation");
        const auto h=history.size();const auto camera=view->angles();
        slider->setValue(30);settle();const auto quarter=render();
        if(quarter.isNull()||quarter==original||view->angles()!=camera||view->renderAngles()!=QVector3D(0,90,0)||
           view->fitAngles()!=p.fitAngles||state()!=rotary||history.size()!=h)return fail("scrubbing changed design or missed pose");
        if(!quarter.save(path("animation-quarter-turn.png")))return fail("quarter evidence");
        slider->setValue(60);settle();const auto rear=render();
        if(rear.isNull()||rear==quarter||rear==original||!rear.save(path("animation-rear.png")))return fail("rear render");
        slider->setValue(30);settle();if(render()!=quarter)return fail("deterministic frame repeat");
        slider->setValue(120);settle();if(render()!=original)return fail("360-degree loop endpoint");
        stop->click();settle();if(animationPanel->previewing()||!view->motionOffset.isNull()||render()!=original)return fail("stop restores still");
        // Real GUI playback on a slow software backend: elapsed time may skip
        // frames but must advance, pause and eventually finish accurately.
        mode->setCurrentIndex(int(MotionMode::SwingY));settle();
        if(start->value()!=-45||end->value()!=45)return fail("swing defaults");
        start->setValue(-30);end->setValue(70);duration->setValue(2.0);fps->setValue(24);speed->setValue(100);
        loop->setChecked(true);settle();checkpointHistory();const auto swingState=state();
        slider->setValue(24);settle();
        if(view->renderAngles()!=QVector3D(0,70,0)||!grab().save(path("animation-workspace.png")))return fail("swing midpoint/workspace");
        const auto file=path("animation-saved.rbsb3d");
        if(!saveNativeTo(file,false)||hasUnsavedChanges())return fail("save during scrub");
        play->click();wait(220);pause->click();settle();
        if(animationPanel->playing()||!animationPanel->previewing()||pause->isEnabled())return fail("pause");
        const int paused=animationPanel->frame();const auto pausedPose=view->renderAngles();
        wait(120);if(animationPanel->frame()!=paused||view->renderAngles()!=pausedPose||state()!=swingState||hasUnsavedChanges())
            return fail("paused playback changes project");
        stop->click();loop->setChecked(false);duration->setValue(.25);fps->setValue(24);speed->setValue(200);
        settle();checkpointHistory();play->click();wait(1000);settle();
        if(animationPanel->playing()||animationPanel->frame()!=6||!animationPanel->previewing()||
           view->renderAngles()!=QVector3D(0,-30,0))return fail("non-loop completion");
        animationDock->hide();settle();if(animationPanel->previewing()||!view->motionOffset.isNull())return fail("hide stops preview");
        if(!openNative(file,false))return fail("reopen motion");settle();
        if(state()!=swingState||animationPanel->playing()||animationPanel->previewing()||!animationDock->isVisible()||
           slider->maximum()!=48||start->value()!=-30||end->value()!=70)return fail("portable motion state");
        startNewProject();settle();
        if(!(animationPanel->settings()==AnimationSettings{})||!view->motionOffset.isNull())return fail("new project resets animation");
        qInfo()<<"Animation workspace QA passed: real frame rendering with texture, lights, frame, shadow, reflection and AO; deterministic scrub, controls, undo/redo, playback, pause, stop, hide, portable save and new.";
        return true;
    }
    bool checkProductionWorkspace(const QString &folder){
        auto fail=[&](const QString &why){view->releaseProduction();qCritical()<<"Production smoke:" <<why;return false;};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics/output");
        const auto original=nativeProjectState(captureProject());NativeProject source;
        source.font=QFont("DejaVu Sans",12,QFont::Bold);setProductionText(source,"RBSB");
        source.geometry.quality=MeshQuality::Preview;source.geometry.bevelWidth=.012f;
        source.angles=source.fitAngles={0,0,0};
        auto p=newProduction(source);p.fps=8;p.scenes[0].durationMs=1000;
        auto &s=p.scenes[0];
        QString error;SvgShape shape;
        if(!parseSvgShape("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 50'><rect width='100' height='50'/></svg>","Panel",shape,error))return fail(error);
        auto board=[&](QColor colour,int z){
            ProductionLayer l;l.name="Panel";l.art=source;setProductionText(l.art,{});
            l.art.geometry.design.mode=DesignMode::Board;l.art.geometry.design.customShape=shape;l.art.geometry.design.useCustomShape=true;
            l.art.geometry.design.colour=colour;l.art.geometry.design.finish=int(SurfaceFinish::Matte);l.transform.z=z;return l;
        };
        s.layers={board(QColor("#ff2020"),0),board(QColor("#2020ff"),70)};s.touch();
        RasterOptions o;o.size={640,360};o.meshQuality=0;
        const ProductionSceneRenderer renderer=[this](const auto &scene,int at,const auto &options,QString &why){return view->renderProductionScene(scene,at,options,why);};
        auto render=[&]{return renderer(p.scenes[0],0,o,error);};
        auto blue=render();if(blue.isNull())return fail(error);
        auto &a=p.scenes[0];a.layers[0].transform.z=120;
        auto red=render();if(red.isNull())return fail(error);
        const auto b=blue.pixelColor(320,180),r=red.pixelColor(320,180);
        if(!(b.blue()>b.red()+20&&r.red()>r.blue()+20))return fail(QString("shared depth: %1 vs %2").arg(b.name(),r.name()));
        a.layers[0].visible=false;auto hidden=render();if(hidden!=blue)return fail("hidden layer altered other layer");
        a.layers[0].visible=true;a.layers[0].transform.x=-55;a.layers[0].transform.z=50;
        a.layers[1].transform.x=45;a.layers[1].transform.z=0;
        ProductionLayer title;title.name="Text";title.art=source;title.transform={0,10,100,75,75,100,0,0,0};a.layers.append(title);a.touch();
        a.environment.angles=a.environment.fitAngles={8,-12,0};a.environment.lighting.shadows.enabled=true;a.environment.lighting.occlusion.enabled=true;
        auto composite=render();if(composite.isNull()||!composite.save(QDir(folder).filePath("layered-scene.png")))return fail(error);
        // Animate the selected layer without changing other objects, then the shared camera.
        auto animated=a;animated.layers.last().art.animation.mode=MotionMode::RotateY;
        animated.layers.last().art.animation.durationMs=1000;animated.layers.last().art.animation.fps=8;
        const auto rotating=renderer(animated,250,o,error);
        if(rotating.isNull()||rotating==composite)return fail("layer motion: "+error);
        animated.environment.animation.mode=MotionMode::SwingY;animated.environment.animation.startAngle=-35;animated.environment.animation.endAngle=35;
        const auto cameraMotion=renderer(animated,250,o,error);
        if(cameraMotion.isNull()||cameraMotion==rotating)return fail("scene camera motion: "+error);
        auto next=newProductionScene(source,"Scene 2");next.durationMs=1000;title.art.look.front=Qt::yellow;title.transform.x=50;title.art.animation.mode=MotionMode::SwingY;title.art.animation.durationMs=1000;next.layers.append(title);
        a.transition=SceneTransition::Crossfade;a.transitionMs=500;p.scenes.append(next);
        const auto filename=QDir(folder).filePath("sample.rbsbshow");Production restored;
        if(!saveProduction(filename,p,error)||!loadProduction(filename,restored,error)||encodeProduction(restored)!=encodeProduction(p))return fail("save/reopen: "+error);
        auto blend=renderProductionFrame(restored,6,o,renderer,error);if(blend.isNull()||!blend.save(QDir(folder).filePath("crossfade.png")))return fail(error);
        AnimationExportOptions opt;opt.format=AnimationFormat::PNGSequence;opt.raster=o;opt.raster.size={320,180};
        const auto settings=productionExportSettings(restored);
        if(!writeAnimation(QDir(folder).filePath("frames"),settings,opt,[&](int frame,QString &e){return renderProductionFrame(restored,frame,opt.raster,renderer,e);},{},error))return fail("export: "+error);
        opt.format=AnimationFormat::MP4;
        if(!writeAnimation(QDir(folder).filePath("production.mp4"),settings,opt,[&](int frame,QString &e){return renderProductionFrame(restored,frame,opt.raster,renderer,e);},{},error))return fail("MP4 export: "+error);
        if(productionEditorTest(this,source,renderer,folder))return fail("widget controls");
        view->releaseProduction();
        if(nativeProjectState(captureProject())!=original)return fail("designer state changed");
        qInfo()<<"Production smoke: shared-depth XYZ layers, independent materials, hidden layer, SVG, text, save/reopen, transition, export and controls passed.";return true;
    }
    bool checkTimelineWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Professional timeline QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output");
        auto path=[&](QString name){return QDir(folder).filePath(name);};
        auto state=[&]{return nativeProjectState(captureProject());};
        resize(1600,960);auto p=captureProject();p.font=QFont("DejaVu Sans",12,QFont::Bold);p.text="AB CD\nEF GH";
        p.geometry=MeshOptions{};p.geometry.quality=MeshQuality::Preview;p.geometry.depth=.1f;p.geometry.design.mode=DesignMode::Board;
        p.geometry.design.shape=DesignShape::RoundedRectangle;p.geometry.design.padding=40;
        p.angles=p.fitAngles={8,-12,0};p.pan={};p.zoom=1;p.lighting=defaultLighting();
        p.lighting.shadows.enabled=true;p.lighting.occlusion.enabled=true;p.lighting.reflection.enabled=true;
        auto mesh=makeTextMesh(p.text,p.font,p.geometry,false,MotionScope::Character);
        if(mesh.timelineTargets.characters!=QStringList{"A","B","C","D","E","F","G","H"}||mesh.timelineTargets.words!=QStringList{"AB","CD","EF","GH"}||
            mesh.timelineTargets.lines!=QStringList{"AB CD","EF GH"}||!mesh.timelineTargets.support)return fail("mixed hierarchy labels");
        QVector3D sharedPivot;bool matched=false;
        for(const auto &b:mesh.batches)if(b.motionGroup==2){if(b.motionWord!=1||b.motionLine!=0)return fail("mixed word/line mapping");sharedPivot=b.wordPivot;matched=true;}
        if(!matched)return fail("character mapping missing");
        for(const auto &b:mesh.batches)if(b.motionGroup==3&&b.wordPivot!=sharedPivot)return fail("word pivot coherence");
        p.animation=AnimationSettings{};p.animation.mode=MotionMode::Timeline;p.animation.durationMs=1000;p.animation.fps=6;p.animation.loop=false;
        auto add=[&](TrackTarget target,int index,MotionKey first,MotionKey end){
            TimelineTrack t;t.target=target;t.index=index;TimelineKey a,b;a.pose=first;b.pose=end;a.easing=TrackEase::Smooth;t.keys={a,b};p.animation.tracks.append(t);
        };
        add(TrackTarget::Character,0,{0,0,0,100,0,0,0,0},{1000,0,0,100,0,0,0,100});
        add(TrackTarget::Word,1,{0,0,0,100,0,0,0,100},{1000,24,0,100,0,30,0,100});
        add(TrackTarget::Line,1,{0,0,0,100,0,0,0,100},{1000,0,-12,100,0,0,-10,100});
        add(TrackTarget::Support,0,{0,0,0,100,0,0,0,100},{1000,0,0,100,0,-18,0,100});
        add(TrackTarget::Camera,0,{0,0,0,100,0,0,0,100},{1000,-10,0,105,0,8,0,100});
        add(TrackTarget::Light,0,{0,0,0,100,0,0,0,100},{1000,0,0,100,15,60,0,100});
        p.animation.tracks.last().keys.first().intensity=65;p.animation.tracks.last().keys.last().intensity=100;p.animation.tracks.last().keys.last().colour=QColor("#90cbff");
        if(!validAnimation(p.animation))return fail("fixture validation");
        applyNativeState(p);animationDock->show();settle();resetHistory();const auto original=state();
        RasterOptions opt;opt.size={480,270};opt.meshQuality=0;opt.transparent=true;
        auto render=[&](int frame){animationPanel->seek(frame);settle();const auto r=view->renderExport(opt);if(!r.error.isEmpty())qWarning()<<r.error;return r.image;};
        const auto a=render(0),b=render(3),c=render(6);
        if(a.isNull()||b.isNull()||c.isNull()||a==b||b==c||b!=render(3)||state()!=original||
           !a.save(path("timeline-start.png"))||!b.save(path("timeline-middle.png"))||!c.save(path("timeline-end.png")))return fail("deterministic actual timeline frame rendering");
        const auto native=path("multi-track.rbsb3d");
        if(!saveNativeTo(native,false)||!openNative(native,false)||state()!=original)return fail("portable timeline document");
        // Modal 3D library preview must render using an isolated frozen artwork session.
        bool gallery=false;const auto galleryStart=view->renderCounters();
        QTimer::singleShot(600,this,[&]{if(auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget())){
            gallery=d->objectName()=="animationLibraryDialog"&&view->renderCounters().animationFrames>galleryStart.animationFrames&&d->grab().save(path("real-3d-library.png"));d->reject();
        }});
        auto *browse=animationPanel->findChild<QPushButton*>("animationLibrary");if(!browse)return fail("library button");browse->click();
        if(!gallery||state()!=original)return fail("actual library rendering or document isolation");
        // Exercise actual draggable diamond and keyframe editor, then atomic apply.
        bool editor=false;const auto beforeEditor=view->renderCounters();
        QTimer::singleShot(650,this,[&]{
            auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d)return;
            auto *canvas=d->findChild<QWidget*>("timelineCanvas");auto *label=d->findChild<QLabel*>("timelinePreview");
            auto *time=d->findChild<QSpinBox*>("timelineKeyTime");auto *apply=d->findChild<QPushButton*>("timelineApply");
            if(!canvas||!label||!time||!apply){d->reject();return;}
            const QPointF from(canvas->width()-30,48),to(205+(canvas->width()-205-30)*.8,48);
            auto send=[&](QEvent::Type type,QPointF point,Qt::MouseButton button,Qt::MouseButtons buttons){
                QMouseEvent e(type,point,QPointF(canvas->mapToGlobal(point.toPoint())),button,buttons,Qt::NoModifier);QApplication::sendEvent(canvas,&e);
            };
            send(QEvent::MouseButtonPress,from,Qt::LeftButton,Qt::LeftButton);send(QEvent::MouseMove,to,Qt::NoButton,Qt::LeftButton);send(QEvent::MouseButtonRelease,to,Qt::LeftButton,Qt::NoButton);
            editor=d->objectName()=="timelineEditorDialog"&&std::abs(time->value()-800)<=2&&view->renderCounters().animationFrames>beforeEditor.animationFrames&&d->grab().save(path("professional-timeline.png"));
            if(editor)apply->click();else d->reject();
        });
        animationPanel->openProfessionalTimeline();settle();checkpointHistory();
        if(!editor||std::abs(animationPanel->settings().tracks[0].keys.last().pose.time-800)>2||state()==original)return fail("visual key drag/apply");
        const auto changed=state();stepHistory(-1);settle();if(state()!=original)return fail("timeline undo");stepHistory(1);settle();if(state()!=changed)return fail("timeline redo");
        const auto clip=animationPanel->settings();AnimationExportOptions options;options.raster=opt;options.format=AnimationFormat::PNGSequence;QString error;
        const auto before=view->renderCounters();const auto frames=path("timeline-frames");
        if(!renderAnimationTo(frames,clip,options,{},error)||QDir(frames).entryList({"*.png"},QDir::Files).size()!=animationExportFrames(clip))return fail("timeline PNG export "+error);
        const auto after=view->renderCounters();if(after.animationUploads!=before.animationUploads+1||after.animationFrames-before.animationFrames!=quint64(animationExportFrames(clip))||state()!=changed)return fail("timeline cache/export isolation");
        qInfo()<<"Professional timeline QA passed: mixed character/word/line hierarchy, board, camera, light, deterministic image frames, 3D gallery, draggable keys, undo/redo, native save and one-mesh PNG export.";
        return true;
    }
    bool checkAnimationStudioWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Animation studio QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output");
        const QFont f("DejaVu Sans",12,QFont::Bold);MeshOptions mesh;mesh.quality=MeshQuality::Preview;
        for(const auto scope:{MotionScope::Character,MotionScope::Word,MotionScope::Line}){
            const auto g=makeTextMesh("AB CD\nEF",f,mesh,false,scope);
            const int expected=scope==MotionScope::Character?6:scope==MotionScope::Word?3:2;
            if(g.motionGroups!=expected||g.vertices.empty())return fail("logical mesh groups");
            for(const auto &b:g.batches)if(b.motionGroup<0||b.motionGroup>=expected||!std::isfinite(b.motionPivot.x()))return fail("group pivot");
        }
        resize(1600,960);auto p=captureProject();p.text="AB CD\nEF";p.font=f;p.geometry=mesh;
        p.angles=p.fitAngles={0,0,0};p.pan={};p.zoom=1;p.lighting=defaultLighting();p.backdrop=BackgroundSettings{};
        p.animation.mode=MotionMode::Typewriter;p.animation.scope=MotionScope::Character;p.animation.durationMs=1000;
        p.animation.fps=6;p.animation.loop=false;applyNativeState(p);animationDock->show();settle();resetHistory();
        auto path=[&](QString name){return QDir(folder).filePath(name);};
        auto state=[&]{return nativeProjectState(captureProject());};
        auto saved=state();
        RasterOptions o;o.size={320,180};o.fit=true;o.transparent=true;o.meshQuality=0;
        auto frame=[&](int n){animationPanel->seek(n);settle();auto r=view->renderExport(o);if(!r.error.isEmpty())qWarning()<<r.error;return r.image;};
        auto count=[](const QImage &img){int pixels=0;for(int y=0;y<img.height();++y)for(int x=0;x<img.width();++x)if(qAlpha(img.pixel(x,y))>32)++pixels;return pixels;};
        auto first=frame(0),middle=frame(3),last=frame(6);
        if(first.isNull()||middle.isNull()||last.isNull()||count(first)!=0||count(middle)<100||count(last)<=count(middle))return fail("actual character reveal pixels");
        if(!middle.save(path("typewriter-middle.png"))||!last.save(path("typewriter-final.png"))||saved!=state())return fail("preview persistence");
        const auto project=path("typewriter.rbsb3d");
        if(!saveNativeTo(project,false)||!openNative(project,false)||state()!=saved)return fail("studio portable project");
        // Searchable gallery opens without altering the editable document.
        auto *browse=animationPanel->findChild<QPushButton*>("animationLibrary");if(!browse)return fail("library control");
        bool gallery=false;QTimer::singleShot(200,this,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;gallery=dialog->objectName()=="animationLibraryDialog"&&dialog->grab().save(path("animation-library.png"));dialog->reject();
        });browse->click();if(!gallery||state()!=saved)return fail("gallery preview");
        // Render real moving words above a board with all three depth effects.
        p.animation.mode=MotionMode::Wave;p.animation.scope=MotionScope::Word;p.animation.loop=true;
        p.geometry.design.mode=DesignMode::Board;p.lighting.shadows.enabled=true;p.lighting.occlusion.enabled=true;p.lighting.reflection.enabled=true;
        applyNativeState(p);settle();saved=state();o.transparent=false;
        auto a=frame(0),b=frame(2);
        if(a.isNull()||b.isNull()||a==b||state()!=saved||!b.save(path("word-wave.png")))return fail("word animation with scene effects");
        AnimationExportOptions opts;opts.raster=o;opts.format=AnimationFormat::PNGSequence;QString error;
        const auto counters=view->renderCounters();
        if(!renderAnimationTo(path("word-wave-frames"),p.animation,opts,{},error))return fail("studio sequence "+error);
        const auto after=view->renderCounters();
        if(after.animationUploads!=counters.animationUploads+1||after.animationFrames-counters.animationFrames!=quint64(animationExportFrames(p.animation))||state()!=saved)return fail("group mesh reused during export");
        qInfo()<<"Animation studio QA: logical groups, live reveal, project persistence, library, moving word effects and PNG sequence passed.";
        return true;
    }
    bool checkAnimationExportWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Animation export QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        auto state=[&]{return nativeProjectState(captureProject());};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output");
        resize(1700,1000);
        auto p=captureProject();p.text="RBSB 3D MAKER\nNEW HORIZONS\nCreate. Explore. Imagine.\nYour next great design starts here.";
        p.geometry.design=DesignSettings{};p.geometry.runs.clear();p.font=QFont("DejaVu Sans",12,QFont::Bold);
        const auto lines=p.text.split('\n');int offset=0;
        for(int i=0;i<lines.size();++i){
            p.geometry.runs.push_back({offset,int(lines[i].size()),p.font.family(),i==0?100:i==1?65:42,true,false});
            offset+=lines[i].size()+1;
        }
        p.geometry.quality=MeshQuality::Preview;p.geometry.depth=.045f;p.geometry.bevelWidth=.008f;
        p.angles=p.fitAngles={0,0,0};p.pan={};p.zoom=1;
        p.look.front=QColor("#76d6e4");p.look.sides=QColor("#306079");p.look.bevel=QColor("#a1dfeb");
        p.look.background=QColor("#080d17");p.look.finish=SurfaceFinish::SatinMetal;
        p.backdrop.mode=BackgroundMode::Radial;p.backdrop.secondary=QColor("#1a3148");
        p.lighting=defaultLighting();p.animation=AnimationSettings{};
        applyNativeState(p);settle();resetHistory();animationDock->show();settle();
        auto *templates=animationPanel->findChild<QComboBox*>("animationPresets");
        auto *timeline=animationPanel->findChild<QSlider*>("animationTimeline");
        auto *first=animationPanel->findChild<QPushButton*>("animationFirst");
        auto *last=animationPanel->findChild<QPushButton*>("animationLast");
        auto *exportButton=animationPanel->findChild<QPushButton*>("animationExport");
        auto *duration=animationPanel->findChild<QDoubleSpinBox*>("animationDuration");
        auto *fps=animationPanel->findChild<QSpinBox*>("animationFPS");
        auto *strength=animationPanel->findChild<QSpinBox*>("animationStrength");
        auto *ease=animationPanel->findChild<QComboBox*>("animationEasing");
        if(!templates||!timeline||!first||!last||!exportButton||!duration||!fps||!strength||!ease||templates->count()!=animationPresets().size()+1)
            return fail("new template and transport controls");
        const auto before=state();const int preset=templates->findText("Perspective title crawl");
        if(preset<=0)return fail("crawl template");
        templates->setCurrentIndex(preset);QMetaObject::invokeMethod(templates,"activated",Qt::DirectConnection,Q_ARG(int,preset));settle();checkpointHistory();
        const auto chosen=state();
        if(chosen==before||animationPanel->settings().mode!=MotionMode::PerspectiveCrawl||!exportButton->isEnabled()||
           view->text!=p.text||view->angles()!=p.angles||!strength->isEnabled())return fail("template applies motion only");
        stepHistory(-1);settle();if(state()!=before)return fail("template undo");
        stepHistory(1);settle();if(state()!=chosen)return fail("template redo");
        last->click();settle();if(animationPanel->frame()!=animationIntervals(animationPanel->settings()))return fail("jump last");
        first->click();settle();if(animationPanel->frame()!=0||!animationPanel->previewing())return fail("jump first");
        RasterOptions preview;preview.size={640,360};preview.transparent=true;preview.fit=true;preview.meshQuality=0;
        auto measure=[](const QImage &img){
            qint64 pixels=0,ys=0;
            for(int y=0;y<img.height();y+=2)for(int x=0;x<img.width();x+=2){
                if(qAlpha(img.pixel(x,y))>127){++pixels;ys+=y;}
            }
            return QPointF(double(pixels),pixels?double(ys)/pixels:0);
        };
        timeline->setValue(120);settle();const auto early=view->renderExport(preview).image;
        timeline->setValue(240);settle();const auto later=view->renderExport(preview).image;
        const auto a=measure(early),b=measure(later);
        if(early.isNull()||later.isNull()||a.x()<100||b.x()<40||a.x()<=b.x()||a.y()<=b.y()||
           view->angles()!=p.angles||state()!=chosen)return fail("real perspective crawl must rise and recede");
        if(!early.save(path("crawl-early.png"))||!later.save(path("crawl-later.png")))return fail("crawl evidence");
        timeline->setValue(180);settle();if(!grab().save(path("animation-templates-workspace.png")))return fail("workspace evidence");
        const auto file=path("opening-title.rbsb3d");
        if(!saveNativeTo(file,false)||!openNative(file,false)||state()!=chosen||animationPanel->previewing())return fail("portable crawl preset");
        // Use a short cycle to exercise actual encoders without producing a
        // giant CI artifact. Preview speed intentionally differs from FPS.
        duration->setValue(1);fps->setValue(6);settle();checkpointHistory();
        const auto clip=animationPanel->settings();const auto clipState=state();
        timeline->setValue(3);settle();const auto previewSample=view->motionSample;
        AnimationExportDialog optionsDialog(this,clip);optionsDialog.show();settle();
        if(!optionsDialog.grab().save(path("animation-export-dialog.png")))return fail("export dialog evidence");
        optionsDialog.close();settle();
        const auto ffprobe=QStandardPaths::findExecutable("ffprobe");if(ffprobe.isEmpty())return fail("FFprobe missing");
        auto checkVideo=[&](const QString &output){
            QProcess probe;probe.start(ffprobe,{"-v","error","-count_frames","-select_streams","v:0","-show_entries","stream=width,height,nb_read_frames","-of","json",output});
            if(!probe.waitForStarted(5000)||!probe.waitForFinished(30000)||probe.exitCode()!=0)return false;
            const auto streams=QJsonDocument::fromJson(probe.readAllStandardOutput()).object().value("streams").toArray();
            if(streams.size()!=1)return false;
            const auto stream=streams[0].toObject();
            return stream.value("width").toInt()==320&&stream.value("height").toInt()==180&&
                stream.value("nb_read_frames").toString().toInt()==animationExportFrames(clip);
        };
        QString error;AnimationExportOptions o;o.raster.size={320,180};o.raster.meshQuality=0;
        for(auto f:{AnimationFormat::MP4,AnimationFormat::WebM,AnimationFormat::GIF}){
            o.format=f;const auto output=path("title-crawl."+animationExtension(f));
            const auto counters=view->renderCounters();
            if(!renderAnimationTo(output,clip,o,{},error)||!checkVideo(output))return fail("encoded "+animationExtension(f)+": "+error);
            const auto after=view->renderCounters();
            if(after.animationUploads!=counters.animationUploads+1||after.animationFrames-counters.animationFrames!=quint64(animationExportFrames(clip)))
                return fail("video export did not reuse one clip mesh");
        }
        o.format=AnimationFormat::PNGSequence;o.raster.transparent=true;
        const auto frames=path("png-frames");
        const auto pngStart=view->renderCounters();
        if(!renderAnimationTo(frames,clip,o,{},error)||QDir(frames).entryList({"*.png"},QDir::Files).size()!=animationExportFrames(clip))
            return fail("PNG frame sequence: "+error);
        const auto pngEnd=view->renderCounters();
        if(pngEnd.animationUploads!=pngStart.animationUploads+1||pngEnd.animationFrames-pngStart.animationFrames!=quint64(animationExportFrames(clip)))
            return fail("PNG sequence did not reuse one clip mesh");
        const QImage middle(QDir(frames).filePath("frame-000004.png"));
        if(middle.size()!=o.raster.size||!middle.hasAlphaChannel()||qAlpha(middle.pixel(0,0))!=0||measure(middle).x()<40)
            return fail("transparent rendered PNG sequence");
        const auto cancelled=path("cancelled-frames");
        if(renderAnimationTo(cancelled,clip,o,[](int n,int,const QString &){return n<1;},error)||QFileInfo::exists(cancelled)||error!="Export cancelled.")
            return fail("cancelled PNG sequence leaves no target");
        o.format=AnimationFormat::MP4;o.raster.transparent=false;
        const auto previous=path("preserved.mp4");QFile sentinel(previous);
        if(!sentinel.open(QIODevice::WriteOnly)||sentinel.write("previous")!=8)return fail("sentinel");sentinel.close();
        if(renderAnimationTo(previous,clip,o,[](int n,int,const QString &){return n<1;},error)||error!="Export cancelled."||
           !sentinel.open(QIODevice::ReadOnly)||sentinel.readAll()!="previous")return fail("cancelled video preserves existing output");
        sentinel.close();QFile::remove(previous);
        if(state()!=clipState||animationPanel->frame()!=3||view->motionSample.angles!=previewSample.angles||
           view->motionSample.x!=previewSample.x||view->motionSample.y!=previewSample.y||view->motionSample.scale!=previewSample.scale)
            return fail("export mutated document or preview");
        qInfo()<<"Animation export workspace QA passed: native templates, real receding title crawl, first/last, undo/redo, portable projects, MP4/WebM/GIF frame counts, transparent PNG sequence, cancellation and preview preservation.";
        return true;
    }
    // One toolbar dropdown holds the animation actions. It is opened and used
    // with mouse events, and every choice must do what the menu bar entry does.
    bool checkAnimationMenu(const QString &folder,QString &why){
        auto fail=[&](const QString &text){why="Animation dropdown: "+text;return false;};
        auto settle=[]{for(int i=0;i<4;++i){QApplication::sendPostedEvents();QApplication::processEvents();}};
        auto *timeline=animationDock->toggleViewAction();
        auto *production=findChild<QAction*>("productionStudioAction"),*exportMotion=findChild<QAction*>("exportAnimationAction");
        auto *entry=findChild<QAction*>("animationToolbarMenu");
        auto *button=entry?qobject_cast<QToolButton*>(commands->widgetForAction(entry)):nullptr;
        if(!button||!entry->menu()||!production||!exportMotion)return fail("missing");
        if(button->text()!="Animation ▾"||button->accessibleName()!="Animation menu"||button->popupMode()!=QToolButton::InstantPopup||button->icon().isNull()||button->toolTip().isEmpty()||!button->isVisible()||
            !rect().contains(QRect(button->mapTo(this,QPoint()),button->size()))||button->width()<button->sizeHint().width())return fail("button incomplete or clipped");
        for(auto *bar:findChildren<QToolBar*>())for(auto *action:bar->actions())
            if(action==timeline||action==production||action==exportMotion)return fail("separate button left: "+action->text());
        // A present icon is not enough: it must stand out from the menu.
        auto clear=[&](const QIcon &icon){
            const auto image=icon.pixmap(QSize(16,16),devicePixelRatioF()).toImage().convertToFormat(QImage::Format_ARGB32);
            const int ground=qGray(palette().color(QPalette::Base).rgb());int visible=0;
            for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x)if(const QRgb p=image.pixel(x,y);qAlpha(p)>128&&std::abs(qGray(p)-ground)>60)++visible;
            return visible*20>image.width()*image.height();
        };
        auto *menu=entry->menu();QStringList names;
        for(auto *action:menu->actions()){
            names<<(action->isSeparator()?QString("-"):action->text());
            if(!action->isSeparator()&&(!clear(action->icon())||action->toolTip().isEmpty()||action->toolTip()==action->text()))return fail("icon or tooltip of "+action->text());
        }
        if(names!=QStringList{"Animation Studio","Production Studio…","-","Export animation…"}||!menu->toolTipsVisible())return fail("entries: "+names.join(", "));
        QStringList bar,file;
        for(auto *top:menuBar()->actions())if(top->menu())for(auto *action:top->menu()->actions()){if(top->text()=="&Animation")bar<<action->text();if(top->text()=="&File")file<<action->text();}
        for(const char *name:{"Animation","Play preview","Pause preview","Stop preview","Production Studio…","Export animation…","Play / pause preview","Professional timeline…"})
            if(!bar.contains(name))return fail(QString("menu bar entry ")+name);
        if(!file.contains("Export animation…")||exportMotion->shortcut()!=QKeySequence("Ctrl+Shift+A"))return fail("export entry or shortcut");
        // Open the dropdown, then click one entry, or press Escape for -1.
        auto choose=[&](int index){
            bool opened=false,moved=false;const bool before=animationDock->isVisible();
            QTimer::singleShot(200,this,[&]{
                opened=QApplication::activePopupWidget()==menu;moved=animationDock->isVisible()!=before;
                if(!opened)return;
                if(index<0){
                    QPixmap shot=grab();{QPainter paint(&shot);paint.drawPixmap(mapFromGlobal(menu->pos()),menu->grab());}
                    opened=shot.save(QDir(folder).filePath("animation-menu.png"));
                    QKeyEvent key(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);QApplication::sendEvent(menu,&key);return;
                }
                const auto at=menu->actionGeometry(menu->actions()[index]).center();const QPointF global=menu->mapToGlobal(at);
                QMouseEvent near(QEvent::MouseMove,at-QPoint(4,0),global-QPointF(4,0),Qt::NoButton,Qt::NoButton,Qt::NoModifier),over(QEvent::MouseMove,at,global,Qt::NoButton,Qt::NoButton,Qt::NoModifier);
                QMouseEvent press(QEvent::MouseButtonPress,at,global,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier),release(QEvent::MouseButtonRelease,at,global,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
                for(auto *event:{&near,&over,&press,&release})QApplication::sendEvent(menu,event);
            });
            const auto at=button->rect().center();const QPointF global=button->mapToGlobal(at);
            QMouseEvent press(QEvent::MouseButtonPress,at,global,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier),release(QEvent::MouseButtonRelease,at,global,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
            QApplication::sendEvent(button,&press);QApplication::sendEvent(button,&release);
            QElapsedTimer wait;wait.start();while(wait.elapsed()<400)QApplication::processEvents(QEventLoop::AllEvents,10);
            settle();if(menu->isVisible()){menu->close();return false;}
            return opened&&!moved;
        };
        // Close the window an entry opens and return its title.
        auto windowFrom=[&](int index){
            QString title;QTimer close;int tries=0;
            connect(&close,&QTimer::timeout,this,[&]{
                if(auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())){title=dialog->windowTitle();close.stop();QMetaObject::invokeMethod(dialog,"reject",Qt::QueuedConnection);}
                else if(++tries>200)close.stop();
            });
            close.start(50);return choose(index)?title:QString("the dropdown did not open correctly");
        };
        animationDock->hide();settle();
        if(!choose(-1)||animationDock->isVisible())return fail("opening it changed the timeline");
        if(!choose(0)||!animationDock->isVisible()||!timeline->isChecked()||!menu->actions()[0]->isChecked())return fail("Animation Studio did not open");
        if(!choose(-1)||!animationDock->isVisible())return fail("opening it closed the timeline");
        if(!choose(0)||animationDock->isVisible()||timeline->isChecked()||menu->actions()[0]->isChecked())return fail("Animation Studio did not close");
        timeline->trigger();settle();if(!menu->actions()[0]->isChecked())return fail("state does not follow the menu bar");
        timeline->trigger();settle();if(menu->actions()[0]->isChecked()||animationDock->isVisible())return fail("state does not follow the menu bar");
        timeline->setEnabled(false);const bool followed=!menu->actions()[0]->isEnabled();timeline->setEnabled(true);
        if(!followed||!menu->actions()[0]->isEnabled())return fail("enabled state");
        if(const auto title=windowFrom(1);!title.startsWith("Production Studio")||animationDock->isVisible())return fail("Production Studio opened: "+title);
        if(const auto title=windowFrom(3);title!="Export animation")return fail("Export animation opened: "+title);
        // Exporting has always shown the timeline, where the motion is chosen.
        const bool shown=animationDock->isVisible();animationDock->hide();settle();
        return shown||fail("export did not show the timeline");
    }
    // Creator credit and Properties headings, checked on the real window.
    bool checkInterface(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Interface QA failed:"<<why;return false;};
        if(!QDir().mkpath(folder))return fail("output folder");
        const QString credit="Created By Shane BlackbuRn";
        auto *about=findChild<QAction*>("aboutAction");if(!about)return fail("About menu entry");
        QString shown;QPixmap picture;
        QTimer::singleShot(300,this,[&]{
            auto *box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());if(!box)return;
            shown=box->text()+"\n"+box->informativeText();picture=box->grab();box->accept();
        });
        about->trigger();
        if(!shown.contains(credit)||!shown.contains(QString("Version ")+AppVersion))return fail("About window: "+shown);
        const QString name="RBSB 3D Text Maker";
        if(!shown.contains(name)||about->text()!="About "+name||!windowTitle().startsWith(name+" • "))return fail("application name: "+windowTitle());
        if(!picture.save(QDir(folder).filePath("about.png")))return fail("About capture");
        HelpCenter help;help.openTopic("about");help.show();QApplication::processEvents();
        auto *footer=help.findChild<QLabel*>("creatorCredit");
        const auto article=help.findChild<QTextBrowser*>()->toPlainText();
        if(!footer||footer->text()!=credit||!article.contains(credit)||!article.contains(AppVersion)||!article.contains(name)||!help.windowTitle().startsWith(name))return fail("Help Centre credit, name or version");
        if(!help.grab().save(QDir(folder).filePath("help-about.png")))return fail("Help capture");
        help.close();
        // Every heading must paint as tall as the same text drawn freely, and
        // its icon must be centred. A clipped 'g' or raised icon fails here.
        const auto toolboxes=toolbox->findChildren<QAbstractButton*>(QString(),Qt::FindDirectChildrenOnly);
        if(toolboxes.size()!=toolbox->count())return fail("heading count");
        for(int selected:{2,9}){
            selectInspector(selected);QApplication::processEvents();
            for(auto *tab:toolboxes){
                const auto shot=tab->grab().toImage().convertToFormat(QImage::Format_RGB32);const double dpr=shot.devicePixelRatio();
                const QRgb back=shot.pixel(shot.width()-3,shot.height()/2);
                auto rows=[&](const QImage &image,QRgb ground,int from,int to){
                    int top=-1,bottom=-1;
                    for(int y=0;y<image.height();++y)for(int x=from;x<std::min(to,image.width());++x){
                        const QRgb p=image.pixel(x,y);
                        if(std::abs(qRed(p)-qRed(ground))+std::abs(qGreen(p)-qGreen(ground))+std::abs(qBlue(p)-qBlue(ground))>90){if(top<0)top=y;bottom=y;break;}
                    }
                    return QPair<int,int>(top,bottom);
                };
                const int split=qRound(30*dpr);
                const auto ink=rows(shot,back,split,shot.width()-4),icon=rows(shot,back,qRound(6*dpr),split-qRound(2*dpr));
                QImage free(qRound(400*dpr),qRound(60*dpr),QImage::Format_RGB32);free.setDevicePixelRatio(dpr);free.fill(back);
                auto font=tab->font();font.setBold(tab->text()==toolbox->itemText(selected));
                {QPainter paint(&free);paint.setFont(font);paint.setPen(palette().color(QPalette::ButtonText));paint.drawText(QRectF(10,10,380,40),Qt::AlignLeft|Qt::AlignVCenter,tab->text());}
                const auto whole=rows(free,back,0,free.width());
                if(ink.first<0||icon.first<0)return fail("nothing painted in heading "+tab->text());
                if((ink.second-ink.first)<(whole.second-whole.first)-1)
                    return fail(QString("heading '%1' is clipped: %2 of %3 pixel rows").arg(tab->text()).arg(ink.second-ink.first+1).arg(whole.second-whole.first+1));
                if(std::abs((icon.first+icon.second)/2.-(shot.height()-1)/2.)>2*dpr)
                    return fail(QString("icon of '%1' is off centre: rows %2-%3 of %4").arg(tab->text()).arg(icon.first).arg(icon.second).arg(shot.height()));
            }
        }
        if(QString why;!checkAnimationMenu(folder,why))return fail(why);
        // This check keeps the window alive inside an event handler, as an
        // export does. A file from a second launch must not open meanwhile.
        {
            const auto before=nativeProjectState(captureProject());const auto title=windowTitle();
            const auto file=QDir(folder).filePath("second-launch.rbsb3d");auto other=captureProject();setProductionText(other,"SECOND LAUNCH");
            QString error;if(!writeNativeProject(file,other,error))return fail("second launch fixture: "+error);
            const bool accepted=launchesReady;launchesReady=true;bool plain=false,opened=false;
            receiveLaunch({{},{},{},[&]{plain=true;},[]{return true;}});
            receiveLaunch({file,{},{},[&]{opened=true;},[]{return true;}});
            QElapsedTimer t;t.start();while(t.elapsed()<600)QApplication::processEvents(QEventLoop::AllEvents,10);
            launches.clear();launchTimer->stop();launchesReady=accepted;QFile::remove(file);
            if(!plain||opened||windowTitle()!=title||nativeProjectState(captureProject())!=before)return fail("second launch during a long task");
        }
        if(!grab().save(QDir(folder).filePath("interface.png"))||!dock->grab().save(QDir(folder).filePath("properties.png")))return fail("capture");
        qInfo()<<"Interface QA passed: creator credit, version,"<<toolboxes.size()<<"complete headings and centred icons at scale"<<devicePixelRatioF();return true;
    }
    bool checkLetteringWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Lettering transformations QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        auto state=[&]{return nativeProjectState(captureProject());};
        if(!view->ready||!QDir().mkpath(folder))return fail("workspace");
        resize(1700,960);auto p=captureProject();p.text="RBSB\nRespect Between Solid Brothers";
        p.font=QFont("DejaVu Sans",12,QFont::Bold);p.geometry=MeshOptions{};
        p.geometry.quality=MeshQuality::Preview;p.geometry.depth=.1f;p.geometry.profile=2;p.geometry.bevelWidth=.008f;
        p.geometry.runs={{0,4,p.font.family(),100,true,false},{5,int(p.text.size())-5,p.font.family(),19,true,false}};
        p.geometry.design.mode=DesignMode::Board;p.geometry.design.useCustomShape=true;
        p.geometry.design.svgSize={180,170,false,false,0,0,13};
        QString error;bool found=false;
        for(int i=0;i<svgArtworkLibrary().size();++i)if(svgArtworkLibrary()[i].name=="Arrowhead Sign"){
            found=loadSvgArtwork(i,p.geometry.design.customShape,error);break;
        }
        if(!found)return fail(error);
        p.angles=p.fitAngles={0,-10,0};p.zoom=.95f;p.pan={};p.animation=AnimationSettings{};
        applyNativeState(p);selectInspector(9);settle();resetHistory();
        if(letterRotation->value()!=0||letterWidth->value()!=100||letterHeight->value()!=100||!letterMatchSvg->isEnabled())return fail("default controls");
        RasterOptions opt;opt.size={1440,810};opt.transparent=true;opt.meshQuality=int(MeshQuality::High);
        const auto before=state();auto baseline=view->renderExport(opt).image;
        if(baseline.isNull()||!baseline.save(path("lettering-before.png")))return fail("baseline");
        letterMatchSvg->click();settle();checkpointHistory();
        if(letterRotation->value()!=13||view->geometry.lettering.rotation!=13||!(view->geometry.design.svgSize==p.geometry.design.svgSize))return fail("match SVG");
        const auto matched=state();auto aligned=view->renderExport(opt).image;
        if(aligned.isNull()||aligned==baseline||!aligned.save(path("lettering-matched.png")))return fail("matched rendering");
        stepHistory(-1);settle();if(state()!=before||letterRotation->value()!=0)return fail("undo matching");
        stepHistory(1);settle();if(state()!=matched||letterRotation->value()!=13)return fail("redo matching");
        svgRotation->setValue(18);settle();checkpointHistory();
        if(letterRotation->value()!=13)return fail("SVG rotation must remain independent");
        svgRotation->setValue(13);settle();checkpointHistory();
        letterWidth->setValue(80);letterHeight->setValue(90);letterX->setValue(-5);letterY->setValue(4);
        settle();checkpointHistory();
        if(!(view->geometry.lettering==LetteringTransform{80,90,-5,4,13,false})||!(view->geometry.design.svgSize==p.geometry.design.svgSize))
            return fail("independent axis and position controls");
        letterLock->setChecked(true);settle();checkpointHistory();
        if(letterHeight->value()!=80)return fail("lock original proportions");
        letterHeight->setValue(85);settle();checkpointHistory();
        if(letterWidth->value()!=85)return fail("linked resize");
        letterLock->setChecked(false);letterWidth->setValue(80);letterHeight->setValue(90);settle();checkpointHistory();
        // The actual mouse hit test must follow the rotated caret, not just
        // show an overlay at the pre-transform position.
        cursorAction->setChecked(true);settle();const int begin=p.text.indexOf("Between"),end=begin+7;
        const auto from=view->cursorScreenPosition(begin),to=view->cursorScreenPosition(end);
        if(!QRectF(view->rect()).contains(from)||!QRectF(view->rect()).contains(to)||QLineF(from,to).length()<10)return fail("rotated cursor position");
        auto mouse=[&](QEvent::Type type,QPointF pos,Qt::MouseButton button,Qt::MouseButtons buttons){
            QMouseEvent e(type,pos,QPointF(view->mapToGlobal(pos.toPoint())),button,buttons,Qt::NoModifier);QApplication::sendEvent(view,&e);
        };
        mouse(QEvent::MouseButtonPress,from,Qt::LeftButton,Qt::LeftButton);mouse(QEvent::MouseMove,to,Qt::NoButton,Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease,to,Qt::LeftButton,Qt::NoButton);settle();
        if(edit->textCursor().selectedText()!="Between")return fail("rotated cursor selection");
        if(!grab().save(path("lettering-selected-workspace.png")))return fail("workspace capture");
        cursorAction->setChecked(false);settle();const auto transformed=state();
        const auto file=path("lettering-transformed.rbsb3d");
        if(!saveNativeTo(file,false)||!openNative(file,false)||state()!=transformed||letterRotation->value()!=13||letterWidth->value()!=80)
            return fail("saved transform round trip");
        opt.size={3840,2160};opt.meshQuality=int(MeshQuality::Ultra);auto ultra=view->renderExport(opt);
        if(ultra.image.isNull()||ultra.quality!=MeshQuality::Ultra||!ultra.image.save(path("lettering-4k.png")))return fail("Ultra image export: "+ultra.error);
        auto geometry=view->geometry;geometry.quality=MeshQuality::High;ModelExportOptions modelOpt;modelOpt.format=ModelFormat::OBJ;
        ExportModel model;const auto mesh=makeTextMesh(view->text,view->font,geometry);
        if(!prepareExportModel(mesh,geometry,view->look(),modelOpt,model,error)||!writeExportModel(model,modelOpt,path("lettering.obj"),error))
            return fail("transformed model export: "+error);
        auto frozen=captureProject();frozen.animation.mode=MotionMode::RotateZ;frozen.animation.durationMs=250;frozen.animation.fps=8;
        if(!view->beginAnimationRender(frozen))return fail("animation render session");
        AnimationExportOptions clip;clip.format=AnimationFormat::PNGSequence;clip.raster=opt;clip.raster.size={480,270};clip.raster.meshQuality=int(MeshQuality::Preview);
        const bool written=writeAnimation(path("lettering-frames"),frozen.animation,clip,[&](int frame,QString &why){
            const auto sample=animationSample(frozen.animation,frame);const auto r=view->renderExport(clip.raster,nullptr,0,&sample);why=r.error;return r.image;
        },{},error);
        view->endAnimationRender();
        if(!written||state()!=transformed)return fail("animation export: "+error);
        letterReset->click();settle();checkpointHistory();
        if(!(view->geometry.lettering==LetteringTransform{})||letterRotation->value()!=0||letterWidth->value()!=100||
           !(view->geometry.design.svgSize==p.geometry.design.svgSize))return fail("reset only lettering");
        stepHistory(-1);settle();if(state()!=transformed)return fail("undo reset");
        setDesignMode(DesignMode::Text,true);settle();
        if(letterMatchSvg->isEnabled()||letterRotation->value()!=13)return fail("text-only controls retain transform");
        startNewProject();settle();if(!(view->geometry.lettering==LetteringTransform{}))return fail("new project reset");
        qInfo()<<"Lettering transformations workspace passed: match/copy rotation, independent dimensions, positions, lock, undo/redo, cursor selection, saved project, Ultra 4K raster, OBJ model and PNG sequence.";
        return true;
    }
    bool checkSvgSizingWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"SVG sizing workspace QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        auto state=[&]{return nativeProjectState(captureProject());};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output");
        resize(1700,960);auto p=captureProject();p.text="RBSB\nRespect Between Solid Brothers";
        p.font=QFont("DejaVu Sans",12,QFont::Bold);p.geometry.runs.clear();
        p.geometry.runs={{0,4,p.font.family(),100,true,false},{5,int(p.text.size())-5,p.font.family(),19,true,false}};
        p.geometry.tracking=103;p.geometry.lineSpacing=84;p.geometry.quality=MeshQuality::Preview;
        p.geometry.depth=.16f;p.geometry.bevelWidth=.015f;p.geometry.profile=2;
        p.geometry.design=DesignSettings{};p.angles={0,-10,0};p.fitAngles=p.angles;p.zoom=.95f;
        applyNativeState(p);selectInspector(9);settle();resetHistory();
        if(svgSizeControls->isVisible())return fail("unavailable controls visible");
        SvgShape arrow;QString error;const auto &catalog=svgArtworkLibrary();int index=-1;
        for(int i=0;i<catalog.size();++i)if(catalog[i].name=="Arrowhead Sign"){index=i;break;}
        if(index<0||!loadSvgArtwork(index,arrow,error)||!applySvgAsset(arrow))return fail("arrow artwork: "+error);
        settle();checkpointHistory();
        if(!svgSizeControls->isVisible()||svgWidth->value()!=100||svgHeight->value()!=100||svgLock->isChecked())
            return fail("default size controls");
        RasterOptions opt;opt.size={1440,810};opt.transparent=true;opt.fit=true;opt.meshQuality=0;
        const auto render=[&](){auto r=view->renderExport(opt);if(!r.error.isEmpty())qWarning()<<r.error;return r.image;};
        const auto initial=state();const auto original=render();
        if(original.isNull()||!original.save(path("arrow-before.png")))return fail("original arrow");
        svgWidth->setValue(160);settle();checkpointHistory();
        const auto wide=state();const auto wider=render();
        if(wide==initial||svgHeight->value()!=100||wider.isNull()||wider==original)return fail("independent width");
        svgHeight->setValue(150);settle();checkpointHistory();
        const auto fitted=state();const auto fitImage=render();
        if(fitted==wide||svgWidth->value()!=160||fitImage.isNull()||fitImage==wider||
           view->text!=p.text||view->geometry.depth!=p.geometry.depth||view->geometry.bevelWidth!=p.geometry.bevelWidth)
            return fail("independent height or altered lettering");
        if(!fitImage.save(path("arrow-fitted.png"))||!grab().save(path("svg-sizing-workspace.png")))return fail("fitted preview");
        undoAction->trigger();settle();
        if(state()!=wide||svgWidth->value()!=160||svgHeight->value()!=100)return fail("undo height");
        redoAction->trigger();settle();
        if(state()!=fitted||svgHeight->value()!=150)return fail("redo height");
        svgLock->setChecked(true);settle();checkpointHistory();
        if(svgHeight->value()!=160)return fail("lock restores source proportions");
        svgHeight->setValue(130);settle();checkpointHistory();
        if(svgWidth->value()!=130||svgHeight->value()!=130)return fail("locked resize");
        svgSizeReset->click();settle();checkpointHistory();
        if(svgWidth->value()!=100||svgHeight->value()!=100||!svgLock->isChecked())return fail("reset");
        svgLock->setChecked(false);svgWidth->setValue(160);svgHeight->setValue(150);settle();checkpointHistory();
        if(state()!=fitted)return fail("return to exact fitted state");
        for(const auto mode:{DesignMode::Button,DesignMode::Board,DesignMode::Cutout,DesignMode::Border}){
            setDesignMode(mode,true);settle();
            if(!svgSizeControls->isVisible()||svgWidth->value()!=160||svgHeight->value()!=150||render().isNull())
                return fail("mode sizing "+QString::number(int(mode)));
        }
        setDesignMode(DesignMode::Board,true);settle();
        const auto beforeSwitch=captureProject();
        const auto beforeSwitchMesh=makeTextMesh(view->text,view->font,view->geometry).vertices;
        const auto beforeSwitchImage=render();
        if(beforeSwitchImage.isNull()||beforeSwitchMesh.empty())return fail("board restored");
        designShapeBox->setCurrentIndex(int(DesignShape::Octagon));settle();
        if(svgSizeControls->isVisible()||view->geometry.design.svgSize.width!=160)return fail("built-in shape isolation");
        designShapeBox->setCurrentIndex(int(DesignShape::Count));settle();
        // The inactive parametric shape ID legitimately changes. Verify
        // the complete remaining project state and exact geometry separately
        // from shaded pixels (GPU/AO caches are refreshed by mode switching).
        auto restored=captureProject();
        restored.geometry.design.shape=beforeSwitch.geometry.design.shape;
        if(!svgSizeControls->isVisible()||svgWidth->value()!=160||svgHeight->value()!=150||
           !view->geometry.design.useCustomShape||view->geometry.design.customShape.digest!=arrow.digest)
            return fail("SVG size or artwork retained when switching");
        if(nativeProjectState(restored)!=nativeProjectState(beforeSwitch))return fail("non-shape project state changed when switching");
        auto sameMesh=[&]{
            const auto current=makeTextMesh(view->text,view->font,view->geometry).vertices;
            return current.size()==beforeSwitchMesh.size()&&std::equal(current.begin(),current.end(),beforeSwitchMesh.begin(),
                [](const Vertex &a,const Vertex &b){return a.px==b.px&&a.py==b.py&&a.pz==b.pz&&a.nx==b.nx&&a.ny==b.ny&&a.nz==b.nz&&a.side==b.side;});
        };
        auto sameSilhouette=[&](const QImage &img){
            if(img.isNull()||img.size()!=beforeSwitchImage.size())return false;
            qint64 changed=0;
            for(int y=0;y<img.height();++y)for(int x=0;x<img.width();++x)
                changed+=std::abs(qAlpha(img.pixel(x,y))-qAlpha(beforeSwitchImage.pixel(x,y)))>32;
            return changed<=qint64(img.width())*img.height()/200;
        };
        if(!sameMesh())return fail("SVG geometry changed when switching");
        if(!sameSilhouette(render()))return fail("SVG rendered silhouette changed when switching");
        const auto finalSizedState=state();const auto file=path("arrow-fitted.rbsb3d");
        if(!saveNativeTo(file,false)||!openNative(file,false)||state()!=finalSizedState)return fail("portable sized SVG state");
        if(!sameMesh()||!sameSilhouette(render()))return fail("portable sized SVG geometry or silhouette");
        // New fixed-size controls preserve the current dimensions when
        // converting mode (rounded to whole percent) and ignore padding.
        svgSizeReference->setCurrentIndex(1);settle();checkpointHistory();
        const auto converted=view->geometry.design.svgSize;
        const auto base=svgRelativeDimensions(arrow,view->geometry.design.padding);
        if(!converted.fixedSize||designPadding->isEnabled()||
           converted.width!=qRound(1.6*base.width())||converted.height!=qRound(1.5*base.height()))
            return fail("fixed size conversion");
        svgWidth->setValue(230);svgHeight->setValue(105);settle();checkpointHistory();
        const auto fixedState=state();
        const auto fixedImage=render();
        if(fixedImage.isNull()||svgHeight->value()!=105||svgWidth->value()!=230)return fail("fixed dimensions");
        svgLock->setChecked(true);settle();checkpointHistory();
        svgWidth->setValue(460);settle();checkpointHistory();
        if(svgHeight->value()!=210)return fail("fixed size aspect link");
        svgHeight->setValue(105);settle();checkpointHistory();
        if(svgWidth->value()!=230)return fail("fixed size reverse aspect link");
        svgLock->setChecked(false);settle();checkpointHistory();
        if(state()!=fixedState)return fail("fixed size aspect restoration");
        svgPosX->setValue(-4);svgPosY->setValue(3);svgRotation->setValue(8);settle();checkpointHistory();
        const auto transformedState=state();
        const auto transformedImage=render();
        const auto transformedMesh=makeTextMesh(view->text,view->font,view->geometry).vertices;
        if(transformedState==fixedState||transformedImage.isNull()||transformedImage==fixedImage||
           view->geometry.design.svgSize.offsetX!=-4||view->geometry.design.svgSize.offsetY!=3||
           view->geometry.design.svgSize.rotation!=8||transformedMesh.empty())return fail("position and rotation controls");
        // Explicitly exercise high-quality image export with the new
        // transforms, in addition to Preview meshes in the viewport.
        opt.meshQuality=int(MeshQuality::Ultra);const auto high=render();opt.meshQuality=0;
        if(high.isNull()||!high.save(path("arrow-transformed.png")))return fail("transformed ultra export");
        resize(1700,1030);settle();
        if(!grab().save(path("svg-transform-workspace.png")))return fail("transform screenshot");
        undoAction->trigger();settle();
        if(state()!=fixedState||svgPosX->value()!=0||svgPosY->value()!=0||svgRotation->value()!=0)
            return fail("undo transforms");
        redoAction->trigger();settle();
        if(state()!=transformedState||svgRotation->value()!=8)return fail("redo transforms");
        const auto transformedFile=path("arrow-transformed.rbsb3d");
        if(!saveNativeTo(transformedFile,false)||!openNative(transformedFile,false)||state()!=transformedState||
           svgSizeReference->currentIndex()!=1||svgWidth->value()!=230||svgHeight->value()!=105||
           svgPosX->value()!=-4||svgPosY->value()!=3||svgRotation->value()!=8||designPadding->isEnabled()||render().isNull())
            return fail("portable fixed dimensions and transformations");
        svgTransformReset->click();settle();checkpointHistory();
        if(!(view->geometry.design.svgSize==SvgSizeSettings{})||!designPadding->isEnabled()||
           svgSizeReference->currentIndex()!=0)return fail("reset transformations");
        undoAction->trigger();settle();
        if(state()!=transformedState)return fail("undo reset transformations");
        const auto source=path("external.svg");QFile svg(source);
        const QByteArray fixture="<svg><rect width='220' height='100' rx='12'/></svg>";
        if(!svg.open(QIODevice::WriteOnly)||svg.write(fixture)!=fixture.size())return fail("external fixture");
        svg.close();if(!loadSvgFile(source)||!QFile::remove(source))return fail("external sizing import");
        settle();
        if(!(view->geometry.design.svgSize==SvgSizeSettings{})||svgWidth->value()!=100||svgHeight->value()!=100||svgLock->isChecked()||svgSizeReference->currentIndex()!=0||svgRotation->value()!=0)return fail("new asset starts at original dimensions");
        svgWidth->setValue(135);svgHeight->setValue(85);settle();checkpointHistory();
        if(render().isNull())return fail("external SVG independent sizing");
        const auto resizedExternal=state();svgRemove->click();settle();
        if(svgSizeControls->isVisible()||!(view->geometry.design.svgSize==SvgSizeSettings{}))return fail("remove resets size");
        undoAction->trigger();settle();
        if(state()!=resizedExternal||svgWidth->value()!=135||svgHeight->value()!=85)return fail("undo remove resized SVG");
        startNewProject();settle();
        if(!(view->geometry.design.svgSize==SvgSizeSettings{}))return fail("new project reset");
        qInfo()<<"SVG sizing workspace QA passed: exact RBSB subtitle, independent width and height, source proportions lock, reset, four modes, shape switching, portable render, library and external SVG, undo/redo.";
        qInfo()<<"SVG transformation workspace QA passed: fixed size conversion, independent dimensions, aspect link, SVG movement and rotation, Ultra export, portable project, reset and undo/redo.";
        return true;
    }
    bool checkSvgWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"SVG workspace QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("workspace");
        auto path=[&](const QString &n){return QDir(folder).filePath(n);};
        auto p=captureProject();p.text="RBSB";p.geometry.runs.clear();TextStyleRun run;
        run.start=0;run.length=p.text.size();run.family="DejaVu Sans";run.bold=true;p.geometry.runs.push_back(run);
        p.geometry.design=DesignSettings{};p.geometry.design.padding=65;p.geometry.design.thickness=18;
        p.geometry.design.bevel=12;p.geometry.design.colour=QColor("#b78c4a");p.geometry.design.finish=int(SurfaceFinish::SatinMetal);
        p.geometry.quality=MeshQuality::Preview;p.look.finish=SurfaceFinish::PolishedSilver;
        p.look.background=QColor("#101820");p.geometry.depth=.16f;p.geometry.bevelWidth=.015f;
        p.geometry.profile=2;p.angles={10,-14,3};p.fitAngles=p.angles;p.zoom=.75f;p.pan={};p.backdrop=BackgroundSettings{};p.lighting=defaultLighting();
        applyNativeState(p);selectInspector(9);settle();resetHistory();
        if(!svgImport->isEnabled()||svgRemove->isVisible()||!svgLibraryButton->isEnabled()||!svgLibraryRail->isEnabled())return fail("initial controls");
        const auto state=[&]{return nativeProjectState(captureProject());};
        const auto initial=state();const auto initialHistory=history.size();
        bool libraryOk=false;
        // Open directly from the left rail in Text mode; cancellation
        // and browsing must not alter geometry or the history stack.
        QTimer::singleShot(100,this,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;
            auto *tiles=dialog->findChild<QListWidget*>("svgLibraryTiles");
            auto *category=dialog->findChild<QComboBox*>("svgLibraryCategory");
            auto *search=dialog->findChild<QLineEdit*>("svgLibrarySearch");
            auto *apply=dialog->findChild<QPushButton*>("svgLibraryApply");
            auto visible=[&]{int n=0;for(int i=0;i<tiles->count();++i)n+=!tiles->item(i)->isHidden();return n;};
            if(tiles&&category&&search&&apply&&tiles->count()==svgArtworkLibrary().size()){
                bool icons=true;for(int i=0;i<tiles->count();++i)icons&=!tiles->item(i)->icon().isNull();
                const bool shot=dialog->grab().save(path("svg-artwork-library.png"));
                category->setCurrentText("Open frames");const bool frames=visible()==6;
                search->setText("no-such-artwork");const bool none=visible()==0&&!apply->isEnabled();
                search->clear();const bool recovered=visible()==6&&apply->isEnabled();
                libraryOk=icons&&shot&&frames&&none&&recovered;
            }
            dialog->reject();
        });
        svgLibraryRail->click();settle();
        if(!libraryOk||state()!=initial||history.size()!=initialHistory)return fail("gallery thumbnails, filtering or cancel");
        libraryOk=false;
        QTimer::singleShot(100,this,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;
            auto *tiles=dialog->findChild<QListWidget*>("svgLibraryTiles");
            auto *search=dialog->findChild<QLineEdit*>("svgLibrarySearch");
            auto *apply=dialog->findChild<QPushButton*>("svgLibraryApply");
            if(tiles&&search&&apply){
                search->setText("winged emblem");int visible=0;
                for(int i=0;i<tiles->count();++i)visible+=!tiles->item(i)->isHidden();
                libraryOk=visible==1&&tiles->currentItem()&&tiles->currentItem()->text()=="Winged Emblem"&&apply->isEnabled();
            }
            if(libraryOk)apply->click();else dialog->reject();
        });
        svgLibraryButton->click();settle();
        if(!libraryOk||!view->geometry.design.useCustomShape||view->geometry.design.customShape.name!="Winged Emblem"||
           view->geometry.design.mode!=DesignMode::Board||!svgImport->isEnabled())return fail("gallery apply or import retained");
        const auto libraryState=state();
        undoAction->trigger();settle();if(state()!=initial)return fail("undo library");
        redoAction->trigger();settle();if(state()!=libraryState)return fail("redo library");
        const auto libraryProject=path("library-emblem.rbsb3d");
        if(!saveNativeTo(libraryProject,false)||!openNative(libraryProject,false)||state()!=libraryState)return fail("portable library artwork");
        RasterOptions libOpt;libOpt.size={1920,1080};libOpt.fit=true;libOpt.transparent=true;libOpt.meshQuality=int(MeshQuality::Ultra);
        const auto libraryRender=view->renderExport(libOpt);
        if(!libraryRender.error.isEmpty()||libraryRender.image.size()!=libOpt.size||
           !libraryRender.image.save(path("svg-library-winged-emblem.png")))return fail("library artwork export");
        // Existing file import still replaces library artwork in one undo.
        const auto replacement=path("library-replacement.svg");
        QFile replacementFile(replacement);
        const QByteArray replacementSvg="<svg><rect width='160' height='80' rx='10'/></svg>";
        if(!replacementFile.open(QIODevice::WriteOnly)||replacementFile.write(replacementSvg)!=replacementSvg.size())return fail("replacement fixture");
        replacementFile.close();
        if(!loadSvgFile(replacement)||!QFile::remove(replacement)||view->geometry.design.customShape.source!=replacementSvg)return fail("external import after library");
        undoAction->trigger();settle();if(state()!=libraryState)return fail("undo external import to library artwork");
        applyNativeState(p);settle();resetHistory();if(state()!=initial)return fail("reset before external SVG regression");
        const auto input=path("import-test.svg");
        QFile f(input);const QByteArray svg=R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 300 140"><path fill-rule="evenodd" d="M30 8 Q55 0 76 0 H224 Q245 0 270 8 L300 38 V102 L270 132 Q245 140 224 140 H76 Q55 140 30 132 L0 102 V38 Z M10 70 A12 12 0 1 0 34 70 A12 12 0 1 0 10 70 Z M266 70 A12 12 0 1 0 290 70 A12 12 0 1 0 266 70 Z"/></svg>)SVG";
        if(!f.open(QIODevice::WriteOnly)||f.write(svg)!=svg.size())return fail("fixture");f.close();
        if(!loadSvgFile(input)||!QFile::remove(input))return fail("import: "+svgError);
        settle();const auto loaded=state();
        if(loaded==initial||view->geometry.design.mode!=DesignMode::Board||designShapeBox->currentIndex()!=int(DesignShape::Count)||!svgRemove->isVisible())return fail("import selection");
        undoAction->trigger();settle();if(state()!=initial)return fail("undo import");
        redoAction->trigger();settle();if(state()!=loaded)return fail("redo import");
        designShapeBox->setCurrentIndex(int(DesignShape::Octagon));settle();
        if(view->geometry.design.useCustomShape||!view->geometry.design.customShape.valid())return fail("retained inactive SVG");
        designShapeBox->setCurrentIndex(int(DesignShape::Count));settle();
        if(!view->geometry.design.useCustomShape)return fail("custom re-selection");
        const auto saved=state();const auto file=path("embedded-custom-shape.rbsb3d");
        if(!saveNativeTo(file,false)||!openNative(file,false)||state()!=saved||view->geometry.design.customShape.source!=svg)return fail("embedded SVG reopened without source");
        RasterOptions opt;opt.size={1120,630};opt.fit=true;opt.transparent=true;opt.meshQuality=int(MeshQuality::High);
        for(auto mode:{DesignMode::Button,DesignMode::Board,DesignMode::Cutout,DesignMode::Border}){
            setDesignMode(mode,true);settle();const auto r=view->renderExport(opt);
            if(!r.error.isEmpty()||r.image.isNull())return fail("export mode "+QString::number(int(mode))+": "+r.error);
            qint64 solid=0,empty=0;for(int y=0;y<r.image.height();y+=3)for(int x=0;x<r.image.width();x+=3){
                const int a=qAlpha(r.image.pixel(x,y));solid+=a>240;empty+=a==0;
            }
            if(solid<1000||empty<1000||!r.image.save(path(QString("mode-%1.png").arg(int(mode)))))return fail("transparent rendered silhouette");
        }
        setDesignMode(DesignMode::Board,true);settle();if(!grab().save(path("svg-workspace.png")))return fail("workspace screenshot");
        opt.size={7680,4320};opt.meshQuality=int(MeshQuality::Ultra);
        const auto high=view->renderExport(opt);
        if(!high.error.isEmpty()||high.image.size()!=opt.size||high.samples<4||high.tiles<2||
           !high.image.save(path("svg-8k.png")))return fail("native 8K shape export: "+high.error);
        const auto before=state();svgRemove->click();settle();
        if(view->geometry.design.customShape.valid()||view->geometry.design.useCustomShape)return fail("remove");
        undoAction->trigger();settle();if(state()!=before)return fail("undo remove");
        startNewProject();settle();if(view->geometry.design.customShape.valid()||view->geometry.design.useCustomShape)return fail("new project");
        qInfo()<<"SVG workspace QA passed: artwork library, categories/search/cancel/apply, external import, all four panel modes, portable projects, shape switching, undo/redo, native 8K and reset.";
        return true;
    }
    bool checkBackgroundWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Background QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!QDir().mkpath(folder)||!view->ready)return fail("workspace");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        auto p=captureProject();p.text="RBSB";p.geometry.runs.clear();TextStyleRun run;
        run.start=0;run.length=p.text.size();run.family="DejaVu Sans";run.bold=true;p.geometry.runs.push_back(run);
        p.geometry.design.mode=DesignMode::Text;p.geometry.quality=MeshQuality::High;
        p.look.finish=SurfaceFinish::PolishedSilver;p.look.background=QColor("#101820");p.geometry.depth=.18f;p.geometry.bevelWidth=.018f;
        p.angles={12,-18,3};p.fitAngles=p.angles;p.zoom=.65f;p.pan={};p.backdrop=BackgroundSettings{};p.lighting=defaultLighting();
        applyNativeState(p);selectInspector(13);settle();resetHistory();
        if(!bgMode->isVisible()||bgMode->currentIndex()!=0||bgAngle->isEnabled()||!quick[13]->isChecked())return fail("inspector/defaults");
        auto state=[&]{return nativeProjectState(captureProject());};
        RasterOptions opt;opt.size={961,541};opt.fit=false;opt.meshQuality=int(MeshQuality::High);
        auto render=[&](const QString &name=QString(),int tile=0){
            const auto r=view->renderExport(opt,nullptr,tile);
            if(!r.error.isEmpty()||r.image.isNull()){qCritical()<<r.error;return QImage();}
            if(!name.isEmpty()&&!r.image.save(path(name)))return QImage();
            return r.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        };
        auto delta=[](QRgb a,QRgb b){return std::max({std::abs(qRed(a)-qRed(b)),std::abs(qGreen(a)-qGreen(b)),std::abs(qBlue(a)-qBlue(b)),std::abs(qAlpha(a)-qAlpha(b))});};
        auto significant=[&](const QImage &a,const QImage &b){
            if(a.isNull()||a.size()!=b.size())return -1;
            int n=0;for(int y=0;y<a.height();++y)for(int x=0;x<a.width();++x)if(delta(a.pixel(x,y),b.pixel(x,y))>8)++n;return n;
        };
        const auto initial=state();opt.transparent=true;const auto transparentSolid=render();opt.transparent=false;
        if(transparentSolid.isNull())return fail("initial transparency");
        bgMode->setCurrentIndex(1);settle();checkpointHistory();const auto gradientState=state();
        if(gradientState==initial||!bgAngle->isEnabled())return fail("linear mode/history");
        undoAction->trigger();settle();if(state()!=initial||bgMode->currentIndex()!=0)return fail("undo");
        redoAction->trigger();settle();if(state()!=gradientState||bgMode->currentIndex()!=1)return fail("redo");
        view->background=QColor("#122239");view->backdrop.secondary=QColor("#a6c4de");bgAngle->setValue(0);settle();
        const auto linear=render("linear-gradient.png");
        if(linear.isNull()||qGray(linear.pixel(5,5))>=qGray(linear.pixel(950,5))-70||delta(linear.pixel(5,5),linear.pixel(5,530))>3)return fail("linear horizontal");
        bgAngle->setValue(90);settle();const auto vertical=render("vertical-gradient.png");
        if(vertical.isNull()||qGray(vertical.pixel(5,5))>=qGray(vertical.pixel(5,530))-70||delta(vertical.pixel(5,5),vertical.pixel(950,5))>3)return fail("linear angle");
        applyBackgroundPreset(1);settle();const auto radial=render("radial-studio.png");
        if(radial.isNull()||qGray(radial.pixel(480,100))<=qGray(radial.pixel(4,4))+20||!bgCX->isEnabled()||bgAngle->isEnabled())return fail("radial studio");
        bgCX->setValue(15);settle();const auto offset=render();
        if(significant(radial,offset)<10000)return fail("radial centre");
        // Source is deliberately diagnostic, never a shipped external asset.
        QImage diagnostic(256,256,QImage::Format_RGBA8888);
        for(int y=0;y<256;++y)for(int x=0;x<256;++x){
            QColor c=y<64?QColor("#e54848"):y<192?QColor("#37b66c"):QColor("#4079e8");
            if(x>=128)c.setAlpha(128);diagnostic.setPixelColor(x,y,c);
        }
        const auto input=path("diagnostic-background.png");
        if(!diagnostic.save(input)||!loadBackgroundFile(input)||!QFile::remove(input))return fail("portable image import");
        view->background=QColor("#101820");bgFit->setCurrentIndex(0);settle();
        const auto fit=render("image-fit.png");
        if(fit.isNull()||delta(fit.pixel(5,5),view->background.rgb())>3||qRed(fit.pixel(300,10))<180)return fail("fit letterbox");
        bgFit->setCurrentIndex(1);settle();const auto fill=render("image-fill.png");
        if(fill.isNull()||qGreen(fill.pixel(5,70))<130||qGreen(fill.pixel(5,70))<qRed(fill.pixel(5,70))+45)return fail("fill crop");
        bgFit->setCurrentIndex(2);settle();const auto stretch=render("image-stretch.png");
        if(stretch.isNull()||qRed(stretch.pixel(5,5))<180||qBlue(stretch.pixel(5,530))<180||qRed(stretch.pixel(950,5))>=qRed(stretch.pixel(5,5))-50)return fail("stretch/orientation/source alpha");
        bgOpacity->setValue(0);settle();const auto zero=render();
        if(zero.isNull()||delta(zero.pixel(5,5),view->background.rgb())>3)return fail("image opacity");
        bgOpacity->setValue(100);settle();
        const auto tiledA=render(QString(),173),tiledB=render(QString(),251);
        const int tileDiff=significant(tiledA,tiledB);
        if(tileDiff<0||tileDiff>opt.size.width()*opt.size.height()/200)return fail("image tile continuity");
        opt.transparent=true;const auto transparentImage=render("transparent-with-image-setting.png");opt.transparent=false;
        if(significant(transparentSolid,transparentImage)!=0)return fail("transparent exports must omit background");
        // Combine visual presets with every existing spatial effect; the
        // backdrop shader must sample the same canvas at shadow-free pixels.
        const auto savedImage=state();const auto file=path("embedded-background.rbsb3d");
        if(!saveNativeTo(file,false)||!openNative(file,false)||state()!=savedImage||bgMode->currentIndex()!=3||
           bgFit->currentIndex()!=2||significant(stretch,render())!=0)return fail("embedded image save/reopen after source removal");
        applyBackgroundPreset(1);bgCX->setValue(50);bgCY->setValue(45);
        view->lighting.shadows.enabled=true;view->lighting.shadows.backdrop=true;view->lighting.shadows.opacity=40;
        view->lighting.reflection={true,42,75,4,85};view->lighting.occlusion={true,65,10};view->update();settle();
        const auto composite=render("studio-effects.png");
        if(composite.isNull()||qAlpha(composite.pixel(5,5))!=255||qGray(composite.pixel(480,5))<=qGray(composite.pixel(5,5))+5)return fail("combined composition");
        if(!grab().save(path("background-workspace.png")))return fail("workspace evidence");
        // Native 8K gradient/image coordinates must be defined by the actual
        // output canvas, not the smaller widget or one GPU tile.
        view->lighting=defaultLighting();view->backdrop.mode=BackgroundMode::Image;view->backdrop.fit=BackgroundFit::Stretch;view->update();
        RasterOptions large=opt;large.size={7680,4320};
        const auto high=view->renderExport(large);
        if(!high.error.isEmpty()||high.image.size()!=large.size||high.samples<4||high.tiles<2||
           qRed(high.image.pixel(5,5))<180||qBlue(high.image.pixel(5,4310))<180||!high.image.save(path("8k-background.png")))return fail("native 8K background");
        startNewProject();settle();if(!(view->backdrop==BackgroundSettings{})||bgMode->currentIndex()!=0)return fail("new defaults");
        qInfo()<<"Background QA passed: colour/angle, radial centre, studio presets, fit/fill/stretch, opacity, source alpha, transparent bypass, undo/redo, embedded image, spatial effects and native 8K. Tile differences"<<tileDiff;
        return true;
    }
    bool checkOcclusionWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Ambient occlusion QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or evidence folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        resize(1600,900);applyPreset(0,2);
        auto p=captureProject();p.text="RBSB\nRespect Between Solid Brothers";
        p.font=QFont("DejaVu Sans",12,QFont::Bold);
        p.geometry.runs={{0,4,"DejaVu Sans",100,true,false,{}},{5,int(p.text.size())-5,"DejaVu Serif",23,true,false,{}}};
        p.geometry.design.mode=DesignMode::Board;p.geometry.design.shape=DesignShape::RoundedRectangle;
        p.geometry.design.padding=25;p.geometry.design.thickness=12;p.geometry.design.finish=int(SurfaceFinish::Matte);
        p.geometry.design.colour=QColor("#e4cfac");p.geometry.design.surfaceOverrides={};
        p.geometry.profile=2;p.geometry.bevelWidth=.012f;p.geometry.depth=.085f;p.geometry.quality=MeshQuality::High;
        p.look.front=QColor("#42617f");p.look.sides=QColor("#42617f");p.look.bevel=QColor("#7597b4");p.look.back=p.look.front;
        p.look.finish=SurfaceFinish::Matte;p.look.background=QColor("#111923");p.look.textures=TextureSet{};
        p.angles={8,-15,2};p.fitAngles=p.angles;p.zoom=1;p.pan={};
        p.lighting=defaultLighting();p.lighting.ambient=.36f;
        applyNativeState(p);selectInspector(12);settle();resetHistory();
        if(!occlusionEnabled->isVisible()||occlusionEnabled->isChecked()||occlusionStrength->isEnabled()||
           !quick[12]->isChecked()||toolbox->currentIndex()!=12)return fail("inspector access or defaults");
        auto state=[&]{return nativeProjectState(captureProject());};
        RasterOptions opt;opt.size={960,540};opt.transparent=true;opt.meshQuality=int(MeshQuality::Ultra);
        auto render=[&](const QString &name=QString(),int tile=0){
            const auto r=view->renderExport(opt,nullptr,tile);
            if(!r.error.isEmpty()||r.image.isNull()){qCritical()<<r.error;return QImage();}
            if(!name.isEmpty()&&!r.image.save(path(name)))return QImage();
            return r.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        };
        const auto initial=state();const auto plain=render("board-without-ao.png");
        if(plain.isNull())return fail("default render");
        occlusionEnabled->setChecked(true);settle();checkpointHistory();const auto enabled=state();
        if(initial==enabled||!occlusionStrength->isEnabled())return fail("enable/history");
        undoAction->trigger();settle();if(state()!=initial||occlusionEnabled->isChecked())return fail("undo");
        redoAction->trigger();settle();if(state()!=enabled||!occlusionEnabled->isChecked())return fail("redo");
        occlusionStrength->setValue(100);occlusionRadius->setValue(36);settle();
        const auto ao=render("board-with-ao.png");
        if(ao.isNull())return fail("AO export");
        int shaded=0,boardShaded=0,boardUnchanged=0,brightened=0,alphaDifferences=0,clear=0,maxDelta=0;
        for(int y=0;y<ao.height();++y)for(int x=0;x<ao.width();++x){
            const auto a=plain.pixel(x,y),b=ao.pixel(x,y);const int delta=qGray(a)-qGray(b);
            if(std::abs(qAlpha(a)-qAlpha(b))>4)++alphaDifferences;
            if(qAlpha(a)==0&&qAlpha(b)==0)++clear;
            if(qAlpha(a)==255&&qAlpha(b)==255){
                if(delta>10)++shaded;
                if(delta<-5)++brightened;
                maxDelta=std::max(maxDelta,delta);
                if(qRed(a)>qBlue(a)+15&&qRed(a)>100){
                    if(delta>10)++boardShaded;
                    if(std::abs(delta)<=2)++boardUnchanged;
                }
            }
        }
        qInfo()<<"AO pixels: shaded"<<shaded<<"board contact"<<boardShaded<<"board unaffected"<<boardUnchanged<<"brightened"<<brightened<<"alpha differences"<<alphaDifferences<<"max delta"<<maxDelta;
        if(shaded<1000||boardShaded<500||boardUnchanged<1000||brightened>150||alphaDifferences>150||clear<1000||maxDelta<25)
            return fail("missing localized board contact shading, or changed alpha/brightness");
        occlusionStrength->setValue(0);settle();const auto zero=render();
        if(zero.isNull())return fail("zero-strength");
        auto significant=[](const QImage &a,const QImage &b){
            if(a.isNull()||a.size()!=b.size())return -1;
            int count=0;for(int y=0;y<a.height();++y)for(int x=0;x<a.width();++x){
                const auto l=a.pixel(x,y),r=b.pixel(x,y);
                if(std::max({std::abs(qRed(l)-qRed(r)),std::abs(qGreen(l)-qGreen(r)),std::abs(qBlue(l)-qBlue(r)),std::abs(qAlpha(l)-qAlpha(r))})>16)++count;
            }return count;
        };
        const int zeroDiff=significant(plain,zero);
        if(zeroDiff<0||zeroDiff>150)return fail("zero strength did not restore unoccluded render");
        occlusionStrength->setValue(100);occlusionRadius->setValue(5);settle();const auto tight=render("tight-radius.png");
        if(significant(tight,ao)<500)return fail("radius has no independent effect");
        occlusionRadius->setValue(36);settle();
        // Full artwork map is generated once per export, independent of tile partition.
        const auto tiledA=render(QString(),257),tiledB=render(QString(),509);
        const int tileDiff=significant(tiledA,tiledB);
        if(tileDiff<0||qint64(tileDiff)*250>qint64(opt.size.width())*opt.size.height())return fail("tiled occlusion");
        // Reflect the already shaded original, with identical depth/normal map.
        view->lighting.reflection={true,50,100,0,0};view->rx=0;view->ry=0;view->rz=0;view->fit();settle();
        const auto reflected=render("ao-and-reflection.png");
        if(reflected.isNull())return fail("reflection render");
        int mirroredOpaque=0,mirroredMatch=0;
        for(int y=0;y<reflected.height()/2;++y)for(int x=0;x<reflected.width();++x){
            const auto a=reflected.pixel(x,y),b=reflected.pixel(x,reflected.height()-1-y);
            if(qAlpha(a)>250){++mirroredOpaque;if(std::abs(qAlpha(b)-128)<=4&&std::abs(qRed(b)*2-qRed(a))<20&&
                std::abs(qGreen(b)*2-qGreen(a))<20&&std::abs(qBlue(b)*2-qBlue(a))<20)++mirroredMatch;}
        }
        if(mirroredOpaque<1000||mirroredMatch*100<mirroredOpaque*95)return fail("mirror did not use identical AO");
        view->lighting.shadows.enabled=true;view->lighting.shadows.opacity=32;view->lighting.shadows.softness=25;
        view->lighting.shadows.distance=12;view->update();settle();
        opt.transparent=false;const auto combined=render("ao-reflection-shadow.png");
        if(combined.isNull())return fail("AO + directional shadows + reflection");
        for(int y=0;y<combined.height();y+=4)for(int x=0;x<combined.width();x+=4)
            if(qAlpha(combined.pixel(x,y))!=255)return fail("opaque alpha changed with effects");
        const auto saved=state();const auto file=path("ambient-occlusion.rbsb3d");
        if(!saveNativeTo(file,false)||!openNative(file,false)||state()!=saved||!occlusionEnabled->isChecked()||
           occlusionStrength->value()!=100||occlusionRadius->value()!=36)return fail("native project round trip and inspector restoration");
        view->lighting.reflection=ReflectionSettings{};view->lighting.shadows=ShadowSettings{};
        view->rx=p.angles.x();view->ry=p.angles.y();view->rz=p.angles.z();view->fit();refreshLighting();selectInspector(12);settle();
        if(!grab().save(path("ao-workspace.png")))return fail("workspace evidence");
        // Validate that the actual full-size export still receives contact
        // shading, comparing warm opaque board pixels against the same
        // projection at 1/8 scale without occlusion.
        RasterOptions large=opt;large.size={7680,4320};large.transparent=true;large.meshQuality=int(MeshQuality::Ultra);
        const auto high=view->renderExport(large);
        if(!high.error.isEmpty()||high.image.size()!=large.size||high.samples<4||high.tiles<2)return fail("8K AO: "+high.error);
        qint64 highContact=0;
        for(int y=0;y<plain.height();++y)for(int x=0;x<plain.width();++x){
            const auto a=plain.pixel(x,y),b=high.image.pixel(x*8+4,y*8+4);
            if(qAlpha(a)==255&&qAlpha(b)==255&&qRed(a)>qBlue(a)+15&&qRed(a)>100&&qGray(a)-qGray(b)>15)++highContact;
        }
        if(highContact<500||!high.image.save(path("8k-ambient-occlusion.png")))return fail("native 8K contact shading evidence");
        occlusionEnabled->setChecked(false);settle();if(view->lighting.occlusion.enabled||occlusionStrength->isEnabled())return fail("disable");
        startNewProject();settle();if(!(view->lighting.occlusion==AmbientOcclusionSettings{}))return fail("new defaults");
        qInfo()<<"Ambient occlusion QA passed: localized board contact shading, alpha unchanged, strength/radius, mirror, shadow coexistence, undo/redo, tiled and 8K exports, native project round trip."<<"Board contact"<<boardShaded<<"unaffected board"<<boardUnchanged<<"tile differences"<<tileDiff<<"mirror match"<<mirroredMatch<<"/"<<mirroredOpaque<<"8K contact samples"<<highContact;
        return true;
    }
    bool checkReflectionWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Reflection QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or evidence folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        resize(1600,900);applyPreset(0,2);
        auto p=captureProject();p.text="RBSB\nRespect Between Solid Brothers";
        p.font=QFont("DejaVu Sans",12,QFont::Bold);
        p.geometry.runs={{0,4,"DejaVu Sans",100,true,false,{}},{5,int(p.text.size())-5,"DejaVu Serif",20,true,false,{}}};
        p.geometry.design.mode=DesignMode::Border;p.geometry.design.shape=DesignShape::RoundedRectangle;
        p.geometry.design.padding=18;p.geometry.design.borderWidth=9;p.geometry.design.finish=int(SurfaceFinish::Chrome);
        p.geometry.design.colour=QColor("#82c9de");
        p.geometry.profile=2;p.geometry.bevelWidth=.016f;
        p.look.finish=SurfaceFinish::PolishedSilver;p.look.background=QColor("#090e16");
        p.look.textures=TextureSet{};QString error;
        if(!makeTexturePreset(1,p.look.textures[0],error))return fail("texture fixture: "+error);
        p.look.textures[0].bump=0;p.look.textures[0].scale=110;
        p.angles={0,0,0};p.fitAngles=p.angles;p.zoom=1;p.pan={};
        p.lighting=defaultLighting();applyNativeState(p);selectInspector(11);settle();resetHistory();
        if(!reflectionEnabled->isVisible()||reflectionEnabled->isChecked()||reflectionOpacity->isEnabled()||
           !quick[11]->isChecked()||toolbox->currentIndex()!=11)return fail("inspector access or defaults");
        auto state=[&]{return nativeProjectState(captureProject());};
        RasterOptions opt;opt.size={960,540};opt.transparent=true;opt.meshQuality=int(MeshQuality::High);
        auto render=[&](const QString &name=QString(),int tile=0){
            const auto r=view->renderExport(opt,nullptr,tile);
            if(!r.error.isEmpty()||r.image.isNull()){qCritical()<<r.error;return QImage();}
            if(!name.isEmpty()&&!r.image.save(path(name)))return QImage();
            return r.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        };
        const auto initial=state();const auto plain=render();
        if(plain.isNull())return fail("default render");
        reflectionEnabled->setChecked(true);settle();checkpointHistory();const auto enabledState=state();
        if(initial==enabledState||!reflectionOpacity->isEnabled())return fail("enable history");
        undoAction->trigger();settle();
        if(state()!=initial||reflectionEnabled->isChecked())return fail("undo reflection enable");
        redoAction->trigger();settle();
        if(state()!=enabledState||!reflectionEnabled->isChecked())return fail("redo reflection enable");
        // At 100% length and zero gap, the original and reflection are exact
        // inversions about the centre line. Compare premultiplied RGB and
        // alpha independently; the reflected silhouette may not overblend.
        reflectionLength->setValue(100);reflectionGap->setValue(0);reflectionFade->setValue(0);
        reflectionOpacity->setValue(0);settle();
        const auto zero=render();
        reflectionOpacity->setValue(50);settle();
        const auto mirror=render("full-mirror-alpha.png");
        if(zero.isNull()||mirror.isNull())return fail("full mirror export");
        int opaque=0,reflected=0,matching=0,overdraw=0,mainChanges=0;
        const int centre=mirror.height()/2;
        for(int y=0;y<centre;++y)for(int x=0;x<mirror.width();++x){
            const auto a=zero.pixel(x,y),b=mirror.pixel(x,y),c=mirror.pixel(x,mirror.height()-1-y);
            if(std::max({std::abs(qRed(a)-qRed(b)),std::abs(qGreen(a)-qGreen(b)),std::abs(qBlue(a)-qBlue(b)),std::abs(qAlpha(a)-qAlpha(b))})>12)++mainChanges;
            if(qAlpha(c)>8)++reflected;
            if(qAlpha(c)>130)++overdraw;
            if(qAlpha(a)>250){
                ++opaque;
                if(std::abs(qAlpha(c)-128)<=4&&
                   std::abs(qRed(c)*2-qRed(a))<20&&std::abs(qGreen(c)*2-qGreen(a))<20&&std::abs(qBlue(c)*2-qBlue(a))<20)++matching;
            }
        }
        qInfo()<<"Full mirror pixels: opaque"<<opaque<<"reflected"<<reflected<<"matching"<<matching<<"overdraw"<<overdraw<<"main differences"<<mainChanges;
        if(opaque<1000||reflected<1000||matching*100<opaque*95||overdraw>5||mainChanges>100)
            return fail("mirror geometry/colour, alpha overdraw or original changed");
        // Strength, fade and length are independently controllable.
        reflectionFade->setValue(100);settle();const auto faded=render("faded-mirror-alpha.png");
        if(faded.isNull())return fail("faded render");
        qint64 fadeSum=0,fullSum=0;
        for(int y=centre;y<mirror.height();++y)for(int x=0;x<mirror.width();++x){
            fadeSum+=qAlpha(faded.pixel(x,y));fullSum+=qAlpha(mirror.pixel(x,y));
        }
        if(fadeSum>=fullSum*3/4||fadeSum<fullSum/10)return fail("distance fade");
        reflectionLength->setValue(48);reflectionGap->setValue(3);reflectionOpacity->setValue(58);
        view->rx=8;view->ry=-18;view->rz=1;view->fit();settle();
        const auto tiledA=render(QString(),257),tiledB=render(QString(),509);
        if(tiledA.isNull()||tiledB.isNull())return fail("tiled reflection");
        int differences=0;
        for(int y=0;y<tiledA.height();++y)for(int x=0;x<tiledA.width();++x){
            const auto a=tiledA.pixel(x,y),b=tiledB.pixel(x,y);
            if(std::max({std::abs(qRed(a)-qRed(b)),std::abs(qGreen(a)-qGreen(b)),std::abs(qBlue(a)-qBlue(b)),std::abs(qAlpha(a)-qAlpha(b))})>16)++differences;
        }
        if(qint64(differences)*250>qint64(opt.size.width())*opt.size.height())return fail("tile subdivision continuity");
        // Projected text cursor still follows the composed artwork, not its reflection.
        cursorAction->setChecked(true);settle();const int begin=p.text.indexOf("Between");
        const auto point=(view->cursorScreenPosition(begin+2)+view->cursorScreenPosition(begin+3))*.5;
        if(!QRectF(view->rect()).contains(point))return fail("cursor outside reflection composition");
        QMouseEvent dbl(QEvent::MouseButtonDblClick,point,QPointF(view->mapToGlobal(point.toPoint())),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(view,&dbl);
        QMouseEvent up(QEvent::MouseButtonRelease,point,QPointF(view->mapToGlobal(point.toPoint())),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(view,&up);settle();
        if(edit->textCursor().selectedText()!="Between")return fail("text selection with reflection");
        cursorAction->setChecked(false);settle();
        opt.transparent=false;const auto opaqueExport=render("reflection-artwork.png");
        if(opaqueExport.isNull())return fail("opaque background export");
        for(int y=0;y<opaqueExport.height();y+=3)for(int x=0;x<opaqueExport.width();x+=3)
            if(qAlpha(opaqueExport.pixel(x,y))!=255)return fail("opaque background alpha");
        // Check actual shadows + reflections together rather than treating
        // the reflected artwork as an additional shadow caster.
        view->lighting.shadows.enabled=true;view->lighting.shadows.opacity=45;view->lighting.shadows.softness=35;
        view->lighting.shadows.distance=15;view->update();settle();
        const auto combined=render("reflection-and-shadow.png");
        if(combined.isNull()||combined==opaqueExport)return fail("reflection and shadows coexist");
        const auto saved=state();const auto project=path("reflections.rbsb3d");
        if(!saveNativeTo(project,false)||!openNative(project,false)||state()!=saved||
           !reflectionEnabled->isChecked()||reflectionLength->value()!=48||reflectionGap->value()!=3||
           reflectionOpacity->value()!=58||reflectionFade->value()!=100)return fail("exact reflection project round trip");
        // Visual evidence of the real installed UI, reflection and alpha.
        selectInspector(11);settle();
        if(!grab().save(path("reflection-workspace.png")))return fail("workspace evidence");
        view->lighting.shadows.enabled=false;view->update();settle();
        RasterOptions large=opt;large.size={7680,4320};large.transparent=true;large.meshQuality=int(MeshQuality::Ultra);
        const auto high=view->renderExport(large);
        if(!high.error.isEmpty()||high.image.size()!=large.size||high.samples<4||high.tiles<2)return fail("8K reflection render: "+high.error);
        qint64 alpha8k=0;
        for(int y=large.size.height()*3/4;y<large.size.height();y+=8)for(int x=0;x<large.size.width();x+=8){
            const int a=qAlpha(high.image.pixel(x,y));if(a>0&&a<255)++alpha8k;
        }
        if(alpha8k<100||!high.image.save(path("8k-reflection-alpha.png")))return fail("8K reflection alpha evidence");
        reflectionEnabled->setChecked(false);settle();
        if(view->lighting.reflection.enabled||reflectionLength->isEnabled())return fail("disable reflection");
        startNewProject();settle();if(!(view->lighting.reflection==ReflectionSettings{}))return fail("new project defaults");
        qInfo()<<"Floor reflection QA passed: exact mirrored colours/alpha, no overdraw, strength, length/gap/fade, cursor, tile continuity, shadows, undo/redo, native round trip and smooth 8K."<<"Mirror match"<<matching<<"/"<<opaque<<"tile differences"<<differences<<"8K reflection alpha samples"<<alpha8k;
        return true;
    }
    bool checkLightingWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Lighting QA failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::processEvents();};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output folder");
        resize(1600,900);applyPreset(1,0);selectInspector(5);settle();
        if(!view->showLightHandles||!handles->isChecked()||lightSelector->count()!=3)
            return fail("lighting workspace access");
        const auto originalAngles=view->angles();const auto originalZoom=view->zoom;
        // Exercise all of the actual inspector controls, including enable and colour.
        const QColor colours[]={QColor("#fff1d5"),QColor("#90cfff"),QColor("#ffb968")};
        const int az[]={-37,48,138},el[]={42,-24,34},power[]={67,33,28};
        for(int i=0;i<3;++i){
            lightSelector->setCurrentIndex(i);lightEnabled->setChecked(true);
            setLightColour(colours[i]);lightPower->setValue(power[i]);lightAzimuth->setValue(az[i]);lightElevation->setValue(el[i]);
            const auto &l=view->lighting.lights[size_t(i)];
            if(!l.enabled||l.colour!=colours[i]||std::abs(l.intensity-power[i]/100.f)>1e-6f||l.azimuth!=az[i]||l.elevation!=el[i])
                return fail("independent light controls");
        }
        ambientPower->setValue(18);
        if(std::abs(view->lighting.ambient-.18f)>1e-6f)return fail("ambient control");
        const LightingRig rig=view->lighting;
        lightSelector->setCurrentIndex(0);settle();
        const auto p=view->lightHandlePosition(0),q=p+QPointF(40,28);
        QMouseEvent press(QEvent::MouseButtonPress,p,QPointF(view->mapToGlobal(p.toPoint())),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent move(QEvent::MouseMove,q,QPointF(view->mapToGlobal(q.toPoint())),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,q,QPointF(view->mapToGlobal(q.toPoint())),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(view,&press);QApplication::sendEvent(view,&move);QApplication::sendEvent(view,&release);settle();
        const auto moved=view->lighting.lights[0];
        if(moved.azimuth==rig.lights[0].azimuth||moved.elevation==rig.lights[0].elevation||
           view->angles()!=originalAngles||view->zoom!=originalZoom||lightAzimuth->value()!=qRound(moved.azimuth)||
           lightElevation->value()!=qRound(moved.elevation)||QLineF(view->lightHandlePosition(0),q).length()>2)
            return fail("drag handle, angle sync, or orbit isolation");
        // Shift retains the established front/rear toggle when a light handle
        // is hit; it is a precision modifier only for artwork gestures.
        const auto handle=view->lightHandlePosition(0);const auto movedRear=moved.direction().z()<0;
        const auto shifted=handle+QPointF(-12,12);
        QMouseEvent shiftPress(QEvent::MouseButtonPress,handle,QPointF(view->mapToGlobal(handle.toPoint())),Qt::LeftButton,Qt::LeftButton,Qt::ShiftModifier);
        QMouseEvent shiftMove(QEvent::MouseMove,shifted,QPointF(view->mapToGlobal(shifted.toPoint())),Qt::NoButton,Qt::LeftButton,Qt::ShiftModifier);
        QMouseEvent shiftRelease(QEvent::MouseButtonRelease,shifted,QPointF(view->mapToGlobal(shifted.toPoint())),Qt::LeftButton,Qt::NoButton,Qt::ShiftModifier);
        QApplication::sendEvent(view,&shiftPress);QApplication::sendEvent(view,&shiftMove);QApplication::sendEvent(view,&shiftRelease);settle();
        if((view->lighting.lights[0].direction().z()<0)==movedRear||view->angles()!=originalAngles||
           view->zoom!=originalZoom||!view->positionOffset().isNull())return fail("Shift light handle hemisphere");
        // Restore the lighting composition and verify that overlay is editor only.
        view->setLighting(rig);settle();
        RasterOptions opt;opt.size={480,270};opt.transparent=true;
        auto withHandles=view->renderExport(opt);
        settle();const auto marked=view->grab().toImage();
        if(!grab().save(QDir(folder).filePath("lighting-workspace.png")))return fail("workspace screenshot");
        handles->setChecked(false);settle();
        auto withoutHandles=view->renderExport(opt);
        settle();const auto clean=view->grab().toImage();
        // Independently rebuilt meshes and MSAA resolves may disagree by a
        // handful of edge samples on software GL. Compare premultiplied
        // RGBA with strict aggregate limits; a drawn handle would create
        // a large coherent pixel change outside the text silhouette.
        auto closePixels=[](const QImage &a,const QImage &b){
            if(a.isNull()||b.isNull()||a.size()!=b.size())return false;
            auto x=a.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            auto y=b.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            qint64 error=0,large=0,alphaChange=0;
            for(int row=0;row<x.height();++row){
                const auto *p=reinterpret_cast<const QRgb*>(x.constScanLine(row));
                const auto *q=reinterpret_cast<const QRgb*>(y.constScanLine(row));
                for(int col=0;col<x.width();++col){
                    int dr=std::abs(qRed(p[col])-qRed(q[col])),dg=std::abs(qGreen(p[col])-qGreen(q[col]));
                    int db=std::abs(qBlue(p[col])-qBlue(q[col])),da=std::abs(qAlpha(p[col])-qAlpha(q[col]));
                    error+=dr+dg+db+da;
                    if(std::max({dr,dg,db,da})>16)++large;
                    if(da>16)++alphaChange;
                }
            }
            const qint64 n=qint64(x.width())*x.height();
            qInfo()<<"Overlay export comparison: mean channel difference"<<double(error)/(4*n)
                   <<"; significant pixels"<<large<<"of"<<n<<"; alpha differences"<<alphaChange;
            return error*5<4*n && large*1000<n && alphaChange*2000<n;
        };
        if(!withHandles.error.isEmpty()||!withoutHandles.error.isEmpty()||
           !closePixels(withHandles.image,withoutHandles.image)){
            qWarning()<<"Export diagnostics:"<<withHandles.error<<withoutHandles.error
                       <<withHandles.image.size()<<withoutHandles.image.size()<<withHandles.samples<<withoutHandles.samples;
            withHandles.image.save(QDir(folder).filePath("handles-on-debug.png"));
            withoutHandles.image.save(QDir(folder).filePath("handles-off-debug.png"));
            return fail("export changed with editor handles");
        }
        if(marked.isNull()||clean.isNull()||marked==clean)return fail("editor handles not painted");
        // Every finish must respond to all three real lights. Render in
        // isolation to catch a disconnected light or shader branch.
        auto lightSum=[](const QImage &im){
            qint64 sum=0;for(int y=0;y<im.height();y+=2)for(int x=0;x<im.width();x+=2){
                const auto c=im.pixelColor(x,y);sum+=qint64(c.red()+c.green()+c.blue())*c.alpha()/255;
            }return sum;
        };
        const auto finish=view->finish;
        auto darkRig=rig;darkRig.ambient=0;for(auto &l:darkRig.lights)l.enabled=false;
        for(int f=0;f<surfaceFinishNames().size();++f){
            finishBox->setCurrentIndex(f);view->setLighting(darkRig);
            const auto dark=view->renderExport(opt);
            if(!dark.error.isEmpty()||dark.image.isNull()||lightSum(dark.image)!=0)return fail("disabled lights or ambient "+surfaceFinishNames()[f]);
            for(int i=0;i<3;++i){
                auto single=darkRig;single.lights[size_t(i)]={-35.f+35.f*i,25.f,.8f,colours[i],true};view->setLighting(single);
                const auto lit=view->renderExport(opt);
                if(!lit.error.isEmpty()||lit.image.isNull()||lightSum(lit.image)<15000||lit.image==dark.image)
                    return fail("light "+QString::number(i+1)+" on "+surfaceFinishNames()[f]);
                single.lights[size_t(i)].colour=QColor("#ff30b0");single.lights[size_t(i)].azimuth+=35;
                view->setLighting(single);const auto changed=view->renderExport(opt);
                if(changed.image.isNull()||changed.image==lit.image)return fail("colour or direction not rendered");
            }
        }
        finishBox->setCurrentIndex(int(finish));view->setLighting(rig);settle();
        RasterOptions large;large.size={1280,720};
        auto render=view->renderExport(large);
        if(!render.error.isEmpty()||!render.image.save(QDir(folder).filePath("lighting-render.png")))return fail("render screenshot");
        view->setLighting(defaultLighting());
        if(!sameLighting(view->lighting,defaultLighting()))return fail("reset default rig");
        qInfo()<<"Lighting passed: independent enable, intensity, colour, azimuth, elevation, ambient; actual handle drag; all 3 lights across 12 finishes; export overlay excluded.";
        return true;
    }
    bool checkBevelControls(const QString &screenshot){
        auto fail=[](const QString &reason){qCritical()<<"Bevel controls failed:"<<reason;return false;};
        resize(1280,800);selectInspector(2);QApplication::processEvents();
        if(!view->ready||bevel->minimum()!=0||bevel->maximum()!=MaxBevelWidth||bevelReadout->text()!="35.0")
            return fail("initial slider bounds or decimal readout");
        QObject observer;float applied=-1;int vertices=0;
        connect(view,&Viewport::geometryChanged,&observer,[&](float w,int n,int,int){applied=w;vertices=n;});
        auto render=[&](){
            view->rebuild();auto im=view->grabFramebuffer();QApplication::processEvents();
            return !im.isNull()&&vertices>0;
        };
        auto matchesApplied=[&](){
            return applied>=0&&effective->text()==QString("Applied width: %1").arg(applied*1000,0,'f',1);
        };
        bevel->setValue(150); // Programmatic overshoot must obey the same cap as mouse/keyboard.
        if(!render()||bevel->value()!=MaxBevelWidth||bevelReadout->text()!="36.0"||
           std::abs(view->geometry.bevelWidth-.036f)>1e-6f||applied>view->geometry.bevelWidth+1e-6f||!matchesApplied())
            return fail("maximum clamp or applied-width readout");
        if(!screenshot.isEmpty()&&!grab().save(screenshot))return fail("screenshot");
        const float headlineWidth=applied;
        // A tiny counter in mixed-size text must still be protected at the cap.
        edit->blockSignals(true);edit->clear();auto c=edit->textCursor();
        c.insertText("RBSB\n",charFormat(TextStyleRun{0,5,"DejaVu Sans",100,true,false}));
        c.insertText("O",charFormat(TextStyleRun{5,1,"DejaVu Sans",10,false,false}));
        edit->setTextCursor(c);edit->blockSignals(false);syncText();
        if(!render()||applied>=.036f-.0001f||!matchesApplied())return fail("thin-glyph protection or quiet readout");
        const float thinWidth=applied;
        bevel->setValue(0);
        if(!render()||applied!=0||bevelReadout->text()!="0.0"||!matchesApplied())return fail("zero width");
        bevel->setValue(MaxBevelWidth);profiles->setCurrentIndex(0);
        if(!render()||applied!=0||effective->text()!="No bevel applied.")return fail("no bevel profile");
        qInfo()<<"Bevel controls passed: 0.0–36.0, headline applied"<<headlineWidth*1000
               <<", tiny counter applied"<<thinWidth*1000<<", zero and no bevel.";
        return true;
    }
    bool checkTipWorkspace(const QString &high,const QString &ultra){
        // Match the reported cyan RBSB rounded bevel, with the lower S
        // terminal facing the camera, at a larger real viewport.
        resize(1920,1080);selectInspector(2);QApplication::processEvents();
        if(!view->ready)return false;
        view->color=view->flank=view->edgeColour=view->backColour=QColor("#37b9d1");
        view->background=QColor("#080a0d");syncColours();
        profiles->setCurrentIndex(2);bevel->setValue(MaxBevelWidth);
        view->rx=15;view->ry=25;view->rz=0;view->zoom=3.0f;refreshAngles();
        auto shot=[&](int q,const QString &file){
            quality->setCurrentIndex(q);view->rebuild();QApplication::processEvents();
            const auto im=view->grabFramebuffer();
            QApplication::sendPostedEvents();QApplication::processEvents();
            if(im.isNull()||view->geometry.quality!=MeshQuality(q))return false;
            int cyan=0;
            for(int y=0;y<im.height();y+=4)for(int x=0;x<im.width();x+=4){
                const auto p=im.pixelColor(x,y);
                if(p.blue()>50&&p.green()>p.red()+12&&p.blue()>p.red()+15)++cyan;
            }
            qInfo()<<"Cyan terminal close-up quality"<<q<<"visible samples"<<cyan;
            return cyan>100&&(file.isEmpty()||grab().save(file));
        };
        return shot(1,high)&&shot(2,ultra);
    }
    bool checkCameraWorkspace(const QString &frontPath,const QString &turnedPath,const QString &positionPath){
        auto fail=[](const QString &why){qCritical()<<"Camera workspace failed:"<<why;return false;};
        auto settle=[](){QApplication::sendPostedEvents();QApplication::processEvents();QApplication::sendPostedEvents();QApplication::processEvents();};
        resize(1920,1080);resizeDocks({dock},{300},Qt::Horizontal);selectInspector(4);settle();
        if(!view->ready)return fail("graphics unavailable");
        // A two-line original test design with a small serif tagline, as in
        // the reported wide composition. The fonts are the installed CI fonts.
        const QString title="RBSB",tagline="Respect Between Solid Brothers";
        edit->blockSignals(true);edit->clear();auto c=edit->textCursor();
        c.insertText(title+"\n",charFormat(TextStyleRun{0,5,"DejaVu Sans",100,true,false}));
        c.insertText(tagline,charFormat(TextStyleRun{5,int(tagline.size()),"DejaVu Serif",17,true,false}));
        edit->setTextCursor(c);edit->blockSignals(false);syncText();
        quality->setCurrentIndex(int(MeshQuality::High));depth->setValue(24);
        profiles->setCurrentIndex(2);bevel->setValue(5);spacing->setValue(94);
        view->color=QColor("#e7e7e7");view->flank=QColor("#b5a02c");view->edgeColour=QColor("#b5a02c");
        view->backColour=view->color;view->background=QColor("#080a0d");syncColours();
        view->rx=0;view->ry=0;view->rz=0;view->fit();settle();
        // Compare actual visible image bounds, not merely the zoom readout.
        auto bounds=[&](const QImage &im,bool alpha){
            int l=im.width(),r=-1,t=im.height(),b=-1;
            const auto bg=view->background;
            for(int y=0;y<im.height();++y)for(int x=0;x<im.width();++x){
                const auto p=im.pixelColor(x,y);
                const bool visible=alpha?p.alpha()>128:std::abs(p.red()-bg.red())+std::abs(p.green()-bg.green())+std::abs(p.blue()-bg.blue())>24;
                if(visible){l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);}
            }
            return r>=l&&b>=t?QRect(QPoint(l,t),QPoint(r,b)):QRect();
        };
        auto sameHeight=[&](QRect a,QRect b){
            return a.height()>50&&b.height()>50&&std::abs(a.height()-b.height())<=3;
        };
        const auto front=view->grabFramebuffer();const auto frontBox=bounds(front,false);
        if(frontBox.width()<300||frontBox.height()<50||(!frontPath.isEmpty()&&!grab().save(frontPath)))return fail("front evidence");
        RasterOptions exportOptions;exportOptions.size={1280,720};exportOptions.transparent=true;
        exportOptions.fit=false;exportOptions.meshQuality=-1;
        const auto exportFront=view->renderExport(exportOptions);
        if(!exportFront.error.isEmpty())return fail(exportFront.error);
        // Exercise actual mouse orbit, not a hidden scale calculation.
        const QPointF p(view->width()/2.,view->height()/2.),q=p+QPointF(240,0);
        QMouseEvent press(QEvent::MouseButtonPress,p,QPointF(view->mapToGlobal(p.toPoint())),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent move(QEvent::MouseMove,q,QPointF(view->mapToGlobal(q.toPoint())),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,q,QPointF(view->mapToGlobal(q.toPoint())),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(view,&press);QApplication::sendEvent(view,&move);QApplication::sendEvent(view,&release);settle();
        const auto turned=view->grabFramebuffer();const auto turnedBox=bounds(turned,false);
        if(view->angles()!=QVector3D(0,60,0)||view->fitAngles()!=QVector3D(0,0,0)||view->zoom!=1.f)
            return fail("orbit mutated framing or zoom");
        if(!sameHeight(frontBox,turnedBox)||turnedBox.width()>=frontBox.width()*.9f){
            qCritical()<<"Front and turned pixel bounds"<<frontBox<<turnedBox;return fail("orbit changed vertical scale or failed to foreshorten");
        }
        if(!turnedPath.isEmpty()&&!grab().save(turnedPath))return fail("turned evidence");
        const auto exportTurned=view->renderExport(exportOptions);
        const auto exportFrontBox=bounds(exportFront.image,true),exportTurnedBox=bounds(exportTurned.image,true);
        if(!exportTurned.error.isEmpty()||!sameHeight(exportFrontBox,exportTurnedBox))return fail("current-zoom export scale");
        exportOptions.fit=true;
        const auto isolatedFit=view->renderExport(exportOptions);
        const auto fittedBox=bounds(isolatedFit.image,true);
        if(!isolatedFit.error.isEmpty()||fittedBox.height()<exportTurnedBox.height()*1.08f||
           view->fitAngles()!=QVector3D(0,0,0)||view->zoom!=1.f)
            return fail("fit-all export did not independently reframe");
        zoom->setValue(125);settle();
        const auto enlarged=bounds(view->grabFramebuffer(),false);
        if(std::abs(float(enlarged.height())/turnedBox.height()-1.25f)>.025f)return fail("user zoom scale");
        // Readout rounding must not quantize a precise mouse-wheel zoom.
        view->zoom=1.237f;refreshAngles();y->setValue(35);x->setValue(15);z->setValue(20);settle();
        if(std::abs(view->zoom-1.237f)>1e-6f||view->fitAngles()!=QVector3D(0,0,0))return fail("slider rotation changed exact zoom");
        view->fit();if(view->fitAngles()!=view->angles()||view->zoom!=1.f)return fail("explicit Fit reference");
        view->reset();if(view->fitAngles()!=QVector3D(15,-25,0)||view->zoom!=1.f)return fail("reset reference");
        auto drag=[&](QPointF delta,Qt::MouseButton button,Qt::KeyboardModifiers mods){
            const QPointF start(view->width()/2.,view->height()/2.),end=start+delta;
            QMouseEvent down(QEvent::MouseButtonPress,start,QPointF(view->mapToGlobal(start.toPoint())),button,button,mods);
            QMouseEvent motion(QEvent::MouseMove,end,QPointF(view->mapToGlobal(end.toPoint())),Qt::NoButton,button,mods);
            QMouseEvent up(QEvent::MouseButtonRelease,end,QPointF(view->mapToGlobal(end.toPoint())),button,Qt::NoButton,mods);
            QApplication::sendEvent(view,&down);QApplication::sendEvent(view,&motion);QApplication::sendEvent(view,&up);settle();
        };
        auto near=[](double a,double b,double limit=.0001){return std::abs(a-b)<=limit;};
        angleX->setValue(12.34);angleY->setValue(-23.45);angleZ->setValue(5.67);settle();
        if(!near(view->rx,12.34)||!near(view->ry,-23.45)||!near(view->rz,5.67))return fail("exact angle input");
        drag({40,40},Qt::LeftButton,Qt::ShiftModifier);
        if(!near(view->rx,13.34)||!near(view->ry,-22.45)||!near(view->rz,5.67)||
           !near(angleX->value(),13.34)||!near(angleY->value(),-22.45)||view->zoom!=1.f||
           !view->positionOffset().isNull())return fail("fine orbit speed or rounded angles");
        // Pan a smaller front-facing design, then measure the actual bounds
        // of the translated pixels in both viewport and current-view export.
        angleX->setValue(0);angleY->setValue(0);angleZ->setValue(0);
        view->fit();zoom->setValue(70);settle();
        exportOptions.fit=false;
        const auto panBase=view->grabFramebuffer();
        const auto panBaseBox=bounds(panBase,false);
        const auto panBaseExport=view->renderExport(exportOptions);
        RasterOptions fitOptions=exportOptions;fitOptions.fit=true;
        const auto centeredExport=view->renderExport(fitOptions);
        drag({60,30},Qt::MiddleButton,Qt::NoModifier);
        const QPointF expected(60./view->width(),30./view->height());
        if(!near(view->positionOffset().x(),expected.x())||!near(view->positionOffset().y(),expected.y())||
           view->angles()!=QVector3D()||!near(view->zoom,.7))return fail("pan modified rotation or scale");
        const auto panBox=bounds(view->grabFramebuffer(),false);
        const double dpr=view->devicePixelRatioF();
        if(!sameHeight(panBaseBox,panBox)||std::abs(panBox.width()-panBaseBox.width())>3||
           std::abs(panBox.left()-panBaseBox.left()-60*dpr)>3||
           std::abs(panBox.top()-panBaseBox.top()-30*dpr)>3)return fail("pan did not translate actual pixels");
        const auto pannedExport=view->renderExport(exportOptions),fittedExport=view->renderExport(fitOptions);
        const auto originalBox=bounds(panBaseExport.image,true),pannedBox=bounds(pannedExport.image,true);
        if(!panBaseExport.error.isEmpty()||!pannedExport.error.isEmpty()||!centeredExport.error.isEmpty()||!fittedExport.error.isEmpty()||
           !sameHeight(originalBox,pannedBox)||std::abs(originalBox.width()-pannedBox.width())>3||
           std::abs(pannedBox.left()-originalBox.left()-expected.x()*exportOptions.size.width())>3||
           std::abs(pannedBox.top()-originalBox.top()-expected.y()*exportOptions.size.height())>3||
           bounds(centeredExport.image,true)!=bounds(fittedExport.image,true)||
           view->positionOffset()!=expected)return fail("current-view versus fit export pan");
        drag({40,20},Qt::LeftButton,Qt::ControlModifier|Qt::ShiftModifier);
        const QPointF fineExpected=expected+QPointF(4./view->width(),2./view->height());
        if(!near(view->positionOffset().x(),fineExpected.x())||!near(view->positionOffset().y(),fineExpected.y()))
            return fail("fine Ctrl+drag pan");
        drag({-20,10},Qt::RightButton,Qt::NoModifier);
        const QPointF rightExpected=fineExpected+QPointF(-20./view->width(),10./view->height());
        if(!near(view->positionOffset().x(),rightExpected.x())||!near(view->positionOffset().y(),rightExpected.y())||
           view->angles()!=QVector3D()||!near(view->zoom,.7))return fail("right-button pan");
        // Decimal fields preserve the exact underlying state through rotation.
        positionX->setValue(8.25);positionY->setValue(-5.75);
        const auto position=view->positionOffset();
        drag({40,0},Qt::LeftButton,Qt::NoModifier);
        if(!near(position.x(),.0825)||!near(position.y(),-.0575)||view->positionOffset()!=position||
           !near(view->ry,10.)||!near(view->zoom,.7))return fail("precise position fields or orbit anchor");
        angleX->setValue(12.34);angleY->setValue(-24.56);angleZ->setValue(3.21);settle();
        if(!positionPath.isEmpty()&&!grab().save(positionPath))return fail("position evidence");
        view->setPanOffset({});if(!view->positionOffset().isNull()||!near(view->zoom,.7)||!near(view->ry,-24.56))
            return fail("centre changed camera");
        view->setPanOffset({.1,.1});view->fit();if(!view->positionOffset().isNull()||!near(view->zoom,1))
            return fail("fit retained offset");
        view->setPanOffset({-.1,.1});view->reset();if(!view->positionOffset().isNull()||view->angles()!=QVector3D(15,-25,0))
            return fail("reset retained position");
        qInfo()<<"Precision camera passed: 0.025 degree fine orbit, decimal angles, middle/right/Ctrl pan, fine pan, numeric offsets, rendered translation, fit and current-view export.";
        qInfo()<<"Camera viewport pixel heights at 0° and 60°:"<<frontBox.height()<<turnedBox.height()
               <<"; widths:"<<frontBox.width()<<turnedBox.width()<<"; export heights:"<<exportFrontBox.height()<<exportTurnedBox.height()
               <<"; deliberate 125% zoom height:"<<enlarged.height();
        return true;
    }
    bool checkExportWorkspace(const QString &folder){
        auto fail=[](const QString &s){qCritical()<<"Export smoke failed:"<<s;return false;};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics or output directory");
        RasterExportDialog dialog(this,view->size(),view->geometry.quality);dialog.show();QApplication::processEvents();
        if(!dialog.checkControls())return fail("format choices or resolution guard");
        QApplication::sendPostedEvents();QApplication::processEvents();
        if(!dialog.grab().save(QDir(folder).filePath("export-options.png")))return fail("dialog screenshot");
        dialog.hide();QApplication::processEvents();
        const auto originalQuality=view->geometry.quality;
        const auto originalZoom=view->zoom;const auto originalText=view->text;
        const auto originalAngle=QVector3D(view->rx,view->ry,view->rz);
        const auto before=view->grabFramebuffer();
        auto checkPixels=[&](const QImage &im,bool alpha,bool fit){
            if(im.isNull()||im.pixelColor(0,0).alpha()!=(alpha?0:255))return false;
            int visible=0,partial=0,l=im.width(),r=-1,t=im.height(),b=-1;
            for(int y=0;y<im.height();y+=2)for(int x=0;x<im.width();x+=2){
                const auto p=im.pixelColor(x,y);
                if(p.alpha()>0&&p.alpha()<255)++partial;
                if(p.alpha()>150&&p.green()>p.red()+12&&p.blue()>p.red()+15){++visible;l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);}
            }
            if(visible<100|| (fit&&(l<3||t<3||r>=im.width()-3||b>=im.height()-3)))return false;
            qInfo()<<"Raster samples"<<im.size()<<visible<<"partial alpha"<<partial;
            return true;
        };
        const auto available=rasterFormats();
        auto lookup=[&](QString ext)->RasterFormat{
            for(const auto &f:available)if(f.extension==ext)return f;return {};
        };
        for(const auto &ext:{"png","jpg","webp","tiff","bmp"})if(lookup(ext).key.isEmpty())return fail(QString("missing encoder: ")+ext);
        RasterOptions large;large.size={3840,2160};large.transparent=true;large.meshQuality=int(MeshQuality::Ultra);
        large.format=lookup("png").key;
        auto fourK=view->renderExport(large);
        if(!fourK.error.isEmpty()||fourK.image.size()!=large.size||!checkPixels(fourK.image,true,true))return fail("4K transparent render: "+fourK.error);
        if(fourK.samples<2)return fail("4K antialiasing unavailable");
        QString error;const auto pngPath=QDir(folder).filePath("rbsb-4k-transparent.png");
        if(!writeRasterImage(fourK.image,pngPath,large,error))return fail(error);
        QImageReader pngReader(pngPath);const auto png=pngReader.read();
        if(png.size()!=large.size||!checkPixels(png,true,true)||QImageReader::imageFormat(pngPath)!="png")return fail("4K PNG round trip");
        int alphaEdges=0;
        for(int y=0;y<png.height();y+=2)for(int x=0;x<png.width();x+=2){
            const int v=png.pixelColor(x,y).alpha();if(v>0&&v<255)++alphaEdges;
        }
        if(alphaEdges<20)return fail("transparent antialiased edges missing");
        // Reproduce the owner's actual defect on a synthetic chrome
        // logo with large curved letters, small multiline text and a
        // free-standing oval frame. Keep the editor's live state unchanged.
        {
            const auto oldGeometry=view->geometry;const auto oldFont=view->font;
            const auto oldLook=view->look();const auto oldAngles=view->angles();
            view->text="RBSB\nRespect Between Solid Brothers";
            view->font=QFont("DejaVu Sans",12,QFont::Bold);
            view->geometry=MeshOptions{};view->geometry.quality=MeshQuality::Preview;
            view->geometry.runs={{0,4,"DejaVu Sans",100,true,false,{}},{5,int(view->text.size())-5,"DejaVu Sans",23,true,false,{}}};
            view->geometry.depth=.17f;view->geometry.profile=2;view->geometry.bevelWidth=.025f;
            view->geometry.design.mode=DesignMode::Border;view->geometry.design.shape=DesignShape::Oval;
            view->geometry.design.padding=17;view->geometry.design.borderWidth=8;view->geometry.design.thickness=16;
            view->geometry.design.profile=2;view->geometry.design.bevel=19;view->geometry.design.finish=int(SurfaceFinish::Chrome);
            view->geometry.design.colour=QColor("#B2C7D0");
            auto chrome=oldLook;chrome.front=QColor("#C0CDD5");chrome.sides=QColor("#8A929A");
            chrome.bevel=QColor("#D7E3EE");chrome.back=chrome.front;chrome.finish=SurfaceFinish::Chrome;chrome.textures={};
            view->applyLook(chrome);view->rx=-12;view->ry=-18;view->rz=5;
            RasterOptions eight=large;eight.size={7680,4320};eight.meshQuality=int(MeshQuality::Ultra);
            RasterOptions legacy=eight;legacy.meshQuality=int(MeshQuality::Preview);legacy.antialias=false;
            const auto raw8k=view->renderExport(legacy);
            const auto native8k=view->renderExport(eight);
            // Project/editor quality and all other fields are preserved.
            view->text=originalText;view->font=oldFont;view->geometry=oldGeometry;view->applyLook(oldLook);
            view->rx=oldAngles.x();view->ry=oldAngles.y();view->rz=oldAngles.z();
            if(!native8k.error.isEmpty()||native8k.image.size()!=eight.size||native8k.samples<4||
               native8k.tiles<2||native8k.quality!=MeshQuality::Ultra)
                return fail("native smooth 8K render: "+native8k.error);
            if(!raw8k.error.isEmpty()||raw8k.image.size()!=eight.size||raw8k.samples!=1||raw8k.quality!=MeshQuality::Preview)
                return fail("native 8K unsmoothed comparison: "+raw8k.error);
            qint64 frameEdges=0,letterEdges=0,oldEdges=0,opaque=0;
            const auto a=native8k.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            const auto b=raw8k.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            for(int y=0;y<a.height();++y){
                const auto *newRow=reinterpret_cast<const QRgb*>(a.constScanLine(y));
                const auto *oldRow=reinterpret_cast<const QRgb*>(b.constScanLine(y));
                for(int x=0;x<a.width();++x){
                    const int alpha=qAlpha(newRow[x]),before=qAlpha(oldRow[x]);
                    if(before>0&&before<255)++oldEdges;
                    if(alpha==255)++opaque;
                    if(alpha==0||alpha==255)continue;
                    // The frame dominates the outer band; letter counters
                    // and curved glyph silhouettes lie inside the frame.
                    if(x<1800||x>5880||y<900||y>3420)++frameEdges;
                    else ++letterEdges;
                    if(qRed(newRow[x])>alpha||qGreen(newRow[x])>alpha||qBlue(newRow[x])>alpha)
                        return fail("invalid premultiplied edge pixel");
                }
            }
            if(frameEdges<100||letterEdges<100||opaque<100000||oldEdges!=0)return fail("8K fractional coverage on frame and lettering");
            const auto fullPath=QDir(folder).filePath("rbsb-8k-smooth.png");
            if(!writeRasterImage(native8k.image,fullPath,eight,error))return fail("8K PNG write: "+error);
            QImageReader reader(fullPath);
            // The actual file is native 8K, not an enlarged screenshot.
            if(reader.size()!=eight.size||reader.format()!="png")return fail("8K PNG dimensions or format");
            // Save unscaled, one-to-one views for owner inspection.
            const QRect letterCrop(3440,1260,1500,1100),frameCrop(2450,300,1500,700);
            if(!raw8k.image.copy(letterCrop).save(QDir(folder).filePath("8k-letters-before.png"))||
               !native8k.image.copy(letterCrop).save(QDir(folder).filePath("8k-letters-after.png"))||
               !raw8k.image.copy(frameCrop).save(QDir(folder).filePath("8k-frame-before.png"))||
               !native8k.image.copy(frameCrop).save(QDir(folder).filePath("8k-frame-after.png")))
                return fail("8K native crop evidence");
            qInfo()<<"Native smooth 8K render passed"<<native8k.image.size()<<"AA samples"<<native8k.samples
                   <<"tiles"<<native8k.tiles<<"partial frame/letter pixels"<<frameEdges<<letterEdges<<"unsmoothed"<<oldEdges;
        }
        // Export the other file encoders using real offscreen renders, not a
        // viewport screenshot or rescaled 4K image.
        RasterOptions small;small.size={640,480};small.meshQuality=int(MeshQuality::High);
        small.transparent=true;const auto alpha=view->renderExport(small);
        small.transparent=false;const auto opaque=view->renderExport(small);
        if(!alpha.error.isEmpty()||!opaque.error.isEmpty()||!checkPixels(alpha.image,true,true)||!checkPixels(opaque.image,false,true))return fail("small renders");
        for(const auto &ext:{"jpg","webp","tiff","bmp"}){
            const auto f=lookup(ext);small.format=f.key;small.transparent=f.alpha;
            const auto path=QDir(folder).filePath(QString("rbsb-example.")+ext);
            if(!writeRasterImage(small.transparent?alpha.image:opaque.image,path,small,error))return fail(error);
            QImageReader reader(path);const auto decoded=reader.read();
            if(decoded.size()!=small.size||!checkPixels(decoded,small.transparent,true))return fail(QString("decode or alpha: ")+ext);
            const QByteArray detected=QImageReader::imageFormat(path);
            if(detected!=f.key&&!(f.extension=="jpg"&&(detected=="jpg"||detected=="jpeg"))&&!(f.extension=="tiff"&&(detected=="tif"||detected=="tiff")))
                return fail("format signature mismatch: "+f.extension);
        }
        // Compare identical supersampling renders with different tile
        // boundaries, including partial last tiles. No seams or camera
        // reframing may be introduced by changing the tile subdivision.
        {
            RasterOptions tiled=small;tiled.size={841,479};tiled.transparent=true;tiled.fit=false;tiled.antialias=true;
            const auto first=view->renderExport(tiled,nullptr,173),second=view->renderExport(tiled,nullptr,251);
            if(first.image.size()!=tiled.size||second.image.size()!=tiled.size||first.samples!=second.samples||
               first.samples<4||first.tiles<2||second.tiles<2)return fail("tiled AA fallback or framing");
            const auto a=first.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            const auto b=second.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            qint64 significant=0,seam=0,seamPixels=0,visible=0;
            for(int y=0;y<a.height();++y)for(int x=0;x<a.width();++x){
                const auto l=a.pixel(x,y),r=b.pixel(x,y);
                if(qAlpha(l)>128)++visible;
                const bool differs=std::max({std::abs(qRed(l)-qRed(r)),std::abs(qGreen(l)-qGreen(r)),std::abs(qBlue(l)-qBlue(r)),std::abs(qAlpha(l)-qAlpha(r))})>16;
                const bool atSeam=x%173<=1||y%173<=1||x%251<=1||y%251<=1;
                if(differs)++significant;
                if(atSeam){++seamPixels;if(differs)++seam;}
            }
            qInfo()<<"Tile seam comparison significant pixels"<<significant<<"of"<<a.width()*a.height()<<"; seam differences"<<seam<<"of"<<seamPixels;
            if(visible<1000||significant*1000>qint64(a.width())*a.height()*3||seam*1000>seamPixels*5)
                return fail("tile seams or changed camera");
        }
        // Export framing and rejection behavior must not mutate the editor.
        view->zoom=2.8f;small.format=lookup("png").key;small.transparent=true;small.fit=false;
        auto cropped=view->renderExport(small);view->zoom=originalZoom;
        if(!cropped.error.isEmpty()||cropped.image==alpha.image)return fail("current zoom did not change framing");
        RasterOptions invalid=small;invalid.size={8192,8192};
        if(view->renderExport(invalid).error.isEmpty())return fail("oversized render accepted");
        const auto wrong=QDir(folder).filePath("incorrect.bmp");
        if(writeRasterImage(alpha.image,wrong,small,error)||QFileInfo::exists(wrong))return fail("wrong extension accepted");
        view->text=" ";auto blank=view->renderExport(small);view->text=originalText;
        if(blank.error.isEmpty())return fail("empty artwork accepted");
        if(view->geometry.quality!=originalQuality||view->zoom!=originalZoom||QVector3D(view->rx,view->ry,view->rz)!=originalAngle||view->text!=originalText)
            return fail("editor state changed");
        QApplication::processEvents();const auto after=view->grabFramebuffer();
        if(before.isNull()||after!=before)return fail("editor framebuffer changed after export");
        qInfo()<<"Image export passed: native antialiased 4K and 8K, real fractional alpha on letters and frame, seam-free tiled rendering, PNG/JPEG/WebP/TIFF/BMP, framing, guardrails and editor restoration.";
        return true;
    }
    bool checkColourWorkspace(const QString &preview){
        selectInspector(3);QApplication::processEvents();
        if(!view->ready||!colourInspector->isVisible())return false;
        const auto before=view->grabFramebuffer();
        if(!colourInspector->checkControls())return false;
        for(int i=0;i<int(ColourTarget::Count);++i)
            if(view->surface(ColourTarget(i))!=colourInspector->colour(ColourTarget(i)))return false;
        QApplication::processEvents();
        const auto after=view->grabFramebuffer();
        if(before.isNull()||after.isNull()||before==after){qCritical()<<"Colour edits did not change framebuffer";return false;}
        int gold=0;
        for(int y=0;y<after.height();y+=4)for(int x=0;x<after.width();x+=4){
            auto p=after.pixelColor(x,y);if(p.red()>100&&p.red()>p.green()+10&&p.green()>p.blue()+20)++gold;
        }
        if(gold<100){qCritical()<<"Gold colour not visible"<<gold;return false;}
        if(!preview.isEmpty()&&!grab().save(preview))return false;
        // Render from the back to verify that a separate rear-face colour reaches the shader.
        view->rx=0;view->ry=180;view->rz=0;view->update();QApplication::processEvents();
        auto backImage=view->grabFramebuffer();int rear=0;
        for(int y=0;y<backImage.height();y+=4)for(int x=0;x<backImage.width();x+=4){
            auto p=backImage.pixelColor(x,y);if(p.blue()>70&&p.blue()>p.red()+10&&p.green()>p.red()+5)++rear;
        }
        if(rear<100){qCritical()<<"Rear face colour not visible"<<rear;return false;}
        qInfo()<<"Live colour rendering passed, front and rear samples:"<<gold<<rear;return true;
    }
    bool openNative(const QString &path,bool interactive){
        NativeProject p;QString error;
        if(!readNativeProject(path,p,error)){
            qWarning()<<error;
            if(interactive)QMessageBox::warning(this,"Open project failed",error);
            return false;
        }
        if(interactive&&!maybeSaveChanges())return false;
        applyNativeState(p);setProjectIdentity(QFileInfo(path).absoluteFilePath(),false);resetHistory();
        if(p.animation.mode!=MotionMode::None)animationDock->show();
        statusBar()->showMessage("Opened "+QFileInfo(path).fileName(),5000);
        if(interactive){
            // Files keep the requested font names, not proprietary font data.
            const auto available=QFontDatabase::families();QSet<QString> missing;
            auto check=[&](const QString &name){if(!name.isEmpty()&&!available.contains(name,Qt::CaseInsensitive))missing.insert(name);};
            check(p.font.family());for(const auto &r:p.geometry.runs)check(r.family);
            if(!missing.isEmpty()){
                QStringList names(missing.begin(),missing.end());names.sort(Qt::CaseInsensitive);
                QMessageBox::information(this,"Missing fonts","The project is still editable. The original font names are preserved; install the following fonts for the original appearance:\n\n"+names.join("\n"));
            }
        }
        return true;
    }

protected:
    bool eventFilter(QObject *target,QEvent *event)override{
        if(!historyReady||historyApplying)return QMainWindow::eventFilter(target,event);
        auto *widget=qobject_cast<QWidget*>(target);
        bool ours=widget&&widget->window()==this;
        // Include menus and combo-box popups belonging to this workspace,
        // but never intercept text entry in native/modal file or colour dialogs.
        if(!ours&&widget&&widget->window()->windowType()==Qt::Popup)
            for(QObject *o=widget;o;o=o->parent())if(o==this){ours=true;break;}
        const auto type=event->type();
        if(ours&&(type==QEvent::ShortcutOverride||type==QEvent::KeyPress)){
            auto *key=static_cast<QKeyEvent*>(event);
            const auto modifiers=key->modifiers()&(Qt::ControlModifier|Qt::ShiftModifier|Qt::AltModifier|Qt::MetaModifier);
            if(key->key()==Qt::Key_E&&modifiers==Qt::ControlModifier&&cursorAction){
                event->accept();
                if(type==QEvent::KeyPress&&!key->isAutoRepeat())cursorAction->toggle();
                return true;
            }
            int direction=0;
            if(key->key()==Qt::Key_Z&&modifiers==Qt::ControlModifier)direction=-1;
            if((key->key()==Qt::Key_Z&&modifiers==(Qt::ControlModifier|Qt::ShiftModifier))||
               (key->key()==Qt::Key_Y&&modifiers==Qt::ControlModifier))direction=1;
            if(direction){
                // Accept the override before Qt's focused text/spin box can
                // consume it. Navigation always applies to the shared history.
                event->accept();
                if(type==QEvent::KeyPress&&!key->isAutoRepeat())stepHistory(direction);
                return true;
            }
        }
        if(ours&&(type==QEvent::MouseButtonPress||type==QEvent::MouseButtonDblClick)){
            if(!historyMouse){checkpointHistory();historyMouse=true;}
        }else if(historyMouse&&(type==QEvent::MouseButtonRelease||
                 (type==QEvent::MouseMove&&static_cast<QMouseEvent*>(event)->buttons()==Qt::NoButton)||
                 (type==QEvent::WindowDeactivate&&target==this))){
            // A slider, colour field or viewport drag is one transaction,
            // even if its many intermediate values live for several frames.
            historyMouse=false;queueHistoryCheckpoint();
        }else if(ours&&(type==QEvent::KeyPress||type==QEvent::Wheel||
                 type==QEvent::InputMethod||type==QEvent::Drop||
                 type==QEvent::ContextMenu||type==QEvent::FocusOut)){
            if(!historyMouse){checkpointHistory();queueHistoryCheckpoint();}
        }else if(type==QEvent::Shortcut){
            for(QObject *o=target;o;o=o->parent())if(o==this){
                checkpointHistory();queueHistoryCheckpoint();break;
            }
        }
        return QMainWindow::eventFilter(target,event);
    }
    void closeEvent(QCloseEvent *event)override{
        if(maybeSaveChanges()){clearRecovery();practice.stop();QMainWindow::closeEvent(event);}else event->ignore();
    }
public:
    void offerRecovery(){showRecovery(true);}
    // Once, and only when nothing else needs the user.
    void offerLesson(){
        if(LessonProgress::offered()||!projectPath.isEmpty()||hasUnsavedChanges()||!launches.isEmpty()||QApplication::activeModalWidget())return;
        QString warning;const RecoveryStore productions(recovery.directory(),productionProtection());
        if(!recovery.entries(false,&warning).isEmpty()||!productions.entries(false,&warning).isEmpty())return;
        LessonProgress::setOffered();
        offer=new LessonOffer(view,[this]{practice.start("first-text",0,false,palette().color(QPalette::Window).lightness()>=128);},[this]{showLearning(this);});
    }
    // The practice window: nothing but a lesson.
    bool startPractice(const Lesson &lesson,int step,bool assisted,bool automatic){
        if(!view->ready){Practice::send({Practice::Message::Failed,lesson.id,noGraphics,0,false});return false;}
        const auto teach=[this,&lesson,step,assisted,automatic](LessonSurface s){
            s.help=[this,w=s.window](const QString &topic){helpOver(w,topic);};
            guide=std::make_unique<LessonGuide>(lesson,std::move(s),step,assisted,automatic);
            guide->leave=[this]{QTimer::singleShot(0,this,[]{QCoreApplication::exit(0);});};
            guide->go=[this](const QString &next){Practice::send({Practice::Message::Next,next,{},0,false});guide->leave();};
            guide->centre=[this,&lesson]{Practice::send({Practice::Message::Centre,lesson.id,{},0,false});guide->leave();};
            Practice::send({Practice::Message::Ready,lesson.id,{},0,false});
            if(lessonStarted)lessonStarted(*guide);
        };
        if(!lesson.studio){teach(lessonSurface());return true;}
        QTimer::singleShot(0,this,[this,teach]{openProduction(nullptr,teach);guide.reset();QCoreApplication::exit(0);}); // closing the Studio leaves the lesson
        return true;
    }
    std::function<void(LessonGuide&)> lessonStarted; // for checks

    // A second launch brings this window forward at once. Its file waits until
    // no dialog, menu, drag or long task is in progress, then opens like
    // File > Open, with the usual question about unsaved changes.
    void receiveLaunch(LaunchRequest request){
        activateForLaunch(this,request);
        if(request.file.isEmpty()){request.done();return;}
        launches.append(std::move(request));
        if(!launchTimer){
            launchTimer=new QTimer(this);launchTimer->setInterval(100);
            connect(launchTimer,&QTimer::timeout,this,[this]{openNextLaunch();});
        }
        launchTimer->start();
        statusBar()->showMessage("Waiting to open "+QFileInfo(launches.back().file).fileName(),5000);
    }
    void acceptLaunches(){launchesReady=true;}
    void openNextLaunch(){
        if(!launchesReady||Application::busy()||!isVisible()||QApplication::activeModalWidget()||QApplication::activePopupWidget()||QApplication::mouseButtons()!=Qt::NoButton)return;
        const auto request=launches.takeFirst();
        if(launches.isEmpty())launchTimer->stop();
        if(!request.waiting())return;
        // The project already open is not loaded again: that would only lose
        // its unsaved changes and Undo history.
        const auto canonical=QFileInfo(request.file).canonicalFilePath();
        if(canonical.isEmpty()||projectPath.isEmpty()||canonical!=QFileInfo(projectPath).canonicalFilePath())openNative(request.file,true);
        request.done();
    }

    bool checkAdvancedGraphicsWorkspace(const QString &folder,bool full){
        auto fail=[](const QString &why){qCritical()<<"Advanced benchmark QA failed:"<<why;return false;};
        if(!view->ready||!QDir().mkpath(folder)||!findChild<QAction*>("advancedGraphicsBenchmarkAction"))return fail("initial workspace");
        startNewProject();edit->insertPlainText("Unsaved benchmark protection");
        const auto before=nativeProjectState(captureProject());const auto title=windowTitle();
        const auto settings=savedGraphicsPreference();const auto renderer=view->graphicsIdentity();
        const auto env=QProcessEnvironment::systemEnvironment();
        const auto r=runBenchmarkProcess(env,!full,[](int,const QString &){return true;});
        QString why;
        if(r.cancelled||!r.error.isEmpty()||!validateGraphicsBenchmark(r.report,!full,why)||
           r.report.value("renderer")!=renderer.value("renderer"))return fail(r.error+" "+why);
        const auto cancelled=runBenchmarkProcess(env,true,[](int n,const QString &){return n<1;});
        if(!cancelled.cancelled)return fail("isolated worker did not cancel");
        if(before!=nativeProjectState(captureProject())||title!=windowTitle()||settings!=savedGraphicsPreference()||
           renderer!=view->graphicsIdentity())return fail("editor artwork, preference or active GPU changed");
        QFile f(QDir(folder).filePath("advanced-benchmark.json"));
        if(!f.open(QIODevice::WriteOnly)||f.write(QJsonDocument(r.report).toJson())<0)return fail("JSON evidence");
        QFile report(QDir(folder).filePath("advanced-benchmark.txt"));
        if(!report.open(QIODevice::WriteOnly)||report.write(formatGraphicsBenchmark(r.report).toUtf8())<0)return fail("text evidence");
        qInfo().noquote()<<formatGraphicsBenchmark(r.report);
        qInfo()<<"Advanced benchmark QA passed: real native resolutions, exact quality/AA, isolation, child cancellation, unchanged editor and graphics preference.";
        return true;
    }
    bool checkGraphicsWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Graphics preference/benchmark QA failed:"<<why;return false;};
        if(!view->ready||!QDir().mkpath(folder))return fail("graphics/evidence");
        const auto mem=view->graphicsMemorySnapshot();
        if(softwareGraphicsRenderer(view->graphicsIdentity().value("renderer").toString())&&mem.contains("dedicatedKiB"))
            return fail("software renderer advertised synthetic dedicated VRAM");
        QFile memoryEvidence(QDir(folder).filePath("graphics-memory.json"));
        if(!memoryEvidence.open(QIODevice::WriteOnly)||memoryEvidence.write(QJsonDocument(mem).toJson())<0)return fail("memory evidence");
        memoryEvidence.close();
        startNewProject();edit->insertPlainText("Unsaved user artwork");
        const auto before=nativeProjectState(captureProject());const auto title=windowTitle();
        auto *action=findChild<QAction*>("graphicsPreferenceAction");
        auto *benchmark=findChild<QAction*>("graphicsBenchmarkAction");
        if(!action||!benchmark||!graphicsStatus||!graphicsStatus->text().startsWith("GPU: "))return fail("menus/status");
        const auto original=savedGraphicsPreference();bool valid=false;
        QTimer::singleShot(120,this,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;
            auto *choice=dialog->findChild<QComboBox*>("graphicsPreferenceChoice");
            if(choice&&choice->count()==4){
                choice->setCurrentIndex(int(GraphicsPreference::PowerSaving));
                auto *buttons=dialog->findChild<QDialogButtonBox*>();
                valid=buttons&&dialog->grab().save(QDir(folder).filePath("graphics-preference.png"));
                if(buttons){buttons->button(QDialogButtonBox::Save)->click();return;}
            }
            dialog->reject();
        });
        action->trigger();
        const bool saved=valid&&savedGraphicsPreference()==GraphicsPreference::PowerSaving;
        // Restoring the original preference keeps the smoke test isolated.
        if(!saveGraphicsPreference(original)||!saved||graphicsLaunch().preference!=GraphicsPreference::SystemDefault)
            return fail("persistent setting/launch isolation");
        const auto counts=view->renderCounters();
        const auto result=runGraphicsBenchmark({});
        const auto end=view->renderCounters();
        if(!result.error.isEmpty()||result.cancelled||result.frames!=8||
           end.animationUploads-counts.animationUploads!=1||end.animationFrames-counts.animationFrames!=8)
            return fail("benchmark render: "+result.error);
        const auto cancelled=runGraphicsBenchmark([](int n){return n<1;});
        if(!cancelled.cancelled||cancelled.frames!=1||!cancelled.error.isEmpty())return fail("benchmark cancellation");
        if(!view->beginAnimationRender(captureProject()))return fail("cache leaked");
        view->endAnimationRender();
        if(before!=nativeProjectState(captureProject())||title!=windowTitle()||
           !view->graphicsDiagnostics().contains("Startup preference:"))return fail("artwork/diagnostics");
        QFile log(QDir(folder).filePath("benchmark.txt"));
        if(!log.open(QIODevice::WriteOnly|QIODevice::Text)||log.write(benchmarkReport(result).toUtf8())<0)return fail("evidence");
        qInfo().noquote()<<benchmarkReport(result);
        qInfo()<<"Graphics QA passed: persistent preference, active status and diagnostics, eight real benchmark frames, cancel and unchanged artwork.";
        return true;
    }
    bool checkPerformanceWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Performance QA failed:"<<why;return false;};
        if(!view->ready||folder.isEmpty()||!QDir().mkpath(folder))return fail("graphics or evidence folder");
        auto path=[&](const QString &name){return QDir(folder).filePath(name);};
        auto refresh=[&](){view->update();QApplication::processEvents();return view->grabFramebuffer();};
        resize(1280,800);startNewProject();edit->insertPlainText("RBSB\nPerformance");
        auto p=captureProject();p.geometry.quality=MeshQuality::Preview;
        p.geometry.design.mode=DesignMode::Board;p.geometry.design.shape=DesignShape::RoundedRectangle;
        p.lighting.shadows.enabled=true;p.lighting.shadows.opacity=65;p.lighting.shadows.softness=24;
        applyNativeState(p);const auto first=refresh();const auto built=view->renderCounters();
        if(first.isNull()||built.shadowBuilds==0)return fail("shadow preview");
        const auto repeated=refresh();const auto reuse=view->renderCounters();
        if(first!=repeated||reuse.shadowBuilds!=built.shadowBuilds||reuse.shadowHits<=built.shadowHits||
           reuse.previewUploads!=built.previewUploads)return fail("identical preview must reuse mesh and shadow");
        view->lighting.shadows.opacity=35;view->lighting.shadows.softness=42;
        view->lighting.shadows.colour=QColor("#303b4f");view->color=QColor("#d6a759");
        const auto shaded=refresh();const auto shadeStats=view->renderCounters();
        if(shaded==repeated||shadeStats.shadowBuilds!=reuse.shadowBuilds||shadeStats.previewUploads!=reuse.previewUploads)
            return fail("shading-only change regenerated the map or failed to change pixels");
        view->setPanOffset({.03,-.025});view->zoom=.93f;refresh();
        const auto moved=view->renderCounters();
        if(moved.shadowBuilds!=shadeStats.shadowBuilds)return fail("pan/zoom invalidated shadow map");
        view->lighting.shadows.azimuth+=30;refresh();const auto angled=view->renderCounters();
        if(angled.shadowBuilds!=moved.shadowBuilds+1)return fail("changed shadow direction kept stale map");
        view->ry+=17;refresh();const auto posed=view->renderCounters();
        if(posed.shadowBuilds!=angled.shadowBuilds+1)return fail("changed pose kept stale map");
        view->lighting.shadows.distance+=4;refresh();const auto distance=view->renderCounters();
        if(distance.shadowBuilds!=posed.shadowBuilds+1)return fail("changed receiver distance kept stale map");
        view->geometry.depth=.31f;view->rebuild();refresh();const auto mesh=view->renderCounters();
        if(mesh.shadowBuilds!=distance.shadowBuilds+1||mesh.previewUploads!=distance.previewUploads+1)
            return fail("changed geometry kept stale map");
        view->lighting.shadows.enabled=false;refresh();const auto disabled=view->renderCounters();
        if(disabled.shadowBuilds!=mesh.shadowBuilds)return fail("disabled shadows rendered");
        view->lighting.shadows.enabled=true;refresh();const auto enabled=view->renderCounters();
        if(enabled.shadowBuilds!=disabled.shadowBuilds+1)return fail("shadow re-enable failed to refresh");
        // Compare fresh per-frame meshes against an immutable clip session.
        // Include relative motion and an absolute perspective title crawl with
        // non-default camera framing. Use identical raster quality/settings.
        view->lighting.shadows.enabled=false;
        view->lighting.reflection.enabled=true;view->lighting.reflection.opacity=30;
        view->lighting.occlusion.enabled=false;
        SurfaceTexture tex;QString err;
        if(!makeTexturePreset(0,tex,err))return fail("texture fixture: "+err);
        view->textures[0]=tex;view->textures[0].enabled=true;
        refresh();
        const auto frozen=captureProject();const auto before=nativeProjectState(frozen);
        const auto originalSample=view->motionSample;
        AnimationSettings rotate;rotate.mode=MotionMode::RotateY;rotate.durationMs=1000;rotate.fps=6;
        AnimationSettings crawl=rotate;crawl.mode=MotionMode::PerspectiveCrawl;
        const std::vector<AnimationSample> samples{animationSample(rotate,0),animationSample(rotate,1),
            animationSample(rotate,3),animationSample(crawl,1),animationSample(crawl,2),animationSample(crawl,3)};
        RasterOptions opt;opt.size={640,360};opt.transparent=true;opt.antialias=true;opt.fit=false;opt.meshQuality=int(MeshQuality::High);
        std::vector<QImage> reference;QElapsedTimer clock;
        const auto prior=view->renderCounters();clock.start();
        for(const auto &sample:samples){
            view->setAnimationSample(sample);const auto r=view->renderExport(opt);
            if(r.image.isNull()||!r.error.isEmpty()||r.quality!=MeshQuality::High)return fail("fresh render: "+r.error);
            reference.push_back(r.image);
        }
        const auto freshMs=clock.elapsed();view->setAnimationSample(originalSample);
        const auto fresh=view->renderCounters();
        if(fresh.stillUploads-prior.stillUploads!=samples.size())return fail("fresh baseline upload count");
        if(!view->beginAnimationRender(frozen))return fail("begin clip session");
        if(view->beginAnimationRender(frozen))return fail("nested clip session accepted");
        bool match=true;clock.restart();
        for(size_t i=0;i<samples.size();++i){
            const auto r=view->renderExport(opt,nullptr,0,&samples[i]);
            if(r.image.isNull()||!r.error.isEmpty()||r.quality!=MeshQuality::High||r.image!=reference[i]){match=false;break;}
        }
        const auto cachedMs=clock.elapsed();const auto endStats=view->renderCounters();
        // A live edit between frames cannot change already-frozen output.
        const auto originalColour=view->color;view->color=QColor("#ff4567");
        const auto frozenFrame=view->renderExport(opt,nullptr,0,&samples.front());
        view->color=originalColour;view->endAnimationRender();
        if(!match||frozenFrame.image!=reference.front()||endStats.animationUploads-fresh.animationUploads!=1||
           endStats.animationFrames-fresh.animationFrames!=samples.size()||
           nativeProjectState(captureProject())!=before||view->motionSample.angles!=originalSample.angles)
            return fail("cached frames, frozen state or one-upload invariant");
        if(view->renderExport(opt,nullptr,0,&samples.front()).error.isEmpty())return fail("clip cache remained available after release");
        // Reopen with a different quality. Previous clip mesh must not leak.
        opt.meshQuality=int(MeshQuality::Preview);
        if(!view->beginAnimationRender(frozen))return fail("second clip session");
        const auto next=view->renderExport(opt,nullptr,0,&samples.front());
        view->endAnimationRender();
        if(next.image.isNull()||next.quality!=MeshQuality::Preview||
           view->renderCounters().animationUploads!=endStats.animationUploads+1)return fail("new clip did not allocate its own mesh");
        if(!reference.front().save(path("fresh-frame.png"))||!frozenFrame.image.save(path("cached-frame.png")))return fail("frame evidence");
        auto *action=findChild<QAction*>("graphicsDiagnosticsAction");if(!action)return fail("diagnostics menu");
        bool reportValid=false;
        QTimer::singleShot(120,this,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(dialog){
                auto *report=dialog->findChild<QTextEdit*>("graphicsDiagnosticsReport");
                reportValid=report&&report->isReadOnly()&&report->toPlainText().contains("Renderer:")&&
                    report->toPlainText().contains("Graphics status: Ready")&&
                    report->toPlainText().contains("Animation mesh uploads:")&&dialog->grab().save(path("graphics-diagnostics.png"));
                dialog->reject();
            }
        });
        action->trigger();if(!reportValid)return fail("diagnostics dialog");
        const QJsonObject evidence{{"frames",int(samples.size())},{"freshMeshUploads",int(fresh.stillUploads-prior.stillUploads)},
            {"cachedMeshUploads",int(endStats.animationUploads-fresh.animationUploads)},
            {"freshElapsedMs",double(freshMs)},{"cachedElapsedMs",double(cachedMs)},
            {"pixelIdentical",true},{"previewShadowHits",double(reuse.shadowHits-built.shadowHits)},
            {"previewRebuildsDuringShading",double(shadeStats.shadowBuilds-reuse.shadowBuilds)},
            {"graphics",view->graphicsDiagnostics()}};
        QFile log(path("performance-results.json"));
        if(!log.open(QIODevice::WriteOnly))return fail("report file");
        const auto bytes=QJsonDocument(evidence).toJson(QJsonDocument::Indented);
        if(log.write(bytes)!=bytes.size())return fail("report write");
        qInfo()<<"Performance QA passed: fresh vs frozen pixel-identical frames,"<<samples.size()<<"mesh uploads reduced to 1;"
               <<"fresh"<<freshMs<<"ms; cached"<<cachedMs<<"ms; shadow reuse and invalidation; graphics diagnostics.";
        return true;
    }
    ProductionRecoveryHooks productionHooks(){
        return {recovery.directory(),[this]{openProduction();},[this](bool startup){showRecovery(startup);}};
    }
    bool checkRecoveryWorkspace(const QString &folder){
        auto fail=[](const QString &why){qCritical()<<"Recovery integration failed:"<<why;return false;};
        if(!view->ready||!QDir().mkpath(folder))return fail("initial workspace");
        const auto path=QDir(folder).filePath("original.rbsb3d");
        startNewProject();edit->insertPlainText("Original RBSB");
        if(!saveNativeTo(path,false))return fail("first save");
        NativeProject original;QString error;
        if(!readNativeProject(path,original,error))return fail(error);
        edit->insertPlainText(" — unsaved");checkpointHistory();
        const auto pending=nativeProjectState(captureProject());
        const auto index=historyIndex;const auto count=history.size();
        recoveryTimer->setInterval(40);
        QEventLoop loop;QTimer::singleShot(180,&loop,&QEventLoop::quit);loop.exec();
        recoveryTimer->setInterval(30000);
        if(!QFileInfo::exists(recovery.snapshotPath())||recoveryState!=pending||!hasUnsavedChanges()||
           historyIndex!=index||history.size()!=count)return fail("automatic timer or history");
        NativeProject disk;
        if(!readNativeProject(path,disk,error)||nativeProjectState(disk)!=nativeProjectState(original))return fail("autosave modified native file");
        if(saveNativeTo(QDir(folder).filePath("missing/fail.rbsb3d"),false)||!QFileInfo::exists(recovery.snapshotPath()))return fail("failed save discarded recovery");
        const auto copy=recovery.snapshotPath();
        if(!saveNativeTo(path,false)||hasUnsavedChanges()||QFileInfo::exists(copy))return fail("successful save cleanup");
        const auto backups=recovery.entries(true);
        if(backups.size()!=1||!backups.front().backup)return fail("backup list");
        bool captured=false;
        QTimer::singleShot(120,this,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(dialog&&dialog->isVisible()){
                auto *list=dialog->findChild<QListWidget*>("recoveryEntries");
                captured=list&&list->count()==1&&dialog->grab().save(QDir(folder).filePath("recovery-centre.png"));
                dialog->reject();
            }
        });
        showRecovery(false);if(!captured)return fail("recovery centre");
        if(!restoreEntry(backups.front(),false)||!projectPath.isEmpty()||!hasUnsavedChanges()||
           !windowTitle().contains("(recovered)")||nativeProjectState(captureProject())!=nativeProjectState(original)||
           !QFileInfo::exists(recovery.snapshotPath())||!QFileInfo::exists(backups.front().file))return fail("restore saved version as separate unsaved project");
        const auto restored=recovery.snapshotPath();
        startNewProject();
        if(QFileInfo::exists(restored)||hasUnsavedChanges())return fail("new/discard cleanup");
        qInfo()<<"Recovery integration passed: timer, preserved original, undo history, failed save, saved-version browser, restore and clean discard.";
        return true;
    }
    bool createCrashFixture(const QString &ready){
        startNewProject();edit->insertPlainText("RBSB CRASH RECOVERY");
        auto p=captureProject();p.geometry.depth=.33f;p.animation.mode=MotionMode::RotateY;
        p.look.front=QColor("#c7ab54");
        applyNativeState(p);
        if(!autoRecovery(false))return false;
        QFile marker(ready);
        const auto bytes=encodeNativeProject(captureProject());
        return marker.open(QIODevice::WriteOnly)&&marker.write(bytes)==bytes.size()&&marker.flush();
    }
    bool checkAfterCrash(const QString &folder,const QString &expected){
        auto fail=[](const QString &why){qCritical()<<"Process crash recovery failed:"<<why;return false;};
        NativeProject p;QString error;
        if(!readNativeProject(expected,p,error))return fail(error);
        const auto entries=recovery.entries(false);
        if(entries.size()!=1||!restoreEntry(entries.front(),false))return fail("missing crashed session");
        if(nativeProjectState(captureProject())!=nativeProjectState(p)||!projectPath.isEmpty()||!hasUnsavedChanges()||
           QFileInfo::exists(entries.front().file)||!QFileInfo::exists(recovery.snapshotPath()))return fail("recovered state or transition");
        if(!QDir().mkpath(folder)||!saveNativeTo(QDir(folder).filePath("recovered-artwork.rbsb3d"),false)||hasUnsavedChanges())return fail("save recovered artwork");
        qInfo()<<"Real process crash recovery passed: stale lock, exact artwork and saved recovered copy.";
        return true;
    }
    bool checkHelpWorkspace(const QString &folder){
        auto fail=[](const QString &message){qCritical()<<"Help integration failed:"<<message;return false;};
        const auto before=nativeProjectState(captureProject());const auto title=windowTitle();
        auto *action=findChild<QAction*>("helpCentreAction");
        if(!action||action->shortcut()!=QKeySequence("F1"))return fail("F1 help action");
        action->trigger();QApplication::processEvents();
        if(!helpCentre||!helpCentre->isVisible()||helpCentre->isModal())return fail("modeless help");
        helpCentre->openTopic("printing");QApplication::processEvents();
        if(!folder.isEmpty()){
            if(!QDir().mkpath(folder)||!helpCentre->grab().save(QDir(folder).filePath("installed-help.png")))
                return fail("help screenshot");
        }
        helpCentre->close();QApplication::processEvents();
        action->trigger();QApplication::processEvents();
        if(!helpCentre->isVisible())return fail("reopen");
        helpCentre->close();
        if(before!=nativeProjectState(captureProject())||title!=windowTitle())return fail("project changed");
        qInfo()<<"Help integration passed: F1 action, non-modal Help Centre, reopen and unchanged project.";
        return true;
    }
private:
    RecoveryStore recovery;
    QTimer *recoveryTimer=nullptr;
    QLabel *recoveryStatus=nullptr,*graphicsStatus=nullptr;
    void refreshGraphicsStatus(){
        if(!graphicsStatus)return;
        const auto name=view->activeGraphicsName();
        graphicsStatus->setText("GPU: "+graphicsStatus->fontMetrics().elidedText(name,Qt::ElideRight,160));
        graphicsStatus->setToolTip(name+"\n"+graphicsLaunch().outcome+"\nHelp → Graphics diagnostics");
    }
    QByteArray recoveryState;
    QString recoveredSource;
    void clearRecovery(){
        recoveryState.clear();
        QString error;
        const bool ok=recovery.clear(error);
        if(recoveryStatus){
            recoveryStatus->setText(ok?"Recovery: ready":"Recovery: cleanup failed");
            recoveryStatus->setToolTip(ok?"Automatic local recovery copies every 30 seconds for unsaved artwork.":error);
        }
        if(!ok){qWarning()<<error;statusBar()->showMessage(error,9000);}
    }
    bool autoRecovery(bool manual){
        if(!historyReady||historyApplying)return false;
        const auto p=captureProject();const auto state=nativeProjectState(p);
        if(!importedUnsaved&&state==savedProjectState){
            if(!recovery.snapshotPath().isEmpty())clearRecovery();
            if(manual)statusBar()->showMessage("No unsaved changes to protect.",5000);
            return true;
        }
        if(!manual&&state==recoveryState)return true;
        const auto source=projectPath.isEmpty()?recoveredSource:projectPath;
        const auto name=projectPath.isEmpty()?(importName.isEmpty()?QString("Untitled"):importName):QFileInfo(projectPath).completeBaseName();
        QString error;
        if(!recovery.snapshot(p,source,name,error)){
            recoveryStatus->setText("Recovery: failed");
            recoveryStatus->setToolTip(error);
            qWarning()<<"Recovery copy failed:"<<error;
            if(manual)QMessageBox::warning(this,"Recovery copy failed",error+"\nSave your artwork manually. Any previous recovery copy has been retained.");
            return false;
        }
        recoveryState=state;
        recoveryStatus->setText("Recovery: "+QTime::currentTime().toString("hh:mm:ss"));
        recoveryStatus->setToolTip("Latest automatic recovery copy. Your saved project has not been changed.");
        if(manual)statusBar()->showMessage("Recovery copy created; original project unchanged.",5000);
        return true;
    }
    bool restoreEntry(const RecoveryEntry &entry,bool interactive){
        NativeProject p;QString error;std::unique_ptr<QLockFile> claim;
        if(!recovery.read(entry,p,claim,error)){
            qWarning()<<error;
            if(interactive)QMessageBox::warning(this,"Recovery failed",error);
            return false;
        }
        if(interactive&&!maybeSaveChanges())return false;
        applyNativeState(p);
        setProjectIdentity(QString(),true,entry.name,true,entry.source);resetHistory();
        if(p.animation.mode!=MotionMode::None)animationDock->show();
        // First protect the restored artwork in this live session, then
        // consume the old crash copy. Saved-version backups are retained.
        if(autoRecovery(false)){
            if(!entry.backup&&!recovery.remove(entry,claim,error)){
                qWarning()<<error;
                if(interactive)QMessageBox::warning(this,"Recovery copy retained",error);
            }
        }else if(interactive)QMessageBox::warning(this,"Recovered artwork","The artwork is open, but a new recovery copy could not be written. The original protection copy remains; use Save As now.");
        statusBar()->showMessage("Recovered as unsaved artwork. Use Save As to keep it.",9000);
        return true;
    }
    void showRecovery(bool startup){
        if(Practice::refused("Recovery"))return;
        const RecoveryStore productions(recovery.directory(),productionProtection());
        bool productionsOnly=false;
        for(;;){
            QString warning,productionWarning;
            auto entries=productionsOnly?QVector<RecoveryEntry>{}:recovery.entries(!startup,&warning);
            entries+=productions.entries(!startup,&productionWarning);
            std::stable_sort(entries.begin(),entries.end(),[](const auto &a,const auto &b){return a.time>b.time;});
            if(warning.isEmpty())warning=productionWarning;
            if(entries.isEmpty()){
                if(startup){if(!warning.isEmpty())statusBar()->showMessage(warning,9000);return;}
                showNoRecovery(this,recovery.directory(),warning);return;
            }
            const auto choice=chooseRecovery(this,entries,startup,warning);
            if(choice.action==RecoveryAction::Close)return;
            const auto entry=entries.at(choice.row);
            if(choice.action==RecoveryAction::Restore){
                if(entry.production)openProduction(&entry);else restoreEntry(entry,true);
                if(!startup)return;
                // One crash can leave artwork and a production. Offer the other
                // copy next, without replacing artwork that was just recovered.
                if(!entry.production)productionsOnly=true;
                continue;
            }
            std::unique_ptr<QLockFile> claim;QString error;
            if(confirmRecoveryDiscard(this)&&!(entry.production?productions:recovery).remove(entry,claim,error))QMessageBox::warning(this,"Discard failed",error);
        }
    }
    // Lessons run in a practice window, which is another process.
    Practice::Session practice;
    QPointer<LearningCentre> learning;
    QPointer<LessonOffer> offer;
    std::unique_ptr<LessonGuide> guide;
    int lessonUndos=0,lessonRedos=0,lessonCopies=0;
    void showLearning(QWidget *over){
        if(Practice::refused("Another lesson"))return;
        delete offer.data();
        // Inside the Studio it must belong to the Studio, which blocks the rest.
        if(learning&&learning->parentWidget()!=over)delete learning;
        if(!learning)learning=new LearningCentre(over,&practice,[this,over]{if(over==this)showHelp();else helpOver(over,{});});
        learning->show();learning->raise();learning->activateWindow();
    }
    void helpOver(QWidget *over,const QString &topic){
        auto *h=over->findChild<HelpCenter*>(QString(),Qt::FindDirectChildrenOnly);if(!h)h=new HelpCenter(over);
        if(!topic.isEmpty())h->openTopic(topic);
        h->show();h->raise();h->activateWindow();
    }
    LessonSurface lessonSurface(){
        LessonSurface s;s.window=this;
        s.state=[this]{LessonState now;now.art=captureProject();now.undos=lessonUndos;now.redos=lessonRedos;now.copies=lessonCopies;
            now.undoable=undoAction->isEnabled();now.redoable=redoAction->isEnabled();
            now.file=importedUnsaved||nativeProjectState(now.art)!=savedProjectState?LessonState::File::Unsaved:projectPath.isEmpty()?LessonState::File::None:LessonState::File::Saved;return now;};
        s.load=[this](const LessonState &before,const LessonState &now){
            using File=LessonState::File;const auto save=[this]{saveNativeTo(Practice::workFile("Artwork.rbsb3d"),true);};
            const auto add=[this](const NativeProject &p){applyNativeState(p);checkpointHistory();};
            const auto &base=before.undone?now:before; // one Undo cannot be the beginning
            applyNativeState(base.earlier.isEmpty()?base.art:base.earlier.first());setProjectIdentity(QString(),false);resetHistory();
            if(!base.earlier.isEmpty())add(base.art);
            if(base.file==File::Saved)save();
            if(now.undone)stepHistory(-1);
            else if(!base.sameArt(now))add(now.art);
            if(now.file==File::Saved&&hasUnsavedChanges())save();
            if(now.copies>0&&hasUnsavedChanges()&&autoRecovery(true))++lessonCopies;
            selectInspector(0);
        };
        s.act=[this](const QString &action){if(action=="undo")stepHistory(-1);else if(action=="redo")stepHistory(1);};
        s.find=[this](const QString &name)->std::pair<QWidget*,QRect>{
            if(name.startsWith("menu:")){for(auto *a:menuBar()->actions())if(a->text().remove('&')==name.mid(5))return {menuBar(),menuBar()->actionGeometry(a)};return {};}
            if(name.startsWith("page:")){ // the heading of one part of Properties
                const auto title=toolbox->itemText(name.mid(5).toInt());
                for(auto *b:toolbox->findChildren<QAbstractButton*>(QString(),Qt::FindDirectChildrenOnly))if(b->text()==title)return {b,b->rect()};
                return {};
            }
            auto *w=findChild<QWidget*>(name);if(!w)return {};
            return {w,w==view?w->rect().adjusted(w->width()/4,w->height()/4,-w->width()/4,-w->height()/4):w->rect()};
        };
        s.busy=QStringList{"propertiesDock","canvas","toolRail"};return s;
    }
    void openProduction(const RecoveryEntry *recovered=nullptr,const std::function<void(const LessonSurface&)> &lesson={}){
        if(!view->ready){QMessageBox::warning(this,"Production Studio","Graphics engine is not ready.");return;}
        animationPanel->pause();
        openProductionEditor(this,captureProject(),[this](const auto &s,int ms,const auto &o,QString &error){return view->renderProductionScene(s,ms,o,error);},recovery.directory(),recovered,view->graphicsSummary(),[this](QWidget *studio){showLearning(studio);},lesson);
        view->releaseProduction();
    }
    void showGraphicsPreference(){
        if(Practice::refused("The graphics preference"))return;
        QDialog dialog(this);dialog.setObjectName("graphicsPreferenceDialog");
        dialog.setWindowTitle("Graphics preference");dialog.resize(590,340);
        auto *layout=new QVBoxLayout(&dialog);
        auto *form=new QFormLayout;
        auto *choice=new QComboBox;choice->setObjectName("graphicsPreferenceChoice");
        for(int i=0;i<4;++i)choice->addItem(graphicsPreferenceName(GraphicsPreference(i)),i);
        choice->setCurrentIndex(int(savedGraphicsPreference()));form->addRow("Preferred graphics",choice);layout->addLayout(form);
        auto *explain=new QLabel;explain->setWordWrap(true);layout->addWidget(explain);
        auto update=[&]{
            const QStringList descriptions{"Prefer a detected alternative performance adapter on hybrid systems.",
                "Request the detected performance adapter for rendering and exports.",
                "Prefer the detected integrated or boot adapter on hybrid systems.",
                "Use the Linux session and driver defaults without an app override."};
            explain->setText(descriptions.value(choice->currentIndex())+
                "\n\nActive now: "+view->activeGraphicsName()+"\n"+graphicsRecommendationDescription()+
                "\n\nSave, close and reopen the app to apply. Driver support is required. Explicit launch environment overrides are respected; failed adapter probes fall back to the system environment.");
        };
        connect(choice,&QComboBox::currentIndexChanged,&dialog,[&]{update();});update();
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        auto *clear=buttons->addButton("Clear measured recommendation",QDialogButtonBox::ActionRole);
        connect(clear,&QPushButton::clicked,&dialog,[&]{
            if(!clearGraphicsRecommendation())QMessageBox::warning(&dialog,"Graphics preference","Could not clear saved recommendation.");
            update();
        });
        layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
            if(!saveGraphicsPreference(GraphicsPreference(choice->currentIndex()))){
                QMessageBox::warning(&dialog,"Graphics preference","Could not save the local graphics preference.");return;
            }
            dialog.accept();
            statusBar()->showMessage("Graphics preference saved. It applies the next time you open RBSB 3D Text Maker.",8000);
        });
        dialog.exec();
    }
    struct BenchmarkResult{
        qint64 firstMs=0,warmMs=0;
        int frames=0;
        QString error;
        bool cancelled=false;
    };
    // A fixed independent artwork and fixed raster settings make successive
    // runs comparable. This measures the real export renderer, including
    // mesh construction, GPU work, readback and AA, not a synthetic FPS claim.
    BenchmarkResult runGraphicsBenchmark(const std::function<bool(int)> &progress){
        BenchmarkResult result;
        NativeProject fixture;fixture.text="RBSB 3D\nGraphics benchmark";
        fixture.geometry.design.mode=DesignMode::Board;
        fixture.geometry.design.shape=DesignShape::RoundedRectangle;
        fixture.geometry.quality=MeshQuality::High;fixture.geometry.depth=.12f;
        fixture.look.finish=SurfaceFinish::SatinMetal;
        fixture.lighting.shadows.enabled=true;fixture.lighting.reflection.enabled=true;
        fixture.lighting.occlusion.enabled=true;
        if(progress&&!progress(0)){result.cancelled=true;return result;}
        if(!view->beginAnimationRender(fixture)){result.error="Graphics not ready, or another render is active.";return result;}
        struct Cleanup {Viewport *view;~Cleanup(){view->endAnimationRender();}} cleanup{view};
        RasterOptions opt;opt.size={960,540};opt.antialias=true;opt.transparent=false;
        opt.fit=true;opt.meshQuality=int(MeshQuality::High);
        AnimationSettings motion;motion.mode=MotionMode::SwingY;motion.startAngle=-30;motion.endAngle=30;
        motion.durationMs=1000;motion.fps=8;
        for(int i=0;i<8;++i){
            QElapsedTimer timer;timer.start();
            const auto sample=animationSample(motion,i);
            const auto frame=view->renderExport(opt,nullptr,0,&sample);
            const auto ms=timer.elapsed();
            if(frame.image.isNull()||!frame.error.isEmpty()){
                result.error=frame.error.isEmpty()?"Benchmark frame could not be rendered.":frame.error;return result;
            }
            ++result.frames;if(i==0)result.firstMs=ms;else result.warmMs+=ms;
            if(progress&&!progress(result.frames)){result.cancelled=true;return result;}
        }
        return result;
    }
    QString benchmarkReport(const BenchmarkResult &r)const{
        const auto total=r.firstMs+r.warmMs;
        return QString("RBSB 3D Text Maker " RBSB_VERSION " — Graphics benchmark v1\n"
                       "Active renderer: %1\nFixture: 960 × 540, High mesh, anti-aliasing, shadows, reflection, AO\n"
                       "Frames: %2 of 8\nFirst frame (including mesh): %3 ms\n"
                       "Warm frames: %4 ms\nTotal render time: %5 ms\n"
                       "Mean warm render rate: %6 frames/s\n"
                       "\nEnd-to-end offscreen rendering and readback; not interactive viewport FPS or encoder speed. "
                       "Compare only completed v1 runs with the same software version and fixture. "
                       "Power mode, other workloads and graphics driver can affect results.")
            .arg(view->activeGraphicsName()).arg(r.frames).arg(r.firstMs).arg(r.warmMs).arg(total)
            .arg(r.warmMs>0&&r.frames>1?QString::number(1000.*(r.frames-1)/r.warmMs,'f',2):"N/A");
    }
    void showGraphicsBenchmark(){
        if(Practice::refused("The graphics benchmark"))return;
        QProgressDialog progress("Rendering the standard graphics test…","Cancel",0,8,this);
        progress.setWindowTitle("Graphics benchmark");progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(0);progress.setAutoClose(false);progress.setAutoReset(false);progress.show();
        auto result=runGraphicsBenchmark([&](int n){progress.setValue(n);QApplication::processEvents();return !progress.wasCanceled();});
        progress.close();
        if(result.cancelled){statusBar()->showMessage("Benchmark cancelled. Artwork unchanged.",5000);return;}
        if(!result.error.isEmpty()){QMessageBox::warning(this,"Graphics benchmark",result.error);return;}
        QDialog dialog(this);dialog.setObjectName("graphicsBenchmarkDialog");dialog.setWindowTitle("Graphics benchmark results");dialog.resize(590,410);
        auto *layout=new QVBoxLayout(&dialog);auto *report=new QTextEdit;report->setObjectName("graphicsBenchmarkReport");
        report->setReadOnly(true);report->setPlainText(benchmarkReport(result));layout->addWidget(report,1);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close);auto *copy=buttons->addButton("Copy report",QDialogButtonBox::ActionRole);
        connect(copy,&QPushButton::clicked,&dialog,[&]{QApplication::clipboard()->setText(report->toPlainText());copy->setText("Copied");});
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);layout->addWidget(buttons);dialog.exec();
    }

    void showAdvancedGraphicsBenchmark(){
        if(Practice::refused("The graphics benchmark"))return;
        if(animationPanel&&animationPanel->playing()){
            QMessageBox::information(this,"Advanced graphics benchmark","Pause animation playback before benchmarking for a comparable result.");return;
        }
        const auto original=graphicsOriginalEnvironment();
        const auto adapters=detectedGraphicsAdapters();
        const auto high=planGraphics(GraphicsPreference::HighPerformance,adapters,original);
        const auto low=planGraphics(GraphicsPreference::PowerSaving,adapters,original);
        const bool comparisonAvailable=high.requested&&low.requested&&high.target!=low.target;
        QDialog choose(this);choose.setObjectName("advancedBenchmarkOptions");choose.setWindowTitle("Advanced graphics benchmark");choose.resize(530,300);
        auto *layout=new QVBoxLayout(&choose);
        auto *details=new QLabel("Render the fixed textured, lit, beveled artwork with shadows, reflection and ambient occlusion.\n\n"
            "1080p High — 24 animation frames\n4K Ultra — 4 animation frames\n8K Ultra — 1 still frame (tiled)\n\n"
            "This can take several minutes on slower hardware. Results measure rendering and readback, not UI FPS or video encoding.");
        details->setWordWrap(true);layout->addWidget(details);
        auto *mode=new QComboBox;mode->setObjectName("advancedBenchmarkMode");
        mode->addItem("Current graphics adapter");if(comparisonAvailable)mode->addItem("Compare both supported adapters");
        mode->setCurrentIndex(comparisonAvailable?1:0);layout->addWidget(mode);
        auto *hint=new QLabel(comparisonAvailable?high.target+" vs "+low.target:
            "Automatic two-adapter comparison is unavailable: "+high.explanation);
        hint->setWordWrap(true);layout->addWidget(hint);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Ok)->setText("Run benchmark");layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&choose,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&choose,&QDialog::reject);
        if(choose.exec()!=QDialog::Accepted)return;
        const bool compare=mode->currentIndex()==1&&comparisonAvailable;
        const int frames=graphicsBenchmarkFrameCount();
        QProgressDialog progress("Starting graphics benchmark…","Cancel",0,frames*(compare?2:1),this);
        progress.setWindowTitle("Advanced graphics benchmark");progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(0);progress.setAutoClose(false);progress.setAutoReset(false);progress.show();
        auto run=[&](const QProcessEnvironment &env,int offset,const QString &name){
            return runBenchmarkProcess(env,false,[&](int n,const QString &stage){
                progress.setLabelText(name+" — "+stage);
                progress.setValue(offset+n);QApplication::processEvents();return !progress.wasCanceled();
            });
        };
        const auto a=run(compare?high.environment:QProcessEnvironment::systemEnvironment(),0,compare?high.target:view->activeGraphicsName());
        AdvancedProcessResult b;if(compare&&!a.cancelled)b=run(low.environment,frames,low.target);
        progress.close();
        if(a.cancelled||b.cancelled){statusBar()->showMessage("Advanced benchmark cancelled. Artwork unchanged.",5000);return;}
        QString report=formatGraphicsBenchmark(a.report);
        if(!a.error.isEmpty())report+="\nRun error: "+a.error;
        BenchmarkRecommendation rec;
        if(compare){
            report+="\n\n--------------------------------\n"+formatGraphicsBenchmark(b.report);
            if(!b.error.isEmpty())report+="\nRun error: "+b.error;
            if(a.error.isEmpty()&&b.error.isEmpty())rec=recommendGraphicsBenchmark(a.report,high,b.report,low);
            else rec.message="No recommendation: at least one adapter failed to complete the suite.";
            report+="\n\nCOMPARISON\n"+rec.message;
            if(rec.valid)report+="\nUse the recommendation to make Automatic prefer the measured winner on next launch.";
        }else{
            if(a.report.value("renderer").toString()!=view->graphicsIdentity().value("renderer").toString())
                report+="\nNote: the isolated worker reported a different renderer from the editor.";
        }
        QDialog resultDialog(this);resultDialog.setObjectName("advancedBenchmarkReportDialog");
        resultDialog.setWindowTitle("Advanced benchmark results");resultDialog.resize(730,650);
        auto *resultLayout=new QVBoxLayout(&resultDialog);auto *text=new QTextEdit; text->setObjectName("advancedBenchmarkReport");
        text->setReadOnly(true);text->setPlainText(report);resultLayout->addWidget(text,1);
        auto *actions=new QDialogButtonBox(QDialogButtonBox::Close);
        auto *copy=actions->addButton("Copy report",QDialogButtonBox::ActionRole);
        connect(copy,&QPushButton::clicked,&resultDialog,[&]{QApplication::clipboard()->setText(text->toPlainText());copy->setText("Copied");});
        if(rec.valid){
            auto *apply=actions->addButton("Use recommendation in Automatic",QDialogButtonBox::ActionRole);
            connect(apply,&QPushButton::clicked,&resultDialog,[&]{
                const auto winner=rec.preference==GraphicsPreference::HighPerformance?a.report:b.report;
                if(!saveGraphicsRecommendation(rec.preference,high,low,winner.value("renderer").toString(),winner.value("driver").toString())){
                    QMessageBox::warning(&resultDialog,"Graphics preference","Could not save benchmark recommendation.");return;
                }
                apply->setEnabled(false);text->append("\nRecommendation saved. Close and reopen RBSB 3D Text Maker to apply Automatic selection.");
            });
        }
        connect(actions,&QDialogButtonBox::rejected,&resultDialog,&QDialog::reject);resultLayout->addWidget(actions);resultDialog.exec();
    }
    void showGraphicsDiagnostics(){
        QDialog dialog(this);dialog.setObjectName("graphicsDiagnosticsDialog");
        dialog.setWindowTitle("Graphics diagnostics");dialog.resize(650,530);
        auto *layout=new QVBoxLayout(&dialog);
        auto *label=new QLabel("Active graphics adapter and render activity for this application session.");
        label->setWordWrap(true);layout->addWidget(label);
        auto *report=new QTextEdit;report->setObjectName("graphicsDiagnosticsReport");
        report->setReadOnly(true);report->setPlainText(view->graphicsDiagnostics());layout->addWidget(report,1);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close);
        auto *copy=buttons->addButton("Copy report",QDialogButtonBox::ActionRole);
        connect(copy,&QPushButton::clicked,&dialog,[&]{QApplication::clipboard()->setText(report->toPlainText());copy->setText("Copied");});
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        layout->addWidget(buttons);dialog.exec();
    }
    HelpCenter *helpCentre=nullptr;
    void showHelp(const QString &id={}){
        if(!helpCentre)helpCentre=new HelpCenter(this);
        if(!id.isEmpty())helpCentre->openTopic(id);
        helpCentre->show();helpCentre->raise();helpCentre->activateWindow();
    }
    AnimationPanel *animationPanel=nullptr;
    QDockWidget *animationDock=nullptr;
    QString projectPath,importName;
    QList<LaunchRequest> launches;
    QTimer *launchTimer=nullptr;
    bool launchesReady=false;
    QByteArray savedProjectState;
    bool importedUnsaved=false;
    NativeProject initialProject;
    struct HistoryEntry{
        NativeProject project;
        QByteArray state;
        int anchor=0,position=0;
    };
    QAction *undoAction=nullptr,*redoAction=nullptr,*cursorAction=nullptr;
    std::vector<HistoryEntry> history;
    size_t historyIndex=0;
    bool historyReady=false,historyApplying=false,historyMouse=false,historyQueued=false;
    static constexpr size_t HistoryLimit=65; // current state plus up to 64 undo steps
    static constexpr qint64 HistoryBudget=192ll*1024*1024;
    HistoryEntry historyEntry()const{
        auto p=captureProject();auto state=nativeProjectState(p);
        const auto c=edit->textCursor();
        return {std::move(p),std::move(state),c.anchor(),c.position()};
    }
    qint64 historyMemory()const{
        // Qt raster/PNG buffers are implicitly shared. Count the distinct
        // backing stores, plus a conservative estimate for the text/metadata.
        QSet<qint64> images;QSet<quintptr> pngs;qint64 bytes=0;
        for(const auto &entry:history){
            const auto &p=entry.project;
            bytes+=2ll*entry.state.size()+2ll*p.text.size()+qint64(p.geometry.runs.size())*sizeof(TextStyleRun)+sizeof(HistoryEntry);
            auto countTexture=[&](const SurfaceTexture &t){
                if(!t.image.isNull()&&!images.contains(t.image.cacheKey())){
                    images.insert(t.image.cacheKey());bytes+=t.image.sizeInBytes();
                }
                if(!t.png.isEmpty()){
                    const auto key=reinterpret_cast<quintptr>(t.png.constData());
                    if(!pngs.contains(key)){pngs.insert(key);bytes+=t.png.size();}
                }
            };
            countTexture(p.backdrop.image);
            const auto &svg=p.geometry.design.customShape;
            bytes+=svg.source.size();for(const auto &path:svg.paths)bytes+=qint64(path.elementCount())*64;
            for(const auto *set:{&p.look.textures,&p.geometry.design.textures})for(const auto &t:*set)countTexture(t);
            for(const auto &run:p.geometry.runs)for(const auto &o:run.part.textures)if(o.assigned)countTexture(o.texture);
        }
        return bytes;
    }
    void refreshHistoryActions(){
        const bool canUndo=historyReady&&!history.empty()&&historyIndex>0;
        const bool canRedo=historyReady&&!history.empty()&&historyIndex+1<history.size();
        undoAction->setEnabled(canUndo);redoAction->setEnabled(canRedo);
    }
    void resetHistory(){
        historyReady=false;historyMouse=false;
        history.clear();historyIndex=0;history.push_back(historyEntry());
        historyReady=true;refreshHistoryActions();
    }
    void checkpointHistory(){
        if(!historyReady||historyApplying||historyMouse)return;
        auto entry=historyEntry();
        if(entry.state==history[historyIndex].state){
            // Remember the selection before the next edit without making
            // cursor/selection navigation into an undoable artwork change.
            history[historyIndex].anchor=entry.anchor;
            history[historyIndex].position=entry.position;
        }else{
            history.erase(history.begin()+static_cast<std::ptrdiff_t>(historyIndex+1),history.end());
            history.push_back(std::move(entry));historyIndex=history.size()-1;
            // Never discard the immediately previous edit. Evict older
            // snapshots when the step or texture-memory budget is reached.
            while(history.size()>HistoryLimit||(history.size()>2&&historyMemory()>HistoryBudget)){
                history.erase(history.begin());--historyIndex;
            }
        }
        const bool dirty=importedUnsaved||history[historyIndex].state!=savedProjectState;
        if(isWindowModified()!=dirty)setWindowModified(dirty);
        refreshHistoryActions();
    }
    void queueHistoryCheckpoint(){
        if(!historyReady||historyApplying||historyQueued)return;
        historyQueued=true;
        QTimer::singleShot(0,this,[this]{historyQueued=false;checkpointHistory();});
    }
    void stepHistory(int direction){
        if(!historyReady||historyApplying)return;
        // Flush any edit that has not yet reached the event-loop checkpoint.
        historyMouse=false;checkpointHistory();
        if((direction<0&&historyIndex==0)||(direction>0&&historyIndex+1>=history.size()))return;
        if(direction<0)--historyIndex;else ++historyIndex;
        const auto &entry=history[historyIndex];
        historyApplying=true;
        applyNativeState(entry.project);
        auto c=edit->textCursor();const int end=std::max(0,edit->document()->characterCount()-1);
        c.setPosition(std::clamp(entry.anchor,0,end));c.setPosition(std::clamp(entry.position,0,end),QTextCursor::KeepAnchor);
        edit->setTextCursor(c);refreshStyleControls();refreshPartControls();syncColourControls();syncTextureControls();syncCanvasCursor();
        historyApplying=false;refreshHistoryActions();updateDirtyIndicator();++(direction<0?lessonUndos:lessonRedos);
        statusBar()->showMessage(direction<0?"Undo artwork edit":"Redo artwork edit",1600);
    }
    NativeProject captureProject()const{
        NativeProject p;p.text=view->text;p.font=view->font;p.geometry=view->geometry;
        p.look=view->look();p.lighting=view->lighting;p.backdrop=view->backdrop;p.angles=view->angles();p.fitAngles=view->fitAngles();
        p.zoom=view->zoom;p.pan=view->positionOffset();
        if(animationPanel)p.animation=animationPanel->settings();return p;
    }
    bool hasUnsavedChanges()const{return importedUnsaved||nativeProjectState(captureProject())!=savedProjectState;}
    void updateDirtyIndicator(){
        const bool dirty=hasUnsavedChanges();if(isWindowModified()!=dirty)setWindowModified(dirty);
    }
    void setProjectIdentity(const QString &path,bool imported,const QString &name={},bool recovered=false,const QString &source={}){
        clearRecovery();
        projectPath=path;importedUnsaved=imported;importName=name;recoveredSource=source;
        savedProjectState=nativeProjectState(captureProject());
        const QString display=path.isEmpty()?(name.isEmpty()?"Untitled":name+(recovered?" (recovered)":" (imported)")):QFileInfo(path).fileName();
        setWindowTitle(Practice::active()?Practice::title({})+"[*]":"RBSB 3D Text Maker • Development " RBSB_VERSION " — "+display+"[*]");
        setWindowModified(imported);
    }
    void applyNativeState(const NativeProject &p){
        // Validation has completed before any live state is changed.
        // Rebuild the rich text from explicit UTF-16 offsets, preserving
        // gaps (newlines), trailing lines, and independent character styling.
        {
            const QSignalBlocker block(edit);
            edit->clear();
            QTextCursor c=edit->textCursor();
            TextStyleRun fallback;fallback.family=p.font.family();fallback.bold=p.font.bold();fallback.italic=p.font.italic();
            int pos=0;
            for(const auto &run:p.geometry.runs){
                if(run.start>pos)c.insertText(p.text.mid(pos,run.start-pos),charFormat(fallback));
                c.insertText(p.text.mid(run.start,run.length),charFormat(run));
                pos=run.start+run.length;
            }
            if(pos<p.text.size())c.insertText(p.text.mid(pos),charFormat(fallback));
            c.movePosition(QTextCursor::End);edit->setTextCursor(c);
            if(p.text.isEmpty())edit->setCurrentCharFormat(charFormat(fallback));
            edit->document()->clearUndoRedoStacks();
        }
        const bool wasText=view->geometry.design.mode==DesignMode::Text;
        view->font=p.font;view->geometry=p.geometry;
        // Updating widgets must not round the saved defaults or accidentally
        // send a selection-scoped edit to the new document.
        {
            const QSignalBlocker a(profiles),b(bevel),c(quality),d(track),e(spacing),f(align);
            profiles->setCurrentIndex(p.geometry.profile);bevel->setValue(qRound(p.geometry.bevelWidth*1000));
            bevelReadout->setText(QString::number(bevel->value(),'f',1));
            quality->setCurrentIndex(int(p.geometry.quality));track->setValue(qRound(p.geometry.tracking));
            spacing->setValue(qRound(p.geometry.lineSpacing));align->setCurrentIndex(int(p.geometry.align));
        }
        view->backdrop=p.backdrop;view->applyLook(p.look);refreshBackground();view->setLighting(p.lighting);syncDesignControls();refreshObjectTarget(wasText&&p.geometry.design.mode!=DesignMode::Text);syncEditingTarget();
        if(animationPanel)animationPanel->setSettings(p.animation);
        view->restoreCamera(p);refreshStyleControls();syncText();refreshAngles();
    }
    void startNewProject(){
        NativeProject p=initialProject;p.text.clear();p.geometry.runs.clear();
        applyNativeState(p);setProjectIdentity(QString(),false);resetHistory();selectInspector(0);edit->setFocus();
    }
    bool saveNativeTo(const QString &path,bool interactive){
        checkpointHistory();
        QString error;
        if(!recovery.saveWithBackup(path,captureProject(),error)){
            qWarning()<<error;
            if(interactive)QMessageBox::warning(this,"Save project failed",error+"\nYour previous saved project has not been replaced.");
            return false;
        }
        setProjectIdentity(QFileInfo(path).absoluteFilePath(),false);
        statusBar()->showMessage("Saved "+QFileInfo(path).fileName(),5000);return true;
    }
    bool saveProject(bool saveAs){
        if(saveAs&&Practice::refused("Save as"))return false;
        if(!saveAs&&!projectPath.isEmpty())return saveNativeTo(projectPath,true);
        if(Practice::active())return saveNativeTo(Practice::workFile("Artwork.rbsb3d"),true);
        QFileDialog dialog(this,"Save editable project",projectPath.isEmpty()?QDir::homePath():QFileInfo(projectPath).absolutePath(),
                           "RBSB 3D Text Maker projects (*.rbsb3d)");
        dialog.setAcceptMode(QFileDialog::AcceptSave);dialog.setFileMode(QFileDialog::AnyFile);dialog.setDefaultSuffix("rbsb3d");
        const auto suggested=!projectPath.isEmpty()?QFileInfo(projectPath).fileName():
            (importName.isEmpty()?QString("Artwork"):importName)+".rbsb3d";
        dialog.selectFile(suggested);
        if(dialog.exec()!=QDialog::Accepted||dialog.selectedFiles().isEmpty())return false;
        return saveNativeTo(dialog.selectedFiles().first(),true);
    }
    bool resolveUnsavedChoice(QMessageBox::StandardButton answer){
        if(answer==QMessageBox::Save)return saveProject(false);
        return answer==QMessageBox::Discard;
    }
    bool maybeSaveChanges(){
        if(Practice::active()||!hasUnsavedChanges())return true; // practice is never kept
        return resolveUnsavedChoice(QMessageBox::warning(this,"Unsaved project",
            "Save changes to the current artwork before continuing?",
            QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save));
    }
    QTextEdit *edit=nullptr;QFontComboBox *fonts;QToolButton *bold,*italic;
    QSpinBox *size,*track,*spacing;QSlider *depth=nullptr,*bevel,*x,*y,*z,*zoom;
    QDoubleSpinBox *angleX=nullptr,*angleY=nullptr,*angleZ=nullptr,*positionX=nullptr,*positionY=nullptr;
    bool viewSync=false;
    QLabel *depthScope=nullptr,*depthReadout=nullptr;
    QPushButton *inheritDepth=nullptr;
    bool depthMixed=false;
    void refreshExtrusionControl(){
        if(!depth||!depthScope||!depthReadout||!inheritDepth)return;
        if(panelTarget()){
            const QSignalBlocker block(depth);depthMixed=false;depth->setMinimum(2);
            depth->setValue(view->geometry.design.thickness);depthReadout->setText(QString::number(depth->value()));
            depthScope->setText("Panel / Frame depth\nIndependent of the lettering and its character selection.");
            inheritDepth->hide();inheritDepth->setEnabled(false);return;
        }
        {const QSignalBlocker block(depth);depth->setMinimum(1);}
        inheritDepth->show();
        const auto cursor=edit->textCursor();
        const int globalDepth=std::clamp(qRound(view->geometry.depth*100),1,100);
        int shown=globalDepth;
        bool first=true;
        depthMixed=false;
        if(cursor.hasSelection()){
            for(const auto &r:view->geometry.runs){
                if(r.start>=cursor.selectionEnd()||r.start+r.length<=cursor.selectionStart())continue;
                const int effectiveDepth=r.part.depth>0?r.part.depth:globalDepth;
                if(first){shown=effectiveDepth;first=false;}
                else if(shown!=effectiveDepth)depthMixed=true;
            }
        }
        auto excerpt=cursor.selectedText().replace(QChar(0x2029),' ').simplified();
        if(excerpt.size()>80)excerpt=excerpt.left(77)+"…";
        depthScope->setText(cursor.hasSelection()
            ? QString("Selected text: %1%2").arg(excerpt,depthMixed?"\nMixed depths — adjust to set a common depth.":"")
            : QString("Artwork default\nApplies to text without its own depth."));
        const QSignalBlocker block(depth);
        depth->setValue(shown);
        depthReadout->setText(depthMixed?"Mixed":QString::number(shown));
        inheritDepth->setEnabled(cursor.hasSelection());
    }
    void editExtrusionDepth(int value){
        if(panelTarget()){
            view->geometry.design.thickness=std::clamp(value,2,100);syncDesignControls();view->rebuild();refreshExtrusionControl();queueHistoryCheckpoint();return;
        }
        if(edit->textCursor().hasSelection()){
            setPartProperty(PART_DEPTH,value);
        }else{
            view->geometry.depth=value/100.f;
            view->rebuild();
            refreshExtrusionControl();
        }
    }
    QDockWidget *dock;QToolBox *toolbox;QToolBar *commands,*typebar,*rail;
    std::vector<QAction*> quick;
    QLabel *partHeading=nullptr;
    QWidget *partSettings=nullptr;
    QSpinBox *partDepth=nullptr,*partWidth=nullptr;
    QComboBox *partProfile=nullptr,*partFinish=nullptr,*partTarget=nullptr;
    QPushButton *partColour=nullptr;
    bool partSync=false;
    PartStyle selectedPart(bool *mixed=nullptr)const{
        if(mixed)*mixed=false;
        const auto cursor=edit->textCursor();PartStyle result;bool first=true;
        if(!cursor.hasSelection())return result;
        for(const auto &r:view->geometry.runs){
            if(r.start>=cursor.selectionEnd()||r.start+r.length<=cursor.selectionStart())continue;
            if(first){result=r.part;first=false;}else if(mixed&&r.part!=result)*mixed=true;
        }
        return result;
    }
    QColor partDisplayColour(const PartStyle &p,int i)const{
        const auto &c=p.colours[size_t(std::clamp(i,0,4))];
        if(c.isValid())return c;
        const auto look=view->look();
        const QColor defaults[]={look.front,look.sides,look.bevel,look.back,look.gradientEnd};
        return defaults[std::clamp(i,0,4)];
    }
    void refreshPartControls(){
        refreshExtrusionControl();
        if(!partSettings||partSync)return;partSync=true;
        const auto selection=edit->textCursor();
        const bool has=selection.hasSelection();bool mixed=false;const auto p=selectedPart(&mixed);
        auto excerpt=selection.selectedText().replace(QChar(0x2029),' ').simplified();
        if(excerpt.size()>80)excerpt=excerpt.left(77)+"…";
        partHeading->setText(!has?"No characters selected":QString("Selected: %1%2").arg(excerpt,mixed?"\nMixed settings — edits apply to the selection.":""));
        partSettings->setEnabled(has);partDepth->setValue(std::max(0,p.depth));partWidth->setValue(p.width);
        partProfile->setCurrentIndex(p.profile+1);partFinish->setCurrentIndex(p.finish+1);
        const int index=std::max(0,partTarget->currentIndex());const auto c=partDisplayColour(p,index);
        partColour->setText((!p.colours[size_t(index)].isValid()?"Inherit · ":"")+c.name().toUpper());
        const bool dark=c.red()*.299+c.green()*.587+c.blue()*.114<130;
        partColour->setStyleSheet(QString("background:%1;color:%2;border:1px solid palette(mid);padding:5px;border-radius:3px;").arg(c.name(),dark?"white":"black"));
        partSync=false;
    }
    void applyPartFormat(const QTextCharFormat &fmt){
        if(partSync||!edit->textCursor().hasSelection())return;
        auto cursor=edit->textCursor();cursor.mergeCharFormat(fmt);edit->setTextCursor(cursor);syncText();
    }
    void setPartProperty(int key,const QVariant &value){QTextCharFormat fmt;fmt.setProperty(key,value);applyPartFormat(fmt);}
    QComboBox *lightSelector=nullptr;
    QCheckBox *lightEnabled=nullptr,*handles=nullptr;
    QPushButton *lightColour=nullptr;
    QSlider *lightPower=nullptr,*lightAzimuth=nullptr,*lightElevation=nullptr,*ambientPower=nullptr;
    QCheckBox *shadowEnabled=nullptr,*shadowBackdrop=nullptr;
    QPushButton *shadowColour=nullptr;
    QSlider *shadowOpacity=nullptr,*shadowSoftness=nullptr,*shadowDistance=nullptr,*shadowAzimuth=nullptr,*shadowElevation=nullptr;
    QCheckBox *reflectionEnabled=nullptr;
    QSlider *reflectionOpacity=nullptr,*reflectionLength=nullptr,*reflectionGap=nullptr,*reflectionFade=nullptr;
    QCheckBox *occlusionEnabled=nullptr;
    QSlider *occlusionStrength=nullptr,*occlusionRadius=nullptr;
    bool bgSync=false;
    QComboBox *bgMode=nullptr,*bgFit=nullptr,*bgPreset=nullptr;
    QPushButton *bgPrimary=nullptr,*bgSecondary=nullptr,*bgLoad=nullptr,*bgRemove=nullptr;
    QSlider *bgAngle=nullptr,*bgCX=nullptr,*bgCY=nullptr,*bgRadius=nullptr,*bgOpacity=nullptr;
    QLabel *bgFile=nullptr;
    QString bgError;
    void refreshBackground(){
        if(!bgMode||bgSync)return;bgSync=true;const auto &b=view->backdrop;
        bgMode->setCurrentIndex(int(b.mode));bgFit->setCurrentIndex(int(b.fit));
        bgAngle->setValue(b.angle);bgCX->setValue(b.centerX);bgCY->setValue(b.centerY);bgRadius->setValue(b.radius);bgOpacity->setValue(b.opacity);
        auto colour=[](QPushButton *button,const QColor &c){
            button->setText(c.name().toUpper());
            button->setStyleSheet(QString("background:%1;color:%2;border:1px solid palette(mid);padding:4px;border-radius:3px;").arg(c.name(),c.lightnessF()>.5?"#101010":"#ffffff"));
        };
        colour(bgPrimary,view->background);colour(bgSecondary,b.secondary);
        const bool linear=b.mode==BackgroundMode::Linear,radial=b.mode==BackgroundMode::Radial,image=b.mode==BackgroundMode::Image;
        bgSecondary->setEnabled(linear||radial);bgAngle->setEnabled(linear);
        for(auto *slider:{bgCX,bgCY,bgRadius})slider->setEnabled(radial);
        bgFit->setEnabled(image);bgOpacity->setEnabled(image);bgRemove->setEnabled(!b.image.image.isNull());
        bgFile->setText(b.image.image.isNull()?"No background image loaded":QString("%1 · %2 × %3").arg(b.image.name).arg(b.image.image.width()).arg(b.image.image.height()));
        bgSync=false;
    }
    bool loadBackgroundFile(const QString &path){
        SurfaceTexture asset;if(!importBackgroundImage(path,asset,bgError))return false;
        checkpointHistory();view->backdrop.image=std::move(asset);view->backdrop.mode=BackgroundMode::Image;
        refreshBackground();view->update();queueHistoryCheckpoint();return true;
    }
    void applyBackgroundPreset(int i){
        struct Preset{const char *first,*second;BackgroundMode mode;int angle,cx,cy,radius;};
        static const Preset presets[]={
            {"#44576e","#06090f",BackgroundMode::Radial,90,50,43,90},
            {"#f4f5f6","#606c80",BackgroundMode::Linear,90,50,50,100},
            {"#fff0d1","#624b3d",BackgroundMode::Radial,90,52,40,110},
            {"#147c99","#07182e",BackgroundMode::Linear,65,50,50,100},
            {"#704b96","#100c23",BackgroundMode::Radial,90,48,42,105},
            {"#d3e8fa","#f9f6ed",BackgroundMode::Linear,90,50,50,100},
            {"#52545c","#111217",BackgroundMode::Radial,90,50,45,95}};
        if(i<1||i>int(sizeof(presets)/sizeof(*presets)))return;
        checkpointHistory();const auto &p=presets[i-1];auto &b=view->backdrop;
        view->background=QColor(p.first);b.secondary=QColor(p.second);b.mode=p.mode;b.angle=p.angle;
        b.centerX=p.cx;b.centerY=p.cy;b.radius=p.radius;refreshBackground();syncColourControls();view->update();queueHistoryCheckpoint();
    }
    bool lightSync=false;
    DirectionalLight &currentLight(){return view->lighting.lights[size_t(std::clamp(view->selectedLight,0,2))];}
    void setLightColour(const QColor &colour){
        if(!colour.isValid())return;
        currentLight().colour=colour.toRgb();currentLight().colour.setAlpha(255);
        refreshLighting();view->refreshLights();
    }
    void refreshLighting(){
        if(!lightSelector||lightSync)return;
        lightSync=true;
        const auto &l=currentLight();
        lightSelector->setCurrentIndex(view->selectedLight);
        lightEnabled->setChecked(l.enabled);lightPower->setValue(qRound(l.intensity*100));
        lightAzimuth->setValue(qRound(l.azimuth));lightElevation->setValue(qRound(l.elevation));
        ambientPower->setValue(qRound(view->lighting.ambient*100));
        const QColor colour=l.colour;
        lightColour->setText(colour.name().toUpper());
        const bool dark=colour.red()*.299+colour.green()*.587+colour.blue()*.114<130;
        lightColour->setStyleSheet(QString("background:%1;color:%2;border:1px solid palette(mid);padding:5px;border-radius:3px;")
            .arg(colour.name(),dark?"white":"black"));
        if(shadowEnabled){
            const auto &sh=view->lighting.shadows;
            shadowEnabled->setChecked(sh.enabled);shadowBackdrop->setChecked(sh.backdrop);
            shadowOpacity->setValue(sh.opacity);shadowSoftness->setValue(sh.softness);shadowDistance->setValue(sh.distance);
            shadowAzimuth->setValue(sh.azimuth);shadowElevation->setValue(sh.elevation);
            shadowColour->setText(sh.colour.name().toUpper());
            shadowColour->setStyleSheet(QString("background:%1;color:%2;border:1px solid palette(mid);padding:5px;border-radius:3px;")
                .arg(sh.colour.name(),sh.colour.lightnessF()>.5?"#101010":"#ffffff"));
            shadowBackdrop->setEnabled(sh.enabled);shadowColour->setEnabled(sh.enabled);
            for(auto *slider:{shadowOpacity,shadowSoftness,shadowAzimuth,shadowElevation})slider->setEnabled(sh.enabled);
            shadowDistance->setEnabled(sh.enabled&&sh.backdrop);
        }
        if(reflectionEnabled){
            const auto &refl=view->lighting.reflection;
            reflectionEnabled->setChecked(refl.enabled);
            reflectionOpacity->setValue(refl.opacity);reflectionLength->setValue(refl.length);
            reflectionGap->setValue(refl.gap);reflectionFade->setValue(refl.fade);
            for(auto *slider:{reflectionOpacity,reflectionLength,reflectionGap,reflectionFade})slider->setEnabled(refl.enabled);
        }
        if(occlusionEnabled){
            const auto &ao=view->lighting.occlusion;
            occlusionEnabled->setChecked(ao.enabled);occlusionStrength->setValue(ao.strength);
            occlusionRadius->setValue(ao.radius);occlusionStrength->setEnabled(ao.enabled);occlusionRadius->setEnabled(ao.enabled);
        }
        lightSync=false;
    }
    QList<QImage> previewCache;
    const QList<QImage> &templatePreviews(const std::function<void(int)> &progress={}){
        if(previewCache.size()==stylePresets().size()&&
           std::none_of(previewCache.cbegin(),previewCache.cend(),[](const QImage &i){return i.isNull();}))return previewCache;
        previewCache.clear();
        RasterOptions opt;opt.size={480,270};opt.meshQuality=int(MeshQuality::High);
        for(const auto &p:stylePresets()){
            const auto preview=view->renderExport(opt,&p);
            if(!preview.error.isEmpty())qWarning()<<"Template preview:"<<p.name<<preview.error;
            previewCache.append(preview.image);if(progress)progress(previewCache.size());
        }
        return previewCache;
    }
    void chooseTemplate(){
        if(!view->ready){QMessageBox::warning(this,"Templates","The graphics engine is not ready.");return;}
        QApplication::setOverrideCursor(Qt::WaitCursor);
        QProgressDialog progress("Rendering template previews…",QString(),0,int(stylePresets().size()),this);
        progress.setCancelButton(nullptr);progress.setWindowModality(Qt::WindowModal);progress.setMinimumDuration(300);
        const auto &previews=templatePreviews([&](int n){progress.setValue(n);});
        progress.reset();progress.hide();
        QApplication::restoreOverrideCursor();
        TemplateGallery gallery(this,previews);
        if(gallery.exec()!=QDialog::Accepted)return;
        applyPreset(gallery.selected(),gallery.textMode());
    }
    void applyPreset(int index,int textMode){
        const auto &presets=stylePresets();
        if(index<0||index>=presets.size()||textMode<0||textMode>2)return;
        const auto &p=presets[index];
        // Applying materials is independent of document contents. Only an
        // explicit text mode replaces the existing text or typeface.
        if(textMode!=0){
            view->font=presetFont(p);
            edit->blockSignals(true);
            if(textMode==2){
                edit->clear();auto cursor=edit->textCursor();
                const auto runs=presetRuns(p);
                if(runs.empty()){
                    TextStyleRun r;r.family=p.family;r.bold=p.bold;r.italic=p.italic;
                    cursor.insertText(p.sample,charFormat(r));
                }else for(const auto &r:runs)cursor.insertText(p.sample.mid(r.start,r.length),charFormat(r));
                edit->setTextCursor(cursor);
            }else{
                auto prev=edit->textCursor(),cursor=prev;cursor.select(QTextCursor::Document);
                QTextCharFormat fmt;fmt.setProperty(FAMILY,p.family);fmt.setFontFamilies({p.family});
                fmt.setFontWeight(p.bold?QFont::Bold:QFont::Normal);fmt.setFontItalic(p.italic);
                cursor.mergeCharFormat(fmt);edit->setTextCursor(prev);
            }
            edit->blockSignals(false);
        }
        // Presets set defaults directly, even if text remains highlighted.
        // Update the text defaults directly; never send a template to the currently selected panel.
        view->geometry.depth=p.depth/100.f;view->geometry.profile=p.profile;view->geometry.bevelWidth=p.width/1000.f;
        if(textMode==2){
            // The sample mode replaces the document layout as well as the
            // text; otherwise a prior extreme tracking or spacing value would
            // make the result different from its preview.
            track->setValue(100);spacing->setValue(p.lineSpacing);align->setCurrentIndex(int(TextAlign::Center));
            quality->setCurrentIndex(int(MeshQuality::High));
            view->geometry.tracking=100;view->geometry.lineSpacing=p.lineSpacing;view->geometry.align=TextAlign::Center;
            view->geometry.quality=MeshQuality::High;
            view->geometry.design=DesignSettings{};view->geometry.lettering=LetteringTransform{};syncDesignControls();refreshObjectTarget();
        }
        view->backdrop=BackgroundSettings{};view->applyLook(p.look);refreshBackground();view->setLighting(p.lighting);syncEditingTarget();
        view->rx=p.angles.x();view->ry=p.angles.y();view->rz=p.angles.z();view->fit();
        refreshStyleControls();syncText();
        statusBar()->showMessage("Template applied: "+p.name,3000);
    }
    void exportModelArtwork(){
        animationPanel->pause();
        ModelExportDialog dialog(this);
        if(dialog.exec()!=QDialog::Accepted)return;
        const auto options=dialog.options();
        auto geometry=view->geometry;geometry.quality=options.quality;
        QString error;ExportModel model;
        {
            QApplication::setOverrideCursor(Qt::WaitCursor);
            bool ok=false;
            try{ok=prepareExportModel(makeTextMesh(view->text,view->font,geometry),geometry,view->look(),options,model,error);}
            catch(const std::bad_alloc&){error="Insufficient memory. Choose a lower mesh quality or simplify the artwork.";}
            QApplication::restoreOverrideCursor();
            if(!ok){QMessageBox::warning(this,"Export 3D model",error);return;}
        }
        const auto dims=model.dimensions;
        QString summary=QString("%1 × %2 × %3 mm · %4 triangles · %5 parts")
            .arg(dims.x(),0,'f',2).arg(dims.y(),0,'f',2).arg(dims.z(),0,'f',2).arg(model.triangles).arg(model.parts.size());
        if(!model.closed()){
            summary+=QString("\n%1 boundary edges, %2 other edge defects. Mesh repair may be needed.").arg(model.openEdges).arg(model.badEdges);
            if(options.format==ModelFormat::ThreeMF){
                QMessageBox::warning(this,"3MF mesh validation",summary+"\n3MF requires closed surfaces. Try a simpler bevel or export OBJ for repair.");return;
            }
        }
        if(options.format==ModelFormat::ThreeMF||options.format==ModelFormat::STL){
            if(model.overlappingPartsPossible)summary+="\nSeparate or intersecting parts may need a boolean union for printing.";
            summary+="\nEdge validation does not establish self-intersection, minimum wall thickness or printability. Check in your slicer.";
        }
        if(QMessageBox::question(this,"Confirm 3D model",summary,QMessageBox::Ok|QMessageBox::Cancel)!=QMessageBox::Ok)return;
        QFileDialog save(this,"Save 3D model",QDir::homePath(),modelFilter(options.format));
        save.setAcceptMode(QFileDialog::AcceptSave);save.setFileMode(QFileDialog::AnyFile);
        save.setDefaultSuffix(modelExtension(options.format));save.selectFile("RBSB-model."+modelExtension(options.format));
        if(!Practice::active()&&(save.exec()!=QDialog::Accepted||save.selectedFiles().isEmpty()))return;
        const auto path=Practice::active()?Practice::workFile("RBSB-model."+modelExtension(options.format)):save.selectedFiles().first();QString sidecar;
        QProgressDialog progress("Writing model…","Cancel",0,0,this);
        progress.setWindowTitle("Export 3D model");progress.setWindowModality(Qt::ApplicationModal);progress.setMinimumDuration(0);progress.show();
        bool ok=false;
        try{ok=writeExportModel(model,options,path,error,[&](const QString &step){
            progress.setLabelText(step);QApplication::processEvents();return !progress.wasCanceled();
        },&sidecar);}catch(const std::bad_alloc&){error="Insufficient memory during model export.";}
        progress.close();
        if(!ok){if(error!="Export cancelled.")QMessageBox::warning(this,"Export 3D model",error);return;}
        statusBar()->showMessage("3D model exported: "+QFileInfo(path).fileName(),6000);
        if(!sidecar.isEmpty())QMessageBox::information(this,"OBJ exported","Keep the companion material file beside the OBJ:\n"+QFileInfo(sidecar).fileName());
    }
    bool renderAnimationTo(const QString &path,const AnimationSettings &settings,const AnimationExportOptions &options,
                           const AnimationExportProgress &progress,QString &error){
        try{
            if(!view->beginAnimationRender(captureProject())){error="The graphics engine is not ready, or an export is already active.";return false;}
            // Freeze the complete clip, then vary only its offscreen pose.
            // Do not move or repaint the live timeline for every output frame.
            struct ReleaseSession {Viewport *viewport;~ReleaseSession(){viewport->endAnimationRender();}} release{view};
            return writeAnimation(path,settings,options,[&](int frame,QString &reason){
                const auto sample=animationSample(settings,frame);
                const auto result=view->renderExport(options.raster,nullptr,0,&sample);
                reason=result.error;return result.image;
            },progress,error);
        }catch(const std::bad_alloc &){
            error="Insufficient memory during animation export. Reduce the export size or mesh quality.";return false;
        }
    }
    void exportAnimation(){
        if(!animationPanel||!view->ready){QMessageBox::warning(this,"Export animation","The graphics engine is not ready.");return;}
        animationDock->show();animationPanel->pause();
        const auto settings=animationPanel->settings();
        if(settings.mode==MotionMode::None){
            QMessageBox::information(this,"Export animation","Choose an animation template or motion in the Animation timeline first.");return;
        }
        AnimationExportDialog dialog(this,settings);if(dialog.exec()!=QDialog::Accepted)return;
        const auto options=dialog.options();QString path;
        if(options.format==AnimationFormat::PNGSequence){
            const auto parent=Practice::active()?QDir::currentPath():QFileDialog::getExistingDirectory(this,"Choose a parent folder for the PNG sequence",QDir::homePath());
            if(parent.isEmpty())return;
            bool accepted=false;
            const auto name=QInputDialog::getText(this,"PNG sequence","New folder name:",QLineEdit::Normal,"RBSB-frames",&accepted).trimmed();
            if(!accepted)return;
            if(name.isEmpty()||name=="."||name==".."||name.contains('/')||name.contains('\\')){
                QMessageBox::warning(this,"Export animation","Enter a simple new folder name.");return;
            }
            path=QDir(parent).filePath(name);
        }else{
            QFileDialog save(this,"Save animation",QDir::homePath(),animationFormatFilter(options.format));
            save.setAcceptMode(QFileDialog::AcceptSave);save.setFileMode(QFileDialog::AnyFile);
            save.setDefaultSuffix(animationExtension(options.format));save.selectFile("RBSB-animation."+animationExtension(options.format));
            if(!Practice::active()&&(save.exec()!=QDialog::Accepted||save.selectedFiles().isEmpty()))return;
            path=Practice::active()?Practice::workFile("RBSB-animation."+animationExtension(options.format)):save.selectedFiles().first();
        }
        QString error;const int count=animationExportFrames(settings);
        QProgressDialog progress("Rendering animation…","Cancel",0,count,this);
        progress.setWindowTitle("Export animation");progress.setWindowModality(Qt::ApplicationModal);
        progress.setMinimumDuration(0);progress.setAutoClose(false);progress.setAutoReset(false);progress.show();
        const bool ok=renderAnimationTo(path,settings,options,[&](int frame,int total,const QString &message){
            progress.setLabelText(QString("%1\nFrame %2 / %3").arg(message).arg(frame).arg(total));
            if(progress.value()!=frame)progress.setValue(frame);
            QApplication::processEvents();return !progress.wasCanceled();
        },error);
        progress.close();
        if(!ok){
            if(error=="Export cancelled.")statusBar()->showMessage("Animation export cancelled; no partial output saved.",5000);
            else QMessageBox::warning(this,"Animation export failed",error.isEmpty()?"Unable to render the animation.":error);
            return;
        }
        statusBar()->showMessage(QString("Exported %1 · %2 frames · %3 FPS").arg(QFileInfo(path).fileName()).arg(count).arg(settings.fps),12000);
    }
    void exportArtwork(){
        // Freeze a displayed animation frame through the modal export dialogs.
        if(animationPanel)animationPanel->pause();
        if(!view->ready){QMessageBox::warning(this,"Export image","The graphics engine is not ready.");return;}
        const qreal dpr=view->devicePixelRatioF();
        RasterExportDialog optionsDialog(this,QSize(qRound(view->width()*dpr),qRound(view->height()*dpr)),view->geometry.quality);
        if(optionsDialog.exec()!=QDialog::Accepted)return;
        const auto options=optionsDialog.options();
        const auto formats=rasterFormats();
        const auto f=std::find_if(formats.cbegin(),formats.cend(),[&](const auto &v){return v.key==options.format;});
        if(f==formats.cend())return;
        QFileDialog save(this,"Save rendered image",QDir::homePath(),f->filter());
        save.setAcceptMode(QFileDialog::AcceptSave);save.setFileMode(QFileDialog::AnyFile);
        save.setDefaultSuffix(f->extension);save.selectFile("RBSB-artwork."+f->extension);
        if(!Practice::active()&&(save.exec()!=QDialog::Accepted||save.selectedFiles().isEmpty()))return;
        const QString path=Practice::active()?Practice::workFile("RBSB-artwork."+f->extension):save.selectedFiles().first();
        QApplication::setOverrideCursor(Qt::WaitCursor);
        auto rendered=view->renderExport(options);
        QString error=rendered.error;
        const bool written=error.isEmpty()&&writeRasterImage(rendered.image,path,options,error);
        QApplication::restoreOverrideCursor();
        if(!written){QMessageBox::warning(this,"Export failed",error.isEmpty()?"Unable to save the image.":error);return;}
        const QStringList names{"Preview","High","Ultra"};
        const QString aa=rendered.samples>1?QString("%1× AA%2").arg(rendered.samples).arg(rendered.tiles>1?" (tiled)":""):"anti-aliasing off";
        statusBar()->showMessage(QString("Exported %1 · %2 × %3 px · %4 · %5")
            .arg(QFileInfo(path).fileName()).arg(options.size.width()).arg(options.size.height()).arg(names.value(int(rendered.quality)),aa),12000);
    }
    void selectInspector(int i){dock->show();toolbox->setCurrentIndex(i);if(i>=0&&i<int(quick.size()))quick[size_t(i)]->setChecked(true);
        if(handles)view->setLightHandles(i==5&&handles->isChecked()&&dock->isVisible());
        if(i==1||i==6)refreshPartControls();}
    static QIcon designIcon(int mode){
        QPixmap pix(48,48);pix.fill(Qt::transparent);QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);
        const QColor ink("#38bfd8");p.setPen(QPen(ink,2.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if(mode){
            if(mode==1||mode==2||mode==3)p.setBrush(QColor("#2b5869"));
            p.drawRoundedRect(QRectF(3,9,42,30),9,9);
            if(mode==2)p.drawLine(8,38,38,38);
            p.setBrush(Qt::NoBrush);
        }
        if(mode==3)p.setPen(QPen(QColor("#b3dae4"),2.5,Qt::DashLine,Qt::RoundCap));
        else if(mode==1)p.setPen(QPen(QColor("#e6f6fa"),2.5,Qt::SolidLine,Qt::RoundCap));
        const qreal x=mode==0?24:23;
        if(mode==0||mode==2||mode==4){
            p.setPen(QPen(QColor("#225b73"),5,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(QPointF(x-7,18),QPointF(x+9,18));p.drawLine(QPointF(x+1,18),QPointF(x+1,33));
            p.setPen(QPen(ink,3,Qt::SolidLine,Qt::RoundCap));
        }
        p.drawLine(QPointF(x-8,16),QPointF(x+8,16));p.drawLine(QPointF(x,16),QPointF(x,31));
        return QIcon(pix);
    }
    static QIcon toolIcon(int i){
        if(i==9)return designIcon(4);
        // Original simple line icons rather than assets from another product.
        QPixmap pix(48,48);pix.fill(Qt::transparent);QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);
        QPen pen(QColor("#38bfd8"),3.2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);p.setPen(pen);
        switch(i){
        case 0:{QFont font("Sans Serif",21,QFont::Bold);p.setFont(font);p.drawText(pix.rect(),Qt::AlignCenter,"T");break;}
        case 1:{QPolygonF cube({QPointF(24,5),{40,14},{40,33},{24,43},{8,33},{8,14},{24,5}});p.drawPolyline(cube);p.drawLine(8,14,24,24);p.drawLine(40,14,24,24);p.drawLine(24,24,24,43);break;}
        case 2:{QPolygonF a({QPointF(5,15),{15,5},{33,5},{43,15},{43,33},{33,43},{15,43},{5,33},{5,15}});p.drawPolyline(a);p.drawRect(15,15,18,18);break;}
        case 3:{p.setBrush(QColor("#38bfd8"));p.drawEllipse(QPointF(17,18),9,9);p.setBrush(QColor("#f3b76c"));p.drawEllipse(QPointF(31,18),9,9);p.setBrush(QColor("#c9a3ed"));p.drawEllipse(QPointF(24,31),9,9);break;}
        case 16:{p.drawPolyline(QPolygonF({QPointF(8,28),{8,40},{40,40},{40,28}}));p.drawLine(24,8,24,30);p.drawPolyline(QPolygonF({QPointF(15,21),{24,30},{33,21}}));break;}
        case 15:{p.drawEllipse(QRectF(5,5,38,38));p.setBrush(QColor("#38bfd8"));p.drawPolygon(QPolygonF({QPointF(19,16),{33,24},{19,32}}));break;}
        case 14:{p.drawRoundedRect(QRectF(5,9,38,30),3,3);p.drawLine(5,18,43,18);p.drawLine(16,9,12,18);p.drawLine(28,9,24,18);p.drawLine(40,9,36,18);p.setBrush(QColor("#38bfd8"));p.drawPolygon(QPolygonF({QPointF(20,23),{30,28.5},{20,34}}));break;}
        case 13:{p.drawRoundedRect(QRectF(6,7,36,34),4,4);p.drawEllipse(QPointF(30,17),5,5);p.drawPolyline(QPolygonF({QPointF(7,33),{18,20},{30,32},{36,25},{42,32}}));break;}
        case 12:{p.drawRoundedRect(QRectF(6,7,36,34),4,4);
            p.setPen(QPen(QColor("#327282"),3,Qt::SolidLine,Qt::RoundCap));
            for(int i=0;i<3;++i)p.drawArc(QRectF(11+i*5,12+i*5,26-i*5,25-i*5),180*16,90*16);
            p.setPen(QPen(QColor("#38bfd8"),3,Qt::SolidLine,Qt::RoundCap));p.drawLine(12,15,12,34);p.drawLine(12,34,34,34);break;}
        case 11:{p.drawLine(5,24,43,24);p.drawRoundedRect(QRectF(10,5,28,14),3,3);
            p.setPen(QPen(QColor("#327282"),3,Qt::DashLine,Qt::RoundCap));p.drawRoundedRect(QRectF(10,29,28,11),3,3);break;}
        case 10:{p.setBrush(QColor("#327282"));p.drawEllipse(QRectF(17,23,27,17));p.setBrush(QColor("#38bfd8"));p.drawEllipse(QRectF(5,8,25,20));break;}
        case 8:{p.drawRect(7,7,34,34);p.drawLine(7,19,41,19);p.drawLine(7,30,41,30);p.drawLine(19,7,19,41);p.drawLine(30,7,30,41);break;}
        case 7:{p.drawEllipse(QRectF(7,7,34,34));p.drawArc(QRectF(10,10,28,28),25*16,145*16);p.drawLine(23,9,23,39);break;}
        case 6:{p.drawRect(8,9,32,30);p.drawLine(16,6,16,42);p.drawLine(32,6,32,42);p.drawLine(4,18,43,18);p.drawLine(4,30,43,30);break;}
        case 5:{p.drawEllipse(QRectF(16,7,16,19));p.drawLine(20,27,20,34);p.drawLine(28,27,28,34);p.drawLine(20,34,28,34);p.drawLine(22,39,26,39);
            p.drawLine(24,1,24,4);p.drawLine(7,12,12,14);p.drawLine(36,14,41,12);p.drawLine(9,29,14,25);p.drawLine(34,25,39,29);break;}
        default:{p.drawEllipse(QRectF(7,7,34,34));p.drawEllipse(QRectF(18,18,12,12));p.drawLine(24,3,24,12);p.drawLine(24,36,24,45);p.drawLine(3,24,12,24);p.drawLine(36,24,45,24);break;}
        }
        return QIcon(pix);
    }
    QComboBox *align,*profiles,*quality,*finishBox;QLabel *effective,*bevelReadout;
    std::array<QToolButton*,5> designButtons{};
    QComboBox *designModeBox=nullptr,*designShapeBox=nullptr,*designFinishBox=nullptr,*designProfile=nullptr;
    QPushButton *browseShapes=nullptr,*svgImport=nullptr,*svgRemove=nullptr,*svgLibraryButton=nullptr;
    QToolButton *svgLibraryRail=nullptr;
    QLabel *svgName=nullptr;QString svgError;
    QSpinBox *letterWidth=nullptr,*letterHeight=nullptr,*letterX=nullptr,*letterY=nullptr,*letterRotation=nullptr;
    QCheckBox *letterLock=nullptr;QPushButton *letterMatchSvg=nullptr,*letterReset=nullptr;
    QGroupBox *svgSizeControls=nullptr;
    QComboBox *svgSizeReference=nullptr;
    QSpinBox *svgWidth=nullptr,*svgHeight=nullptr,*svgPosX=nullptr,*svgPosY=nullptr,*svgRotation=nullptr;
    QCheckBox *svgLock=nullptr;QPushButton *svgSizeReset=nullptr,*svgTransformReset=nullptr;
    bool loadSvgFile(const QString &file){
        SvgShape asset;
        if(!importSvgShape(file,asset,svgError))return false;
        return applySvgAsset(std::move(asset));
    }
    void showSvgLibrary(){
        SvgArtworkGallery gallery(this,view->geometry.design.customShape);
        if(gallery.exec()!=QDialog::Accepted||gallery.selected()<0)return;
        SvgShape asset;
        if(!loadSvgArtwork(gallery.selected(),asset,svgError)||!applySvgAsset(std::move(asset)))
            QMessageBox::warning(this,"SVG artwork library",svgError);
    }
    bool applySvgAsset(SvgShape asset){
        if(!usableSvgShape(asset)){
            svgError="No usable filled outline at all mesh qualities, or the outline is too complex. Simplify the SVG paths.";return false;
        }
        checkpointHistory();auto &d=view->geometry.design;
        d.customShape=std::move(asset);d.useCustomShape=true;
        // Each new artwork begins at its source proportions. Using the
        // shape dropdown to revisit the current SVG keeps its saved sizing.
        d.svgSize=SvgSizeSettings{};
        const bool wasText=d.mode==DesignMode::Text;if(wasText)d.mode=DesignMode::Board;
        syncDesignControls();refreshObjectTarget(wasText);syncEditingTarget();view->rebuild();selectInspector(9);checkpointHistory();
        return true;
    }
    QWidget *objectTargetRow=nullptr;QComboBox *objectTarget=nullptr;
    QSpinBox *designPadding=nullptr,*designThickness=nullptr,*designBorder=nullptr,*designBevel=nullptr;
    QPushButton *designColour=nullptr,*resetPanelColours=nullptr;QLabel *designHint=nullptr;bool designSync=false;
    void syncDesignControls(){
        if(!designModeBox)return;
        designSync=true;const auto &d=view->geometry.design;const int mode=int(d.mode);
        designModeBox->setCurrentIndex(mode);designButtons[size_t(mode)]->setChecked(true);
        const int customIndex=int(DesignShape::Count);
        if(d.customShape.valid()){
            if(designShapeBox->count()==customIndex)designShapeBox->addItem("Custom SVG");
            designShapeBox->setItemIcon(customIndex,svgShapeIcon(d.customShape,palette(),QSize(28,22)));
            svgName->setText(d.customShape.name);svgName->setToolTip(d.customShape.name);
        }else if(designShapeBox->count()>customIndex)designShapeBox->removeItem(customIndex);
        svgName->setVisible(d.customShape.valid());svgRemove->setVisible(d.customShape.valid());
        designShapeBox->setCurrentIndex(d.useCustomShape?customIndex:int(d.shape));designPadding->setValue(d.padding);designThickness->setValue(d.thickness);
        designBorder->setValue(d.borderWidth);designBevel->setValue(d.bevel);designFinishBox->setCurrentIndex(d.finish);designProfile->setCurrentIndex(d.profile);
        const bool panel=d.mode!=DesignMode::Text;
        const auto &letter=view->geometry.lettering;
        letterWidth->setValue(letter.width);letterHeight->setValue(letter.height);letterLock->setChecked(letter.lockOriginal);
        letterX->setValue(letter.offsetX);letterY->setValue(letter.offsetY);letterRotation->setValue(letter.rotation);
        letterMatchSvg->setEnabled(panel&&d.useCustomShape&&d.customShape.valid());
        svgSizeControls->setVisible(panel&&d.useCustomShape&&d.customShape.valid());
        const auto &t=d.svgSize;
        svgSizeReference->setCurrentIndex(t.fixedSize?1:0);
        const int low=t.fixedSize?MinSvgDimension:MinSvgScale,high=t.fixedSize?MaxSvgDimension:MaxSvgScale;
        svgWidth->setRange(low,high);svgHeight->setRange(low,high);
        svgWidth->setValue(t.width);svgHeight->setValue(t.height);svgLock->setChecked(t.lockOriginal);
        svgLock->setText(t.fixedSize?"Lock proportions":"Lock original proportions");
        svgLock->setToolTip(t.fixedSize?"Preserve the current width-to-height ratio while resizing.":"Match height to width to restore the source aspect ratio, then adjust both together.");
        svgPosX->setValue(t.offsetX);svgPosY->setValue(t.offsetY);svgRotation->setValue(t.rotation);
        for(QWidget *field:std::initializer_list<QWidget*>{designShapeBox,browseShapes,designPadding,designThickness,designBevel,designColour,designFinishBox,designProfile})
            field->setEnabled(panel);
        designPadding->setEnabled(panel&&!(d.useCustomShape&&t.fixedSize));
        designPadding->setToolTip(d.useCustomShape&&t.fixedSize?"Fixed artwork size ignores auto-padding. Switch to Relative to SVG to adjust padding.":"Add space around the lettering.");
        designBorder->setEnabled(d.mode==DesignMode::Border);if(resetPanelColours)resetPanelColours->setEnabled(panel);
        designColour->setText(d.colour.name().toUpper());
        designColour->setStyleSheet(QString("QPushButton { background: %1; color: %2; }").arg(d.colour.name(),d.colour.lightness()>128?"#111111":"#ffffff"));
        const QStringList hints{"Free-standing 3D text.","Flat lettering on a solid button.","Raised 3D letters on a solid plaque.",
                                "True holes through the plaque. Letter counters may form separate islands.",
                                "An open 3D frame surrounding free-standing letters."};
        designHint->setText(hints.value(mode)+(d.useCustomShape&&panel?" Resize, move or rotate the SVG independently.":""));designSync=false;
    }
    bool panelTarget()const{return objectTarget&&objectTarget->currentIndex()==1&&view->geometry.design.mode!=DesignMode::Text;}
    void refreshObjectTarget(bool preferPanel=false){
        if(!objectTarget)return;
        const auto mode=view->geometry.design.mode;
        const QSignalBlocker block(objectTarget);
        objectTargetRow->setVisible(mode!=DesignMode::Text);
        objectTarget->setItemText(1,mode==DesignMode::Border?"Frame":"Panel");
        if(mode==DesignMode::Text)objectTarget->setCurrentIndex(0);
        else if(preferPanel)objectTarget->setCurrentIndex(1);
    }
    AdvancedMaterial &editingMaterial(){return panelTarget()?view->geometry.design.advanced:view->advanced;}
    int editingFinish()const{return panelTarget()?view->geometry.design.finish:int(view->finish);}
    // Scope is independent of the surface being edited. The existing object
    // selector determines only Automatic; an explicit scope takes precedence.
    enum class SurfaceScope { Automatic, Selection, LetteringDefaults, All };
    SurfaceScope scopeOf(const QComboBox *box)const{
        return box?SurfaceScope(box->currentIndex()):SurfaceScope::Automatic;
    }
    bool scopePanel(const QComboBox *box)const{return scopeOf(box)==SurfaceScope::Automatic&&panelTarget();}
    bool scopeSelection(const QComboBox *box)const{
        return scopeOf(box)==SurfaceScope::Selection||
            (scopeOf(box)==SurfaceScope::Automatic&&!panelTarget()&&edit->textCursor().hasSelection());
    }
    bool scopeAll(const QComboBox *box)const{return scopeOf(box)==SurfaceScope::All;}
    bool panelExists()const{return view->geometry.design.mode!=DesignMode::Text;}
    QString scopeCaption(const QComboBox *box)const{
        if(scopeAll(box))return panelExists()?"Applies to: All lettering and panel/frame":"Applies to: Every letter";
        if(scopePanel(box))return "Applies to: Panel / frame";
        if(scopeSelection(box)){
            if(!edit->textCursor().hasSelection())return "Select text first.";
            auto selected=edit->textCursor().selectedText().replace(QChar(0x2029),' ').simplified();
            if(selected.size()>45)selected=selected.left(42)+"…";
            return "Selected: "+selected;
        }
        return "Applies to: All lettering defaults";
    }
    QComboBox *colourScope=nullptr;
    QLabel *colourScopeLabel=nullptr;
    static int panelColourIndex(ColourTarget target){
        return target==ColourTarget::GradientEnd?4:target==ColourTarget::Background?-1:
            target==ColourTarget::All?0:int(target);
    }
    static ColourTarget colourSurface(int index){
        return index==4?ColourTarget::GradientEnd:ColourTarget(index);
    }
    QColor editingColour(ColourTarget target){
        if(target==ColourTarget::All)target=ColourTarget::Front;
        const int index=panelColourIndex(target);
        if(index<0)return view->surface(target);
        if(scopePanel(colourScope))return view->geometry.design.surfaceColour(index);
        if(scopeSelection(colourScope)&&edit->textCursor().hasSelection())return partDisplayColour(selectedPart(),index);
        return view->surface(target);
    }
    void syncColourControls(){
        if(!colourInspector||!colourScopeLabel)return;
        const bool selecting=scopeSelection(colourScope),valid=!selecting||edit->textCursor().hasSelection();
        colourScopeLabel->setText(scopeCaption(colourScope));
        colourInspector->setSurfaceEditingEnabled(valid);
        for(int i=0;i<int(ColourTarget::Count);++i){
            const auto target=ColourTarget(i);
            colourInspector->setColour(target,editingColour(target));
        }
    }
    void mergeSurfaceFormat(const QTextCharFormat &fmt,bool all){
        const auto selection=edit->textCursor();auto cursor=selection;
        if(all)cursor.select(QTextCursor::Document);
        if(!cursor.hasSelection())return;
        {
            const QSignalBlocker block(edit);
            cursor.mergeCharFormat(fmt);edit->setTextCursor(selection);
        }
        syncText();
    }
    void setEditingColour(ColourTarget target,const QColor &c){
        if(!c.isValid())return;
        if(target==ColourTarget::Background){view->surface(target)=c;syncColourControls();refreshBackground();return;}
        const bool all=scopeAll(colourScope),selecting=scopeSelection(colourScope),panel=scopePanel(colourScope);
        if(selecting&&!edit->textCursor().hasSelection())return;
        checkpointHistory();
        const int first=target==ColourTarget::All?0:panelColourIndex(target);
        const int last=target==ColourTarget::All?4:first;
        QTextCharFormat fmt;
        for(int i=first;i<=last;++i){
            if(panel||(all&&panelExists()))view->geometry.design.setSurfaceColour(i,c);
            if(!selecting&&!panel)view->surface(colourSurface(i))=c;
            if(selecting||all)fmt.setProperty(PART_COLOUR+i,selecting?c:QColor());
        }
        // All writes the shared colour and clears only the affected
        // per-character colour overrides; other material/texture settings survive.
        if(selecting||all)mergeSurfaceFormat(fmt,all);
        if(panel||(all&&panelExists()))syncDesignControls();
        syncColourControls();refreshPartControls();
    }
    void syncEditingTarget(){
        refreshExtrusionControl();
        {
            const QSignalBlocker a(profiles),b(bevel);
            profiles->setCurrentIndex(panelTarget()?view->geometry.design.profile:view->geometry.profile);
            bevel->setValue(panelTarget()?view->geometry.design.bevel:qRound(view->geometry.bevelWidth*1000));
            bevelReadout->setText(QString::number(bevel->value(),'f',1));
        }
        if(panelTarget())effective->setText(view->geometry.design.profile?
            QString("Applied panel width: %1").arg(view->appliedBevel(true)*1000,0,'f',1):"No panel bevel applied.");
        else effective->setText(view->geometry.profile?QString("Applied width: %1").arg(view->appliedBevel(false)*1000,0,'f',1):"No bevel applied.");
        syncColours();
    }
    void setDesignMode(DesignMode mode,bool openPanel){
        const bool changed=view->geometry.design.mode!=mode;
        if(changed){view->geometry.design.mode=mode;view->rebuild();queueHistoryCheckpoint();}
        syncDesignControls();refreshObjectTarget(changed||openPanel);syncEditingTarget();
        if(openPanel)selectInspector(9);
    }
    QComboBox *textureTarget=nullptr,*texturePresets=nullptr,*textureScope=nullptr;
    QCheckBox *textureEnabled=nullptr,*textureTint=nullptr;
    QLabel *textureThumbnail=nullptr,*textureName=nullptr,*textureScopeLabel=nullptr;
    QPushButton *textureImportButton=nullptr,*textureApplyButton=nullptr,*textureRemoveButton=nullptr,*textureInheritButton=nullptr;
    QSpinBox *textureScale=nullptr,*textureRotation=nullptr,*textureX=nullptr,*textureY=nullptr,*textureBump=nullptr;
    bool textureSync=false;
    QString textureError;
    int textureIndex()const{return std::clamp(textureTarget?textureTarget->currentIndex():0,0,TextureCount-1);}
    bool allTextureSurfaces()const{return textureTarget&&textureTarget->currentIndex()==TextureCount;}
    SurfaceTexture &currentTexture(){auto &set=scopePanel(textureScope)?view->geometry.design.textures:view->textures;return set[size_t(textureIndex())];}
    bool wantsTextureSelection()const{return scopeSelection(textureScope);}
    SurfaceTexture effectiveTexture(const TextStyleRun &run,int index)const{
        const auto &o=run.part.textures[size_t(index)];
        return o.assigned?o.texture:view->textures[size_t(index)];
    }
    SurfaceTexture displayTexture(bool &mixed,bool &haveAny,bool &hasOverride){
        mixed=false;haveAny=false;hasOverride=false;SurfaceTexture t;bool first=true;
        auto visit=[&](const SurfaceTexture &value){
            haveAny|=!value.image.isNull();
            if(first){t=value;first=false;}else{
                mixed|=t!=value;
                if(t.image.isNull()&&!value.image.isNull())t=value;
            }
        };
        const auto sel=edit->textCursor();const bool all=scopeAll(textureScope),selecting=wantsTextureSelection();
        const bool panel=scopePanel(textureScope);
        const int from=allTextureSurfaces()?0:textureIndex(),to=allTextureSurfaces()?TextureCount-1:from;
        for(int index=from;index<=to;++index){
            if(!selecting&&!panel)visit(view->textures[size_t(index)]);
            if(panel||(all&&panelExists()))visit(view->geometry.design.textures[size_t(index)]);
            if(all||selecting)for(const auto &run:view->geometry.runs){
                if(selecting&&(!sel.hasSelection()||run.start>=sel.selectionEnd()||run.start+run.length<=sel.selectionStart()))continue;
                hasOverride|=run.part.textures[size_t(index)].assigned;visit(effectiveTexture(run,index));
            }
        }
        return t;
    }
    void mutateTexture(const std::function<void(SurfaceTexture &)> &fn,bool requireImage=false,bool inherit=false){
        if(textureSync)return;
        const bool all=scopeAll(textureScope),selecting=wantsTextureSelection(),panel=scopePanel(textureScope);
        const auto selection=edit->textCursor();
        if((selecting&&!selection.hasSelection())||(inherit&&!selecting))return;
        const int from=allTextureSurfaces()?0:textureIndex(),to=allTextureSurfaces()?TextureCount-1:from;
        const auto runs=view->geometry.runs;const auto oldDefaults=view->textures;
        checkpointHistory();
        auto mutate=[&](SurfaceTexture &t){if(!requireImage||!t.image.isNull())fn(t);};
        for(int i=from;i<=to;++i){
            if(!selecting&&!panel)mutate(view->textures[size_t(i)]);
            if(panel||(all&&panelExists()))mutate(view->geometry.design.textures[size_t(i)]);
        }
        if(all||selecting){
            // Mutate each existing override independently. All scope updates
            // defaults too, so inherited runs follow without asset duplication.
            // A selected-only edit materializes just the selected surface(s).
            {
                const QSignalBlocker block(edit);
                for(const auto &run:runs){
                    const int start=all?run.start:std::max(run.start,selection.selectionStart());
                    const int end=all?run.start+run.length:std::min(run.start+run.length,selection.selectionEnd());
                    if(end<=start)continue;
                    QTextCharFormat fmt;bool changed=false;
                    for(int i=from;i<=to;++i){
                        const auto &old=run.part.textures[size_t(i)];
                        if(all&&!old.assigned)continue;
                        TextureOverride o;
                        if(!inherit){
                            o.assigned=true;o.texture=old.assigned?old.texture:oldDefaults[size_t(i)];
                            if(requireImage&&o.texture.image.isNull())continue;
                            fn(o.texture);
                            // All-scope edits need no override when the new
                            // texture and mapping exactly match the shared default.
                            if(all&&o.texture==view->textures[size_t(i)])o=TextureOverride{};
                        }
                        if(o==old)continue;
                        changed=true;fmt.setProperty(PART_TEXTURE+i,QVariant::fromValue(o));
                    }
                    if(changed){QTextCursor cursor(edit->document());cursor.setPosition(start);
                        cursor.setPosition(end,QTextCursor::KeepAnchor);cursor.mergeCharFormat(fmt);}
                }
                edit->setTextCursor(selection);
            }
            syncText();
        }else view->update();
        syncTextureControls();queueHistoryCheckpoint();
    }
    void replaceTextureAsset(const SurfaceTexture &asset){
        mutateTexture([&](SurfaceTexture &t){
            t.image=asset.image;t.png=asset.png;t.digest=asset.digest;t.name=asset.name;t.enabled=true;
        });
    }
    bool loadTextureFile(const QString &path){
        if(wantsTextureSelection()&&!edit->textCursor().hasSelection()){textureError="Select the characters first.";return false;}
        SurfaceTexture asset;if(!importSurfaceTexture(path,asset,textureError))return false;
        replaceTextureAsset(asset);return true;
    }
    bool applyTexturePreset(int preset){
        if(wantsTextureSelection()&&!edit->textCursor().hasSelection()){textureError="Select the characters first.";return false;}
        SurfaceTexture asset;if(!makeTexturePreset(preset,asset,textureError))return false;
        replaceTextureAsset(asset);return true;
    }
    void syncTextureControls(){
        if(!textureTarget||!textureTint||!textureScopeLabel)return;
        textureSync=true;bool mixed=false,haveAny=false,hasOverride=false;
        const auto t=displayTexture(mixed,haveAny,hasOverride);
        const bool selecting=wantsTextureSelection(),valid=!selecting||edit->textCursor().hasSelection();
        textureScopeLabel->setText(scopeCaption(textureScope)+(valid&&mixed?" • mixed textures":
            valid&&selecting?(hasOverride?" • independent texture":" • inherits lettering"):""));
        textureEnabled->setChecked(t.enabled);textureEnabled->setEnabled(valid&&haveAny);
        textureTint->setChecked(t.tint);textureTint->setEnabled(valid&&haveAny);
        textureScale->setValue(t.scale);textureRotation->setValue(t.rotation);
        textureX->setValue(t.offsetX);textureY->setValue(t.offsetY);textureBump->setValue(t.bump);
        for(auto *field:{textureScale,textureRotation,textureX,textureY,textureBump})field->setEnabled(valid&&haveAny);
        for(auto *button:{textureImportButton,textureApplyButton,textureRemoveButton})button->setEnabled(valid);
        textureInheritButton->setVisible(selecting);textureInheritButton->setEnabled(valid&&hasOverride);
        if(!t.image.isNull()){
            const auto rotated=t.image.scaled(240,100,Qt::KeepAspectRatio,Qt::SmoothTransformation)
                .transformed(QTransform().rotate(t.rotation),Qt::SmoothTransformation);
            textureThumbnail->setPixmap(QPixmap::fromImage(rotated.scaled(240,100,Qt::KeepAspectRatio,Qt::SmoothTransformation)));
            textureName->setText(QString("%1 — %2 × %3%4").arg(t.name).arg(t.image.width()).arg(t.image.height()).arg(mixed?" (mixed)":""));
        }else{
            textureThumbnail->clear();textureThumbnail->setText(mixed?"Mixed textures":"No texture");
            textureName->clear();
        }
        textureSync=false;
    }
    QComboBox *materialFinishBox=nullptr;
    QSpinBox *materialRoughness=nullptr,*materialGloss=nullptr,*materialMetalness=nullptr,
             *materialReflections=nullptr,*materialTransmission=nullptr;
    QDoubleSpinBox *materialIor=nullptr;
    void syncAdvancedMaterial(){
        if(!materialFinishBox)return;
        const QSignalBlocker a(materialFinishBox),b(materialRoughness),c(materialGloss),
            d(materialMetalness),e(materialReflections),f(materialTransmission),g(materialIor);
        const auto &m=editingMaterial();
        materialFinishBox->setCurrentIndex(editingFinish());materialRoughness->setValue(m.roughness);
        materialGloss->setValue(100-m.roughness);materialMetalness->setValue(m.metalness);
        materialReflections->setValue(m.reflections);materialTransmission->setValue(m.transmission);
        materialIor->setValue(m.ior/100.0);
    }
    ColourInspector *colourInspector=nullptr;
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
    void syncCanvasCursor(){
        if(!edit||!view)return;
        const auto cursor=edit->textCursor();view->setTextCursorRange(cursor.anchor(),cursor.position());
    }
    void syncText(){
        view->text=edit->toPlainText();view->geometry.runs.clear();
        for(auto block=edit->document()->begin();block.isValid();block=block.next()){
            for(auto it=block.begin();!it.atEnd();++it){
                const auto frag=it.fragment();if(!frag.isValid())continue;
                auto fmt=frag.charFormat();TextStyleRun r;
                r.start=frag.position();r.length=frag.length();r.family=fmt.property(FAMILY).toString();
                r.sizePercent=fmt.hasProperty(SIZE)?fmt.property(SIZE).toInt():100;
                r.bold=fmt.fontWeight()>=QFont::Bold;r.italic=fmt.fontItalic();r.part=partFormat(fmt);
                // Ignore editor-only fragmentation (including cleared custom
                // properties). Use the same contiguous runs before and after
                // native project serialization.
                auto &runs=view->geometry.runs;
                if(!runs.empty()){
                    auto &last=runs.back();
                    if(last.start+last.length==r.start&&last.family==r.family&&last.sizePercent==r.sizePercent&&
                       last.bold==r.bold&&last.italic==r.italic&&last.part==r.part){last.length+=r.length;continue;}
                }
                runs.push_back(r);
            }
        }
        view->rebuild();refreshPartControls();syncColourControls();syncTextureControls();syncCanvasCursor();
    }
    void refreshAngles(){
        // Readout rounding must never feed back into the stored camera state.
        if(viewSync)return;
        viewSync=true;
        x->setValue(qRound(view->rx));y->setValue(qRound(view->ry));z->setValue(qRound(view->rz));zoom->setValue(qRound(view->zoom*100));
        angleX->setValue(view->rx);angleY->setValue(view->ry);angleZ->setValue(view->rz);
        positionX->setValue(view->positionOffset().x()*100);positionY->setValue(view->positionOffset().y()*100);
        viewSync=false;
    }
    void syncColours(){
        const QSignalBlocker blocker(finishBox);finishBox->setCurrentIndex(editingFinish());
        syncAdvancedMaterial();
        syncTextureControls();
        syncColourControls();refreshBackground();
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
// Prefer native PNG sizes to guarantee sharp branding without relying on an
// optional Qt SVG image plugin or the user's desktop icon theme.
static const int appIconSizes[]={16,22,24,32,48,64,128,256,512};
static QIcon brandedAppIcon(){
    QIcon icon;
    for(int size:appIconSizes)
        icon.addFile(QString(":/app-icons/%1.png").arg(size),QSize(size,size));
    return icon;
}
static int appIconTest(){
    const auto icon=QApplication::windowIcon();
    if(icon.isNull()||QGuiApplication::desktopFileName()!="rbsb-3d-maker")return 1;
    QWidget sample; // Top-level windows inherit the application icon.
    const auto windowIcon=sample.windowIcon();
    for(int size:appIconSizes){
        const QSize requested(size,size);
        if(!icon.availableSizes().contains(requested))return 2;
        const auto pix=windowIcon.pixmap(requested);
        if(pix.isNull()||pix.size()!=requested||!pix.hasAlphaChannel())return 3;
        const auto image=pix.toImage();
        if(qAlpha(image.pixel(0,0))!=0||qAlpha(image.pixel(size/2,size/3))<200)return 4;
    }
    qInfo()<<"Branded application icon: all nine native sizes, desktop identity and window inheritance passed";
    return 0;
}
static int reportNotResponding(int argc,char **argv){
    {
        QApplication app(argc,argv);QGuiApplication::setDesktopFileName("rbsb-3d-maker");QApplication::setWindowIcon(brandedAppIcon());
        QMessageBox box(QMessageBox::Warning,"RBSB 3D Text Maker is not responding","RBSB 3D Text Maker is already open, but it is not answering.");
        box.setInformativeText("It may still be starting or finishing a long task, so wait a moment and try again. If it stays frozen, end it with System Monitor and start it again. Unsaved work is then offered from its last recovery copy, when there is one.");
        auto *again=box.addButton("Try again",QMessageBox::AcceptRole);box.addButton(QMessageBox::Close);box.setDefaultButton(again);box.exec();
        if(box.clickedButton()!=again)return 5;
    }
    // Start over, so that graphics choices are made before Qt is loaded.
    ::execv("/proc/self/exe",argv);return 5;
}
static int runPractice(QApplication &app){
    const auto args=app.arguments();const auto *lesson=findLesson(args.value(3));bool number=false;const int step=args.value(4).toInt(&number);
    if(!lesson||!number||step<0||step>=lesson->steps.size())return 3;
    Practice::setTitle(lesson->title);app.setStyle(QStyleFactory::create("Fusion"));Window::applyTheme(args.contains("light"));
    // Qt closes the program when a window finds no 3D graphics, so try them first.
    {QOpenGLContext trial;trial.setFormat(QSurfaceFormat::defaultFormat());
        if(!trial.create()){Practice::send({Practice::Message::Failed,lesson->id,noGraphics,0,false});return 3;}}
    Window w;w.show();int result=0;
    if(const int i=int(args.indexOf("--lesson-walk"));i>0)w.lessonStarted=[&,i](LessonGuide &g){QTimer::singleShot(200,&app,[&,i]{result=checkLesson(g,args.value(i+1),args.value(i+2))?0:45;app.exit(result);});};
    QTimer::singleShot(650,&w,[&]{if(!w.startPractice(*lesson,step,args.contains("assisted"),!args.contains("manual")))app.exit(3);});
    const int ended=app.exec();return result?result:ended; // closing the Studio ends with 0
}
int main(int argc,char **argv){
    // Before anything reads settings or writes a file.
    if(argc>1&&qstrcmp(argv[1],"--practice")==0){
        QString error;if(argc<5||!Practice::enter(QString::fromLocal8Bit(argv[2]),error)){std::fprintf(stderr,"%s\n",argc<5?"--practice needs a folder, a lesson and a step.":qPrintable(error));return 3;}
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs); // a lesson can only explain the program's own windows
    }
    bool probe=false,testSession=false,advancedWorker=false,advancedSmoke=false;
    for(int i=1;i<argc;++i){
        const QString a=QString::fromLocal8Bit(argv[i]);
        if(a=="--graphics-probe")probe=true;
        if(a=="--advanced-benchmark-worker"||a=="--advanced-benchmark-worker-smoke"){advancedWorker=true;advancedSmoke=a.endsWith("-smoke");}
        if(a=="--practice"||a.endsWith("-test")||a=="--smoke"||a.endsWith("-smoke")||a.startsWith("--recovery-"))testSession=true;
    }
    SingleInstance instance;auto claim=SingleInstance::Claim::Unavailable;
    if(QString file;SingleInstance::applies(argc,argv,file))claim=instance.claim(file);
    if(claim==SingleInstance::Claim::Delivered)return 0;
    if(claim==SingleInstance::Claim::NotResponding)return reportNotResponding(argc,argv);
    if(!probe&&!advancedWorker)prepareGraphicsLaunch(QString::fromLocal8Bit(argv[0]),testSession);
    QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);format.setStencilBufferSize(8);format.setSamples(4);QSurfaceFormat::setDefaultFormat(format);
    Application app(argc,argv);
    if(probe)return graphicsProbe();
    if(advancedWorker)return runAdvancedWorker(advancedSmoke);
    QGuiApplication::setDesktopFileName("rbsb-3d-maker");
    QApplication::setWindowIcon(brandedAppIcon());
    if(Practice::active())return runPractice(app);
    if(app.arguments().contains("--app-icon-test"))return appIconTest();
    if(app.arguments().contains("--graphics-benchmark-test"))return graphicsBenchmarkTest();
    if(app.arguments().contains("--graphics-policy-test"))return graphicsPolicyTest();
    app.setStyle(QStyleFactory::create("Fusion"));Window::applyTheme(false);
    if(app.arguments().contains("--model-export-test")){
        const int i=app.arguments().indexOf("--model-export-test");
        auto folder=app.arguments().value(i+1);if(folder.startsWith("--"))folder.clear();
        return modelExportTest(folder,app.arguments().contains("--require-blender"));
    }
    if(app.arguments().contains("--help-test")){const int i=app.arguments().indexOf("--help-test");return HelpCenter::selfTest(app.arguments().value(i+1));}
    if(app.arguments().contains("--geometry-test"))return geometryTest();
    if(app.arguments().contains("--design-test"))return designTest();
    if(app.arguments().contains("--svg-test"))return svgShapeTest()||svgGeometryTest();
    if(app.arguments().contains("--svg-library-test"))return svgLibraryTest();
    if(app.arguments().contains("--animation-test"))return animationTest();
    if(app.arguments().contains("--animation-colour-test"))return animationColourTest();
    if(app.arguments().contains("--production-test"))return productionTest();
    if(app.arguments().contains("--timeline-test"))return timelineTest();
    if(app.arguments().contains("--camera-test"))return cameraMathTest();
    if(app.arguments().contains("--bevel-test"))return bevelTest();
    if(app.arguments().contains("--typography-test"))return typographyTest();
    if(app.arguments().contains("--smooth-test"))return smoothTest();
    if(app.arguments().contains("--part-test"))return partTest();
    if(app.arguments().contains("--project-test"))return nativeProjectTest();
    if(app.arguments().contains("--texture-test"))return textureTest();
    if(const int i=int(app.arguments().indexOf("--production-first-save"));i>=0)
        return ProductionRecovery::firstSaveTest(app.arguments().value(i+1),app.arguments().value(i+2),app.arguments().value(i+3),app.arguments().value(i+4));
    if(app.arguments().contains("--production-recovery-test"))return ProductionRecovery::selfTest();
    if(app.arguments().contains("--single-instance-test"))return SingleInstance::selfTest();
    if(app.arguments().contains("--practice-test"))return Practice::selfTest();
    if(app.arguments().contains("--lesson-test"))return lessonTest();
    if(app.arguments().contains("--recovery-store-test"))return RecoveryStore::selfTest();
    const auto args=app.arguments();
    QTemporaryDir temporaryProtection;
    QString protectionRoot;
    for(const auto &arg:args)if(arg=="--smoke"||arg.endsWith("-smoke"))protectionRoot=temporaryProtection.path();
    for(const char *flag:{"--recovery-production-fixture","--recovery-production-after","--recovery-production-full","--recovery-production-interrupt","--recovery-production-interrupted"})if(args.contains(flag))protectionRoot=args.value(args.indexOf(flag)+1);
    if(args.contains("--recovery-crash-fixture"))protectionRoot=args.value(args.indexOf("--recovery-crash-fixture")+1);
    if(args.contains("--recovery-after-crash"))protectionRoot=args.value(args.indexOf("--recovery-after-crash")+1);
    // Give up the place after the window has gone, but before Qt itself.
    struct Place{SingleInstance &held;~Place(){held.stop();}} place{instance};
    Window w(protectionRoot);
    if(claim==SingleInstance::Claim::Owner)instance.listen([&](LaunchRequest request){w.receiveLaunch(std::move(request));});
    if(args.contains("--open-project")){const int i=args.indexOf("--open-project");if(i+1>=args.size()||!w.openNative(args.at(i+1),false))return 4;}
    // Desktop/file-manager association invokes the binary with a single path.
    if(args.size()==2&&args.at(1).endsWith(".rbsb3d",Qt::CaseInsensitive)&&!w.openNative(args.at(1),true))return 4;
    w.show();
    // Files from other launches wait until the start-up recovery offer is over.
    if(args.size()==1)QTimer::singleShot(650,&w,[&]{w.offerRecovery();w.acceptLaunches();w.offerLesson();});
    else QTimer::singleShot(0,&w,[&]{w.acceptLaunches();});
    if(claim==SingleInstance::Claim::Owner)QTimer::singleShot(3000,&w,[]{Practice::cleanUp();});
    if(args.contains("--advanced-benchmark-smoke")){
        const int i=args.indexOf("--advanced-benchmark-smoke");
        QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkAdvancedGraphicsWorkspace(args.value(i+1),args.contains("--full"))?0:38);});
    }
    if(args.contains("--graphics-smoke")){
        const int i=args.indexOf("--graphics-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkGraphicsWorkspace(args.value(i+1))?0:37);});
    }
    if(args.contains("--performance-smoke")){
        const int i=args.indexOf("--performance-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkPerformanceWorkspace(args.value(i+1))?0:36);});
    }
    if(args.contains("--recovery-smoke")){
        const int i=args.indexOf("--recovery-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkRecoveryWorkspace(args.value(i+1))?0:33);});
    }
    const auto recoveryCheck=[&](const char *flag,auto check){
        const int i=args.indexOf(flag);if(i<0)return;
        // The last argument is the folder or file; crash checks name their root first.
        QTimer::singleShot(650,&app,[&,i,check]{app.exit(check(w.productionHooks(),args.value(i+(args.at(i).startsWith("--recovery-")?2:1)))?0:44);});
    };
    recoveryCheck("--production-recovery-smoke",checkProductionRecovery);
    recoveryCheck("--production-large-smoke",checkLargeProductionRecovery);
    recoveryCheck("--production-speed-smoke",checkProductionSpeed);
    recoveryCheck("--production-save-smoke",checkProductionSaving);
    recoveryCheck("--production-history-smoke",checkProductionHistory);
    recoveryCheck("--production-workspace-smoke",checkStudioWorkspace);
    recoveryCheck("--production-commands-smoke",checkStudioPlaybackCommands);
    recoveryCheck("--production-keyframes-smoke",checkStudioKeyframes);
    recoveryCheck("--production-keyframes-playback-smoke",checkStudioKeyframesMoving);
    recoveryCheck("--recovery-production-interrupt",runInterruptedSave);
    recoveryCheck("--recovery-production-interrupted",checkAfterInterruptedSave);
    recoveryCheck("--recovery-production-fixture",runProductionCrashFixture);
    recoveryCheck("--recovery-production-after",checkProductionAfterCrash);
    recoveryCheck("--recovery-production-full",checkProductionDiskFull);
    if(args.contains("--recovery-crash-fixture")){
        const int i=args.indexOf("--recovery-crash-fixture");
        QTimer::singleShot(650,&app,[&,i]{if(!w.createCrashFixture(args.value(i+2)))app.exit(34);});
    }
    if(args.contains("--recovery-after-crash")){
        const int i=args.indexOf("--recovery-after-crash");
        QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkAfterCrash(args.value(i+2),args.value(i+3))?0:35);});
    }
    if(args.contains("--help-smoke")){
        const int i=args.indexOf("--help-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkHelpWorkspace(args.value(i+1))?0:32);});
    }
    if(args.contains("--camera-smoke")){
        const int i=args.indexOf("--camera-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkCameraWorkspace(args.value(i+1),args.value(i+2),args.value(i+3))?0:11);});
    }
    if(args.contains("--export-smoke")){
        const int i=args.indexOf("--export-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkExportWorkspace(args.value(i+1))?0:10);});
    }
    if(args.contains("--text-cursor-smoke")){
        const int i=args.indexOf("--text-cursor-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkTextCursorWorkspace(args.value(i+1))?0:24);});
    }
    if(args.contains("--surface-scope-smoke")){
        const int i=args.indexOf("--surface-scope-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkSurfaceScopeWorkspace(args.value(i+1))?0:23);});
    }
    if(args.contains("--selected-texture-smoke")){
        const int i=args.indexOf("--selected-texture-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkSelectedTextureWorkspace(args.value(i+1))?0:22);});
    }
    if(args.contains("--texture-smoke")){
        const int i=args.indexOf("--texture-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkTextureWorkspace(args.value(i+1))?0:18);});
    }
    if(args.contains("--material-smoke")){
        const int i=args.indexOf("--material-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkMaterialWorkspace(args.value(i+1))?0:17);});
    }
    if(args.contains("--shadow-smoke")){
        const int i=args.indexOf("--shadow-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkShadowWorkspace(args.value(i+1))?0:21);});
    }
    if(args.contains("--production-smoke")){
        const int i=args.indexOf("--production-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkProductionWorkspace(args.value(i+1))?0:41);});return app.exec();
    }
    if(args.contains("--timeline-smoke")){
        const int i=args.indexOf("--timeline-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkTimelineWorkspace(args.value(i+1))?0:40);});return app.exec();
    }
    if(args.contains("--animation-studio-smoke")){
        const int i=args.indexOf("--animation-studio-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkAnimationStudioWorkspace(args.value(i+1))?0:39);});
        return app.exec();
    }
    if(args.contains("--animation-export-smoke")){
        const int i=args.indexOf("--animation-export-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkAnimationExportWorkspace(args.value(i+1))?0:31);});
    }else if(args.contains("--animation-smoke")){
        const int i=args.indexOf("--animation-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkAnimationWorkspace(args.value(i+1))?0:29);});
        return app.exec();
    }
    if(args.contains("--interface-smoke")){
        const int i=args.indexOf("--interface-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkInterface(args.value(i+1))?0:43);});
        return app.exec();
    }
    if(args.contains("--lettering-smoke")){
        const int i=args.indexOf("--lettering-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkLetteringWorkspace(args.value(i+1))?0:42);});
        return app.exec();
    }
    if(args.contains("--svg-sizing-smoke")){
        const int i=args.indexOf("--svg-sizing-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkSvgSizingWorkspace(args.value(i+1))?0:30);});
        return app.exec();
    }
    if(args.contains("--svg-smoke")){
        const int i=args.indexOf("--svg-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkSvgWorkspace(args.value(i+1))?0:28);});
        return app.exec();
    }
    if(args.contains("--background-smoke")){
        const int i=args.indexOf("--background-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkBackgroundWorkspace(args.value(i+1))?0:27);});
    }else if(args.contains("--occlusion-smoke")){
        const int i=args.indexOf("--occlusion-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkOcclusionWorkspace(args.value(i+1))?0:26);});
    }
    if(args.contains("--reflection-smoke")){
        const int i=args.indexOf("--reflection-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkReflectionWorkspace(args.value(i+1))?0:25);});
    }
    if(args.contains("--lighting-smoke")){
        const int i=args.indexOf("--lighting-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkLightingWorkspace(args.value(i+1))?0:14);});
    }
    if(args.contains("--design-smoke")){
        const int i=args.indexOf("--design-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkDesignWorkspace(args.value(i+1))?0:20);});
    }
    if(args.contains("--undo-smoke")){
        const int i=args.indexOf("--undo-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkUndoWorkspace(args.value(i+1))?0:19);});
    }
    if(args.contains("--project-smoke")){
        const int i=args.indexOf("--project-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkProjectWorkspace(args.value(i+1))?0:16);});
    }
    if(args.contains("--part-smoke")){
        const int i=args.indexOf("--part-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkPartWorkspace(args.value(i+1))?0:15);});
    }
    if(args.contains("--template-smoke")){
        const int i=args.indexOf("--template-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkTemplateWorkspace(args.value(i+1))?0:13);});
    }
    if(args.contains("--bevel-control-smoke")){
        const int i=args.indexOf("--bevel-control-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkBevelControls(args.value(i+1))?0:12);});
    }
    if(args.contains("--tip-smoke")){
        const int i=args.indexOf("--tip-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkTipWorkspace(args.value(i+1),args.value(i+2))?0:9);});
    }
    if(args.contains("--smooth-smoke")){
        const int i=args.indexOf("--smooth-smoke");QTimer::singleShot(650,&app,[&,i]{app.exit(w.checkSmoothWorkspace(args.value(i+1),args.value(i+2))?0:8);});
    }
    if(args.contains("--colour-smoke")){
        const int i=args.indexOf("--colour-smoke");QTimer::singleShot(600,&app,[&,i]{app.exit(w.checkColourWorkspace(args.value(i+1))?0:7);});
    }
    if(args.contains("--layout-smoke")){
        const int i=args.indexOf("--layout-smoke");QTimer::singleShot(500,&app,[&,i]{app.exit(w.checkLayout(args.value(i+1),args.value(i+2))?0:5);});
    }
    if(args.contains("--smoke")){
        const auto idx=args.indexOf("--smoke");
        QTimer::singleShot(1200,&app,[&,idx]{
            auto *v=w.view;
            if(!v->ready){qCritical()<<v->failure;app.exit(1);return;}
            auto im=v->grabFramebuffer();
            int visible=0,minX=im.width(),minY=im.height(),maxX=-1,maxY=-1;
            for(int y=0;y<im.height();y+=3)for(int x=0;x<im.width();x+=3){
                auto p=im.pixelColor(x,y);auto bg=v->background;
                if(std::abs(p.red()-bg.red())+std::abs(p.green()-bg.green())+std::abs(p.blue()-bg.blue())>55){
                    ++visible;minX=std::min(minX,x);maxX=std::max(maxX,x);minY=std::min(minY,y);maxY=std::max(maxY,y);
                }
            }
            if(im.isNull()||visible<50){qCritical()<<"No rendered geometry";app.exit(2);return;}
            if((maxX-minX)<im.width()*.55&&(maxY-minY)<im.height()*.55){qCritical()<<"Artwork did not fill the preview";app.exit(6);return;}
            if(idx+1<args.size()&&!w.grab().save(args.at(idx+1))){app.exit(3);return;}
            qInfo()<<"OpenGL preview smoke passed; visible samples:"<<visible;app.exit(0);
        });
    }
    return app.exec();
}
#include "main.moc"

