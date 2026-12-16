include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/releases/download/v1.16.0/googletest-1.16.0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    FIND_PACKAGE_ARGS NAMES GTest
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(
    hamarc_tests
    test_archiver.cpp
    test_hamming.cpp
    test_storage.cpp
    test_parser.cpp
    test_core_logic.cpp
    ${CMAKE_SOURCE_DIR}/lib/hamming.cpp
    ${CMAKE_SOURCE_DIR}/lib/storage.cpp
    ${CMAKE_SOURCE_DIR}/lib/parser.cpp
    ${CMAKE_SOURCE_DIR}/lib/core_logic.cpp
)
target_include_directories(
    hamarc_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/lib
)

add_dependencies(hamarc_tests hamarc)

target_link_libraries(
    hamarc_tests
    PRIVATE
        GTest::gtest_main
)

target_compile_definitions(
    hamarc_tests
    PRIVATE
        RESOURCES_DIR=\"${CMAKE_SOURCE_DIR}/tests/resources\"
        HAMARC_EXE_PATH=\"$<TARGET_FILE:hamarc>\"
)

include(GoogleTest)
gtest_discover_tests(hamarc_tests)
