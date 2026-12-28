FetchContent_Declare(
    OpenMVG
    GIT_REPOSITORY          https://github.com/DonizeteVida/openMVG.git
    GIT_TAG                 patch5
    GIT_SHALLOW             TRUE
    GIT_SUBMODULES_RECURSE  TRUE
)

FetchContent_Populate(OpenMVG)

# Disable unnecessary components
set(OpenMVG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(OpenMVG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(OpenMVG_BUILD_SOFTWARES OFF CACHE BOOL "" FORCE)
set(OpenMVG_BUILD_GUI_SOFTWARES OFF CACHE BOOL "" FORCE)
set(OpenMVG_BUILD_DOC OFF CACHE BOOL "" FORCE)
set(OpenMVG_USE_RERUN OFF CACHE BOOL "" FORCE)

# Configure bundled Eigen
set(OpenMVG_USE_INTERNAL_EIGEN ON CACHE BOOL "" FORCE)
set(EIGEN_DIR "${openmvg_SOURCE_DIR}/src/third_party/eigen"
    CACHE PATH "" FORCE)

# Configure bundled Lemon
set(OpenMVG_USE_INTERNAL_LEMON ON CACHE BOOL "" FORCE)
set(LEMON_DIR "${openmvg_SOURCE_DIR}/src/third_party/lemon"
        CACHE PATH "" FORCE)

# Configure OpenMVG
add_compile_options(-Wno-error=format-security)
add_subdirectory(
    "${openmvg_SOURCE_DIR}/src"
    "${openmvg_BINARY_DIR}")
