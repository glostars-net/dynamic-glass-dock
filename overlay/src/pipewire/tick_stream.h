#pragma once

#include "pipewire/tick_mixer.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <pipewire/pipewire.h>
#include <vector>

struct spa_source;

// Plays tiny interface sounds that can follow each other quickly. One stream serves all of them and stays open for a
// moment after the last, because opening a stream per sound is slow and leaves them piling up.
class TickStream {
public:
  static constexpr std::uint32_t kSampleRate = 48000;

  // `sounds` are mono at kSampleRate; they are played in turn so repeats don't sound mechanical.
  TickStream(pw_loop* loop, std::vector<std::vector<float>> sounds);
  // The loop's thread must have stopped.
  ~TickStream();

  TickStream(const TickStream&) = delete;
  TickStream& operator=(const TickStream&) = delete;

  // Never blocks: the work happens on the loop's thread.
  void play(float gain);

  static void onProcess(void* userdata);
  static void onStateChanged(void* userdata, pw_stream_state oldState, pw_stream_state state, const char* error);

private:
  struct Pending {
    float gain = 0.0F;
    std::chrono::steady_clock::time_point requestedAt;
  };

  void start(const Pending& sound);
  void open();
  void close();
  void process();

  pw_loop* m_loop = nullptr;
  spa_source* m_closeTimer = nullptr;
  std::vector<std::vector<float>> m_sounds;

  // Loop thread only.
  pw_stream* m_stream = nullptr;
  bool m_failed = false;
  TickMixer m_mixer;
  std::optional<Pending> m_pending;
  std::size_t m_nextSound = 0;
};
