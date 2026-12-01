# gta-iv-ps3-ds5-mod

Makes Grand Theft Auto IV: The Complete Edition on Steam play more like the PS3
version, on Linux with a DualSense controller: the PS3's loading screens and
rumble, adaptive triggers in the manner of PS5 games, and the console's
drive-by controls.

| Part | What it does |
| --- | --- |
| Loading screens | The six PS3 paintings, one per screen, stay up through the whole load of a new game, where the PC version shows a black "STARTING A NEW GAME..." screen for about 20 seconds. |
| Rumble | As the PS3's DualShock 3 gives it: the small motor only on or off, the large motor in 256 steps. |
| Adaptive triggers | R2 gives a light click for the pistol, shotgun, sniper rifle and rocket launcher. Automatic guns resist lightly until the first bullet, then leave R2 free and pulse it once per bullet. Both triggers stay free when unarmed, with a grenade or molotov, in vehicles and in menus, and L2 always does. Taking out the phone or cycling weapons leaves R2 as it was. |
| Drive-bys | L1 fires at once, as on the PS3, by turning off the GTA V style drive-bys of Proper Cover and Drive-by. |
| Quitting | Turns off Console Select Menu, whose plugin can keep the game from quitting ([issue 4](https://github.com/gennariarmando/iv-console-select-menu/issues/4), [issue 9](https://github.com/gennariarmando/iv-console-select-menu/issues/9)). |
| Screen | On KDE Plasma, gamescope opens on the primary screen, whichever screen has focus. |

## Requirements

- GTA IV: The Complete Edition 1.2.0.59 on Steam, run with Proton.
- An ASI loader in the game folder, such as the one
  [Gillian's GTA IV Modding Guide](https://gillian-guide.github.io/) installs.
  Tested with the guide's drag-and-drop archive.
- gamescope.
- For the triggers: a DualSense over USB or Bluetooth, Python 3, a systemd user
  session and the udev rules of Steam's `steam-devices` package.
- clang, lld and llvm to build the plugins, the packages `clang`, `lld` and
  `llvm` on Arch Linux.

Tested on CachyOS with KDE Plasma 6.8, Proton Experimental and gamescope 3.17.

## Install

1. For the PS3 paintings, download
   [Loading screens from PS3 version of the game](https://libertycity.net/files/gta-4/128603-loading-screens-from-ps3-version-of-the-game.html)
   into `~/Downloads`. Without them the install leaves the loading screens as
   they are.
2. Clone this repository:

   ```bash
   git clone https://github.com/zululima/gta-iv-ps3-ds5-mod.git
   ```

3. Put the paintings into the clone:

   ```bash
   unrar e ~/Downloads/1562690066_gta_iv_ps3_background.rar loadingscreens.wtd \
     gta-iv-ps3-ds5-mod/src/loading-screens/
   ```

4. Quit GTA IV and install:

   ```bash
   gta-iv-ps3-ds5-mod/src/install.sh
   ```

   It finds the game in your Steam libraries, or in the folder `GTAIV_DIR`
   names, builds the plugins and keeps a `.orig` copy of each game file it
   changes. Run it again after you change your screens, since the window rule
   holds the primary screen's position.
5. In Steam, open GTA IV's Properties and set its launch options, with your
   screen's size after `-W` and `-H`:

   ```text
   WINEDLLOVERRIDES="dinput8=n,b" gamescope -w 1152 -h 640 -W 2560 -H 1440 -f -- %command% -norestrictions -nomemrestrict
   ```

   The game then renders at 1152x640, the PS3 version's resolution, and
   gamescope scales it to your screen.
6. Start the game and set Video Mode to 1152x640 in its graphics settings.

## Uninstall

```bash
gta-iv-ps3-ds5-mod/src/uninstall.sh
```

It removes the plugins and the trigger service, puts back each file the
install changed from its `.orig` copy, turns Console Select Menu back on and
removes the window rule.

## How it works

- `src/plugins/console-loading` hooks the game's loading screen functions and
  puts off the shutdown of the paintings until the game fades in. It checks
  the bytes it patches and leaves other versions of the game alone.
- `src/plugins/ps3-rumble` wraps `XInputSetState`, which the game looks up at
  run time, and rounds each rumble call to what the DualShock 3 can do. It
  also logs, with the time, what the controller gives the game, and each
  stretch of 2 seconds or more in which the controller sent nothing new while
  something on it was held.
- `src/plugins/ps5-triggers` reads the player's state through the game's
  script functions after each frame and sends the trigger effects to
  127.0.0.1:47612, where systemd starts `src/linux/gta-iv-triggers`, which
  writes them to the DualSense. `gta-iv-triggers test 01 28 80` tries one
  effect on both triggers.
- `src/loading-screens/console-dat.py` writes the loading screen lists that
  show one painting per screen.

Each plugin writes a `.log` file beside itself in the game's `plugins`
folder.

## Why a trigger buzzes when its effect changes

Each adaptive trigger has a motor that moves a trigger stop, the part that
pushes back on the trigger. Setting an effect moves the stop to where the
effect begins, and turning the effect off moves it back to its neutral
position, as the
[DualSense trigger effect reference](https://gist.github.com/Nielk1/6d54cc2c00d2201ccb8c2720ad7538db)
says of its Off effect. The hand feels that travel as a short buzz, however
light the effect is. Every effect here already runs at its lightest:
resistance and the click sections at force 0, which the reference names soft
rigidity, and the pulses at vibration strength 1.

So the mod changes an effect only where the game calls for it:

- Taking out the phone leaves R2 as it was.
- While you cycle weapons, R2 keeps its effect until one weapon has been held
  for 0.3 seconds and its clip reads loaded, or for 2.5 seconds, since the
  game reports an empty clip while a gun is drawn.
- Getting into a vehicle, opening the pause menu or its map, a cutscene and an
  empty clip turn the effect off, so each of them buzzes once on the way in
  and once on the way out when a gun with an effect is drawn.

## License

The code is under the GNU Affero General Public License 3.0 or later
([LICENSE](LICENSE)), and this README under CC BY-SA 4.0
([src/LICENSE-PROSE](src/LICENSE-PROSE)). The PS3 paintings belong to
Rockstar Games and are not part of this repository.
