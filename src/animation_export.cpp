#include "animation_export.h"
#include "practice.h"
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QLabel>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QTemporaryDir>
#include <QSaveFile>
#include <QProcess>
#include <QStandardPaths>
#include <QElapsedTimer>
#include <QSignalBlocker>
#include <QDebug>
#include <QPainter>

QString animationExtension(AnimationFormat f){
    switch(f){case AnimationFormat::MP4:return "mp4";case AnimationFormat::WebM:return "webm";case AnimationFormat::GIF:return "gif";default:return {};}
}
QString animationFormatFilter(AnimationFormat f){
    switch(f){case AnimationFormat::MP4:return "MP4 video (*.mp4)";case AnimationFormat::WebM:return "WebM video (*.webm)";
    case AnimationFormat::GIF:return "Animated GIF (*.gif)";default:return "PNG frame sequence";}
}
bool validAnimationExport(const AnimationSettings &a,const AnimationExportOptions &o,QString &error){
    if(!validAnimation(a)||a.mode==MotionMode::None){error="Choose an animation template or motion first.";return false;}
    if(int(o.format)<0||int(o.format)>3){error="Unsupported animation format.";return false;}
    const auto s=o.raster.size;
    const qint64 pixels=qint64(s.width())*s.height();
    if(s.width()<64||s.height()<64||s.width()>3840||s.height()>3840||pixels>qint64(3840)*2160){
        error="Animation size must be 64–3840 pixels per axis, up to 4K total pixels.";return false;
    }
    if((o.format==AnimationFormat::MP4||o.format==AnimationFormat::WebM)&&(s.width()%2||s.height()%2)){
        error="MP4 and WebM require even width and height.";return false;
    }
    if(o.format==AnimationFormat::GIF&&(pixels>qint64(1280)*720||a.fps>30)){
        error="GIF export supports up to 720p total pixels and 30 FPS. Reduce the resolution or animation frame rate.";return false;
    }
    if(o.raster.transparent&&o.format!=AnimationFormat::PNGSequence){
        error="For transparency, select PNG frame sequence.";return false;
    }
    if(o.raster.meshQuality< -1||o.raster.meshQuality>2){
        error="Invalid animation mesh quality.";return false;
    }
    return true;
}
namespace {
// The usual size rule by which video players pick HD (BT.709) colours.
bool videoIsHd(QSize s){return s.width()>=1280||s.height()>576;}
bool copyAtomic(const QString &source,const QString &target,const AnimationExportProgress &progress,int count,QString &error){
    QFile in(source);QSaveFile out(target);out.setDirectWriteFallback(false);
    if(!in.open(QIODevice::ReadOnly)||!out.open(QIODevice::WriteOnly)){error="Unable to save the animation to the selected location.";return false;}
    while(!in.atEnd()){
        if(progress&&!progress(count,count,"Saving animation…")){error="Export cancelled.";out.cancelWriting();return false;}
        const auto data=in.read(1024*1024);
        if(data.isEmpty()||out.write(data)!=data.size()){out.cancelWriting();error="Unable to write the animation file.";return false;}
    }
    if(!out.commit()){error="Unable to finish saving the animation file.";return false;}
    return true;
}
}
bool writeAnimation(const QString &target,const AnimationSettings &a,const AnimationExportOptions &o,
                    const AnimationFrameRenderer &renderer,const AnimationExportProgress &progress,QString &error){
    error.clear();
    if(!validAnimationExport(a,o,error)||target.isEmpty()||!renderer){if(error.isEmpty())error="Invalid animation destination.";return false;}
    if(!Practice::mayWrite(target,error))return false;
    const QFileInfo destination(target);const auto parent=destination.absolutePath();
    const bool sequence=o.format==AnimationFormat::PNGSequence;
    if(!sequence&&destination.suffix().toLower()!=animationExtension(o.format)){error="Use the selected animation format extension.";return false;}
    if(!QDir(parent).exists()||(sequence&&destination.exists())){error="Select an existing parent folder and a new sequence folder.";return false;}
    QTemporaryDir temp(QDir(parent).filePath(".rbsb-animation-XXXXXX"));
    if(!temp.isValid()){error="Unable to create a temporary export folder at the destination.";return false;}
    const int count=animationExportFrames(a);
    auto report=[&](int n,const QString &message){
        if(!progress||progress(n,count,message))return true;
        error="Export cancelled.";return false;
    };
    if(sequence){
        const auto stage=temp.filePath("frames");if(!QDir().mkpath(stage)){error="Unable to create frame folder.";return false;}
        RasterOptions raster=o.raster;raster.format="png";
        for(int i=0;i<count;++i){
            if(!report(i,"Rendering PNG frames…"))return false;
            auto frame=renderer(i,error);
            if(!error.isEmpty()||frame.size()!=raster.size){if(error.isEmpty())error="Failed to render animation frame.";return false;}
            if(!writeRasterImage(frame,QDir(stage).filePath(QString("frame-%1.png").arg(i+1,6,10,QChar('0'))),raster,error))return false;
        }
        if(!report(count,"Saving PNG sequence…"))return false;
        if(!QDir().rename(stage,destination.absoluteFilePath())){error="Unable to publish frame sequence (the destination may already exist).";return false;}
        return true;
    }
    const auto ffmpeg=QStandardPaths::findExecutable("ffmpeg");
    if(ffmpeg.isEmpty()){error="FFmpeg is required for MP4, WebM and GIF export. Install the Linux ffmpeg package, or use PNG sequence.";return false;}
    const auto staged=temp.filePath("animation."+animationExtension(o.format));
    QStringList args{"-hide_banner","-loglevel","error","-nostdin","-y","-f","rawvideo","-pixel_format","rgba",
        "-video_size",QString("%1x%2").arg(o.raster.size.width()).arg(o.raster.size.height()),"-framerate",QString::number(a.fps),"-i","pipe:0","-an"};
    if(o.format==AnimationFormat::MP4||o.format==AnimationFormat::WebM){
        // Convert and label explicitly: FFmpeg otherwise writes unlabelled
        // BT.601, which players show with shifted colours in HD. SD keeps
        // BT.601, the standard players assume when they ignore the label.
        const bool hd=videoIsHd(o.raster.size);
        args<<"-vf"<<QString("scale=out_color_matrix=%1:out_range=tv:flags=bicubic+accurate_rnd+full_chroma_int,format=yuv420p").arg(hd?"bt709":"bt601")
            <<"-colorspace"<<(hd?"bt709":"smpte170m")<<"-color_primaries"<<"bt709"<<"-color_trc"<<"bt709"<<"-color_range"<<"tv";
    }
    if(o.format==AnimationFormat::MP4)
        args<< "-c:v"<<"libx264"<<"-preset"<<"fast"<<"-crf"<<"18"<<"-pix_fmt"<<"yuv420p"<<"-movflags"<<"+faststart"<<"-threads"<<"4";
    else if(o.format==AnimationFormat::WebM)
        args<<"-c:v"<<"libvpx-vp9"<<"-crf"<<"25"<<"-b:v"<<"0"<<"-deadline"<<"good"<<"-cpu-used"<<"4"<<"-pix_fmt"<<"yuv420p"<<"-threads"<<"4";
    else
        // A new 256-colour palette for each frame avoids a huge buffered
        // two-pass global palette. Temporal colour flicker is possible.
        args<<"-filter_complex_threads"<<"1"<<"-filter_complex"<<"split[a][b];[a]palettegen=stats_mode=single[p];[b][p]paletteuse=new=1:dither=sierra2_4a"
            <<"-loop"<<(a.loop?"0":"-1");
    args<<staged;
    QProcess encoder;encoder.setProcessChannelMode(QProcess::SeparateChannels);
    encoder.start(ffmpeg,args,QIODevice::ReadWrite);
    if(!encoder.waitForStarted(5000)){error="Unable to launch FFmpeg: "+encoder.errorString();return false;}
    QByteArray diagnostics;
    auto drain=[&]{
        diagnostics+=encoder.readAllStandardError();if(diagnostics.size()>8192)diagnostics=diagnostics.right(8192);
        encoder.readAllStandardOutput();
    };
    auto abort=[&](const QString &why){
        if(encoder.state()!=QProcess::NotRunning){encoder.kill();encoder.waitForFinished(5000);}
        drain();if(error.isEmpty())error=why+(diagnostics.isEmpty()?QString():"\n"+QString::fromUtf8(diagnostics).trimmed());
        return false;
    };
    for(int i=0;i<count;++i){
        if(!report(i,"Rendering and encoding frames…"))return abort("Export cancelled.");
        if(encoder.state()==QProcess::NotRunning)return abort("FFmpeg exited before all frames were encoded.");
        auto frame=renderer(i,error);
        if(!error.isEmpty()||frame.size()!=o.raster.size)return abort("Unable to render an animation frame.");
        const auto rgba=frame.convertToFormat(QImage::Format_RGBA8888);
        if(rgba.isNull()||encoder.write(reinterpret_cast<const char*>(rgba.constBits()),rgba.sizeInBytes())!=rgba.sizeInBytes())
            return abort("Unable to send a complete frame to FFmpeg.");
        QElapsedTimer blocked;blocked.start();
        qint64 remaining=encoder.bytesToWrite();
        while(encoder.bytesToWrite()>0){
            if(!report(i,"Encoding frame…"))return abort("Export cancelled.");
            encoder.waitForBytesWritten(100);drain();
            if(encoder.state()==QProcess::NotRunning)return abort("FFmpeg failed while encoding.");
            if(encoder.bytesToWrite()<remaining){remaining=encoder.bytesToWrite();blocked.restart();}
            if(blocked.elapsed()>120000)return abort("FFmpeg stopped accepting frames.");
        }
        drain();
    }
    encoder.closeWriteChannel();QElapsedTimer finish;finish.start();
    while(encoder.state()!=QProcess::NotRunning){
        if(!report(count,"Finishing animation…"))return abort("Export cancelled.");
        encoder.waitForFinished(100);drain();
        if(finish.elapsed()>180000)return abort("FFmpeg did not finish encoding in time.");
    }
    drain();
    if(encoder.exitStatus()!=QProcess::NormalExit||encoder.exitCode()!=0||QFileInfo(staged).size()<=0)
        return abort("FFmpeg could not create the animation.");
    return copyAtomic(staged,destination.absoluteFilePath(),progress,count,error);
}

AnimationExportDialog::AnimationExportDialog(QWidget *parent,const AnimationSettings &settings):QDialog(parent),settings_(settings){
    setWindowTitle("Export animation");setObjectName("animationExportDialog");
    auto *outer=new QVBoxLayout(this);auto *form=new QFormLayout;outer->addLayout(form);
    format=new QComboBox;format->setObjectName("animationExportFormat");
    format->addItems({"MP4 · H.264 video","WebM · VP9 video","Animated GIF","PNG frame sequence"});
    form->addRow("Format",format);
    resolution=new QComboBox;resolution->setObjectName("animationExportResolution");
    resolution->addItems({"480p · 854 × 480","720p · 1280 × 720","1080p · 1920 × 1080","4K · 3840 × 2160","Square · 1080 × 1080","Custom"});
    resolution->setCurrentIndex(2);form->addRow("Resolution",resolution);
    width=new QSpinBox;height=new QSpinBox;width->setObjectName("animationExportWidth");height->setObjectName("animationExportHeight");
    for(auto *v:{width,height}){v->setRange(64,3840);v->setKeyboardTracking(false);v->setSuffix(" px");}
    width->setValue(1920);height->setValue(1080);form->addRow("Width",width);form->addRow("Height",height);
    quality=new QComboBox;quality->setObjectName("animationExportMesh");
    quality->addItems({"Match editor","Preview (Fast)","High","Ultra"});quality->setCurrentIndex(2);form->addRow("Mesh quality",quality);
    framing=new QComboBox;framing->addItems({"Fit artwork (fixed framing)","Match current view"});form->addRow("Framing",framing);
    alpha=new QCheckBox("Transparent background (PNG sequence)");form->addRow(alpha);
    aa=new QCheckBox("Smooth edges (anti-aliasing)");aa->setChecked(true);form->addRow(aa);
    summary=new QLabel;summary->setWordWrap(true);outer->addWidget(summary);
    buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Export…");outer->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(resolution,&QComboBox::currentIndexChanged,this,[this](int i){
        const QSize sizes[]={{854,480},{1280,720},{1920,1080},{3840,2160},{1080,1080}};
        if(i>=0&&i<5){const QSignalBlocker a(width),b(height);width->setValue(sizes[i].width());height->setValue(sizes[i].height());}
        refresh();
    });
    connect(format,&QComboBox::currentIndexChanged,this,[this](int i){
        if(i==int(AnimationFormat::GIF)&&qint64(width->value())*height->value()>qint64(1280)*720)resolution->setCurrentIndex(1);
        if(i!=int(AnimationFormat::PNGSequence))alpha->setChecked(false);
        refresh();
    });
    for(auto *v:{width,height})connect(v,&QSpinBox::valueChanged,this,[this](int){refresh();});
    connect(alpha,&QCheckBox::toggled,this,[this](bool){refresh();});refresh();
}
AnimationExportOptions AnimationExportDialog::options()const{
    AnimationExportOptions o;o.format=AnimationFormat(format->currentIndex());o.raster.size={width->value(),height->value()};
    o.raster.meshQuality=quality->currentIndex()-1;o.raster.transparent=alpha->isChecked();
    o.raster.antialias=aa->isChecked();o.raster.fit=framing->currentIndex()==0;return o;
}
void AnimationExportDialog::refresh(){
    width->setEnabled(resolution->currentIndex()==5);height->setEnabled(resolution->currentIndex()==5);
    alpha->setEnabled(format->currentIndex()==int(AnimationFormat::PNGSequence));
    QString error;const auto o=options();bool ok=validAnimationExport(settings_,o,error);
    if(ok&&o.format!=AnimationFormat::PNGSequence&&QStandardPaths::findExecutable("ffmpeg").isEmpty()){
        ok=false;error="FFmpeg is not installed. Install the Linux ffmpeg package or export a PNG sequence.";
    }
    const int count=animationExportFrames(settings_);
    summary->setText(ok?QString("%1 frames · %2 FPS · %3 seconds\nOne cycle, silent export. Preview speed does not affect output.")
        .arg(count).arg(settings_.fps).arg(double(count)/settings_.fps,0,'f',2):error);
    buttons->button(QDialogButtonBox::Ok)->setEnabled(ok);
}

int animationColourTest(){
    auto fail=[](const QString &why){qCritical()<<"Animation colour QA failed:"<<why;return 1;};
    const auto ffmpeg=QStandardPaths::findExecutable("ffmpeg"),ffprobe=QStandardPaths::findExecutable("ffprobe");
    if(ffmpeg.isEmpty()||ffprobe.isEmpty())return fail("FFmpeg and FFprobe are required");
    auto run=[](const QString &program,const QStringList &args,QByteArray &out){
        QProcess p;p.start(program,args);
        if(!p.waitForFinished(60000)||p.exitStatus()!=QProcess::NormalExit||p.exitCode()!=0)return false;
        out=p.readAllStandardOutput();return true;
    };
    // Lettering gold, primaries, neutrals and black/white: neutrals catch a
    // range error, saturated colours catch a conversion matrix error.
    const QVector<QColor> chart{{212,160,23},{220,20,20},{20,180,40},{0,200,220},{30,60,210},{128,128,128},{0,0,0},{255,255,255}};
    auto patch=[&](QSize s,int i){return QRect(i%4*s.width()/4,i/4*s.height()/2,s.width()/4,s.height()/2);};
    auto gradient=[](QSize s,int x){const double t=double(x)/(s.width()-1);return QColor(qRound(20+t*200),qRound(160-t*60),qRound(220-t*190));};
    QTemporaryDir temp;if(!temp.isValid())return fail("temporary folder");
    AnimationSettings motion;motion.mode=MotionMode::RotateY;motion.durationMs=250;motion.fps=8;
    int checked=0;
    for(auto format:{AnimationFormat::MP4,AnimationFormat::WebM,AnimationFormat::GIF})for(auto size:{QSize(854,480),QSize(1280,720),QSize(1080,1080),QSize(1920,1080)})for(bool smooth:{false,true}){
        if(format==AnimationFormat::GIF&&size.width()*size.height()>1280*720)continue;
        QImage source(size,QImage::Format_ARGB32_Premultiplied);
        {QPainter paint(&source);if(smooth)for(int x=0;x<size.width();++x)paint.fillRect(x,0,1,size.height(),gradient(size,x));
            else for(int i=0;i<chart.size();++i)paint.fillRect(patch(size,i),chart[i]);}
        AnimationExportOptions o;o.format=format;o.raster.size=size;QString error;
        const auto name=QString("%1 %2x%3%4").arg(animationExtension(format)).arg(size.width()).arg(size.height()).arg(smooth?" gradient":"");
        const auto file=temp.filePath("colour."+animationExtension(format));
        if(!writeAnimation(file,motion,o,[&](int,QString&){return source;},{},error))return fail(name+": "+error);
        QStringList decodes{""}; // "" follows the labels in the file
        if(format!=AnimationFormat::GIF){
            // Players that ignore or lack labels guess from the frame size.
            const bool hd=size.width()>=1280||size.height()>576; // stated here, not shared with the exporter
            decodes<<(hd?"in_color_matrix=bt709:in_range=tv,":"in_color_matrix=bt601:in_range=tv,");
            QByteArray tags;
            if(!run(ffprobe,{"-v","error","-select_streams","v:0","-show_entries","stream=color_range,color_space,color_transfer,color_primaries","-of","default=nw=1",file},tags))return fail(name+": FFprobe");
            for(const auto &want:{QString("color_range=tv"),QString("color_space=")+(hd?"bt709":"smpte170m"),QString("color_transfer=bt709"),QString("color_primaries=bt709")})
                if(!tags.split('\n').contains(want.toUtf8()))return fail(name+": missing "+want+" in "+QString::fromUtf8(tags).simplified());
        }
        for(const auto &assume:decodes){
            QByteArray raw;const auto filter=(assume.isEmpty()?QString("scale="):"scale="+assume.chopped(1)+":")+"flags=accurate_rnd+full_chroma_int,format=rgb24";
            if(!run(ffmpeg,{"-v","error","-i",file,"-frames:v","1","-vf",filter,"-f","rawvideo","-"},raw)||raw.size()!=size.width()*size.height()*3)return fail(name+": decode");
            // Average each area so GIF dithering is judged as it is seen.
            auto verify=[&](const QRect &area,const QColor &want){
                double sum[3]={0,0,0};
                for(int y=area.top();y<=area.bottom();++y)for(int x=area.left();x<=area.right();++x)
                    for(int c=0;c<3;++c)sum[c]+=uchar(raw[(y*size.width()+x)*3+c]);
                const double n=double(area.width())*area.height();const int expected[]={want.red(),want.green(),want.blue()};
                for(int c=0;c<3;++c)if(std::abs(sum[c]/n-expected[c])>3){
                    error=QString("%1 (%2): expected %3, decoded %4,%5,%6").arg(name,assume.isEmpty()?"labels":assume.section('=',1,1).section(':',0,0),want.name())
                        .arg(sum[0]/n,0,'f',1).arg(sum[1]/n,0,'f',1).arg(sum[2]/n,0,'f',1);return false;
                }
                ++checked;return true;
            };
            if(smooth){for(int i=1;i<16;++i){const int x=i*size.width()/16;if(!verify(QRect(x-4,size.height()/4,9,size.height()/2),gradient(size,x)))return fail(error);}}
            else for(int i=0;i<chart.size();++i)if(!verify(patch(size,i).adjusted(16,16,-16,-16),chart[i]))return fail(error);
        }
    }
    qInfo()<<"Animation colour QA passed:"<<checked<<"decoded areas in MP4, WebM and GIF, SD and HD, labelled and assumed standards.";return 0;
}
