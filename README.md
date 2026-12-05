<p align="center">
  <img src="src/assets/readme-banner.png" alt="gta-iv-ps3-ds5-mod: GTA IV on Linux, closer to the PS3 version, with DualSense adaptive triggers">
</p>

# gta-iv-ps3-ds5-mod

Makes Grand Theft Auto IV: The Complete Edition on Steam play more like the PS3
version, on Linux with a DualSense controller: the PS3's loading screens and
rumble, adaptive triggers in the manner of PS5 games, and the console's
drive-by controls.

| Part | What it does |
| --- | --- |
| Loading screens | The six console paintings, one per screen in the order the PS3 shows them, stay up through the whole load of a new game, where the PC version shows a black "STARTING A NEW GAME..." screen for about 20 seconds, and the loading music plays until they go, then fades out. The game starts with the Rockstar Games, Rockstar North and GTA IV logos, as the PS3 does, so the Steam and Rockstar overlay notifications have come and gone before the first painting. It then waits until all six paintings have shown once, about 60 seconds from the first logo, as a PS3 capture shows them for 52 seconds while it loads a save. |
| Rumble | As the PS3's DualShock 3 gives it: the small motor only on or off, the large motor in 256 steps. |
| Adaptive triggers | R2 gives a light click for the pistol, shotgun, sniper rifle and rocket launcher, before the point where the game fires, so the click fires the gun. Automatic guns resist lightly until the first bullet, then leave R2 free and pulse it once per bullet. Both triggers stay free when unarmed, with a grenade or molotov, in vehicles and in menus, and L2 always does. Taking out the phone or cycling weapons leaves R2 as it was. |
| Drive-bys | L1 fires at once, as on the PS3, by turning off the GTA V style drive-bys of Proper Cover and Drive-by. |
| Quitting | Turns off Console Select Menu, whose plugin can keep the game from quitting ([issue 4](https://github.com/gennariarmando/iv-console-select-menu/issues/4), [issue 9](https://github.com/gennariarmando/iv-console-select-menu/issues/9)). |
| Screen | On KDE Plasma, gamescope opens on the primary screen, whichever screen has focus. |

How R2 pushes back for each weapon, drawn from the effects
`src/plugins/ps5-triggers` sends:

![R2's own spring pushes back all the way, and the effects add light resistance on top. R2 pressed in from 0 to 100 percent: pistols resist from about 45 percent and click at 67, shotguns from about 37 to 80, sniper rifles from about 52 to 88, the rocket launcher from about 80 to 88, and the game fires at 91. Automatic guns resist from about 19 percent until the first bullet. Then, held down, an automatic gun leaves R2 free and pulses it once per bullet: submachine guns at 30 Hz for 33 ms every 66 ms, assault rifles at 15 Hz for 66 ms every 133 ms, the flamethrower and minigun at 55 Hz for 18 ms every 36 ms.](src/assets/trigger-effects.gif)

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
- For the loading screens: Python 3 and Pillow, which writes the DXT1
  textures, the package `python-pillow` on Arch Linux. Tested with Pillow 13.0.

Tested on CachyOS with KDE Plasma 6.8, Proton Experimental and gamescope 3.17.

[src/installing.md](src/installing.md) says what the mod puts where, what it
changes and how to remove it, for you or a coding agent such as Claude Code.

## How it works

- `src/plugins/console-loading` hooks the game's loading screen functions and
  puts off the shutdown of the paintings, and the stop of the loading music,
  until the game fades in. It checks the bytes it patches and leaves other
  versions of the game alone.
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
  show the logos, then one painting per screen in the PS3's order, and
  `add-paintings.py` beside it puts the three paintings the PS3 texture file
  lacks into it.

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
([LICENSE](LICENSE)), and this README and the pictures in `src/assets` under
CC BY-SA 4.0 ([LICENSE-PROSE](LICENSE-PROSE)). The PS3 paintings belong to
Rockstar Games and are not part of this repository.
