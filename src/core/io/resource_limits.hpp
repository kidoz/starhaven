#ifndef STARHAVEN_CORE_IO_RESOURCE_LIMITS_HPP
#define STARHAVEN_CORE_IO_RESOURCE_LIMITS_HPP
#include <cstddef>
#include <cstdint>

namespace starhaven::io {
// Per-resource budgets. Large video and sound archives are streamed by entry.
inline constexpr std::size_t kMiB = 1'048'576;
inline constexpr std::size_t kMaxArchiveBytes = 512 * kMiB;
inline constexpr std::size_t kMaxResourceBytes = 128 * kMiB;
inline constexpr std::size_t kMaxSaveBytes = 32 * kMiB;
[[nodiscard]] constexpr bool valid_image_size(std::uint32_t width, std::uint32_t height) {
    return width > 0 && height > 0 && width <= 65535 && height <= 65535 &&
           static_cast<std::uint64_t>(width) * height <= kMaxResourceBytes / 4;
}
}  // namespace starhaven::io
#endif
