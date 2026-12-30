#include <jni.h>
#include <android/log.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <exception>
#include <limits>
#include <string>

#include "point_cloud.h"

static_assert(__cplusplus == 202302);

#define METHOD(T, NAME, ...)                                \
    extern "C"                                              \
    JNIEXPORT T JNICALL                                     \
    Java_com_dv_apps_xyz_openmvg_jni_OpenMVG2JNI_##NAME     \
    (JNIEnv* env, jobject thiz __VA_OPT__(,) __VA_ARGS__)

METHOD(jstring, stringFromJNI, jstring name) {
    auto const chars = env->GetStringUTFChars(name, nullptr);
    if (!chars) return nullptr;
    auto const hello = "from C++ JNI: ";
    auto container = std::string(hello) + chars;
    env->ReleaseStringUTFChars(name, chars);
    return env->NewStringUTF(container.c_str());
}

static jobject ioError(JNIEnv* env, const char* message) {
    if (auto ioException = env->FindClass("java/io/IOException")) {
        env->ThrowNew(ioException, message);
    }
    return nullptr;
}

METHOD(void, nativeGeneratePointCloud, jint directoryFd, jint quality) {
    const char* message = "Point cloud reconstruction failed";
    try {
        generatePointCloud(directoryFd, static_cast<ReconstructionQuality>(quality));
        return;
    } catch (const PointCloudError& error) {
        message = error.message;
    } catch (const std::exception& error) {
        __android_log_print(ANDROID_LOG_ERROR, "OpenMVG", "%s", error.what());
    } catch (...) {
        __android_log_write(ANDROID_LOG_ERROR, "OpenMVG", message);
    }
    ioError(env, message);
}

METHOD(jobject, nativeReadPointCloud, jint fileFd) {
    struct stat status{};
    if (fstat(fileFd, &status) != 0 || !S_ISREG(status.st_mode) || status.st_size <= 0)
        return ioError(env, "Expected a non-empty point cloud file");

    const auto readFully = [fileFd](void* destination, size_t size, off_t offset) {
        auto* bytes = static_cast<char*>(destination);
        while (size > 0) {
            const auto n = pread(fileFd, bytes, size, offset);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return false;
            bytes += n;
            offset += n;
            size -= n;
        }
        return true;
    };

    // Bound the header read independently of the untrusted vertex count.
    constexpr auto maxCount = std::numeric_limits<jint>::max() / ply::stride;
    constexpr auto maxDigits = std::numeric_limits<jint>::digits10 + 1;
    std::array<char, ply::prefix.size() + maxDigits + ply::suffix.size()> header{};
    const auto length = std::min<off_t>(status.st_size, header.size());
    if (!readFully(header.data(), length, 0))
        return ioError(env, "Cannot read point cloud header");

    const std::string_view text(header.data(), length);
    if (!text.starts_with(ply::prefix))
        return ioError(env, "Expected a binary little-endian point cloud");
    const char* first = header.data() + ply::prefix.size();
    int count = 0;
    const auto [end, error] = std::from_chars(first, header.data() + length, count);
    if (error != std::errc{} || count <= 0 || count > maxCount)
        return ioError(env, "Invalid point cloud vertex count");
    const auto digitsEnd = end - header.data();
    if (!text.substr(digitsEnd).starts_with(ply::suffix))
        return ioError(env, "Expected float XYZ and byte RGBA vertices");

    const auto payloadOffset = digitsEnd + ply::suffix.size();
    const jint size = count * ply::stride;
    if (status.st_size - static_cast<off_t>(payloadOffset) != size)
        return ioError(env, "Point cloud length does not match the vertex count");

    // Allocate through the JVM so the returned storage outlives this call and the file.
    const auto bufferClass = env->FindClass("java/nio/ByteBuffer");
    if (env->ExceptionCheck() || !bufferClass) return nullptr;
    const auto allocate = env->GetStaticMethodID(bufferClass, "allocateDirect", "(I)Ljava/nio/ByteBuffer;");
    if (env->ExceptionCheck() || !allocate) return nullptr;
    const auto buffer = env->CallStaticObjectMethod(bufferClass, allocate, size);
    if (env->ExceptionCheck()) return nullptr;
    if (!buffer) return ioError(env, "Cannot allocate point cloud buffer");
    const auto capacity = env->GetDirectBufferCapacity(buffer);
    if (env->ExceptionCheck()) return nullptr;
    if (capacity != size) return ioError(env, "Unexpected point cloud buffer size");
    void* data = env->GetDirectBufferAddress(buffer);
    if (env->ExceptionCheck()) return nullptr;
    if (!data || !readFully(data, size, payloadOffset))
        return ioError(env, "Cannot read point cloud vertices");
    return buffer;
}
