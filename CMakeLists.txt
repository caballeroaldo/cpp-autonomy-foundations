cmake_minimum_required(VERSION 3.20)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use an out-of-source build: cmake -S . -B build")
endif()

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

option(AUTONOMY_ENABLE_VIDEO "Build the optional OpenCV video input components" OFF)

# ------------------------------------
# Output Directories
# ------------------------------------

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(TEST_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/tests)

# ------------------------------------
# Source Lists
# ------------------------------------

set(PERCEPTION_PIPELINE_SOURCES
    perception_pipeline/main.cpp
    perception_pipeline/text_directory_detection_source.cpp
    perception_pipeline/frame_loader.cpp
    perception_pipeline/trajectory_export.cpp
    perception_pipeline/frame_export.cpp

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
# Reusable Tracking Core
# ------------------------------------

find_package(Eigen3 REQUIRED NO_MODULE)
add_library(tracking_core STATIC
    tracking/multi_object_tracker.cpp
    tracking/kdtree.cpp
    tracking/tracker.cpp
    tracking/kalman_filter.cpp
    tracking/association.cpp
    tracking/hungarian.cpp
)
target_include_directories(tracking_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/tracking)
target_compile_features(tracking_core PUBLIC cxx_std_17)
target_link_libraries(tracking_core PUBLIC Eigen3::Eigen)

# ------------------------------------
# Optional Video Input
# ------------------------------------

if(AUTONOMY_ENABLE_VIDEO)
    find_package(OpenCV 4 REQUIRED COMPONENTS core videoio)
    add_library(video_input STATIC perception_pipeline/opencv_video_source.cpp)
    target_include_directories(video_input PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/perception_pipeline)
    target_include_directories(video_input SYSTEM PUBLIC ${OpenCV_INCLUDE_DIRS})
    target_compile_features(video_input PUBLIC cxx_std_17)
    target_link_libraries(video_input PUBLIC ${OpenCV_LIBS})
    add_executable(video_ingestion perception_pipeline/video_ingestion.cpp)
    target_link_libraries(video_ingestion PRIVATE video_input)
endif()

# ------------------------------------
# Production Executables
# ------------------------------------

add_executable(perception_pipeline
    ${PERCEPTION_PIPELINE_SOURCES}
)

target_link_libraries(perception_pipeline PRIVATE tracking_core)



add_executable(benchmark_runner
    benchmark_runner.cpp
    tracking/csv_aggregator.cpp
    tracking/benchmark_results_export.cpp
)

# The runner's defaults belong to this configured build, independent of cwd.
target_compile_definitions(benchmark_runner PRIVATE
    AUTONOMY_DEFAULT_PIPELINE="$<TARGET_FILE:perception_pipeline>"
    AUTONOMY_DEFAULT_FRAMES="${CMAKE_CURRENT_SOURCE_DIR}/perception_pipeline/frames"
    AUTONOMY_DEFAULT_OUTPUT="${CMAKE_CURRENT_BINARY_DIR}/output"
)
add_dependencies(benchmark_runner perception_pipeline)

include(CTest)
option(AUTONOMY_TEST_VISUALIZATION "Run Python plotting/GIF integration tests" OFF)

if(BUILD_TESTING)
# ------------------------------------
# Test Executables
# ------------------------------------

if(AUTONOMY_ENABLE_VIDEO)
    add_executable(test_opencv_video_source tests/test_opencv_video_source.cpp)
    target_link_libraries(test_opencv_video_source PRIVATE video_input)
    set_target_properties(test_opencv_video_source PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY})
    foreach(video_case IN ITEMS order ownership timestamps timestamp_policy termination
            invalid_inputs no_decodable_frames partial_termination paths_metadata)
        add_test(NAME video_decoder_${video_case}
            COMMAND $<TARGET_FILE:test_opencv_video_source> ${video_case})
        set_tests_properties(video_decoder_${video_case} PROPERTIES
            LABELS "regression;video;video_decoder" TIMEOUT 30)
    endforeach()
    add_executable(test_video_frame_source tests/test_video_frame_source.cpp)
    target_link_libraries(test_video_frame_source PRIVATE video_input)
    set_target_properties(test_video_frame_source PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY})
    foreach(video_case IN ITEMS sequence ownership copy_semantics metadata termination error polymorphism)
        add_test(NAME video_source_${video_case}
            COMMAND $<TARGET_FILE:test_video_frame_source> ${video_case})
        set_tests_properties(video_source_${video_case} PROPERTIES
            LABELS "regression;video" TIMEOUT 30)
    endforeach()
endif()

add_executable(test_hungarian
    tests/test_hungarian.cpp
)

target_link_libraries(test_hungarian PRIVATE tracking_core)

set_target_properties(test_hungarian PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

add_executable(test_cost_matrix
    tests/test_cost_matrix.cpp
)

target_link_libraries(test_cost_matrix PRIVATE tracking_core)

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

target_link_libraries(test_evaluation PRIVATE tracking_core)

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
    tracking/identity_evaluator.cpp
)

target_link_libraries(test_identity_evaluator PRIVATE tracking_core)

set_target_properties(test_identity_evaluator PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

# ------------------------------------
# Test Registration and Fixtures
# ------------------------------------

add_executable(test_association_gating tests/test_association_gating.cpp)
target_link_libraries(test_association_gating PRIVATE tracking_core)
set_target_properties(test_association_gating PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)
foreach(gating_case IN ITEMS boundaries empty_rectangular unmatched cardinality
        numeric_limits invalid_inputs tracker_integration exhaustive)
    add_test(NAME gating_${gating_case} COMMAND $<TARGET_FILE:test_association_gating> ${gating_case})
    set_tests_properties(gating_${gating_case} PROPERTIES LABELS "regression;gating" TIMEOUT 30)
endforeach()

add_executable(test_detection_source tests/test_detection_source.cpp)
set_target_properties(test_detection_source PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)
foreach(source_case IN ITEMS sequence ownership eof error polymorphism)
    add_test(NAME detection_source_${source_case}
        COMMAND $<TARGET_FILE:test_detection_source> ${source_case})
    set_tests_properties(detection_source_${source_case} PROPERTIES
        LABELS "regression;detection_input" TIMEOUT 30)
endforeach()

add_executable(test_text_directory_detection_source
    tests/test_text_directory_detection_source.cpp
    perception_pipeline/text_directory_detection_source.cpp
    perception_pipeline/frame_loader.cpp
)
set_target_properties(test_text_directory_detection_source PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)
foreach(source_case IN ITEMS ordering empty_frames eof invalid_filenames missing_frames
        malformed_contents directory_errors read_failure path_stability)
    add_test(NAME text_directory_source_${source_case}
        COMMAND $<TARGET_FILE:test_text_directory_detection_source> ${source_case})
    set_tests_properties(text_directory_source_${source_case} PROPERTIES
        LABELS "regression;detection_input;text_directory_source" TIMEOUT 30)
endforeach()

add_executable(test_tracker_publication
    tests/test_tracker_publication.cpp
    tracking/evaluation.cpp tracking/identity_evaluator.cpp
    tracking/report_export.cpp tracking/csv_report_export.cpp
    tracking/csv_aggregator.cpp tracking/benchmark_results_export.cpp
    perception_pipeline/frame_export.cpp
)
target_link_libraries(test_tracker_publication PRIVATE tracking_core)
set_target_properties(test_tracker_publication PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)
foreach(method IN ITEMS greedy hungarian)
    foreach(publication_case IN ITEMS histories completed metrics_reset)
        add_test(NAME publication_${publication_case}_${method}
            COMMAND $<TARGET_FILE:test_tracker_publication> ${publication_case} ${method})
        set_tests_properties(publication_${publication_case}_${method} PROPERTIES
            LABELS "regression;tracker;publication" TIMEOUT 30)
    endforeach()
endforeach()
add_test(NAME publication_reports COMMAND $<TARGET_FILE:test_tracker_publication> reports)
set_tests_properties(publication_reports PROPERTIES LABELS "regression;publication" TIMEOUT 30)

add_executable(test_tracker_confirmation tests/test_tracker_confirmation.cpp)
target_link_libraries(test_tracker_confirmation PRIVATE tracking_core)
set_target_properties(test_tracker_confirmation PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)
foreach(method IN ITEMS greedy hungarian)
    foreach(confirmation_case IN ITEMS confirmation tentative_lifecycle confirmed_lifecycle
            priority subset_mapping prediction_once reset_validation)
        add_test(NAME tracker_${confirmation_case}_${method}_robustness
            COMMAND $<TARGET_FILE:test_tracker_confirmation> ${confirmation_case} ${method})
        set_tests_properties(tracker_${confirmation_case}_${method}_robustness PROPERTIES
            LABELS "regression;tracker;confirmation" TIMEOUT 30)
    endforeach()
endforeach()

add_executable(test_multi_object_tracker tests/test_multi_object_tracker.cpp)
target_link_libraries(test_multi_object_tracker PRIVATE tracking_core)
set_target_properties(test_multi_object_tracker PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)
foreach(method IN ITEMS greedy hungarian)
    foreach(tracker_case IN ITEMS lifecycle empty_frames stable_ids reset input_validation)
        add_test(NAME tracker_${tracker_case}_${method}
            COMMAND $<TARGET_FILE:test_multi_object_tracker> ${tracker_case} ${method})
        set_tests_properties(tracker_${tracker_case}_${method} PROPERTIES
            LABELS "regression;tracker" TIMEOUT 30)
    endforeach()
endforeach()
add_test(NAME tracker_configuration COMMAND $<TARGET_FILE:test_multi_object_tracker> configuration)
set_tests_properties(tracker_configuration PROPERTIES LABELS "regression;tracker" TIMEOUT 30)

foreach(test_target IN ITEMS
        test_hungarian test_cost_matrix test_csv_aggregator
        test_evaluation test_ground_truth_reader test_identity_evaluator)
    add_test(NAME ${test_target} COMMAND $<TARGET_FILE:${test_target}>)
    set_tests_properties(${test_target} PROPERTIES LABELS "baseline" TIMEOUT 30)
endforeach()

foreach(test_target IN ITEMS test_evaluation test_ground_truth_reader test_identity_evaluator)
    target_compile_definitions(${test_target} PRIVATE
        TEST_FIXTURE_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/perception_pipeline/frames/prediction_demo_clean")
endforeach()

add_executable(test_tracking_regressions
    tests/test_tracking_regressions.cpp
    tracking/identity_evaluator.cpp
    tracking/evaluation.cpp
)
target_link_libraries(test_tracking_regressions PRIVATE tracking_core)

set_target_properties(test_tracking_regressions PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)

add_executable(test_evaluation_semantics
    tests/test_evaluation_semantics.cpp
    tracking/identity_evaluator.cpp
    tracking/evaluation.cpp
)
target_link_libraries(test_evaluation_semantics PRIVATE tracking_core)

set_target_properties(test_evaluation_semantics PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)
add_test(NAME test_evaluation_semantics COMMAND $<TARGET_FILE:test_evaluation_semantics>)
set_tests_properties(test_evaluation_semantics PROPERTIES LABELS "regression" TIMEOUT 30)

add_executable(test_pipeline_io
    tests/test_pipeline_io.cpp
    perception_pipeline/frame_loader.cpp
)
set_target_properties(test_pipeline_io PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY}
)
add_test(NAME test_pipeline_io COMMAND $<TARGET_FILE:test_pipeline_io>)
set_tests_properties(test_pipeline_io PROPERTIES LABELS "regression" TIMEOUT 30)

# Separate processes ensure a crash in one regression cannot hide other results.
foreach(regression IN ITEMS
        hungarian_geometry hungarian_empty identity_uniqueness evaluation_uniqueness)
    add_test(NAME regression_${regression}
        COMMAND $<TARGET_FILE:test_tracking_regressions> ${regression})
    set_tests_properties(regression_${regression} PROPERTIES LABELS "regression" TIMEOUT 30)
endforeach()

add_test(NAME regression_csv_missing_output COMMAND $<TARGET_FILE:test_csv_aggregator> missing_output)
set_tests_properties(regression_csv_missing_output PROPERTIES LABELS "regression" TIMEOUT 30)

find_package(Python3 3.10 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    if(AUTONOMY_ENABLE_VIDEO)
        add_executable(test_video_ingestion_fixture tests/test_video_ingestion_fixture.cpp)
        target_link_libraries(test_video_ingestion_fixture PRIVATE video_input)
        set_target_properties(test_video_ingestion_fixture PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${TEST_RUNTIME_OUTPUT_DIRECTORY})
        add_dependencies(test_video_ingestion_fixture video_ingestion)
        foreach(ingestion_case IN ITEMS success paths arguments invalid_input rerun invalid_output
                collision publication_failure zero_frames partial_stop)
            add_test(NAME video_ingestion_${ingestion_case}
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_video_ingestion.py"
                    ${ingestion_case} --executable $<TARGET_FILE:video_ingestion>
                    --fixture $<TARGET_FILE:test_video_ingestion_fixture>)
            set_tests_properties(video_ingestion_${ingestion_case} PROPERTIES
                LABELS "regression;video;video_ingestion" TIMEOUT 30)
        endforeach()
    endif()
    foreach(regression IN ITEMS
            empty_frame_lifecycle empty_frame_prediction missed_associations
            frame_export_births stale_trajectories malformed_frame numeric_frame_order
            generator_short_sequence generator_long_sequence
            benchmark_failure_exit benchmark_stale_reports fixture_failure_reporting
            empty_frame_boundaries numbered_frame_errors pipeline_export_failure
            pipeline_invalid_input_marker benchmark_manifest benchmark_missing_report
            benchmark_publication_failure benchmark_path_spaces
            confirmed_publication tentative_publication)
        add_test(NAME regression_${regression}
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_workflow_regressions.py" ${regression}
                --pipeline $<TARGET_FILE:perception_pipeline>
                --runner $<TARGET_FILE:benchmark_runner>
                --generator "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_traffic_frames.py"
                --reader $<TARGET_FILE:test_ground_truth_reader>
                --evaluation $<TARGET_FILE:test_evaluation>
                --identity $<TARGET_FILE:test_identity_evaluator>)
        set_tests_properties(regression_${regression} PROPERTIES LABELS "regression" TIMEOUT 30)
    endforeach()
    set_tests_properties(regression_confirmed_publication regression_tentative_publication
        PROPERTIES LABELS "regression;publication")
    add_test(NAME test_python_tools
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_python_tools.py")
    set_tests_properties(test_python_tools PROPERTIES LABELS "python" TIMEOUT 30)
    if(AUTONOMY_TEST_VISUALIZATION)
        execute_process(COMMAND "${Python3_EXECUTABLE}" -c
            "import importlib.util,sys; sys.exit(not all(importlib.util.find_spec(m) for m in ('matplotlib','imageio','PIL')))"
            RESULT_VARIABLE visualization_dependencies_missing)
        if(visualization_dependencies_missing)
            message(FATAL_ERROR "Visualization tests require: python -m pip install -r requirements.txt")
        endif()
        add_test(NAME test_visualization
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_visualization.py"
                --pipeline $<TARGET_FILE:perception_pipeline>)
        set_tests_properties(test_visualization PROPERTIES LABELS "python;visualization" TIMEOUT 60
            ENVIRONMENT "MPLCONFIGDIR=${CMAKE_CURRENT_BINARY_DIR}/python-cache/matplotlib;PYTHONDONTWRITEBYTECODE=1")
    endif()
else()
    if(AUTONOMY_TEST_VISUALIZATION)
        message(FATAL_ERROR "Visualization tests require Python 3.10 or newer")
    endif()
    message(WARNING "Python 3.10+ not found: workflow and Python tests are unavailable")
endif()

endif() # BUILD_TESTING
