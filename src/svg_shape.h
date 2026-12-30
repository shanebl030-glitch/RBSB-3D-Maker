#pragma once
#include <QByteArray>
#include <QPainterPath>
#include <QRectF>
#include <QString>
#include <QVector>
// Geometry only, never an SVG renderer, network request or script engine.
constexpr int MaxSvgBytes=512*1024,MaxSvgElements=6000,MaxSvgPaths=256;
struct SvgShape {
    QString name;
    QByteArray source,digest;
    QVector<QPainterPath> paths;
    QRectF bounds;
    bool valid()const{return !source.isEmpty()&&!paths.isEmpty()&&!bounds.isEmpty();}
};
bool parseSvgShape(const QByteArray &data,const QString &name,SvgShape &shape,QString &error);
bool importSvgShape(const QString &path,SvgShape &shape,QString &error);
int svgShapeTest();
