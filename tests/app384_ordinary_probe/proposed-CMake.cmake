# Inert opt-in recipe. Root chooses the existing reviewed application library;
# this file neither configures nor builds anything and registers no CTest job.
function(app384_add_ordinary_probe application_target)
  if(NOT TARGET "${application_target}")
    message(FATAL_ERROR "Pass an existing larch3 workspace library target")
  endif()
  find_package(Threads REQUIRED)
  add_executable(app384_ordinary_probe "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/probe.cpp")
  target_compile_features(app384_ordinary_probe PRIVATE cxx_std_20)
  target_link_libraries(app384_ordinary_probe PRIVATE "${application_target}" Threads::Threads)
endfunction()
