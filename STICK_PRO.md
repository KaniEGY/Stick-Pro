# Stick Pro — native UI foundation

An independent fork of KDE Krita at upstream commit `4422e28d6c2034bb6fe9d6af5ddb57058e15eb58`. This is a development preview, not an official Krita release and not the Rust-based Stick app.

## Implemented in this change
- A native Qt start panel with cartoon palette/clapper icons and Drawing/Animation buttons, using Krita's own New Document command.
- Mode toolbar with orange and blue buttons. Drawing hides animation docks; Animation places the original timeline at the bottom. The toolbox is placed left and brush presets and layers right. Optional dock plugins are tolerated.
- English and Arabic labels for new controls based on the Qt locale. Existing translations are retained.
- Display name and separate single-instance IPC key. Krita's upstream update notifications are disabled by default in fresh builds and automatic news checks are suppressed on startup.
- Standalone Qt Widgets smoke test: no full Krita build required to test layout logic.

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
- Profile/configuration/resource/installer identities are still largely inherited from Krita. Do not run beside a production Krita profile; use a disposable account or VM.
- Full C++ build, startup, new/open/save/undo/export, animation, tablet and GPU integration need testing.
- Cartoon styling currently covers the new launcher, mode bar and selected dock titles; existing Krita tool icons and dialogs are preserved. Additional layouts, artist system, sound effects and separate updater are not implemented.
- Before any redistribution, retain all applicable license files/notices and provide corresponding source. Do not imply KDE endorsement.

Upstream: https://invent.kde.org/graphics/krita | https://github.com/KDE/krita
