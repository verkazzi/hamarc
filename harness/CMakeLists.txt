cmake_minimum_required(VERSION 3.22)

project(hamarc_harness LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Код лабы. Корневой CMakeLists.txt репозитория сюда специально не
# подключается: он тянет собственные тесты лабы и навязывает санитайзеры всем
# целям. Своего CMakeLists.txt у lib/ нет, поэтому цели собираются здесь.
set(HAMARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.."
    CACHE PATH "Путь к репозиторию лабы (каталог с lib/ и bin/)")
get_filename_component(HAMARC_DIR_ABS "${HAMARC_DIR}" ABSOLUTE
                       BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT EXISTS "${HAMARC_DIR_ABS}/lib/hamming.cpp")
  message(FATAL_ERROR
          "Не нашёл lib/hamming.cpp в HAMARC_DIR=${HAMARC_DIR_ABS}")
endif()
set(LAB "${HAMARC_DIR_ABS}")

# По одной библиотеке на файл лабы: тест, который подключает файл директивой
# #include, линкует только соседние библиотеки, но не свою собственную.
add_library(lab_hamming STATIC "${LAB}/lib/hamming.cpp")
add_library(lab_storage STATIC "${LAB}/lib/storage.cpp")
add_library(lab_parser STATIC "${LAB}/lib/parser.cpp")
add_library(lab_core STATIC "${LAB}/lib/core_logic.cpp")
foreach(target lab_hamming lab_storage lab_parser lab_core)
  target_include_directories(${target} PUBLIC "${LAB}/lib")
endforeach()

add_executable(hamarc "${LAB}/bin/main.cpp")
target_link_libraries(hamarc PRIVATE lab_core lab_storage lab_hamming lab_parser)

include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/releases/download/v1.16.0/googletest-1.16.0.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP ON
  FIND_PACKAGE_ARGS NAMES GTest
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

set(HARNESS_COMMON src/test_main.cpp src/reference.cpp src/support.cpp)

# Слой 0: тесты внутренних функций. Файл лабы подключается в тестовую единицу
# трансляции директивой #include — так видны и помощники, которых нет в
# заголовке, и константы с внутренним связыванием. Поэтому на каждый .cpp лабы
# заведена своя программа: два подключённых файла в одной единице трансляции
# столкнулись бы, а библиотеку с тем же файлом линковать нельзя — получились бы
# дублирующиеся символы.
function(add_probe name probe_source)
  add_executable(${name} src/${probe_source} ${HARNESS_COMMON})
  target_include_directories(${name} PRIVATE src "${LAB}/lib")
  target_link_libraries(${name} PRIVATE GTest::gtest ${ARGN})
endfunction()

add_probe(probe_hamming p_hamming.cpp)
add_probe(probe_storage p_storage.cpp lab_hamming)
add_probe(probe_parser p_parser.cpp)
add_probe(probe_core p_core_logic.cpp lab_storage lab_hamming)

add_executable(
  hamarc_unit
  ${HARNESS_COMMON}
  src/l1_hamming_test.cpp
  src/l2_storage_test.cpp
  src/l3_parser_test.cpp
  src/l4_core_test.cpp
)
target_include_directories(hamarc_unit PRIVATE src)
target_link_libraries(hamarc_unit
                      PRIVATE GTest::gtest lab_core lab_storage lab_hamming
                              lab_parser)

add_executable(hamarc_cli ${HARNESS_COMMON} src/l5_cli_test.cpp)
target_include_directories(hamarc_cli PRIVATE src)
target_link_libraries(hamarc_cli PRIVATE GTest::gtest)
target_compile_definitions(hamarc_cli PRIVATE HAMARC_EXE="$<TARGET_FILE:hamarc>")
add_dependencies(hamarc_cli hamarc)

enable_testing()
include(GoogleTest)
# Порядок вызовов задаёт порядок тестов в ctest: сначала отдельные функции
# (слой L0), потом их сборка. Вместе с --stop-on-failure это и значит
# «остановиться на самом нижнем сломанном уровне».
# PRE_TEST: список тестов собирается в момент ctest, а не на сборке — иначе
# сборка падает, если бинарник не запускается.
gtest_discover_tests(probe_hamming DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "L0;hamming")
gtest_discover_tests(probe_storage DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "L0;storage")
gtest_discover_tests(probe_parser DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "L0;parser")
gtest_discover_tests(probe_core DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "L0;core")
gtest_discover_tests(hamarc_unit DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "unit")
gtest_discover_tests(hamarc_cli DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "cli")
