#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

#include "audiophile/pcm_converter.h"
#include "audiophile/smoothed_gain.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << '\n';
    std::exit(EXIT_FAILURE);
  }
}

bool Near(float actual, float expected, float tolerance = 1.0e-5F) {
  return std::abs(actual - expected) <= tolerance;
}

void AppendU32(std::vector<std::byte>& output, std::uint32_t value) {
  for (unsigned shift = 0; shift < 32; shift += 8) {
    output.push_back(static_cast<std::byte>((value >> shift) & 0xFF));
  }
}

void TestIntegerConversion() {
  const audiophile::StreamFormat pcm16{48000, 1, 16, 16,
                                       audiophile::SampleEncoding::PcmSignedInteger};
  const std::array<std::byte, 6> source{
      std::byte{0x00}, std::byte{0x80}, std::byte{0x00},
      std::byte{0x00}, std::byte{0xFF}, std::byte{0x7F}};
  std::array<float, 3> output{};
  const auto result = audiophile::ConvertInterleavedToFloat(pcm16, source, output, 3);
  Require(result.error == audiophile::ConversionError::None && result.frames_converted == 3,
          "convert PCM16 frames");
  Require(Near(output[0], -1.0F) && Near(output[1], 0.0F) &&
              Near(output[2], 32767.0F / 32768.0F),
          "PCM16 conversion uses asymmetric signed full scale");

  const audiophile::StreamFormat extensible{48000, 1, 24, 32,
                                            audiophile::SampleEncoding::PcmSignedInteger};
  const std::array<std::byte, 8> aligned{
      std::byte{0x00}, std::byte{0xFF}, std::byte{0xFF}, std::byte{0x7F},
      std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x80}};
  std::array<float, 2> aligned_output{};
  Require(audiophile::ConvertInterleavedToFloat(extensible, aligned, aligned_output, 2).error ==
              audiophile::ConversionError::None,
          "convert 24-valid-in-32 PCM");
  Require(Near(aligned_output[0], 2147483392.0F / 2147483648.0F) &&
              Near(aligned_output[1], -1.0F),
          "left-aligned extensible PCM uses container full scale");
}

void TestFloatSanitization() {
  const audiophile::StreamFormat format{48000, 2, 32, 32,
                                        audiophile::SampleEncoding::PcmFloat};
  std::vector<std::byte> source;
  AppendU32(source, std::bit_cast<std::uint32_t>(0.5F));
  AppendU32(source, std::bit_cast<std::uint32_t>(std::numeric_limits<float>::quiet_NaN()));
  std::array<float, 2> output{};
  const auto result = audiophile::ConvertInterleavedToFloat(format, source, output, 1);
  Require(result.error == audiophile::ConversionError::None && result.sanitized_samples == 1,
          "sanitize non-finite Studio samples");
  Require(Near(output[0], 0.5F) && Near(output[1], 0.0F), "retain finite float and zero NaN");
}

void TestSmoothedGain() {
  audiophile::SmoothedGain gain;
  Require(gain.Prepare(48000, 2, 10.0F), "prepare gain node");
  Require(gain.SetTargetDecibels(-6.0F), "accept safe finite target");
  Require(!gain.SetTargetDecibels(30.0F), "reject target above node bound");

  std::vector<float> block(480 * 2, 1.0F);
  gain.Process(block, 480);
  const auto target = std::pow(10.0F, -6.0F / 20.0F);
  Require(block.front() < 1.0F && block.front() > target, "gain starts with a smooth ramp");
  Require(Near(block[block.size() - 2], target) && Near(block.back(), target),
          "gain reaches target on both channels");
  Require(Near(gain.CurrentGainForTest(), target), "gain state settles exactly at target");

  std::array<float, 2> settled{1.0F, 1.0F};
  gain.Process(settled, 1);
  Require(Near(settled[0], target) && Near(settled[1], target), "settled gain remains stable");
}

}  // namespace

void RunPcmProcessingTests() {
  TestIntegerConversion();
  TestFloatSanitization();
  TestSmoothedGain();
}
