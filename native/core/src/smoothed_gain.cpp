#include "audiophile/smoothed_gain.h"

#include <algorithm>
#include <cmath>

namespace audiophile {

bool SmoothedGain::Prepare(std::uint32_t sample_rate_hz, std::uint16_t channels,
                           float ramp_milliseconds) noexcept {
  if (sample_rate_hz == 0 || channels == 0 || channels > 32 ||
      !std::isfinite(ramp_milliseconds) || ramp_milliseconds <= 0.0F ||
      ramp_milliseconds > 1000.0F) {
    return false;
  }
  channels_ = channels;
  ramp_frames_ = std::max<std::uint32_t>(
      1, static_cast<std::uint32_t>(std::lround(sample_rate_hz * ramp_milliseconds / 1000.0F)));
  Reset();
  return true;
}

bool SmoothedGain::SetTargetDecibels(float decibels) noexcept {
  if (!std::isfinite(decibels) || decibels < -96.0F || decibels > 24.0F) return false;
  pending_target_.store(std::pow(10.0F, decibels / 20.0F), std::memory_order_release);
  return true;
}

void SmoothedGain::Process(std::span<float> interleaved, std::uint32_t frames) noexcept {
  if (channels_ == 0) return;
  const auto available_frames = static_cast<std::uint32_t>(interleaved.size() / channels_);
  frames = std::min(frames, available_frames);

  const auto requested_target = pending_target_.load(std::memory_order_acquire);
  if (requested_target != active_target_) {
    active_target_ = requested_target;
    frames_remaining_ = ramp_frames_;
    increment_ = (active_target_ - current_gain_) / static_cast<float>(frames_remaining_);
  }

  std::size_t sample = 0;
  for (std::uint32_t frame = 0; frame < frames; ++frame) {
    if (frames_remaining_ > 0) {
      current_gain_ += increment_;
      --frames_remaining_;
      if (frames_remaining_ == 0) current_gain_ = active_target_;
    }
    for (std::uint16_t channel = 0; channel < channels_; ++channel) {
      interleaved[sample++] *= current_gain_;
    }
  }
}

void SmoothedGain::Reset() noexcept {
  current_gain_ = 1.0F;
  active_target_ = pending_target_.load(std::memory_order_acquire);
  increment_ = 0.0F;
  frames_remaining_ = 0;
}

}  // namespace audiophile
