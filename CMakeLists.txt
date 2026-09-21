cmake_minimum_required(VERSION 3.16)
project(kinexon_sim VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile commands for language servers
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default to Release if not specified
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

# Compiler warnings
if(MSVC)
  add_compile_options(/W4 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Build options
option(BUILD_VIEWER "Build OpenCV-based viewer targets" ON)
option(BUILD_BENCHMARKS "Build micro-benchmarks" ON)
option(BUILD_TESTS "Build unit and CLI tests (downloads GoogleTest)" ON)
option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(ENABLE_COVERAGE "Enable gcov code coverage instrumentation" OFF)

if(ENABLE_SANITIZERS AND NOT MSVC)
  message(STATUS "Enabling AddressSanitizer and UndefinedBehaviorSanitizer")
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

if(ENABLE_COVERAGE AND NOT MSVC)
  message(STATUS "Enabling code coverage instrumentation")
  add_compile_options(--coverage -O0 -g)
  add_link_options(--coverage)
endif()

enable_testing()

# ============================================================================
# Dependencies
# ============================================================================
find_package(Protobuf REQUIRED)
if(BUILD_VIEWER)
  find_package(OpenCV REQUIRED)
endif()
find_package(Threads REQUIRED)

include(FetchContent)

# Extracted URL downloads get the extraction time as their timestamp (CMake >= 3.24 warns otherwise).
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

find_package(cppzmq QUIET)
if(NOT cppzmq_FOUND)
  set(CPPZMQ_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    cppzmq
    GIT_REPOSITORY https://github.com/zeromq/cppzmq.git
    GIT_TAG v4.10.0
  )
  FetchContent_MakeAvailable(cppzmq)
endif()

# ============================================================================
# 1. Shared Protocol Buffers Library (kinexon_proto)
# ============================================================================
set(PROTO_FILES proto/position.proto)
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILES})

add_library(kinexon_proto STATIC ${PROTO_SRCS} ${PROTO_HDRS})
target_include_directories(kinexon_proto PUBLIC
    ${CMAKE_CURRENT_BINARY_DIR}
    ${Protobuf_INCLUDE_DIRS}
)
target_link_libraries(kinexon_proto PUBLIC ${Protobuf_LIBRARIES})

# ============================================================================
# 2. Shared ZeroMQ Transport Library (kinexon_zmq)
# ============================================================================
add_library(kinexon_zmq INTERFACE)
target_include_directories(kinexon_zmq INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/lib)
target_link_libraries(kinexon_zmq INTERFACE cppzmq)

# ============================================================================
# 3. Simple Generator Executable (generator/simple/)
# ============================================================================
add_executable(simple
    generator/simple/main.cpp
    generator/simple/simple_engine.h
    generator/simple/simple_generator_config.h
    generator/simple/simple_player.h
)
target_include_directories(simple PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/generator/simple)
target_link_libraries(simple PRIVATE kinexon_proto kinexon_zmq Threads::Threads)

# ============================================================================
# 4. Subscriber Executable (subscriber/)
# ============================================================================
add_executable(subscriber
    subscriber/main.cpp
    subscriber/sensor_state.h
    subscriber/subscriber_engine.h
)
target_include_directories(subscriber PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/subscriber)
target_link_libraries(subscriber PRIVATE kinexon_proto kinexon_zmq)

# ============================================================================
# 5. Simple Viewer Executable (viewer/simple/)
# ============================================================================
if(BUILD_VIEWER)
  add_executable(simple_viewer
      viewer/simple/main.cpp
      viewer/simple/simple_view_config.h
      viewer/simple/command_line_parser.h
      viewer/simple/simple_sensor_track.h
      viewer/simple/track_manager.h
      viewer/simple/input_controller.h
      viewer/simple/snapshot_runner.h
      viewer/simple/viewer_window.h
      viewer/simple/player_renderer.h
      viewer/simple/hud_renderer.h
      viewer/simple/pitch_renderer.h
      viewer/simple/scene_renderer.h
      viewer/simple/standard_pitch.h
      viewer/simple/fifa.h
      viewer/simple/nba.h
      viewer/simple/stadium_preset.h
      viewer/simple/simple_viewer_engine.h
  )
  target_include_directories(simple_viewer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/viewer/simple ${OpenCV_INCLUDE_DIRS})
  target_link_libraries(simple_viewer PRIVATE kinexon_proto kinexon_zmq ${OpenCV_LIBS})

  # Convenient viewer alias: a copy of simple_viewer rather than a second full compilation
  add_custom_target(viewer ALL
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
              $<TARGET_FILE:simple_viewer>
              $<TARGET_FILE_DIR:simple_viewer>/viewer$<TARGET_FILE_SUFFIX:simple_viewer>
      DEPENDS simple_viewer
      COMMENT "Creating viewer alias for simple_viewer"
  )
endif()

# ============================================================================
# 6. Automated Unit Tests (GoogleTest)
# ============================================================================
if(BUILD_TESTS)
  FetchContent_Declare(
      googletest
      URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
  )
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  # Simple Generator Unit Tests
  add_executable(simple_tests
      generator/simple/tests/simple_player_test.cpp
      generator/simple/tests/simple_engine_test.cpp
      generator/simple/tests/simple_generator_config_test.cpp
  )
  target_include_directories(simple_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/generator/simple)
  target_link_libraries(simple_tests PRIVATE kinexon_proto kinexon_zmq GTest::gtest_main)
  add_test(NAME SimpleTests COMMAND simple_tests)

  # Subscriber Unit Tests
  add_executable(subscriber_tests
      subscriber/tests/sensor_state_test.cpp
      subscriber/tests/subscriber_engine_test.cpp
  )
  target_include_directories(subscriber_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/subscriber)
  target_link_libraries(subscriber_tests PRIVATE kinexon_proto kinexon_zmq GTest::gtest_main)
  add_test(NAME SubscriberTests COMMAND subscriber_tests)

  # Simple Viewer Unit Tests
  if(BUILD_VIEWER)
    add_executable(simple_viewer_tests
        viewer/simple/tests/simple_view_config_test.cpp
        viewer/simple/tests/command_line_parser_test.cpp
        viewer/simple/tests/simple_sensor_track_test.cpp
        viewer/simple/tests/track_manager_test.cpp
        viewer/simple/tests/input_controller_test.cpp
        viewer/simple/tests/snapshot_runner_test.cpp
        viewer/simple/tests/viewer_window_test.cpp
        viewer/simple/tests/pitch_renderer_test.cpp
        viewer/simple/tests/player_renderer_test.cpp
        viewer/simple/tests/hud_renderer_test.cpp
        viewer/simple/tests/scene_renderer_test.cpp
        viewer/simple/tests/simple_viewer_engine_test.cpp
    )
    target_include_directories(simple_viewer_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/viewer/simple ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(simple_viewer_tests PRIVATE kinexon_proto kinexon_zmq ${OpenCV_LIBS} GTest::gtest_main)
    add_test(NAME SimpleViewerTests COMMAND simple_viewer_tests)
  endif()

  # ZeroMQ Transport Library Unit Tests
  add_executable(zmq_tests lib/zmq/tests/zmq_test.cpp)
  target_include_directories(zmq_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)
  target_link_libraries(zmq_tests PRIVATE kinexon_proto kinexon_zmq GTest::gtest_main)
  add_test(NAME ZmqTests COMMAND zmq_tests)

  # Utility Library Unit Tests
  add_executable(util_tests lib/util/tests/util_test.cpp)
  target_include_directories(util_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)
  target_link_libraries(util_tests PRIVATE kinexon_zmq GTest::gtest_main)
  add_test(NAME UtilTests COMMAND util_tests)

  # CLI Integration Tests
  add_test(NAME SimpleCliHelp COMMAND simple --help)
  add_test(NAME SimpleCliInvalidArg COMMAND simple --invalid-arg)
  set_tests_properties(SimpleCliInvalidArg PROPERTIES WILL_FAIL TRUE)

  add_test(NAME SubscriberCliHelp COMMAND subscriber --help)
  add_test(NAME SubscriberCliInvalidArg COMMAND subscriber --invalid-arg)
  set_tests_properties(SubscriberCliInvalidArg PROPERTIES WILL_FAIL TRUE)
  add_test(NAME SubscriberCliMissingEndpoint COMMAND subscriber -e)
  set_tests_properties(SubscriberCliMissingEndpoint PROPERTIES WILL_FAIL TRUE)

  # Transport errors must exit cleanly with an error (a crash/abort fails WILL_FAIL tests too).
  add_test(NAME SimpleCliBadEndpoint COMMAND simple -e bogus://endpoint)
  add_test(NAME SubscriberCliBadEndpoint COMMAND subscriber -e bogus://endpoint)
  set_tests_properties(SimpleCliBadEndpoint SubscriberCliBadEndpoint PROPERTIES WILL_FAIL TRUE)

  if(BUILD_VIEWER)
    add_test(NAME SimpleViewerCliHelp COMMAND simple_viewer --help)
    add_test(NAME SimpleViewerCliInvalidArg COMMAND simple_viewer --length invalid)
    set_tests_properties(SimpleViewerCliInvalidArg PROPERTIES WILL_FAIL TRUE)
    add_test(NAME SimpleViewerCliUnknownArg COMMAND simple_viewer --bogus-flag)
    set_tests_properties(SimpleViewerCliUnknownArg PROPERTIES WILL_FAIL TRUE)
    add_test(NAME SimpleViewerCliBadEndpoint COMMAND simple_viewer -e bogus://endpoint)
    set_tests_properties(SimpleViewerCliBadEndpoint PROPERTIES WILL_FAIL TRUE)
    add_test(NAME SimpleViewerCliSnapshot
             COMMAND simple_viewer --snapshot ${CMAKE_CURRENT_BINARY_DIR}/cli_test.png --frames 1)
    add_test(NAME SimpleViewerCliSnapshotBadExtension
             COMMAND simple_viewer --snapshot ${CMAKE_CURRENT_BINARY_DIR}/cli_test.unsupported
                     --duration 0.1)
    set_tests_properties(SimpleViewerCliSnapshotBadExtension PROPERTIES WILL_FAIL TRUE)
  endif()

  add_test(NAME SimpleCliInvalidLength COMMAND simple --length abc)
  set_tests_properties(SimpleCliInvalidLength PROPERTIES WILL_FAIL TRUE)
  add_test(NAME SimpleCliNegativePlayers COMMAND simple -n -1)
  set_tests_properties(SimpleCliNegativePlayers PROPERTIES WILL_FAIL TRUE)

  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME CliLifecycleTests COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/test_cli_lifecycle.py ${CMAKE_CURRENT_BINARY_DIR})
  endif()

  # Configure LeakSanitizer suppressions automatically for all test targets
  if(ENABLE_SANITIZERS)
    set(ALL_TEST_NAMES SimpleTests SubscriberTests ZmqTests UtilTests)
    if(BUILD_VIEWER)
      list(APPEND ALL_TEST_NAMES SimpleViewerTests)
    endif()
    set_tests_properties(${ALL_TEST_NAMES}
        PROPERTIES ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tools/lsan.supp"
    )
  endif()
endif()  # BUILD_TESTS

# ============================================================================
# 7. Performance Micro-Benchmarks
# ============================================================================
if(BUILD_BENCHMARKS)
  add_executable(benchmark_simple benchmark/benchmark_simple.cpp)
  target_include_directories(benchmark_simple PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/generator/simple
      ${CMAKE_CURRENT_SOURCE_DIR}/subscriber
  )
  target_link_libraries(benchmark_simple PRIVATE kinexon_proto Threads::Threads)
endif()

