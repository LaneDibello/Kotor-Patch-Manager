# K1 Movie Playlist Synchronization Fix

Version 1.0.0 — Salk (with ChatGPT assistance)

Fixes a native synchronization defect in KOTOR I that can cause intermittent movie playback stuttering, prolonged delays between movies, temporary unresponsiveness and loss of window focus.

The original engine can prematurely resume normal operation before the entire movie playlist has finished. This patch corrects that behavior while preserving ordinary movie-skipping functionality.

This is a standalone engine fix, compatible with but not dependent on J's Movie Patch.

## Compatibility

- Star Wars: Knights of the Old Republic I, Windows x86.
- The three exact 1.03 executable versions in the manifest (reference, GOG and Steam).
- Tested with KOTOR Patch Manager 0.8.2.
- No required companion patches or additional assets.

The author reported successful natural introductory movie playback, movie skipping and main-menu responsiveness on the supported builds. The original reference build was also tested alongside Movie Patch v1.5.3, the author's regular KPM patch collection, Shae's cutscene-skipping DLL and GLIntercept. These optional modifications are not required. Other executable versions and configurations are outside the verified scope. KOTOR II is not supported.

## Installation and removal

Place the `.kpatch` in KPM's selected patch directory, enable the fix and click Apply. Launch through KPM as usual. To uninstall, deselect the fix and Apply. No Override files or manual DLL replacement are needed.


## Scope

This is a movie-playlist synchronization fix, not a replacement movie renderer or a universal remedy for every cause of Bink playback problems.

Thanks to J for the Movie Patch, Shae for the cutscene-skipping modification, and Lane and the KPM contributors for the patch manager. This unofficial fan-made fix contains no game executable, original movie file or other mod's binary.
