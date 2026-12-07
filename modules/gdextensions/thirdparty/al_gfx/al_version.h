/*
 * al_version.h - version of the al_gfx / al_gui distribution (not Allegro's:
 * that is ALLEGRO_VERSION_STR, 4.4.3). Standalone, so both al_gfx.h and the
 * engine-facing al_gui_host.h include it.
 *
 * Bump it with every change an embedder can notice (API, behaviour, rendering,
 * themes, assets) and add the matching "## x.y.z" entry at the top of
 * CHANGELOG.md (`make check` verifies that the two agree):
 *   major: an incompatible API change
 *   minor: new API or features, rendering changes
 *   patch: fixes only
 * `make dist-module` writes this version, the git commit and the theme list
 * into the copy's VERSION file.
 */

#ifndef AL_VERSION_H
#define AL_VERSION_H

#define ALGFX_VERSION_MAJOR 1
#define ALGFX_VERSION_MINOR 1
#define ALGFX_VERSION_PATCH 0
#define ALGFX_VERSION_STR "1.1.0"
/* comparable as one number: 0x010100 for 1.1.0 */
#define ALGFX_VERSION ((ALGFX_VERSION_MAJOR << 16) | (ALGFX_VERSION_MINOR << 8) | ALGFX_VERSION_PATCH)

#endif /* AL_VERSION_H */
