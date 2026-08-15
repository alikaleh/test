#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace audiophile {

/**
 * Fixed-capacity SPSC interleaved PCM ring. Construction allocates; Read/Write
 * do not allocate or lock. Producer and consumer must each have one thread.
 */
class PcmRingBuffer final {
 public:
  PcmRingBuffer(std::uint32_t capacity_frames, std::uint32_t bytes_per_frame);
  PcmRingBuffer(const PcmRingBuffer&) = delete;
  PcmRingBuffer& operator=(const PcmRingBuffer&) = delete;

  [[nodiscard]] std::uint32_t Write(std::span<const std::byte> source,
                                    std::uint32_t frames) noexcept;
  [[nodiscard]] std::uint32_t Read(std::span<std::byte> destination,
                                   std::uint32_t frames) noexcept;
  [[nodiscard]] std::uint32_t AvailableToRead() const noexcept;
  [[nodiscard]] std::uint32_t AvailableToWrite() const noexcept;
  [[nodiscard]] std::uint32_t CapacityFrames() const noexcept { return capacity_frames_; }
  [[nodiscard]] std::uint32_t BytesPerFrame() const noexcept { return bytes_per_frame_; }
  void Reset() noexcept;

 private:
  const std::uint32_t capacity_frames_;
  const std::uint32_t bytes_per_frame_;
  std::unique_ptr<std::byte[]> storage_;
  alignas(64) std::atomic<std::uint64_t> write_position_{0};
  alignas(64) std::atomic<std::uint64_t> read_position_{0};
};

}  // namespace audiophile
