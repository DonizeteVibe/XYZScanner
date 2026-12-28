set(EIGEN_VERSION "5.0.1")
FetchContent_Declare(
    Eigen5
    GIT_REPOSITORY  https://gitlab.com/libeigen/eigen.git
    GIT_TAG         "${EIGEN_VERSION}"
    GIT_SHALLOW     TRUE
)

set(EIGEN_BUILD_CMAKE_PACKAGE ON)
set(EIGEN_PRERELEASE_VERSION "")
FetchContent_MakeAvailable(Eigen5)

# Ceres treats Eigen 3.3 as a minimum. Eigen's own version check requires a 3.3.x match.
set(Eigen3_DIR "${eigen5_BINARY_DIR}/ceres")
configure_file(
    "${eigen5_BINARY_DIR}/Eigen3Config.cmake"
    "${Eigen3_DIR}/Eigen3Config.cmake" COPYONLY)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${Eigen3_DIR}/Eigen3ConfigVersion.cmake"
    VERSION "${EIGEN_VERSION}"
    COMPATIBILITY AnyNewerVersion
    ARCH_INDEPENDENT)
