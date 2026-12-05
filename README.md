<p align="center"><img src="stick-pro/branding/stick-pro.svg" width="112" alt="Stick Pro logo"></p>

<h1 align="center">Stick Pro</h1>
<p align="center"><strong>Draw. Animate. Create.</strong></p>
<p align="center">
  <a href="https://github.com/KaniEGY/Stick-Pro/actions/workflows/stick-pro-windows.yml"><img alt="Windows build" src="https://github.com/KaniEGY/Stick-Pro/actions/workflows/stick-pro-windows.yml/badge.svg?branch=stick-pro%2Fnative-ui-foundation"></a>
  <a href="https://github.com/KaniEGY/Stick-Pro/actions/workflows/stick-pro-ui.yml"><img alt="UI tests" src="https://github.com/KaniEGY/Stick-Pro/actions/workflows/stick-pro-ui.yml/badge.svg?branch=stick-pro%2Fnative-ui-foundation"></a>
</p>

## About

Stick Pro is an independent open-source digital drawing and 2D animation application with a dedicated cartoon-inspired interface. It builds on the mature Krita engine, with its own project identity and creative workflow.

## Development preview

The Windows x64 portable preview is available from the [successful GitHub Actions build](https://github.com/KaniEGY/Stick-Pro/actions/runs/47539303536/artifacts/15942891942) (GitHub sign-in required). Extract both archive layers, then run `bin/StickPro.exe`. The artifact is temporary, unsigned and intended for testing, not a final release.

Current development: [source changes](https://github.com/KaniEGY/Stick-Pro/pull/1) · [builds and tests](https://github.com/KaniEGY/Stick-Pro/actions) · [releases](https://github.com/KaniEGY/Stick-Pro/releases).

## Features in development

- Dedicated drawing and animation workspaces.
- Cartoon-style tool icons, timeline and layers.
- Artist profiles, XP, ranks and configurable drawing sounds.
- Native painting, layers, keyframes, undo and file import/export.
- Independent version checking and Windows packaging.

Manual drawing, tablet, animation and audio-device verification are still required. Preview features may change.

## Source and license

Stick Pro is a modified distribution of [Krita](https://invent.kde.org/graphics/krita), developed by the KDE community. It is not an official KDE or Krita release. All applicable upstream copyright notices, author credits and licenses remain in the repository.

The combined application is distributed under the GNU General Public License, version 3 or later, with individual files subject to their applicable compatible licenses. See [COPYING](COPYING), [LICENSES](LICENSES) and [AUTHORS](AUTHORS). Upstream build and user documentation: [Krita documentation](https://docs.krita.org/).

For the fork's build and development notes, see [the development branch](https://github.com/KaniEGY/Stick-Pro/blob/stick-pro/native-ui-foundation/STICK_PRO.md). Report Stick Pro issues in this repository rather than the upstream project.
