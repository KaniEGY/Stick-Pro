# Stick Pro — native UI foundation

An independent fork of KDE Krita at upstream commit `4422e28d6c2034bb6fe9d6af5ddb57058e15eb58`. This is a development preview, not an official Krita release and not the Rust-based Stick app.

## Implemented in this change
- A native Qt start panel with cartoon palette/clapper icons and Drawing/Animation buttons, using Krita's own New Document command.
- Mode toolbar with orange and blue buttons. Drawing hides animation docks; Animation places the original timeline at the bottom. The toolbox is placed left and brush presets and layers right. Optional dock plugins are tolerated.
- English and Arabic labels for new controls based on the Qt locale. Existing translations are retained.
- Display name and separate single-instance IPC key. Krita's upstream update notifications are disabled by default in fresh builds and automatic news checks are suppressed on startup.
- Standalone Qt Widgets smoke test: no full Krita build required to test layout logic.

## Phase 2: workspace controls and profile isolation
- Native document controls forward the original New/Open/Save/Undo/Redo actions, including their enabled state; no duplicate document logic. Rounded tool buttons match the launcher palette.
- Tests now check isolated Qt resource/cache paths, action forwarding, disabled state and duplicate toolbar prevention.

## Phase 3: cartoon tools and scoped workspace styling
- Thirteen original vector-style colored tool icons rendered through QPainter, mapped to real factory IDs. Unrecognized tools retain Krita's icons; the original tool activation and shortcuts are unchanged.
- Rounded hover/active tool buttons; scoped scrollbars and header styling for brush, layer and timeline docks. No global stylesheet or canvas changes. Timeline cells and layer delegates still use Krita's own rendering.
- Preserve the upstream toolbox section grouping after the application identity change.
- Smoke checks cover all new icons, plugin fallback, workspace style scope and an untouched canvas.
- The actual engine and Windows package have not yet been compiled.

## Test
```sh
cmake -S stick-pro/tests -B build-stick-pro-ui
cmake --build build-stick-pro-ui --config Release
ctest --test-dir build-stick-pro-ui -C Release --output-on-failure
```
Requires Qt 5 or 6 Widgets and a C++17 compiler. The smoke test does not exercise Krita's actual engine or platform tablet APIs.

## Native Windows build
Prepare the matched Krita Qt/KDE dependencies following the upstream build guide (https://docs.krita.org/en/untranslatable_pages/building_krita.html). Run `stick-pro/build-windows.ps1` with an explicit dependency prefix from a configured compiler shell. The script configures and installs a local preview; it does not publish it. Krita's KDE CI Windows build uses prebuilt artifacts and infrastructure not present on generic GitHub runners. No standalone EXE or successful engine build is claimed yet.

## Release blockers
- Phase 2 introduces the separate `stickpro` Qt application identity, `stickprorc` defaults/reset target, `stickprodisplayrc` display and tablet settings, and separate usage/crash log names. Qt application-specific resource/cache paths now differ from Krita in the standalone test. Original shipped Krita resource directories, document formats and translation domain are retained. Full engine startup and a complete profile-path audit (including hardcoded plugin paths, language override and platform-specific packaging) are still required. Do not run beside a production Krita profile yet; use a disposable account or VM.
- Full C++ build, startup, new/open/save/undo/export, animation, tablet and GPU integration need testing.
- Cartoon styling currently covers the new launcher, mode bar and selected dock titles; existing Krita tool icons and dialogs are preserved. Additional layouts, artist system, sound effects and separate updater are not implemented.
- Before any redistribution, retain all applicable license files/notices and provide corresponding source. Do not imply KDE endorsement.

Upstream: https://invent.kde.org/graphics/krita | https://github.com/KDE/krita
