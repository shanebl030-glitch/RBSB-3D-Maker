# dev18 plan: keyframes inside Production Studio

**Created By Shane BlackbuRn**

For Shane's approval and James's review. Nothing here has been built. The pictures are design mock-ups, not working screens.

- `dev18-main.png`: panel open, 1280 × 820
- `dev18-small.png`: panel open, smallest window, 1040 × 660
- `dev18-closed.png`: panel closed

## What you would notice
1. **A Keyframes panel** between the play controls and the scenes. Click its title to open or close it. It starts closed, and the Studio remembers your choice.
2. **You see the whole production while you animate**, with every layer, light and shadow. The Timeline window also draws the scene, but covers the Studio while you work.
3. **Times in seconds**, not 0–1000.
4. **The selected key's values appear at the top of the properties**, with its easing curve.
5. **Every change is an ordinary Undo step.** There is no Apply button.

At 1280 × 820 the mock-up preview stays full width with the panel open. At 1040 × 660 it is almost full width.

## What the panel does

| Action | How |
|---|---|
| Choose what to animate | Selected layer, or Scene: camera, lights and whole scene |
| Move to a moment | Click or drag on the ruler |
| Add a key | **Add key**, at the current moment |
| Move a key | Drag the diamond, type a time, or Alt+← / Alt+→ for one frame |
| Change a key | Edit its values in the properties |
| Delete a key | **Delete key**, or Delete while the panel has focus |
| Add a track | **+ Track**: whole layer, lettering, board, word, line, character; camera and lights for a scene |
| Turn a track off or on | The eye beside it |
| Insert motion, presets, remove track, length, loop | **⋯** menu |

The **Timeline window stays**, in the Studio and in the main designer, and works as now.

## Rules
- **Existing motions are never changed silently.** If a layer uses a ready-made motion, the panel names it and offers **Turn into keyframes…**. Some motions cannot be converted exactly, and some not at all. The panel says so before changing anything.
- **Length:** new keyframes use the scene's length, the production's frame rate and no loop. Existing animations keep their own length, rate and loop. If that length differs from the scene's, the ruler marks where the animation ends or repeats.
- **Changing an animation's length** stretches its keys, as now. Changing the scene's length does not.
- **The last part of a scene that overlaps the next** is shaded. Clicking there shows the blended picture and keeps the scene you are editing selected. Today the slider selects the next scene at that moment.
- **Playback:** using the panel pauses first, at the layer you selected, as in dev17.1.
- **One drag is one Undo step.** Escape cancels it. Dropping a key where it started adds no step.
- **Keys cannot cross or share a time.** The first and last keys can be moved. A track keeps at least one key.
- **Locked layers** can be viewed but not changed.
- **Changed wording:** tracks for words or letters that no longer exist are kept and marked "not in this text".

## Not in dev18
- Dragging objects on the preview, and new transitions (dev19).
- Selecting several keys, copying keys, separate curves for each value, zooming the ruler.
- Any change to the file format, rendering or exports.

## Known limit
Key times are saved as 1/1000 of the animation's length. At 30 frames per second, an animation longer than about 33 seconds cannot place a key on every exact frame; the panel would show the time actually saved. Removing this limit needs a file format change, so it is not proposed here.

## How it would be built
1. **Timeline window test first.** Add the direct playback test James asked for. It checks existing behaviour, so it should pass at once; it is shown to work by removing the protection and seeing it fail.
2. Write tests for the rules above and see them fail.
3. Move the track drawing and key rules out of the Timeline window so both use the same code. The Timeline window's existing tests must pass unchanged.
4. Add the panel, key properties and menus.
5. Update Help, run all checks, and deliver the installer with the dev17.1 rollback.

Saving, recovery, rendering and export code would not be rewritten. Any existing test that has to change would be listed for James.

## Tests
- **Timeline window during playback:** open it for a layer and for a scene, wait past the natural end, then accept and cancel, with a filled and an empty last scene. Check the exact content, one Undo, and that other scenes are unchanged.
- **Panel during playback:** the same checks for every panel action.
- **Same result as the Timeline window:** the same keys entered both ways give identical saved files and frames.
- **Every action** by mouse and by keyboard, including Escape during a drag, locked layers, 64 tracks and 64 keys.
- **Conversion:** nothing changes until confirmed; one Undo restores the original motion exactly.
- **Length:** animation shorter than, equal to and longer than the scene, looping and not.
- **Overlaps:** every transition type, including scenes with no moment of their own.
- **Undo, saving and crash recovery** of key edits, including an edit during a save.
- **Faults put in on purpose:** each protection removed in turn must make a test fail.

## It passes when
- All the tests above and all existing checks pass from source and from the installed package, and all GitHub workflows are green.
- Files saved without key edits, and all exports, match dev17.1.
- Files with edited keys open in dev17.1 and give the same frames, and crash copies recover in both directions.
- Key edits, selection and Undo stay under 30 ms (95th percentile, without drawing), with 96 layers and with 64 tracks of 64 keys.
- Playback with the panel closed is no less smooth than dev17.1 on the same production and window size. With it open, it is measured and reported.
- No text is cut off or overlapping at 1280 × 820 and 1040 × 660, at 100%, 125%, 150% and 200% scaling.
- You approve it on your laptop.

## Rollback
dev17.1, included with the installer. The file format does not change, so dev17.1 would open everything dev18 saves. This would be tested, not assumed.

## Main risks
- **Editing in the overlap** is the hardest rule, because the position belongs to the next scene there. It gets its tests first.
- **Names of words and letters** need the lettering to be built, which may be slow for long text. It would be done only when the panel is open and kept until the text changes.
- **Less height for the preview** while the panel is open.
- **Sharing code with the Timeline window** could affect the main designer, so its tests must pass unchanged.

## Still outstanding, not passed
Playback reports on Intel and RTX at the new preview size, with the late-frame gate still open. Crash recovery, double-clicking a project and switching graphics card on the laptop. Wayland, a full Cinnamon session and a real power cut are untested. The dev8 benchmark will not be repeated.
