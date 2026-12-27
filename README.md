![Dynamic Glass Dock](docs/images/title.png)

![Icons growing as the pointer moves along the dock](docs/images/magnify.gif)

A macOS-style dock for Linux that turns **every** app icon into a matching glass tile. Pin any app and its icon is restyled automatically: no icon pack, no manual editing.

- **Any icon works.** Round logos, folders, odd shapes and old square icons all become the same rounded glass tile.
- **Your own icons.** Right-click any app to give it a different picture. It gets the same glass look.
- **Eight looks,** switched live from the settings window or the command line.
- **Smooth motion.** Magnification, reordering and dropping run on springs, so icons glide instead of jumping.
- **Quiet feedback.** Icons press in and light up when you click them, and a soft, low tap follows the pointer from icon to icon. Pick from four sounds, or turn either one off.
- **Light.** It uses about as much processor time and memory as the standard dock. [See the measurements.](#speed-and-memory)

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

![The dock in grayscale](docs/images/hero.png)

## What you need

- A Wayland compositor that [Noctalia supports](https://docs.noctalia.dev/), such as Hyprland, Niri or Sway
- GCC 13 or newer, about 1 GB of free disk space while it compiles, and a few minutes

It is built and tested on CachyOS (Arch) with Hyprland. The installer also knows the package names for Fedora, openSUSE, Debian and Ubuntu, taken from Noctalia's build guide, but those have not been tested yet. Reports are welcome.

## Install

```bash
git clone https://github.com/wakeupaj/dynamic-glass-dock.git
```

```bash
cd dynamic-glass-dock && ./install.sh
```

If something needed for the build is missing, the installer stops and prints the exact command for your distribution. Run that, then run `./install.sh` again.

It installs into your home folder, never asks for root, and leaves an official Noctalia untouched. The build files are deleted afterwards; what stays takes about 40 MB.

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

### Change an app's icon

Right-click the app in the dock, choose **Change Icon…** and pick an image (SVG, PNG and other common formats). **Use Original Icon** in the same menu takes it back.

![Changing an icon from the right-click menu](docs/images/change-icon.png)

Every app in the dock is also listed under **App Icons** in **Settings > Dock**, where you can type the name of an icon from your icon theme as well. Or from a terminal:

```bash
dynamic-glass-dock icon firefox ~/Pictures/my-firefox.svg
```

```bash
dynamic-glass-dock icon firefox reset
```

### Sound and click effect

Both are under **Feedback** in **Settings > Dock**, with a volume slider for the hover sound and a choice of four:

| Sound | What it is like |
| --- | --- |
| Soft | Low and rounded, the default |
| Wood | A little higher, more of a knock |
| Deep | The lowest, a dull thump |
| Tick | Short and high |

Choosing one plays it. Or from a terminal:

```bash
dynamic-glass-dock msg config-set dock.hover_sound_type '"wood"'
```

The sound also needs **Shell Sounds**, under **Services** in the settings, and it follows Noctalia's sound volume.

### Settings file

The same options in `~/.config/noctalia/config.toml`:

```toml
[dock]
enabled = true
icon_style = "grayscale"  # original, automatic, color, light, dark, grayscale, clear, tinted
icon_tint = "primary"     # a theme color or "#rrggbb", used by tinted
icon_glass = 1.0          # 0.0 is flat, 1.0 is full glass
click_effect = true       # icons press in and light up
hover_sound = true        # a soft tap on each icon
hover_sound_type = "soft" # soft, wood, deep or tick
hover_sound_volume = 0.5  # 0.0 to 1.0

[dock.app_icons] # by the app's ID, as listed under Pinned Apps
firefox = "~/Pictures/my-firefox.svg"
"org.gnome.Calculator" = "accessories-calculator"
```

Every option here is also in the settings window; turn on **Advanced** there to see all of them.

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

Change your autostart back to `noctalia` first. Your Noctalia settings stay; the official version reports the options this project adds as unknown and ignores them.

## How it works

Each icon goes through four steps when it first appears in the dock. The result is kept in memory.

1. **Find the artwork.** The icon the app itself ships is used, not the icon theme's version, so every style starts from the real thing.
2. **Take it apart.** If the icon is already a tile or a disc, its background gradient is measured and separated from the symbol. Any other shape is kept whole and placed on a new tile.
3. **Recolor.** The style picks new colors for the tile and the symbol. A white symbol on a colored tile takes over that color in Light and Dark, so Discord stays blurple.
4. **Light it.** A bright rim, a soft highlight and a small shadow under the symbol make it glass.

The code is in [`overlay/src/shell/dock/icon_style.cpp`](overlay/src/shell/dock/icon_style.cpp), the spring motion in [`dock_motion.h`](overlay/src/shell/dock/dock_motion.h), and the click effect in [`click_motion.h`](overlay/src/shell/dock/click_motion.h).

| Path | Contents |
| --- | --- |
| `overlay/` | New source files and tests |
| `patches/` | Changes to Noctalia's own files |
| `bin/` | The `dynamic-glass-dock` command |
| `install.sh`, `uninstall.sh` | Set up and remove |
| `AGENTS.md` | Instructions for AI coding agents |

## Speed and memory

Measured against the official Noctalia v5.8.0 with 12 apps in the dock, on an 8-core desktop with an NVIDIA graphics card at 1920 × 1080. Three runs each, taking turns; the numbers are for the whole shell.

| | Official | Dynamic Glass Dock |
| --- | --- | --- |
| Processor at rest | 0.07% of one core | 0.07% of one core |
| Processor while sweeping over the icons | 3 to 6% of one core | 2 to 6% of one core |
| Memory | 43 to 46 MB | 46 to 48 MB |
| Graphics memory | 69 MB | 59 MB |
| Adding or removing an app | 12 to 29 ms | 7 to 10 ms |
| Processor time to start | 0.21 to 0.24 s | 0.26 to 0.27 s |
| Program size | 28 MB | 25 MB |

- Nothing is drawn while the dock is still, and the sound stream closes three seconds after the last tap.
- Restyled icons are kept in a cache of at most 4 MB.
- The dock was run under AddressSanitizer and UndefinedBehaviorSanitizer while hovering, clicking, dragging, changing icons and switching every style and edge. They found no memory errors and no leaks from the dock. About 14,000 deliberately odd images went through the icon code the same way.

## Good to know

- Only the dock is restyled. The launcher and other panels keep your icon theme.
- Icons are analyzed, not redesigned by hand, so an unusual one can come out less than perfect. Open an issue with the app's name if you find one.
- The see-through dock background is blurred only if your compositor supports background blur for Noctalia.

## Credits

Created by **AJ** ([@wakeupaj](https://github.com/wakeupaj)) of **Glostars Development Studios**.

Built on [Noctalia](https://github.com/noctalia-dev/noctalia) by the Noctalia authors. This is an independent project, not affiliated with or endorsed by Noctalia or Apple. App names and logos in the pictures belong to their owners.

## License

[MIT](LICENSE)
