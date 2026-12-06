# Public source handoff

Build from the [contributor guide](../README.md) with your own European PAL disc. The shared settings atlases live in `native/common/`. The GP1 build includes those headers too. Run the repository's font preparation once before configuring either game. Keep the games in their sibling directories so the shared source and GPed library paths resolve.

To check a change to settings, build `woj-display-check` and run it with an absolute scratch directory, a private home and configuration. To check a map, use `./GPed --check` as described in the guide. Use your own prepared media for flight checks. The [development entry](DEVELOPMENT.md) records the scope of the public source verification.
