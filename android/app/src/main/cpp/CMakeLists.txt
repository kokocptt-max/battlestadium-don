cmake_minimum_required(VERSION 3.22.1)
project(don_android LANGUAGES CXX)

add_library(don_android SHARED native-lib.cpp)
target_compile_features(don_android PRIVATE cxx_std_17)
target_compile_options(don_android PRIVATE -Wall -Wextra -Werror)
target_link_libraries(don_android PRIVATE android log dl)

# The interpreter remains a separate ARM64-only library. It is linked into the
# APK only when the CI/local build explicitly provides the pinned PCSX2 source.
option(DON_ANDROID_WITH_VU_INTERPRETER "Build and package the ARM64 PCSX2 VU interpreter" OFF)
if(DON_ANDROID_WITH_VU_INTERPRETER)
    if(NOT DON_PCSX2_SOURCE_DIR)
        message(FATAL_ERROR "DON_ANDROID_WITH_VU_INTERPRETER requires DON_PCSX2_SOURCE_DIR")
    endif()
    add_subdirectory(
        "${CMAKE_CURRENT_LIST_DIR}/../../../../../src/vubridge/android"
        "${CMAKE_CURRENT_BINARY_DIR}/don_vu_interpreter"
    )
    target_link_libraries(don_android PRIVATE don_vu_interpreter)
    target_compile_definitions(don_android PRIVATE DON_HAS_VU_INTERPRETER=1)
endif()
