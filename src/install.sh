#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Installs the mod for the current user. Run it again after a change of screens or of the mod.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
. "$here/find-game.sh"
if [ ! -d "$plugins" ]; then
  echo "$plugins is missing: install an ASI loader first, as Gillian's guide does" >&2
  exit 1
fi
"$here/build.sh"

for plugin in console-loading ps3-rumble ps5-triggers; do
  cp "$here/build/$plugin.asi" "$plugins/$plugin.asi.new"
  mv "$plugins/$plugin.asi.new" "$plugins/$plugin.asi"
done
echo "plugins: console-loading, ps3-rumble and ps5-triggers in $plugins"

install -Dm755 "$here/linux/gta-iv-triggers" "$HOME/.local/bin/gta-iv-triggers"
install -Dm644 -t "$HOME/.config/systemd/user" \
  "$here/linux/gta-iv-triggers.socket" "$here/linux/gta-iv-triggers.service"
systemctl --user daemon-reload
systemctl --user enable --now gta-iv-triggers.socket >/dev/null 2>&1
echo "triggers: ~/.local/bin/gta-iv-triggers, started by gta-iv-triggers.socket"

wtd="$here/loading-screens/loadingscreens.wtd"
if [ -f "$wtd" ]; then
  for file in "$textures/loadingscreens.wtd" "$textures/loadingscreens_ingame.wtd" \
      "$data/loadingscreens_pc.dat" "$data/loadingscreens_ingame_pc.dat"; do
    [ -e "$file.orig" ] || cp "$file" "$file.orig"
  done
  cp "$wtd" "$textures/loadingscreens.wtd"
  cp "$wtd" "$textures/loadingscreens_ingame.wtd"
  python3 -I "$here/loading-screens/console-dat.py" \
    "$data/loadingscreens_pc.dat.orig" "$data/loadingscreens_pc.dat" \
    "$data/loadingscreens_ingame_pc.dat.orig" "$data/loadingscreens_ingame_pc.dat"
  echo "loading screens: the six PS3 paintings, one per screen"
else
  echo "loading screens: left as they are, as $wtd is missing"
fi

ini="$plugins/ProperCoverandDrive-By.ini"
if [ -f "$ini" ]; then
  [ -e "$ini.orig" ] || cp "$ini" "$ini.orig"
  sed -i '/^\[DriveBy\]/,/^\[/ s/^Enable=1/Enable=0/' "$ini"
  echo "Proper Cover and Drive-by: GTA V style drive-bys off, so L1 fires at once"
fi
for file in ConsoleSelectMenuIV.asi ConsoleSelectMenuIV.ini; do
  if [ -f "$plugins/$file" ]; then
    mv "$plugins/$file" "$plugins/$file.off"
    echo "Console Select Menu: $file renamed to $file.off"
  fi
done

if command -v kwriteconfig6 >/dev/null && command -v kscreen-doctor >/dev/null; then
  position=$(kscreen-doctor -j 2>/dev/null | python3 -I -c '
import json, sys
outputs = [o for o in json.load(sys.stdin)["outputs"] if o["enabled"]]
o = min(outputs, key=lambda o: o.get("priority", 99))
print("%d,%d" % (o["pos"]["x"], o["pos"]["y"]))')
  set_rule() { kwriteconfig6 --file kwinrulesrc --group "$rule" --key "$@"; }
  set_rule Description "Gamescope on the primary screen (gta-iv-ps3-ds5-mod)"
  set_rule wmclass gamescope
  set_rule wmclassmatch 1
  set_rule position "$position"
  set_rule positionrule 3
  set_rule screen 0
  set_rule screenrule 2
  qdbus6 org.kde.KWin /KWin reconfigure >/dev/null 2>&1 || true
  echo "KDE: gamescope windows open on the primary screen, at $position"
fi
echo "done: set GTA IV's launch options in Steam as the README says"
