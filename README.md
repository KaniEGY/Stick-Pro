# Stick Pro — Rust remake
**Draw. Animate. Create.**

A clean-room Rust implementation of a drawing and 2D animation studio. The existing C++ fork is preserved on its previous branch; no engine files are included in this branch's working tree. The repository's historical commits are retained.

## Current development foundation
- Dark, yellow-accented studio layout with custom line icons, color palette, canvas, layers and timeline.
- Drawing and animation workspaces, pen, translucent marker, whole-stroke eraser, line, rectangle, ellipse and pan/zoom.
- Independent layer keyframes with held exposures, Ctrl multi-selection, horizontal group drag, green selection border, context menu and Delete. Paint locks do not block key deletion. Destination collisions are rejected atomically.
- Layer visibility, opacity, name and creation/deletion; bounded undo/redo history.
- Local JSON .stick projects, validated loading, atomic save, PNG export with transparency, playback and simple previous-frame onion skin.
- User-adjustable accent, panel sizing and frame-cell width; accent, zoom and cell width persist locally. Animated toolbar hover transitions.

## Second development milestone
- Separate brush geometry and design system modules; adjustable freehand smoothing, endpoint preservation and single-click drawing/whole-stroke erasing.
- Persisted appearance controls: corner radius, UI scale, dark/light standard widgets, accent and smoothing. Custom canvas/timeline chrome remains dark.
- Avoid cloning existing frame contents when editing existing keys; reject saves larger than the load limit.
- Added brush geometry tests. Pressure, raster brush engine and full runtime UI verification are still pending.

## Not yet implemented
A production raster/brush engine, pressure and tilt, custom brush import, masks, blending modes, fill, pixel eraser, selection transforms, KRA/PSD import, video export, artist system, sound, Arabic shaping/localization, advanced workspace presets, crash recovery and an installer/updater are future work. Preview uses CPU rendering and vector strokes; no feature parity or runtime performance claims. Existing project formats are not compatible with this first model. The reference UI is a design direction, not a screenshot of this application.

## License status
The new source's licensing policy is pending the repository owner's decision. Third-party dependencies retain their licenses. The older fork's history and licensing remain unchanged. Do not treat development artifacts as a public release.

## Build
Install current stable Rust with the Windows MSVC toolchain and Visual Studio C++ Build Tools. Run cargo test, then cargo run --release. The Windows Actions job compiles/tests and uploads an unsigned development EXE only after success. No public release.
