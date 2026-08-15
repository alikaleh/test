#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace audiophile {

/** Random-access input owned by a decode worker, never by the audio callback. */
class ISeekableByteSource {
 public:
  virtual ~ISeekableByteSource() = default;
  [[nodiscard]] virtual std::uint64_t Size() const noexcept = 0;
  [[nodiscard]] virtual bool ReadAt(std::uint64_t offset,
                                    std::span<std::byte> destination) noexcept = 0;
};

}  // namespace audiophile
