cmake_minimum_required(VERSION 3.22.1)
project(don_android LANGUAGES CXX)

add_library(don_android SHARED native-lib.cpp)
target_compile_features(don_android PRIVATE cxx_std_17)
target_compile_options(don_android PRIVATE -Wall -Wextra -Werror)
target_link_libraries(don_android PRIVATE android log)
