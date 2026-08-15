#include "audiophile/wav_decode_pump.h"

#include <algorithm>
#include <limits>

namespace audiophile {

WavOpenResult WavDecodePump::Prepare(ISeekableByteSource& source, PcmRingBuffer& ring,
                                     std::uint32_t scratch_frames) {
  Close();
  const auto opened = decoder_.Open(source);
  if (!opened) return opened;
  if (scratch_frames == 0 || ring.BytesPerFrame() != opened.info.block_align ||
      scratch_frames > std::numeric_limits<std::size_t>::max() / opened.info.block_align) {
    decoder_.Close();
    return {.error = WavError::InvalidFormat};
  }

  scratch_.resize(static_cast<std::size_t>(scratch_frames) * opened.info.block_align);
  scratch_frames_ = scratch_frames;
  ring_ = &ring;
  ring_->Reset();
  end_of_stream_ = false;
  return opened;
}

PumpResult WavDecodePump::PumpOnce() noexcept {
  if (ring_ == nullptr) return {.status = PumpStatus::Error, .error = WavError::Io};
  if (end_of_stream_) return {.status = PumpStatus::EndOfStream};

  const auto requested = std::min(scratch_frames_, ring_->AvailableToWrite());
  if (requested == 0) return {.status = PumpStatus::RingFull};
  const auto bytes = static_cast<std::size_t>(requested) * ring_->BytesPerFrame();
  const auto decoded = decoder_.ReadFrames(std::span<std::byte>(scratch_).first(bytes), requested);
  if (decoded.error != WavError::None) {
    return {.status = PumpStatus::Error, .error = decoded.error};
  }

  const auto written = ring_->Write(std::span<const std::byte>(scratch_).first(
                                        static_cast<std::size_t>(decoded.frames_read) *
                                        ring_->BytesPerFrame()),
                                    decoded.frames_read);
  if (written != decoded.frames_read) return {.status = PumpStatus::Error, .error = WavError::Io};
  end_of_stream_ = decoded.end_of_stream;
  return {
      .status = end_of_stream_ ? PumpStatus::EndOfStream : PumpStatus::Progress,
      .frames_produced = written,
  };
}

bool WavDecodePump::SeekToFrame(std::uint64_t frame) noexcept {
  if (ring_ == nullptr || !decoder_.SeekToFrame(frame)) return false;
  ring_->Reset();
  end_of_stream_ = false;
  return true;
}

void WavDecodePump::Close() noexcept {
  decoder_.Close();
  ring_ = nullptr;
  scratch_.clear();
  scratch_frames_ = 0;
  end_of_stream_ = false;
}

}  // namespace audiophile
