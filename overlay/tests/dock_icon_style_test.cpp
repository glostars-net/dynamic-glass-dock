#include "shell/dock/icon_style.h"
#include "tests/test_check.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace {
  constexpr int kSize = 96;

  using Rgb8 = std::array<int, 3>;

  LoadedImageFile canvas(int size) {
    return {.rgba = std::vector<std::uint8_t>(static_cast<std::size_t>(size * size) * 4U, 0), .width = size, .height = size};
  }

  void put(LoadedImageFile& image, int x, int y, Rgb8 c, int a = 255) {
    auto* p = &image.rgba[static_cast<std::size_t>(y * image.width + x) * 4U];
    p[0] = static_cast<std::uint8_t>(c[0]);
    p[1] = static_cast<std::uint8_t>(c[1]);
    p[2] = static_cast<std::uint8_t>(c[2]);
    p[3] = static_cast<std::uint8_t>(a);
  }

  std::array<int, 4> get(const LoadedImageFile& image, int x, int y) {
    const auto* p = &image.rgba[static_cast<std::size_t>(y * image.width + x) * 4U];
    return {p[0], p[1], p[2], p[3]};
  }

  // A square or round background with a plain square symbol in the middle.
  LoadedImageFile icon(Rgb8 background, Rgb8 symbol, bool round, int alpha = 255) {
    constexpr int size = 128;
    auto image = canvas(size);
    for (int y = 0; y < size; ++y) {
      for (int x = 0; x < size; ++x) {
        const int dx = 2 * x + 1 - size;
        const int dy = 2 * y + 1 - size;
        if (!round || dx * dx + dy * dy <= size * size) {
          put(image, x, y, std::max(std::abs(dx), std::abs(dy)) < size / 3 ? symbol : background, alpha);
        }
      }
    }
    return image;
  }

  int spread(const std::array<int, 4>& p) { return std::max({p[0], p[1], p[2]}) - std::min({p[0], p[1], p[2]}); }
} // namespace

int main() {
  using shell::dock::effectiveIconStyle;
  using shell::dock::makeStyledIcon;
  constexpr Rgb8 blue{88, 101, 242};
  constexpr Rgb8 white{255, 255, 255};
  constexpr int middle = kSize / 2;
  constexpr int side = kSize / 6; // on the tile, beside the symbol

  TEST_CHECK(effectiveIconStyle(DockIconStyle::Automatic, true) == DockIconStyle::Light);
  TEST_CHECK(effectiveIconStyle(DockIconStyle::Automatic, false) == DockIconStyle::Dark);
  TEST_CHECK(effectiveIconStyle(DockIconStyle::Clear, true) == DockIconStyle::Clear);

  // Nothing to draw: the caller keeps the original.
  TEST_CHECK(makeStyledIcon(icon(blue, white, false), kSize, {.style = DockIconStyle::Original}).rgba.empty());
  TEST_CHECK(makeStyledIcon({}, kSize, {.style = DockIconStyle::Dark}).rgba.empty());
  TEST_CHECK(makeStyledIcon(canvas(32), kSize, {.style = DockIconStyle::Dark}).rgba.empty());
  TEST_CHECK(makeStyledIcon(icon(blue, white, false), 0, {.style = DockIconStyle::Dark}).rgba.empty());
  LoadedImageFile truncated = icon(blue, white, false);
  truncated.rgba.resize(100);
  TEST_CHECK(makeStyledIcon(truncated, kSize, {.style = DockIconStyle::Dark}).rgba.empty());

  // Square and round icons both become the same rounded tile, in every style.
  for (const bool round : {false, true}) {
    for (const auto& option : kDockIconStyles) {
      if (option.value == DockIconStyle::Original) {
        continue;
      }
      const auto tile = makeStyledIcon(icon(blue, white, round), kSize, {.style = option.value});
      TEST_CHECK(tile.width == kSize);
      TEST_CHECK(tile.height == kSize);
      TEST_CHECK(tile.rgba.size() == static_cast<std::size_t>(kSize * kSize) * 4U);
      TEST_CHECK(get(tile, 0, 0)[3] == 0);
      TEST_CHECK(get(tile, kSize - 1, kSize - 1)[3] == 0);
      TEST_CHECK(get(tile, middle, side)[3] > 0);
    }

    const auto source = icon(blue, white, round);
    const auto color = makeStyledIcon(source, kSize, {.style = DockIconStyle::Color, .glass = 0.0F});
    TEST_CHECK(std::abs(get(color, side, middle)[2] - 242) < 8);
    TEST_CHECK(get(color, middle, middle)[0] > 245);

    // The white symbol takes over the background's color when the tile turns light or dark.
    const auto light = makeStyledIcon(source, kSize, {.style = DockIconStyle::Light});
    TEST_CHECK(get(light, side, middle)[0] > 200);
    TEST_CHECK(spread(get(light, side, middle)) < 4);
    TEST_CHECK(spread(get(light, middle, middle)) > 60);
    const auto dark = makeStyledIcon(source, kSize, {.style = DockIconStyle::Dark});
    TEST_CHECK(get(dark, side, middle)[0] < 90);
    TEST_CHECK(spread(get(dark, middle, middle)) > 60);

    const auto clear = makeStyledIcon(source, kSize, {.style = DockIconStyle::Clear});
    TEST_CHECK(get(clear, side, middle)[3] < 140);
    TEST_CHECK(get(clear, middle, middle)[3] > 220);

    const auto red = makeStyledIcon(source, kSize, {.style = DockIconStyle::Tinted, .tint = {0.9F, 0.2F, 0.2F}});
    TEST_CHECK(get(red, side, middle)[0] > get(red, side, middle)[2] + 20);
  }

  // Grayscale leaves no color anywhere, whatever the input.
  for (const auto& source : {icon(blue, white, false), icon({240, 40, 10}, {20, 220, 60}, true), icon(white, blue, false, 150)}) {
    const auto grayscale = makeStyledIcon(source, kSize, {.style = DockIconStyle::Grayscale});
    for (int y = 0; y < kSize; ++y) {
      for (int x = 0; x < kSize; ++x) {
        TEST_CHECK(spread(get(grayscale, x, y)) <= 1);
      }
    }
    // The symbol stays readable.
    TEST_CHECK(std::abs(get(grayscale, middle, middle)[0] - get(grayscale, side, middle)[0]) > 40);
  }

  // A free-form shape is placed on a tile, smaller than the tile.
  auto strip = canvas(100);
  for (int y = 0; y < 100; ++y) {
    for (int x = 40; x < 60; ++x) {
      put(strip, x, y, {200, 30, 30});
    }
  }
  const auto placed = makeStyledIcon(strip, kSize, {.style = DockIconStyle::Color});
  TEST_CHECK(spread(get(placed, middle, middle)) > 100);
  TEST_CHECK(spread(get(placed, side, middle)) < 4);
  TEST_CHECK(spread(get(placed, middle, 6)) < 4);

  // Tiny and one-pixel sources are fine.
  auto dot = canvas(1);
  put(dot, 0, 0, blue);
  TEST_CHECK(!makeStyledIcon(dot, 1, {.style = DockIconStyle::Grayscale}).rgba.empty());
  TEST_CHECK(!makeStyledIcon(dot, kSize, {.style = DockIconStyle::Dark}).rgba.empty());
  return 0;
}
