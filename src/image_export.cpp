#include "image_export.h"
#include "practice.h"
#include <QImageWriter>
#include <QImageReader>
#include <QSaveFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QLabel>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QColorSpace>
#include <algorithm>

QString RasterFormat::filter()const{
    if(extension=="jpg")return name+" (*.jpg *.jpeg)";
    if(extension=="tiff")return name+" (*.tiff *.tif)";
    return name+" (*."+extension+")";
}
bool validRasterSize(QSize size){
    return size.width()>=64&&size.height()>=64&&size.width()<=8192&&size.height()<=8192&&
        qint64(size.width())*size.height()<=maxExportPixels;
}
QList<RasterFormat> rasterFormats(){
    const auto supported=QImageWriter::supportedImageFormats();
    QList<RasterFormat> out;
    auto add=[&](QList<QByteArray> aliases,const QString &name,const QString &ext,bool alpha,bool quality){
        for(const auto &key:aliases)if(supported.contains(key)){out.append({key,name,ext,alpha,quality});break;}
    };
    add({"png"},"PNG — lossless","png",true,false);
    add({"jpeg","jpg"},"JPEG — compact photo","jpg",false,true);
    add({"webp"},"WebP — web image","webp",true,true);
    add({"tiff","tif"},"TIFF — lossless","tiff",true,false);
    add({"bmp"},"BMP — bitmap","bmp",false,false);
    return out;
}
bool writeRasterImage(const QImage &image,const QString &path,const RasterOptions &options,QString &error){
    error.clear();
    if(image.isNull()||image.size()!=options.size||!validRasterSize(options.size)){
        error="The rendered image is missing or has incorrect dimensions.";return false;
    }
    const auto formats=rasterFormats();
    const auto f=std::find_if(formats.cbegin(),formats.cend(),[&](const auto &v){return v.key==options.format;});
    if(f==formats.cend()){error="This image format is not available on this installation.";return false;}
    const auto suffix=QFileInfo(path).suffix().toLower();
    if(suffix!=f->extension&&!(f->extension=="jpg"&&suffix=="jpeg")&&!(f->extension=="tiff"&&suffix=="tif")){
        error="The chosen filename must end in ."+f->extension+" for this format.";return false;
    }
    if(options.transparent&&(!f->alpha||!image.hasAlphaChannel())){
        error="This format or render cannot preserve transparency.";return false;
    }
    QImage pixels=options.transparent?image.convertToFormat(QImage::Format_ARGB32):image.convertToFormat(QImage::Format_RGB32);
    if(pixels.isNull()){error="Not enough memory to encode this image.";return false;}
    pixels.setColorSpace(QColorSpace(QColorSpace::SRgb));
    if(!Practice::mayWrite(path,error))return false;
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
    QImageWriter writer(&file,f->key);
    if(f->quality)writer.setQuality(std::clamp(options.quality,1,100));
    if(!writer.write(pixels)){error=writer.errorString();file.cancelWriting();return false;}
    if(!file.commit()){error=file.errorString();return false;}
    return true;
}

RasterExportDialog::RasterExportDialog(QWidget *parent,QSize viewport,MeshQuality current):QDialog(parent),formats(rasterFormats()){
    setWindowTitle("Export image");setModal(true);setMinimumWidth(430);
    auto *root=new QVBoxLayout(this);
    auto *form=new QFormLayout;root->addLayout(form);
    format=new QComboBox;format->setObjectName("exportFormat");
    for(const auto &f:formats)format->addItem(f.name,f.key);
    form->addRow("File format",format);
    preset=new QComboBox;preset->setObjectName("exportPreset");
    if(validRasterSize(viewport))preset->addItem(QString("Viewport (%1 × %2)").arg(viewport.width()).arg(viewport.height()),viewport);
    preset->addItem("Full HD (1920 × 1080)",QSize(1920,1080));
    preset->addItem("4K UHD (3840 × 2160)",QSize(3840,2160));
    preset->addItem("Square (2048 × 2048)",QSize(2048,2048));
    preset->addItem("8K UHD (7680 × 4320)",QSize(7680,4320));
    preset->addItem("Custom",QSize());
    form->addRow("Resolution",preset);
    auto *sizeRow=new QWidget;auto *sizes=new QHBoxLayout(sizeRow);sizes->setContentsMargins(0,0,0,0);
    width=new QSpinBox;height=new QSpinBox;width->setObjectName("exportWidth");height->setObjectName("exportHeight");
    for(auto *v:{width,height}){v->setRange(64,8192);v->setSuffix(" px");v->setKeyboardTracking(false);}
    width->setValue(1920);height->setValue(1080);
    sizes->addWidget(width);sizes->addWidget(new QLabel("×"));sizes->addWidget(height);
    form->addRow("Width × height",sizeRow);
    framing=new QComboBox;framing->addItem("Fit all artwork",true);framing->addItem("Current zoom",false);
    framing->setToolTip("Fit all artwork at the current rotation, or keep the editor's fixed fit reference and current zoom. Framing adapts to the output aspect ratio.");
    form->addRow("Framing",framing);
    mesh=new QComboBox;
    const QStringList names{"Preview","High","Ultra"};
    mesh->addItem("Match editor ("+names.value(int(current)) +")",-1);
    mesh->addItem("High (smooth)",int(MeshQuality::High));mesh->addItem("Ultra (close-up)",int(MeshQuality::Ultra));
    mesh->setCurrentIndex(2); // Export detail is deliberately independent of the fast viewport.
    form->addRow("Mesh quality",mesh);
    transparent=new QCheckBox("Transparent background");transparent->setObjectName("exportTransparent");
    transparent->setToolTip("For PNG, WebP and TIFF. Other formats use the current canvas background.");
    form->addRow("Background",transparent);
    antialias=new QCheckBox("Smooth image edges");antialias->setChecked(true);
    antialias->setToolTip("Smooths edges at every resolution. Large exports use tiled 2×2 supersampling with up to 4× hardware MSAA; smoothing never silently switches off.");
    form->addRow("Anti-aliasing",antialias);
    encoderQuality=new QSpinBox;encoderQuality->setObjectName("exportEncodingQuality");encoderQuality->setRange(1,100);
    encoderQuality->setValue(95);encoderQuality->setSuffix("%");
    form->addRow("Compression quality",encoderQuality);
    summary=new QLabel;summary->setWordWrap(true);root->addWidget(summary);
    buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Save)->setText("Export…");
    root->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(format,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(preset,&QComboBox::currentIndexChanged,this,[this]{
        const auto size=preset->currentData().toSize();if(size.isValid()){
            const QSignalBlocker a(width),b(height);width->setValue(size.width());height->setValue(size.height());
        }refresh();
    });
    auto custom=[this]{const QSignalBlocker blocker(preset);preset->setCurrentIndex(preset->count()-1);refresh();};
    connect(width,qOverload<int>(&QSpinBox::valueChanged),this,custom);
    connect(height,qOverload<int>(&QSpinBox::valueChanged),this,custom);
    preset->setCurrentIndex(validRasterSize(viewport)?1:0);refresh();
}
RasterOptions RasterExportDialog::options()const{
    RasterOptions o;o.size={width->value(),height->value()};o.format=format->currentData().toByteArray();
    o.transparent=transparent->isEnabled()&&transparent->isChecked();
    o.quality=encoderQuality->value();o.fit=framing->currentData().toBool();
    o.antialias=antialias->isChecked();o.meshQuality=mesh->currentData().toInt();return o;
}
void RasterExportDialog::refresh(){
    const int i=format->currentIndex();
    const bool supported=i>=0&&i<formats.size();
    transparent->setEnabled(supported&&formats[i].alpha);
    encoderQuality->setEnabled(supported&&formats[i].quality);
    const auto size=options().size;
    const bool valid=validRasterSize(size);
    summary->setText(valid?QString("%1 × %2 pixels · %3 MP. Artwork only; no interface.").arg(size.width()).arg(size.height()).arg(double(size.width())*size.height()/1000000,0,'f',2):
        QString("Choose up to 8192 pixels per side and 33.55 megapixels total."));
    buttons->button(QDialogButtonBox::Save)->setEnabled(valid&&supported);
}
bool RasterExportDialog::checkControls(){
    if(options().meshQuality!=int(MeshQuality::Ultra)||!options().antialias)return false;
    auto choose=[this](const QString &ext){
        for(int i=0;i<formats.size();++i)if(formats[i].extension==ext){format->setCurrentIndex(i);return true;}return false;
    };
    if(!choose("png")||!transparent->isEnabled()||encoderQuality->isEnabled())return false;
    transparent->setChecked(true);
    if(!options().transparent||!choose("jpg")||transparent->isEnabled()||options().transparent||!encoderQuality->isEnabled())return false;
    if(!choose("webp")||!transparent->isEnabled()||!encoderQuality->isEnabled())return false;
    if(!choose("tiff")||!transparent->isEnabled()||encoderQuality->isEnabled())return false;
    if(!choose("bmp")||transparent->isEnabled()||encoderQuality->isEnabled())return false;
    if(!choose("png"))return false;
    width->setValue(8192);height->setValue(8192);
    if(buttons->button(QDialogButtonBox::Save)->isEnabled())return false;
    for(int i=0;i<preset->count();++i)if(preset->itemData(i).toSize()==QSize(3840,2160)){preset->setCurrentIndex(i);break;}
    return options().size==QSize(3840,2160)&&options().transparent&&buttons->button(QDialogButtonBox::Save)->isEnabled();
}

