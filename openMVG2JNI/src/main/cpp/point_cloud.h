#pragma once

#include <string_view>

// The reader and writer share one exact layout. Only the decimal vertex count varies.
namespace ply {
inline constexpr std::string_view prefix = "ply\nformat binary_little_endian 1.0\nelement vertex ";
inline constexpr std::string_view suffix =
    "\nproperty float x\nproperty float y\nproperty float z\n"
    "property uchar red\nproperty uchar green\nproperty uchar blue\n"
    "property uchar alpha\nend_header\n";
inline constexpr int stride = 16;
} // namespace ply

// Only fixed ASCII messages are passed to JNI's ThrowNew.
struct PointCloudError {
    const char* message;
};

// Values match ReconstructionQuality.nativeId in Kotlin.
enum class ReconstructionQuality : int { Normal = 0, High = 1, Ultra = 2 };

// Borrows the directory descriptor for the duration of this synchronous call.
void generatePointCloud(int directoryFd, ReconstructionQuality quality);
