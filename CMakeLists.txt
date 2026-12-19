cmake_minimum_required(VERSION 3.16)
get_filename_component(project_parent "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)
# Keep ESP-IDF and RainMaker version probes inside this standalone project.
set(ENV{GIT_CEILING_DIRECTORIES} "${project_parent}")
set(PROJECT_VER "1.0.0")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(baby_monitor)
