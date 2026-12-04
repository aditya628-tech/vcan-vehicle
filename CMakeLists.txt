cmake_minimum_required(VERSION 3.16)
project(vcan_vehicle CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

# Shared headers (can_socket.hpp)
add_library(can_common INTERFACE)
target_include_directories(can_common INTERFACE src/common)

add_executable(engine_ecu src/ecus/engine_ecu.cpp)
target_link_libraries(engine_ecu PRIVATE can_common)

add_executable(logger src/logger/logger.cpp)
target_link_libraries(logger PRIVATE can_common)