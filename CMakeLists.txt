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
    set(SAFERC_TEST_INCLUDE_DIR ${CMAKE_SOURCE_DIR}/tests)

    add_executable(saferc_config_tests tests/config_tests.cpp)
    add_executable(saferc_ingest_tests tests/ingest_tests.cpp)
    add_executable(saferc_diagnostics_tests tests/diagnostics_tests.cpp)
    add_executable(saferc_replay_tests tests/replay_tests.cpp)

    foreach(target IN ITEMS
            saferc_config_tests
            saferc_ingest_tests
            saferc_diagnostics_tests
            saferc_replay_tests)
        target_link_libraries(${target} PRIVATE saferc_core)
        target_include_directories(${target} PRIVATE ${SAFERC_TEST_INCLUDE_DIR})
    endforeach()

    add_test(NAME saferc.unit.config.default-load COMMAND saferc_config_tests --case default-load)
    add_test(NAME saferc.unit.config.missing-file COMMAND saferc_config_tests --case missing-file)
    add_test(NAME saferc.unit.config.invalid-iterations COMMAND saferc_config_tests --case invalid-iterations)
    add_test(NAME saferc.unit.config.invalid-max-bytes COMMAND saferc_config_tests --case invalid-max-bytes)
    add_test(NAME saferc.unit.config.negative-max-bytes COMMAND saferc_config_tests --case negative-max-bytes)

    add_test(NAME saferc.unit.ingest.canonical-structured COMMAND saferc_ingest_tests --case canonical-structured)
    add_test(NAME saferc.unit.ingest.empty-message COMMAND saferc_ingest_tests --case empty-message)
    add_test(NAME saferc.unit.ingest.max-boundary COMMAND saferc_ingest_tests --case max-boundary)
    add_test(NAME saferc.unit.ingest.oversized COMMAND saferc_ingest_tests --case oversized)
    add_test(NAME saferc.unit.ingest.binary COMMAND saferc_ingest_tests --case binary)
    add_test(NAME saferc.unit.ingest.delimiter-warning COMMAND saferc_ingest_tests --case delimiter-warning)

    add_test(NAME saferc.unit.diagnostics.smoke-session-metrics COMMAND saferc_diagnostics_tests --case smoke-session-metrics)
    add_test(NAME saferc.unit.diagnostics.runtime-bundle-written COMMAND saferc_diagnostics_tests --case runtime-bundle-written)
    add_test(NAME saferc.unit.diagnostics.runtime-bundle-fields COMMAND saferc_diagnostics_tests --case runtime-bundle-fields)
    add_test(NAME saferc.unit.diagnostics.benchmark-json-written COMMAND saferc_diagnostics_tests --case benchmark-json-written)

    add_test(NAME saferc.unit.replay.manifest-loads COMMAND saferc_replay_tests --case manifest-loads)
    add_test(NAME saferc.unit.replay.message-json COMMAND saferc_replay_tests --case message-json)
    add_test(NAME saferc.unit.replay.message-text COMMAND saferc_replay_tests --case message-text)
    add_test(NAME saferc.unit.replay.delimiter-dense COMMAND saferc_replay_tests --case delimiter-dense)
    add_test(NAME saferc.unit.replay.oversized-message COMMAND saferc_replay_tests --case oversized-message)
    add_test(NAME saferc.unit.replay.full-corpus COMMAND saferc_replay_tests --case full-corpus)
endif()

if(SAFERC_ENABLE_FUZZ)
    add_executable(saferc_adversarial_smoke fuzz/adversarial_smoke.cpp)
    target_link_libraries(saferc_adversarial_smoke PRIVATE saferc_core)
    target_include_directories(saferc_adversarial_smoke PRIVATE ${CMAKE_SOURCE_DIR}/tests)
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
