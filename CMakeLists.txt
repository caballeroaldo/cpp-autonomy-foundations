cmake_minimum_required(VERSION 3.20)
project(cpp_autonomy_foundations
    VERSION 1.0
    DESCRIPTION "A modular autonomous perception tracking and benchmarking platform"
    LANGUAGES CXX)

# ------------------------------------
# Project Configuration
# ------------------------------------

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ------------------------------------
# Output Directories
# ------------------------------------

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
set(TEST_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/tests)

# ------------------------------------
# Source Lists
# ------------------------------------

set(PERCEPTION_PIPELINE_SOURCES
    perception_pipeline/main.cpp
    perception_pipeline/frame_loader.cpp
    perception_pipeline/trajectory_export.cpp
    perception_pipeline/frame_export.cpp

    tracking/kdtree.cpp
    tracking/tracker.cpp
    tracking/kalman_filter.cpp
    tracking/association.cpp
    tracking/hungarian.cpp
    tracking/metrics.cpp
    tracking/ground_truth_reader.cpp
    tracking/identity_evaluator.cpp
    tracking/evaluation.cpp
    tracking/report_export.cpp
    tracking/csv_report_export.cpp
    tracking/csv_aggregator.cpp
    tracking/benchmark_results_export.cpp
)

# ------------------------------------
# Production Executables
# ------------------------------------

add_executable(perception_pipeline
    ${PERCEPTION_PIPELINE_SOURCES}
)

target_include_directories(perception_pipeline PRIVATE
    /opt/homebrew/opt/eigen/include/eigen3    
)


add_executable(benchmark_runner
    benchmark_runner.cpp
    tracking/csv_aggregator.cpp
    tracking/benchmark_results_export.cpp
)

# ------------------------------------
# Test Executables
# ------------------------------------

add_executable(test_hungarian
    tests/test_hungarian.cpp
    tracking/hungarian.cpp
    tracking/association.cpp
    tracking/kdtree.cpp
    tracking/tracker.cpp
)

set_target_properties(test_hungarian PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

add_executable(test_cost_matrix
    tests/test_cost_matrix.cpp
    tracking/hungarian.cpp
    tracking/kdtree.cpp
)

set_target_properties(test_cost_matrix PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

add_executable(test_csv_aggregator
    tests/test_csv_aggregator.cpp
    tracking/csv_aggregator.cpp
)

set_target_properties(test_csv_aggregator PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

add_executable(test_evaluation
    tests/test_evaluation.cpp
    tracking/evaluation.cpp
    tracking/identity_evaluator.cpp
    tracking/ground_truth_reader.cpp
)

set_target_properties(test_evaluation PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

add_executable(test_ground_truth_reader
    tests/test_ground_truth_reader.cpp
    tracking/ground_truth_reader.cpp
)

set_target_properties(test_ground_truth_reader PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

add_executable(test_identity_evaluator
    tests/test_identity_evaluator.cpp
    tracking/ground_truth_reader.cpp
    tracking/tracker.cpp
    tracking/identity_evaluator.cpp
    tracking/kdtree.cpp
)

set_target_properties(test_identity_evaluator PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

# --------------------------------------------------
# Future Targets
# --------------------------------------------------

# Libraries
# Documentation
# Packaging