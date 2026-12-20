include(ExternalProject)

set(LARCH3_CKIT_GIT_REPOSITORY "https://github.com/ognian-/ckit-dist.git" CACHE STRING
  "Git repository to fetch Ckit from")
set(LARCH3_CKIT_GIT_TAG "1719a57c50e123839b8b3b064de22117d1e7e486" CACHE STRING
  "Ckit revision to fetch")

set(larch3_dependencies "${CMAKE_CURRENT_BINARY_DIR}/_deps")
set(larch3_dependency_prefix "${larch3_dependencies}/install")
set(larch3_inner_build "${CMAKE_CURRENT_BINARY_DIR}/_build")
set(larch3_child_args)
foreach(setting IN ITEMS CMAKE_CXX_COMPILER CMAKE_CXX_COMPILER_LAUNCHER
                         CMAKE_MAKE_PROGRAM CMAKE_TOOLCHAIN_FILE CMAKE_BUILD_TYPE
                         CMAKE_CXX_FLAGS CMAKE_EXE_LINKER_FLAGS)
  if(DEFINED ${setting})
    string(REPLACE ";" "|" value "${${setting}}")
    list(APPEND larch3_child_args "-D${setting}:STRING=${value}")
  endif()
endforeach()

ExternalProject_Add(larch3_ckit
  PREFIX "${larch3_dependencies}/ckit"
  INSTALL_DIR "${larch3_dependency_prefix}"
  GIT_REPOSITORY "${LARCH3_CKIT_GIT_REPOSITORY}"
  GIT_TAG "${LARCH3_CKIT_GIT_TAG}"
  UPDATE_DISCONNECTED TRUE
  LIST_SEPARATOR "|"
  CMAKE_ARGS ${larch3_child_args}
    "-DCMAKE_INSTALL_PREFIX:PATH=<INSTALL_DIR>"
    "-DCKIT_FETCH_LIBOGI:STRING=ON"
    "-DCKIT_BUILD_TESTS:BOOL=OFF"
    "-DCKIT_INSTALL:BOOL=ON"
    "-DCKIT_SANITIZER:STRING=${LARCH3_SANITIZER}"
    "-DOGI_BUILD_IO:BOOL=ON"
    "-DOGI_BUILD_MEMORY:BOOL=ON"
    "-DOGI_BUILD_NATURAL:BOOL=${LARCH3_RESEARCH_CONTROLS}"
    "-DBUILD_TESTING:BOOL=OFF")

if(NOT DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()
foreach(setting IN ITEMS CMAKE_INSTALL_BINDIR CMAKE_INSTALL_DATADIR CMAKE_INSTALL_DOCDIR)
  if(DEFINED ${setting})
    list(APPEND larch3_child_args "-D${setting}:PATH=${${setting}}")
  endif()
endforeach()
ExternalProject_Add(larch3
  PREFIX "${larch3_dependencies}/larch3"
  SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}"
  BINARY_DIR "${larch3_inner_build}"
  DOWNLOAD_COMMAND ""
  INSTALL_COMMAND ""
  BUILD_ALWAYS TRUE
  DEPENDS larch3_ckit
  LIST_SEPARATOR "|"
  CMAKE_ARGS ${larch3_child_args}
    "-DCMAKE_PREFIX_PATH:PATH=${larch3_dependency_prefix}"
    "-DCMAKE_INSTALL_PREFIX:PATH=${CMAKE_INSTALL_PREFIX}"
    "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY:PATH=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
    "-DLARCH3_SANITIZER:STRING=${LARCH3_SANITIZER}"
    "-DLARCH3_FETCH_CKIT:STRING=OFF"
    "-DLARCH3_PRODUCTION:BOOL=ON"
    "-DLARCH3_RESEARCH_CONTROLS:BOOL=${LARCH3_RESEARCH_CONTROLS}"
    "-DCMAKE_DISABLE_FIND_PACKAGE_Python3:BOOL=${CMAKE_DISABLE_FIND_PACKAGE_Python3}"
    "-DBUILD_TESTING:BOOL=${BUILD_TESTING}")

install(CODE "include(\"${larch3_inner_build}/cmake_install.cmake\")")
if(BUILD_TESTING)
  add_test(NAME Larch3_Regressions
    COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${larch3_inner_build}"
            --build-config "$<CONFIG>" --output-on-failure --no-tests=error)
endif()
