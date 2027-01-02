# Learning Centre: plan and mock-ups

**Created By Shane BlackbuRn**

Status: Shane approved stage 1 after James reviewed the plan, and it is built as 0.9.0-dev19. After testing 0.9.0-dev19.4 Shane approved stage 2, and it is built as 0.9.0-dev20. Stage 3 is a proposal that needs its own approval. Written for 0.9.0-dev18.1.

## The idea
The app gets short guided lessons. Each one opens a practice copy of the app, points at the real buttons, and waits for you to do each step yourself. Your own artwork and productions are never opened in a lesson.

**Why now:** the Studio has gained scenes, layers, transitions and keyframes, and the only guidance is Help articles. Help opens from the main window, and there is no Help button inside the Studio, where most of the new features are.

**It works if** someone who has never used the Studio can finish *Your first production* and *Your first keyframes* without asking anyone, then repeat both in their own work.

## What it looks like
These pictures are real dev18.1 screens with the new parts drawn on top. Wording, step numbers and positions are examples.

### 1. Learning Centre
Opens from **Help > Learning Centre** and from a new **Learn** button in the Studio. Lessons show whether they are finished and can be repeated at any time.

![Learning Centre](1-learning-centre.png)

### 2. One offer on first start
Shown once, without blocking the window. It never appears over a recovery offer or a file you opened.

![First offer](2-first-offer.png)

### 3. A step in the main window
An orange outline marks the real button. The card says what to do, why, and what it is waiting for.

![Step in the main window](3-first-text.png)

### 4. A step in the Studio
![Step in the Studio](4-add-layer.png)

### 5. Adding a keyframe
![Adding a keyframe](5-add-key.png)

### 6. A mistake, in the smallest Studio window
The card explains what happened and how to put it right. Nothing is marked wrong or lost. You can drag the card if it covers something.

![A hint after a mistake](6-small-window-hint.png)

### 7. Finished
![Finished](7-finished.png)

## How a lesson behaves
- **Next** becomes available when the result is right, however you got there: button, menu or keyboard. Since 0.9.0-dev19.1 the lesson then goes on by itself after a short pause, because clicking Next each time was tiring in real use. **Stay here** and a setting give time to read.
- **Back** returns to the start of the step before.
- If you undo a finished step, **Next** switches off again.
- **Do it for me** is the Skip button. It says what it is about to do, does it, and shows the result, so later steps still work. A lesson finished this way is marked **Finished with help**.
- **⋯** holds Restart lesson, Read the Help article and Leave lesson.
- Leaving keeps your place. **Continue** starts a fresh practice copy at the same step.
- The card moves into any window the lesson opens, such as a colour window, because the window behind cannot be used then.

## Lessons
Times are estimates until real people have tried them.

| | Lesson | Area | Stage |
|---|---|---|---|
| 1 | Your first 3D text | Start here | 1 |
| 2 | Your first production: scenes and layers | Production Studio | 1 |
| 3 | Your first keyframes | Production Studio | 1 |
| 4 | Saving, Undo and recovery | Start here | 2 |
| 5 | Timing and transitions | Production Studio | 2 |
| 6 | Smoother movement: easing and tracks | Production Studio | 2 |
| 7 | Camera and lights | Production Studio | 2 |
| 8 | Export a video | Export | 2 |
| 9 | Colours, materials and light | Design | 3 |
| 10 | Buttons, boards and SVG artwork | Design | 3 |
| 11 | Ready-made motion | Motion | 3 |
| 12 | Export a picture or 3D model | Export | 3 |

### The three lessons in stage 1
**Your first 3D text:** type a word; choose a font; change the depth; change the edge; change the front colour; turn the artwork with the mouse; undo and redo; finish.

**Your first production:** look around the Studio; play the example; add a text layer; change its words; move it; add a second scene; choose a transition; play the result.

**Your first keyframes:** open the Keyframes panel; start keyframes; select the first key; turn it; add a key in the middle; change it; drag a key; change how it eases to the next; play the result.

### The five lessons in stage 2
The owner also asked that keyframes be easier to find afterwards, in a normal project. So lesson 3 has a last step that opens **Timeline / Keyframes…**, and each Studio lesson ends with the way from **Animation** to **Production Studio**.

**Saving, Undo and recovery:** make a change; save; undo after saving; redo; change something else; make a recovery copy; what to do after a crash; save once more.

**Timing and transitions:** choose the first scene; change its length; choose a transition; make it longer; look at the middle of it; play the result.

**Smoother movement:** watch it first; select the first key; choose an easing; add a track for one word; move the word; play the result.

**Camera and lights:** turn the camera; add a reflection; choose the scene in Keyframes; start camera keyframes; select the first key; zoom; add a light track; let the light come up; play the result.

**Export a video:** frames per second; check it; save; the kinds of file; export a small test.

They follow in the order of the Learning Centre: lesson 4 comes right after lesson 1, because both are in Start here. **Start next tutorial** uses the same order.

## Keeping your work safe
**Recommended:** each lesson runs in a second, separate copy of the app called the practice window. The graphics benchmark already runs as a separate process in a similar way.

- It starts with a built-in example and is never told about your open project.
- It has its own temporary folder for recovery copies, settings, saves and exports.
- New, Open, Import, Save As and Recovery are blocked in it, by every route and not only in the menus. Save and Export go to the practice folder without asking for a place. Since 0.9.0-dev20, so does **Create recovery copy now**, which lesson 4 uses.
- There is never more than one practice window, and a lesson cannot start another.
- Your main window stays open and unchanged, including unsaved work. Double-clicking a project still opens it there, never in the practice window.
- If the practice window crashes, your main window keeps running and says your work is not affected.
- Closing the practice window deletes its folder. Anything left by a crash is removed at the next start, but only after checking that it is a practice folder, that it is yours, and that no practice window is still using it.
- If your main window closes or crashes, the practice window closes too.

**This is an exception to "one window at a time" (dev15)**, which exists so two projects are not open side by side. The practice window holds no project of yours and is clearly named. It uses extra memory and graphics memory while open, which stage 1 will measure.

**What this protection is:** the app itself refuses to touch your files. It is not a locked-down sandbox made by the operating system, and graphics drivers and the desktop may still write their own caches.

## Approaches considered
| | Good | Not so good |
|---|---|---|
| **Guided lessons in a practice window (recommended)** | You learn by doing. Strongest protection for your work. | Most work to build. Two copies run during a lesson. |
| Guided lessons in your main window | One window, less memory. | Must put your project away and bring it back. A fault there could cost you work. |
| Pictures and video in Help | Quickest to make. | You only watch. Videos go out of date when a button moves, and make the installer bigger. |

## Reading, keyboard and offline use
- No internet, account or tracking. Lessons are text and small examples inside the installer.
- Everything works from the keyboard. Focus moves to the card only when you ask for it, so typing in a step is never interrupted.
- Screen readers are given the instruction, the hint and the name of the marked control.
- The outline is a thick line as well as a colour. No flashing or movement.
- Checked at 100, 125, 150, 159 and 200% scaling, in the dark and light interface, and in the smallest windows.

## For the builder
- Lesson text and steps live in one data file, like `docs/help_topics.json`. Each step names its control, its completion rule and its starting example. Rules are checked against the project itself, not against clicks.
- Controls are found by object name. The Studio mostly has these; several main window controls need one added.
- `Window` already accepts its own protection folder. Practice mode adds its own settings path and a start option handled like the other helper processes, outside the single-window lock.
- The practice process reports progress to the main window over its output, as the benchmark does. Only the main window writes the real settings.
- The card and outline are ordinary child widgets. The outline ignores the mouse. Neither is drawn into exports.
- **File access:** refuse in the handlers, not only by hiding menu entries. Cover shortcuts, files opened from the desktop, drag and drop, pasted files and links, recent files, importers, texture and artwork pickers, recovery, Save As, and the export helpers.
- **Paths:** settings, data, cache, temporary files, logs, recovery and output, including those of helper processes, go into one unique practice folder. Every write is checked against its real path, so links and `..` cannot lead outside. Reads are limited to lesson files and what the app needs to run. No live project path or data is passed in.
- **Messages from practice** are limited in size and checked. Only known lessons and steps are accepted as progress.
- **Checkpoints:** Back, Restart, Continue and Do it for me rebuild the same built-in state each time.
- Outside practice mode, no lesson code runs apart from the menu entry, the Learn button and the single offer.

## Stages
Each stage is a separate build that needs Shane's approval.

1. **Foundation:** practice window, lesson card, Learning Centre with saved progress, the single offer, and lessons 1 to 3. James reviews it and Shane tries it before any more lessons are written.
2. **Studio and export:** lessons 4 to 8, categories and search, and corrections from stage 1.
3. **Design and the rest:** lessons 9 to 12.

Stage 1 would also give each test process its own folder, as James suggested after dev18.1.

**Order:** I recommend stage 1 before moving objects on the preview. More Studio features will not help until the present ones are easy to learn. Stages 2 and 3 can be fitted around other work.

## Stage 1 is accepted when
1. All three lessons can be finished with the mouse, and again with the keyboard only.
2. Every step is completed by a correct action, not by a wrong one, and gives a hint for the likely mistakes.
3. Back, Do it for me, Restart, Leave and Continue work from every step.
4. With unsaved artwork open, a full lesson, a cancelled lesson and a killed practice window each leave the main project, its Undo history, recovery copies, saved versions and settings unchanged, apart from lesson progress.
5. The app creates, changes or deletes no file outside the practice folder from the practice window, by any route listed under File access.
6. The card never covers the control it points at, at every tested size and scaling.
7. Existing checks pass, and the image, video and model checks give the same results as dev18.1.
8. With no lesson open, playback and start-up show no slowdown against dev18.1.
9. If the practice window cannot start, or graphics memory runs out, a clear message appears and the main window keeps working.
10. The main window stays responsive during a lesson. Extra graphics memory is measured on Shane's Intel and RTX cards.
11. Shane finishes lessons 2 and 3 on the laptop without outside help and without using Do it for me.

## Testing
- **Automatic:** every lesson is played through with real clicks and keys, from the source build and the installed package, on GitHub as well. A step whose control was renamed, hidden or moved away fails the check, so lessons cannot quietly go out of date.
- **Safety:** place test files in the user folders and compare checksums of them, the real project, backups, recovery copies and settings before and after each ending in point 4. Watch which files the practice window writes. Include links that point outside, both windows in use at once, a failed start, a crash of either window, and old practice folders.
- **Undoing a step:** Next must switch off again, and other routes to the same result must count.
- **Fault checks:** remove each protection in turn and confirm that a check notices.
- **By hand:** a real desktop session, then the laptop with Intel and RTX graphics.

## Going back
Project and production files do not change. Lesson progress is stored under its own names in the settings file, which dev18.1 does not read. Installing dev18.1 again should therefore be a complete rollback; this will be tested in both directions.

## Not included
Videos, voice, online content, scoring, other languages, lessons made by users, lessons about your own project, keeping a practice project, and any change to how the designer or Studio works.

## Risks
| Risk | What we do |
|---|---|
| Lessons go out of date as the app changes | The automatic play-through fails when a control changes |
| Two copies are too heavy for a graphics card | Measure it in stage 1, use small examples, show a clear message if the practice window cannot start |
| Windows provided by the desktop cannot be marked | Practice saves and exports do not use file windows |
| The offer annoys experienced users | Shown once, never blocks, one click to dismiss |
| A lesson is confusing | Only three are built first, and real use decides the changes |

## Decision for Shane
Approving stage 1 means approving all of these:
- building the foundation and lessons 1 to 3
- a separate practice window as an exception to one window at a time
- doing this before moving objects on the preview

It does not approve stages 2 and 3, a merge or a release.
