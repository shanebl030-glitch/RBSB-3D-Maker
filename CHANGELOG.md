# Changelog

**RBSB 3D Text Maker** — Created By Shane BlackbuRn

Development candidates only; none of these is a production release.

## 0.9.0-dev20 — Five more lessons, categories and search

### Added
- **Saving, Undo and recovery**, **Timing and transitions**, **Smoother
  movement**, **Camera and lights** and **Export a video**. As before, you do
  every step yourself in a practice window, and your own work stays as it is.
- The Learning Centre shows how much of each category is finished. Choose one
  category, or search for a word such as "camera" or "save" (Ctrl+F).
- The window for a new keyframe track explains the step while you are in a
  lesson, like the other windows do.

- Your first keyframes ends with a new step, **Find it in your own project**.
  Every Studio lesson ends by saying where the same is in your own project.

### Changed
- The **Timeline…** buttons in Production Studio are now called
  **Timeline / Keyframes…**. Tooltips, the Keyframes bar below Play and the
  Timeline window say that each diamond (◆) is a keyframe. Found in the
  owner's test: after the lesson, the keyframes were hard to find in a normal
  project.
- **Start next tutorial** after Your first 3D text opens Saving, Undo and
  recovery, which is now the second lesson in the list.
- **Create recovery copy now** works in the practice window. Its copy stays in
  the practice folder.

Apart from these names and hints, the designer, the Studio, project files and
exports work as before. Progress
from earlier versions is kept.

## 0.9.0-dev19.4 — The first key can be clicked anywhere

### Fixed
- The left half of a key at the very beginning did not react to the mouse, in
  the Keyframes panel and in the Timeline window. A click there even
  deselected the key. In step 3 of "Your first keyframes" this looked like the
  right key being refused.
- That step said "That is another key" when no key was selected at all. It
  now says so only when another key is selected.

Found in the owner's laptop test of 0.9.0-dev19.3.

## 0.9.0-dev19.3 — A clear end to every lesson

### Fixed
- The last step has **Finish** instead of Next, and the card then says
  **Tutorial completed**. Like the other steps it also gets there by itself,
  3 seconds after the result is right, unless you choose Stay here or have
  switched that off.
- Completion is saved as soon as the last action is right. Before, closing the
  window at that point lost it.
- The Learning Centre shows **✓ Completed**, also for lessons done with help.

### Added
- **Return to Learning Centre** and **Start next tutorial** at the end.

Found in the owner's laptop test. Progress from earlier versions is kept.

## 0.9.0-dev19.2 — No step is skipped

### Fixed
- **Play the example** in Your first production asks you to play and then stop.
  It went on while the example was still playing. Now it waits until you stop.
- Pressing **Next** several times quickly could skip a step that was already
  done when it began, also when the lesson had just gone on by itself. Such a
  step now ignores Next for its first 1.2 seconds, and waits for Next instead of going on by itself.
- **Next** checks the result again at the moment you press it, so a result that
  was just undone never counts.

Found by the independent review of dev19.1. Nothing else has changed.

## 0.9.0-dev19.1 — Lessons go on by themselves

### Changed
- When you finish a step, the lesson goes to the next one after a short pause:
  1.5 seconds without input, or 3 seconds in steps with typing, numbers,
  sliders, colours or playback.
- It waits while a mouse button is held, a menu, list or dialog is open, or
  another window is in front, and stops waiting when the result is undone.
- **Next** still goes on at once. **Stay here** keeps the step open until Next.
- You still choose Next after **Do it for me**, in the page that only explains
  the Studio, and in the last step of each lesson.

### Added
- **⋯ → Go to the next step automatically** in the card. Switched off, lessons
  work as in dev19. The choice is remembered.

Lessons, file format, rendering and exports are unchanged. dev19 and dev18.1
ignore the new setting.

## 0.9.0-dev19 — Learning Centre, first three lessons

### Added
- **Help → Learning Centre**, and **Learn** in Production Studio: guided lessons
  in which you do every step yourself. Your first 3D text, your first
  production, and your first keyframes.
- Each lesson opens a separate practice window. Your own work stays open and
  unchanged, and practice work is deleted when the window closes. This is the
  one exception to a single open window.
- A card says what to do and why, and an orange line marks the control. **Next**
  comes on when the step is really done, in any way, and goes off after Undo.
  **Back**, **Do it for me**, Restart, and Continue later are always possible.
- Lessons can be done with the keyboard alone. **F7** goes to the marked
  control and **F6** to the card. Both keys work only in the practice window.
- One offer of the first lesson at the first start. It never returns.

### Tests
- Every lesson played with the real mouse and with the keyboard only.
- The user's files, settings and Undo before and after a finished, a cancelled
  and a killed lesson.
- Each run of the keyframe checks now has a file of its own.

### Known limits
- Fonts installed only for your own user, and some input methods, may be
  missing in the practice window.
- Saving, opening and exporting your own files is switched off there.

File format, rendering and exports are unchanged. Lesson progress is stored in
the settings file under names that dev18.1 ignores.

## 0.9.0-dev18.1 — Timeline preview keeps to its own layer

### Fixed
- The Timeline window of Production Studio previewed whatever was selected at
  that moment. If its layer disappeared while the window was open, the app
  closed unexpectedly. It now previews a copy made when it opens. dev17.1 and
  dev18 have this fault. It was found in review and reproduced only by a test;
  no way to cause it by hand is known, because the window blocks the Studio.
- **Light colour** and **Insert motion** in the Keyframes panel change nothing
  if another key or track was selected while their window was open.

### Changed
- While a production plays, the open Keyframes panel draws only its time marker
  again, not the whole panel.

### Tests
- The preview with its layer deleted, or an empty scene selected, behind it.
- Exported frames of the same edits made in the panel and the Timeline window.

File format, rendering, exports and layout are unchanged.

## 0.9.0-dev18 — keyframes inside Production Studio

### Added
- A **Keyframes** panel between the play controls and the scenes, for the
  selected layer or for the scene, its camera and its lights. Click its title
  to open or close it; it starts closed and the choice is remembered.
- Times in seconds of the scene. Add, drag, type, step by one frame with
  Alt+arrows, and delete keys while the whole production stays in view.
- The values of the selected key are at the top of the properties.
- Every change is an Undo step. One drag is one step, and Escape cancels it.
- **Turn into keyframes…** for layers and scenes that use a ready-made motion.
  It first says whether the result is the same, similar or not possible.

### Unchanged
- The Timeline window, the file format, rendering and exports.

### Known limits
- Key times are saved as 1/1000 of an animation. In one longer than about 33
  seconds at 30 frames per second a key cannot be on every exact frame; the
  time that is really saved is shown.
- In a layer that has keyframes, changing the length of its scene does not
  stretch them. Use **⋯ > Animation length…**.

## 0.9.0-dev17.1 — layer commands during playback

Use this instead of dev17.

### Fixed
- Text, Font, Colour, adding an SVG or artwork, and Save artwork left playback
  running behind their window. When it ended, the last scene was selected, so
  the command could change or save another layer, or close the application if
  that scene was empty. Playback now pauses at the selected layer first.
- If the production changes while such a window is open, nothing is changed and
  a message says so.
- Opening a layer menu or using a property field pauses playback, so a name or
  number being typed is not lost or given to another layer.
- Alt+left and Alt+right always move the highlighted scene during playback.

### Known limits
- A scene with the longest possible transition on both sides may have no moment
  of its own. Selecting it shows its last moment before the next transition.

## 0.9.0-dev17 — new Production Studio workspace

Project files, rendering and exports are unchanged.

### Changed
- The preview is about 27% wider and taller in the standard window.
- Scenes are a strip along the bottom, with a picture, the length, the number of
  layers and the transition to the next scene.
- Each layer has an eye (visible) and a padlock (locked) in the list. Drag
  layers and scenes to change their order; a drag is one Undo step.
- Properties are in sections that fold away. The Studio remembers which are open.
- New, Open, Save as and Recovery & backups are in the File menu. Adding a layer
  is in + Add. Commands for the selected layer, the selected scene and playback
  are in the ⋯ buttons; right-clicking a layer or scene opens the same menu.
- Keys for the list in use: F2 rename, Ctrl+D copy, Delete, Alt+arrows move.
- Editing, Undo and Redo keep the preview at the same moment instead of
  returning to the start of the scene.
- Selecting a scene shows its first moment after any transition into it. Moving
  the position slider selects the scene shown there.
- Play starts from the current position. Restart goes back to the beginning.
- A scene command or click during playback acts on the highlighted scene.
- Return in a name or number field no longer presses a button.

### Known limits
- Keyframes still open in their own window, and objects are moved with numbers,
  not on the preview.
- The larger picture takes longer to draw. On software graphics, playback showed
  about one late frame in 1,200; at the former picture size it was unchanged.
- A window at the smallest size needs a screen of at least 2080 × 1320 pixels at
  200% scaling.

## 0.9.0-dev16.1 — Undo memory limit

### Fixed
- The 512 MB limit for images kept by Undo was checked before a change instead
  of after it, and did not count Redo. Removing a layer or scene with large
  images could exceed it until the next change. It now covers Undo and Redo
  together and is applied after every change, Undo and Redo.

### Known limits
- The nearest Undo step and the nearest Redo step are always kept, even above
  the limit, so the last action can be reversed.

## 0.9.0-dev16 — faster Production Studio

Project formats, the layout, rendering and exports are unchanged.

### Changed
- Editing, selecting layers, Undo and Redo no longer slow down in productions
  with large images. The Studio compares image fingerprints instead of encoding
  every image again after each action.
- Saving runs in the background and the window keeps working. The file gets
  exactly what was on screen when Save was pressed; later changes stay unsaved.
  Pressing Save again queues the newer version.
- New, Open, recovery, export and closing wait for a save, with a short message.
- Undo keeps 100 steps instead of 20. Quick changes of one control, such as a
  held arrow, count as one step. If images used only by Undo take more than
  512 MB of memory, the oldest steps are dropped.

### Added
- **Playback report…** in Production Studio plays for 10 seconds, then shows how
  smoothly it ran, with a button to copy the result.

### Fixed
- The Help page for Production Studio said that automatic recovery was missing.

### Known limits
- Saving a very large production still takes several seconds, and opening one
  still pauses the window.
- Work changed during a save gets its recovery copy when the save ends.

## 0.9.0-dev15.1 — new name: RBSB 3D Text Maker

The application was called RBSB 3D Maker until 0.9.0-dev15. Entries below keep
the name used at the time. Project formats, the layout and the icon are
unchanged.

### Changed
- Windows, messages, About, the Help Centre, the Mint menu, the project file
  description, the installer description and the README use the new name.
- Copied graphics reports and the line naming the application inside exported
  STL, PLY, OBJ and 3MF files use it too. The models themselves are unchanged.

### Kept on purpose
- The package and command are still `rbsb-3d-maker`, so this version replaces
  the previous one instead of installing beside it.
- The settings file, recovery copies, backups and animation presets stay where
  they are. The settings file keeps the former name so that the saved graphics
  card choice is not lost.

## 0.9.0-dev15 — one window at a time

Project formats and the layout are unchanged.

### Changed
- Starting RBSB 3D Maker again brings the open window to the front instead of
  opening a second one. Two projects can no longer be open side by side.
- Double-clicking an `.rbsb3d` file opens it in that window, after the usual
  question about unsaved changes. It waits while a dialog, Production Studio or
  an export is in use. A project that is already open is not loaded again.
- If the open copy does not answer for 20 seconds, a message explains why and
  offers to try again.

### Known limits
- An older version left open during an update is not detected.
- Not tested on a Wayland desktop, which may only mark the window in the
  taskbar instead of bringing it to the front.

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
