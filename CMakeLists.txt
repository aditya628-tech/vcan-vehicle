cmake_minimum_required(VERSION 3.16)
project(vcan_vehicle C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Shared headers (can_socket.hpp)
add_library(can_common INTERFACE)
target_include_directories(can_common INTERFACE src/common)

# Code generated from dbc/vehicle.dbc
add_library(vehicle_dbc STATIC src/generated/vehicle.c)
target_include_directories(vehicle_dbc PUBLIC src/generated)

# Helper so each program is one line
function(add_vehicle_program name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE can_common vehicle_dbc)
  target_compile_options(${name} PRIVATE -Wall -Wextra)
endfunction()

add_vehicle_program(engine_ecu       src/ecus/engine_ecu.cpp)
add_vehicle_program(wheel_speed_ecu  src/ecus/wheel_speed_ecu.cpp)
add_vehicle_program(logger           src/logger/logger.cpp)