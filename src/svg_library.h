#pragma once
#include "svg_shape.h"
#include <QStringList>

// Original, local built-in SVG silhouettes. The actual SVG is used in both
// the preview and the native project, not a separate approximate drawing.
struct SvgArtworkEntry {
    QString name,category;
    QByteArray svg;
};
const QVector<SvgArtworkEntry> &svgArtworkLibrary();
QStringList svgArtworkCategories();
bool loadSvgArtwork(int index,SvgShape &asset,QString &error);
