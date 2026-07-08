cmake_minimum_required(VERSION 3.16)
project(PredictionRouting LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)

add_library(predictionrouting_core
    src/tcp.cpp
    src/coordinator.cpp
    src/edge_node.cpp
    src/inference.cpp
)

target_include_directories(predictionrouting_core PUBLIC include)

if (WIN32)
    target_link_libraries(predictionrouting_core PUBLIC ws2_32)
elseif (UNIX AND NOT APPLE)
    target_link_libraries(predictionrouting_core PUBLIC dl)
endif()

find_package(Threads REQUIRED)
target_link_libraries(predictionrouting_core PUBLIC Threads::Threads)

add_executable(prediction_coordinator src/coordinator_main.cpp)
add_executable(prediction_node src/node_main.cpp)

target_link_libraries(prediction_coordinator PRIVATE predictionrouting_core)
target_link_libraries(prediction_node PRIVATE predictionrouting_core)

add_library(predictionrouting_sample_plugin SHARED
    plugins/sample_inference_plugin.cpp
)

target_include_directories(predictionrouting_sample_plugin PRIVATE include)

add_executable(predictionrouting_tests
    tests/protocol_tests.cpp
)

target_link_libraries(predictionrouting_tests PRIVATE predictionrouting_core)

add_test(NAME protocol_tests COMMAND predictionrouting_tests)
