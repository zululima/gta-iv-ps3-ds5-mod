# Installing and uninstalling, for coding agents

People install and uninstall this mod by asking a coding agent, such as Claude
Code, in a clone of this repository. These are the steps. Paths below
`src/` are relative to the clone's root. GTA IV has to be closed first:
`pgrep -f 'GTAIV\.exe'` finds nothing.

## Find the game

The game folder is the `GTAIV` folder that holds `GTAIV.exe`, under
`steamapps/common/Grand Theft Auto IV/` of a Steam library. The libraries are
the `"path"` entries of `~/.local/share/Steam/steamapps/libraryfolders.vdf`.
Below, `plugins` is the game folder's `plugins` folder. When it is missing, the
game has no ASI loader yet: stop and point the user to
[Gillian's GTA IV Modding Guide](https://gillian-guide.github.io/).

## Install

1. Build the plugins with `src/build.sh`. It needs clang, lld and llvm and
   writes `src/build/console-loading.asi`, `ps3-rumble.asi` and
   `ps5-triggers.asi`.
2. Copy the three into `plugins`, each to a temporary name first and then
   moved over the old file, so a file the game holds is never written in
   place.
3. Install the trigger service:

   ```sh
   install -Dm755 src/linux/gta-iv-triggers ~/.local/bin/gta-iv-triggers
   install -Dm644 -t ~/.config/systemd/user src/linux/gta-iv-triggers.socket src/linux/gta-iv-triggers.service
   systemctl --user daemon-reload
   systemctl --user enable --now gta-iv-triggers.socket
   ```

4. For the PS3 paintings, ask the user to download
   [Loading screens from PS3 version of the game](https://libertycity.net/files/gta-4/128603-loading-screens-from-ps3-version-of-the-game.html)
   into `~/Downloads`, since the site hands the archive out only through its
   page. Then:
   - extract `loadingscreens.wtd` with
     `unrar e ~/Downloads/1562690066_gta_iv_ps3_background.rar loadingscreens.wtd <scratch folder>`;
   - keep a `.orig` copy of each of `pc/textures/loadingscreens.wtd`,
     `pc/textures/loadingscreens_ingame.wtd`,
     `common/data/loadingscreens_pc.dat` and
     `common/data/loadingscreens_ingame_pc.dat` in the game folder, only where
     none exists yet, since an existing one is the game's original;
   - copy the extracted file over both `.wtd` files;
   - write the lists from the originals:
     `python3 -I src/loading-screens/console-dat.py <loadingscreens_pc.dat.orig> <loadingscreens_pc.dat> <loadingscreens_ingame_pc.dat.orig> <loadingscreens_ingame_pc.dat>`.
5. When `plugins/ProperCoverandDrive-By.ini` exists, keep a `.orig` copy of it
   and set `Enable=0` in its `[DriveBy]` section, which turns off its GTA V
   style drive-bys, so L1 fires at once as on the PS3.
6. When `plugins/ConsoleSelectMenuIV.asi` exists, rename it and
   `ConsoleSelectMenuIV.ini` to end in `.off`. Its plugin can keep the game
   from quitting.
7. On KDE Plasma, add a KWin window rule as the group `gta-iv-ps3-ds5-mod` of
   `~/.config/kwinrulesrc`, with `kwriteconfig6`, then run
   `qdbus6 org.kde.KWin /KWin reconfigure`:

   | Key | Value |
   | --- | --- |
   | `Description` | `Gamescope on the primary screen (gta-iv-ps3-ds5-mod)` |
   | `wmclass` | `gamescope` |
   | `wmclassmatch` | `1` |
   | `position` | the primary screen's `x,y` |
   | `positionrule` | `3` |
   | `screen` | `0` |
   | `screenrule` | `2` |

   The primary screen is the enabled output with the lowest `priority` in
   `kscreen-doctor -j`. KWin opens a new window on the screen that has focus
   and reads a screen rule only when a window moves, so the position rule is
   what puts gamescope on the primary screen; the screen rule keeps it there.
8. Tell the user the two steps left to them:
   - in Steam, open GTA IV's Properties and set its launch options to the line
     below, with their screen's size after `-W` and `-H`:

     ```text
     WINEDLLOVERRIDES="dinput8=n,b" gamescope -w 1152 -h 640 -W 2560 -H 1440 -f -- %command% -norestrictions -nomemrestrict
     ```

   - start the game and set Video Mode to 1152x640 in its graphics settings.

Run the KWin step again after the user changes their screens, since the rule
holds the primary screen's position.

## Uninstall

1. Delete `console-loading`, `ps3-rumble` and `ps5-triggers`, each `.asi` and
   `.log`, from `plugins`.
2. Remove the trigger service:

   ```sh
   systemctl --user disable --now gta-iv-triggers.socket
   systemctl --user stop gta-iv-triggers.service
   rm ~/.local/bin/gta-iv-triggers ~/.config/systemd/user/gta-iv-triggers.socket ~/.config/systemd/user/gta-iv-triggers.service
   systemctl --user daemon-reload
   ```

3. Move each `.orig` copy back over its file, and rename the Console Select
   Menu files back from `.off`.
4. Delete every key of the `gta-iv-ps3-ds5-mod` group in
   `~/.config/kwinrulesrc` with `kwriteconfig6 --delete`, then reconfigure
   KWin. KWin 6.8 reads every group of that file as a rule, so a rule goes
   only when its keys do.
5. Tell the user to clear GTA IV's launch options in Steam.

## Checking

Each plugin writes a `.log` file beside itself in `plugins`.
`gta-iv-triggers test 01 28 80` sets one effect on both triggers, prints what
the controller reports and turns it off again.
