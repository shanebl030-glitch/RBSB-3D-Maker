# Changelog

**RBSB 3D Maker** — Created By Shane BlackbuRn

Development candidates only; none of these is a production release.

## 0.9.0-dev13 — corrective update

Fixes found in the dev12 baseline review. Project files are unchanged: dev13
opens and saves the same `.rbsb3d` and `.rbsbshow` formats as dev12.

### Fixed
- **Video colours:** MP4 and WebM exports are converted and labelled with the
  standard for their size (BT.709 for HD, BT.601 for SD). Previously they were
  unlabelled BT.601, which players show with shifted colours in HD.
- **Production Studio preview:** drawn at the real resolution of the preview
  area, including display scaling, instead of an enlarged 640 × 360 image. The
  Professional timeline preview, which shares this code, is corrected too.
  Playback may lower the resolution to stay smooth and sharpens when paused.
  Previews are limited to 2560 × 1440 pixels; larger areas are filled by
  enlarging that picture. Export rendering is unchanged.
- **Properties headings:** letters are no longer clipped and icons are centred.
- **Version text:** Help reported dev10. The version now has a single source.

### Added
- Creator credit in Help → About, the Help Centre and the documentation.
- This changelog, also installed with the package.
- Tests for decoded video colours, the credit and headings, and the extended
  Production Studio checklist, whose unreliable file-dialog step is corrected.

## Earlier versions

See `README.md` and `docs/ROADMAP.md` for the history up to 0.9.0-dev12.
