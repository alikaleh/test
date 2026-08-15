#include "audiophile/pcm_ring_buffer.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace audiophile {

PcmRingBuffer::PcmRingBuffer(std::uint32_t capacity_frames, std::uint32_t bytes_per_frame)
    : capacity_frames_(capacity_frames),
      bytes_per_frame_(bytes_per_frame),
      storage_(capacity_frames > 0 && bytes_per_frame > 0 &&
                       capacity_frames <= std::numeric_limits<std::size_t>::max() / bytes_per_frame
                   ? std::make_unique<std::byte[]>(static_cast<std::size_t>(capacity_frames) * bytes_per_frame)
                   : nullptr) {
  if (!storage_) throw std::invalid_argument("PCM ring dimensions must be positive and bounded");
}

std::uint32_t PcmRingBuffer::AvailableToRead() const noexcept {
  const auto write = write_position_.load(std::memory_order_acquire);
  const auto read = read_position_.load(std::memory_order_acquire);
  return static_cast<std::uint32_t>(std::min<std::uint64_t>(write - read, capacity_frames_));
}

std::uint32_t PcmRingBuffer::AvailableToWrite() const noexcept {
  return capacity_frames_ - AvailableToRead();
}

std::uint32_t PcmRingBuffer::Write(std::span<const std::byte> source,
                                   std::uint32_t frames) noexcept {
  const auto source_frames = source.size() / bytes_per_frame_;
  const auto requested = std::min<std::uint64_t>(frames, source_frames);
  const auto write = write_position_.load(std::memory_order_relaxed);
  const auto read = read_position_.load(std::memory_order_acquire);
  const auto free_frames = capacity_frames_ - std::min<std::uint64_t>(write - read, capacity_frames_);
  const auto count = static_cast<std::uint32_t>(std::min(requested, free_frames));
  if (count == 0) return 0;

  const auto index = static_cast<std::uint32_t>(write % capacity_frames_);
  const auto first_frames = std::min(count, capacity_frames_ - index);
  const auto first_bytes = static_cast<std::size_t>(first_frames) * bytes_per_frame_;
  std::memcpy(storage_.get() + static_cast<std::size_t>(index) * bytes_per_frame_,
              source.data(), first_bytes);
  const auto remaining_bytes = static_cast<std::size_t>(count - first_frames) * bytes_per_frame_;
  if (remaining_bytes > 0) std::memcpy(storage_.get(), source.data() + first_bytes, remaining_bytes);

  write_position_.store(write + count, std::memory_order_release);
  return count;
}

std::uint32_t PcmRingBuffer::Read(std::span<std::byte> destination,
                                  std::uint32_t frames) noexcept {
  const auto destination_frames = destination.size() / bytes_per_frame_;
  const auto requested = std::min<std::uint64_t>(frames, destination_frames);
  const auto read = read_position_.load(std::memory_order_relaxed);
  const auto write = write_position_.load(std::memory_order_acquire);
  const auto count = static_cast<std::uint32_t>(std::min<std::uint64_t>(requested, write - read));
  if (count == 0) return 0;

  const auto index = static_cast<std::uint32_t>(read % capacity_frames_);
  const auto first_frames = std::min(count, capacity_frames_ - index);
  const auto first_bytes = static_cast<std::size_t>(first_frames) * bytes_per_frame_;
  std::memcpy(destination.data(),
              storage_.get() + static_cast<std::size_t>(index) * bytes_per_frame_, first_bytes);
  const auto remaining_bytes = static_cast<std::size_t>(count - first_frames) * bytes_per_frame_;
  if (remaining_bytes > 0) std::memcpy(destination.data() + first_bytes, storage_.get(), remaining_bytes);

  read_position_.store(read + count, std::memory_order_release);
  return count;
}

void PcmRingBuffer::Reset() noexcept {
  // Reset is a control operation and is only valid while producer/consumer are stopped.
  read_position_.store(0, std::memory_order_relaxed);
  write_position_.store(0, std::memory_order_relaxed);
}

}  // namespace audiophile
