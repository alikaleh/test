#include "audiophile/output_truth.h"

namespace audiophile {

OutputTruthStatus EvaluateOutputTruth(EngineMode mode,
                                      const StatusEvidence& evidence) noexcept {
  if (!evidence.output_supported) return OutputTruthStatus::Unsupported;
  if (mode == EngineMode::Studio || !evidence.content_changing_stages.empty()) {
    return OutputTruthStatus::DspActive;
  }

  switch (evidence.resampler) {
    case ResamplerState::Software:
      return OutputTruthStatus::SoftwareResampling;
    case ResamplerState::Hardware:
      return OutputTruthStatus::HardwareResampling;
    case ResamplerState::Unknown:
      return OutputTruthStatus::DirectOutput;
    case ResamplerState::Off:
      if (evidence.exclusive_path_verified && evidence.transfer_configured &&
          evidence.source_to_sink_format_exact) {
        return OutputTruthStatus::BitPerfectVerified;
      }
      return OutputTruthStatus::DirectOutput;
  }
  return OutputTruthStatus::Unsupported;
}

const char* ToString(OutputTruthStatus status) noexcept {
  switch (status) {
    case OutputTruthStatus::BitPerfectVerified: return "BIT_PERFECT_VERIFIED";
    case OutputTruthStatus::DirectOutput: return "DIRECT_OUTPUT";
    case OutputTruthStatus::HardwareResampling: return "HARDWARE_RESAMPLING";
    case OutputTruthStatus::SoftwareResampling: return "SOFTWARE_RESAMPLING";
    case OutputTruthStatus::DspActive: return "DSP_ACTIVE";
    case OutputTruthStatus::Unsupported: return "UNSUPPORTED";
  }
  return "UNSUPPORTED";
}

}  // namespace audiophile
