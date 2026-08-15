#include "audiophile/engine.h"

#include <utility>

#include "audiophile/output_truth.h"

namespace audiophile {

bool AudioEngine::Prepare(EngineMode mode) noexcept {
  if (snapshot_.state != EngineState::Idle && snapshot_.state != EngineState::Error) return false;
  ++snapshot_.generation;
  snapshot_.state = EngineState::Preparing;
  snapshot_.mode = mode;
  snapshot_.output_status = OutputTruthStatus::Unsupported;
  snapshot_.source_format.reset();
  snapshot_.output_format.reset();
  snapshot_.error_code.clear();
  return true;
}

bool AudioEngine::CompletePrepare(std::uint64_t generation,
                                  const StreamFormat& source,
                                  const StreamFormat& output,
                                  StatusEvidence evidence) noexcept {
  if (snapshot_.state != EngineState::Preparing || generation != snapshot_.generation ||
      !source.IsValid() || !output.IsValid()) {
    return false;
  }
  snapshot_.source_format = source;
  snapshot_.output_format = output;
  snapshot_.output_status = EvaluateOutputTruth(snapshot_.mode, evidence);
  snapshot_.state = EngineState::Ready;
  return true;
}

bool AudioEngine::Play() noexcept {
  if (snapshot_.state != EngineState::Ready && snapshot_.state != EngineState::Paused) return false;
  snapshot_.state = EngineState::Playing;
  return true;
}

bool AudioEngine::Pause() noexcept {
  if (snapshot_.state != EngineState::Playing) return false;
  snapshot_.state = EngineState::Paused;
  return true;
}

bool AudioEngine::Stop() noexcept {
  if (snapshot_.state == EngineState::Idle || snapshot_.state == EngineState::Stopping) return false;
  snapshot_.state = EngineState::Stopping;
  return true;
}

bool AudioEngine::CompleteStop(std::uint64_t generation) noexcept {
  if (snapshot_.state != EngineState::Stopping || generation != snapshot_.generation) return false;
  const auto retained_generation = snapshot_.generation;
  snapshot_ = EngineSnapshot{};
  snapshot_.generation = retained_generation;
  return true;
}

}  // namespace audiophile
