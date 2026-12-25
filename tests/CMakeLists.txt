cmake_minimum_required(VERSION 3.21)
project(OptimusLockVncTest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network)
set(OL_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)

add_executable(vnc_test
    vnc_test.cpp
    ${OL_SRC}/stream/ScreenStreamer.h
    ${OL_SRC}/stream/ScreenStreamer.cpp
    ${OL_SRC}/stream/ScreenReceiver.h
    ${OL_SRC}/stream/ScreenReceiver.cpp
)

target_include_directories(vnc_test PRIVATE ${OL_SRC})
target_link_libraries(vnc_test PRIVATE Qt6::Core Qt6::Gui Qt6::Network)
