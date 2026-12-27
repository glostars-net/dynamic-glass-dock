#pragma once

#include "shell/dock/dock_motion.h"

#include <algorithm>

// Motion of an icon being clicked: it sinks in under the pointer, springs back out, and a soft light
// spreads from the clicked point. Like the hover springs, every part bends from where it is, so
// fast repeat clicks never jump.
namespace shell::dock::motion {

  inline constexpr Spring kPressIn{.omega = 55.0F, .zeta = 1.0F};
  inline constexpr Spring kPressOut{.omega = 24.0F, .zeta = 0.45F};
  inline constexpr Spring kLightIn{.omega = 48.0F, .zeta = 1.0F};
  inline constexpr Spring kLightOut{.omega = 10.0F, .zeta = 1.0F};
  inline constexpr Spring kLightSpread{.omega = 12.0F, .zeta = 1.0F};

  inline constexpr float kPressTravel = 0.12F;      // share of the icon's size it loses when fully pressed
  inline constexpr float kPressDim = 0.22F;         // darkening when fully pressed
  inline constexpr float kPressVisibleDepth = 0.7F; // a quick tap still sinks this far before springing back
  inline constexpr float kLightPeak = 0.85F;        // brightness at which the light starts to fade
  inline constexpr float kClickEpsilon = 0.004F;

  struct ClickMotion {
    float depth = 0.0F; // 0 at rest, 1 fully pressed; dips below 0 as it springs back
    float depthVelocity = 0.0F;
    float light = 0.0F;
    float lightVelocity = 0.0F;
    float spread = 0.0F; // 0 gathered at the clicked point, 1 across the icon
    float spreadVelocity = 0.0F;
    float originX = 0.5F; // clicked point, as a share of the icon's size
    float originY = 0.5F;
    bool buttonDown = false; // pressed on this icon and not yet released
    bool held = false;       // button down with the pointer still over the icon
    bool tapping = false;    // released before the press could be seen
    bool flaring = false;    // light still rising
    bool still = false;      // animations are off: only the darkening shows, without movement

    void press() {
      buttonDown = true;
      held = true;
    }

    // Ends the press without a click: let go elsewhere, or turned into a drag.
    void release() {
      buttonDown = false;
      held = false;
    }

    void click(float x, float y) {
      release();
      tapping = depth < kPressVisibleDepth;
      flaring = true;
      if (light <= 0.0F) {
        originX = std::clamp(x, 0.0F, 1.0F);
        originY = std::clamp(y, 0.0F, 1.0F);
      }
    }

    // Returns true while still moving.
    bool step(float deltaMs, float speed = 1.0F) {
      still = false;
      const auto at = [speed](const Spring& spring) {
        return Spring{.omega = spring.omega * speed, .zeta = spring.zeta};
      };
      const bool pressing = held || tapping;
      (void)motion::step(
          depth, depthVelocity, pressing ? 1.0F : 0.0F, at(pressing ? kPressIn : kPressOut), deltaMs, kClickEpsilon
      );
      if (tapping && depth >= kPressVisibleDepth) {
        tapping = false;
      }
      (void)motion::step(
          light, lightVelocity, flaring ? 1.0F : 0.0F, at(flaring ? kLightIn : kLightOut), deltaMs, kClickEpsilon
      );
      (void)motion::step(spread, spreadVelocity, flaring ? 0.0F : 1.0F, at(kLightSpread), deltaMs, kClickEpsilon);
      if (flaring && light >= kLightPeak) {
        flaring = false;
      }
      if (!flaring && light <= 0.0F && lightVelocity == 0.0F) {
        spread = 0.0F;
        spreadVelocity = 0.0F;
      }
      return flaring || light != 0.0F || depth != (held || tapping ? 1.0F : 0.0F) || depthVelocity != 0.0F;
    }

    // The same states without movement, for when animations are off.
    void settle() {
      *this = ClickMotion{.depth = held ? 1.0F : 0.0F, .buttonDown = buttonDown, .held = held, .still = true};
    }

    [[nodiscard]] bool atRest() const {
      return depth == 0.0F && depthVelocity == 0.0F && light == 0.0F && !flaring && !held && !tapping;
    }
    [[nodiscard]] float scale() const { return still ? 1.0F : 1.0F - kPressTravel * depth; }
    [[nodiscard]] float dim() const { return kPressDim * std::clamp(depth, 0.0F, 1.0F); }
    [[nodiscard]] float brightness() const { return std::clamp(light, 0.0F, 1.0F); }
  };

} // namespace shell::dock::motion
