#pragma once
#include "mesh.h"
#include <QColor>
#include <QStringList>
#include <QIODevice>

struct XaraImport {
    bool ok=false;
    QString error, text, version;
    QStringList warnings;
    QFont font=QFont("DejaVu Sans");
    MeshOptions geometry;
    QColor face=QColor("#37b9d1"),side=QColor("#278399"),background=QColor("#0e131a");
    float rx=15,ry=-25,rz=0;
};
XaraImport importXara3D(QIODevice &source);
