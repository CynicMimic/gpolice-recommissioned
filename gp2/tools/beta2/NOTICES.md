# G-Police Recommissioned package notices

This unofficial port supports G-Police for PC and G-Police Weapons of Justice for PlayStation. The installer reads the original game data from your own supported discs. The port terms cover the work identified in LICENSE.md. The full project credits are in CREDITS.md. The original games, separately supplied artwork, recordings, fonts and other third-party material retain their own terms.

## Files in the source tree

- LICENSE.md and CREDITS.md contain the port terms and contributor credits. The older Beta 2 documentation predates the current port terms.
- gp1/third_party/pcrecomp/LICENSE and gp1/third_party/pcrecomp/NOTICE accompany the recompilation framework. Its adapted blast code carries the notice in gp1/third_party/pcrecomp/LICENSES/blast-zlib.txt.
- shared/smaa/LICENSE.txt accompanies the SMAA shader and lookup tables.
- gp1/assets/controllers/LICENSE accompanies the SDL controller mappings.
- shared/SubtitleFace-LICENSE.txt accompanies the caption coverage derived from Lato Bold.
- The example project's credits are in gp2/examples/projects/Night Shift/Credits/licences.txt. They apply to that demonstration's inputs only.

## Offline build dependencies

gp1/requirements.txt specifies Capstone, pefile and Unicorn. The installer carries the pinned wheels beside the source directory in wheels/. The Capstone wheels contain LICENSE.TXT and the pefile wheel contains LICENSE under their respective distribution metadata directories. The Unicorn wheels include the Python package and native libraries. Their metadata uses a BSD license classifier and describes GPLv2 distribution. The port license does not replace component terms.
