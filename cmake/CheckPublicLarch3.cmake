cmake_minimum_required(VERSION 3.31)

if(NOT DEFINED READELF OR NOT DEFINED BINARY)
  message(FATAL_ERROR "Public runtime audit requires READELF and BINARY")
endif()

execute_process(COMMAND "${READELF}" -W -d "${BINARY}"
  RESULT_VARIABLE status OUTPUT_VARIABLE dynamic ERROR_VARIABLE problem)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Could not inspect public Larch3: ${problem}")
endif()
if(dynamic MATCHES "\\((RPATH|RUNPATH)\\)")
  message(FATAL_ERROR "Public Larch3 must use the platform's runtime search path")
endif()
string(REGEX MATCHALL "\\(NEEDED\\)[^\n]*" dependencies "${dynamic}")
foreach(dependency IN LISTS dependencies)
  if(NOT dependency MATCHES "\\[lib(c\\.so(\\.6)?|pthread\\.so\\.0)\\]$")
    message(FATAL_ERROR "Unexpected public Larch3 dynamic dependency: ${dependency}")
  endif()
endforeach()

# The Linux baseline keeps the C startup ABI, compiler byte operations and
# libogi's platform adapters. openat and mkdirat keep refit staging relative
# to the owned directory. The product has no heap or FILE stream import.
set(platform_symbols
  __errno_location __libc_start_main
  clock_gettime close fchmod fcntl fstat isatty link lstat madvise
  memcmp memcpy memmove memset mkdir mkdirat mkdtemp mkostemp mkstemp mmap munmap
  nanosleep open openat pthread_attr_destroy pthread_attr_init pthread_attr_setaffinity_np
  pthread_attr_setstack pthread_attr_setstacksize pthread_cond_destroy pthread_cond_init
  pthread_cond_signal pthread_cond_timedwait pthread_condattr_destroy
  pthread_condattr_init pthread_condattr_setclock pthread_create
  pthread_getspecific pthread_join pthread_key_create pthread_mutex_destroy
  pthread_mutex_lock pthread_mutex_unlock pthread_setspecific
  read realpath rmdir sched_getaffinity sched_setaffinity stat strlen syscall sysconf
  unlink unlinkat write)
# Optional ELF CRT hooks may be undefined weak references on other toolchains.
set(optional_crt __cxa_finalize __gmon_start__ _ITM_deregisterTMCloneTable _ITM_registerTMCloneTable)

execute_process(COMMAND "${READELF}" -W --dyn-syms "${BINARY}"
  RESULT_VARIABLE status OUTPUT_VARIABLE symbols ERROR_VARIABLE problem)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Could not inspect public Larch3 imports: ${problem}")
endif()
string(REPLACE "\n" ";" rows "${symbols}")
foreach(row IN LISTS rows)
  if(row MATCHES "[ \t]UND[ \t]+([^@ \t]+)")
    set(symbol "${CMAKE_MATCH_1}")
    if(symbol IN_LIST platform_symbols OR (row MATCHES "[ \t]WEAK[ \t]" AND symbol IN_LIST optional_crt))
      continue()
    endif()
    message(FATAL_ERROR "Unexpected public Larch3 runtime import: ${symbol}")
  endif()
endforeach()
