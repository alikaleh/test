#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "audiophile/audio_types.h"

namespace audiophile {

struct EngineSnapshot final {
  std::uint64_t generation{0};
  EngineState state{EngineState::Idle};
  EngineMode mode{EngineMode::Direct};
  OutputTruthStatus output_status{OutputTruthStatus::Unsupported};
  std::optional<StreamFormat> source_format{};
  std::optional<StreamFormat> output_format{};
  std::string error_code{};
};

class AudioEngine final {
 public:
  [[nodiscard]] bool Prepare(EngineMode mode) noexcept;
  [[nodiscard]] bool CompletePrepare(std::uint64_t generation,
                                     const StreamFormat& source,
                                     const StreamFormat& output,
                                     StatusEvidence evidence) noexcept;
  [[nodiscard]] bool Play() noexcept;
  [[nodiscard]] bool Pause() noexcept;
  [[nodiscard]] bool Stop() noexcept;
  [[nodiscard]] bool CompleteStop(std::uint64_t generation) noexcept;
  [[nodiscard]] const EngineSnapshot& Snapshot() const noexcept { return snapshot_; }

 private:
  EngineSnapshot snapshot_{};
};

}  // namespace audiophile
