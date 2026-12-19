cmake_minimum_required(VERSION 3.31)
# Root CMakeLists.txt for an exported public source snapshot.
project(Larch3 VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(LARCH3_SANITIZER "none" CACHE STRING "none, address, undefined, or thread")
set(LARCH3_PUBLIC_RELEASE ON)
set(LARCH3_PRODUCTION ON)
set(LARCH3_RESEARCH_CONTROLS OFF)
option(BUILD_TESTING "Build the focused Larch3 regression tests" OFF)
include(CTest)

include(cmake/Larch3Production.cmake)
