#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>

#include "audiophile/pcm_ring_buffer.h"
#include "audiophile/pcm_ring_renderer.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << '\n';
    std::exit(EXIT_FAILURE);
  }
}

}  // namespace

void RunPcmRingBufferTests() {
  audiophile::PcmRingBuffer ring(4, 2);
  const std::array<std::byte, 8> initial{
      std::byte{0}, std::byte{1}, std::byte{2}, std::byte{3},
      std::byte{4}, std::byte{5}, std::byte{6}, std::byte{7}};
  Require(ring.Write(initial, 4) == 4, "fill ring");
  Require(ring.AvailableToWrite() == 0, "full ring has no write capacity");
  Require(ring.Write(initial, 1) == 0, "full ring refuses overwrite");

  std::array<std::byte, 4> first{};
  Require(ring.Read(first, 2) == 2, "read first two frames");
  Require(first[0] == std::byte{0} && first[3] == std::byte{3}, "first read preserves order");

  const std::array<std::byte, 4> wrapped{
      std::byte{8}, std::byte{9}, std::byte{10}, std::byte{11}};
  Require(ring.Write(wrapped, 2) == 2, "write wraps at physical end");

  std::array<std::byte, 8> remaining{};
  Require(ring.Read(remaining, 4) == 4, "read across wrapped boundary");
  for (std::uint8_t i = 0; i < remaining.size(); ++i) {
    Require(remaining[i] == static_cast<std::byte>(i + 4), "wrapped order remains stable");
  }
  Require(ring.AvailableToRead() == 0, "ring is empty after read");

  const std::array<std::byte, 3> partial{std::byte{1}, std::byte{2}, std::byte{3}};
  Require(ring.Write(partial, 2) == 1, "source span bounds frame count");
  ring.Reset();
  Require(ring.AvailableToRead() == 0 && ring.AvailableToWrite() == 4, "reset while stopped");

  const std::array<std::byte, 4> tail{
      std::byte{12}, std::byte{13}, std::byte{14}, std::byte{15}};
  Require(ring.Write(tail, 2) == 2, "prime callback renderer");
  audiophile::PcmRingRenderer renderer(ring);
  renderer.MarkProducerEndOfStream();
  std::array<std::byte, 8> callback_output{};
  callback_output.fill(std::byte{0x7F});
  const auto rendered = renderer.Render(callback_output, 4);
  Require(rendered.disposition == audiophile::RenderDisposition::DrainComplete &&
              rendered.frames_from_source == 2 && rendered.silence_frames == 2,
          "renderer drains EOS and reports underrun silence");
  Require(callback_output[0] == std::byte{12} && callback_output[3] == std::byte{15} &&
              callback_output[4] == std::byte{0} && callback_output[7] == std::byte{0},
          "renderer copies PCM then zero-fills missing frames");
  const auto diagnostics = renderer.Diagnostics();
  Require(diagnostics.callbacks == 1 && diagnostics.source_frames == 2 &&
              diagnostics.underrun_callbacks == 1 && diagnostics.silence_frames == 2,
          "renderer exposes atomic callback diagnostics");

  std::array<std::byte, 1> too_small{};
  Require(renderer.Render(too_small, 1).disposition == audiophile::RenderDisposition::InvalidBuffer,
          "renderer rejects undersized output span");
}
