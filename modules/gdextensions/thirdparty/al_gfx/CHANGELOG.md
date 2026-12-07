# Changelog

Versions of this al_gfx / al_gui distribution (`al_version.h`, `ALGFX_VERSION_STR`;
`algui_version()` at run time). The newest entry comes first and must match
`al_version.h`: `make check` fails otherwise. Copies made with `make dist-module`
carry this file plus a `VERSION` file (version, git commit, date, themes).

Bump with every change an embedder can notice: major for incompatible API
changes, minor for new API / features / rendering changes, patch for fixes.

## 1.1.0 - 2026-12-04

- **Bezigons** (closed shapes with cubic Bezier edges, after Kronoman's Bezigon
  class): `calc_bezigon(n, points, curviness, quality, out)`, `bezigon(bmp, ...)`
  (filled, any drawing mode) and `bezigon_outline(bmp, ...)` (in XOR / trans
  mode every pixel once, as `spline` does). Curviness is per node, so a node
  with 0 is a sharp corner on both of its edges. Demo: `demos/demo12.c`.
- **Versioning**: `al_version.h` (`ALGFX_VERSION_MAJOR/MINOR/PATCH`,
  `ALGFX_VERSION_STR`, `ALGFX_VERSION`), included by `al_gfx.h` and
  `al_gui_host.h`; `algui_version()` / `algui_version_number()` in the host API;
  this changelog; `make dist-module` writes `VERSION`.

## 1.0.0 - 2026-12-03

The first version embedded in the Godot `algfx` module.

- al_gfx: Allegro 4.4.3 graphics as one file, memory bitmaps only, with the
  missing blenders, `stretch_blit` family and RLE sprites restored. No file I/O
  (memory `AL_FILE`s only). `AL_PREFIX_SYMBOLS` links every symbol as `algfx_*`.
- al_gui: Allegro 4's GUI plus the extended widget set. Input is injected, the
  GUI never blocks (per-tick captures, dialog stack, `alert_async`), and its
  state lives in per-view `GUI_CONTEXT`s. Includes resource scripts (`al_gui_res`)
  and the `al_gui_host.h` embedding API.
- Themes: allegro, allegro12 (Allegro's look with an 8x12 font), mac6, mac9,
  retro95, retrodesktop, simpleui, atari_tos, cassette, classickit.
- There is no default theme: programs and hosts always name one.
- Fixed: the menu bar / popup redraws the background under an item when the
  selection moves (simpleui left every item highlighted).
