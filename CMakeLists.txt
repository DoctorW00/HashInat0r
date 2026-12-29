cmake_minimum_required(VERSION 3.19)
project(HashInat0r LANGUAGES C CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

set(APP_ICON_RESOURCE "")
if(WIN32)
    set(APP_ICON_RESOURCE appicon.rc)
elseif(APPLE)
    set(MACOSX_BUNDLE_ICON_FILE icon.icns)
    set(APP_ICON_MACOS "${CMAKE_CURRENT_SOURCE_DIR}/icon.icns")
    set_source_files_properties(${APP_ICON_MACOS} PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources"
    )
    set(APP_ICON_RESOURCE ${APP_ICON_MACOS})
endif()

qt_add_executable(HashInat0r
    WIN32 MACOSX_BUNDLE
    main.cpp
    hashinat0r.cpp
    hashinat0r.h
    hashinat0r.ui
    checksums/checksumjob.h
    checksums/checksumjob.cpp
    checksums/checksumworker.h
    checksums/checksumworker.cpp
    checksums/blake3/blake3.c
    checksums/blake3/blake3_dispatch.c
    checksums/blake3/blake3_portable.c
    checksums/xxhash/xxhash.c
    resources.qrc
    ${APP_ICON_RESOURCE}
)

target_compile_definitions(HashInat0r PRIVATE
    BLAKE3_NO_SSE2
    BLAKE3_NO_SSE41
    BLAKE3_NO_AVX2
    BLAKE3_NO_AVX512
)

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
    target_sources(HashInat0r PRIVATE checksums/blake3/blake3_neon.c)
else()
    target_compile_definitions(HashInat0r PRIVATE BLAKE3_USE_NEON=0)
endif()

target_link_libraries(HashInat0r PRIVATE
    Qt::Core
    Qt::Widgets
)

include(GNUInstallDirs)

install(TARGETS HashInat0r
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

if(NOT LINUX)
    qt_generate_deploy_app_script(
        TARGET HashInat0r
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${deploy_script})
endif()
