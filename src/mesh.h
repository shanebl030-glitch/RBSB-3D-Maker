#pragma once
#include <QFont>
#include <QString>
#include <QStringList>
#include <QVector3D>
#include <vector>

struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
    float side; // 0 = face, 1 = wall, 0.4 = bevel
};
enum class TextAlign { Left, Center, Right };
enum class MeshQuality { Preview, High, Ultra };

struct TextStyleRun {
    int start = 0, length = 0;
    QString family;
    int sizePercent = 100;
    bool bold = false, italic = false;
};
struct MeshOptions {
    float depth = .22f;
    float bevelWidth = 0;
    int profile = 0;
    float tracking = 100; // percent
    float lineSpacing = 100; // percent
    TextAlign align = TextAlign::Center;
    std::vector<TextStyleRun> runs;
    MeshQuality quality = MeshQuality::High;
};
struct MeshResult {
    std::vector<Vertex> vertices;
    float effectiveBevel = 0;
    MeshQuality effectiveQuality = MeshQuality::High;
    size_t outlineVertices = 0;
    size_t bevelBands = 0, pairedBevelBands = 0;
};
QStringList bevelProfiles();
bool bevelFieldRegression();
MeshResult makeTextMesh(const QString &text, const QFont &font, const MeshOptions &options);
inline std::vector<Vertex> textMesh(const QString &text,const QFont &font,float depth) {
    MeshOptions options; options.depth=depth;
    return makeTextMesh(text,font,options).vertices;
}
