cmake_minimum_required(VERSION 3.16)
project(vitaport_relay CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(vitaport_relay main.cpp)

if(WIN32)
  target_link_libraries(vitaport_relay PRIVATE ws2_32)
endif()
