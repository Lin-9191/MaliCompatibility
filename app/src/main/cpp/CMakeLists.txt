cmake_minimum_required(VERSION 3.22.1)

project(MaliCompatibility)

add_library(
    mali_diagnostics
    SHARED
    native-lib.cpp
)

find_library(
    vulkan-lib
    vulkan
)

target_link_libraries(
    mali_diagnostics
    ${vulkan-lib}
    log
)

