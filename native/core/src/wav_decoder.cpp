#include "audiophile/wav_decoder.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>

namespace audiophile {
namespace {

constexpr std::uint16_t kPcm = 0x0001;
constexpr std::uint16_t kIeeeFloat = 0x0003;
constexpr std::uint16_t kExtensible = 0xFFFE;
constexpr std::uint64_t kMaxFmtChunkBytes = 64;

std::uint16_t U16(const std::byte* p) noexcept {
  return static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(p[0])) |
         static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(p[1]) << 8U);
}

std::uint32_t U32(const std::byte* p) noexcept {
  return static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(p[0])) |
         (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(p[1])) << 8U) |
         (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(p[2])) << 16U) |
         (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(p[3])) << 24U);
}

bool FourCc(const std::byte* p, const char* expected) noexcept {
  return std::memcmp(p, expected, 4) == 0;
}

bool ReadExact(ISeekableByteSource& source, std::uint64_t offset,
               std::span<std::byte> bytes) noexcept {
  return offset <= source.Size() && bytes.size() <= source.Size() - offset &&
         source.ReadAt(offset, bytes);
}

WavOpenResult Fail(WavError error) noexcept { return {.error = error}; }

}  // namespace

WavOpenResult WavDecoder::Open(ISeekableByteSource& source) noexcept {
  Close();
  std::array<std::byte, 12> riff{};
  if (!ReadExact(source, 0, riff)) return Fail(WavError::Truncated);
  if (!FourCc(riff.data(), "RIFF") || !FourCc(riff.data() + 8, "WAVE")) {
    return Fail(WavError::NotRiffWave);
  }

  const std::uint64_t declared_end = static_cast<std::uint64_t>(U32(riff.data() + 4)) + 8;
  const std::uint64_t scan_end = std::min(source.Size(), declared_end);
  if (declared_end > source.Size() || scan_end < 12) return Fail(WavError::Truncated);

  bool found_format = false;
  bool found_data = false;
  std::uint16_t encoding_tag = 0;
  std::uint16_t channels = 0;
  std::uint32_t sample_rate = 0;
  std::uint16_t block_align = 0;
  std::uint16_t container_bits = 0;
  std::uint16_t valid_bits = 0;
  std::uint64_t data_offset = 0;
  std::uint64_t data_bytes = 0;

  std::uint64_t cursor = 12;
  std::array<std::byte, 8> chunk_header{};
  std::array<std::byte, kMaxFmtChunkBytes> fmt{};
  while (cursor + chunk_header.size() <= scan_end) {
    if (!ReadExact(source, cursor, chunk_header)) return Fail(WavError::Io);
    const std::uint64_t chunk_size = U32(chunk_header.data() + 4);
    const std::uint64_t payload = cursor + 8;
    if (payload > scan_end || chunk_size > scan_end - payload) return Fail(WavError::Truncated);

    if (FourCc(chunk_header.data(), "fmt ") && !found_format) {
      if (chunk_size < 16 || chunk_size > fmt.size()) return Fail(WavError::InvalidFormat);
      auto bytes = std::span<std::byte>(fmt).first(static_cast<std::size_t>(chunk_size));
      if (!ReadExact(source, payload, bytes)) return Fail(WavError::Io);
      encoding_tag = U16(fmt.data());
      channels = U16(fmt.data() + 2);
      sample_rate = U32(fmt.data() + 4);
      block_align = U16(fmt.data() + 12);
      container_bits = U16(fmt.data() + 14);
      valid_bits = container_bits;

      if (encoding_tag == kExtensible) {
        if (chunk_size < 40 || U16(fmt.data() + 16) < 22) return Fail(WavError::InvalidFormat);
        valid_bits = U16(fmt.data() + 18);
        // First two GUID bytes identify PCM (1) or IEEE float (3); remaining canonical
        // GUID bytes are checked to avoid accepting an unrelated vendor subtype.
        // GUID layout at offset 24: subtype tag in Data1, followed by the
        // canonical 0000-0010-8000-00AA00389B71 suffix.
        const bool canonical = U16(fmt.data() + 26) == 0 && U16(fmt.data() + 28) == 0 &&
                               U16(fmt.data() + 30) == 0x0010 &&
                               std::to_integer<std::uint8_t>(fmt[32]) == 0x80 &&
                               std::to_integer<std::uint8_t>(fmt[33]) == 0x00 &&
                               std::to_integer<std::uint8_t>(fmt[34]) == 0x00 &&
                               std::to_integer<std::uint8_t>(fmt[35]) == 0xAA &&
                               std::to_integer<std::uint8_t>(fmt[36]) == 0x00 &&
                               std::to_integer<std::uint8_t>(fmt[37]) == 0x38 &&
                               std::to_integer<std::uint8_t>(fmt[38]) == 0x9B &&
                               std::to_integer<std::uint8_t>(fmt[39]) == 0x71;
        if (!canonical) return Fail(WavError::UnsupportedEncoding);
        encoding_tag = U16(fmt.data() + 24);
      }
      found_format = true;
    } else if (FourCc(chunk_header.data(), "data") && !found_data) {
      data_offset = payload;
      data_bytes = chunk_size;
      found_data = true;
    }

    const auto padded = chunk_size + (chunk_size & 1U);
    if (padded > std::numeric_limits<std::uint64_t>::max() - payload) return Fail(WavError::InvalidFormat);
    cursor = payload + padded;
  }

  if (!found_format) return Fail(WavError::MissingFormat);
  if (!found_data) return Fail(WavError::MissingData);
  if (encoding_tag != kPcm && encoding_tag != kIeeeFloat) return Fail(WavError::UnsupportedEncoding);
  if (channels == 0 || channels > 32 || sample_rate == 0 || container_bits == 0 ||
      container_bits % 8 != 0 || valid_bits == 0 || valid_bits > container_bits) {
    return Fail(WavError::InvalidFormat);
  }
  const auto expected_align = static_cast<std::uint32_t>(channels) * (container_bits / 8);
  if (block_align != expected_align || data_bytes % block_align != 0) return Fail(WavError::InvalidFormat);
  if (encoding_tag == kIeeeFloat && (container_bits != 32 || valid_bits != 32)) {
    return Fail(WavError::UnsupportedEncoding);
  }

  info_ = WavStreamInfo{
      .format = StreamFormat{sample_rate, channels, valid_bits, container_bits,
                             encoding_tag == kPcm ? SampleEncoding::PcmSignedInteger
                                                  : SampleEncoding::PcmFloat},
      .block_align = block_align,
      .data_offset = data_offset,
      .data_bytes = data_bytes,
      .frame_count = data_bytes / block_align,
  };
  source_ = &source;
  position_frames_ = 0;
  return {.error = WavError::None, .info = info_};
}

WavReadResult WavDecoder::ReadFrames(std::span<std::byte> destination,
                                     std::uint32_t requested_frames) noexcept {
  if (source_ == nullptr) return {.error = WavError::Io};
  const auto destination_frames = destination.size() / info_.block_align;
  const auto remaining = info_.frame_count - position_frames_;
  const auto frames = static_cast<std::uint32_t>(
      std::min<std::uint64_t>({requested_frames, destination_frames, remaining}));
  if (frames == 0) return {.end_of_stream = remaining == 0};

  const auto bytes = static_cast<std::size_t>(frames) * info_.block_align;
  const auto offset = info_.data_offset + position_frames_ * info_.block_align;
  if (!source_->ReadAt(offset, destination.first(bytes))) return {.error = WavError::Io};
  position_frames_ += frames;
  return {.frames_read = frames, .end_of_stream = position_frames_ == info_.frame_count};
}

bool WavDecoder::SeekToFrame(std::uint64_t frame) noexcept {
  if (source_ == nullptr || frame > info_.frame_count) return false;
  position_frames_ = frame;
  return true;
}

void WavDecoder::Close() noexcept {
  source_ = nullptr;
  info_ = {};
  position_frames_ = 0;
}

const char* ToString(WavError error) noexcept {
  switch (error) {
    case WavError::None: return "NONE";
    case WavError::Io: return "IO";
    case WavError::NotRiffWave: return "NOT_RIFF_WAVE";
    case WavError::Truncated: return "TRUNCATED";
    case WavError::MissingFormat: return "MISSING_FORMAT";
    case WavError::MissingData: return "MISSING_DATA";
    case WavError::UnsupportedEncoding: return "UNSUPPORTED_ENCODING";
    case WavError::InvalidFormat: return "INVALID_FORMAT";
  }
  return "UNKNOWN";
}

}  // namespace audiophile
