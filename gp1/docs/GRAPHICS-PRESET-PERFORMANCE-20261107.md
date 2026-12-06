# Graphics preset performance on Mint, 7 November 2026

The GTX 1660 SUPER rendered the opening of mission 4 at **3840 × 2160**, the player’s desktop resolution. The numbers below measure complete game frames on the local Ryzen 5 3600 with NVIDIA 580.178.04, Mint 22.2 and SDL 2.30.0. V-Sync was off. The ordinary renderer submits the world, cockpit, HUD and post-processing in every sample. [Raw windows and hardware record (public measurements)](measurements/graphics-preset-performance-20261107.json)

## Mission 4 frame times

Each flying result includes three 2.5-second windows with the original engine running, AI and stereo audio active, and forward thrust held. The craft approaches an obstruction at the end of the route. The evidence records the actual displacement for each launch. The first window includes more city geometry than the last two. The 95th-percentile frame time includes slower frames along that route. The fixed-view column uses the same mission near spawn with the native time-stop active and its HUD visible.

| Preset | Flying FPS | Flying ms/frame | Flying p95 ms | First / second / third window FPS | Fixed-view FPS | Fixed ms/frame |
| --- | ---: | ---: | ---: | --- | ---: | ---: |
| Original | 145.2 | 6.89 | 8.84 | 124.9 / 152.2 / 158.5 | 102.7 | 9.73 |
| Low | 125.9 | 7.95 | 9.91 | 111.5 / 132.7 / 133.4 | 85.6 | 11.68 |
| Medium | 94.0 | 10.63 | 15.14 | 73.2 / 104.5 / 104.5 | 60.5 | 16.52 |
| High | 86.0 | 11.63 | 16.69 | 66.9 / 94.9 / 96.1 | 57.9 | 17.26 |
| Extreme | 92.9 | 10.77 | 16.09 | 69.4 / 103.4 / 105.8 | 58.7 | 17.04 |

Extreme recorded a higher flying average than High on these particular launches. In the second flight window High submitted 1,401 draws/frame and Extreme submitted 1,190. The route crosses different amounts of visible geometry as simulation and traffic advance. The individual-option comparisons below control the view to test setting costs.

The player’s saved **Custom** profile measured **85.9 FPS** (11.64 ms/frame, 16.71 ms at p95). Its three windows measured 66.1 / 93.0 / 98.6 FPS. The independent reference read the live graphics values from the INI copy, bypassing preset selection. The stock configuration checker compared all 130 settings against the player’s INI and found exactly the three isolation changes described below. It retained anti-aliasing off, 4× anisotropic filtering, Extreme shadows, atmospheric haze, Further range, bloom at 70%, High traffic, Extreme animation, HD HUD and Recommissioned menus.

## Cost of individual rendering options

Each cell is the mean **milliseconds per frame saved** on the same frozen scene when just that option was lowered. A negative value means the measured change was slower. Bold values cleared the baseline-noise rule on both repeats. An em dash means the preset was already at the comparison setting. The options interact. Each column holds the other settings at that preset’s values.

| Preset | Shadows off | AA off | Bloom off | Nearest filter | Near view | Haze off | Lensflare off | Noise floor ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Original | +0.40 | — | — | — | +0.70 | +0.38 | -0.76 | 1.25 |
| Low | **+0.96** | -0.15 | — | -0.07 | +0.25 | -0.09 | +0.21 | 0.28 |
| Medium | **+1.85** | +0.10 | -0.14 | -1.15 | -0.02 | +0.05 | +0.02 | 0.78 |
| High | **+1.84** | +0.57 | +0.50 | -0.01 | +0.36 | +0.47 | +0.44 | 0.45 |
| Extreme | **+2.44** | +0.52 | -0.11 | +0.26 | +0.34 | +0.26 | +0.08 | 1.40 |

Original uses its authored shadows, nearest filtering and no anti-aliasing or bloom. No single fixed-view reduction cleared its repeated-baseline variation here.

Turning off enhanced shadows saved 0.96, 1.85, 1.84, 2.44 ms per frame on Low, Medium, High and Extreme, respectively. These tiers submit additional casters. The smaller changes in AA, filtering, haze and bloom stayed within run-to-run variation in at least one repeat on this view. The Further distance scale was the player’s 1%, and the frozen test does not include additional loaded regions.

## Fresh mission loads and simulation-dependent costs

Traffic and animation use mission-load budgets or resource choices. Each comparison below starts a new process and enters mission 4 again with one preset-owned option changed before startup. The HUD comparison also reloads all assets. Values are changes in **moving ms/frame** against the corresponding unmodified preset on the same harness. A positive value indicates a faster run. A separate fresh launch for each setting means small differences also include traffic, camera height, scene timing and clock drift.

| Preset | Unmodified moving ms | High → Low traffic | Extreme → Low animated textures | HD → Original HUD |
| --- | ---: | ---: | ---: | ---: |
| Original | 7.52 | +1.21 | +0.33 | — |
| Low | 9.21 | +1.91 | +1.41 | +1.23 |
| Medium | 10.56 | +0.75 | +0.04 | -0.17 |
| High | 12.71 | +2.70 | +1.32 | +1.69 |
| Extreme | 12.41 | +2.32 | +1.30 | +0.62 |

Of the three fresh-load changes, lower traffic produced the largest measured saving on every named preset. It reduced frame time in each of the three route segments. The first, busier segment saw the greatest saving on each.

Reducing traffic also changed the actual work submitted in the spawn view. Per-frame draw counts fell by 475, 574, 417, 428, 424 calls, respectively, from Original through Extreme. See the window-level triangle counts and mission coordinates for those restarts.

## Test controls and limits

The evidence contains 30 validated game launches, 220 windows and 41,223 timed mission frames.

The benchmark linked a dedicated executable from the production build objects. Its driver used the regular level-selection menu and only the test process’s SDL input queue. It supplied a 3840 × 2160 mode to the offscreen SDL backend and checked the NVIDIA renderer and physical drawable at runtime. All copies kept FOV 80°, Further Scale 1%, bloom strength 70%, shadow distance 75%, opacity 70% and the player’s FPS overlay. The first offscreen startup reported that SDL could not supply relative mouse mode. Each benchmark copy therefore disabled relative mouse capture and ignored physical controllers. Each process received copies of all 13 private save files. The project’s hardware-free audio helper verified its private null sink and recorded both stereo channels.

The final flying table uses a separate probe linked from the definitive `46841de8…` release objects, with the per-draw renderer profiler disabled. The earlier fixed-view and cold option comparisons all used the same per-draw profiling setting within their respective comparisons. The final flight-only strafe update changed no graphics preset definition, OpenGL rendering pass or post-processing shader. The shadow attachment had its obsolete strafe-lean callback removed. These benchmarks supplied forward thrust and never pressed strafe. The JSON records the exact release and instrumented executable hashes.

The fixed-view sweep used the production preset resolver and Graphics Setup apply/projection functions between completed frames. The test shim accepted a request to retain the already active 3840 × 2160 dimensions during flight. Live HUD and frontend resource reloads stayed outside that path. The native camera time-stop held exactly one OEM clock reference. The sampler checked that game time and XYZ stayed fixed for every timed stationary window. Two individually shuffled sweeps each included interleaved unmodified baselines. Timing is end-to-end wall time with GPU completion at the beginning and end of each window. Raw evidence includes draws, triangles, MSAA sample count, simulation time, initial/final position and window durations.

For each modified window, the baseline is interpolated between its two nearest controls within the same process. The table screens out weak rankings using the largest of 0.15 ms, 2% of median baseline and twice the median absolute deviation of the baseline windows. Both repeated changes must exceed that threshold for boldface. This is a noise screen for two repeats. Remaining small differences have insufficient evidence for a strict rank. The fresh-load table reports measurements without this within-process screen. Earlier profiled control launches overlapped low-priority, CPU-only regression work on two physical cores. The later variants and the final unprofiled runs followed that activity. Small cold-run deltas can therefore include scheduling and clock variation. Frame counts and GPU work counters remain directly observable.

The initial pilot acquired the OEM clock directly. A normal game update released that reference, so those nominally fixed samples were discarded. The retained sweeps use the native camera’s protected time-stop path. Primary sweeps also collected a live post-resume hover while the camera’s held-input guard kept forward motion neutral. The separate flying runs wait for that guard to clear and verify a positive forward displacement during the first window. Intro, loading, freezing, asset/filter reconfiguration, shader warmup and menu time are excluded.

These measurements cover this mission segment, hardware, driver and resolution. Other missions can expose different geometry, casters, light effects and traffic. The final two flying windows look at a nearby obstruction. The private EGL window has no compositor or display-scanout wait. The menu CRT and fonts have no normal flight workload. Their menu-frame and loading costs are outside this report. Gamma, FOV, rendering resolution, FPS display, unlock distance, V-Sync and the two intensity sliders were held constant. [Preset definitions and option ownership](GRAPHICS-MENU.md)

The harness and local logs are under `local/graphics-preset-performance-20261107/`. The normal application uses `build/gpolice-native`. Removing the ignored benchmark builds and local benchmark evidence rolls back the benchmarking tools. The dated report and JSON preserve the results.
