# GLFW and GLM: use the parent project's target if it already has one, then an
# installed package (system, vcpkg, ...), and otherwise download a pinned release.
include(FetchContent)

find_package(OpenGL REQUIRED)

if(NOT TARGET glfw)
    # These only affect the downloaded copy. Wayland needs extra system packages,
    # so it is off unless requested with -DGLFW_BUILD_WAYLAND=ON.
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "Build support for Wayland")
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "Build the GLFW documentation")
    set(GLFW_INSTALL OFF CACHE BOOL "Generate installation target")

    FetchContent_Declare(glfw3
        URL https://github.com/glfw/glfw/archive/3.4.tar.gz
        URL_HASH SHA256=c038d34200234d071fae9345bc455e4a8f2f544ab60150765d7704e08f3dac01
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        FIND_PACKAGE_ARGS 3.3 CONFIG
    )
    FetchContent_MakeAvailable(glfw3)
endif()

if(NOT TARGET glm::glm)
    FetchContent_Declare(glm
        URL https://github.com/g-truc/glm/archive/1.0.3.tar.gz
        URL_HASH SHA256=6775e47231a446fd086d660ecc18bcd076531cfedd912fbd66e576b118607001
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        FIND_PACKAGE_ARGS CONFIG
    )
    FetchContent_MakeAvailable(glm)
endif()
