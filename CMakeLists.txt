cmake_minimum_required(VERSION 3.21)

project(ThornHTTP
    VERSION 0.1.0
    DESCRIPTION "Portable C99 HTTP/1.1 client library built on ThornLib"
    HOMEPAGE_URL "https://github.com/GuildedThorn/ThornHTTP"
    LANGUAGES C
)

include(GNUInstallDirs)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(ThornHTTPWarnings)
include(ThornHTTPSanitizers)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(THORNHTTP_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(THORNHTTP_BUILD_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})
option(THORNHTTP_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(THORNHTTP_ENABLE_SANITIZERS "Build with AddressSanitizer and UBSan" OFF)
option(THORNHTTP_INSTALL "Generate install and CMake package rules" ${PROJECT_IS_TOP_LEVEL})
option(THORNHTTP_INSTALL_PKGCONFIG "Install a pkg-config file" ON)

# ---------------------------------------------------------------------------
# ThornLib dependency
#
# Resolved by CMake, never by a hardcoded filesystem path:
#   1. A consuming superproject already provided the Thorn::thorn target.
#   2. find_package(ThornLib 0.1) from the standard search prefixes.
#   3. Build from source at the published Git tag via FetchContent.
#
# Override the source location/revision only through the environment or the
# Nix input (for example `--override-input thornlib path:../ThornLib`); the
# project files themselves stay path-free.
# ---------------------------------------------------------------------------
if(NOT TARGET Thorn::thorn)
    find_package(ThornLib 0.1 QUIET)
endif()

if(NOT TARGET Thorn::thorn)
    include(FetchContent)

    # The exported thornhttp target links Thorn::thorn, so a source-built
    # ThornLib must emit its own install rules when ThornHTTP is installed.
    if(THORNHTTP_INSTALL)
        set(THORN_INSTALL ON CACHE BOOL "Install ThornLib" FORCE)
    endif()

    FetchContent_Declare(ThornLib
        GIT_REPOSITORY https://github.com/GuildedThorn/ThornLib.git
        GIT_TAG        v0.1.0)
    FetchContent_MakeAvailable(ThornLib)
endif()

# ---------------------------------------------------------------------------
# Generated headers
# ---------------------------------------------------------------------------
set(THORNHTTP_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/include")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/include/thornhttp/version.h.in"
    "${THORNHTTP_GENERATED_INCLUDE_DIR}/thornhttp/version.h"
    @ONLY
)

# ---------------------------------------------------------------------------
# Library
# ---------------------------------------------------------------------------
set(THORNHTTP_SOURCES
    src/client.c
    src/headers.c
    src/parser.c
    src/request.c
    src/response.c
    src/status.c
    src/url.c
    src/util.c
    src/version.c
)

add_library(thornhttp ${THORNHTTP_SOURCES})
add_library(ThornHTTP::thornhttp ALIAS thornhttp)

target_compile_features(thornhttp PUBLIC c_std_99)

set_target_properties(thornhttp PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO
    C_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME thornhttp
)

target_include_directories(thornhttp
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<BUILD_INTERFACE:${THORNHTTP_GENERATED_INCLUDE_DIR}>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(thornhttp PUBLIC Thorn::thorn)

if(WIN32)
    target_link_libraries(thornhttp PUBLIC ws2_32)
endif()

if(BUILD_SHARED_LIBS)
    target_compile_definitions(thornhttp PRIVATE THORNHTTP_BUILDING_LIBRARY)
else()
    target_compile_definitions(thornhttp PUBLIC THORNHTTP_STATIC_DEFINE)
endif()

thornhttp_set_warnings(thornhttp)
if(THORNHTTP_ENABLE_SANITIZERS)
    thornhttp_enable_sanitizers(thornhttp)
endif()

# ---------------------------------------------------------------------------
# Tests and examples
# ---------------------------------------------------------------------------
if(THORNHTTP_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(THORNHTTP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ---------------------------------------------------------------------------
# Installation
# ---------------------------------------------------------------------------
if(THORNHTTP_INSTALL)
    include(CMakePackageConfigHelpers)

    install(TARGETS thornhttp
        EXPORT ${PROJECT_NAME}Targets
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )

    install(DIRECTORY "${THORNHTTP_GENERATED_INCLUDE_DIR}/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h"
    )

    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h"
    )

    set(THORNHTTP_CMAKE_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}")

    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/${PROJECT_NAME}Config.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
        INSTALL_DESTINATION "${THORNHTTP_CMAKE_INSTALL_DIR}"
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )

    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
        DESTINATION "${THORNHTTP_CMAKE_INSTALL_DIR}"
    )

    install(EXPORT ${PROJECT_NAME}Targets
        NAMESPACE ThornHTTP::
        DESTINATION "${THORNHTTP_CMAKE_INSTALL_DIR}"
    )

    if(THORNHTTP_INSTALL_PKGCONFIG)
        configure_file(
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/thornhttp.pc.in"
            "${CMAKE_CURRENT_BINARY_DIR}/thornhttp.pc"
            @ONLY
        )

        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/thornhttp.pc"
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig"
        )
    endif()
endif()
