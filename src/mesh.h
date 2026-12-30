#pragma once
#include <QFont>
#include <QPolygonF>
#include "textures.h"
#include "svg_shape.h"
#include <QColor>
#include <array>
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
enum class DesignMode { Text, Button, Board, Cutout, Border };
// Append-only IDs: the first four are retained verbatim for old projects.
enum class DesignShape {
    Oval, RoundedRectangle, Rectangle, Circle, Square, Capsule, ChamferedRectangle,
    InsetCorners, Diamond, Triangle, InvertedTriangle, Pentagon, Hexagon, Heptagon,
    Octagon, Nonagon, Decagon, Dodecagon, Trapezoid, InvertedTrapezoid, Parallelogram,
    Shield, Arch, Heart, Star4, Star5, Star6, Star8, Cross, Gear, Scalloped, Ticket,
    Count
};
QStringList designShapeNames();
QPolygonF designShapePreview(DesignShape shape);
bool usableSvgShape(const SvgShape &asset);
struct AdvancedMaterial {
    int roughness=25, metalness=100, reflections=100, transmission=75, ior=145;
};
constexpr int MinSvgScale=25,MaxSvgScale=400;
struct SvgSizeSettings {
    int width=100,height=100;
    bool lockOriginal=false;
    bool operator==(const SvgSizeSettings &o)const{
        return width==o.width&&height==o.height&&lockOriginal==o.lockOriginal;
    }
    bool valid()const{
        return width>=MinSvgScale&&width<=MaxSvgScale&&height>=MinSvgScale&&height<=MaxSvgScale&&(!lockOriginal||width==height);
    }
};
struct DesignSettings {
    DesignMode mode=DesignMode::Text;
    DesignShape shape=DesignShape::Oval;
    int padding=18, thickness=12, borderWidth=8, bevel=18;
    QColor colour=QColor("#395469");
    int finish=5; // Satin metal, using the append-only finish IDs.
    int profile=2; // Rounded; compatible with schema-4 panel geometry.
    std::array<QColor,4> surfaceOverrides{}; // sides, bevel, back, gradient end
    AdvancedMaterial advanced;
    TextureSet textures{};
    SvgShape customShape;
    bool useCustomShape=false;
    SvgSizeSettings svgSize;
    QColor surfaceColour(int index)const{
        if(index==0)return colour;
        if(index<1||index>4)return colour;
        const auto &overrideColour=surfaceOverrides[size_t(index-1)];
        if(overrideColour.isValid())return overrideColour;
        return index==1?colour.darker(115):index==2?colour.lighter(135):index==4?colour.lighter(125):colour;
    }
    void setSurfaceColour(int index,const QColor &value){
        if(index==0)colour=value;
        else if(index>=1&&index<=4)surfaceOverrides[size_t(index-1)]=value;
    }
};

// Negative values/invalid colours inherit the artwork defaults.
struct PartStyle {
    int depth=-1, width=-1, profile=-1, finish=-1;
    std::array<QColor,5> colours{}; // front, sides, bevel, back, gradient end
    std::array<TextureOverride,TextureCount> textures{}; // front, back, bevel, extrusion
    bool operator==(const PartStyle &o) const {
        return depth==o.depth&&width==o.width&&profile==o.profile&&finish==o.finish&&colours==o.colours&&textures==o.textures;
    }
    bool operator!=(const PartStyle &o) const {return !(*this==o);}
    bool overridden() const {return *this!=PartStyle{};}
};
struct TextStyleRun {
    int start = 0, length = 0;
    QString family;
    int sizePercent = 100;
    bool bold = false, italic = false;
    PartStyle part;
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
    DesignSettings design;
};
struct MeshBatch {
    size_t first=0,count=0;
    float depth=0,effectiveBevel=0;
    int profile=0;
    PartStyle style;
    float centreZ=0;
    bool support=false;
};
// Logical UTF-16 grapheme cells from the same shaped layout as the mesh.
// XY uses normalized mesh coordinates, Y up. These are editor metadata,
// never triangles, materials, exported pixels or serialized artwork.
struct TextCursorCell {
    int start=0,end=0;
    float x0=0,x1=0,top=0,bottom=0,frontZ=0,backZ=0;
};
struct MeshResult {
    std::vector<Vertex> vertices;
    std::vector<MeshBatch> batches;
    std::vector<TextCursorCell> cursorCells;
    float effectiveBevel = 0;
    MeshQuality effectiveQuality = MeshQuality::High;
    size_t outlineVertices = 0;
    size_t bevelBands = 0, pairedBevelBands = 0;
};
QStringList bevelProfiles();
bool bevelFieldRegression();
MeshResult makeTextMesh(const QString &text, const QFont &font, const MeshOptions &options,bool includeCursor=false);
inline std::vector<Vertex> textMesh(const QString &text,const QFont &font,float depth) {
    MeshOptions options; options.depth=depth;
    return makeTextMesh(text,font,options).vertices;
}

