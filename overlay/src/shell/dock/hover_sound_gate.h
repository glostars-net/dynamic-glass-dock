#pragma once

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace shell::dock {

  // Decides when moving the pointer over the dock is worth a sound: once per icon the pointer moves onto,
  // and only when the pointer did the moving.
  class HoverSoundGate {
  public:
    using Clock = std::chrono::steady_clock;

    // Closer together than this, separate ticks start to read as a buzz.
    static constexpr auto kMinInterval = std::chrono::milliseconds(80);
    // Below this spacing ticks get softer, so a sweep along the dock stays in the background.
    static constexpr auto kFullLevelInterval = std::chrono::milliseconds(260);
    static constexpr float kSweepLevel = 0.45F;
    // A pointer that rests this long after entering did not come in on its own: the dock appeared under it.
    static constexpr auto kEntryWindow = std::chrono::milliseconds(150);

    void enter(double x, double y, Clock::time_point now) {
      m_item.clear();
      m_x = x;
      m_y = y;
      m_enteredAt = now;
      m_adopt = false;
    }

    // `item` identifies the icon under the pointer and is empty between icons. While `muted`, icons go by silently.
    // Returns the level to play the sound at, 0 to 1.
    std::optional<float> move(std::string_view item, double x, double y, bool muted, Clock::time_point now) {
      const bool moved = x != m_x || y != m_y;
      m_x = x;
      m_y = y;
      if (muted) {
        m_adopt = true;
      } else if (m_enteredAt && now - *m_enteredAt > kEntryWindow) {
        m_adopt = true;
      }
      m_enteredAt.reset();
      if (muted || !moved) {
        return std::nullopt;
      }

      const bool adopt = m_adopt;
      m_adopt = false;
      if (item.empty() || item == m_item) {
        return std::nullopt;
      }
      m_item = item;
      if (adopt || (m_playedAt && now - *m_playedAt < kMinInterval)) {
        return std::nullopt;
      }

      float level = 1.0F;
      if (m_playedAt) {
        const float spacing = std::chrono::duration<float>(now - *m_playedAt - kMinInterval)
            / std::chrono::duration<float>(kFullLevelInterval - kMinInterval);
        level = kSweepLevel + (1.0F - kSweepLevel) * std::clamp(spacing, 0.0F, 1.0F);
      }
      m_playedAt = now;
      return level;
    }

  private:
    std::string m_item;
    double m_x = 0.0;
    double m_y = 0.0;
    std::optional<Clock::time_point> m_enteredAt;
    std::optional<Clock::time_point> m_playedAt;
    bool m_adopt = false; // whatever icon is under the pointer next got there by itself
  };

} // namespace shell::dock
