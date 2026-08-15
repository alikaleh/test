#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace audiophile {

enum class EngineMode : std::uint8_t { Direct, Studio };
enum class EngineState : std::uint8_t { Idle, Preparing, Ready, Playing, Paused, Seeking, Stopping, Error };
enum class OutputTruthStatus : std::uint8_t {
  BitPerfectVerified,
  DirectOutput,
  HardwareResampling,
  SoftwareResampling,
  DspActive,
  Unsupported,
};
enum class ResamplerState : std::uint8_t { Off, Software, Hardware, Unknown };
enum class SampleEncoding : std::uint8_t { PcmSignedInteger, PcmFloat, Dsd };

struct StreamFormat final {
  std::uint32_t sample_rate_hz{};
  std::uint16_t channels{};
  std::uint16_t significant_bits{};
  std::uint16_t container_bits{};
  SampleEncoding encoding{SampleEncoding::PcmSignedInteger};

  [[nodiscard]] bool IsValid() const noexcept {
    return sample_rate_hz > 0 && channels > 0 && significant_bits > 0 &&
           container_bits >= significant_bits;
  }

  friend bool operator==(const StreamFormat&, const StreamFormat&) = default;
};

struct StatusEvidence final {
  bool output_supported{false};
  bool exclusive_path_verified{false};
  bool transfer_configured{false};
  bool source_to_sink_format_exact{false};
  ResamplerState resampler{ResamplerState::Unknown};
  std::vector<std::string> content_changing_stages{};
  std::vector<std::string> backend_evidence{};
};

}  // namespace audiophile
