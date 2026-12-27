#include "shell/dock/dock_motion.h"

#include <cmath>
#include <print>

using namespace shell::dock::motion;

namespace {
  int failures = 0;
  void check(bool ok, const char* what) {
    if (!ok) {
      ++failures;
      std::println(stderr, "FAIL: {}", what);
    }
  }

  struct Run {
    float firstFrameShare = 0.0F;
    float maxFrameShare = 0.0F;
    float overshoot = 0.0F;
    float settleMs = 0.0F;
  };

  Run run(const Spring& spring, float distance, float frameMs, float epsilon) {
    float value = 0.0F;
    float velocity = 0.0F;
    Run out;
    for (int frame = 0; frame < 5000; ++frame) {
      const float before = value;
      const bool moving = step(value, velocity, distance, spring, frameMs, epsilon);
      const float share = std::abs(value - before) / distance;
      if (frame == 0) {
        out.firstFrameShare = share;
      }
      out.maxFrameShare = std::max(out.maxFrameShare, share);
      out.overshoot = std::max(out.overshoot, (value - distance) / distance);
      out.settleMs += frameMs;
      if (!moving) {
        check(value == distance && velocity == 0.0F, "settles exactly on the target");
        return out;
      }
    }
    check(false, "settles at all");
    return out;
  }
} // namespace

int main() {
  for (const float frameMs : {1000.0F / 280.0F, 1000.0F / 165.0F, 1000.0F / 60.0F}) {
    const Run out = run(kHoverOut, 0.28F, frameMs, kScaleEpsilon);
    std::println("hover out  {:5.1f} ms/frame: first {:.2f}% peak {:.2f}% settle {:.0f} ms", frameMs,
                 out.firstFrameShare * 100, out.maxFrameShare * 100, out.settleMs);
    check(out.firstFrameShare < out.maxFrameShare, "hover out eases in");
    check(out.overshoot <= 0.001F, "hover out does not dip below rest");
    check(out.settleMs < 700.0F, "hover out ends promptly");

    const Run glide = run(kDragGlide, 72.0F, frameMs, kOffsetEpsilon);
    std::println("drag glide {:5.1f} ms/frame: first {:.2f}% peak {:.2f}% over {:.1f}% settle {:.0f} ms", frameMs,
                 glide.firstFrameShare * 100, glide.maxFrameShare * 100, glide.overshoot * 100, glide.settleMs);
    check(glide.overshoot > 0.005F && glide.overshoot < 0.06F, "glide drifts slightly past its slot");
    check(glide.settleMs < 900.0F, "glide ends promptly");
    run(kHoverIn, 0.28F, frameMs, kScaleEpsilon);
    run(kDragFollow, 300.0F, frameMs, kOffsetEpsilon);
  }

  // A target change mid-flight must not jump the value or its speed.
  float value = 0.0F;
  float velocity = 0.0F;
  for (int i = 0; i < 20; ++i) {
    step(value, velocity, 72.0F, kDragGlide, 3.6F, kOffsetEpsilon);
  }
  const float speed = velocity;
  const float at = value;
  step(value, velocity, 0.0F, kDragGlide, 3.6F, kOffsetEpsilon);
  check(std::abs(value - at) < 4.0F && velocity > speed * 0.6F, "reversal keeps momentum");

  // Zero time re-applies state without moving it; a stall is capped.
  const float held = value;
  check(step(value, velocity, 0.0F, kDragGlide, 0.0F, kOffsetEpsilon) && value == held, "zero step does not move");
  float stalled = 0.0F;
  float stalledVelocity = 0.0F;
  step(stalled, stalledVelocity, 1.0F, kHoverOut, 5000.0F, kScaleEpsilon);
  check(stalled < 0.2F, "a stalled frame does not finish the motion in one step");
  return failures == 0 ? 0 : 1;
}
