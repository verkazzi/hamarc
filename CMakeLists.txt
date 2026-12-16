cmake_minimum_required(VERSION 3.24)

project(HamArc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(
    -fsanitize=address,undefined
    -fno-sanitize-recover=all
    -fno-omit-frame-pointer
    -g
)

add_link_options(-fsanitize=address,undefined)

add_subdirectory(bin)

enable_testing()
add_subdirectory(tests)