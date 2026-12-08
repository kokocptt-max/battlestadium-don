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
