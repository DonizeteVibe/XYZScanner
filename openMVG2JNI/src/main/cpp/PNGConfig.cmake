set(PNG_VERSION_STRING "1.6.59")
FetchContent_Declare(
    PNG
    GIT_REPOSITORY  https://github.com/pnggroup/libpng.git
    GIT_TAG         "v${PNG_VERSION_STRING}"
    GIT_SHALLOW     TRUE
    OVERRIDE_FIND_PACKAGE
)

block()
    set(PNG_SHARED OFF)
    set(PNG_STATIC ON)
    set(PNG_TESTS OFF)
    set(PNG_TOOLS OFF)
    # Keep only the modern PNGTargets export for OpenMVG's dependency on png_static.
    set(SKIP_INSTALL_EXPORT ON)
    if(ANDROID_ABI MATCHES "^arm")
        set(PNG_ARM_NEON "on" CACHE STRING "" FORCE)
    endif()
    FetchContent_MakeAvailable(PNG)
endblock()

set(PNG_LIBRARIES png_static)
