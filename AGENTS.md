# Instructions for AI agents

Dynamic Glass Dock is Noctalia v5.8.0 (a Wayland desktop shell) with a restyled dock. `install.sh` downloads the
official source, applies `patches/` and `overlay/`, compiles it and installs it for the current user.

## Install it for a user

1. Check the session: `echo $XDG_SESSION_TYPE` must print `wayland`. Noctalia needs a compositor such as Hyprland, Niri
   or Sway. It does not run on X11, and it is not meant for GNOME.
2. Clone the repository, go into it, and run `./install.sh --check`.
   - Exit code 0: everything needed is installed.
   - Otherwise it prints one package command. It needs root, so show it to the user and let them run or approve it.
     Then check again.
3. Run `./install.sh`. Do not use sudo. Compiling takes several minutes, so allow at least 20 or run it in the
   background. On failure it prints the first errors and the path of the full log. If the compiler was killed, memory ran
   out: use `./install.sh --jobs 2`.
4. Find how the shell starts now: search the compositor's config for `noctalia` (for example `~/.config/hypr`,
   `~/.config/niri`, `~/.config/sway`), and check `systemctl --user list-unit-files | grep -i noctalia`.
5. Back up that file. Replace the command `noctalia` with the full path `~/.local/bin/dynamic-glass-dock`. If a user
   service starts it, change the service with an override instead of editing the packaged file. Leave commands such as
   `noctalia msg ...` in keybinds as they are; they work with this build.
6. Ask before restarting the shell or ending the session. The change takes effect at the next login.
7. Afterwards, turn the dock on and set the look the user wants:

   ```bash
   ~/.local/bin/dynamic-glass-dock msg dock-show
   ~/.local/bin/dynamic-glass-dock style grayscale
   ```

## Check that it works

- `~/.local/bin/dynamic-glass-dock --version` prints the version.
- `pgrep -a noctalia` shows one shell process, from `~/.local/opt/dynamic-glass-dock/bin/noctalia`. If it shows
  `/usr/bin/noctalia`, either the autostart was not changed, or the distribution has a different Noctalia version and the
  launcher chose the official one. In the second case, tell the user. Do not set `DGD_FORCE=1` without asking.
- `~/.local/bin/dynamic-glass-dock style` prints the current style.

## Options

| Command | Setting in `[dock]` | Values |
| --- | --- | --- |
| `style NAME` | `icon_style` | `original`, `automatic`, `color`, `light`, `dark`, `grayscale`, `clear`, `tinted` |
| `tint '#rrggbb'` | `icon_tint` | a hex color, or in the file also a theme color such as `primary` |
| `glass N` | `icon_glass` | `0.0` to `1.0` |
| `icon APP IMAGE` | `[dock.app_icons]`, one line per app | an image file or an icon name; `icon APP reset` goes back |
| `msg config-set dock.click_effect false` | `click_effect` | `true`, `false` |
| `msg config-set dock.hover_sound false` | `hover_sound` | `true`, `false`; also needs `[audio] enable_sounds = true` |
| `msg config-set dock.hover_sound_type '"NAME"'` | `hover_sound_type` | `soft`, `wood`, `deep`, `tick` |
| `msg config-set dock.hover_sound_volume N` | `hover_sound_volume` | `0.0` to `1.0` |

`APP` is the desktop file's name without `.desktop`, as in `dock.pinned`. Every option is also in Settings > Dock.

These commands need the shell to be running. When it is not, edit `~/.config/noctalia/config.toml`. Settings changed in
the app are stored in `~/.local/state/noctalia/settings.toml` and win over that file.

## Undo

Change the autostart back to `noctalia`, then run `./uninstall.sh`. The previous build is kept in
`~/.local/opt/dynamic-glass-dock.previous` after an update; swap the two folders to go back.

## Change the code

- New files go in `overlay/`, with the same paths as in Noctalia. Edits to existing files go in
  `patches/noctalia-v5.8.0.patch`.
- Run `./install.sh --keep-build`, or the build files are deleted after installing. The patched source is then in
  `~/.cache/dynamic-glass-dock/noctalia-v5.8.0`. Edit and build there, then copy changed new
  files back to `overlay/` and regenerate the patch with `git diff --diff-filter=M`, excluding files from `overlay/`.
  `install.sh` resets that folder whenever `patches/` or `overlay/` change, so copy your work back first.
- `./install.sh --test` builds and runs the dock's tests.
- To move to a new Noctalia release: rebase the patch, rename it, and update `tag` and `commit` in `install.sh`, the
  version in both guides, and the pictures if the look changed.
- Follow Noctalia's code style, and add a test for behavior you change.
