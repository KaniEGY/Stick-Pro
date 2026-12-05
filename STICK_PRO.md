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

## Phase 4: timeline and layer visuals
- Native timeline delegates draw rounded keyframe tiles and green selection outlines. Empty keyframes remain hollow, held frames retain the exposure line, and the original orange playhead, clone graphics and special key indicators are retained.
- Reuse Krita's extended Ctrl selection and drag/drop implementation; a context-menu action clears a multi-frame selection. No change to deletion, locking, animation data or Undo semantics.
- Selected layer rows gain a small accent on the leading edge (including RTL). Existing thumbnails, visibility/lock controls and color labels are retained.
- Removed an upstream debug write of stripe graphics to a fixed /tmp filename and guard against out-of-range color labels.
- Tests render actual timeline-style helpers into a QImage and check green borders, empty frames and clipping. Engine delegate integration still requires a full build.

## Phase 5: local artist and optional audio foundation
- Local artist dialog, editable name, normalized PNG/JPEG avatar, XP and ranks using the existing Stick level curve. Atomic bounded profile storage under the isolated application data directory, independent of document files.
- Starter XP reward: 10 points on a successful save, at most once per minute in a running session. This is cosmetic and does not count drawings or keyframes; cloud sync and other activity rewards are not implemented.
- Original short PCM chimes for workspace switches, document actions and successful saves. Optional Qt Multimedia backend, off by default, with event toggles, volume and preview. No new drawing/brush audio hooks yet; no custom audio import yet.
- Standalone tests cover repeated atomic saves, invalid avatar rejection, XP/ranks, PCM format and duplicate controls. Real engine integration and audio-device playback are not tested.
 
## Phase 6: brush and eraser audio
- Connect sound to the native freehand tool only after layer paintability checks, and rate-limit drawing effects to one event per 130 ms. The original paint path and Undo behavior are unchanged.
- Three synthesized scratch styles and a distinct eraser sound. Individual mute, style and volume for the active named brush preset (up to 1024 entries), and independent eraser controls. Duplicate preset names share settings. Select a brush before opening Artist settings to configure it.
- No custom WAV import, non-freehand tool sounds, or real audio-device verification yet. Qt Multimedia remains optional. Prevent multiple simultaneous artist settings dialogs.
- Unit checks cover independent preference persistence and distinct PCM buffers, not actual engine stroke or playback integration.

## Phase 7: independent version and native Windows build
- Manual update check against the Stick-Pro GitHub release API only. Stable semantic versions are compared to the local preview version 0.1.0; prereleases, malformed/oversized responses and redirects are rejected. No update is downloaded, executed or installed automatically.
- Windows executable/console stub output names are StickPro.exe and StickPro.com; the original internal engine DLL and resource directories remain unchanged. Windows file properties identify the project separately while retaining upstream copyright.
- GitHub Actions native Windows build attempts official KDE dependency setup with the documented LLVM-MinGW toolchain (archive SHA-256 verified). It records the dependency repository revisions and logs, then configures/builds/installs the entire engine. This first run is experimental: dependency availability, ABI matching, compiler errors, packaging and runtime checks remain unverified.
- Do not distribute the raw build or use the upstream Krita installer for Stick Pro. No installer, portable archive, code signing, or automatic installation has been implemented.

## Phase 8: native build diagnostics
- First Windows CI attempt 47525386643 fetched the verified toolchain and KDE dependencies successfully, but the native CMake/build command failed. Its output was redirected to a file; artifact upload failed because the input paths were on two different Windows drives. The exact engine/configuration error could not be recovered from that attempt.
- Separate configure, compile and install diagnostics now appear directly in the job log and are saved under a single workspace directory for artifact upload. Specify LLVM-MinGW clang/clang++ and the Windows GNU target explicitly instead of leaving compiler selection to CMake.
- This is a retry and diagnosis improvement, not a claim that the underlying CMake error is solved. No usable executable exists yet.

## Phase 9: optional Qt Multimedia discovery
- Native Windows attempt 47526370678 successfully selected the compiler, found the required Qt5 components and KDE libraries, and uploaded diagnostics. Configuration stopped at feature_summary reporting the umbrella Qt5 package missing.
- The optional audio integration previously called find_package(Qt5 ... COMPONENTS Multimedia), which can overwrite the required umbrella package's found status when Multimedia is absent. Query the Multimedia module directly as OPTIONAL instead, preserving the required Qt package state; builds without Multimedia retain all editor functionality except UI sound effects.
- The next Windows run checks the presence of each required Qt config and reports optional Multimedia availability before configuring. The root-cause hypothesis is pending confirmation by a full native configure/build.
 
## Phase 10: native development preview packaging and runtime tests
- Native Windows build 47526972850 succeeded at commit c5ce445ac857e8c3cd5ae6fc574fd98f6929c6f8; installed StickPro.exe (329728 bytes), SHA-256 917107b29ec955cee6e0634426ebb171a50be3e09da1cf07303e2d0421c556a8. Only build diagnostics were uploaded in that run, not the executable. Qt Multimedia was absent in the dependency distribution, so sounds are disabled in this build.
- The updated workflow stages the native installation and runtime libraries, checks required files and relocatable Qt plugin lookup, and tests the staged bundle with the build environment removed. It checks a real BMP-to-PNG export and a responsive native GUI window, with a best-effort desktop screenshot.
- Only after these checks pass does the workflow generate an unsigned development ZIP and SHA-256 and upload them as a temporary Actions artifact. This is not a public release or a fully verified installer; dependency licensing and packaging audit, profile isolation, sound restoration and manual drawing/tablet/animation tests remain necessary.

## Phase 11: native Windows audio fallback (separate development branch)
- The successful Qt5 Windows build omitted Qt Multimedia. Add a WinMM fallback when that optional module is absent, using original in-memory PCM sounds and per-event/master volume without an external audio library.
- One asynchronous sound at a time, with the backing memory retained until playback stops. Drawing's existing 130 ms throttle is retained; no sound device means no playback.
- Standalone Windows/Linux C++ checks cover volume scaling, signed samples, mute, malformed audio, and native Windows compile/link. Actual audible output and integration with the packaged engine remain to be tested.
 
## Phase 12: real Windows startup refinements
- Runtime build 47539303536 passed native Windows startup and BMP-to-PNG export with the WinMM fallback integrated; uploaded preview artifact 15942891942. The audio PCM/compile tests passed, but actual audible output still needs a real device test.
- Based on the actual earlier startup screenshot, hide the legacy upstream news column and unrelated promotional links, retain attribution/manual, point the source link to Stick Pro, and give recent projects more space. Guard thumbnail sizing against zero columns at small widths.
- Preserve the Stick Pro toolbar on the home screen so Artist and Updates remain accessible; disable workspace mode buttons until a document exists. Launcher mode selection is deferred until a view is added, and a cancelled New Document dialog clears the pending selection.
- Add smoke checks for deferred mode, cancellation, and toolbar visibility. The new full-engine integration and screen layout require the next Windows build to verify.

## Phase 13: independent product branding
- Replace the repository README's upstream logo, artwork, mirror statement and CI links with Stick Pro identity, development preview download and appropriate attribution.
- Add original Stick Pro vector logo, Windows icon sizes and splash art; select these instead of upstream product branding in the Windows build. Retain original source artwork files, MIME-format identifiers, engine API names, author credits and license notices for compatibility and attribution.
- About window uses Stick Pro project links and title, retains original developers and legal notices. Mac application bundle icon, upstream-specific help strings, installer and other platform metadata remain to be audited. This branding is pending native rebuild.
 
## Phase 14: user-initiated in-app updates (Windows)
- Updates is manual only: check GitHub Releases on click, ask before downloading and before installing. No scheduled check, forced restart, or silent update.
- Require a stable vX.Y.Z release and exactly named StickPro-vX.Y.Z-Windows-x64.zip asset with GitHub SHA-256 digest. Restrict HTTPS redirects to GitHub download hosts, stream to a temporary file, verify length and digest, support cancellation.
- Bundle the trusted local PowerShell extraction helper. It verifies SHA-256 again, checks all archive paths and bounded sizes, refuses overwrites, installs to a new sibling/version directory and retains the old executable. After saving work and closing the old version, the user opens the new executable. No in-place replacement or automatic launch is performed.
- Single version header controls update comparison, splash, launcher and package name. For a future stable release, increment STICKPRO_VERSION, build and verify the artifact, publish the exact ZIP asset under matching vX.Y.Z tag on this repository (not just an Actions artifact). No public release has been published. GitHub-provided digest is transport integrity, not independent code signing.
- Tests cover release selection, digest/size validation, redirect restrictions, and the separate installer test. Full live release download and real-device update still require verification.

## Test
```sh
cmake -S stick-pro/tests -B build-stick-pro-ui
cmake --build build-stick-pro-ui --config Release
ctest --test-dir build-stick-pro-ui -C Release --output-on-failure
```
Requires Qt 5 or 6 Widgets and a C++17 compiler. The smoke test does not exercise Krita's actual engine or platform tablet APIs.

## Native Windows build
Prepare the matched Krita Qt/KDE dependencies following the upstream build guide (https://docs.krita.org/en/untranslatable_pages/building_krita.html). Run `stick-pro/build-windows.ps1` with an explicit dependency prefix from a configured compiler shell. The script configures and installs a local preview; it does not publish it. Krita's KDE CI Windows build uses prebuilt artifacts and infrastructure not present on generic GitHub runners. The third native engine build succeeded; the new packaging and runtime checks are pending.

## Release blockers
- Phase 2 introduces the separate `stickpro` Qt application identity, `stickprorc` defaults/reset target, `stickprodisplayrc` display and tablet settings, and separate usage/crash log names. Qt application-specific resource/cache paths now differ from Krita in the standalone test. Original shipped Krita resource directories, document formats and translation domain are retained. Full engine startup and a complete profile-path audit (including hardcoded plugin paths, language override and platform-specific packaging) are still required. Do not run beside a production Krita profile yet; use a disposable account or VM.
- Full C++ build succeeded once. Startup, new/open/save/undo/export, animation, tablet and GPU runtime integration still need verification.
- Cartoon styling now covers the launcher, mode bar, selected dock titles, thirteen tool icons and timeline/layer painting. Remaining dialogs and tools keep their original Krita UI. Additional layouts, full artist activity tracking/cloud sync, custom brush audio import, non-freehand tool sounds and automatic update installation remain unimplemented.
- Before any redistribution, retain all applicable license files/notices and provide corresponding source. Do not imply KDE endorsement.

Upstream: https://invent.kde.org/graphics/krita | https://github.com/KDE/krita
