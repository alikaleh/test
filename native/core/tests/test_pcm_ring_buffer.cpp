#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>

#include "audiophile/pcm_ring_buffer.h"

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
}
