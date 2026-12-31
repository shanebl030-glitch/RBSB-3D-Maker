#include "production_editor.h"
#include "timeline_editor.h"
#include <QtWidgets>
#include <QElapsedTimer>
#include <QCloseEvent>
#include <QShortcut>
#include <QDebug>
#include <array>
#include <functional>

namespace {
class Studio final:public QDialog {
    Production model;
    NativeProject initial;
    ProductionSceneRenderer render;
    QVector<Production> undoStack,redoStack;
    QByteArray saved;
    QString path;
    QListWidget *scenes,*layers;
    QLabel *preview,*status,*frameLabel;
    QSlider *scrub;
    QSpinBox *duration,*transitionDuration,*fps,*speed,*zoom;
    QComboBox *transition;
    QCheckBox *visible,*locked,*loop,*shadows,*reflection,*ao;
    QLineEdit *sceneName,*layerName;
    QWidget *layerInspector;
    QPushButton *undo,*redo,*play,*exportButton;
    QTimer timer,refreshTimer;
    QElapsedTimer elapsed;
    int selectedScene=0,selectedLayer=0,frame=0,origin=0;
    bool syncing=false,playing=false,whole=false,exporting=false;
    std::array<QSpinBox*,9> transform{};
    std::array<QSpinBox*,3> camera{};
    ProductionScene &scene(){return model.scenes[selectedScene];}
    ProductionLayer *layer(){return selectedLayer>=0&&selectedLayer<scene().layers.size()?&scene().layers[selectedLayer]:nullptr;}
    QPushButton *button(const QString &title,QBoxLayout *layout,std::function<void()> fn,const QString &name={}){
        auto *b=new QPushButton(title);if(!name.isEmpty())b->setObjectName(name);layout->addWidget(b);connect(b,&QPushButton::clicked,this,std::move(fn));return b;
    }
    QSpinBox *spin(QFormLayout *f,const QString &label,int lo,int hi,const QString &suffix={}){
        auto *b=new QSpinBox;b->setRange(lo,hi);b->setSuffix(suffix);b->setKeyboardTracking(false);f->addRow(label,b);return b;
    }
    void warn(const QString &error){QMessageBox::warning(this,"Production Studio",error);}
    void pause(){playing=false;timer.stop();play->setText("Play");}
    void checkpoint(){
        pause();undoStack.append(model);if(undoStack.size()>20)undoStack.removeFirst();redoStack.clear();
    }
    void change(std::function<void()> fn,bool rebuild=false,bool refresh=true){
        if(syncing||exporting)return;checkpoint();fn();if(rebuild)scene().touch();whole=false;if(refresh)sync();else queuePreview();
    }
    void layerChange(std::function<void(ProductionLayer&)> fn,bool rebuild=false){
        auto *l=layer();if(!l||l->locked)return;
        change([&]{fn(*layer());},rebuild);
    }
    void history(bool backwards){
        auto &from=backwards?undoStack:redoStack;auto &to=backwards?redoStack:undoStack;
        if(from.isEmpty())return;pause();to.append(model);model=from.takeLast();whole=false;sync();
    }
    void queuePreview(){if(!exporting)refreshTimer.start(25);}
    void sync(){
        syncing=true;selectedScene=qBound(0,selectedScene,int(model.scenes.size())-1);
        auto &s=scene();selectedLayer=qBound(-1,selectedLayer,int(s.layers.size())-1);
        scenes->clear();for(int i=0;i<model.scenes.size();++i)scenes->addItem(QString("%1. %2").arg(i+1).arg(model.scenes[i].name));
        scenes->setCurrentRow(selectedScene);layers->clear();
        for(const auto &l:s.layers)layers->addItem((l.visible?QString():QString("[Hidden] "))+(l.locked?QString("[Locked] "):QString())+l.name);
        layers->setCurrentRow(selectedLayer);sceneName->setText(s.name);duration->setValue(s.durationMs);transition->setCurrentIndex(int(s.transition));transitionDuration->setValue(s.transitionMs);
        transitionDuration->setEnabled(s.transition!=SceneTransition::Cut&&selectedScene+1<model.scenes.size());
        fps->setValue(model.fps);zoom->setValue(qRound(s.environment.zoom*100));
        for(int i=0;i<3;++i)camera[size_t(i)]->setValue(qRound(s.environment.angles[i]));
        shadows->setChecked(s.environment.lighting.shadows.enabled);reflection->setChecked(s.environment.lighting.reflection.enabled);ao->setChecked(s.environment.lighting.occlusion.enabled);
        const auto *l=layer();layerInspector->setEnabled(l&&!l->locked);visible->setEnabled(l);locked->setEnabled(l);visible->setChecked(l&&l->visible);locked->setChecked(l&&l->locked);
        layerName->setText(l?l->name:QString());const auto t=l?l->transform:ObjectTransform{};
        const int values[]={t.x,t.y,t.z,t.width,t.height,t.depth,t.rx,t.ry,t.rz};for(int i=0;i<9;++i)transform[size_t(i)]->setValue(values[i]);
        undo->setEnabled(!undoStack.isEmpty());redo->setEnabled(!redoStack.isEmpty());
        scrub->setRange(0,std::max(0,productionFrameCount(model)-1));frame=qBound(0,frame,scrub->maximum());scrub->setValue(frame);
        setWindowTitle("Production Studio — "+(path.isEmpty()?QString("Untitled"):QFileInfo(path).fileName())+(dirty()?" *":""));
        syncing=false;queuePreview();
    }
    bool dirty()const{return encodeProduction(model)!=saved;}
    void display(){
        if(exporting)return;
        RasterOptions opt;opt.size={640,360};opt.meshQuality=int(MeshQuality::Preview);
        QString error;const auto image=whole?renderProductionFrame(model,frame,opt,render,error):render(scene(),0,opt,error);
        if(image.isNull()){preview->setPixmap(QPixmap{});preview->setText(error.isEmpty()?"Preview unavailable":error);pause();}
        else{preview->setText({});preview->setPixmap(QPixmap::fromImage(image).scaled(preview->size(),Qt::KeepAspectRatio,Qt::SmoothTransformation));}
        const auto pos=productionPosition(model,frame);frameLabel->setText(whole?QString("Frame %1 / %2 · %3").arg(frame+1).arg(productionFrameCount(model)).arg(model.scenes[pos.first].name):QString("Editing %1 · Fast preview").arg(scene().name));
        status->setText(QString("%1 scenes · %2 layers in scene · %3 s").arg(model.scenes.size()).arg(scene().layers.size()).arg(double(productionFrameCount(model))/model.fps,0,'f',2));
    }
    void appendLayer(NativeProject art,QString name,bool subtitle=false){
        if(scene().layers.size()>=ProductionMaxLayers){warn("A scene can contain up to 12 layers.");return;}
        change([&]{ProductionLayer l;l.art=std::move(art);l.name=name.left(128);if(subtitle&&!scene().layers.isEmpty()){l.transform.y=-55;l.transform.width=65;l.transform.height=65;}scene().layers.append(l);selectedLayer=int(scene().layers.size())-1;},true);
    }
    void newScene(bool duplicate){
        if(model.scenes.size()>=ProductionMaxScenes){warn("A production can contain up to 8 scenes.");return;}
        int total=0;for(const auto &s:model.scenes)total+=s.durationMs;
        const int ms=duplicate?scene().durationMs:4000;if(total+ms>ProductionMaxDurationMs){warn("Combined scene duration is limited to 60 seconds.");return;}
        change([&]{auto s=duplicate?scene():newProductionScene(initial,QString("Scene %1").arg(model.scenes.size()+1));
            if(duplicate)s.name=(s.name+" copy").left(128);s.id=QUuid::createUuid();s.touch();
            model.scenes.insert(selectedScene+1,s);++selectedScene;selectedLayer=s.layers.isEmpty()?-1:0;
        });
    }
    void saveLayer(){
        if(!layer())return;auto target=QFileDialog::getSaveFileName(this,"Save editable artwork",QDir::home().filePath("Layer.rbsb3d"),"RBSB artwork (*.rbsb3d)");if(target.isEmpty())return;
        if(!target.endsWith(".rbsb3d",Qt::CaseInsensitive))target+=".rbsb3d";QString error;if(!writeNativeProject(target,layer()->art,error))warn(error);
    }
    bool save(bool choose=false){
        pause();QString file=path;
        if(choose||file.isEmpty())file=QFileDialog::getSaveFileName(this,"Save production",path.isEmpty()?QDir::home().filePath("Production.rbsbshow"):path,"RBSB production (*.rbsbshow)");
        if(file.isEmpty())return false;if(!file.endsWith(".rbsbshow",Qt::CaseInsensitive))file+=".rbsbshow";
        QString error;if(!saveProduction(file,model,error)){warn(error);return false;}
        saved=encodeProduction(model);path=file;sync();return true;
    }
    bool discard(){
        pause();if(!dirty())return true;
        switch(QMessageBox::question(this,"Unsaved production","Save changes to this production?",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save)){
            case QMessageBox::Save:return save();case QMessageBox::Discard:return true;default:return false;
        }
    }
    void load(){
        if(!discard())return;const auto name=QFileDialog::getOpenFileName(this,"Open production",path,"RBSB production (*.rbsbshow)");if(name.isEmpty())return;
        Production p;QString error;if(!loadProduction(name,p,error)){warn(error);return;}
        model=std::move(p);path=name;saved=encodeProduction(model);undoStack.clear();redoStack.clear();selectedScene=selectedLayer=frame=0;whole=false;sync();
    }
    void motion(bool sceneMotion,bool timeline){
        pause();if(!sceneMotion&&(!layer()||layer()->locked))return;
        auto a=sceneMotion?scene().environment.animation:layer()->art.animation;
        if(timeline){
            TimelineTargets targets;
            if(sceneMotion)targets.allowed={TrackTarget::Artwork,TrackTarget::Camera,TrackTarget::Light};
            else{const auto &art=layer()->art;auto options=art.geometry;options.quality=MeshQuality::Preview;
                targets=makeTextMesh(art.text,art.font,options,false,MotionScope::Character).timelineTargets;
                targets.allowed={TrackTarget::Artwork,TrackTarget::Lettering,TrackTarget::Support,TrackTarget::Character,TrackTarget::Word,TrackTarget::Line};
            }
            // An independent copy keeps preview non-destructive and retains its cache identity.
            if(!editProfessionalTimeline(this,a,targets,[&](const AnimationSettings &draft,int at){
                auto s=scene();if(sceneMotion)s.environment.animation=draft;else s.layers[selectedLayer].art.animation=draft;
                RasterOptions o;o.size={640,360};o.meshQuality=0;QString error;return render(s,qRound(at*1000./draft.fps),o,error);
            }))return;
        }else{
            QStringList names{"No motion"};QVector<AnimationSettings> options{AnimationSettings{}};
            for(const auto &p:animationPresets()){
                if(sceneMotion&&(p.settings.scope!=MotionScope::Artwork||animationRequiresGroups(p.settings.mode)))continue;
                if(!sceneMotion&&(animationIsCrawl(p.settings.mode)||p.settings.mode==MotionMode::Shimmer||p.settings.mode==MotionMode::ColourCycle||p.settings.mode==MotionMode::Spotlight))continue;
                names.append(p.name);options.append(p.settings);
            }
            bool ok=false;const auto name=QInputDialog::getItem(this,"Motion template","Choose a motion",names,0,false,&ok);if(!ok)return;a=options[names.indexOf(name)];
        }
        change([&]{if(sceneMotion)scene().environment.animation=a;else layer()->art.animation=a;},false);
    }
    bool exportTo(const QString &target,const AnimationExportOptions &options,QString &error,const AnimationExportProgress &progress={}){
        const auto frozen=model;const auto settings=productionExportSettings(frozen);
        if(!validProduction(frozen,error)||animationExportFrames(settings)!=productionFrameCount(frozen)){if(error.isEmpty())error="Invalid production frame count.";return false;}
        return writeAnimation(target,settings,options,[&](int i,QString &e){return renderProductionFrame(frozen,i,options.raster,render,e);},progress,error);
    }
    void exportMovie(){
        pause();refreshTimer.stop();AnimationExportDialog d(this,productionExportSettings(model));if(d.exec()!=Accepted)return;
        auto o=d.options();QString target;
        if(o.format==AnimationFormat::PNGSequence){
            auto folder=QFileDialog::getExistingDirectory(this,"Choose parent folder",QDir::homePath());if(folder.isEmpty())return;
            bool ok=false;auto name=QInputDialog::getText(this,"PNG sequence","New folder name:",QLineEdit::Normal,"RBSB-production-frames",&ok).trimmed();
            if(!ok)return;if(name.isEmpty()||name=="."||name==".."||name.contains('/')||name.contains('\\')){warn("Enter a simple new folder name.");return;}target=QDir(folder).filePath(name);
        }else{
            QFileDialog d(this,"Save production animation",QDir::homePath(),animationFormatFilter(o.format));d.setAcceptMode(QFileDialog::AcceptSave);d.setDefaultSuffix(animationExtension(o.format));
            d.selectFile("RBSB-production."+animationExtension(o.format));if(d.exec()!=Accepted)return;target=d.selectedFiles().value(0);
        }
        exporting=true;QProgressDialog progress("Rendering production…","Cancel",0,productionFrameCount(model),this);progress.setWindowModality(Qt::ApplicationModal);progress.setMinimumDuration(0);progress.setAutoClose(false);progress.show();
        QString error;const bool ok=exportTo(target,o,error,[&](int i,int n,const QString &message){progress.setLabelText(QString("%1\n%2 / %3").arg(message).arg(i).arg(n));progress.setValue(i);QApplication::processEvents();return !progress.wasCanceled();});
        progress.close();exporting=false;if(!ok&&error!="Export cancelled.")warn(error);else if(ok)QMessageBox::information(this,"Export complete","Production exported successfully.");queuePreview();
    }
public:
    Studio(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer):QDialog(parent),model(newProduction(source)),initial(source),render(renderer){
        setWindowTitle("Production Studio");setObjectName("productionStudio");resize(1280,820);setMinimumSize(1040,660);
        auto *root=new QVBoxLayout(this);auto *bar=new QHBoxLayout;root->addLayout(bar);
        button("New",bar,[&]{if(discard()){model=newProduction(initial);path.clear();saved=encodeProduction(model);undoStack.clear();redoStack.clear();selectedScene=selectedLayer=frame=0;whole=false;sync();}});
        button("Open…",bar,[&]{load();});button("Save",bar,[&]{save();})->setShortcut(QKeySequence::Save);button("Save as…",bar,[&]{save(true);});
        undo=button("Undo",bar,[&]{history(true);});undo->setShortcut(QKeySequence::Undo);redo=button("Redo",bar,[&]{history(false);});redo->setShortcut(QKeySequence("Ctrl+Shift+Z"));auto *redoAlternate=new QShortcut(QKeySequence("Ctrl+Y"),this);connect(redoAlternate,&QShortcut::activated,this,[&]{history(false);});
        bar->addStretch();exportButton=button("Export production…",bar,[&]{exportMovie();},"exportProduction");
        auto *split=new QSplitter;root->addWidget(split,1);
        auto *left=new QWidget;left->setMinimumWidth(230);left->setMaximumWidth(300);auto *leftLayout=new QVBoxLayout(left);leftLayout->setContentsMargins(0,0,0,0);split->addWidget(left);
        leftLayout->addWidget(new QLabel("Scenes"));scenes=new QListWidget;scenes->setObjectName("productionScenes");leftLayout->addWidget(scenes,1);
        auto *sceneBar=new QHBoxLayout;leftLayout->addLayout(sceneBar);button("New",sceneBar,[&]{newScene(false);},"addScene");button("Copy",sceneBar,[&]{newScene(true);});button("Delete",sceneBar,[&]{if(model.scenes.size()>1)change([&]{model.scenes.removeAt(selectedScene);selectedScene=std::min(selectedScene,int(model.scenes.size())-1);selectedLayer=0;});});
        auto *sceneOrder=new QHBoxLayout;leftLayout->addLayout(sceneOrder);
        for(int delta:{-1,1})button(delta<0?"Move up":"Move down",sceneOrder,[&,delta]{int at=selectedScene+delta;if(at>=0&&at<model.scenes.size())change([&]{model.scenes.swapItemsAt(selectedScene,at);selectedScene=at;});});
        leftLayout->addWidget(new QLabel("Object layers"));layers=new QListWidget;layers->setObjectName("productionLayers");leftLayout->addWidget(layers,2);
        auto *addBar=new QHBoxLayout;leftLayout->addLayout(addBar);
        button("+ Text",addBar,[&]{NativeProject a=initial;a.geometry.design=DesignSettings{};a.animation=AnimationSettings{};setProductionText(a,"New text");appendLayer(a,"Text",true);},"addText");
        button("+ SVG",addBar,[&]{auto file=QFileDialog::getOpenFileName(this,"Import SVG layer",QDir::homePath(),"SVG artwork (*.svg)");if(file.isEmpty())return;SvgShape asset;QString error;if(!importSvgShape(file,asset,error)||!usableSvgShape(asset)){warn(error.isEmpty()?"The SVG cannot form a solid shape.":error);return;}NativeProject a=initial;setProductionText(a,{});a.geometry.design=DesignSettings{};a.geometry.design.mode=DesignMode::Board;a.geometry.design.customShape=asset;a.geometry.design.useCustomShape=true;a.animation=AnimationSettings{};appendLayer(a,QFileInfo(file).baseName());});
        button("+ Artwork",leftLayout,[&]{auto file=QFileDialog::getOpenFileName(this,"Import artwork layer",QDir::homePath(),"RBSB artwork (*.rbsb3d)");if(file.isEmpty())return;NativeProject art;QString error;if(!readNativeProject(file,art,error)){warn(error);return;}appendLayer(art,QFileInfo(file).baseName());});
        button("Add current designer artwork",leftLayout,[&]{appendLayer(initial,"Designer artwork");});
        auto *layerBar=new QHBoxLayout;leftLayout->addLayout(layerBar);
        button("Copy",layerBar,[&]{if(layer()&&scene().layers.size()<ProductionMaxLayers)change([&]{auto l=*layer();l.name=(l.name+" copy").left(128);l.locked=false;scene().layers.insert(selectedLayer+1,l);++selectedLayer;},true);});
        button("Delete",layerBar,[&]{if(layer()&&!layer()->locked)change([&]{scene().layers.removeAt(selectedLayer);selectedLayer=std::min(selectedLayer,int(scene().layers.size())-1);},true);});
        for(int delta:{-1,1})button(delta<0?"↑":"↓",layerBar,[&,delta]{int at=selectedLayer+delta;if(layer()&&!layer()->locked&&at>=0&&at<scene().layers.size())change([&]{scene().layers.swapItemsAt(selectedLayer,at);selectedLayer=at;},true);});
        visible=new QCheckBox("Visible");locked=new QCheckBox("Locked");leftLayout->addWidget(visible);leftLayout->addWidget(locked);
        button("Save selected artwork…",leftLayout,[&]{saveLayer();});
        auto *center=new QWidget;auto *centerLayout=new QVBoxLayout(center);split->addWidget(center);preview=new QLabel;preview->setObjectName("productionPreview");preview->setAlignment(Qt::AlignCenter);preview->setMinimumSize(400,225);preview->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);preview->setStyleSheet("background:#080a0d;color:#d8e5e9;border:1px solid #344554;");centerLayout->addWidget(preview,1);
        frameLabel=new QLabel;centerLayout->addWidget(frameLabel);scrub=new QSlider(Qt::Horizontal);scrub->setObjectName("productionScrub");centerLayout->addWidget(scrub);
        auto *transport=new QHBoxLayout;centerLayout->addLayout(transport);button("Restart",transport,[&]{pause();whole=true;frame=0;scrub->setValue(0);queuePreview();});
        play=button("Play",transport,[&]{if(playing){pause();return;}if(!whole||frame>=scrub->maximum())frame=0;whole=true;playing=true;play->setText("Pause");origin=frame;elapsed.restart();timer.start(33);queuePreview();},"productionPlay");
        loop=new QCheckBox("Loop");loop->setChecked(true);transport->addWidget(loop);transport->addStretch();transport->addWidget(new QLabel("Speed"));speed=new QSpinBox;speed->setRange(25,200);speed->setValue(100);speed->setSingleStep(25);speed->setSuffix("%");transport->addWidget(speed);
        status=new QLabel;centerLayout->addWidget(status);
        auto *scroller=new QScrollArea;scroller->setWidgetResizable(true);scroller->setMinimumWidth(340);scroller->setMaximumWidth(440);scroller->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);split->addWidget(scroller);auto *right=new QWidget;scroller->setWidget(right);auto *rightLayout=new QVBoxLayout(right);
        auto *sceneGroup=new QGroupBox("Scene properties");rightLayout->addWidget(sceneGroup);auto *sf=new QFormLayout(sceneGroup);
        sceneName=new QLineEdit;sceneName->setMaxLength(128);sf->addRow("Name",sceneName);duration=spin(sf,"Duration",250,60000," ms");duration->setSingleStep(250);
        transition=new QComboBox;transition->addItems({"Cut","Crossfade","Fade through black","Slide left"});sf->addRow("Transition to next",transition);transitionDuration=spin(sf,"Overlap",0,30000," ms");transitionDuration->setSingleStep(250);
        fps=spin(sf,"Production FPS",1,60);for(int i=0;i<3;++i)camera[size_t(i)]=spin(sf,QString("Camera %1").arg(QChar(ushort('X'+i))),-180,180,"°");zoom=spin(sf,"Stage zoom",30,400,"%");
        shadows=new QCheckBox("Cast shadows");reflection=new QCheckBox("Floor reflection");ao=new QCheckBox("Ambient occlusion");sf->addRow(shadows);sf->addRow(reflection);sf->addRow(ao);
        auto *sceneMotion=new QHBoxLayout;sf->addRow(sceneMotion);button("Motion…",sceneMotion,[&]{motion(true,false);});button("Timeline…",sceneMotion,[&]{motion(true,true);});
        auto *objectGroup=new QGroupBox("Selected layer");layerInspector=objectGroup;rightLayout->addWidget(objectGroup);auto *of=new QFormLayout(objectGroup);layerName=new QLineEdit;layerName->setMaxLength(128);of->addRow("Name",layerName);
        const char *labels[]={"Position X","Position Y","Position Z","Width","Height","Depth","Rotate X","Rotate Y","Rotate Z"};
        for(int i=0;i<9;++i){transform[size_t(i)]=spin(of,labels[i],i<3?-500:i<6?5:-720,i<3?500:i<6?400:720,i<6?"%":"°");transform[size_t(i)]->setObjectName(QString("objectTransform%1").arg(i));}
        auto *textRow=new QHBoxLayout;of->addRow(textRow);
        button("Text…",textRow,[&]{if(!layer()||layer()->locked)return;bool ok=false;auto t=QInputDialog::getMultiLineText(this,"Edit layer lettering","Text",layer()->art.text,&ok);if(ok&&t!=layer()->art.text){if(t.size()>2000){warn("Text is limited to 2000 characters.");return;}if(layer()->art.geometry.runs.size()>1&&QMessageBox::question(this,"Replace lettering","Changing text here resets rich text formatting. Continue?")!=QMessageBox::Yes)return;layerChange([&](auto &l){setProductionText(l.art,t);},true);}});
        button("Font…",textRow,[&]{if(!layer()||layer()->locked)return;bool ok=false;auto f=QFontDialog::getFont(&ok,layer()->art.font,this);if(ok&&f!=layer()->art.font)layerChange([&](auto &l){l.art.font=f;for(auto &r:l.art.geometry.runs){r.family=f.family();r.bold=f.bold();r.italic=f.italic();}},true);});
        auto *appearance=new QHBoxLayout;of->addRow(appearance);
        button("Colour…",appearance,[&]{if(!layer()||layer()->locked)return;auto &a=layer()->art;auto c=QColorDialog::getColor(a.geometry.design.mode==DesignMode::Text?a.look.front:a.geometry.design.colour,this);if(c.isValid())layerChange([&](auto &l){if(l.art.geometry.design.mode==DesignMode::Text){l.art.look.front=c;for(auto &r:l.art.geometry.runs)r.part.colours[0]=QColor{};}else l.art.geometry.design.colour=c;},true);});
        auto *layerMotion=new QHBoxLayout;of->addRow(layerMotion);button("Motion…",layerMotion,[&]{motion(false,false);});button("Timeline…",layerMotion,[&]{motion(false,true);});
        rightLayout->addStretch();split->setStretchFactor(0,0);split->setStretchFactor(1,1);split->setStretchFactor(2,0);split->setSizes({250,680,350});
        connect(scenes,&QListWidget::currentRowChanged,this,[&](int i){if(syncing||i<0)return;pause();selectedScene=i;selectedLayer=0;whole=false;sync();});
        connect(layers,&QListWidget::currentRowChanged,this,[&](int i){if(syncing)return;pause();selectedLayer=i;whole=false;sync();});
        connect(sceneName,&QLineEdit::editingFinished,this,[&]{auto n=sceneName->text().trimmed();if(!syncing&&!n.isEmpty()&&n!=scene().name)change([&]{scene().name=n;});});
        connect(layerName,&QLineEdit::editingFinished,this,[&]{auto n=layerName->text().trimmed();if(!syncing&&layer()&&!n.isEmpty()&&n!=layer()->name)layerChange([&](auto &l){l.name=n;});});
        connect(duration,&QSpinBox::valueChanged,this,[&](int v){if(syncing)return;int total=v;for(int i=0;i<model.scenes.size();++i)if(i!=selectedScene)total+=model.scenes[i].durationMs;if(total>ProductionMaxDurationMs){sync();warn("Combined scene duration is limited to 60 seconds.");return;}change([&]{scene().durationMs=v;});});
        connect(transition,&QComboBox::currentIndexChanged,this,[&](int v){change([&]{scene().transition=SceneTransition(v);if(v&&scene().transitionMs==0)scene().transitionMs=500;});});
        connect(transitionDuration,&QSpinBox::valueChanged,this,[&](int v){change([&]{scene().transitionMs=v;});});
        connect(fps,&QSpinBox::valueChanged,this,[&](int v){change([&]{model.fps=v;});});
        connect(zoom,&QSpinBox::valueChanged,this,[&](int v){change([&]{scene().environment.zoom=v/100.f;});});
        for(int i=0;i<3;++i)connect(camera[size_t(i)],&QSpinBox::valueChanged,this,[&,i](int v){change([&]{scene().environment.angles[i]=v;});});
        connect(shadows,&QCheckBox::toggled,this,[&](bool b){change([&]{scene().environment.lighting.shadows.enabled=b;});});
        connect(reflection,&QCheckBox::toggled,this,[&](bool b){change([&]{scene().environment.lighting.reflection.enabled=b;});});
        connect(ao,&QCheckBox::toggled,this,[&](bool b){change([&]{scene().environment.lighting.occlusion.enabled=b;});});
        connect(visible,&QCheckBox::toggled,this,[&](bool b){if(layer())change([&]{layer()->visible=b;});});
        connect(locked,&QCheckBox::toggled,this,[&](bool b){if(layer())change([&]{layer()->locked=b;});});
        for(int i=0;i<9;++i)connect(transform[size_t(i)],&QSpinBox::valueChanged,this,[&,i](int v){layerChange([&](auto &l){auto &t=l.transform;int *fields[]={&t.x,&t.y,&t.z,&t.width,&t.height,&t.depth,&t.rx,&t.ry,&t.rz};*fields[i]=v;});});
        connect(scrub,&QSlider::valueChanged,this,[&](int v){if(syncing)return;frame=v;whole=true;if(playing){origin=frame;elapsed.restart();}queuePreview();});
        connect(speed,&QSpinBox::valueChanged,this,[&]{if(playing){origin=frame;elapsed.restart();}});
        connect(&timer,&QTimer::timeout,this,[&]{const qint64 next=origin+elapsed.elapsed()*model.fps*speed->value()/100000;const int count=productionFrameCount(model);
            if(next>=count&&!loop->isChecked()){frame=count-1;pause();}else frame=int(next%count);
            {QSignalBlocker block(scrub);scrub->setValue(frame);}display();
        });
        refreshTimer.setSingleShot(true);connect(&refreshTimer,&QTimer::timeout,this,[&]{display();});
        saved=encodeProduction(model);sync();
    }
    void reject()override{if(!exporting&&discard())QDialog::reject();}
    void closeEvent(QCloseEvent *e)override{if(exporting||!discard()){e->ignore();return;}e->accept();QDialog::reject();}
    bool selfTest(const QString &folder){
        // Exercise widgets, history, locks, mixed media, and common output.
        auto *add=findChild<QPushButton*>("addText");if(!add)return false;add->click();
        if(scene().layers.size()!=2)return false;transform[0]->setValue(45);transform[2]->setValue(80);
        if(layer()->transform.x!=45||layer()->transform.z!=80)return false;
        locked->setChecked(true);if(layerInspector->isEnabled())return false;history(true);if(layer()->locked)return false;
        findChild<QPushButton*>("addScene")->click();if(model.scenes.size()!=2)return false;
        selectedScene=0;selectedLayer=1;sync();
        transform[0]->setValue(0);transform[1]->setValue(-54);transform[2]->setValue(0);transform[3]->setValue(55);transform[4]->setValue(55);
        layerChange([&](auto &l){setProductionText(l.art,"3D production");l.art.look.front=QColor("#e6d3a2");l.art.geometry.profile=2;l.art.geometry.bevelWidth=.015f;},true);
        camera[0]->setValue(12);camera[1]->setValue(-18);display();if(preview->pixmap().isNull())return false;
        return grab().save(QDir(folder).filePath("production-studio.png"));
    }
};
}
void openProductionEditor(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer){Studio d(parent,source,renderer);d.exec();}
int productionEditorTest(QWidget *parent,const NativeProject &source,const ProductionSceneRenderer &renderer,const QString &folder){
    Studio d(parent,source,renderer);d.show();QApplication::processEvents();return d.selfTest(folder)?0:1;
}
