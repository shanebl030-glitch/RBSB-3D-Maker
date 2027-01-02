# RBSB 3D Text Maker

**Created By Shane BlackbuRn**

Current development version: 0.9.0-dev20. See [CHANGELOG.md](CHANGELOG.md).

An original, Linux-first desktop application for creating 3D text, logos and animations. Designed for Linux Mint 22 / Ubuntu 24.04 with a future Windows port in mind.

## Stage 4C — v0.8.0-dev2 (ambient occlusion)

Open **Occlusion → Ambient occlusion** and enable the effect. Strength controls contact darkening (0–100%); Radius (2–60% of artwork height) controls the extent of nearby surface shading. A bounded depth/normal prepass samples the actual posed lettering, bevels and board/frame, estimates local occlusion and applies depth-aware bilateral filtering. The full-artwork map is independent of camera pan, zoom and export tile partition; preview uses up to 1024 pixels on its longest side and exports use up to 2048. The same map shades the mirrored artwork and never changes alpha, geometry, background, or the cast-shadow source. Unchanged geometry/pose/radius reuse the preview map; strength changes are a shader-only adjustment.

Occlusion is disabled by default, participates in Undo/Redo and saves with the project. Non-default settings use schema 10; existing schemas 1–9 remain readable and projects with default occlusion retain their prior compatible schema. It is a view-dependent screen-space contact shading approximation, not ray-traced global illumination; occluders hidden behind the first visible surface (and true transparent-material transmission) are not fully represented. It complements, rather than replaces, the directional shadow and reflection tools.

## Stage 4B — v0.8.0-dev1 (floor reflection)

Open **Reflection** on the left or **Floor reflection** in Properties. Enable the mirrored floor effect and adjust Strength (0–100%), Length (10–100% of the posed artwork height), Gap (0–30%), and Fade (0–100%). The view-aligned reflection mirrors the full posed 3D artwork, including lettering, panel/frame, holes, independent materials, mapped textures and lighting. A depth prepass resolves the nearest reflected surface before premultiplied alpha compositing, avoiding accumulated opacity on overlapping extrusion/bevels. Existing cast shadows remain independent and the mirror is not an extra shadow caster. The same geometry, fade and full-output projection render in preview and raster exports, including transparent and tiled 8K exports.

Fit artwork includes the reflection; it occupies its own composition space even when strength is zero, and disabling it restores ordinary artwork framing. Orbit scale remains fixed against the last fit angle. Reflections default to disabled and are saved/undoable; non-default settings use schema 9, while unmodified reflection settings preserve existing schema 5–8 compatibility. This is a view-aligned decorative mirror effect, not a scene-wide ray-traced floor, roughness blur or physical multi-bounce reflection.

## v0.7.0-dev6 — canvas text cursor

Use **Text cursor** in the top toolbar or Ctrl+E to show/hide the cursor and selection highlight in the 3D preview. Click or drag lettering, double-click a word, Shift-click or use keyboard editing/navigation; the same UTF-16 QTextDocument selection powers colour, texture and other character settings. Shaped caret cells share the actual mesh layout and front/back position, and follow rotation, camera zoom and pan. Drag empty canvas to orbit, Ctrl+drag/right/middle drag to pan, and switch the cursor off to restore ordinary artwork dragging. Editor indicators never change project/history state or enter image exports. Edge-on or hidden rear lettering on a solid board/button is not pickable; rotate toward the text. Export shortcut is now Ctrl+Shift+E. No project schema change.

## v0.7.0-dev5 — selected colours and All scope/surfaces

Surface Colours and Surface Textures now share the same Apply to scopes: Automatic routes to the highlighted lettering or the selected object/defaults, Selected text only guards against accidental global edits, All lettering edits the shared defaults without deleting overrides, and All acts on every letter (including overrides) and any active panel/frame. Each tool also offers All in the Surface selector to edit all artwork surfaces in one operation; background remains independently scene-wide. Colour All includes the gradient end. Texture All mapping edits preserve distinct images; loading a texture applies that image to the selected surfaces, and removing it clears them. Angle and mapping controls sit higher in the textures panel. Existing project format is unchanged.

## v0.7.0-dev4 — selected lettering textures

Highlight characters in the Text tool, then open Textures. Automatic scope uses selected text when highlighted and otherwise the all-lettering defaults; Selected text only prevents accidental edits without a selection. All lettering edits the inherited defaults, and Panel remains a separate object target. Each selected surface can have a separate embedded image, Angle (degrees), tile size, X/Y offset, bump, enable and optional Tint. The thumbnail rotates with the angle. Remove texture suppresses an inherited texture on those characters; Use all-lettering texture restores inheritance. Mixed-image selection transforms preserve individual images. Schema 8 stores selected assets by digest once per image and retains the previous project versions when selection textures/tint are unused. On GPU the texture pool is bounded and reused across mesh batches and export tiles.

## Stage 4A — v0.7.0-dev2 (cast shadows)

The dedicated Shadows inspector and left quick-tool now include optional independent cast shadows with colour, opacity, softness, direction (azimuth/elevation), and backdrop distance/toggle. A directional depth map uses the actual scene mesh, so raised text and bevels can cast onto a board and a cut-out or border retains open shadow paths. The preview uses a 1024-pixel shadow map, raster export up to 4096 pixels (bounded by graphics hardware), with a receiver-plane-corrected radial Gaussian filter (48 taps preview / 96 export), and all tiles share one map and full-output camera. Transparent exports preserve the backdrop shadow's partial alpha. The first increment uses filtered shadow maps, not ray tracing or transparent-material transmission. HDR environment maps and extra background modes remain future stages. Existing projects default to disabled shadows. Changed shadow settings use schema 7; unchanged settings retain schema 5/6 compatibility.

## Stage 3D — v0.6.0-dev4

Development prototype, not a production release.

- Real extruded glyph meshes with holes, shaped font runs, editable multiline text and independent font family, relative size, bold/italic styling on selected text.
- Tracking, line spacing, alignment, 33 original bevel profiles (plus no bevel), adjustable bevel width (0.0–36.0) with automatic topology protection, adaptive Bézier flattening, analytic side/bevel normals, continuous sharp-terminal normal transitions and refined bevel-ring sampling, Preview/High/Ultra geometry detail, independent front, back, bevel, extrusion and background colours with live in-panel saturation/value field, hue spectrum, RGB/HSV channels and hexadecimal entry.
- Canvas-first workspace with two compact top toolbars, original quick-tool rail, dockable and collapsible right properties inspector, dark/light themes, large automatic-fit OpenGL preview, rotation and zoom.

Not yet implemented: full HDR environment maps, multi-interface/ray-traced scene refraction, vector shape import, animation, and vector/animation export.

Newly opened workspaces and blank new projects default to **View settings → Mesh quality → Preview (Fast)**. High and Ultra remain available, and saved projects retain their selected quality. Explicit template samples continue to use High for their standard appearance.

## Design modes

Choose a design directly from the left-hand **Design** group. The right-hand inspector exposes the appropriate properties.

- **Text only**: original free-standing 3D lettering; default for new projects.
- **Button**: solid panel with near-flat lettering.
- **Board**: solid panel with independently extruded lettering.
- **Cut-out**: genuine three-dimensional letter-shaped holes through the panel, including preserved counters (e.g. the centres of O and B). These counters may be separate islands; this is not a fabrication-ready stencil.
- **Border**: open extruded frame surrounding the lettering; no background panel.

Choose any of 32 original shape presets from **Design settings → Shape**, or open **Browse shapes…** for the searchable visual gallery. Shapes include the four original presets, square, capsule, chamfered and inset-corner rectangles, diamond, triangle/inverted triangle, regular polygons (5–12 sides, excluding 11), trapezoids, parallelogram, shield, arch, heart, four stars, cross, gear, scalloped and ticket. New shapes fit the padded text envelope, preserving multiline lettering even across concave notches. New frames use a true outward offset so their opening remains continuous. Very deep bevels may automatically narrow to preserve topology. Adjust padding, panel thickness, edge bevel, border width, panel colour and panel finish independently of text. Panel geometry fits the complete text outline, including multiple lines. Select **Panel** or **Frame** from the Edit object dropdown above Properties to use the existing Extrusion, Bevel, Surface colours, Advanced materials and Surface textures tools on that object. Choose Lettering to return to text. Every panel has an independent bevel profile, front/side/bevel/back/gradient-end colours, advanced finish parameters and four independent texture assignments; the scene background and lighting remain shared. Other unset panel colours are derived from the front colour until individually edited. Reset other panel colours restores that convenient linked default. The same real meshes render in preview and exported images. Design selections and settings participate in editable projects, Undo/Redo and unsaved-change tracking. Sample-text templates intentionally restore Text only; style-only templates preserve the active design.

## Advanced materials

Open **Materials** from the left toolbar. Five original advanced finishes complement the existing seven: polished gold, polished silver, chrome, brushed metal and glass. The metals use a directional studio environment, Fresnel response and roughness-dependent GGX highlights; the brushed finish has directional broadening and antialiased grain. Adjust Roughness (inverse of Gloss), Metallic, Reflections, Glass Transmission and Refraction (IOR 1.00–2.50). The artwork-wide advanced controls are shared by all advanced finishes; the Selection panel can still assign a finish to individual characters. Legacy finishes render with their previous shaders.

Glass computes Snell-law refraction into the procedural studio environment, has a Fresnel-dependent transparent alpha channel, and composites over the selected solid background when transparency is disabled. Transparent PNG output preserves fractional alpha. This is a real-time, depth-tested single-interface preview: objects behind glass, multiple optical interfaces, dispersive caustics, and image/HDR environments are not yet supported. A locally rendered procedural studio is used instead of downloaded or embedded photos. The same rendering pipeline is used for preview and image export.

Native projects using the original four shapes continue saving as schema 5, compatible with v0.6.0-dev2. Projects with expanded shapes use schema 6 and require v0.6.0-dev3 or newer. Schema 5 includes independent panel bevels, surface colours, advanced materials and four additional embedded texture assets. Existing schema-1, -2 and -3 projects open in Text only mode, preserving their text and other supported settings. Schema-4 designs retain their shape, depth, colour, finish and previous rounded profile, and inherit the formerly shared advanced settings into the separate panel material. Earlier builds reject unsupported schemas rather than silently dropping design settings. Save a copy if you need to roll back to an earlier build.

## Surface textures

Open **Textures** from the left toolbar. Choose Front face, Back face, Bevel or Extrusion to assign and edit its independent texture. Import PNG, JPEG, BMP, WebP or TIFF raster images, or apply one of five original, offline procedural presets: warm wood, brushed steel, white marble, carbon fibre and natural stone. Adjust tile size (10–400%, measured against artwork height), rotation, X/Y offset and brightness-based bump strength. Texture pixels replace the surface colour for the classic finish; advanced metals tint their reflection response. Image alpha blends with the chosen surface colour rather than punching holes in the mesh. Bump changes lighting normals, not geometry. Face UVs are planar and the curved bevel/wall mapping uses object-space triplanar blending; no external image service or dedicated UV unwrapping is required.

Imported source images are limited to 32 MiB, 4096 px per side and 16 megapixels. Embedded PNG assets are resized as needed to at most 2048 px per side and 3 MiB each, retaining aspect and alpha. Saved projects embed the actual processed images and transforms, so source files can be moved or removed without breaking artwork. The project file is bounded to 48 MiB. Material and texture edits are part of unsaved-change protection. Four surface assignments belong to lettering and another four belong to panel/frame; the existing independent per-character geometry and finish controls remain intact. Separate per-character texture assignments, normal-map import and displacement mapping remain future work.

## Undo and redo

Use **Edit → Undo** (Ctrl+Z) and **Edit → Redo** (Ctrl+Shift+Z or Ctrl+Y) anywhere in the artwork workspace, including while editing text. The text editor also exposes the same actions in its right-click menu. A single session history covers editable text and styling, individual-character overrides, extrusion, bevel, colours, materials, embedded textures and mapping, lighting, templates, mesh quality, design mode and panel settings, and camera position. Continuous mouse drags are grouped into one edit; clicks and keyboard edits create separate steps. Non-artwork selection or inspector navigation does not add history. A new edit after Undo discards the redo branch.

Saving or Save As retains the history and returning to the saved state clears the modified flag. New/Open/Import starts a new history; the history is session-only, not stored in the project file. Up to 64 undo steps are retained, reduced for large artwork by an estimated 192 MiB history budget (the newest edit is kept undoable). Imported texture buffers are retained in memory for Undo/Redo even if their original files were removed.

## Editable project files

Use **File → New project** (Ctrl+N), **Open project** (Ctrl+O), **Save project** (Ctrl+S), and **Save project as** (Ctrl+Shift+S). Native `.rbsb3d` files contain versioned JSON with the complete supported editable artwork: text and UTF-16 style runs, fonts/relative size/bold/italic, tracking/line spacing/alignment, mesh quality, default and per-part geometry, exact RGBA colours, material finishes, three-light rig, rotation, fit-reference orientation, zoom and canvas offsets. Fonts are referenced by name, not embedded, and absent fonts use the system fallback. Native projects are distinct from exported raster images. File-manager MIME association and command-line `--open-project path.rbsb3d` are supported.

Save writes atomically without direct-write fallback. Opening validates format, schema version, bounds and character runs before replacing the active design; malformed, oversized (over 48 MiB or 20,000 UTF-16 text units) and newer-version files are rejected. Mesh rendering still has its existing 2,000-unit limit. Dirty-state protection covers text, styles, lighting, colour, geometry and camera changes; New/Open/Quit ask to Save, Discard or Cancel when changes are unsaved. See the automatic recovery and backup workflow below.

## Selection properties

Select text in the Text editing panel, then open **Selection** on the left rail. Set per-selection depth (1–100), bevel profile, width (0–36), finish and independent front, extrusion, bevel, back or gradient-end colour. Each property can inherit the artwork defaults; clearing the selection's overrides does not change its fonts or characters. Unselected text cannot be modified by these controls. **Extrude** now automatically targets the highlighted text, including single letters and mixed-depth selections, with a scope label and an inherited-depth reset. With nothing highlighted, the same slider changes the artwork default; existing explicit depth overrides are preserved. Bevel and Surface colours still provide whole-artwork defaults. Text shape is generated in one layout, preserving the relative positions of glyphs; a shared ligature is treated as a single visual glyph. Independent parts share the same centre plane. The Heritage Gold template now gives the headline and slogan separate depth and bevel proportions.

The 33 original bevel profiles include smooth and faceted cross sections. The new matte finish suppresses specular reflection; full scene refraction remains pending. The native project format preserves supported material and geometry settings along with editable text runs.

## Templates and finishes

Open **File → Templates** (Ctrl+Shift+T) or the Templates toolbar button for 25 original, editable preset styles across Metals, Gradients, Iridescent, Enamel and Classic. Search by name or category, or scroll the gallery. Thumbnails are rendered locally by the same OpenGL engine used for image export; no downloaded images or reference artwork are embedded.

Choose whether to keep text and font styling, keep the text with the template's font, or start with the template sample (restoring its standard layout and High mesh quality). Applying changes material, colours, extrusion, bevel, lighting and camera; Cancel leaves the document unchanged. All controls remain editable. **Surface colours → Finish** selects Classic, Studio metal, Gradient, Iridescent, Gloss enamel Satin metal or Matte. For Gradient and Gloss, Front face and Gradient end are the two colour stops. Other surfaces keep their independent colours. The new finishes use procedural studio reflections and colour effects, not a physical environment map; Prism is an opaque iridescent look, not true transmissive glass. Full environmental lighting remains a future feature.

**RBSB Heritage Gold** pairs a satin gold face with polished bronze bevel and walls, warm lighting and a black background. Its editable two-line sample uses Comic Sans MS and Cooper Black when installed, with DejaVu fallbacks; no proprietary fonts are bundled.

## Lighting

Open the **Lighting** tool in the left tool rail. Select key, fill or rim light, set Enabled, RGB colour, intensity (0–200%), azimuth and elevation, and adjust the independent ambient level. Lights are directional in view space; spinning the artwork changes its orientation relative to the lights. Drag a numbered handle to aim a light without rotating or zooming the artwork. Hold Shift while dragging to switch between front and rear hemispheres. The dotted circle represents the direction sphere, and a dashed handle indicates a rear light. Hide the controls with Show light direction handles, or leave the Lighting panel. Reset lighting returns the original neutral key/fill (rim is available but initially disabled).

Lighting changes the real OpenGL output across all surface finishes. Templates apply a lighting rig. An offscreen export renders the lighting but never the edit handles. This is directional lighting plus procedural studio reflections, not physically based global illumination or cast shadows.

## Bevel width

The Bevel profile Width slider is limited to 0.0–36.0. The mesh engine continues to protect thin strokes and letter openings at all settings. The applied width is shown as a simple readout without a persistent contour-protection warning; hover over the readout for details.

## Camera and framing

Rotation (left drag or the Tilt, Turn and Roll controls) keeps the orthographic camera scale and zoom fixed. Natural 3D foreshortening is preserved; spinning the artwork no longer automatically enlarges it. **Fit artwork** explicitly reframes at the current angle, and **Reset view** restores the default angle and framing. A later rotation from a tightly fitted side view may extend beyond the viewport; zoom out or use Fit artwork again. Resizing the viewport adapts the stored fit reference to the new aspect ratio. Normal mouse rotation is 0.25° per logical pixel; hold Shift while dragging for 0.025° precision. Enter any X/Y/Z angle to two decimal places in View settings. Pan the artwork with middle/right drag or Ctrl+left drag, with Shift for tenfold finer movement. Horizontal and Vertical offsets are percentages of canvas width and height (positive right/down), editable to two decimal places. Centre artwork clears only the pan, while Fit and Reset clear pan and zoom. Light handles still use Shift to switch hemisphere. Panning is a composition/view offset, not a per-glyph geometry transformation.

## Image export

Choose **File → Export image** (Ctrl+Shift+E), or the Export image toolbar button. Render a real offscreen image at the chosen pixel dimensions; editor controls are not included.

- PNG, JPEG, WebP, TIFF and BMP. PNG, WebP and TIFF support transparent backgrounds; JPEG and BMP use the current canvas background.
- Full HD, 4K, square and 8K presets, plus custom dimensions from 64 to 8192 pixels per side (33,554,432 pixels total). Large images render in bounded tiles, so the output does not need one full-size GPU framebuffer; available system and graphics memory still limit complexity.
- Fit all artwork independently or use the editor's fixed fit reference and current zoom, retaining the current rotation and material colours. Current-view export retains the relative pan; Fit-all export centres the artwork.
- Export defaults to **Ultra (close-up)** mesh detail, regardless of the editor's Preview setting. Select Match editor or High if desired. Ultra uses finer curved support outlines (768 samples per oval). With Smooth image edges enabled, native 4K uses hardware MSAA when available; larger images use bounded 2×2 spatial supersampling and up to 4× hardware MSAA (4–16 effective samples per output pixel), with correct premultiplied alpha filtering. Rendering never silently disables anti-aliasing. If the selected explicit mesh detail exceeds the geometry budget, the export reports that instead of silently lowering it. Image encoding is local and the file is saved atomically.
- This exports a flat raster image, not an editable native project. Use Save project for editable native files; additional export types remain future work.

## Build on Linux Mint

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev libqt6opengl6-dev qt6-image-formats-plugins libglu1-mesa-dev libpolyclipping-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/rbsb-3d-maker
```

GitHub Actions builds the project, runs geometry, bevel, typography and import tests and software OpenGL smoke tests under Xvfb, and generates an installable development package. Real Intel/NVIDIA/AMD driver validation is a separate hardware acceptance gate. No production release without owner approval.

See [development roadmap](docs/ROADMAP.md).

License decision is pending owner approval; public visibility does not grant a software license.


### Advanced backgrounds — Stage 4D / 0.8.0-dev3

Open **Background** on the left or **Background settings** in Properties. Choose Solid colour, Linear gradient, Radial gradient or Image. Set start/base and end colours, gradient angle, radial centre and radius. Seven editable studio presets offer quick presentation backdrops. Images support Fit (whole image with base-colour margins), Fill (cropped to cover), Stretch and opacity. Transparent PNG/WebP/TIFF exports omit the backdrop, regardless of editor settings. Gradients and images are sampled in full-output coordinates so splitting a large export into GPU tiles does not repeat them. Imported raster backgrounds are embedded in the project (source up to 8192 per side / 32 megapixels; stored up to 4096 per side and 12 MiB PNG, downscaled when required). Background controls share project history and the existing scene-wide base colour. The advanced options use optional schema 11; prior schemas 1–10 are readable, and default settings retain earlier compatibility. Studio presets are decorative backgrounds, not new illumination or HDR reflection environments.

### Custom SVG shape import — Stage 5A / 0.8.0-dev4

In **Design settings**, choose **Import SVG…** to use your own filled vector artwork for Button, Board, Board with cut-outs or Border. Text-only designs switch to Board on import. Your SVG's visible geometry is centred and scaled proportionally to the padded artwork's longest dimension; increase padding or change text/font size if letters extend beyond its outline. Filled compound paths preserve even-odd/nonzero holes; overlapping filled objects are unioned. The same independent panel extrusion, bevel, material, colour and texture controls apply to this geometry. The built-in 32 shapes remain available, and the imported silhouette stays in the shape picker until explicitly removed or replaced.

This is a silhouette importer, not a full SVG renderer. It accepts filled paths (including curves/arcs), polygons, polylines, rectangles, rounded rectangles, ellipses and circles, with group and element transforms and inline fill rules. Convert text, strokes, clipping/masks and referenced objects to filled paths first; CSS stylesheets, images and SVG scripts are not supported. Individual SVG paint colours do not become materials. Source SVG is limited to 512 KiB, 256 filled paths, 6000 path elements, 32 nesting levels and a bounded tessellation budget. Schema 12 embeds the source and remembers whether the custom shape is selected, so it does not depend on the original file being present. Older schemas remain readable; unchanged projects still use earlier compatible versions. Import, switch and remove participate in Undo/Redo. 

### Built-in SVG artwork library — Stage 5A / 0.8.0-dev5

Click **SVG library** on the left or **SVG artwork library…** in Design settings. Browse 24 original local vector artworks with real silhouette previews, name search and four categories: Badges & emblems, Plaques & signs, Open frames and Decorative. Selecting an artwork uses the same SVG mesh, materials and editable panel controls as importing your own file. In Text only mode, selection switches to Board; other design modes remain unchanged. For an artwork with a pre-cut centre opening, Board preserves its original open-frame silhouette. The separate **Import SVG…** button remains available. The chosen library artwork is stored as an embedded SVG in schema 12, so projects never depend on a separately installed asset or catalogue index. Library browsing/cancelling does not change the project; applying, replacing and removing are undoable. The bundled library is offline and read-only (individual imported SVGs are retained in their projects, not automatically added to the catalogue).

### Animation foundation — Stage 6A / 0.9.0-dev1

Open **Animation ▾ → Animation Studio** on the toolbar, or **Animation** in the Animation menu. Choose horizontal/vertical rotation or swing, then set duration, FPS and the start/end offsets relative to your View settings. Play, pause, stop, step or scrub with the frame slider. Loop repeats the cycle; Preview speed changes playback only, not the intended frame timing. Stop or close the timeline to return to the original artwork view. The saved project retains animation settings (schema 13), not the transient playhead. Existing non-animated files keep their previous schema. Export image pauses playback and renders the displayed pose; animated file export is a later milestone. The same mesh and effects renderer is used for preview; real-time smoothness depends on artwork complexity and the GPU.

### Independent SVG sizing — 0.9.0-dev1.1

Select a library artwork or import an SVG, then open **Design settings → SVG size**. Width (length) and height each range from 25% to 400% of the original auto-sized silhouette. The default is 100% on both axes. **Lock original proportions** matches height to the current width when enabled, and then links the two. Reset size returns both to 100%. Only the SVG changes: the lettering, depth and bevel settings remain independent. Size changes persist in schema 14 (older unmodified shapes still save in the prior schema) and use the same contour pipeline for preview and export. The controls are hidden for parametric shapes, and switching back to the currently embedded SVG restores its settings. A different SVG starts at its original proportions. Some arbitrary open or concave shapes still require manual sizing/letter placement; no automatic containment is promised.

### SVG transformations — 0.9.0-dev1.2

Under **Design settings → SVG transform**, choose **Fixed artwork size** to specify the SVG's actual unrotated width (length) and height independently (1–800% of the neutral artwork span; 100% = 2 mesh units). Unlike **Relative to SVG**, fixed dimensions ignore the auto-padding setting and do not depend on the source aspect ratio. Switching modes converts the current dimensions to the nearest permitted whole percentage. Lock proportions links the current fixed-size aspect ratio; relative mode retains the existing original-proportions lock. X/Y offsets (±200% of the neutral span) and rotation (±180°, positive counterclockwise) move the SVG in the local artwork plane, not the lettering. Reset size restores the original proportions; Reset transformations returns to the original relative sizing, centred and unrotated. Geometry is transformed before text cuts, border offsets and bevels, preserving editable text, materials, original embedded SVG and export quality. The viewport can still automatically fit the entire scene, so apparent on-screen size may change. New transforms save in schema 15; unchanged projects continue to use the older schema, including schema 14 sizing. A new SVG starts untransformed. Arbitrary shapes may require manual placement to contain all letters.

### Animation templates and animated export (0.9.0-dev2)

The Animation workspace includes 25 motion templates: rotation, tumble,
swing, rock, slide, zoom, pulse, bounce, orbit, spiral, fly-through and
perspective title crawl. Templates change motion only, retaining the artwork.
Adjust duration, FPS, strength, easing, loop and direction as applicable.
Use Play/Pause (Ctrl+Space), first/last frame, previous/next frame and the
timeline to preview; stop restores the still composition.
Animation settings are saved with native projects and participate in undo/redo.
Older native projects retain their previous animation behaviour.

Choose **File → Export animation…**, the Animation menu or the timeline
export button to render an animation with the same 3D materials, lighting
and geometry used by still-image export:

- MP4 (H.264), WebM (VP9), animated GIF, or numbered PNG frames.
- MP4, WebM and PNG sequences support up to 3840 × 2160 at up to 60 FPS
  (even dimensions for video, within the supported pixel limit).
- GIF is limited to 720p and 30 FPS; its palette is quantised.
- PNG sequences support transparent backgrounds.
- Animation exports are silent; FFmpeg encodes video locally, without a network service.
- Choose fit-artwork or match-view framing, mesh quality and antialiasing.
  Output keeps a fixed frame while the artwork moves.
- Export renders every frame; rendering high-resolution or complex artwork
  can take considerably longer than playback. Cancelling preserves existing
  output and discards partial renders.

The Debian package includes FFmpeg as a dependency. Advanced motion settings
use native format 16; projects using legacy motion and other legacy settings
retain the earlier compatible format where possible.

### Static 3D model export (0.9.0-dev3)

Choose **File → Export 3D model…** (Ctrl+Shift+M) to export the actual
extruded artwork, not a raster image. Choose High/Ultra detail, a physical
width in millimetres (default 100 mm), and face-up or upright orientation.
Geometry is placed with its lowest point at Z=0 and centred in X/Y.
The view camera and transient animation pose do not change the model.

- **3MF:** standard ZIP-packaged manufacturing model, explicit millimetres
  and per-face base colours. Requires closed, consistently oriented surfaces.
- **STL:** binary mesh in millimetre coordinates, including holes and bevels;
  STL has no units field, materials or colours.
- **OBJ:** indexed mesh, corner normals and companion MTL for base colours.
  Keep both files together; existing MTL files are never overwritten.
- **PLY:** indexed binary little-endian mesh with vertex and per-face colours;
  colour support varies by reader.
- **BLEND:** native mesh objects and approximate Principled BSDF materials
  saved using locally installed Blender in background mode. Install with
  `sudo apt install blender` if desired. No online service or Blender add-on
  is required; Blender is optional for all other formats.

Exports retain text geometry, SVG outlines, board/border/cutout geometry,
individual styles and actual extrusion. They do not recreate the editor's
procedural textures, lighting, reflection, shadow, camera or animation.
The model exporter welds coincident vertices, attempts to stitch collinear
boundary T-junctions, drops degenerate triangles and checks edge orientation.
Closed edges do not guarantee absence of self-intersections, sufficient
wall thickness or printability. Separate and overlapping artwork parts are
not automatically boolean-unioned; check or repair in the intended slicer
before printing. Model export has a 1.5 million triangle limit and does not
silently reduce requested mesh quality.


### Offline Help Centre (0.9.0-dev4)

Open **Help → Help Centre…** or press **F1**. The non-modal window includes
34 guided topics in 11 categories, full-text keyword search (Ctrl+F), internal
links, back/forward history and a return-to-home button. The documentation is
bundled in the executable, so no network connection or external files are
required. Help also has direct keyboard shortcut and 3D printing menu entries.
Topics cover projects, templates, selection, typography, shapes and SVG sizing,
geometry, materials, textures, lighting and scene effects, mesh/export quality,
animation, model formats, Blender imports/navigation, slicers and print-job
transfer. Model exports are geometry, not printer-ready instructions; the
printer's own slicer and validation remain necessary. Opening, searching and
closing Help does not modify the artwork or its history.


### Automatic recovery and saved-version backups (0.9.0-dev5)

Unsaved artwork receives a separate local recovery copy every 30 seconds
(or immediately via **File → Create recovery copy now**). A successful save
clears the active recovery copy; New/Open/Import and normal close clear it
only after the existing unsaved-work decision. A normal launch offers
inactive crash copies. **File → Recovery & backups…** lists inactive recovery
copies and the last three previous saved versions per native project.
Restore opens editable, unsaved artwork and does not overwrite the source.
The old recovery copy is removed only after the recovered artwork has a
new durable recovery copy. Native project schemas are unchanged.

Protection records are local under the XDG user data directory (normally
`~/.local/share/rbsb-3d-maker`), use atomic writes, validation, checksums and
session locks. Backup failure prevents overwriting an existing project;
Save As can write a new file. Recovery is not a substitute for normal saves
and external backups; recent edits since the last successful snapshot can
be lost. Undo history is session-only. The offline Help Centre now includes
the recovery workflow.


### Graphics diagnostics and render-efficiency pass (0.9.0-dev6)

**Help → Graphics diagnostics…** reports the active OpenGL renderer/vendor,
driver and shading language, device limits, display scale, editor quality
and counts of mesh uploads, animation frames and shadow-map reuse. Copy
the report for support. This is detection, not a change to hybrid GPU
selection or graphics-driver settings.

Animation export freezes the editable artwork and reuses a single transient
GPU mesh per clip, including exact selected quality, textures, lighting and
camera. It renders sampled poses offscreen without moving the editor playhead.
The buffer is released on completion, cancellation or error. Preview and still
exports keep independent buffers. Directional shadow depth maps are cached
by mesh version, pose, light direction, receiver distance and requested map
resolution; shading-only changes reuse the map. No mesh detail, MSAA,
shadow resolution or 8K export quality is reduced. The preview catches mesh
allocation failures and supplies an actionable status rather than crashing.

Focused real-OpenGL QA compares fresh and cached frames pixel-for-pixel,
checks six same-artwork mesh uploads become one, exercises cache invalidation,
verifies the diagnostic dialog and checks real encoders and cancellation.
Software-renderer timing is evidence for the fixture only, not a claim about
physical Intel/NVIDIA performance.

### Hybrid graphics preferences and benchmark (0.9.0-dev7)

**View → Graphics preference…** offers Automatic (default), High Performance,
Power Saving and System Default. Preferences are local application settings,
not native project changes. Restart normally after saving the setting. On
supported hybrid Linux systems, Automatic/High Performance requests a detected
performance adapter via NVIDIA PRIME or Mesa PCI selection. Power Saving
requests the detected Intel/boot adapter. Device classification is heuristic
and the exact adapter depends on the driver; unsupported or single-adapter
systems use the system default. Explicit environment overrides are respected.
A separate, bounded Qt OpenGL probe must return a usable context and the
expected vendor before the app applies the request; otherwise the original
environment is retained. No system configuration, drivers or power settings
are changed. Actual renderer and startup outcome appear in diagnostics and the
status bar. If startup still fails, use the system-default preference in the
local settings file (~/.config/RBSB/RBSB 3D Maker.ini, graphics/preference =
system-default), or the launch environment you normally use.

**Help → Graphics benchmark…** renders a fixed eight-frame 960 × 540 real
offscreen animation fixture, High mesh detail, anti-aliasing, shadows,
reflection and AO. Reports first-frame setup, warm-frame and total elapsed
time and warm rendered frames/s, including readback (not viewport FPS or
encoding performance). Cancellation takes effect between frames; no changes
to the user's artwork, playhead settings, export defaults or native schema.
Compare completed v1 reports under similar conditions. Physical hybrid
hardware testing remains necessary; CI uses a software OpenGL renderer.

### Advanced graphics benchmarking (0.9.0-dev8)

The original 960 × 540 quick benchmark v1 remains unchanged. **Help →
Advanced graphics benchmark…** runs fixed native 1080p High (24 frames),
4K Ultra (4 frames), 8K Ultra (one tiled still) cases in separate processes
with textured, beveled artwork, studio background, three lights, shadows,
reflection and AO. Actual render times include mesh setup, AA and readback,
not encoding. Report actual dimensions/quality, frame counts, first/warm
timings, AA samples, tiles, four-byte output image storage and driver limits.
Dedicated/available VRAM telemetry is queried only when the active OpenGL
driver advertises NVX_gpu_memory_info; the values are approximate, not peak
allocations. Shared or unsupported devices report unavailable.

On a supported hybrid pair, run both adapter plans sequentially with the
original session environment, without restarting or changing the live editor.
Explicit external overrides disable auto comparison. Each worker is isolated,
cancellable, bounded to 12 minutes and leaves no project output. A recommendation
requires complete full v2 runs, distinct confirmed renderers, equal effective
AA and tiling, and at least 5% lower combined time. This is a weighted-by-workload
suite, not a universal hardware ranking. Apply only by clicking **Use
recommendation in Automatic**; it stores the detected pair, winner and GL
renderer/driver, then uses them on the next launch only if the probe matches.
Stale recommendations fall back to ordinary Automatic; clear in Graphics
preference. Current project, preview and export defaults remain unchanged.
Reduced-frame QA still uses all three native resolutions and is not eligible
for a recommendation. Physical two-adapter v2 acceptance remains required.

### Application branding (0.9.0-dev8.1)

An original sculpted cyan R icon now replaces the generic graphics icon in
the Linux application menu and desktop launcher. The same multi-resolution
icon is embedded in Qt for its windows and taskbar/panel entries (16–512 px
native PNGs, with scalable SVG installed through the hicolor icon theme).
No background tray service is introduced; closing the editor still follows
its normal unsaved-project protection. Older pinned launchers may need to
be unpinned and pinned again if the desktop shell caches their former icon.

### Advanced Animation Studio (0.9.0-dev9 development)

The native animation library now includes over 100 original presets in a searchable gallery, with a live schematic motion preview. Apply a preset and use the timeline for actual 3D playback. Additional motions include perspective crawl variations, entrances, exits, waves, reveals and lighting effects. Motion settings control character, word and line grouping, stagger, alternation, reversal and repeating cycles; cut-out boards require whole-artwork motion. The keyframe editor supports whole-artwork position, zoom, three-axis rotation and opacity; not independent keyframe tracks per letter. New settings use schema 17 only when required. Older native project schemas remain readable. MP4, WebM, GIF and PNG sequences retain the independent export quality controls.

### Professional Animation Timeline (0.9.0-dev10 development)

Use **Animation → Professional timeline…** for simultaneous whole-artwork, lettering, support, character, word, line, camera and three light tracks. Drag keyframe diamonds or edit precise values and per-segment easing (including bounce, elastic and custom cubic controls). Insert compatible motion templates as 17 editable samples in selected intervals. The modal editor and animation gallery render actual current artwork with a bounded preview mesh, and Apply commits one undoable change. Save reusable motion-only .rbsbanim presets. Schema 18 stores timeline data; schemas 1–17 remain supported and are still used when possible. Glyph groups are based on shaped ink, and numbered targets are reused on replacement text. The maximum is 64 tracks with 64 keys per track. Cut-out boards require whole-artwork/support motion; partial transparency uses sorted batch blending, not fully physical transparent shadows.

### Production Studio (0.9.0-dev11 development)
Open Animation → Production Studio to compose editable, independently positioned text and SVG artwork layers in one 3D stage. Each scene has a shared camera and lighting, motion, duration and an outgoing cut, crossfade, fade through black or slide. Play and scrub a whole production, save it as a separate portable .rbsbshow document, or export MP4, WebM, GIF and PNG sequences. The original designer and .rbsb3d format remain unchanged. Detailed material/typography editing remains in the designer; production has basic layer editing and separate scene/layer timeline targets. Initial limits: 8 scenes, 12 layers per scene, 60 seconds combined duration, 96 MiB documents and six million vertices per scene. Production autosave and physical GPU acceptance remain outstanding.

### Independent lettering transformations (0.9.0-dev12 development)

In **Design settings → Lettering transformations**, resize all lettering independently in width and height (5–400%), position it in X/Y, and rotate it in the artwork plane. **Match SVG rotation** copies the current SVG angle without linking the two rotations. Lock original proportions links both dimensions; reset affects lettering only. The SVG, board and frame do not move or resize. Cut-out letters change the holes in the panel. Text cursor, animation pivots and all geometry-based exports use the same transformed layout. Native schema 19 is used only if a lettering transform or its proportion lock is set; older native projects keep their previous schema. No automatic containment or individual-character transformation is implied.

### Corrective update (0.9.0-dev13 development)

MP4 and WebM exports convert and label their colours (BT.709 for HD, BT.601 for SD). Production Studio and Professional timeline previews are drawn at the real resolution of their area, bounded to 2560 × 1440; playback lowers the resolution only when needed and sharpens when paused. Properties headings are no longer clipped at any display scaling. Project formats and export rendering are unchanged. Run `rbsb-3d-maker --interface-smoke FOLDER` and `--production-smoke FOLDER` for the related interface checks.

### Production Studio protection (0.9.0-dev14 development)

Production Studio makes a background recovery copy every 30 seconds while there are unsaved changes and keeps the last three saved versions of each production. **File → Recovery & backups…** and the button in Production Studio list them. Copies are stored in `production-recovery` and `production-backups` beside the artwork copies, normally in `~/.local/share/rbsb-3d-maker`. The **Animation ▾** toolbar dropdown opens Animation Studio, Production Studio and animation export. Run `--production-recovery-test`, `--production-recovery-smoke FOLDER` and `tests/verify_production_recovery.sh BINARY FOLDER` for the related checks.

### One window at a time (0.9.0-dev15 development)

An ordinary launch, with or without an `.rbsb3d` file, uses the copy already open for the same user, desktop display and settings folders. The lock is released by the system when a process ends, so a crash leaves nothing to clean up. Requests go through a private socket in the user's runtime folder. Checks, the graphics probe and benchmark workers are exempt. If the runtime folder cannot be used, the application starts normally without this safeguard. It does not replace the save and backup locks. Run `--single-instance-test` and, with xdotool, x11-utils and a window manager, `python3 tests/verify_single_instance.py BINARY FOLDER`.

### Application name (0.9.0-dev15.1 development)

The application was called RBSB 3D Maker until 0.9.0-dev15. Only names people read have changed. The package and command `rbsb-3d-maker`, the settings file, the recovery, backup and preset folders, and the `.rbsb3d`, `.rbsbshow` and `.rbsbanim` formats keep their names, so updates, projects and saved preferences carry on working.

### Production Studio speed and background saving (0.9.0-dev16 development)

Production Studio decides whether work is unsaved from a state that holds image fingerprints instead of the images, and saves on a worker thread. A save owns an unchanging copy of the production; saves and recovery copies run one at a time, with the same validation, rolling backup and no-replace rules as before. Run `--production-speed-smoke FOLDER` for timings against the limits (30 ms for an edit, selection, undo or redo at the 95th percentile without drawing, and 250 ms for the longest pause while saving), `--production-save-smoke FOLDER` for every overlap of a save with other actions, and `tests/verify_production_recovery.sh BINARY FOLDER` for saves interrupted by a kill. `RBSB_SPEED_ALLOWANCE` raises the limits on slow shared servers.

Images that only Undo and Redo use are limited to 512 MiB together (0.9.0-dev16.1). The limit is applied after every change, Undo and Redo; steps nearest to the current state are kept first. It has one exception: the nearest Undo step and the nearest Redo step always stay, even if they are larger, so the last action can be reversed. `--production-history-smoke FOLDER` checks this in the real window with a small limit, then with full-size images and the real limit.

### Production Studio workspace (0.9.0-dev17 development)

The Studio window has a larger preview, the scenes as a strip along the bottom, an eye and a padlock on each layer, and properties in sections that fold away. Lists are only views: `ReorderList` in `src/production_widgets.*` reports a finished drag and the Studio changes the production, so each drag is one Undo step. The preview position belongs to a scene and a time within it (`productionSceneAt`, `productionSceneTime`, `productionFrameAt`), which is what keeps it in place through edits, moved scenes and other frame rates. Scene pictures are drawn one at a time while nothing else is happening. Files, rendering and exports are unchanged. Run `--production-workspace-smoke FOLDER` to check every function with mouse and keyboard, the position rules, the pictures and the layout at both sizes; add `QT_SCALE_FACTOR` for display scaling.

A command that opens a window calls `target()` first (0.9.0-dev17.1). It pauses playback at the selected layer, so the selection cannot move on behind the window, and `holds()` confirms afterwards that the production is still as it was. Menus and property fields pause playback in the same way. `--production-commands-smoke FOLDER` opens every such window during playback, waits past its end, then accepts or cancels it, with and without an empty last scene.

### Keyframes in Production Studio

`src/keyframe_panel.cpp` is the panel (0.9.0-dev18). It holds only what is selected in it; the Studio owns the production and makes every change through `change()`, so Undo, saving and recovery are the same as for other properties. `src/timeline_canvas.cpp` draws tracks for the panel and for the Timeline window, and both use the key rules in `src/timeline.cpp`.

- **Times.** Keys are saved as 0–1000 of the animation's own length. The panel shows seconds of the scene: an animation starts with its scene, and `timelineLength()` is the length really played, in whole frames. Repeats are drawn paler and are the same keys. If an animation is longer than its scene the ruler goes on past the end, so all keys can be reached. Nothing changes a length, frame rate or repeat unless asked to.
- **Transitions.** A frame in a transition belongs to the scene that comes in. The panel can also show the end of the selected scene, where the next one comes in, without selecting that one (`held` and `place()`). The slider and playback work as before.
- **Dragging** changes a copy that only the preview uses. It becomes one Undo step when the key is dropped, and any other change cancels it.

The Timeline window previews a copy of the scene made when it opens, and a window about one key checks that the same key is still selected (0.9.0-dev18.1).

`--production-keyframes-smoke FOLDER` and `--production-keyframes-playback-smoke FOLDER` check all this in the real window.

### Learning Centre (0.9.0-dev19 and dev20 development)

**Help → Learning Centre**, or **Learn** in Production Studio, lists eight lessons in which the user does every step in the real program. They are grouped by category, and a search looks through their words. The plan is in `docs/learning-centre/PLAN.md`.

- **A lesson runs in a practice window**, which is a second process started with `--practice`. `src/practice.cpp` makes it a folder of its own, and settings, recovery copies, caches and saved practice work all stay there until it is deleted. Every function that writes a file asks `Practice::mayWrite()`, and commands that open or export the user's files answer that they are switched off. This keeps the program itself in bounds. It is not a sandbox against the operating system.
- **The lessons** are in `docs/lessons.json`. Each step names a rule in `src/lessons.cpp` that looks at the artwork or the production, so any way of reaching the result counts, and Undo takes it back. `lessonStart()` rebuilds the example that Back, Restart, Continue and Do it for me begin from.
- **The card and the outline** (`src/lesson_guide.cpp`) are ordinary widgets of the practice window. The card is placed where it does not cover the marked control.
- **A finished step goes to the next by itself** (0.9.0-dev19.1) after 1.5 seconds without input, or 3 seconds in steps marked `slow`. Next looks at the result again before it goes on, and ignores a press in the first 1.2 seconds of a step that is already done (0.9.0-dev19.2). `LessonGuide::goesOn()` and `occupied()` hold the conditions. The setting `learning/automatic` switches it off. The last step has Finish, and completion is recorded as soon as its result is right, even if the window is closed there (0.9.0-dev19.3).
- The practice window ends with the main window, and its folder is deleted. Folders left by a crash are deleted at the next start.

`--practice-test` and `--lesson-test` check the folder and every rule. `tests/verify_lesson_places.sh` goes through every step at several sizes and scalings, and `tests/verify_practice.py` plays the lessons with a real mouse and keyboard and compares the user's files before and after.
