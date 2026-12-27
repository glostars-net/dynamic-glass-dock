#include "shell/dock/click_motion.h"
#include "tests/test_check.h"

#include <algorithm>
#include <cmath>

using shell::dock::motion::ClickMotion;

namespace {

  constexpr float kFrameMs = 1000.0F / 144.0F;

  struct Trace {
    float minScale = 1.0F;
    float maxScale = 1.0F;
    float maxLight = 0.0F;
    float maxScaleStep = 0.0F;
    float maxLightStep = 0.0F;
    float ms = 0.0F;
    bool settled = false;
  };

  Trace run(ClickMotion& click, float forMs, float frameMs = kFrameMs, float speed = 1.0F) {
    Trace out;
    while (out.ms < forMs) {
      const float scale = click.scale();
      const float light = click.brightness();
      const bool moving = click.step(frameMs, speed);
      out.ms += frameMs;
      out.minScale = std::min(out.minScale, click.scale());
      out.maxScale = std::max(out.maxScale, click.scale());
      out.maxLight = std::max(out.maxLight, click.brightness());
      out.maxScaleStep = std::max(out.maxScaleStep, std::abs(click.scale() - scale));
      out.maxLightStep = std::max(out.maxLightStep, std::abs(click.brightness() - light));
      if (!moving) {
        out.settled = true;
        break;
      }
    }
    return out;
  }

} // namespace

int main() {
  // At rest nothing asks for frames and the icon keeps its exact size.
  {
    ClickMotion click;
    TEST_CHECK(click.atRest());
    TEST_CHECK(!click.step(kFrameMs));
    TEST_CHECK(click.scale() == 1.0F && click.dim() == 0.0F && click.brightness() == 0.0F);
  }

  // Holding the button settles fully pressed, without light, and stops asking for frames.
  {
    ClickMotion click;
    click.press();
    TEST_CHECK(!click.atRest());
    const Trace down = run(click, 1000.0F);
    TEST_CHECK(down.settled && down.ms < 250.0F);
    TEST_CHECK(click.depth == 1.0F && click.dim() > 0.0F && down.maxLight == 0.0F);
    TEST_CHECK(!click.atRest()); // still pressed

    // Letting go elsewhere, or dragging, springs back without lighting up.
    click.release();
    const Trace up = run(click, 2000.0F);
    TEST_CHECK(up.settled && up.maxLight == 0.0F);
    TEST_CHECK(up.maxScale > 1.005F && up.maxScale < 1.04F); // a slight bounce
    TEST_CHECK(click.atRest() && click.scale() == 1.0F);
  }

  // A normal click lights up, then everything returns exactly to rest.
  {
    ClickMotion click;
    click.press();
    (void)run(click, 90.0F);
    TEST_CHECK(click.scale() < 0.92F);
    click.click(0.2F, 1.7F);
    TEST_CHECK(click.originX == 0.2F && click.originY == 1.0F);
    const Trace up = run(click, 3000.0F);
    TEST_CHECK(up.settled && up.ms < 1200.0F);
    TEST_CHECK(up.maxLight > 0.8F);
    TEST_CHECK(click.atRest() && click.scale() == 1.0F && click.spread == 0.0F);
  }

  // A tap shorter than one frame is still visible.
  {
    ClickMotion click;
    click.press();
    click.click(0.5F, 0.5F);
    const Trace tap = run(click, 3000.0F);
    TEST_CHECK(tap.settled && tap.minScale < 0.92F && tap.maxLight > 0.8F);
    TEST_CHECK(click.atRest());
  }

  // Fast repeat clicks bend the motion: no frame moves further than one click's own fastest frame, give or take.
  {
    ClickMotion single;
    single.press();
    Trace one = run(single, 60.0F);
    single.click(0.5F, 0.5F);
    const Trace rest = run(single, 3000.0F);
    one.maxScaleStep = std::max(one.maxScaleStep, rest.maxScaleStep);
    one.maxLightStep = std::max(one.maxLightStep, rest.maxLightStep);

    ClickMotion click;
    for (int i = 0; i < 12; ++i) {
      click.press();
      const float originX = click.originX;
      const bool lit = click.light > 0.0F;
      const Trace down = run(click, 40.0F);
      click.click(0.1F * static_cast<float>(i % 10), 0.5F);
      TEST_CHECK(!lit || click.light <= 0.0F || click.originX == originX); // a visible light never jumps elsewhere
      const Trace up = run(click, 55.0F);
      TEST_CHECK(std::max(down.maxScaleStep, up.maxScaleStep) < one.maxScaleStep * 1.6F);
      TEST_CHECK(std::max(down.maxLightStep, up.maxLightStep) < one.maxLightStep * 1.3F);
      TEST_CHECK(std::min(down.minScale, up.minScale) > 0.8F && std::max(down.maxScale, up.maxScale) < 1.06F);
    }
    TEST_CHECK(run(click, 3000.0F).settled);
    TEST_CHECK(click.atRest());
  }

  // Every animation speed and frame rate stays stable; faster settles sooner.
  {
    float slowest = 0.0F;
    for (const float speed : {0.1F, 0.5F, 1.0F, 2.0F, 4.0F}) {
      for (const float frameMs : {1000.0F / 240.0F, 1000.0F / 60.0F, 1000.0F / 30.0F}) {
        ClickMotion click;
        click.press();
        click.click(0.5F, 0.5F);
        const Trace tap = run(click, 20000.0F, frameMs, speed);
        TEST_CHECK(tap.settled && tap.minScale > 0.8F && tap.maxScale < 1.06F);
        slowest = std::max(slowest, tap.ms);
        if (speed >= 4.0F) {
          TEST_CHECK(tap.ms < slowest * 0.1F);
        }
      }
    }
  }

  // With animations off the icon only darkens while held.
  {
    ClickMotion click;
    click.press();
    click.settle();
    TEST_CHECK(click.scale() == 1.0F && click.dim() > 0.0F && click.brightness() == 0.0F);
    click.click(0.5F, 0.5F);
    click.settle();
    TEST_CHECK(click.scale() == 1.0F && click.dim() == 0.0F && click.brightness() == 0.0F);
    TEST_CHECK(click.atRest());
  }
}
