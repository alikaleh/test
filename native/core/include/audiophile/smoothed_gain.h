#pragma once

#include <atomic>
#include <cstdint>
#include <span>

namespace audiophile {

static_assert(std::atomic<float>::is_always_lock_free,
              "Supported audio ABIs require lock-free float parameter atomics");

/** Real-time-safe interleaved gain node with a linear amplitude ramp. */
class SmoothedGain final {
 public:
  [[nodiscard]] bool Prepare(std::uint32_t sample_rate_hz, std::uint16_t channels,
                             float ramp_milliseconds = 10.0F) noexcept;
  [[nodiscard]] bool SetTargetDecibels(float decibels) noexcept;
  void Process(std::span<float> interleaved, std::uint32_t frames) noexcept;
  void Reset() noexcept;

  [[nodiscard]] float CurrentGainForTest() const noexcept { return current_gain_; }

 private:
  std::uint32_t ramp_frames_{0};
  std::uint16_t channels_{0};
  float current_gain_{1.0F};
  float active_target_{1.0F};
  float increment_{0.0F};
  std::uint32_t frames_remaining_{0};
  std::atomic<float> pending_target_{1.0F};
};

}  // namespace audiophile
