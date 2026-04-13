cmake_minimum_required(VERSION 3.24)

get_filename_component(QUALITY_SCRIPT_DIR "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)
if(NOT DEFINED QUALITY_SOURCE_ROOT)
    get_filename_component(QUALITY_SOURCE_ROOT "${QUALITY_SCRIPT_DIR}/.." ABSOLUTE)
endif()

if(NOT DEFINED QUALITY_NO_PROGRESS)
    set(QUALITY_NO_PROGRESS OFF)
endif()
if(NOT DEFINED QUALITY_DEEP_MODE)
    set(QUALITY_DEEP_MODE OFF)
endif()

set(QUALITY_REPORT_ROOT "${QUALITY_SOURCE_ROOT}/reports/latest")
set(QUALITY_RAW_DIR "${QUALITY_REPORT_ROOT}/raw")
set(QUALITY_RUNTIME_DIR "${QUALITY_REPORT_ROOT}/runtime")
set(QUALITY_BUILD_DIR "${QUALITY_SOURCE_ROOT}/build/default")
set(QUALITY_BUILD_CONFIGURATION "Debug")
set(QUALITY_EXE_SUFFIX "")
if(WIN32)
    set(QUALITY_EXE_SUFFIX ".exe")
endif()

function(write_placeholder stdout_path stderr_path message)
    file(WRITE "${stdout_path}" "")
    file(WRITE "${stderr_path}" "${message}\n")
endfunction()

function(run_capture result_var stdout_path stderr_path)
    execute_process(
        COMMAND ${ARGN}
        WORKING_DIRECTORY "${QUALITY_SOURCE_ROOT}"
        RESULT_VARIABLE _result
        OUTPUT_FILE "${stdout_path}"
        ERROR_FILE "${stderr_path}"
    )
    set(${result_var} "${_result}" PARENT_SCOPE)
endfunction()

function(write_fallback_report)
    file(WRITE
        "${QUALITY_REPORT_ROOT}/quality-report.json"
        "{\n"
        "  \"metadata\": {\n"
        "    \"project\": \"SaferCpp\",\n"
        "    \"source_root\": \"${QUALITY_SOURCE_ROOT}\"\n"
        "  },\n"
        "  \"overall\": {\n"
        "    \"status\": \"failed\",\n"
        "    \"score\": 0,\n"
        "    \"grade\": \"F\",\n"
        "    \"formula\": \"fallback report\",\n"
        "    \"summary\": \"quality_reporter could not be executed; inspect raw artifacts.\",\n"
        "    \"would_fail_gate\": true\n"
        "  },\n"
        "  \"quality_vector\": {\n"
        "    \"buildability\": 0,\n"
        "    \"static_correctness\": null,\n"
        "    \"dynamic_correctness\": null,\n"
        "    \"adversarial_robustness\": null,\n"
        "    \"performance\": null,\n"
        "    \"resource_efficiency\": null,\n"
        "    \"maintainability\": null,\n"
        "    \"security_and_supply_chain\": null,\n"
        "    \"documentation_and_explainability\": null,\n"
        "    \"operational_diagnosability\": null\n"
        "  },\n"
        "  \"lanes\": [\n"
        "    {\n"
        "      \"slug\": \"buildability\",\n"
        "      \"title\": \"Buildability\",\n"
        "      \"status\": \"failed\",\n"
        "      \"score\": 0,\n"
        "      \"grade\": \"F\",\n"
        "      \"formula\": \"fallback report\",\n"
        "      \"summary\": \"Report aggregation fell back to CMake because the native reporter was unavailable.\",\n"
        "      \"would_fail_gate\": true,\n"
        "      \"metrics\": {},\n"
        "      \"findings\": [\"Inspect reports/latest/raw/ for configure and build evidence.\"],\n"
        "      \"notes\": [\"quality_reporter did not build or run.\"],\n"
        "      \"artifacts\": {\n"
        "        \"configure stdout\": \"raw/cmake-configure-stdout.txt\",\n"
        "        \"build stdout\": \"raw/cmake-build-stdout.txt\"\n"
        "      }\n"
        "    }\n"
        "  ],\n"
        "  \"operator_summary\": {\n"
        "    \"overall_score\": 0,\n"
        "    \"overall_grade\": \"F\",\n"
        "    \"overall_status\": \"failed\",\n"
        "    \"would_fail_gate\": true,\n"
        "    \"weakest_lanes\": [\n"
        "      {\n"
        "        \"slug\": \"buildability\",\n"
        "        \"title\": \"Buildability\",\n"
        "        \"status\": \"failed\",\n"
        "        \"score\": 0,\n"
        "        \"grade\": \"F\",\n"
        "        \"summary\": \"Report aggregation fell back to CMake because the native reporter was unavailable.\"\n"
        "      }\n"
        "    ],\n"
        "    \"top_hotspots\": [],\n"
        "    \"test_counts\": {\n"
        "      \"tests\": 0,\n"
        "      \"failures\": 0,\n"
        "      \"skipped\": 0\n"
        "    },\n"
        "    \"adversarial_evidence\": {\n"
        "      \"target_count\": 0,\n"
        "      \"corpus_file_count\": 0,\n"
        "      \"replay_case_count\": 0,\n"
        "      \"replay_case_pass_count\": 0,\n"
        "      \"generated_case_count\": 0,\n"
        "      \"executed_case_count\": 0,\n"
        "      \"reached_source_file_count\": 0,\n"
        "      \"reached_source_files\": []\n"
        "    },\n"
        "    \"degraded_lanes\": [\n"
        "      {\n"
        "        \"slug\": \"buildability\",\n"
        "        \"title\": \"Buildability\",\n"
        "        \"status\": \"failed\",\n"
        "        \"score\": 0,\n"
        "        \"summary\": \"Report aggregation fell back to CMake because the native reporter was unavailable.\"\n"
        "      }\n"
        "    ],\n"
        "    \"known_gaps\": [\n"
        "      {\n"
        "        \"slug\": \"reporting\",\n"
        "        \"title\": \"Native report generator unavailable\",\n"
        "        \"detail\": \"The canonical helper binary could not be executed; see raw artifacts.\"\n"
        "      }\n"
        "    ],\n"
        "    \"planned_deep_checks\": [],\n"
        "    \"tool_availability\": []\n"
        "  },\n"
        "  \"tool_availability\": [],\n"
        "  \"known_gaps\": [\n"
        "    {\n"
        "      \"slug\": \"reporting\",\n"
        "      \"title\": \"Native report generator unavailable\",\n"
        "      \"detail\": \"The canonical helper binary could not be executed; see raw artifacts.\"\n"
        "    }\n"
        "  ],\n"
        "  \"planned_deep_checks\": [],\n"
        "  \"artifacts\": {\n"
        "    \"json\": \"quality-report.json\",\n"
        "    \"html\": \"index.html\",\n"
        "    \"png\": \"score-summary.png\",\n"
        "    \"score_chart\": \"score-summary.png\",\n"
        "    \"operator_summary_markdown\": \"operator-summary.md\",\n"
        "    \"raw_dir\": \"raw\",\n"
        "    \"runtime_dir\": \"runtime\"\n"
        "  }\n"
        "}\n"
    )
    file(WRITE
        "${QUALITY_REPORT_ROOT}/index.html"
        "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>SaferCpp Quality Report</title></head><body><h1>SaferCpp Quality Report</h1><p>The native report generator was unavailable. Inspect <code>reports/latest/raw/</code>.</p></body></html>\n"
    )
    file(WRITE
        "${QUALITY_REPORT_ROOT}/operator-summary.md"
        "# SaferCpp Quality Summary\n\n- Overall: 0.00 F (`failed`, would_fail_gate=true)\n- Weakest lanes: Buildability 0.00/100 F\n- Known gap: native quality_reporter did not build or run; inspect reports/latest/raw/\n"
    )
    file(WRITE "${QUALITY_RAW_DIR}/adversarial-evidence.json" "{\n  \"status\": \"unavailable\"\n}\n")
    file(WRITE "${QUALITY_REPORT_ROOT}/score-summary.png" "")
endfunction()

file(REMOVE_RECURSE "${QUALITY_REPORT_ROOT}")
file(MAKE_DIRECTORY "${QUALITY_RAW_DIR}")
file(MAKE_DIRECTORY "${QUALITY_RUNTIME_DIR}")
file(MAKE_DIRECTORY "${QUALITY_RAW_DIR}/crashes")
file(WRITE "${QUALITY_RAW_DIR}/.gitkeep" "")
file(WRITE "${QUALITY_RUNTIME_DIR}/.gitkeep" "")

find_program(GIT_EXE git)
set(QUALITY_GIT_COMMIT "uncommitted")
if(GIT_EXE)
    execute_process(
        COMMAND "${GIT_EXE}" rev-parse --short HEAD
        WORKING_DIRECTORY "${QUALITY_SOURCE_ROOT}"
        RESULT_VARIABLE QUALITY_GIT_RESULT
        OUTPUT_VARIABLE QUALITY_GIT_COMMIT
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(NOT QUALITY_GIT_RESULT EQUAL 0)
        set(QUALITY_GIT_COMMIT "uncommitted")
    endif()
endif()

string(TIMESTAMP QUALITY_TIMESTAMP "%Y%m%d-%H%M%S")
if(NOT DEFINED QUALITY_HISTORY_LABEL OR QUALITY_HISTORY_LABEL STREQUAL "")
    set(QUALITY_HISTORY_LABEL "${QUALITY_GIT_COMMIT}-${QUALITY_TIMESTAMP}")
endif()

get_filename_component(CMAKE_BIN_DIR "${CMAKE_COMMAND}" DIRECTORY)
find_program(CPACK_EXE NAMES cpack cpack.exe HINTS "${CMAKE_BIN_DIR}" NO_DEFAULT_PATH)
find_program(CLANG_FORMAT_EXE clang-format)
find_program(CLANG_TIDY_EXE clang-tidy)
find_program(OCLINT_EXE oclint)
if(NOT CPACK_EXE)
    find_program(CPACK_EXE cpack)
endif()
find_program(DOXYGEN_EXE doxygen)
find_program(OSV_SCANNER_EXE osv-scanner)
find_program(LLVM_PROFDATA_EXE llvm-profdata)
find_program(LLVM_COV_EXE llvm-cov)

set(HAS_CLANG_FORMAT 0)
set(HAS_CLANG_TIDY 0)
set(HAS_OCLINT 0)
set(HAS_CPACK 0)
set(HAS_DOXYGEN 0)
set(HAS_OSV_SCANNER 0)
set(HAS_LLVM_PROFDATA 0)
set(HAS_LLVM_COV 0)
if(CLANG_FORMAT_EXE)
    set(HAS_CLANG_FORMAT 1)
endif()
if(CLANG_TIDY_EXE)
    set(HAS_CLANG_TIDY 1)
endif()
if(OCLINT_EXE)
    set(HAS_OCLINT 1)
endif()
if(CPACK_EXE)
    set(HAS_CPACK 1)
endif()
if(DOXYGEN_EXE)
    set(HAS_DOXYGEN 1)
endif()
if(OSV_SCANNER_EXE)
    set(HAS_OSV_SCANNER 1)
endif()
if(LLVM_PROFDATA_EXE)
    set(HAS_LLVM_PROFDATA 1)
endif()
if(LLVM_COV_EXE)
    set(HAS_LLVM_COV 1)
endif()

set(QUALITY_CONFIGURE_EXIT 1)
set(QUALITY_BUILD_EXIT 1)
set(QUALITY_REPORTER_BUILD_EXIT 1)
set(QUALITY_TESTS_EXIT 1)
set(QUALITY_SMOKE_EXIT 1)
set(QUALITY_PACKAGE_EXIT 1)
set(QUALITY_FUZZ_EXIT 1)
set(QUALITY_FUZZ_JUNIT_EXIT 1)
set(QUALITY_BENCH_EXIT 1)
set(QUALITY_CLANG_FORMAT_EXIT 1)
set(QUALITY_CLANG_TIDY_EXIT 1)
set(QUALITY_CLANG_TIDY_SECURITY_EXIT 1)
set(QUALITY_OCLINT_EXIT 1)
set(QUALITY_DOXYGEN_EXIT 1)
set(QUALITY_OSV_EXIT 1)

run_capture(
    QUALITY_CONFIGURE_EXIT
    "${QUALITY_RAW_DIR}/cmake-configure-stdout.txt"
    "${QUALITY_RAW_DIR}/cmake-configure-stderr.txt"
    "${CMAKE_COMMAND}" --preset default
)

if(QUALITY_CONFIGURE_EXIT EQUAL 0)
    run_capture(
        QUALITY_BUILD_EXIT
        "${QUALITY_RAW_DIR}/cmake-build-stdout.txt"
        "${QUALITY_RAW_DIR}/cmake-build-stderr.txt"
        "${CMAKE_COMMAND}" --build --preset default
    )

    run_capture(
        QUALITY_REPORTER_BUILD_EXIT
        "${QUALITY_RAW_DIR}/quality-reporter-build-stdout.txt"
        "${QUALITY_RAW_DIR}/quality-reporter-build-stderr.txt"
        "${CMAKE_COMMAND}" --build --preset default --target quality_reporter
    )
else()
    write_placeholder(
        "${QUALITY_RAW_DIR}/cmake-build-stdout.txt"
        "${QUALITY_RAW_DIR}/cmake-build-stderr.txt"
        "Build skipped because configure failed."
    )
    write_placeholder(
        "${QUALITY_RAW_DIR}/quality-reporter-build-stdout.txt"
        "${QUALITY_RAW_DIR}/quality-reporter-build-stderr.txt"
        "quality_reporter target was not built because configure failed."
    )
endif()

if(EXISTS "${QUALITY_BUILD_DIR}/build-info.txt")
    file(COPY_FILE "${QUALITY_BUILD_DIR}/build-info.txt" "${QUALITY_RAW_DIR}/build-info.txt")
else()
    file(WRITE "${QUALITY_RAW_DIR}/build-info.txt" "compiler_id=unknown\ncxx_standard=unknown\n")
endif()

set(QUALITY_CLI_EXE "${QUALITY_BUILD_DIR}/bin/saferc_cli${QUALITY_EXE_SUFFIX}")
set(QUALITY_TEST_EXES
    "${QUALITY_BUILD_DIR}/bin/saferc_config_tests${QUALITY_EXE_SUFFIX}"
    "${QUALITY_BUILD_DIR}/bin/saferc_ingest_tests${QUALITY_EXE_SUFFIX}"
    "${QUALITY_BUILD_DIR}/bin/saferc_diagnostics_tests${QUALITY_EXE_SUFFIX}"
    "${QUALITY_BUILD_DIR}/bin/saferc_replay_tests${QUALITY_EXE_SUFFIX}"
)
set(QUALITY_FUZZ_EXE "${QUALITY_BUILD_DIR}/bin/saferc_adversarial_smoke${QUALITY_EXE_SUFFIX}")
set(QUALITY_BENCH_EXE "${QUALITY_BUILD_DIR}/bin/saferc_bench${QUALITY_EXE_SUFFIX}")
set(QUALITY_REPORTER_EXE "${QUALITY_BUILD_DIR}/bin/quality_reporter${QUALITY_EXE_SUFFIX}")

if(EXISTS "${QUALITY_CLI_EXE}")
    run_capture(
        QUALITY_SMOKE_EXIT
        "${QUALITY_RAW_DIR}/app-smoke-stdout.txt"
        "${QUALITY_RAW_DIR}/app-smoke-stderr.txt"
        "${CMAKE_COMMAND}" -E env "LLVM_PROFILE_FILE=${QUALITY_RAW_DIR}/coverage-smoke-%p.profraw" "${QUALITY_CLI_EXE}"
        --config "${QUALITY_SOURCE_ROOT}/config/default.json"
        --diagnostics-dir "${QUALITY_RUNTIME_DIR}"
        --iterations 25
    )
else()
    write_placeholder("${QUALITY_RAW_DIR}/app-smoke-stdout.txt" "${QUALITY_RAW_DIR}/app-smoke-stderr.txt" "Smoke binary was not available.")
endif()

set(QUALITY_HAS_TEST_BINARY 0)
foreach(QUALITY_TEST_EXE IN LISTS QUALITY_TEST_EXES)
    if(EXISTS "${QUALITY_TEST_EXE}")
        set(QUALITY_HAS_TEST_BINARY 1)
    endif()
endforeach()

if(QUALITY_HAS_TEST_BINARY)
    run_capture(
        QUALITY_TESTS_EXIT
        "${QUALITY_RAW_DIR}/ctest-stdout.txt"
        "${QUALITY_RAW_DIR}/ctest-stderr.txt"
        "${CMAKE_COMMAND}" -E env "LLVM_PROFILE_FILE=${QUALITY_RAW_DIR}/coverage-tests-%p.profraw" "${CMAKE_CTEST_COMMAND}"
        --test-dir "${QUALITY_BUILD_DIR}"
        -C "${QUALITY_BUILD_CONFIGURATION}"
        -R saferc.unit
        --output-on-failure
        --output-junit "${QUALITY_RAW_DIR}/ctest-junit.xml"
    )
else()
    write_placeholder("${QUALITY_RAW_DIR}/ctest-stdout.txt" "${QUALITY_RAW_DIR}/ctest-stderr.txt" "Unit test binary was not available.")
endif()

if(EXISTS "${QUALITY_FUZZ_EXE}")
    run_capture(
        QUALITY_FUZZ_EXIT
        "${QUALITY_RAW_DIR}/fuzz-stdout.txt"
        "${QUALITY_RAW_DIR}/fuzz-stderr.txt"
        "${CMAKE_COMMAND}" -E env "LLVM_PROFILE_FILE=${QUALITY_RAW_DIR}/coverage-fuzz-%p.profraw" "${QUALITY_FUZZ_EXE}"
        --corpus "${QUALITY_SOURCE_ROOT}/fuzz/corpus"
        --report "${QUALITY_RAW_DIR}/fuzz-targets.json"
    )
    run_capture(
        QUALITY_FUZZ_JUNIT_EXIT
        "${QUALITY_RAW_DIR}/fuzz-junit-stdout.txt"
        "${QUALITY_RAW_DIR}/fuzz-junit-stderr.txt"
        "${CMAKE_CTEST_COMMAND}"
        --test-dir "${QUALITY_BUILD_DIR}"
        -C "${QUALITY_BUILD_CONFIGURATION}"
        -R saferc.adversarial
        --output-on-failure
        --output-junit "${QUALITY_RAW_DIR}/fuzz-junit.xml"
    )
else()
    write_placeholder("${QUALITY_RAW_DIR}/fuzz-stdout.txt" "${QUALITY_RAW_DIR}/fuzz-stderr.txt" "Adversarial smoke binary was not available.")
    write_placeholder("${QUALITY_RAW_DIR}/fuzz-junit-stdout.txt" "${QUALITY_RAW_DIR}/fuzz-junit-stderr.txt" "Adversarial JUnit execution was not available.")
endif()

if(EXISTS "${QUALITY_BENCH_EXE}")
    run_capture(
        QUALITY_BENCH_EXIT
        "${QUALITY_RAW_DIR}/performance-benchmark-stdout.txt"
        "${QUALITY_RAW_DIR}/performance-benchmark-stderr.txt"
        "${QUALITY_BENCH_EXE}"
        --config "${QUALITY_SOURCE_ROOT}/config/default.json"
        --output "${QUALITY_RAW_DIR}/performance-benchmark.json"
        --iterations 60
    )
else()
    write_placeholder(
        "${QUALITY_RAW_DIR}/performance-benchmark-stdout.txt"
        "${QUALITY_RAW_DIR}/performance-benchmark-stderr.txt"
        "Benchmark binary was not available."
    )
endif()

if(CPACK_EXE AND EXISTS "${QUALITY_BUILD_DIR}/CPackConfig.cmake")
    file(MAKE_DIRECTORY "${QUALITY_RAW_DIR}/package")
    run_capture(
        QUALITY_PACKAGE_EXIT
        "${QUALITY_RAW_DIR}/package-build-stdout.txt"
        "${QUALITY_RAW_DIR}/package-build-stderr.txt"
        "${CPACK_EXE}" --config "${QUALITY_BUILD_DIR}/CPackConfig.cmake" -B "${QUALITY_RAW_DIR}/package"
    )
else()
    write_placeholder(
        "${QUALITY_RAW_DIR}/package-build-stdout.txt"
        "${QUALITY_RAW_DIR}/package-build-stderr.txt"
        "cpack was not available or the CPack configuration was missing."
    )
endif()

file(GLOB_RECURSE QUALITY_FORMAT_FILES
    "${QUALITY_SOURCE_ROOT}/src/*.cpp"
    "${QUALITY_SOURCE_ROOT}/include/*.hpp"
    "${QUALITY_SOURCE_ROOT}/include/*.h"
)

if(CLANG_FORMAT_EXE AND QUALITY_FORMAT_FILES)
    run_capture(
        QUALITY_CLANG_FORMAT_EXIT
        "${QUALITY_RAW_DIR}/clang-format-stdout.txt"
        "${QUALITY_RAW_DIR}/clang-format-stderr.txt"
        "${CLANG_FORMAT_EXE}" --dry-run --Werror ${QUALITY_FORMAT_FILES}
    )
else()
    write_placeholder(
        "${QUALITY_RAW_DIR}/clang-format-stdout.txt"
        "${QUALITY_RAW_DIR}/clang-format-stderr.txt"
        "clang-format was not available."
    )
endif()

file(GLOB_RECURSE QUALITY_TIDY_FILES "${QUALITY_SOURCE_ROOT}/src/*.cpp")
if(CLANG_TIDY_EXE AND EXISTS "${QUALITY_BUILD_DIR}/compile_commands.json" AND QUALITY_TIDY_FILES)
    run_capture(
        QUALITY_CLANG_TIDY_EXIT
        "${QUALITY_RAW_DIR}/clang-tidy-stdout.txt"
        "${QUALITY_RAW_DIR}/clang-tidy-stderr.txt"
        "${CLANG_TIDY_EXE}" -p "${QUALITY_BUILD_DIR}" --quiet ${QUALITY_TIDY_FILES}
    )
    run_capture(
        QUALITY_CLANG_TIDY_SECURITY_EXIT
        "${QUALITY_RAW_DIR}/clang-tidy-security-stdout.txt"
        "${QUALITY_RAW_DIR}/clang-tidy-security-stderr.txt"
        "${CLANG_TIDY_EXE}" -p "${QUALITY_BUILD_DIR}" --quiet
        --checks=-*,clang-analyzer-security*,cert-*,bugprone-* ${QUALITY_TIDY_FILES}
    )
else()
    write_placeholder(
        "${QUALITY_RAW_DIR}/clang-tidy-stdout.txt"
        "${QUALITY_RAW_DIR}/clang-tidy-stderr.txt"
        "clang-tidy was not available or compile_commands.json was missing."
    )
    write_placeholder(
        "${QUALITY_RAW_DIR}/clang-tidy-security-stdout.txt"
        "${QUALITY_RAW_DIR}/clang-tidy-security-stderr.txt"
        "clang-tidy security checks were not available."
    )
endif()

if(OCLINT_EXE AND EXISTS "${QUALITY_BUILD_DIR}/compile_commands.json" AND QUALITY_TIDY_FILES)
    run_capture(
        QUALITY_OCLINT_EXIT
        "${QUALITY_RAW_DIR}/oclint-stdout.txt"
        "${QUALITY_RAW_DIR}/oclint-stderr.txt"
        "${OCLINT_EXE}"
        -p "${QUALITY_BUILD_DIR}"
        -report-type pmd
        -o "${QUALITY_RAW_DIR}/oclint-complexity.xml"
        -no-analytics
        -max-priority-1 999999
        -max-priority-2 999999
        -max-priority-3 999999
        -rc CYCLOMATIC_COMPLEXITY=0
        -rc LONG_METHOD=0
        ${QUALITY_TIDY_FILES}
    )
    if(NOT EXISTS "${QUALITY_RAW_DIR}/oclint-complexity.xml")
        file(WRITE
            "${QUALITY_RAW_DIR}/oclint-complexity.xml"
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<pmd version=\"oclint-missing-report\"></pmd>\n"
        )
    endif()
else()
    write_placeholder(
        "${QUALITY_RAW_DIR}/oclint-stdout.txt"
        "${QUALITY_RAW_DIR}/oclint-stderr.txt"
        "OCLint was not available or compile_commands.json was missing."
    )
    file(WRITE
        "${QUALITY_RAW_DIR}/oclint-complexity.xml"
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<pmd version=\"oclint-unavailable\"></pmd>\n"
    )
endif()

if(DOXYGEN_EXE)
    run_capture(
        QUALITY_DOXYGEN_EXIT
        "${QUALITY_RAW_DIR}/doxygen-stdout.txt"
        "${QUALITY_RAW_DIR}/doxygen-stderr.txt"
        "${DOXYGEN_EXE}" "${QUALITY_SOURCE_ROOT}/Doxyfile"
    )
else()
    write_placeholder("${QUALITY_RAW_DIR}/doxygen-stdout.txt" "${QUALITY_RAW_DIR}/doxygen-stderr.txt" "Doxygen was not available.")
endif()

if(OSV_SCANNER_EXE)
    run_capture(
        QUALITY_OSV_EXIT
        "${QUALITY_RAW_DIR}/osv-scanner-stdout.txt"
        "${QUALITY_RAW_DIR}/osv-scanner-stderr.txt"
        "${OSV_SCANNER_EXE}" scan -r "${QUALITY_SOURCE_ROOT}" --format json --output "${QUALITY_RAW_DIR}/osv-scanner.json"
    )
    if(NOT EXISTS "${QUALITY_RAW_DIR}/osv-scanner.json")
        file(WRITE "${QUALITY_RAW_DIR}/osv-scanner.json" "{\n  \"status\": \"scan_failed\"\n}\n")
    endif()
else()
    write_placeholder(
        "${QUALITY_RAW_DIR}/osv-scanner-stdout.txt"
        "${QUALITY_RAW_DIR}/osv-scanner-stderr.txt"
        "OSV-Scanner was not available."
    )
endif()

file(GLOB QUALITY_SMOKE_PROFRAW "${QUALITY_RAW_DIR}/coverage-smoke-*.profraw")
file(GLOB QUALITY_TEST_PROFRAW "${QUALITY_RAW_DIR}/coverage-tests-*.profraw")
file(GLOB QUALITY_FUZZ_PROFRAW "${QUALITY_RAW_DIR}/coverage-fuzz-*.profraw")

if(QUALITY_SMOKE_PROFRAW)
    list(GET QUALITY_SMOKE_PROFRAW 0 QUALITY_FIRST_SMOKE_PROFRAW)
    file(COPY_FILE "${QUALITY_FIRST_SMOKE_PROFRAW}" "${QUALITY_RAW_DIR}/coverage.profraw")
elseif(QUALITY_TEST_PROFRAW)
    list(GET QUALITY_TEST_PROFRAW 0 QUALITY_FIRST_TEST_PROFRAW)
    file(COPY_FILE "${QUALITY_FIRST_TEST_PROFRAW}" "${QUALITY_RAW_DIR}/coverage.profraw")
endif()

if(QUALITY_FUZZ_PROFRAW)
    list(GET QUALITY_FUZZ_PROFRAW 0 QUALITY_FIRST_FUZZ_PROFRAW)
    file(COPY_FILE "${QUALITY_FIRST_FUZZ_PROFRAW}" "${QUALITY_RAW_DIR}/fuzz-coverage.profraw")
endif()

if(LLVM_PROFDATA_EXE AND LLVM_COV_EXE AND QUALITY_TEST_PROFRAW AND QUALITY_SMOKE_PROFRAW)
    set(QUALITY_RUNTIME_PROFILES ${QUALITY_TEST_PROFRAW} ${QUALITY_SMOKE_PROFRAW})
    execute_process(
        COMMAND "${LLVM_PROFDATA_EXE}" merge -sparse ${QUALITY_RUNTIME_PROFILES} -o "${QUALITY_RAW_DIR}/coverage.profdata"
        RESULT_VARIABLE QUALITY_COVERAGE_MERGE_EXIT
        OUTPUT_QUIET
        ERROR_FILE "${QUALITY_RAW_DIR}/coverage-profdata-stderr.txt"
    )
    if(QUALITY_COVERAGE_MERGE_EXIT EQUAL 0)
        set(QUALITY_COVERAGE_OBJECTS "${QUALITY_CLI_EXE}")
        foreach(QUALITY_TEST_EXE IN LISTS QUALITY_TEST_EXES)
            if(EXISTS "${QUALITY_TEST_EXE}")
                list(APPEND QUALITY_COVERAGE_OBJECTS "-object=${QUALITY_TEST_EXE}")
            endif()
        endforeach()
        execute_process(
            COMMAND "${LLVM_COV_EXE}" export --summary-only "--instr-profile=${QUALITY_RAW_DIR}/coverage.profdata" ${QUALITY_COVERAGE_OBJECTS}
            RESULT_VARIABLE QUALITY_COVERAGE_EXPORT_EXIT
            OUTPUT_FILE "${QUALITY_RAW_DIR}/coverage.json"
            ERROR_FILE "${QUALITY_RAW_DIR}/coverage-stderr.txt"
        )
    endif()
endif()

if(LLVM_PROFDATA_EXE AND LLVM_COV_EXE AND QUALITY_FUZZ_PROFRAW)
    execute_process(
        COMMAND "${LLVM_PROFDATA_EXE}" merge -sparse ${QUALITY_FUZZ_PROFRAW} -o "${QUALITY_RAW_DIR}/fuzz-coverage.profdata"
        RESULT_VARIABLE QUALITY_FUZZ_COVERAGE_MERGE_EXIT
        OUTPUT_QUIET
        ERROR_FILE "${QUALITY_RAW_DIR}/fuzz-coverage-profdata-stderr.txt"
    )
    if(QUALITY_FUZZ_COVERAGE_MERGE_EXIT EQUAL 0)
        execute_process(
            COMMAND "${LLVM_COV_EXE}" export --summary-only "--instr-profile=${QUALITY_RAW_DIR}/fuzz-coverage.profdata" "${QUALITY_FUZZ_EXE}"
            RESULT_VARIABLE QUALITY_FUZZ_COVERAGE_EXPORT_EXIT
            OUTPUT_FILE "${QUALITY_RAW_DIR}/fuzz-coverage.json"
            ERROR_FILE "${QUALITY_RAW_DIR}/fuzz-coverage-export-stderr.txt"
        )
    endif()
endif()

file(WRITE "${QUALITY_RAW_DIR}/command-metadata.txt"
    "git_commit=${QUALITY_GIT_COMMIT}\n"
    "history_label=${QUALITY_HISTORY_LABEL}\n"
    "deep_mode=${QUALITY_DEEP_MODE}\n"
    "configure_exit=${QUALITY_CONFIGURE_EXIT}\n"
    "build_exit=${QUALITY_BUILD_EXIT}\n"
    "tests_exit=${QUALITY_TESTS_EXIT}\n"
    "smoke_exit=${QUALITY_SMOKE_EXIT}\n"
    "package_exit=${QUALITY_PACKAGE_EXIT}\n"
    "fuzz_exit=${QUALITY_FUZZ_EXIT}\n"
    "fuzz_junit_exit=${QUALITY_FUZZ_JUNIT_EXIT}\n"
    "bench_exit=${QUALITY_BENCH_EXIT}\n"
    "clang_format_available=${HAS_CLANG_FORMAT}\n"
)
file(APPEND "${QUALITY_RAW_DIR}/command-metadata.txt"
    "clang_format_exit=${QUALITY_CLANG_FORMAT_EXIT}\n"
    "clang_tidy_available=${HAS_CLANG_TIDY}\n"
    "clang_tidy_exit=${QUALITY_CLANG_TIDY_EXIT}\n"
    "clang_tidy_security_available=${HAS_CLANG_TIDY}\n"
    "clang_tidy_security_exit=${QUALITY_CLANG_TIDY_SECURITY_EXIT}\n"
    "oclint_available=${HAS_OCLINT}\n"
    "oclint_exit=${QUALITY_OCLINT_EXIT}\n"
    "cpack_available=${HAS_CPACK}\n"
    "doxygen_available=${HAS_DOXYGEN}\n"
    "osv_scanner_available=${HAS_OSV_SCANNER}\n"
    "osv_scanner_exit=${QUALITY_OSV_EXIT}\n"
    "llvm_profdata_available=${HAS_LLVM_PROFDATA}\n"
    "llvm_cov_available=${HAS_LLVM_COV}\n"
)

set(REPORTER_ARGS
    --source-root "${QUALITY_SOURCE_ROOT}"
    --build-root "${QUALITY_BUILD_DIR}"
    --report-root "${QUALITY_REPORT_ROOT}"
    --history-label "${QUALITY_HISTORY_LABEL}"
)
if(QUALITY_DEEP_MODE)
    list(APPEND REPORTER_ARGS --deep-mode)
endif()

if(EXISTS "${QUALITY_REPORTER_EXE}")
    execute_process(
        COMMAND "${QUALITY_REPORTER_EXE}" ${REPORTER_ARGS}
        WORKING_DIRECTORY "${QUALITY_SOURCE_ROOT}"
        RESULT_VARIABLE QUALITY_REPORT_EXIT
        OUTPUT_FILE "${QUALITY_RAW_DIR}/quality-reporter-stdout.txt"
        ERROR_FILE "${QUALITY_RAW_DIR}/quality-reporter-stderr.txt"
    )
    if(NOT QUALITY_REPORT_EXIT EQUAL 0)
        write_fallback_report()
    endif()
else()
    write_placeholder(
        "${QUALITY_RAW_DIR}/quality-reporter-stdout.txt"
        "${QUALITY_RAW_DIR}/quality-reporter-stderr.txt"
        "quality_reporter executable was not available."
    )
    write_fallback_report()
endif()

set(QUALITY_HISTORY_ROOT "${QUALITY_SOURCE_ROOT}/reports/history/${QUALITY_HISTORY_LABEL}")
file(REMOVE_RECURSE "${QUALITY_HISTORY_ROOT}")
file(COPY "${QUALITY_REPORT_ROOT}" DESTINATION "${QUALITY_SOURCE_ROOT}/reports/history")
if(EXISTS "${QUALITY_SOURCE_ROOT}/reports/history/latest")
    file(RENAME "${QUALITY_SOURCE_ROOT}/reports/history/latest" "${QUALITY_HISTORY_ROOT}")
endif()
