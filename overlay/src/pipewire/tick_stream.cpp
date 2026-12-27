#include "pipewire/tick_stream.h"

#include "core/log.h"
#include "pipewire/pipewire_context.h"

#include <algorithm>
#include <spa/param/audio/raw-utils.h>
#include <spa/param/param.h>
#include <spa/pod/builder.h>
#include <spa/utils/result.h>
#include <span>
#include <utility>

namespace {

  constexpr Logger kLog("sound");
  constexpr std::uint32_t kChannels = 2;
  constexpr auto kLinger = std::chrono::seconds(3);
  // A sleeping output can take a while to start. A sound this late no longer belongs to what caused it.
  constexpr auto kStaleAfter = std::chrono::milliseconds(150);

  const pw_stream_events kStreamEvents = [] {
    pw_stream_events events{};
    events.version = PW_VERSION_STREAM_EVENTS;
    events.state_changed = TickStream::onStateChanged;
    events.process = TickStream::onProcess;
    return events;
  }();

} // namespace

TickStream::TickStream(pw_loop* loop, std::vector<std::vector<float>> sounds)
    : m_loop(loop), m_sounds(std::move(sounds)) {
  m_closeTimer = pw_loop_add_timer(
      m_loop, [](void* userdata, std::uint64_t /*expirations*/) { static_cast<TickStream*>(userdata)->close(); }, this
  );
}

TickStream::~TickStream() {
  close();
  if (m_closeTimer != nullptr) {
    pw_loop_destroy_source(m_loop, m_closeTimer);
  }
}

void TickStream::play(float gain) {
  if (m_closeTimer == nullptr || m_sounds.empty() || gain <= 0.0F) {
    return;
  }
  const Pending sound{.gain = gain, .requestedAt = std::chrono::steady_clock::now()};
  pw_loop_invoke(
      m_loop,
      [](spa_loop*, bool, std::uint32_t, const void* data, std::size_t, void* userdata) {
        static_cast<TickStream*>(userdata)->start(*static_cast<const Pending*>(data));
        return 0;
      },
      0, &sound, sizeof(sound), false, this
  );
}

void TickStream::start(const Pending& sound) {
  if (m_failed) {
    return; // no output, most likely: try again once the timer has cleared this attempt away
  }
  if (m_stream == nullptr) {
    open();
  }
  m_pending = sound;
  timespec linger{.tv_sec = kLinger.count(), .tv_nsec = 0};
  pw_loop_update_timer(m_loop, m_closeTimer, &linger, nullptr, false);
}

void TickStream::open() {
  pw_properties* props = pw_properties_new(
      PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Playback", PW_KEY_MEDIA_ROLE, "Notification", PW_KEY_APP_NAME,
      "Noctalia", noctalia::pipewire::kContextRtModuleKey, noctalia::pipewire::kContextRtModuleDisabled, nullptr
  );
  m_stream = pw_stream_new_simple(m_loop, "noctalia-tick", props, &kStreamEvents, this);
  if (m_stream == nullptr) {
    kLog.warn("failed to create the stream for interface ticks");
    m_failed = true;
    return;
  }

  std::uint8_t formatBuffer[1024];
  spa_pod_builder builder{};
  spa_pod_builder_init(&builder, formatBuffer, sizeof(formatBuffer));
  spa_audio_info_raw audioInfo{};
  audioInfo.format = SPA_AUDIO_FORMAT_F32;
  audioInfo.rate = kSampleRate;
  audioInfo.channels = kChannels;
  audioInfo.position[0] = SPA_AUDIO_CHANNEL_FL;
  audioInfo.position[1] = SPA_AUDIO_CHANNEL_FR;
  const spa_pod* params[1];
  params[0] = reinterpret_cast<spa_pod*>(spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &audioInfo));

  const int rc = pw_stream_connect(
      m_stream, PW_DIRECTION_OUTPUT, PW_ID_ANY,
      static_cast<pw_stream_flags>(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS), params, 1
  );
  if (rc < 0) {
    kLog.warn("failed to connect the stream for interface ticks: {}", spa_strerror(rc));
    m_failed = true;
  }
}

void TickStream::close() {
  m_failed = false;
  m_pending.reset();
  m_mixer = {};
  if (auto* stream = std::exchange(m_stream, nullptr); stream != nullptr) {
    pw_stream_destroy(stream);
  }
}

void TickStream::onStateChanged(
    void* userdata, pw_stream_state /*oldState*/, pw_stream_state state, const char* error
) {
  auto* self = static_cast<TickStream*>(userdata);
  if (self->m_stream == nullptr || self->m_failed) {
    return; // closing, or already reported
  }
  if (state == PW_STREAM_STATE_ERROR) {
    kLog.warn("interface tick stream error: {}", error != nullptr ? error : "unknown");
  }
  if (state == PW_STREAM_STATE_ERROR || state == PW_STREAM_STATE_UNCONNECTED) {
    // A stream can't be destroyed from its own callback; the timer does it.
    self->m_failed = true;
  }
}

void TickStream::onProcess(void* userdata) { static_cast<TickStream*>(userdata)->process(); }

void TickStream::process() {
  if (m_stream == nullptr) {
    return;
  }
  pw_buffer* pwBuffer = pw_stream_dequeue_buffer(m_stream);
  if (pwBuffer == nullptr) {
    return;
  }

  constexpr std::size_t kStride = kChannels * sizeof(float);
  spa_data& data = pwBuffer->buffer->datas[0];
  std::size_t frames = data.data != nullptr ? data.maxsize / kStride : 0;
  // Filling more than asked would queue silence ahead of the next tick and delay it.
  if (pwBuffer->requested != 0) {
    frames = std::min<std::size_t>(frames, pwBuffer->requested);
  }

  if (frames != 0) {
    if (const auto sound = std::exchange(m_pending, std::nullopt);
        sound && std::chrono::steady_clock::now() - sound->requestedAt < kStaleAfter) {
      m_mixer.start(m_sounds[m_nextSound], sound->gain);
      m_nextSound = (m_nextSound + 1) % m_sounds.size();
    }
    m_mixer.render(std::span(static_cast<float*>(data.data), frames * kChannels));
  }
  data.chunk->offset = 0;
  data.chunk->size = static_cast<std::uint32_t>(frames * kStride);
  data.chunk->stride = static_cast<std::int32_t>(kStride);
  pw_stream_queue_buffer(m_stream, pwBuffer);
}
