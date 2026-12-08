# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
project(don_vu_android_interpreter LANGUAGES CXX)

if(NOT ANDROID OR NOT ANDROID_ABI STREQUAL "arm64-v8a")
  message(FATAL_ERROR "This target is only for Android arm64-v8a")
endif()

set(DON_PCSX2_SOURCE_DIR "" CACHE PATH "Pinned PCSX2 v2.8.2 source tree")
if(NOT EXISTS "${DON_PCSX2_SOURCE_DIR}/pcsx2/VU1microInterp.cpp")
  message(FATAL_ERROR "DON_PCSX2_SOURCE_DIR must point to the pinned PCSX2 source tree")
endif()

set(P2 "${DON_PCSX2_SOURCE_DIR}")
set(P2SRC "${P2}/pcsx2")
set(P3 "${P2}/3rdparty")
set(VU_PREFIX "${CMAKE_CURRENT_LIST_DIR}/don_vu_interpreter_prefix.h")

add_library(don_vu_interpreter_objects OBJECT
  "${P2SRC}/VUops.cpp"
  "${P2SRC}/VUflags.cpp"
  "${P2SRC}/VU1microInterp.cpp"
  "${P2SRC}/VU0microInterp.cpp"
)
target_compile_features(don_vu_interpreter_objects PRIVATE cxx_std_20)
target_compile_definitions(don_vu_interpreter_objects PRIVATE
  __POSIX__
  FMT_USE_EXCEPTIONS=0
  FMT_USE_RTTI=0
)
target_compile_options(don_vu_interpreter_objects PRIVATE
  -fno-exceptions
  -fno-rtti
  -fno-strict-aliasing
  -ffp-contract=off
  -w
  "-include" "${VU_PREFIX}"
)
target_include_directories(don_vu_interpreter_objects SYSTEM PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/.."
  "${CMAKE_CURRENT_LIST_DIR}/../shim"
  "${P2SRC}"
  "${P2}"
  "${P3}/include"
  "${P3}/fmt/include"
  "${P3}/fast_float/include"
)

# ARM64-only API wrapper and reduced interpreter shims; desktop libdon_vu is untouched.
set(DON_COMMON_SRCS
  "${P2}/common/AlignedMalloc.cpp"
  "${P2}/common/Assertions.cpp"
  "${P2}/common/Console.cpp"
  "${P2}/common/Error.cpp"
  "${P2}/common/FileSystem.cpp"
  "${P2}/common/Perf.cpp"
  "${P2}/common/StringUtil.cpp"
  "${P2}/common/SmallString.cpp"
  "${P2}/common/Timer.cpp"
  "${P3}/fmt/src/format.cc"
)
# Android bionic exposes lockf() when the XSI feature-test level is enabled.
set_source_files_properties("${P2}/common/FileSystem.cpp" PROPERTIES COMPILE_DEFINITIONS "_XOPEN_SOURCE=700")

add_library(don_vu_interpreter SHARED
  "${CMAKE_CURRENT_LIST_DIR}/../don_vu_interpreter.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/don_vu_interpreter_shims.cpp"
  ${DON_COMMON_SRCS}
  $<TARGET_OBJECTS:don_vu_interpreter_objects>
)
target_compile_features(don_vu_interpreter PRIVATE cxx_std_20)
target_compile_definitions(don_vu_interpreter PRIVATE __POSIX__ FMT_USE_EXCEPTIONS=0 FMT_USE_RTTI=0)
target_compile_options(don_vu_interpreter PRIVATE -fno-exceptions -fno-rtti -fno-strict-aliasing -ffp-contract=off "-include" "${VU_PREFIX}")
target_include_directories(don_vu_interpreter SYSTEM PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/.."
  "${CMAKE_CURRENT_LIST_DIR}/../shim"
  "${P2SRC}" "${P2}" "${P3}/include" "${P3}/fmt/include" "${P3}/fast_float/include"
)
target_link_libraries(don_vu_interpreter PRIVATE log android)
set_target_properties(don_vu_interpreter PROPERTIES OUTPUT_NAME don_vu_interpreter)
