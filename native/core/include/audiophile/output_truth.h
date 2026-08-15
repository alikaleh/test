#pragma once

#include "audiophile/audio_types.h"

namespace audiophile {

[[nodiscard]] OutputTruthStatus EvaluateOutputTruth(
    EngineMode mode, const StatusEvidence& evidence) noexcept;

[[nodiscard]] const char* ToString(OutputTruthStatus status) noexcept;

}  // namespace audiophile
