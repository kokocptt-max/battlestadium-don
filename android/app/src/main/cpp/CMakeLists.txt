cmake_minimum_required(VERSION 3.22.1)
project(don_android_smoke LANGUAGES CXX)

add_library(don_android_smoke SHARED native-lib.cpp)

target_compile_features(don_android_smoke PRIVATE cxx_std_17)
target_compile_options(don_android_smoke PRIVATE -Wall -Wextra -Werror)
