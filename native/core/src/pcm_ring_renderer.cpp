#include "audiophile/pcm_ring_renderer.h"

#include <algorithm>
#include <cstring>

namespace audiophile {

RenderResult PcmRingRenderer::Render(std::span<std::byte> output,
                                     std::uint32_t requested_frames) noexcept {
  const auto bytes_per_frame = ring_.BytesPerFrame();
  const auto output_frames = output.size() / bytes_per_frame;
  if (requested_frames > output_frames) return {.disposition = RenderDisposition::InvalidBuffer};

  const auto output_bytes = static_cast<std::size_t>(requested_frames) * bytes_per_frame;
  auto active_output = output.first(output_bytes);
  const auto consumed = ring_.Read(active_output, requested_frames);
  const auto missing = requested_frames - consumed;
  if (missing > 0) {
    const auto consumed_bytes = static_cast<std::size_t>(consumed) * bytes_per_frame;
    std::memset(active_output.data() + consumed_bytes, 0,
                static_cast<std::size_t>(missing) * bytes_per_frame);
    underrun_callbacks_.fetch_add(1, std::memory_order_relaxed);
    silence_frames_.fetch_add(missing, std::memory_order_relaxed);
  }

  callbacks_.fetch_add(1, std::memory_order_relaxed);
  requested_frames_.fetch_add(requested_frames, std::memory_order_relaxed);
  source_frames_.fetch_add(consumed, std::memory_order_relaxed);
  const bool drained = producer_eos_.load(std::memory_order_acquire) && ring_.AvailableToRead() == 0;
  return {
      .disposition = drained ? RenderDisposition::DrainComplete : RenderDisposition::Continue,
      .frames_from_source = consumed,
      .silence_frames = missing,
  };
}

void PcmRingRenderer::Reset() noexcept {
  producer_eos_.store(false, std::memory_order_relaxed);
  callbacks_.store(0, std::memory_order_relaxed);
  requested_frames_.store(0, std::memory_order_relaxed);
  source_frames_.store(0, std::memory_order_relaxed);
  underrun_callbacks_.store(0, std::memory_order_relaxed);
  silence_frames_.store(0, std::memory_order_relaxed);
}

RenderDiagnostics PcmRingRenderer::Diagnostics() const noexcept {
  return {
      .callbacks = callbacks_.load(std::memory_order_relaxed),
      .requested_frames = requested_frames_.load(std::memory_order_relaxed),
      .source_frames = source_frames_.load(std::memory_order_relaxed),
      .underrun_callbacks = underrun_callbacks_.load(std::memory_order_relaxed),
      .silence_frames = silence_frames_.load(std::memory_order_relaxed),
  };
}

}  // namespace audiophile
