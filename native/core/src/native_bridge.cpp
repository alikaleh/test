#include <jni.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <sys/stat.h>
#include <unistd.h>

#include "audiophile/byte_source.h"
#include "audiophile/wav_decoder.h"

namespace {

class FileDescriptorSource final : public audiophile::ISeekableByteSource {
 public:
  FileDescriptorSource(int fd, std::uint64_t base_offset, std::uint64_t length) noexcept
      : fd_(fd), base_offset_(base_offset), length_(length) {}

  [[nodiscard]] std::uint64_t Size() const noexcept override { return length_; }

  [[nodiscard]] bool ReadAt(std::uint64_t offset,
                            std::span<std::byte> destination) noexcept override {
    if (offset > length_ || destination.size() > length_ - offset ||
        base_offset_ > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) - offset) {
      return false;
    }
    std::size_t completed = 0;
    while (completed < destination.size()) {
      const auto absolute = base_offset_ + offset + completed;
      const auto result = pread(fd_, destination.data() + completed,
                                destination.size() - completed, static_cast<off_t>(absolute));
      if (result < 0 && errno == EINTR) continue;
      if (result <= 0) return false;
      completed += static_cast<std::size_t>(result);
    }
    return true;
  }

 private:
  int fd_;
  std::uint64_t base_offset_;
  std::uint64_t length_;
};

std::uint64_t ResolveLength(int fd, std::uint64_t base_offset, jlong declared_length) noexcept {
  const auto max_offset = static_cast<std::uint64_t>(std::numeric_limits<off_t>::max());
  if (base_offset > max_offset) return 0;

  std::uint64_t length = 0;
  if (declared_length >= 0) {
    length = static_cast<std::uint64_t>(declared_length);
  } else {
    struct stat status {};
    if (fstat(fd, &status) != 0 || status.st_size < 0 ||
        static_cast<std::uint64_t>(status.st_size) < base_offset) {
      return 0;
    }
    length = static_cast<std::uint64_t>(status.st_size) - base_offset;
  }
  return length <= max_offset - base_offset ? length : 0;
}

}  // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_audiophile_studio_nativebridge_NativeAudioCore_nativeCoreVersion(
    JNIEnv* env, jobject /* this */) {
  return env->NewStringUTF("audio-core/0.2.0-wav");
}

extern "C" JNIEXPORT jlongArray JNICALL
Java_com_audiophile_studio_nativebridge_NativeAudioCore_nativeInspectWav(
    JNIEnv* env, jobject /* this */, jint fd, jlong start_offset, jlong declared_length) {
  jlong values[6]{};
  if (fd < 0 || start_offset < 0) {
    values[0] = static_cast<jlong>(audiophile::WavError::Io);
  } else {
    const auto base = static_cast<std::uint64_t>(start_offset);
    const auto length = ResolveLength(fd, base, declared_length);
    FileDescriptorSource source(fd, base, length);
    audiophile::WavDecoder decoder;
    const auto result = decoder.Open(source);
    values[0] = static_cast<jlong>(result.error);
    if (result) {
      values[1] = result.info.format.sample_rate_hz;
      values[2] = result.info.format.channels;
      values[3] = result.info.format.significant_bits;
      values[4] = result.info.format.container_bits;
      values[5] = static_cast<jlong>(result.info.frame_count);
    }
  }

  auto array = env->NewLongArray(6);
  if (array != nullptr) env->SetLongArrayRegion(array, 0, 6, values);
  return array;
}
