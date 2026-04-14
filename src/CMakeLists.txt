# This file was automatically generated for projects
# without default 'CMakeLists.txt' file.

FILE(GLOB_RECURSE common_sources ${CMAKE_SOURCE_DIR}/src/common/*.*)
FILE(GLOB_RECURSE app_sources ${CMAKE_SOURCE_DIR}/src/${BUILD_SRC_DIR}/*.*)

idf_component_register(SRCS ${common_sources} ${app_sources})
