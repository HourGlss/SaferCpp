cmake_minimum_required(VERSION 3.24)

project(SaferCpp VERSION 0.1.0 LANGUAGES CXX)

include(CTest)

option(SAFERC_ENABLE_TESTS "Build unit and integration tests" ON)
option(SAFERC_ENABLE_FUZZ "Build adversarial smoke executable" ON)
option(SAFERC_ENABLE_BENCH "Build benchmark executable" ON)
option(SAFERC_ENABLE_COVERAGE_AUTO "Enable source-based coverage when supported" ON)
option(SAFERC_ENABLE_SANITIZERS "Enable deep-check sanitizers" OFF)
option(SAFERC_ENABLE_TSAN "Enable ThreadSanitizer instead of ASan/UBSan" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${config}" config_upper)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${config_upper} ${CMAKE_BINARY_DIR}/bin)
endforeach()

if(MSVC)
    add_compile_options(/W4 /permissive- /EHsc)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(SAFERC_COVERAGE_SUPPORTED OFF)
if(SAFERC_ENABLE_COVERAGE_AUTO AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate -fcoverage-mapping)
    set(SAFERC_COVERAGE_SUPPORTED ON)
endif()

set(SAFERC_SANITIZER_LABEL "none")
if(SAFERC_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    if(SAFERC_ENABLE_TSAN)
        set(SAFERC_SANITIZER_FLAGS -fsanitize=thread)
        set(SAFERC_SANITIZER_LABEL "thread")
    else()
        set(SAFERC_SANITIZER_FLAGS -fsanitize=address -fsanitize=undefined)
        set(SAFERC_SANITIZER_LABEL "address,undefined")
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
            list(APPEND SAFERC_SANITIZER_FLAGS -fsanitize=leak)
            set(SAFERC_SANITIZER_LABEL "address,undefined,leak")
        endif()
    endif()
    add_compile_options(${SAFERC_SANITIZER_FLAGS} -fno-omit-frame-pointer)
    add_link_options(${SAFERC_SANITIZER_FLAGS} -fno-omit-frame-pointer)
endif()

configure_file(
    ${CMAKE_SOURCE_DIR}/cmake/build-info.txt.in
    ${CMAKE_BINARY_DIR}/build-info.txt
    @ONLY
)

add_library(
    saferc_core
    src/config.cpp
    src/diagnostics.cpp
    src/ingest.cpp
)

target_include_directories(saferc_core PUBLIC ${CMAKE_SOURCE_DIR}/include)
target_compile_definitions(saferc_core PUBLIC SAFERC_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

if(WIN32)
    target_link_libraries(saferc_core PUBLIC Psapi)
endif()

add_executable(src_smoke_cli src/main.cpp)
target_link_libraries(src_smoke_cli PRIVATE saferc_core)
set_target_properties(src_smoke_cli PROPERTIES OUTPUT_NAME saferc_cli)

if(BUILD_TESTING AND SAFERC_ENABLE_TESTS)
    add_executable(saferc_tests tests/runtime_tests.cpp)
    target_link_libraries(saferc_tests PRIVATE saferc_core)
    add_test(NAME saferc.unit COMMAND saferc_tests)
endif()

if(SAFERC_ENABLE_FUZZ)
    add_executable(saferc_adversarial_smoke fuzz/adversarial_smoke.cpp)
    target_link_libraries(saferc_adversarial_smoke PRIVATE saferc_core)
    add_test(
        NAME saferc.adversarial
        COMMAND saferc_adversarial_smoke --corpus ${CMAKE_SOURCE_DIR}/fuzz/corpus
    )
endif()

if(SAFERC_ENABLE_BENCH)
    add_executable(saferc_bench bench/smoke_benchmark.cpp)
    target_link_libraries(saferc_bench PRIVATE saferc_core)
endif()

add_executable(quality_reporter tools/quality_reporter.cpp)

install(TARGETS src_smoke_cli RUNTIME DESTINATION bin)
install(DIRECTORY config DESTINATION .)
install(FILES README.md DESTINATION .)

set(CPACK_PACKAGE_NAME "SaferCpp")
set(CPACK_PACKAGE_VENDOR "HourGlss")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "C++20 quality-governance template")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_GENERATOR "ZIP;TGZ")
include(CPack)
