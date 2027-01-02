# Development roadmap

RBSB 3D Text Maker — Created By Shane BlackbuRn

Linux Mint 22 first; Windows later. Original interface, artwork and rendering code. Feature parity is a functional goal, not a commitment to file-format or visual identity.

| Stage | Acceptance gate |
|---|---|
| 1: 0.1.0 | Native Qt 6, correct extruded glyph geometry including holes, live preview, font selection and interactive view. CI geometry and GL smoke tests. |
| 2 | Shaped rich text, individual-character editing, font spacing and alignment, 33 or more original bevel profiles, consistent normals and watertight geometry. |
| 3 | Independent face/edge materials, matte/gloss/metal/glass, texture mapping with scaling and rotation. |
| 4 | Three adjustable lights, interactive controls, soft shadows, backgrounds, camera controls and wireframe. |
| 5 | Design shapes, boards, cut-outs, outlines and SVG import; style picker and original presets. |
| 6 | Timeline and whole-object/per-character rotate, swing, ripple, pulse, fade, step and scrolling; multiple pages; deterministic animation. |
| 7 | Image export with alpha and explicit resolution, PNG/GIF/JPEG/BMP/ICO; MP4/WebM/GIF/WebP animation; transparent PNG sequences and supported alpha video codecs. |
| 8 | Editable project format, undo/redo, autosave and recovery, original templates, keyboard shortcuts, accessibility and high-DPI. |
| 9 | QA, performance, 4K/8K outputs, Intel/NVIDIA/AMD hardware testing, packaging and approval before production release. |

An experimental Xara 3D Maker XML .x3d reader was added in Stage 2A. Editable text, font runs and approximate geometry/view/colour are supported; full visual fidelity, embedded assets, per-character geometry/materials and advanced animation/light import require further work. Standard X3D scene files are separate. Legacy SWF/Windows screensavers are not assumed; modern equivalents are preferred.

## Approved v0.3.0 development increment

Stage 3A: independently selectable text geometry and materials, 33 original bevel profiles, matte shading, revised Heritage Gold template. Next: native project persistence (brought forward), advanced physically based surface controls and true transmission/refraction, and texture mapping. Stages remain development candidates until the owner verifies Linux Mint and approves production.

## Approved v0.4.0 development increment (Stage 3B)

Build on the approved v0.3.3 native project and precision editing candidate. Add original polished gold/silver, chrome, brushed metal and glass, real-time roughness/gloss, metallic balance, reflections, transmission and IOR, and schema-2 persistence with schema-1 import. Validate the advanced shader on the existing three-light rig, partial-alpha PNG and export/background paths, selection overrides, legacy project migration, new save/reopen rendering and installed Debian regressions. The first glass increment bends rays into the procedural studio; multi-interface scene refraction, textured/HDR environments, cast shadows and texture mapping remain following increments.

## Approved v0.5.0 development increment (Stage 3C)

Add original procedural textures and bounded raster image imports, independently mapped to the front, rear, bevel and extrusion; tile size, angle, offsets and luminance-based bump mapping. Native schema 3 embeds processed PNG data and opens earlier schemas. Validate real graphics renders, per-surface isolation, texture enable/disable, transforms, bump lighting, legacy projects, portable save/load with the input removed and installed Debian regression. Separate per-character texture assignments, normal-map import, cast shadows, scene refraction and animation remain future stages.

## Owner-requested editing workflow (v0.5.0-dev3)

Add shared artwork-wide Undo/Redo across text and geometry, colour/material/texture editing, lighting, templates and camera; Ctrl+Z, Ctrl+Shift+Z and Ctrl+Y, contextual text menu, bounded session history, grouped drags and saved-state dirty tracking. Test keyboard focus, exact state restoration, branch invalidation, embedded assets, New/Open boundaries and the installed package. History persistence and autosave/recovery are separate future work.

## Owner-requested design modes (v0.6.0-dev1, Stage 3D)

Five original left-rail design choices: free text, flat button lettering, raised board lettering, true letter-shaped through-holes, and open frame. Four original outline shapes, independent panel/bevel/frame dimensions and materials, retained editable text and textures, native schema-4 persistence (migrate schemas 1–3), undo/redo, shared preview/export mesh. Automated shape/mode, both cap holes, counter topology, mode selector, independent settings, alpha export, persistence and package QA. Do not copy third-party UI/icons or bundled shape assets. Physical GPU acceptance and owner review remain required.

## Owner feedback (v0.6.0-dev2)

Add a shared Properties target selector for Lettering and Panel / Frame. Expose independent extrusion, complete bevel profile/width, front/back/bevel/side/gradient colours, independent advanced material controls, and four panel texture slots. Preserve scene-wide background/lighting, text selection and older design geometry. Schema 5 retains both texture banks and migrates schema 4 exactly in editable appearance settings. Test both targets, non-mutating target navigation, actual dual-bank exports, Undo/Redo and portable save/reopen.

## QA policy

Develop in feature branches and draft pull requests; CI is evidence, not a substitute for physical GPU acceptance. No merging release candidates or publishing production packages without owner approval. Track defects and distinguish implemented, tested, and pending features. Do not redistribute proprietary Xara assets.


## Owner feedback (v0.6.0-dev3)

- Expand the design library to 32 original shape presets with a searchable visual gallery. All four panel/frame modes share the real mesh generator; new concave shapes fit the padded text envelope and borders use an outward offset. Ship only after geometry, UI, persistence, export and installed package QA.
- Shape IDs are append-only. The four established shapes continue saving in schema 5; new shapes require schema 6. SVG/custom shape import and independent shape rotation are future work.

## Owner feedback (v0.6.0-dev4)

- Fix 8K exports: previous version deliberately disabled AA above its MSAA memory budget and defaulted to the editor's fast mesh. Exports now default to Ultra and use tiled, bounded supersampling with optional hardware MSAA; no silent AA downgrade. Double Ultra curved panel detail and verify real native 8K chrome lettering/frame coverage, premultiplied alpha, tile seams, file dimensions and actual one-to-one edge crops. Retain fast interactive Preview by default.


## Stage 4B — v0.8.0-dev1 (floor reflection)

Continue the lighting/effects stage after the approved dev6 direct text cursor workflow. Add an original dedicated floor reflection inspector: enable, strength, relative length/gap and distance fade. Use the actual lit/textured mesh with per-character and panel materials, depth-resolved premultiplied compositing, fixed-reference camera composition and shared global tiled export projection. Persist non-default reflection settings in schema 9 and retain schemas 1–8; verify selection cursor projection, transparent and opaque outputs, exact state restoration, shadow coexistence, 8K AA and installed package. This is a planar view-aligned mirror effect rather than physical ray tracing or rough-surface blur. No merge or production publication without owner approval.

Next: ambient occlusion and background/environment options, then custom SVG shapes and animation. The owner may reprioritise any feature.


## Stage 4C — v0.8.0-dev2 (ambient occlusion)

Owner physically tested and approved the dev1 reflection workflow on 30 December 2026. Add independent depth/normal-based contact shading, with strength, radius, preview map caching and a bounded full-artwork projection for tile-invariant raster exports. Reuse AO in the mirrored artwork; preserve alpha and the separate directional shadow source. Schema 10 saves changed settings without forcing migration of ordinary projects. Validate localized board contact darkening, unaffected remote board pixels, alpha, zero strength, radius, shadow/reflection coexistence, undo/redo, selected texture compatibility and native 8K/installed output. This is screen-space contact shading, not ray-traced global illumination. The next milestone is advanced backgrounds/environment options.

## Stage 4D — v0.8.0-dev3 (advanced backgrounds)

Owner tested dev2 and approved moving forward. Scene-wide solid, linear and radial gradients, seven curated studio backdrops, gradient angle/centre/radius, embedded raster background images, fit/fill/stretch and opacity. Evaluate a single full-output coordinate system in preview, shadows, glass composition and tiled export; keep transparency independent. Background image imports are bounded to 4096 pixels per side and 12 MiB embedded PNG, using source dimensions up to 8192 and 32 megapixels. Schema 11 persists non-default advanced settings while unchanged projects retain their previous schema. Validate preview/editor controls, portable save/reopen, undo/redo, image alpha, old project defaults, seamless tiles and native 8K through both source and installed package smoke tests. These backdrops do not change the lighting environment or studio reflection maps. Next: custom shape tooling, then animation.

## Stage 5A — v0.8.0-dev4 (custom vector shapes)

Add bounded, offline filled SVG silhouette import, preserving source aspect, compound-path fill rules and holes, disconnected contours and unioned overlaps. Support all four existing panel modes and their independent bevel, extrusion, material and texture settings, shared high-resolution export, undo/redo and portable schema 12. Keep built-in shape IDs and older project schemas unchanged. Use source geometry, not an SVG renderer, and reject unsupported active/content-dependent geometry. No automatic glyph containment for arbitrary custom outlines; padding and text sizing remain editable. Test parser security, transforms, cap topology, aspect, all modes, export and source-free reopen in both source and installed builds. Next milestone: animation foundation.

## Stage 5A follow-up — v0.8.0-dev5 (SVG artwork library)

Owner requested built-in artwork so users can use the SVG design workflow without providing their own assets. Bundle 24 original vector designs, including eight previously supplied test silhouettes, with searchable visual tiles and four categories. Add a direct left-rail shortcut and Design settings button; retain external SVG import and the 32 established built-in parametric shape presets. Reuse the same bounded SVG parser, mesh and schema-12 embedded source (no new project version or catalogue-ID dependency). Verify all catalog entries across four modes, quality, open-frame cap topology, search/category/cancel/apply, portable saves, external replacement and undo/redo in source and installed packages. The catalogue is built-in/read-only; personal SVGs are imported per project. Next: animation foundation.

## Stage 6A — v0.9.0-dev1 (animation foundation)

Owner approved moving to the first animation milestone after testing the SVG library. Add a collapsible animation timeline with play/pause/stop, frame steps and scrub; whole-artwork Y/X rotation and smooth horizontal/vertical swing, independent relative angle offsets, duration, frame rate, loop, and preview playback rate. Deterministic frame evaluation uses a monotonic elapsed clock; playback skips frames if the GPU cannot keep up, and stop restores the unanimated camera. Preview does not alter project state or history. The renderer uses the same mesh, material, texture, light, shadow, AO, reflection, backgrounds, and camera fit reference; still-image export can render the paused frame. Schema 13 stores non-default animation settings alongside portable assets; projects without animation changes retain their earlier schemas. Test frame endpoints, reverse/swing motion, real rendered frames, playback controls, undo/redo, save/reopen and installed package. No animation-file export yet, no scene/letter keyframes, and no production publication without owner approval.

## Owner feedback — v0.9.0-dev1.1 (independent SVG size)

After the SVG artwork library, the owner reported that the two-line RBSB slogan did not fit Arrowhead Sign or some other original artworks. Add independent width (length) and height controls (25–400%) in Design settings for both library and imported SVGs, plus an optional lock of original aspect ratio (enabling it matches height to the current width), and Reset size. Transforms operate on the original filled contour before boolean cuts, bevels and frame offsets so lettering and panel depth are untouched. Keep the size settings when switching temporarily to a parametric shape and reset on replacement/removal. Persist only non-default SVG sizing in schema 14, including animation settings and inactive portable assets; ordinary projects remain in their prior schema. Test exact owner subtitle coverage, unchanged glyph geometry, resized holes, all modes, independent/locked edits, reset, save/reopen, external import, undo/redo and installed render. Continue the animation roadmap after owner acceptance; no release or merge.


## Stage 8 follow-up — v0.9.0-dev5 (project protection)

Owner approved local autosave, crash recovery and rolling project backups.
Create atomic separate recovery copies every 30 seconds for unsaved artwork,
with manual checkpoint, status feedback and startup recovery offer.
Keep three previous saved native versions per project, block overwrites
if backup creation fails, restore as an unsaved editable copy and leave
the native format unchanged. Validate integrity, active-session locking,
actual killed-process recovery, timer and clean lifecycle, failed saves,
regression tests and installed Debian candidate. Update categorized offline
Help. External backups and session-history persistence remain separate;
no automatic cloud sync, merge or production publication.


## Release-readiness pass — v0.9.0-dev6 (render efficiency and diagnostics)

Owner approved moving towards 1.0.0 after the tested project-protection build.
Reuse one frozen animation export mesh per clip, leaving preview remaining
static and releasing the transient buffer on completion or cancellation.
Reuse directional shadow depth maps only when mesh, pose, light direction,
receiver distance and map resolution match. Preserve preview defaults, native
project schema, exact rendering and export quality. Add active OpenGL GPU/driver
diagnostics with a copyable report and updated offline Help. Guard preview
mesh allocation failures with useful error feedback. Validate actual
fresh-versus-cached pixels and mesh upload counts, invalidation, encoder
formats and cancellation, installed package, project recovery and full Linux
regressions. Physical hybrid-GPU acceptance and additional 1.0 release
readiness review remain pending; no merge or production release.

## Release-readiness follow-up — v0.9.0-dev7 (hybrid graphics and benchmark)

Owner supplied Intel Arc/Mesa OpenGL 4.6 diagnostics from the RTX 4060 hybrid
laptop and approved adding GPU preference and a measured graphics benchmark.
Add local restart-required Automatic, High Performance, Power Saving and System
Default preferences, best-effort NVIDIA PRIME / Mesa PCI selection with a
bounded preflight in a separate Qt GL process, environment override precedence
and unchanged original environment on failed or wrong-vendor probe. Show
actual renderer and startup outcome. Benchmark a fixed real eight-frame High
quality offscreen scene; record setup and warm render times, copy report,
cancel between frames and preserve editable artwork. No driver/system changes,
no forced hardware claims, no schema changes. Validate policy, actual probe,
persistence, artwork preservation, cancellation and installed candidate. Owner
physical Intel/NVIDIA validation and 1.0 release approval remain required.

## Release-readiness follow-up — v0.9.0-dev8 (advanced benchmark)

Owner supplied dev7 reports confirming actual RTX 4060 and Intel Arc
rendering on Linux Mint; the owner later noted the Power Saving preference
may not have been saved, so these reports establish the renderer, not the
precise saved mode. Same 960 × 540 v1 test: NVIDIA 375 ms / 25.09 warm FPS,
Intel 266 ms / 38.67 warm FPS; Intel 29.1% lower elapsed time for that fixture.
All five dev7 CI workflows passed. This does not establish a general winner.

Owner approved an advanced benchmark with full native 1080p High, 4K Ultra
and tiled 8K Ultra workloads, complex textures/lighting and 24-frame
animation; memory/AA/tiling and measured first/warm time reports. Compare
supported hybrid adapters in isolated cancellable processes using original
launch environment. Validate actual distinct renderer, equal workload,
AA/tiling, completion and 5% time margin before recommendation. Optional
explicit save to Automatic, scoped to detected pair and matching driver
probe; no unapproved system changes. Preserve quick benchmark and artwork.
Validate source and installed native-resolution runs, policy (winner/tie/
failure/quality mismatch), cancellation, project preservation and prior
regressions; owner physical comparison and 1.0 approval remain pending.

## Owner-requested branding refinement — v0.9.0-dev8.1

Replace the generic graphics launcher icon with an original, beveled cyan
3D R monogram on a charcoal plate. Install native 16, 22, 24, 32, 48, 64,
128, 256 and 512 px icons alongside their scalable master; embed the PNGs
for Qt window/taskbar icons with matching desktop identity. Validate
installed launcher lookup, native image sizes, alpha, window inheritance,
and regressions. This is a branding-only update, not a new keep-running
system tray service or approval of the broader dev9 stability scope.

### 0.9.0-dev9 — Advanced Animation Studio
Native template expansion, grouped motion and whole-artwork keyframes; retire the experimental legacy project import. Verify gallery, actual scoped render/export, native project compatibility and installed candidate before further release work.

### 0.9.0-dev10 — Professional Animation Timeline
Independent hierarchical lettering and panel tracks, camera and three lights, keyframe dragging, easing controls, sampled motion sequencing, real artwork preview, and portable motion-only presets. Verify deterministic rendering, export, undo/redo, and native schema 18 compatibility before owner GPU acceptance.

## Approved 0.9.0-dev11 multi-scene and object-layer foundation
Add a separate Production Studio with editable nested artwork layers, XYZ transforms, shared 3D depth and lighting, per-scene and per-layer motion/timeline, overlapping scene transitions, bounded portable documents and full production video/sequence export. Preserve dev10 designer and existing native project format. The cancelled animation browser expansion is not included. Candidate QA: headless persistence and timing, real GL shared-depth and SVG/text regression, widget editing, export, installed package; previous regressions and physical Intel/RTX verification are still required before release. Initial limits and remaining production-specific recovery/full designer integration are documented in Help.

## Approved 0.9.0-dev12 independent lettering transformations

The owner reported that rotating a custom SVG arrow did not rotate the raised lettering. Add a dedicated main designer panel for independent lettering width/height, X/Y position, in-plane rotation, original proportions lock, one-click copying the SVG angle, and reset. Keep support sizing stable; remap text cursor, cut-out contours and animation-group pivots. Test old and new project schemas, undo/redo, image/model/animation exports, and installed candidate. Physical GPU validation remains a separate step.

## Approved 0.9.0-dev13 corrective update

The owner approved fixes only, from the dev12 baseline review: MP4/WebM colour accuracy, the creator credit and changelog, clipped Properties headings, the soft Production Studio preview, and a reliable extended Production Studio checklist run on source and installed builds. No schema change. Physical Intel/RTX acceptance is still required. Deferred: clearer toolbar access to Production Studio as a small follow-up, and Production Studio crash recovery and rolling backups for dev14.

## Approved 0.9.0-dev14 Production Studio protection

The owner accepted dev13 and approved Production Studio crash recovery, the last three saved versions, one Recovery & backups list for artwork and productions, and clearer toolbar buttons for both studios. File formats are unchanged and production copies are kept in separate folders, so dev13 remains a safe rollback. Not included: a high colour accuracy (4:4:4) video export, a wider Production Studio redesign and recovery of Undo history.

After trying dev14 the owner asked for one **Animation ▾** toolbar dropdown in place of the separate animation buttons (dev14.2).

## Approved 0.9.0-dev15 one window at a time

The owner approved a single open window: a second launch brings it forward, and a project file opens in it after the usual unsaved-changes question. Two projects can no longer be open side by side.

## Approved 0.9.0-dev15.1 new application name

The owner renamed the application from RBSB 3D Maker to RBSB 3D Text Maker and approved the rename as its own build. Names people read change; the package, command, settings file, data folders, file formats, icon and repository do not. Dev15 remains a safe rollback.

## Approved 0.9.0-dev16 Production Studio speed

The owner approved fast editing, background saving, 100 grouped Undo steps with a memory limit, and a playback report, with the save rules agreed with the independent reviewer. File format, layout, rendering and export are unchanged, so dev15.1 remains a safe rollback. Later stages (workspace layout, built-in timeline, direct editing on the preview and the 1.0 candidate) are proposals that each need approval.

The owner approved 0.9.0-dev16.1, which corrects the memory limit of Undo and Redo after the independent review of dev16. dev16 remains the rollback.

## Approved 0.9.0-dev17 Production Studio workspace

The owner approved the new workspace from a plan with mock-ups: larger preview, scene strip with pictures, layer list with an eye and a padlock, folding property sections, menus for less frequent commands, and a position that stays in place while editing. File format, rendering and export are unchanged, so dev16.1 remains a safe rollback.

The owner approved 0.9.0-dev17.1, which corrects layer commands used during playback after the independent review of dev17. The rollback is dev16.1, not dev17.

The owner accepted dev17.1 and approved 0.9.0-dev18, keyframes inside the Studio, after the independent review of its plan. File format, rendering and exports are unchanged, so dev17.1 remains a safe rollback.

Independent review of dev18 found that the preview of the Timeline window could use another layer, or none, if the production changed behind it. The owner approved 0.9.0-dev18.1, which corrects this and adds the missing checks.

## Approved 0.9.0-dev19 Learning Centre, stage 1

The owner accepted dev18.1 and approved stage 1 of the plan in `docs/learning-centre/PLAN.md` after its independent review: the practice window, as an exception to a single open window, the Learning Centre, and lessons 1 to 3. File format, rendering and exports are unchanged, so dev18.1 remains a safe rollback. Stages 2 and 3, moving objects on the preview, and the 1.0 candidate are proposals that each need approval.

The first laptop test of dev19 found the lessons useful, but choosing Next after every finished step tiresome. The owner agreed to 0.9.0-dev19.1, in which a finished step goes to the next one by itself, with a way to stay and a setting to switch it off. This accepts neither dev19 as a whole nor stage 2.

Independent review of dev19.1 found a step that ended before its instruction was complete, and a doubt about quick presses of Next. 0.9.0-dev19.2 corrects both within the same agreed scope.

The owner's laptop test found the keyframes lesson good but its end unclear. The owner approved 0.9.0-dev19.3, which gives every lesson a Finish button, a confirmation and a lasting tick. Stage 2 is not part of it.

The owner's test of 0.9.0-dev19.3 stopped at step 3 of the keyframes lesson: the left half of the first key could not be clicked. 0.9.0-dev19.4 corrects only that and its message. The owner tested it on the laptop and reported that it worked perfectly.

## Approved 0.9.0-dev20 Learning Centre, stage 2

After that test the owner approved stage 2 of the plan: lessons 4 to 8 (saving, Undo and recovery; timing and transitions; easing and tracks; camera and lights; exporting a video), and categories and search in the Learning Centre. File format, rendering and exports are unchanged, so dev19.4 remains a safe rollback. This approves no merge and no release. Stage 3, moving objects on the preview and the 1.0 candidate each still need approval.
