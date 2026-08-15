#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>

#include "audiophile/pcm_ring_buffer.h"

namespace audiophile {

enum class RenderDisposition : std::uint8_t { Continue, DrainComplete, InvalidBuffer };

struct RenderResult final {
  RenderDisposition disposition{RenderDisposition::InvalidBuffer};
  std::uint32_t frames_from_source{};
  std::uint32_t silence_frames{};
};

struct RenderDiagnostics final {
  std::uint64_t callbacks{};
  std::uint64_t requested_frames{};
  std::uint64_t source_frames{};
  std::uint64_t underrun_callbacks{};
  std::uint64_t silence_frames{};
};

/** Allocation-free Direct-mode callback stage. Missing source frames become silence. */
class PcmRingRenderer final {
 public:
  explicit PcmRingRenderer(PcmRingBuffer& ring) noexcept : ring_(ring) {}

  [[nodiscard]] RenderResult Render(std::span<std::byte> output,
                                    std::uint32_t requested_frames) noexcept;
  void MarkProducerEndOfStream() noexcept { producer_eos_.store(true, std::memory_order_release); }
  void Reset() noexcept;
  [[nodiscard]] RenderDiagnostics Diagnostics() const noexcept;

 private:
  PcmRingBuffer& ring_;
  std::atomic<bool> producer_eos_{false};
  std::atomic<std::uint64_t> callbacks_{0};
  std::atomic<std::uint64_t> requested_frames_{0};
  std::atomic<std::uint64_t> source_frames_{0};
  std::atomic<std::uint64_t> underrun_callbacks_{0};
  std::atomic<std::uint64_t> silence_frames_{0};
};

static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
              "Supported audio ABIs require lock-free 64-bit telemetry atomics");

}  // namespace audiophile
