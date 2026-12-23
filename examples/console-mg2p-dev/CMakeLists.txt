cmake_minimum_required(VERSION 3.16)

get_filename_component(MG2P_COMPONENT_DIR "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

set(EXTRA_COMPONENT_DIRS
    "${MG2P_COMPONENT_DIR}"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(console-mg2p-dev)
