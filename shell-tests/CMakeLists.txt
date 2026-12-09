cmake_minimum_required(VERSION 3.16)
project(ccparity CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

# loaded into CloudCompare with DYLD_INSERT_LIBRARIES (see run.sh)
add_library(ccparity SHARED probe.cpp)
target_link_libraries(ccparity PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
