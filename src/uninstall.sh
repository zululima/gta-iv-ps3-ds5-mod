#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Undoes install.sh.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
. "$here/find-game.sh"

for plugin in console-loading ps3-rumble ps5-triggers; do
  rm -f "$plugins/$plugin.asi" "$plugins/$plugin.log"
done
echo "plugins: removed"

systemctl --user disable --now gta-iv-triggers.socket >/dev/null 2>&1 || true
systemctl --user stop gta-iv-triggers.service >/dev/null 2>&1 || true
rm -f "$HOME/.local/bin/gta-iv-triggers" \
  "$HOME/.config/systemd/user/gta-iv-triggers.socket" \
  "$HOME/.config/systemd/user/gta-iv-triggers.service"
systemctl --user daemon-reload
echo "triggers: service removed"

for file in "$textures/loadingscreens.wtd" "$textures/loadingscreens_ingame.wtd" \
    "$data/loadingscreens_pc.dat" "$data/loadingscreens_ingame_pc.dat" \
    "$plugins/ProperCoverandDrive-By.ini"; do
  if [ -e "$file.orig" ]; then
    mv "$file.orig" "$file"
    echo "restored: $file"
  fi
done
for file in ConsoleSelectMenuIV.asi ConsoleSelectMenuIV.ini; do
  if [ -f "$plugins/$file.off" ]; then
    mv "$plugins/$file.off" "$plugins/$file"
    echo "restored: $plugins/$file"
  fi
done

if command -v kwriteconfig6 >/dev/null; then
  for key in Description wmclass wmclassmatch position positionrule screen screenrule; do
    kwriteconfig6 --file kwinrulesrc --group "$rule" --key "$key" --delete
  done
  qdbus6 org.kde.KWin /KWin reconfigure >/dev/null 2>&1 || true
  echo "KDE: window rule removed"
fi
