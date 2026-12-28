#pragma once
#include <QFont>
#include <QString>
#include <QVector3D>
#include <vector>

struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
    float side;
};
std::vector<Vertex> textMesh(const QString &text, const QFont &font, float depth);
