#include "svg_library.h"

const QVector<SvgArtworkEntry> &svgArtworkLibrary(){
    // Every entry is original filled vector artwork, bundled with the binary.
    static const QVector<SvgArtworkEntry> catalog{
        {"Heritage Shield","Badges & emblems",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 320 200" fill="#222222">
  <path d="M160 5 C200 21 248 24 305 20 L298 105 Q291 163 160 195 Q29 163 22 105 L15 20 C72 24 120 21 160 5 Z"/>
</svg>)ART"},
        {"Winged Emblem","Badges & emblems",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 180" fill="#222222">
  <path d="M118 10 H242 L263 36 L350 24 L337 56 L275 69 L329 69 L307 97 L263 102 L292 112 L261 135 L245 140 L231 162 Q180 180 129 162 L115 140 L99 135 L68 112 L97 102 L53 97 L31 69 L85 69 L23 56 L10 24 L97 36 Z"/>
</svg>)ART"},
        {"Industrial Nameplate","Plaques & signs",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 340 170" fill="#222222">
  <path fill-rule="evenodd" d="M18 5 H322 L335 18 V152 L322 165 H18 L5 152 V18 Z M18 25 A9 9 0 1 0 36 25 A9 9 0 1 0 18 25 Z M304 25 A9 9 0 1 0 322 25 A9 9 0 1 0 304 25 Z M18 145 A9 9 0 1 0 36 145 A9 9 0 1 0 18 145 Z M304 145 A9 9 0 1 0 322 145 A9 9 0 1 0 304 145 Z"/>
</svg>)ART"},
        {"Classic Ribbon Badge","Badges & emblems",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 180" fill="#222222">
  <path d="M86 23 Q180 5 274 23 L336 12 L351 52 L326 90 L351 128 L336 168 L274 157 Q180 175 86 157 L24 168 L9 128 L34 90 L9 52 L24 12 Z"/>
</svg>)ART"},
        {"Ornamental Scroll Plaque","Decorative",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 200" fill="#222222">
  <path d="M180 4 Q198 22 216 22 H282 Q308 22 308 49 Q308 63 326 63 Q352 63 352 100 Q352 137 326 137 Q308 137 308 151 Q308 178 282 178 H216 Q198 178 180 196 Q162 178 144 178 H78 Q52 178 52 151 Q52 137 34 137 Q8 137 8 100 Q8 63 34 63 Q52 63 52 49 Q52 22 78 22 H144 Q162 22 180 4 Z"/>
</svg>)ART"},
        {"Decorative Open Frame","Open frames",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 210" fill="#222222">
  <path fill-rule="evenodd" d="M70 6 H290 Q322 6 322 38 Q354 38 354 70 V140 Q354 172 322 172 Q322 204 290 204 H70 Q38 204 38 172 Q6 172 6 140 V70 Q6 38 38 38 Q38 6 70 6 Z M78 28 H282 Q300 28 300 60 Q332 60 332 78 V132 Q332 150 300 150 Q300 182 282 182 H78 Q60 182 60 150 Q28 150 28 132 V78 Q28 60 60 60 Q60 28 78 28 Z"/>
</svg>)ART"},
        {"Art Deco Medal","Badges & emblems",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 350 180" fill="#222222">
  <path fill-rule="evenodd" d="M90 5 H260 L285 25 H308 L343 60 V120 L308 155 H285 L260 175 H90 L65 155 H42 L7 120 V60 L42 25 H65 Z M24 90 L41 73 L58 90 L41 107 Z M292 90 L309 73 L326 90 L309 107 Z"/>
</svg>)ART"},
        {"Stacked Contour Emblem","Badges & emblems",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 200" fill="#222222">
  <rect x="42" y="24" width="276" height="152" rx="40"/><path d="M12 80 H80 V120 H12 Q3 100 12 80 Z M348 80 H280 V120 H348 Q357 100 348 80 Z"/><path d="M154 5 H206 L221 34 H139 Z M154 195 H206 L221 166 H139 Z"/>
</svg>)ART"},
        {"Crest of Honour","Badges & emblems",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 205" fill="#222222">
  <path d="M30 20 Q95 30 130 5 L160 18 L180 5 L200 18 L230 5 Q265 30 330 20 L318 104 Q312 157 180 200 Q48 157 42 104 Z"/>
</svg>)ART"},
        {"Modern Motorsport Badge","Badges & emblems",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 180" fill="#222222">
  <path d="M36 12 H324 L352 42 L335 120 L272 166 H88 L25 120 L8 42 Z M38 43 H62 L58 61 H34 Z M322 43 H298 L302 61 H326 Z" fill-rule="evenodd"/>
</svg>)ART"},
        {"Sunburst Medal","Decorative",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 320 200" fill="#222222">
  <path d="M160 5 L180 17 L204 10 L221 25 L248 24 L257 39 L286 46 L282 62 L310 82 L293 100 L310 118 L282 138 L286 154 L257 161 L248 176 L221 175 L204 190 L180 183 L160 195 L140 183 L116 190 L99 175 L72 176 L63 161 L34 154 L38 138 L10 118 L27 100 L10 82 L38 62 L34 46 L63 39 L72 24 L99 25 L116 10 L140 17 Z"/>
</svg>)ART"},
        {"Vintage Theatre Sign","Plaques & signs",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 200" fill="#222222">
  <path d="M22 50 H66 Q79 12 180 6 Q281 12 294 50 H338 L353 70 V130 L338 150 H294 Q281 188 180 194 Q79 188 66 150 H22 L7 130 V70 Z"/>
</svg>)ART"},
        {"Arrowhead Sign","Plaques & signs",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 175" fill="#222222">
  <path d="M5 30 H252 V5 L355 87.5 L252 170 V145 H5 L24 87.5 Z"/>
</svg>)ART"},
        {"Retro Ticket","Plaques & signs",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 340 180" fill="#222222">
  <path d="M24 5 H316 Q316 29 335 29 V70 Q311 70 311 90 Q311 110 335 110 V151 Q316 151 316 175 H24 Q24 151 5 151 V110 Q29 110 29 90 Q29 70 5 70 V29 Q24 29 24 5 Z"/>
</svg>)ART"},
        {"Four Corner Plate","Plaques & signs",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 350 180" fill="#222222">
  <path fill-rule="evenodd" d="M36 8 H314 L342 36 V144 L314 172 H36 L8 144 V36 Z M26 51 L43 34 L60 51 L43 68 Z M290 51 L307 34 L324 51 L307 68 Z M26 129 L43 112 L60 129 L43 146 Z M290 129 L307 112 L324 129 L307 146 Z"/>
</svg>)ART"},
        {"Art Nouveau Plaque","Decorative",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 205" fill="#222222">
  <path d="M180 5 C202 40 250 6 282 30 Q298 42 293 65 C325 54 353 73 353 102.5 C353 132 325 151 293 140 Q298 163 282 175 C250 199 202 165 180 200 C158 165 110 199 78 175 Q62 163 67 140 C35 151 7 132 7 102.5 C7 73 35 54 67 65 Q62 42 78 30 C110 6 158 40 180 5 Z"/>
</svg>)ART"},
        {"Mountain Crest","Badges & emblems",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 205" fill="#222222">
  <path d="M5 82 L67 22 L107 48 L177 5 L243 49 L291 27 L355 82 L334 151 L180 200 L26 151 Z"/>
</svg>)ART"},
        {"Lunar Crest","Decorative",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 200" fill="#222222">
  <path fill-rule="evenodd" d="M180 5 C273 5 350 43 350 100 C350 157 273 195 180 195 C87 195 10 157 10 100 C10 43 87 5 180 5 Z M32 100 A18 18 0 1 0 68 100 A18 18 0 1 0 32 100 Z M292 100 A18 18 0 1 0 328 100 A18 18 0 1 0 292 100 Z M166 25 L180 15 L194 25 L180 35 Z M166 175 L180 165 L194 175 L180 185 Z"/>
</svg>)ART"},
        {"Gothic Arch Frame","Open frames",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 340 220" fill="#222222">
  <path fill-rule="evenodd" d="M8 212 V94 Q48 28 170 6 Q292 28 332 94 V212 Z M29 191 V101 Q67 47 170 28 Q273 47 311 101 V191 Z"/>
</svg>)ART"},
        {"Double-Step Frame","Open frames",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 200" fill="#222222">
  <path fill-rule="evenodd" d="M45 5 H315 V24 H339 V48 H355 V152 H339 V176 H315 V195 H45 V176 H21 V152 H5 V48 H21 V24 H45 Z M61 25 H299 V44 H319 V64 H335 V136 H319 V156 H299 V175 H61 V156 H41 V136 H25 V64 H41 V44 H61 Z"/>
</svg>)ART"},
        {"Racing Circuit Frame","Open frames",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 190" fill="#222222">
  <path fill-rule="evenodd" d="M54 7 H306 Q353 7 353 54 V136 Q353 183 306 183 H54 Q7 183 7 136 V54 Q7 7 54 7 Z M64 27 H296 Q333 27 333 64 V126 Q333 163 296 163 H64 Q27 163 27 126 V64 Q27 27 64 27 Z"/>
</svg>)ART"},
        {"Angular Crest Frame","Open frames",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 210" fill="#222222">
  <path fill-rule="evenodd" d="M180 5 L280 23 L350 73 L331 157 L180 205 L29 157 L10 73 L80 23 Z M180 29 L271 45 L326 83 L312 140 L180 181 L48 140 L34 83 L89 45 Z"/>
</svg>)ART"},
        {"Gallery Oval Frame","Open frames",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 200" fill="#222222">
  <path fill-rule="evenodd" d="M180 5 C86 5 5 44 5 100 C5 156 86 195 180 195 C274 195 355 156 355 100 C355 44 274 5 180 5 Z M180 25 C97 25 25 58 25 100 C25 142 97 175 180 175 C263 175 335 142 335 100 C335 58 263 25 180 25 Z"/>
</svg>)ART"},
        {"Lightning Plate","Decorative",R"ART(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 180" fill="#222222">
  <path d="M70 8 H352 L309 62 H337 L286 122 H314 L255 172 H8 L55 115 H23 L73 58 H40 Z"/>
</svg>)ART"},
    };
    return catalog;
}

QStringList svgArtworkCategories(){
    return {"Badges & emblems","Plaques & signs","Open frames","Decorative"};
}

bool loadSvgArtwork(int index,SvgShape &asset,QString &error){
    const auto &catalog=svgArtworkLibrary();
    if(index<0||index>=catalog.size()){error="Unknown SVG artwork.";return false;}
    const auto &entry=catalog[index];
    return parseSvgShape(entry.svg,entry.name,asset,error);
}
