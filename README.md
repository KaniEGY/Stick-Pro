# Stick Pro — Rust remake
**Draw. Animate. Create.**

A clean-room Rust implementation of a drawing and 2D animation studio. The existing C++ fork is preserved on its previous branch; no engine files are included in this branch's working tree. The repository's historical commits are retained.

## Current development foundation
- Dark, yellow-accented studio layout with custom line icons, color palette, canvas, layers and timeline.
- Drawing and animation workspaces, pen, translucent marker, whole-stroke eraser, line, rectangle, ellipse and pan/zoom.
- Independent layer keyframes with held exposures, Ctrl multi-selection, horizontal group drag, green selection border, context menu and Delete. Paint locks do not block key deletion. Destination collisions are rejected atomically.
- Layer visibility, opacity, name and creation/deletion; bounded undo/redo history.
- Local JSON .stick projects, validated loading, atomic save, single-frame PNG export and cancellable background PNG-sequence export into a new non-overwriting folder.
- Project settings for canvas dimensions, project name, FPS and frame count; canvas resizing preserves existing document coordinates.
- User-adjustable accent, panel sizing and frame-cell width; accent, zoom and cell width persist locally. Animated toolbar hover transitions.

## Second development milestone
- Separate brush geometry and design system modules; adjustable freehand smoothing, endpoint preservation and single-click drawing/whole-stroke erasing.
- Persisted appearance controls: corner radius, UI scale, dark/light standard widgets, accent and smoothing. Custom canvas/timeline chrome remains dark.
- Brush geometry is separated from the app; freehand smoothing, endpoint preservation and single-click marks are supported.
- Undo/redo stores layer-level deltas for normal edits, with full snapshots only for layer-stack structure changes; history is capped by entry count and estimated memory.
- Automatic recovery snapshots are written every 20 seconds while dirty, restored through a startup choice, and removed after a successful save or explicit discard.
- Timeline drag uses pointer displacement from drag start rather than repeatedly accumulating egui drag deltas.
- Panel widths/heights, corner radius, UI scale, theme, brush smoothing, accent, zoom and timeline cell width persist locally.
- Project and recovery saves are atomic and bounded by the same 64 MiB limit.
- Added unit tests for brush geometry, history deltas, recovery snapshots, and PNG sequence export/cancellation. Pressure, raster brush engine and full runtime UI verification are still pending.

## Keyboard and workflow
- `Ctrl+S`: save; `Ctrl+Z`: undo; `Ctrl+Shift+Z`: redo; `Esc`: cancel the active stroke or erase gesture.
- Tool shortcuts: `B` pen, `M` marker, `E` eraser, `L` line, `R` rectangle, `O` ellipse, `H` pan.
- `Ctrl` + click on timeline keys: multi-select; drag a key to move the selected group; `Delete` removes selected keys.
- Export frames writes `frame_0001.png`, etc. into a newly created `StickPro_Frames` folder (or a numbered sibling), so existing exports are not overwritten. The background job can be cancelled.

## Not yet implemented
A production raster/brush engine, pressure and tilt, custom brush import, masks, blending modes, fill, pixel eraser, selection transforms, KRA/PSD import, video export, artist system, sound, Arabic shaping/localization, advanced workspace presets, a production installer/updater are future work. Preview uses CPU rendering and vector strokes; no feature parity or runtime performance claims. Existing project formats are not compatible with this first model. The reference UI is a design direction, not a screenshot of this application.

## License status
The new source's licensing policy is pending the repository owner's decision. Third-party dependencies retain their licenses. The older fork's history and licensing remain unchanged. Do not treat development artifacts as a public release.

## Build
Install current stable Rust with the Windows MSVC toolchain and Visual Studio C++ Build Tools. Run `cargo test --all-targets --locked`, then `cargo run --release --locked`. The Windows Actions job compiles/tests and uploads an unsigned development EXE only after success. No public release.
