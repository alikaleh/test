#include <cstdlib>
#include <iostream>

#include "audiophile/engine.h"
#include "audiophile/output_truth.h"

void RunWavDecoderTests();
void RunPcmRingBufferTests();
void RunPcmProcessingTests();

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << '\n';
    std::exit(EXIT_FAILURE);
  }
}

audiophile::StatusEvidence VerifiedEvidence() {
  return audiophile::StatusEvidence{
      .output_supported = true,
      .exclusive_path_verified = true,
      .transfer_configured = true,
      .source_to_sink_format_exact = true,
      .resampler = audiophile::ResamplerState::Off,
  };
}

void TestTruthPolicy() {
  auto evidence = VerifiedEvidence();
  Require(audiophile::EvaluateOutputTruth(audiophile::EngineMode::Direct, evidence) ==
              audiophile::OutputTruthStatus::BitPerfectVerified,
          "verified direct path should be bit-perfect");

  Require(audiophile::EvaluateOutputTruth(audiophile::EngineMode::Studio, evidence) ==
              audiophile::OutputTruthStatus::DspActive,
          "studio mode must report DSP active");

  evidence.resampler = audiophile::ResamplerState::Unknown;
  Require(audiophile::EvaluateOutputTruth(audiophile::EngineMode::Direct, evidence) ==
              audiophile::OutputTruthStatus::DirectOutput,
          "unknown resampling must not be bit-perfect");
}

void TestEngineTransitions() {
  audiophile::AudioEngine engine;
  Require(engine.Prepare(audiophile::EngineMode::Direct), "prepare from idle");
  const auto generation = engine.Snapshot().generation;
  const audiophile::StreamFormat format{96000, 2, 24, 32,
                                        audiophile::SampleEncoding::PcmSignedInteger};
  Require(!engine.CompletePrepare(generation - 1, format, format, VerifiedEvidence()),
          "reject stale prepare completion");
  Require(engine.CompletePrepare(generation, format, format, VerifiedEvidence()),
          "accept current prepare completion");
  Require(engine.Play(), "play from ready");
  Require(engine.Pause(), "pause from playing");
  Require(engine.Stop(), "stop from paused");
  Require(engine.CompleteStop(generation), "complete current stop");
  Require(engine.Snapshot().state == audiophile::EngineState::Idle, "return to idle");
}

}  // namespace

int main() {
  TestTruthPolicy();
  TestEngineTransitions();
  RunWavDecoderTests();
  RunPcmRingBufferTests();
  RunPcmProcessingTests();
  std::cout << "All native audio core tests passed.\n";
  return EXIT_SUCCESS;
}
