#pragma once
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <algorithm>

// Sizes a 16:9 preview to the real pixels of the label showing it, so a
// settled frame is never enlarged. While frames follow each other quickly the
// resolution drops only as far as needed to keep the interface responsive.
class PreviewScaler {
    double scale=1;
    qint64 settledCost=0;
public:
    static constexpr int MaxWidth=2560,MaxHeight=1440; // bounds GPU memory and time
    static QSize area(const QLabel *label){
        // Leave room for the label's one-pixel border.
        const QSize pixels=((QSizeF(label->size())-QSizeF(2,2))*label->devicePixelRatioF()).toSize().expandedTo(QSize(114,64));
        return QSize(16,9).scaled(pixels,Qt::KeepAspectRatio).expandedTo(QSize(64,64));
    }
    QSize size(const QLabel *label,bool moving)const{
        const auto full=area(label).boundedTo(QSize(MaxWidth,MaxHeight));
        if(!moving||scale>=1)return full;
        const auto reduced=(QSizeF(full)*scale).toSize();
        // Never fall below the former fixed preview unless the area is smaller.
        return reduced.width()<640?full.boundedTo(QSize(640,360)):reduced;
    }
    void rendered(bool moving,qint64 milliseconds){
        if(!moving){settledCost=milliseconds;return;}
        if(milliseconds>30)scale=std::max(.25,scale*.8);
        else if(milliseconds<14)scale=std::min(1.,scale*1.15);
    }
    // Edits show an immediate draft first when a full frame would be slow.
    bool draftFirst()const{return settledCost>60;}
    static void show(QLabel *label,const QImage &image){
        const auto target=area(label);
        auto pixmap=QPixmap::fromImage(image.size()==target?image:image.scaled(target,Qt::KeepAspectRatio,Qt::SmoothTransformation));
        pixmap.setDevicePixelRatio(label->devicePixelRatioF());
        label->setText({});label->setPixmap(pixmap);
    }
};
