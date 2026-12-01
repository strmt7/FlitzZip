cmake_minimum_required(VERSION 3.24)
project(FlitzZipCpuSchedulingTests LANGUAGES CXX)

enable_testing()
find_package(Threads REQUIRED)

add_executable(flitzzip_cpu_scheduling_tests ../cpp/test_main.cpp
                                             ../cpp/test_cpu_scheduling.cpp)
target_compile_features(flitzzip_cpu_scheduling_tests PRIVATE cxx_std_20)
set_property(TARGET flitzzip_cpu_scheduling_tests PROPERTY CXX_EXTENSIONS OFF)
target_compile_definitions(flitzzip_cpu_scheduling_tests
                           PRIVATE FLITZZIP_ENABLE_HIP=0)
if(WIN32)
  target_compile_definitions(flitzzip_cpu_scheduling_tests PRIVATE NOMINMAX)
endif()
target_include_directories(flitzzip_cpu_scheduling_tests PRIVATE ../../src)
target_link_libraries(flitzzip_cpu_scheduling_tests PRIVATE Threads::Threads)

foreach(
  case IN
  ITEMS shared_codec_worker_budget_boundaries
        shared_codec_worker_budget_aggregate_matrix
        parallel_ranges_balanced_extents
        parallel_ranges_join_before_exception_escape)
  add_test(NAME ${case} COMMAND flitzzip_cpu_scheduling_tests "=${case}")
  set_tests_properties(${case} PROPERTIES LABELS correctness)
endforeach()
