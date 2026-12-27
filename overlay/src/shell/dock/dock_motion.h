#pragma once

#include <algorithm>
#include <cmath>

// Spring motion for dock icons. Value and velocity persist between frames, so a target that
// changes mid-flight bends the path instead of restarting it.
namespace shell::dock::motion {

  struct Spring {
    float omega = 20.0F; // stiffness, rad/s: higher settles sooner
    float zeta = 1.0F;   // damping: 1 never overshoots, below 1 glides past and returns
  };

  inline constexpr Spring kHoverIn{.omega = 30.0F, .zeta = 1.0F};
  inline constexpr Spring kHoverOut{.omega = 15.0F, .zeta = 1.0F};
  inline constexpr Spring kDragFollow{.omega = 42.0F, .zeta = 0.85F}; // held icon trails the pointer
  inline constexpr Spring kDragGlide{.omega = 17.0F, .zeta = 0.74F};  // neighbours and dropped icon

  inline constexpr float kFirstFrameMs = 4.0F; // step used when motion starts from rest
  inline constexpr float kMaxFrameMs = 34.0F;  // a stalled frame slows motion rather than jumping
  inline constexpr float kScaleEpsilon = 0.0008F;
  inline constexpr float kOffsetEpsilon = 0.08F;

  // Advances one spring. Returns true while still moving; snaps exactly onto the target at rest.
  inline bool
  step(float& value, float& velocity, float target, const Spring& spring, float deltaMs, float epsilon) {
    constexpr float kMaxSubstep = 0.002F;
    float remaining = std::clamp(deltaMs, 0.0F, kMaxFrameMs) / 1000.0F;
    while (remaining > 0.0F) {
      const float dt = std::min(remaining, kMaxSubstep);
      const float accel =
          spring.omega * spring.omega * (target - value) - 2.0F * spring.zeta * spring.omega * velocity;
      velocity += accel * dt;
      value += velocity * dt;
      remaining -= dt;
    }
    if (std::abs(target - value) <= epsilon && std::abs(velocity) <= epsilon * spring.omega) {
      value = target;
      velocity = 0.0F;
      return false;
    }
    return true;
  }

} // namespace shell::dock::motion
