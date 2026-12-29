#pragma once
#include <QDialog>
#include <QImage>
#include <QSize>
#include <QList>
#include <QString>
#include <QByteArray>
#include "mesh.h"

class QComboBox;
class QSpinBox;
class QCheckBox;
class QLabel;
class QDialogButtonBox;

struct RasterFormat {
    QByteArray key;
    QString name;
    QString extension;
    bool alpha=false,quality=false;
    QString filter()const;
};
struct RasterOptions {
    QSize size{1920,1080};
    QByteArray format{"png"};
    int quality=95;
    bool transparent=false,fit=true,antialias=true;
    int meshQuality=-1; // -1 = match current editor
};
constexpr qint64 maxExportPixels=33554432;
bool validRasterSize(QSize size);
QList<RasterFormat> rasterFormats();
bool writeRasterImage(const QImage &image,const QString &path,const RasterOptions &options,QString &error);

class RasterExportDialog final : public QDialog {
public:
    RasterExportDialog(QWidget *parent,QSize viewport,MeshQuality quality);
    RasterOptions options()const;
    bool checkControls();
private:
    QList<RasterFormat> formats;
    QComboBox *format=nullptr,*preset=nullptr,*framing=nullptr,*mesh=nullptr;
    QSpinBox *width=nullptr,*height=nullptr,*encoderQuality=nullptr;
    QCheckBox *transparent=nullptr,*antialias=nullptr;
    QLabel *summary=nullptr;
    QDialogButtonBox *buttons=nullptr;
    void refresh();
};
