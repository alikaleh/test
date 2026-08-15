#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "audiophile/audio_types.h"

namespace audiophile {

enum class ConversionError : std::uint8_t { None, InvalidFormat, BufferTooSmall, UnsupportedEncoding };

struct ConversionResult final {
  ConversionError error{ConversionError::None};
  std::uint32_t frames_converted{};
  std::uint32_t sanitized_samples{};
};

/** Converts interleaved little-endian WAV PCM to Studio float32 [-1, 1). */
[[nodiscard]] ConversionResult ConvertInterleavedToFloat(
    const StreamFormat& format, std::span<const std::byte> source,
    std::span<float> destination, std::uint32_t frames) noexcept;

}  // namespace audiophile
