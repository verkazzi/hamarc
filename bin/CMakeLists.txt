add_executable(
    hamarc
    main.cpp
    ${CMAKE_SOURCE_DIR}/lib/parser.cpp
    ${CMAKE_SOURCE_DIR}/lib/core_logic.cpp
    ${CMAKE_SOURCE_DIR}/lib/hamming.cpp
    ${CMAKE_SOURCE_DIR}/lib/storage.cpp

)
target_compile_features(hamarc PRIVATE cxx_std_23)

target_include_directories(hamarc PRIVATE
    ${CMAKE_SOURCE_DIR}/lib
)