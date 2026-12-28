set(CERES_VERSION "2.2.0")
FetchContent_Declare(
    Ceres2
    GIT_REPOSITORY  https://github.com/ceres-solver/ceres-solver.git
    GIT_TAG         "${CERES_VERSION}"
    GIT_SHALLOW     TRUE
)

# Use Eigen's sparse solvers and bundled miniglog on Android.
set(MINIGLOG ON)
set(GFLAGS OFF)
set(SUITESPARSE OFF)
set(LAPACK OFF)
set(USE_CUDA OFF)
set(BUILD_TESTING OFF)
set(BUILD_EXAMPLES OFF)
set(BUILD_BENCHMARKS OFF)
set(PROVIDE_UNINSTALL_TARGET OFF)

FetchContent_MakeAvailable(Ceres2)
set(CERES_LIBRARIES Ceres::ceres)
