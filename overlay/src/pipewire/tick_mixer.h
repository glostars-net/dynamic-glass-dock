#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

// Mixes very short mono sounds into a stereo stream. They may overlap a little; one too many is dropped.
class TickMixer {
public:
  void start(std::span<const float> sound, float gain) {
    const auto voice = std::ranges::find_if(m_voices, [](const Voice& candidate) { return candidate.rest.empty(); });
    if (voice != m_voices.end()) {
      *voice = Voice{.rest = sound, .gain = gain};
    }
  }

  // Overwrites `out`, which holds interleaved left and right samples.
  void render(std::span<float> out) {
    std::ranges::fill(out, 0.0F);
    const std::size_t frames = out.size() / 2;
    for (auto& voice : m_voices) {
      const std::size_t count = std::min(frames, voice.rest.size());
      for (std::size_t i = 0; i < count; ++i) {
        const float sample = voice.rest[i] * voice.gain;
        out[2 * i] += sample;
        out[2 * i + 1] += sample;
      }
      voice.rest = voice.rest.subspan(count);
    }
  }

private:
  struct Voice {
    std::span<const float> rest;
    float gain = 0.0F;
  };
  std::array<Voice, 3> m_voices;
};
