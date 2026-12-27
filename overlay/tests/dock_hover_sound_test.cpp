#include "pipewire/tick_mixer.h"
#include "shell/dock/hover_sound_gate.h"
#include "tests/test_check.h"

#include <array>
#include <chrono>
#include <vector>

using shell::dock::HoverSoundGate;
using std::chrono::milliseconds;

namespace {

  const HoverSoundGate::Clock::time_point kStart{std::chrono::hours(1)};

  void testGate() {
    // Coming in from outside: the first icon sounds, further motion over it doesn't.
    HoverSoundGate gate;
    gate.enter(0.0, 0.0, kStart);
    TEST_CHECK(gate.move("a", 1.0, 0.0, false, kStart + milliseconds(8)) == 1.0F);
    TEST_CHECK(!gate.move("a", 2.0, 0.0, false, kStart + milliseconds(500)));
    // Through the gap and back to the same icon is not a new icon.
    TEST_CHECK(!gate.move("", 3.0, 0.0, false, kStart + milliseconds(600)));
    TEST_CHECK(!gate.move("a", 2.0, 0.0, false, kStart + milliseconds(700)));
    TEST_CHECK(gate.move("b", 9.0, 0.0, false, kStart + milliseconds(1200)) == 1.0F);
    // An icon that changes under a pointer that stays put is not a move.
    TEST_CHECK(!gate.move("c", 9.0, 0.0, false, kStart + milliseconds(2000)));

    // A new visit may sound the same icon again.
    gate.enter(0.0, 0.0, kStart + milliseconds(5000));
    TEST_CHECK(gate.move("b", 1.0, 0.0, false, kStart + milliseconds(5008)).has_value());

    // The dock appeared under a resting pointer: the icon already there stays silent, the next one sounds.
    gate.enter(0.0, 0.0, kStart + milliseconds(9000));
    TEST_CHECK(!gate.move("a", 1.0, 0.0, false, kStart + milliseconds(9900)));
    TEST_CHECK(gate.move("b", 9.0, 0.0, false, kStart + milliseconds(10900)).has_value());

    // Same after dragging, or while a hidden dock slides in.
    TEST_CHECK(!gate.move("c", 20.0, 0.0, true, kStart + milliseconds(12000)));
    TEST_CHECK(!gate.move("d", 30.0, 0.0, false, kStart + milliseconds(13000)));
    TEST_CHECK(gate.move("e", 40.0, 0.0, false, kStart + milliseconds(14000)).has_value());
  }

  void testSweep() {
    // A new icon every 12 ms for a second: spaced out and softer than a deliberate move.
    HoverSoundGate gate;
    gate.enter(0.0, 0.0, kStart);
    constexpr std::array kIcons = {"a", "b", "c", "d", "e"};
    int played = 0;
    HoverSoundGate::Clock::time_point last{};
    for (int i = 1; i <= 83; ++i) {
      const auto now = kStart + milliseconds(12 * i);
      if (const auto level = gate.move(kIcons[static_cast<std::size_t>(i) % kIcons.size()], i, 0.0, false, now)) {
        TEST_CHECK(played == 0 || now - last >= HoverSoundGate::kMinInterval);
        TEST_CHECK(played == 0 || *level < 0.6F);
        last = now;
        ++played;
      }
    }
    TEST_CHECK(played >= 8 && played <= 13);
  }

  void testMixer() {
    const std::vector<float> sound(100, 0.5F);
    TickMixer mixer;
    std::array<float, 128> block{};
    block.fill(9.0F);
    mixer.render(block);
    TEST_CHECK(block.front() == 0.0F && block.back() == 0.0F); // silence replaces whatever was in the buffer

    mixer.start(sound, 0.5F);
    mixer.render(block);
    TEST_CHECK(block[0] == 0.25F && block[1] == 0.25F && block[127] == 0.25F);
    mixer.start(sound, 0.25F); // overlaps the rest of the first
    mixer.render(block);
    TEST_CHECK(block[0] == 0.375F && block[2 * 35] == 0.375F && block[2 * 36] == 0.125F);
    mixer.render(block);
    TEST_CHECK(block[2 * 35] == 0.125F && block[2 * 36] == 0.0F);

    // Voices are limited, so a burst can't add up to something loud.
    for (int i = 0; i < 20; ++i) {
      mixer.start(sound, 0.2F);
    }
    mixer.render(block);
    TEST_CHECK(block[0] < 0.31F);
  }

} // namespace

int main() {
  testGate();
  testSweep();
  testMixer();
}
