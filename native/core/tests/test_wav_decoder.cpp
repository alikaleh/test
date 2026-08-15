#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <span>
#include <vector>

#include "audiophile/pcm_ring_buffer.h"
#include "audiophile/wav_decode_pump.h"
#include "audiophile/wav_decoder.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << '\n';
    std::exit(EXIT_FAILURE);
  }
}

class MemorySource final : public audiophile::ISeekableByteSource {
 public:
  explicit MemorySource(std::vector<std::byte> bytes) : bytes_(std::move(bytes)) {}
  [[nodiscard]] std::uint64_t Size() const noexcept override { return bytes_.size(); }
  [[nodiscard]] bool ReadAt(std::uint64_t offset,
                            std::span<std::byte> destination) noexcept override {
    if (offset > bytes_.size() || destination.size() > bytes_.size() - offset) return false;
    std::memcpy(destination.data(), bytes_.data() + offset, destination.size());
    return true;
  }
  std::vector<std::byte>& Bytes() noexcept { return bytes_; }

 private:
  std::vector<std::byte> bytes_;
};

void AppendFourCc(std::vector<std::byte>& out, const char* value) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::byte>(value[i]));
}
void AppendU16(std::vector<std::byte>& out, std::uint16_t value) {
  out.push_back(static_cast<std::byte>(value & 0xFF));
  out.push_back(static_cast<std::byte>((value >> 8) & 0xFF));
}
void AppendU32(std::vector<std::byte>& out, std::uint32_t value) {
  for (int shift = 0; shift < 32; shift += 8) out.push_back(static_cast<std::byte>((value >> shift) & 0xFF));
}
void SetU32(std::vector<std::byte>& out, std::size_t offset, std::uint32_t value) {
  for (int shift = 0; shift < 32; shift += 8) out[offset++] = static_cast<std::byte>((value >> shift) & 0xFF);
}

std::vector<std::byte> MakeExtensiblePcmWav() {
  std::vector<std::byte> out;
  AppendFourCc(out, "RIFF");
  AppendU32(out, 0);
  AppendFourCc(out, "WAVE");
  AppendFourCc(out, "fmt ");
  AppendU32(out, 40);
  AppendU16(out, 0xFFFE);
  AppendU16(out, 2);
  AppendU32(out, 48000);
  AppendU32(out, 48000 * 8);
  AppendU16(out, 8);
  AppendU16(out, 32);
  AppendU16(out, 22);
  AppendU16(out, 24);
  AppendU32(out, 3);
  // KSDATAFORMAT_SUBTYPE_PCM = 00000001-0000-0010-8000-00AA00389B71.
  AppendU32(out, 1);
  AppendU16(out, 0);
  AppendU16(out, 0x0010);
  out.insert(out.end(), {std::byte{0x80}, std::byte{0x00}, std::byte{0x00}, std::byte{0xAA},
                         std::byte{0x00}, std::byte{0x38}, std::byte{0x9B}, std::byte{0x71}});
  AppendFourCc(out, "data");
  AppendU32(out, 8);
  out.insert(out.end(), 8, std::byte{0});
  SetU32(out, 4, static_cast<std::uint32_t>(out.size() - 8));
  return out;
}

std::vector<std::byte> MakePcm24Wav() {
  std::vector<std::byte> out;
  AppendFourCc(out, "RIFF");
  AppendU32(out, 0);
  AppendFourCc(out, "WAVE");

  // Unknown odd-sized chunks must be skipped with their padding byte.
  AppendFourCc(out, "JUNK");
  AppendU32(out, 3);
  out.insert(out.end(), {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{0}});

  AppendFourCc(out, "fmt ");
  AppendU32(out, 16);
  AppendU16(out, 1);
  AppendU16(out, 2);
  AppendU32(out, 96000);
  AppendU32(out, 96000 * 6);
  AppendU16(out, 6);
  AppendU16(out, 24);

  AppendFourCc(out, "data");
  AppendU32(out, 24);
  for (std::uint8_t i = 0; i < 24; ++i) out.push_back(static_cast<std::byte>(i));
  SetU32(out, 4, static_cast<std::uint32_t>(out.size() - 8));
  return out;
}

}  // namespace

void RunWavDecoderTests() {
  MemorySource source(MakePcm24Wav());
  audiophile::WavDecoder decoder;
  const auto opened = decoder.Open(source);
  Require(static_cast<bool>(opened), "open valid PCM24 WAV");
  Require(opened.info.format.sample_rate_hz == 96000, "parse sample rate");
  Require(opened.info.format.channels == 2, "parse channels");
  Require(opened.info.format.significant_bits == 24, "parse significant bits");
  Require(opened.info.block_align == 6, "parse block alignment");
  Require(opened.info.frame_count == 4, "derive frame count");

  std::array<std::byte, 12> first{};
  const auto read = decoder.ReadFrames(first, 2);
  Require(read.error == audiophile::WavError::None && read.frames_read == 2 && !read.end_of_stream,
          "read first two frames");
  for (std::uint8_t i = 0; i < first.size(); ++i) {
    Require(first[i] == static_cast<std::byte>(i), "preserve PCM payload bytes");
  }

  Require(decoder.SeekToFrame(3), "seek to valid frame");
  std::array<std::byte, 6> last{};
  const auto final_read = decoder.ReadFrames(last, 1);
  Require(final_read.frames_read == 1 && final_read.end_of_stream, "read final frame and mark EOS");
  Require(last.front() == std::byte{18} && last.back() == std::byte{23}, "seek uses frame alignment");
  Require(!decoder.SeekToFrame(5), "reject seek beyond end");

  MemorySource extensible(MakeExtensiblePcmWav());
  const auto extensible_result = decoder.Open(extensible);
  Require(static_cast<bool>(extensible_result), "open canonical extensible PCM WAV");
  Require(extensible_result.info.format.significant_bits == 24 &&
              extensible_result.info.format.container_bits == 32,
          "preserve valid bits separately from extensible container bits");

  auto truncated_bytes = MakePcm24Wav();
  truncated_bytes.pop_back();
  MemorySource truncated(std::move(truncated_bytes));
  Require(decoder.Open(truncated).error == audiophile::WavError::Truncated,
          "reject RIFF whose declared extent is truncated");

  auto unsupported_bytes = MakePcm24Wav();
  // fmt starts after 12-byte RIFF + 12-byte padded JUNK; encoding tag is at 32.
  unsupported_bytes[32] = std::byte{6};
  unsupported_bytes[33] = std::byte{0};
  MemorySource unsupported(std::move(unsupported_bytes));
  Require(decoder.Open(unsupported).error == audiophile::WavError::UnsupportedEncoding,
          "reject unsupported WAV encoding");

  MemorySource pump_source(MakePcm24Wav());
  audiophile::PcmRingBuffer ring(3, 6);
  audiophile::WavDecodePump pump;
  Require(static_cast<bool>(pump.Prepare(pump_source, ring, 2)), "prepare bounded WAV decode pump");
  const auto first_pump = pump.PumpOnce();
  Require(first_pump.status == audiophile::PumpStatus::Progress && first_pump.frames_produced == 2,
          "pump one bounded decode chunk");
  const auto second_pump = pump.PumpOnce();
  Require(second_pump.status == audiophile::PumpStatus::Progress && second_pump.frames_produced == 1,
          "pump only available ring capacity");
  Require(pump.PumpOnce().status == audiophile::PumpStatus::RingFull,
          "decode worker observes ring backpressure");

  std::array<std::byte, 18> drained{};
  Require(ring.Read(drained, 3) == 3, "consumer drains produced frames");
  const auto final_pump = pump.PumpOnce();
  Require(final_pump.status == audiophile::PumpStatus::EndOfStream &&
              final_pump.frames_produced == 1,
          "pump publishes final frame and end of stream");
  Require(pump.SeekToFrame(0) && ring.AvailableToRead() == 0,
          "stopped seek resets decoder timeline and ring");
}
