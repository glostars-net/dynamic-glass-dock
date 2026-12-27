#!/usr/bin/env bash
# Builds Noctalia with the Dynamic Glass Dock and installs it for the current user. Never needs root.
set -euo pipefail

tag=v5.8.0
commit=102ad37c506cfa11607b041bb1f32e9c1cac1b36
upstream=https://github.com/noctalia-dev/noctalia.git

here=$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)
prefix=${DGD_PREFIX:-$HOME/.local/opt/dynamic-glass-dock}
bindir=${DGD_BINDIR:-$HOME/.local/bin}
work=${XDG_CACHE_HOME:-$HOME/.cache}/dynamic-glass-dock
jobs=
check_only=
run_tests=
keep_build=

usage() {
    cat <<EOF
Usage: ./install.sh [options]
  --check      Only check that everything needed to build is there
  --test       Also build and run the dock's tests before installing
  --keep-build Keep the source and build files, for working on the code
  --jobs N     Compile N files at a time (default: what your memory allows)
  -h, --help   Show this help

Installs to $prefix and $bindir/dynamic-glass-dock.
Change these with the environment variables DGD_PREFIX and DGD_BINDIR.
EOF
}
say() { printf '\033[1m==>\033[0m %s\n' "$*"; }
die() { printf '\033[1;31merror:\033[0m %s\n' "$*" >&2; exit 1; }

while (($#)); do
    case $1 in
    --check) check_only=1 ;;
    --test) run_tests=1 ;;
    --keep-build) keep_build=1 ;;
    --jobs) [[ ${2-} =~ ^[1-9][0-9]*$ ]] || die "--jobs needs a number"; jobs=$2; shift ;;
    -h | --help) usage; exit 0 ;;
    *) usage >&2; die "unknown option: $1" ;;
    esac
    shift
done
((EUID != 0)) || die "run this as your normal user, not with sudo"
[[ $prefix == /* && $prefix != / && $bindir == /* ]] || die "DGD_PREFIX and DGD_BINDIR must be full paths"

# The package names come from Noctalia's own build guide.
packages() {
    local id=" "
    [[ -r /etc/os-release ]] && id=" $(. /etc/os-release && echo "${ID-} ${ID_LIKE-}") "
    case $id in
    *" arch "* | *" cachyos "*)
        echo "sudo pacman -S --needed git meson gcc wayland wayland-protocols libglvnd freetype2 fontconfig cairo pango harfbuzz libxkbcommon glib2 libsecret libsodium sdbus-cpp libpipewire wireplumber polkit pam curl libwebp libjxl libsndfile librsvg libqalculate libxml2 md4c tomlplusplus libical nlohmann-json stb jemalloc" ;;
    *" fedora "*)
        echo "sudo dnf install git meson gcc-c++ wayland-devel wayland-protocols-devel libEGL-devel mesa-libGLES-devel freetype-devel fontconfig-devel cairo-devel pango-devel harfbuzz-devel libxkbcommon-devel glib2-devel libsecret-devel libsodium-devel sdbus-cpp-devel pipewire-devel wireplumber-devel pam-devel polkit-devel libcurl-devel libwebp-devel libjxl-devel libsndfile-devel librsvg2-devel libqalculate-devel libxml2-devel md4c-devel tomlplusplus-devel libical-devel json-devel stb_image_resize2-devel stb_image_write-devel jemalloc-devel" ;;
    *suse*)
        echo "sudo zypper install git meson gcc-c++ wayland-devel wayland-protocols-devel Mesa-libEGL-devel Mesa-libGLESv2-devel freetype2-devel fontconfig-devel cairo-devel pango-devel harfbuzz-devel libxkbcommon-devel glib2-devel libsecret-devel libsodium-devel sdbus-cpp-devel pipewire-devel wireplumber-devel pam-devel polkit-devel libcurl-devel libwebp-devel libjxl-devel libsndfile-devel librsvg-devel libqalculate-devel libxml2-devel md4c-devel tomlplusplus-devel libical-devel nlohmann_json-devel stb-devel jemalloc-devel" ;;
    *" debian "* | *" ubuntu "*)
        echo "sudo apt install git meson g++ libwayland-dev wayland-protocols libegl-dev libgles-dev libfreetype-dev libfontconfig-dev libcairo2-dev libpango1.0-dev libharfbuzz-dev libxkbcommon-dev libglib2.0-dev libsecret-1-dev libsodium-dev libsdbus-c++-dev libpipewire-0.3-dev libwireplumber-0.5-dev libpam0g-dev libpolkit-agent-1-dev libpolkit-gobject-1-dev libcurl4-openssl-dev libwebp-dev libjxl-dev libsndfile1-dev librsvg2-dev libqalculate-dev libxml2-dev libmd4c-dev libtomlplusplus-dev libical-dev nlohmann-json3-dev libstb-dev libjemalloc-dev" ;;
    *)
        echo "See https://github.com/noctalia-dev/noctalia/blob/$tag/BUILDING.md for the packages of your distribution" ;;
    esac
}
missing() {
    printf '\nInstall what is needed to build, then run this again:\n\n  %s\n\n' "$(packages)" >&2
    die "$1"
}

say "Checking build tools"
for tool in git meson ninja pkg-config c++; do
    command -v "$tool" >/dev/null || missing "$tool is not installed"
done

say "Getting Noctalia $tag"
mkdir -p "$work"
free=$(df --output=avail -k "$work" | tail -n 1)
((free > 1048576)) || die "compiling needs about 1 GB of free space in $work"
source=$work/noctalia-$tag
if [[ ! -d $source/.git ]] || ! git -C "$source" rev-parse --quiet --verify HEAD >/dev/null 2>&1; then
    git init --quiet "$source"
    git -C "$source" fetch --quiet --depth 1 "$upstream" "refs/tags/$tag:refs/tags/$tag"
    git -C "$source" -c advice.detachedHead=false checkout --quiet "$tag"
fi
[[ $(git -C "$source" rev-parse HEAD) == "$commit" ]] ||
    die "$source is not the expected Noctalia $tag. Move that folder away and run this again."

say "Adding the glass dock"
# Only touch the sources when something changed, so running this again compiles just the difference.
state=$(cd "$here" && find patches overlay -type f -print0 | sort -z | xargs -0 sha256sum | sha256sum | cut -d ' ' -f 1)
if [[ ! -f $work/applied || $(<"$work/applied") != "$state" ]]; then
    rm -f "$work/applied"
    # The cached copy belongs to this script: put it back to the official state, then apply the changes.
    git -C "$source" checkout --quiet --force "$commit" -- .
    git -C "$source" apply --whitespace=nowarn "$here/patches/noctalia-$tag.patch"
    cp -r "$here/overlay/." "$source/"
    echo "$state" >"$work/applied"
fi

# Optimizing across files makes the program about a quarter smaller at the same speed.
setup=(--prefix="$prefix" --buildtype=release -Doptimization=2 -Db_lto=true -Dtests="$([[ $run_tests ]] && echo enabled || echo disabled)")
if [[ -f $source/build/build.ninja ]]; then
    setup+=(--reconfigure)
fi
if ! meson setup "$source/build" "$source" "${setup[@]}" >"$work/setup.log" 2>&1; then
    grep -E 'ERROR|not found' "$work/setup.log" | tail -n 5 >&2 || true
    missing "the build could not be set up, most often because a library is missing (full log: $work/setup.log)"
fi
if [[ $check_only ]]; then
    say "Everything needed to build is installed"
    exit 0
fi

if [[ -z $jobs ]]; then
    # Some files need well over 1 GB of memory to compile.
    memory=$(awk '/MemAvailable/ { print int($2 / 1572864) }' /proc/meminfo)
    jobs=$(nproc)
    ((memory >= jobs)) || jobs=$((memory > 0 ? memory : 1))
fi
targets=(noctalia noctalia-pam-helper)
tests=(dock_icon_style dock_icon_shadow dock_motion dock_edge_overlap dock_pinned_apps dock_click_motion dock_hover_sound config_schema_roundtrip settings_search)
if [[ $run_tests ]]; then
    targets+=("${tests[@]/%/_test}")
fi
say "Compiling with $jobs jobs. This takes a few minutes the first time"
if ! ninja -C "$source/build" -j "$jobs" "${targets[@]}" >"$work/build.log" 2>&1; then
    grep -E -A 5 'error:|FAILED' "$work/build.log" | head -n 40 >&2 || true
    die "the build failed (full log: $work/build.log). If it ran out of memory, try --jobs 2"
fi
if [[ $run_tests ]]; then
    say "Running tests"
    meson test -C "$source/build" --no-rebuild --print-errorlogs "${tests[@]}"
fi

say "Installing"
stage=$(mktemp -d "$work/stage.XXXXXX")
DESTDIR=$stage meson install -C "$source/build" --no-rebuild --strip --quiet
"$stage$prefix/bin/noctalia" --version >/dev/null || die "the new build does not start; nothing was changed"
mkdir -p "$(dirname "$prefix")" "$bindir"
# Swap whole folders, so a running shell never sees a half-written install. The last version stays as a way back.
if [[ -e $prefix ]]; then
    [[ -x $prefix/bin/noctalia ]] || die "$prefix exists but is not a Dynamic Glass Dock install; nothing was changed"
    rm -rf "$prefix.previous"
    mv "$prefix" "$prefix.previous"
fi
mv "$stage$prefix" "$prefix"
rm -rf "$stage"
printf -v quoted '%q' "$prefix"
launcher=$(<"$here/bin/dynamic-glass-dock")
printf '%s\n' "${launcher/@PREFIX@/$quoted}" >"$bindir/dynamic-glass-dock.new"
chmod +x "$bindir/dynamic-glass-dock.new"
mv "$bindir/dynamic-glass-dock.new" "$bindir/dynamic-glass-dock"

if [[ ! $keep_build ]]; then
    rm -rf "$work" # hundreds of megabytes that are only needed while compiling
fi

say "Installed $("$prefix/bin/noctalia" --version | head -n 1), $(du -sh "$prefix" | cut -f 1)"
cat <<EOF

Next:
  1. In your compositor's autostart, replace 'noctalia' with:
       $bindir/dynamic-glass-dock
  2. Log out and back in.
  3. Turn on the dock and choose a look in Settings > Dock > Icons, or run:
       $bindir/dynamic-glass-dock style grayscale
EOF
