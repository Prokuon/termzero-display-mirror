cmake_minimum_required(VERSION 3.20)

project(termzero_display_mirror LANGUAGES C)

include(CTest)
enable_testing()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(termzero_display_mirror_core STATIC
  src/diff.c
  src/ili9341.c
  src/linux_fbdev.c
  src/linux_ili9341.c
  src/sysfs_gpio.c
)

target_include_directories(termzero_display_mirror_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(termzero_display_mirror_core PRIVATE _DEFAULT_SOURCE)

add_executable(termzero-display-mirror src/main.c)
target_link_libraries(termzero-display-mirror
  PRIVATE termzero_display_mirror_core
)
target_compile_definitions(termzero-display-mirror PRIVATE _DEFAULT_SOURCE)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(termzero_display_mirror_core PRIVATE
    -Wall -Wextra -Wpedantic
  )
  target_compile_options(termzero-display-mirror PRIVATE
    -Wall -Wextra -Wpedantic
  )
endif()

if(BUILD_TESTING)
  add_executable(test_diff tests/test_diff.c)
  target_link_libraries(test_diff PRIVATE termzero_display_mirror_core)
  add_test(NAME test_diff COMMAND test_diff)

  add_executable(test_ili9341 tests/test_ili9341.c)
  target_link_libraries(test_ili9341 PRIVATE termzero_display_mirror_core)
  add_test(NAME test_ili9341 COMMAND test_ili9341)
endif()
