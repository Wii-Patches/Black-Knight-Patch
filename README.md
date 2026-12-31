# Sonic and the Black Knight - Controller Patch

Play **Sonic and the Black Knight** (Wii) with a **GameCube controller** or a **Classic Controller**
instead of a Wii Remote and Nunchuk. The game has no support for either on its own: this patch makes the
game believe a Wii Remote with a Nunchuk is attached and feeds it your pad's buttons, stick and sword swings.
Works on the USA (`RENE8P`), European (`RENP8P`) and Japanese (`RENJ8P`, *Sonic to Ankoku no Kishi*) releases.

The patch is applied to your own copy of the game: drop a clean `.wbfs` or `.iso` onto the patcher and play the
result on a Wii (USB loader) or in Dolphin.

![Sonic and the Black Knight](assets/logo.png)

## Features

- **GameCube controller support**: a pad in port 1 works on its own. **No Wii Remote needed.** If a Wii Remote
  is connected as well, its buttons keep working.
- **Classic Controller / Classic Controller Pro support**: plug it into the Wii Remote as usual. The Classic
  Controller takes the place of the Nunchuk.
- **Sword swings on a button**: the game detects sword swings and kicks from the Wii Remote's and the
  Nunchuk's motion sensors. The patch raises the same swing signals when you press X or Y, so no waggling.
- **No "connect a Nunchuk" screens**: the game is told a Nunchuk is present while a pad is in use.
- **Cross-region**: USA, Europe and Japan.

## Controls

| GameCube controller | Classic Controller | Wii Remote + Nunchuk equivalent |
| --- | --- | --- |
| **Control Stick** | **Left Stick** | Nunchuk stick (move, steer) |
| **A** | **A** | A |
| **B** | **B** | B |
| **X** | **X** | Swing the Wii Remote (sword) |
| **Y** | **Y** | Swing the Nunchuk (kick) |
| **L** | **L / ZL** | Nunchuk Z |
| **R** | **R / ZR** | Nunchuk C |
| **D-Pad** | **D-Pad** | D-Pad |
| **Start** | **Plus (+)** | Plus (+) |
| - | **Minus (-)** | Minus (-) |
| **Z** | **Home** | HOME Menu |

Hold the stick left, right, up or down while pressing X to choose the direction of the sword swing; with the
stick centred the swings alternate left and right.

## Using the Patcher

### Desktop GUI Patcher

Download the build for your system from the [Releases](../../releases) page (or the latest CI run), or run it
with Python 3:

```bash
python3 tools/gui.py
```

1. Drag and drop your `Sonic and the Black Knight` disc image (`.wbfs` / `.iso`), or click the box to choose one.
2. Tick the patches you want (both are on by default).
3. The disc image is patched in place and the original is kept alongside as `<name>.bak`.

USB loaders look titles up by their folder name, so the patched image keeps its name and place.
Disable the loader's own cheat / hook / debugger options for the patched disc: the patch uses the same
low memory a Gecko code handler does.

### Command-line patcher

```bash
python3 tools/patch_disc.py "Sonic and the Black Knight (USA).wbfs" --cc --gc
python3 tools/patcher.py /path/to/main.dol /path/to/patched_main.dol --cc --gc
```

Needs [wit](https://wit.wiimm.de/) (Wiimms ISO Tool) on your `PATH` for disc images; the GUI builds bundle it.

## Testing

- **USA (`RENE8P`)**: patched disc played in Dolphin with a GameCube controller and with a Classic Controller,
  from the title screen through to the first stage (movement, jump, sword swing and kick).
- **Europe (`RENP8P`) and Japan (`RENJ8P`)**: every patched site is verified byte for byte against each
  release's retail `main.dol` (`tools/verify.py`). These releases have not been booted yet, and none of
  this has been tried on a real console.

## How it works

See [docs/TECHNICAL.md](docs/TECHNICAL.md) for the hooks and the memory layout.

## Building the patch

The prebuilt definitions in `tools/prebuilt/` are generated from `src/gcpad/` with devkitPPC. Every address is
found for each release by a masked signature search against the USA `main.dol`, never hard-coded:

```bash
SBK_DOLS=/path/with/RENE8P.dol,RENP8P.dol,RENJ8P.dol python3 tools/gen_prebuilt.py
python3 tools/check.py        # consistency checks
SBK_DOLS=/path/with/the/dols python3 tools/verify.py
```

## Credits

Classic Controller codes build on the work of Vague Rant, crediar and ThomasLin; the GameCube controller
polling approach comes from the [Barrel Blast Patch](https://github.com/Wii-Patches/Barrel-Blast-Patch).

## License

MIT License. See [LICENSE](LICENSE) for details.

Copyright (c) 2026-2027 quatric


---

## Contact

- Discord: https://discord.gg/GDsUqK498S

## Crash reports

If the patcher crashes or shows an error message, an anonymous report goes to the developer's [Sentry](https://sentry.io) so the problem can be fixed: what went wrong and where in the program, this build's name, the operating system and Python versions, and the last lines of the window's log. Disc image names are kept; folders, user names, addresses and anything you typed are not. Sentry's servers note the country and city a report comes from; the address itself is not stored. Nothing is sent while everything works.

It uses only Python's standard library, runs in the background and gives up after a few seconds, so it can't get in the way of patching. To switch it off, set the environment variable `DO_NOT_TRACK=1` (or `NO_CRASH_REPORT=1`) before opening the patcher, or create an empty file called `.wii-patches-no-crash-report` in your home folder. The code is `tools/crash_report.py`.
