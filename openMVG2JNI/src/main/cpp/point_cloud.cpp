#include "point_cloud.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <fcntl.h>
#include <png.h>
#include <sys/stat.h>
#include <unistd.h>

#include "nonFree/sift/SIFT_describer.hpp"
#include "openMVG/exif/exif_IO_EasyExif.hpp"
#include "openMVG/image/image_io.hpp"
#include "openMVG/matching/regions_matcher.hpp"
#include "openMVG/matching_image_collection/F_ACRobust.hpp"
#include "openMVG/sfm/pipelines/sequential/sequential_SfM.hpp"
#include "openMVG/sfm/pipelines/sfm_features_provider.hpp"
#include "openMVG/sfm/pipelines/sfm_matches_provider.hpp"
#include "openMVG/sfm/sfm_data_utils.hpp"

namespace {
namespace fs = std::filesystem;
using namespace openMVG;
using Color = std::array<uint8_t, 4>;
constexpr size_t neighbors = 5;
// The seven-point fundamental matrix filter requires more than 2.5 * 7 inliers.
constexpr size_t minMatches = 18;
constexpr char outputName[] = "pointcloud.ply";

fs::path descriptorPath(int fd) {
    return "/proc/self/fd/" + std::to_string(fd);
}

// OpenMVG writes intermediate PLYs even with logging disabled.
struct Workspace {
    fs::path path;

    explicit Workspace(const fs::path& directory) {
        auto pattern = (directory / ".openmvg-XXXXXX").string();
        if (!mkdtemp(pattern.data())) throw PointCloudError{"Cannot create workspace"};
        path = pattern;
    }

    ~Workspace() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

struct Photo {
    int width = 0, height = 0, channels = 0;
    double focal35 = 0;
    std::vector<uint8_t> pixels;

    Color color(int x, int y) const {
        const auto* p = pixels.data() + (y * width + x) * channels;
        return channels == 1 ? Color{p[0], p[0], p[0], 255} : Color{p[0], p[1], p[2], 255};
    }
};

void checkSize(int width, int height) {
    // Limit temporary decode memory and prevent overflow in the bundled image reader.
    if (width < 64 || height < 64 || int64_t(width) * height > 64'000'000)
        throw PointCloudError{"Unsupported image dimensions"};
}

Photo readPhoto(int directoryFd, const fs::path& name) {
    struct File {
        int fd;
        ~File() { if (fd >= 0) close(fd); }
    } file{openat(directoryFd, name.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK)};
    struct stat status{};
    if (file.fd < 0 || fstat(file.fd, &status) || !S_ISREG(status.st_mode) ||
        status.st_size <= 0 || status.st_size > 128 * 1024 * 1024)
        throw PointCloudError{"Invalid photo file"};

    // Pin the open file for the path-based OpenMVG image and EXIF readers.
    const auto path = descriptorPath(file.fd);
    Photo photo;
    if (image::GetFormat(name.c_str()) == image::Jpg) {
        image::ImageHeader header{};
        if (!image::Read_JPG_ImageHeader(path.c_str(), &header))
            throw PointCloudError{"Invalid JPEG header"};
        checkSize(header.width, header.height);
        exif::Exif_IO_EasyExif metadata;
        if (metadata.open(path.string())) photo.focal35 = metadata.getFocalLengthIn35mm();
        if (!image::ReadJpg(path.c_str(), &photo.pixels, &photo.width, &photo.height, &photo.channels)
            || (photo.channels != 1 && photo.channels != 3))
            throw PointCloudError{"Cannot decode JPEG"};
    } else {
        // libpng's simplified API returns errors even for truncated PNGs.
        png_image png{};
        png.version = PNG_IMAGE_VERSION;
        const auto cleanup = std::unique_ptr<png_image, decltype(&png_image_free)>(&png, png_image_free);
        if (!png_image_begin_read_from_file(&png, path.c_str()))
            throw PointCloudError{"Invalid PNG header"};
        checkSize(png.width, png.height);
        photo.width = png.width;
        photo.height = png.height;
        photo.channels = 4;
        png.format = PNG_FORMAT_RGBA;
        photo.pixels.resize(PNG_IMAGE_SIZE(png));
        if (!png_image_finish_read(&png, nullptr, photo.pixels.data(), 0, nullptr))
            throw PointCloudError{"Cannot decode PNG"};
    }
    return photo;
}

struct SiftSettings {
    int maxSide;
    features::EDESCRIBER_PRESET preset;
};

SiftSettings settingsFor(ReconstructionQuality quality) {
    switch (quality) {
        case ReconstructionQuality::Normal: return {1280, features::NORMAL_PRESET};
        case ReconstructionQuality::High:  return {2048, features::HIGH_PRESET};
        case ReconstructionQuality::Ultra: return {2048, features::ULTRA_PRESET};
    }
    throw PointCloudError{"Unknown reconstruction quality"};
}

struct Reconstruction {
    const int maxSide;
    sfm::SfM_Data scene;
    std::shared_ptr<sfm::Features_Provider> features = std::make_shared<sfm::Features_Provider>();
    sfm::Matches_Provider matches;
    std::vector<std::vector<Color>> colors;
    struct PreviousView {
        IndexT id;
        std::unique_ptr<features::Regions> regions;
        std::unique_ptr<matching::RegionsMatcher> matcher;
    };
    std::deque<PreviousView> recent;
    features::SIFT_Image_describer sift;

    explicit Reconstruction(SiftSettings settings) : maxSide(settings.maxSide) {
        if (!sift.Set_configuration_preset(settings.preset))
            throw PointCloudError{"Cannot configure SIFT for this reconstruction quality"};
    }

    void add(const fs::path& name, const Photo& photo) {
        const IndexT id = scene.views.size();
        const int longest = std::max(photo.width, photo.height);
        const double scale = std::max(1.0, double(longest) / maxSide);
        const int w = int(photo.width / scale), h = int(photo.height / scale);
        if (std::min(w, h) < 64) throw PointCloudError{"Image too narrow for SIFT"};
        image::Image<uint8_t> gray(w, h, false);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const auto c = photo.color(int(x * scale), int(y * scale));
                gray(y, x) = (77 * c[0] + 150 * c[1] + 29 * c[2]) >> 8;
            }
        }

        const double focal = photo.focal35 > 0
            ? photo.focal35 * std::hypot(w, h) / std::hypot(36., 24.)
            : 1.1 * std::max(w, h);
        scene.views[id] = std::make_shared<sfm::View>(name.string(), id, id, id, w, h);
        scene.intrinsics[id] = std::make_shared<cameras::Pinhole_Intrinsic_Radial_K1>(
            w, h, focal, w / 2., h / 2., 0.);

        auto regions = sift.Describe(gray);
        auto& positions = features->feats_per_view[id];
        positions = regions->GetRegionsPositions();
        // Keep only the colors at keypoints so we never need to decode the photos again.
        auto& samples = colors.emplace_back();
        samples.reserve(positions.size());
        for (const auto& point : positions) {
            samples.push_back(photo.color(std::clamp(int(point.x() * scale), 0, photo.width - 1),
                                          std::clamp(int(point.y() * scale), 0, photo.height - 1)));
        }

        matchNeighbors(id, std::move(regions));
    }

    void matchNeighbors(IndexT id, std::unique_ptr<features::Regions> regions) {
        while (!recent.empty() && id - recent.front().id > neighbors) recent.pop_front();
        if (regions->RegionCount() < minMatches) return;

        for (auto& previous : recent) {
            // Build each search index only once, then reuse it for the next five views.
            if (!previous.matcher) {
                previous.matcher = matching::RegionMatcherFactory(matching::HNSW_L2, *previous.regions);
                if (!previous.matcher) throw PointCloudError{"Cannot initialize feature matching"};
            }
            const Pair pair{previous.id, id};
            matching::IndMatches candidates, inliers;
            previous.matcher->MatchDistanceRatio(0.8f, *regions, candidates);
            if (candidates.size() >= minMatches &&
                matching_image_collection::GeometricFilter_FMatrix_AC(4.0).Robust_estimation(
                    &scene, features, pair, candidates, inliers)) {
                matches.pairWise_matches_.emplace(pair, std::move(inliers));
            }
        }
        recent.push_back({id, std::move(regions), nullptr});
    }

    void save(const fs::path& workspace) {
        if (matches.pairWise_matches_.empty())
            throw PointCloudError{"No geometrically consistent matches between photos"};
        recent.clear();
        sfm::GroupSharedIntrinsics(scene);
        sfm::SequentialSfMReconstructionEngine engine(scene, workspace.string());
        engine.SetFeaturesProvider(features.get());
        engine.SetMatchesProvider(&matches);
        if (!engine.Process() || engine.Get_SfM_Data().GetLandmarks().empty())
            throw PointCloudError{"No 3D points reconstructed. Check overlap and camera motion"};

        writePly(workspace / outputName, engine.Get_SfM_Data().GetLandmarks());
    }

    void writePly(const fs::path& path, const sfm::Landmarks& landmarks) const {
        static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && sizeof(float) == 4);
        std::ofstream out;
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out.open(path, std::ios::binary);
        out << ply::prefix << landmarks.size() << ply::suffix;
        for (const auto& [id, point] : landmarks) {
            const auto xyz = point.X.cast<float>().eval();
            if (!xyz.allFinite() || point.obs.empty()) throw PointCloudError{"Invalid landmark"};
            const auto& [view, observation] = *point.obs.begin();
            const auto& rgba = colors.at(view).at(observation.id_feat);
            out.write(reinterpret_cast<const char*>(xyz.data()), 3 * sizeof(float));
            out.write(reinterpret_cast<const char*>(rgba.data()), rgba.size());
        }
        out.close();
    }
};
} // namespace

void generatePointCloud(int directoryFd, ReconstructionQuality quality) {
    const auto settings = settingsFor(quality);
    // VLFeat's SIFT describer initializes and tears down process-wide state.
    static std::mutex mutex;
    const std::lock_guard lock(mutex);
    const auto folder = descriptorPath(directoryFd);
    std::vector<fs::path> photos;
    for (const auto& entry : fs::directory_iterator(folder)) {
        const auto name = entry.path().filename();
        const auto format = image::GetFormat(name.c_str());
        if ((format == image::Jpg || format == image::Png) && fs::is_regular_file(entry.symlink_status()))
            photos.push_back(name);
    }
    if (photos.size() < 2) throw PointCloudError{"Need at least two JPEG or PNG photos"};
    std::sort(photos.begin(), photos.end());

    Workspace workspace(folder);
    Reconstruction reconstruction(settings);
    for (const auto& name : photos) reconstruction.add(name, readPhoto(directoryFd, name));
    reconstruction.save(workspace.path);
    // Same-filesystem rename publishes only a complete file, including on repeated runs.
    fs::rename(workspace.path / outputName, folder / outputName);
}
