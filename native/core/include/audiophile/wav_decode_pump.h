#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "audiophile/pcm_ring_buffer.h"
#include "audiophile/wav_decoder.h"

namespace audiophile {

enum class PumpStatus : std::uint8_t { Progress, RingFull, EndOfStream, Error };

struct PumpResult final {
  PumpStatus status{PumpStatus::Error};
  std::uint32_t frames_produced{};
  WavError error{WavError::None};
};

/** Bounded decode-worker stage connecting WavDecoder to the real-time ring. */
class WavDecodePump final {
 public:
  [[nodiscard]] WavOpenResult Prepare(ISeekableByteSource& source, PcmRingBuffer& ring,
                                      std::uint32_t scratch_frames);
  [[nodiscard]] PumpResult PumpOnce() noexcept;
  /** Valid only while producer and consumer are stopped. */
  [[nodiscard]] bool SeekToFrame(std::uint64_t frame) noexcept;
  void Close() noexcept;

  [[nodiscard]] bool Prepared() const noexcept { return ring_ != nullptr; }
  [[nodiscard]] const WavStreamInfo& Info() const noexcept { return decoder_.Info(); }

 private:
  WavDecoder decoder_{};
  PcmRingBuffer* ring_{nullptr};
  std::vector<std::byte> scratch_{};
  std::uint32_t scratch_frames_{0};
  bool end_of_stream_{false};
};

}  // namespace audiophile
