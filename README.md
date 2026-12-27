# Dynamic Glass Dock

A macOS-style dock for Linux that turns **every** app icon into a matching glass tile. Pin any app and its icon is restyled automatically: no icon pack, no manual editing.

![The dock in grayscale](docs/images/hero.png)

- **Any icon works.** Round logos, folders, odd shapes and old square icons all become the same rounded glass tile.
- **Eight looks,** switched live from the settings window or the command line.
- **Smooth motion.** Magnification, reordering and dropping run on springs, so icons glide instead of jumping.

Dynamic Glass Dock is a modified build of the [Noctalia](https://noctalia.dev/) desktop shell, whose dock it extends. You get all of Noctalia with this dock in it.

## Icon styles

| Style | What it does |
| --- | --- |
| Original | Leaves icons exactly as your icon theme draws them |
| Automatic | Light or Dark, following your theme |
| Full Color | The app's own colors on a glass tile |
| Light | White tiles with colored symbols |
| Dark | Near-black tiles with colored symbols |
| Grayscale | Every icon in matching grays |
| Clear | See-through tiles that pick up what is behind the dock |
| Tinted | Every icon in one color of your choice |

![All icon styles](docs/images/styles.png)

![Magnification](docs/images/magnify.gif)

## What you need

- A Wayland compositor that [Noctalia supports](https://docs.noctalia.dev/), such as Hyprland, Niri or Sway
- GCC 13 or newer, about 2 GB of free disk space for the build, and a few minutes

It is built and tested on CachyOS (Arch) with Hyprland. The installer also knows the package names for Fedora, openSUSE, Debian and Ubuntu, taken from Noctalia's build guide, but those have not been tested yet. Reports are welcome.

## Install

```bash
git clone https://github.com/wakeupaj/dynamic-glass-dock.git
```

```bash
cd dynamic-glass-dock && ./install.sh
```

If something needed for the build is missing, the installer stops and prints the exact command for your distribution. Run that, then run `./install.sh` again.

It installs into your home folder, never asks for root, and leaves an official Noctalia untouched.

### Start it

In your compositor's autostart, replace `noctalia` with the full path of the new command, then log out and back in.

**Hyprland** (`hyprland.conf`)

```ini
exec-once = ~/.local/bin/dynamic-glass-dock
```

**Niri** (`config.kdl`)

```kdl
spawn-at-startup "sh" "-c" "exec ~/.local/bin/dynamic-glass-dock"
```

**Sway** (`config`)

```
exec ~/.local/bin/dynamic-glass-dock
```

Run only one: if the official Noctalia also starts, you will have two shells.

### Choose a look

Open **Settings > Dock**, turn on **Enabled**, and pick an **Icon Style** under **Icons**.

![The settings page](docs/images/settings.png)

Or from a terminal, while the dock is running:

```bash
dynamic-glass-dock style grayscale
```

```bash
dynamic-glass-dock style tinted && dynamic-glass-dock tint '#e58fa3'
```

```bash
dynamic-glass-dock glass 0.6
```

If the command is not found, `~/.local/bin` is not on your `PATH`; use the full path.

### Settings file

The same options in `~/.config/noctalia/config.toml`:

```toml
[dock]
enabled = true
icon_style = "grayscale" # original, automatic, color, light, dark, grayscale, clear, tinted
icon_tint = "primary"    # a theme color or "#rrggbb", used by tinted
icon_glass = 1.0         # 0.0 is flat, 1.0 is full glass
```

Each monitor can have its own look: put the same options under `[dock.monitor.DP-1]`, using your monitor's name.

Changes made in the settings window are stored separately and win over this file.

## Update

```bash
git pull && ./install.sh
```

This version is built on Noctalia **v5.8.0**. If your distribution installs a newer Noctalia, `dynamic-glass-dock` starts the official one instead and says so, because an older build should not handle newer settings. The dock then looks like the standard one until this project catches up. To start this build anyway, set `DGD_FORCE=1`.

## Uninstall

```bash
./uninstall.sh
```

Change your autostart back to `noctalia` first. Your Noctalia settings stay; the official version reports the three `icon_` options as unknown and ignores them.

## How it works

Each icon goes through four steps when it first appears in the dock. The result is kept in memory.

1. **Find the artwork.** The icon the app itself ships is used, not the icon theme's version, so every style starts from the real thing.
2. **Take it apart.** If the icon is already a tile or a disc, its background gradient is measured and separated from the symbol. Any other shape is kept whole and placed on a new tile.
3. **Recolor.** The style picks new colors for the tile and the symbol. A white symbol on a colored tile takes over that color in Light and Dark, so Discord stays blurple.
4. **Light it.** A bright rim, a soft highlight and a small shadow under the symbol make it glass.

The code is in [`overlay/src/shell/dock/icon_style.cpp`](overlay/src/shell/dock/icon_style.cpp), and the spring motion in [`dock_motion.h`](overlay/src/shell/dock/dock_motion.h).

| Path | Contents |
| --- | --- |
| `overlay/` | New source files and tests |
| `patches/` | Changes to Noctalia's own files |
| `bin/` | The `dynamic-glass-dock` command |
| `install.sh`, `uninstall.sh` | Set up and remove |
| `AGENTS.md` | Instructions for AI coding agents |

## Good to know

- Only the dock is restyled. The launcher and other panels keep your icon theme.
- Icons are analyzed, not redesigned by hand, so an unusual one can come out less than perfect. Open an issue with the app's name if you find one.
- The see-through dock background is blurred only if your compositor supports background blur for Noctalia.

## Credits

Created by **AJ** ([@wakeupaj](https://github.com/wakeupaj)) of **Glostars Development Studios**.

Built on [Noctalia](https://github.com/noctalia-dev/noctalia) by the Noctalia authors. This is an independent project, not affiliated with or endorsed by Noctalia or Apple. App names and logos in the pictures belong to their owners.

## License

[MIT](LICENSE)
