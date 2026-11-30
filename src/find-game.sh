# SPDX-License-Identifier: AGPL-3.0-or-later
# Sourced by install.sh and uninstall.sh: sets game to GTA IV's GTAIV folder, from GTAIV_DIR or
# from the Steam libraries in libraryfolders.vdf.
game=${GTAIV_DIR:-}
if [ -z "$game" ]; then
  game=$(sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"$/\1/p' \
      "$HOME/.local/share/Steam/steamapps/libraryfolders.vdf" 2>/dev/null |
    while IFS= read -r library; do
      dir="$library/steamapps/common/Grand Theft Auto IV/GTAIV"
      if [ -f "$dir/GTAIV.exe" ]; then printf '%s\n' "$dir"; break; fi
    done)
fi
if [ -z "$game" ] || [ ! -f "$game/GTAIV.exe" ]; then
  echo "GTA IV not found: set GTAIV_DIR to the folder that holds GTAIV.exe" >&2
  exit 1
fi
if pgrep -f 'GTAIV\.exe' >/dev/null; then
  echo "GTA IV is running: quit it first" >&2
  exit 1
fi
plugins="$game/plugins"
data="$game/common/data"
textures="$game/pc/textures"
rule=gta-iv-ps3-ds5-mod
