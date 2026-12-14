#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exe=$(realpath "$1")
"$root/.venv/bin/python" - "$exe" <<'VERIFY'
import hashlib, pathlib, sys
if hashlib.sha256(pathlib.Path(sys.argv[1]).read_bytes()).hexdigest() != '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25':
    raise SystemExit('Unsupported original executable hash; expected OEM v1.19.2')
VERIFY
mkdir -p "$root/generated" "$root/evidence"
cd "$root/third_party/pcrecomp"
"$root/.venv/bin/python" -u -m tools "$exe" --all --split 50 --output "$root/generated" --functions-json "$root/evidence/functions.json" --pe-json "$root/evidence/pe-analysis.json"
"$root/.venv/bin/python" "$root/scripts/integrate_callbacks.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/strictify.py"
"$root/.venv/bin/python" "$root/scripts/integrate_native.py"
"$root/.venv/bin/python" "$root/scripts/integrate_renderer.py" --exe "$exe" --report "$root/evidence/renderer-integration.json"
"$root/.venv/bin/python" "$root/scripts/integrate_controls.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_input_lifetime.py" "$exe" "$root/generated"
"$root/.venv/bin/python" "$root/scripts/integrate_movie_close.py" "$exe" "$root/generated"
"$root/.venv/bin/python" "$root/scripts/integrate_music.py" --exe "$exe" --report "$root/evidence/music-integration.json"
"$root/.venv/bin/python" "$root/scripts/integrate_camera_tools.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_keyboard_config.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_world_options.py" --exe "$exe" --report "$root/evidence/world-options-integration.json"
"$root/.venv/bin/python" "$root/scripts/integrate_mouse_menu.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_projection.py" --exe "$exe" --report "$root/evidence/projection-integration.json"
"$root/.venv/bin/python" "$root/scripts/integrate_projection_range.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_native_render.py" --exe "$exe" --report "$root/evidence/native-render-integration.json"
"$root/.venv/bin/python" "$root/scripts/integrate_native_shadows.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_native_haze.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_cockpit_extension.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_presentation.py" --exe "$exe" --report "$root/evidence/presentation-integration.json"
"$root/.venv/bin/python" "$root/scripts/integrate_loadout_spin.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_resource_overrides.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_audio_remaster.py" "$root/generated"
"$root/.venv/bin/python" "$root/scripts/integrate_scanner_menu.py" "$root/generated"
"$root/.venv/bin/python" "$root/scripts/integrate_debug_tools.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_graphics_menu.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_demo_tools.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_timestop.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_ship_collisions.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_hud_phosphor.py" --exe "$exe"
"$root/.venv/bin/python" "$root/scripts/integrate_gameplay_menu.py" "$root/generated"
"$root/.venv/bin/python" "$root/scripts/integrate_model_oracle.py"
"$root/.venv/bin/python" "$root/scripts/integrate_resident_world.py"
"$root/.venv/bin/python" "$root/scripts/integrate_register_handoffs.py"
"$root/.venv/bin/python" "$root/scripts/integrate_projection_range.py" --verify
