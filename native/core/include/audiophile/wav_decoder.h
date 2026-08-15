#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "audiophile/audio_types.h"
#include "audiophile/byte_source.h"

namespace audiophile {

enum class WavError : std::uint8_t {
  None,
  Io,
  NotRiffWave,
  Truncated,
  MissingFormat,
  MissingData,
  UnsupportedEncoding,
  InvalidFormat,
};

struct WavStreamInfo final {
  StreamFormat format{};
  std::uint16_t block_align{};
  std::uint64_t data_offset{};
  std::uint64_t data_bytes{};
  std::uint64_t frame_count{};
};

struct WavOpenResult final {
  WavError error{WavError::None};
  WavStreamInfo info{};

  [[nodiscard]] explicit operator bool() const noexcept { return error == WavError::None; }
};

struct WavReadResult final {
  WavError error{WavError::None};
  std::uint32_t frames_read{};
  bool end_of_stream{false};
};

/**
 * PCM/IEEE-float RIFF/WAVE decoder that preserves source sample bytes.
 * Parsing and reads run on a decode worker. Callers supply output storage.
 */
class WavDecoder final {
 public:
  [[nodiscard]] WavOpenResult Open(ISeekableByteSource& source) noexcept;
  [[nodiscard]] WavReadResult ReadFrames(std::span<std::byte> destination,
                                         std::uint32_t requested_frames) noexcept;
  [[nodiscard]] bool SeekToFrame(std::uint64_t frame) noexcept;
  void Close() noexcept;

  [[nodiscard]] const WavStreamInfo& Info() const noexcept { return info_; }
  [[nodiscard]] std::uint64_t PositionFrames() const noexcept { return position_frames_; }
  [[nodiscard]] bool IsOpen() const noexcept { return source_ != nullptr; }

 private:
  ISeekableByteSource* source_{nullptr};
  WavStreamInfo info_{};
  std::uint64_t position_frames_{0};
};

[[nodiscard]] const char* ToString(WavError error) noexcept;

}  // namespace audiophile
