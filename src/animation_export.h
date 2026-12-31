#pragma once
#include "animation.h"
#include "image_export.h"
#include <QDialog>
#include <functional>

class QComboBox;
class QSpinBox;
class QLabel;
class QCheckBox;
class QDialogButtonBox;

enum class AnimationFormat { MP4, WebM, GIF, PNGSequence };
struct AnimationExportOptions {
    AnimationFormat format=AnimationFormat::MP4;
    RasterOptions raster;
};
QString animationExtension(AnimationFormat format);
QString animationFormatFilter(AnimationFormat format);
bool validAnimationExport(const AnimationSettings &settings,const AnimationExportOptions &options,QString &error);
// Callback returns a real rendered frame or an error. Progress returns false
// to cancel; no target file/folder is committed unless every frame succeeds.
using AnimationFrameRenderer=std::function<QImage(int,QString&)>;
using AnimationExportProgress=std::function<bool(int,int,const QString&)>;
bool writeAnimation(const QString &target,const AnimationSettings &settings,const AnimationExportOptions &options,
                    const AnimationFrameRenderer &renderer,const AnimationExportProgress &progress,QString &error);
// Encodes known colours in every format and decodes them again with FFmpeg.
int animationColourTest();

class AnimationExportDialog final:public QDialog{
public:
    AnimationExportDialog(QWidget *parent,const AnimationSettings &settings);
    AnimationExportOptions options()const;
private:
    AnimationSettings settings_;
    QComboBox *format=nullptr,*resolution=nullptr,*quality=nullptr,*framing=nullptr;
    QSpinBox *width=nullptr,*height=nullptr;
    QCheckBox *alpha=nullptr,*aa=nullptr;
    QLabel *summary=nullptr;
    QDialogButtonBox *buttons=nullptr;
    void refresh();
};
