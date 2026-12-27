#pragma once

#include "config/config_types.h"
#include "render/core/image_decoder.h"

#include <array>

namespace shell::dock {

  struct IconStyleOptions {
    DockIconStyle style = DockIconStyle::Original;
    std::array<float, 3> tint{0.5F, 0.5F, 0.5F}; // sRGB 0..1, used by Tinted
    float glass = 1.0F;                          // strength of the glass lighting, 0..1
    bool lightTheme = false;                     // resolves Automatic, and the symbol color of Clear
  };

  // Automatic becomes Light or Dark; every other style is returned unchanged.
  [[nodiscard]] DockIconStyle effectiveIconStyle(DockIconStyle style, bool lightTheme) noexcept;

  // Redraws any app icon as a size x size glass tile. Icons that already fill a tile are split into background and
  // symbol so each can be recolored; other shapes are placed on a tile. Returns an empty image when the style is
  // Original or the source has nothing to draw, so the caller can fall back to the untouched icon.
  [[nodiscard]] LoadedImageFile makeStyledIcon(const LoadedImageFile& source, int size, const IconStyleOptions& options);

} // namespace shell::dock
