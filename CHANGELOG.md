# Changelog

**RBSB 3D Maker** — Created By Shane BlackbuRn

Development candidates only; none of these is a production release.

## 0.9.0-dev14.3 — safer first saves

Project formats and the layout are unchanged.

### Fixed
- Saving under a new name can no longer replace a file that another program or
  copy of the app creates there at the same moment, even when the backup folder
  cannot be used. The save stops and asks for a different name. This applies to
  artwork and productions.

### Known limits
- Some disks, such as NTFS drives, cannot create the file in one step. The app
  reserves the name with an empty file first, and a crash at that instant can
  leave the empty file behind. Another program that ignores the reservation
  could still write to the name in the last moment before the save completes.

## 0.9.0-dev14.2 — one Animation dropdown

### Changed
- The toolbar has one **Animation ▾** dropdown with Animation Studio, Production
  Studio and Export animation. It replaces the three separate buttons. Menu bar
  entries and shortcuts are unchanged.

### Fixed
- The Export animation icon was almost invisible on the dark theme.

## 0.9.0-dev14.1 — protection corrections

Fixes from the independent review of dev14. No format or layout changes.

### Fixed
- Using Recovery & backups while the first automatic copy was being made could,
  in rare cases, read session details as they changed.
- Two copies of the app saving to the same new file name at the same moment can
  no longer replace each other's work without a backup. This applies to artwork
  and productions, while the protection folder can be written.

## 0.9.0-dev14 — Production Studio protection

Project files are unchanged: dev14 opens and saves the same `.rbsb3d` and
`.rbsbshow` formats as dev13. Production copies use separate folders, which
dev13 ignores.

### Added
- **Production Studio crash recovery:** a recovery copy every 30 seconds while
  there are unsaved changes, made in the background. After a crash the app
  offers it at the next start, and it opens as unsaved work.
- **Last three saved versions** of each production. If the previous version
  cannot be backed up, the save stops, the saved file stays as it was, and
  Save As is offered.
- Recovery & backups lists artwork and productions, clearly labelled, and has a
  button in Production Studio. A status message shows the latest copy.
- Animation Studio and Production Studio buttons on the main toolbar. The menu
  entries are unchanged.

### Changed
- After a crash with both unsaved artwork and an unsaved production, the
  production is offered again after the artwork is recovered.
- Recovery messages say when a disk may be full or read-only.

### Known limits
- A copy is started every 30 seconds. That is not a guarantee: more recent work
  can be lost if a copy fails, is delayed or is still being written.
- Undo history is not recovered.
- Saving a production close to the 96 MiB limit takes longer than in dev13,
  because the previous version is checked and copied first.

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
