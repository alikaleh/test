#include "audiophile/pcm_converter.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace audiophile {
namespace {

std::uint32_t ReadUnsignedLittleEndian(const std::byte* source,
                                       std::uint16_t bytes) noexcept {
  std::uint32_t value = 0;
  for (std::uint16_t i = 0; i < bytes; ++i) {
    value |= static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(source[i])) << (i * 8U);
  }
  return value;
}

}  // namespace

ConversionResult ConvertInterleavedToFloat(const StreamFormat& format,
                                           std::span<const std::byte> source,
                                           std::span<float> destination,
                                           std::uint32_t frames) noexcept {
  if (!format.IsValid() || format.channels > 32 || format.container_bits % 8 != 0) {
    return {.error = ConversionError::InvalidFormat};
  }
  const auto bytes_per_sample = static_cast<std::uint16_t>(format.container_bits / 8);
  if (bytes_per_sample == 0 || bytes_per_sample > 4) {
    return {.error = ConversionError::UnsupportedEncoding};
  }
  const auto samples = static_cast<std::uint64_t>(frames) * format.channels;
  const auto required_bytes = samples * bytes_per_sample;
  if (samples > destination.size() || required_bytes > source.size()) {
    return {.error = ConversionError::BufferTooSmall};
  }

  std::uint32_t sanitized = 0;
  for (std::uint64_t i = 0; i < samples; ++i) {
    const auto* input = source.data() + i * bytes_per_sample;
    float output = 0.0F;
    if (format.encoding == SampleEncoding::PcmFloat) {
      if (format.container_bits != 32 || format.significant_bits != 32) {
        return {.error = ConversionError::UnsupportedEncoding};
      }
      const auto bits = ReadUnsignedLittleEndian(input, 4);
      output = std::bit_cast<float>(bits);
      if (!std::isfinite(output)) {
        output = 0.0F;
        ++sanitized;
      }
    } else if (format.encoding == SampleEncoding::PcmSignedInteger) {
      if (format.container_bits == 8) {
        // RIFF/WAVE 8-bit PCM is unsigned and centered at 128.
        output = (static_cast<int>(std::to_integer<std::uint8_t>(*input)) - 128) / 128.0F;
      } else {
        const auto raw = ReadUnsignedLittleEndian(input, bytes_per_sample);
        const auto sign_mask = std::uint64_t{1} << (format.container_bits - 1);
        const auto full_scale = static_cast<double>(sign_mask);
        const auto signed_value = (static_cast<std::uint64_t>(raw) & sign_mask) != 0
                                      ? static_cast<std::int64_t>(raw) -
                                            static_cast<std::int64_t>(std::uint64_t{1} << format.container_bits)
                                      : static_cast<std::int64_t>(raw);
        // Extensible valid bits are left-aligned; container full scale therefore
        // handles both packed PCM and 24-valid-in-32 without amplifying padding.
        output = static_cast<float>(static_cast<double>(signed_value) / full_scale);
      }
    } else {
      return {.error = ConversionError::UnsupportedEncoding};
    }
    destination[static_cast<std::size_t>(i)] = output;
  }
  return {.frames_converted = frames, .sanitized_samples = sanitized};
}

}  // namespace audiophile
