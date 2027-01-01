# GTA 6 Stash Breakdown

See what the goods in your stash bags are worth, not just the total. Under the total on the HUD you
get a smaller row for **narcotics**, **jewelry** and **marked bills**, each with its icon and value.

![The rows under the stash bag total](docs/preview.png)

*A mockup of the normal layout.*

> **This mod is vibecoded.** The code and the icons were made with AI (Claude). I test it in my own game, but not on every
> runner and setup, so expect a bug here and there. Use it at your own risk, and please
> [open an issue](../../issues) if something looks wrong.

## Before you start

- You need a runner that loads `.asi` mods, such as Darner. See [Does it work with my runner?](#does-it-work-with-my-runner)
- You need the Xbox Series X version of the game, build **1.0.2.1**.

On anything else the mod turns itself off and changes nothing.

## Install

1. **Close the game.**
2. Download **`StashBreakdown.zip`** from the [latest release](../../releases/latest).
3. Open the zip. You need the file **`StashBreakdown.asi`**.
4. Open your runner's `mods` folder:

   | Runner | How to open it |
   | --- | --- |
   | Darner | Press **Windows + R**, paste `%LOCALAPPDATA%\darner\mods` and press Enter |
   | VODKA | Press **Windows + R**, paste `%LOCALAPPDATA%\VODKA\mods` and press Enter |
   | Vodka Continued | In the launcher: **Mods > Folders > Open folder** |
   | Larp More Better | Open the `mods` folder next to `larp-launcher.exe` |

   If there is no `mods` folder yet, make one in that place.
5. Drag `StashBreakdown.asi` into that folder. Do not put it in a subfolder.
6. Start the game and put on a stash bag with something in it. The rows appear under the total.

**To update,** close the game and replace the old `StashBreakdown.asi` with the new one. Your settings are kept.

**To remove it,** close the game and delete `StashBreakdown.asi`. You can also delete the
`StashBreakdown` folder next to it, which holds your settings and the log. Your saves are never touched.

## It doesn't show up

- An empty bag has no rows, and a category worth $0 has no row.
- Check that `StashBreakdown.asi` is directly in the `mods` folder and that you restarted the game.
- Open `StashBreakdown\StashBreakdown.log` in the `mods` folder. It says how far the mod got and why it
  stopped. If there is no log, the game did not load the mod.

Still stuck? [Open an issue](../../issues) and attach the log.

## Settings

The first run creates `StashBreakdown\StashBreakdown.ini` in the `mods` folder. Open it with Notepad.
Saving it changes the rows while you play.

| Setting | Normal | What it does |
| --- | --- | --- |
| `TextSize` | 70 | Size of the values, in percent of the total (20 to 150) |
| `IconSize` | 75 | Size of the icons, in percent of the bag icon (20 to 150) |
| `CircleSize` | 105 | Size of the dark circle; the icon stays the same (50 to 200) |
| `Border` | 100 | Thickness of the black border, in percent of the game's own; 0 for none (0 to 300) |
| `RowGap` | 6 | Space between the rows (0 to 60) |
| `Circle` | 1 | `0` removes the dark circle |
| `HideZeroRows` | 1 | `0` also shows categories worth $0 |
| `OffsetX`, `OffsetY` | 0 | Move the rows right and down; use minus for left and up (-600 to 600) |

To go back to normal, delete the file. The mod makes a new one the next time you start the game.

## Does it work with my runner?

| Runner | Status |
| --- | --- |
| Darner | Works. Tested in the game. |
| Vodka Continued 1.1.4 | Made to work from 0.1.8, both Native and Legacy. Checked against its source code, not tested in the game yet. |
| Larp More Better 0.9.1 | Made to work from 0.1.8. Checked against its source code, not tested in the game yet. The mod turns itself off if you switch on `LARP_RECOMP`, which is off normally. |
| VODKA (the original) | Should work from 0.1.8, the same way as Vodka Continued's Legacy mode. Not tested in the game yet. |
| PengVIn | No. It runs on Linux and this is a Windows mod. |

**What was tested in the game, on Darner:** the layout, narcotics with one and two bags, marked bills with one,
and that the rows follow what you pick up and put away. The jewelry row has not been seen in the game yet.

## How it works

The mod reads your inventory the way the game does to price loot, and asks the game's own rules
which buyer each item is for: drugs, jewelry or cash. It adds up what is in the bags you wear, not
those in the trunk or at home. The rows show while the green ring beside the bag total is on screen.

The game's own number cannot be read, so the rows are not checked against it. Goods for any other
buyer count towards the total but get no row.

The rows are four widgets of the game's own kinds: one shape for the icons, and three texts in the
font of the ammo counter, with its border. The game's widgets are not changed. The icons are the
game's category icons redrawn as outlines, not its texture files.

It hooks three functions, replaces one entry in the minimap's class table for its per-frame update,
and refuses to start if any function it uses does not hold the code it expects.

## Build it yourself

You need the Visual Studio 2022 Build Tools (C++) and CMake 3.28 or newer.

    powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Config Release

The mod ends up in `build\Release\StashBreakdown.asi`. `tools\package.ps1` packs it into a zip in `dist`,
and `tools\install-mod.ps1` copies it into Darner's `mods` folder (`-Runner Vodka` or `-Runner Both` for VODKA).

## Credits

Uses [MinHook](https://github.com/TsudaKageyu/minhook). See `THIRD_PARTY_NOTICES.txt`.

This is an unofficial fan project, not affiliated with Rockstar Games or Take-Two Interactive. It
contains no game files.
