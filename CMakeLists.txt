cmake_minimum_required(VERSION 3.16)
project(PredictionRouting LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(prediction_routing_sim
    src/main.cpp
    src/tcp.cpp
    src/coordinator.cpp
    src/edge_node.cpp
)

target_include_directories(prediction_routing_sim PRIVATE include)

if (WIN32)
    target_link_libraries(prediction_routing_sim PRIVATE ws2_32)
endif()

find_package(Threads REQUIRED)
target_link_libraries(prediction_routing_sim PRIVATE Threads::Threads)
