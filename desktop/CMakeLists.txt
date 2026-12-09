cmake_minimum_required(VERSION 3.16)
project(aether_desktop CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(DSP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../dsp)
file(GLOB DSP_SOURCES CONFIGURE_DEPENDS ${DSP_DIR}/*.cpp)

# Same numeric rules as the firmware: no -ffast-math, FMA contraction allowed.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  set(AETHER_WARNINGS -Wall -Wextra -Wshadow -Wdouble-promotion)
  set(AETHER_DSP_FLAGS -ffp-contract=fast -fno-math-errno)
endif()

add_library(aether_dsp STATIC ${DSP_SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/support/empty.cpp)
target_include_directories(aether_dsp PUBLIC ${DSP_DIR})
target_compile_options(aether_dsp PRIVATE ${AETHER_WARNINGS} ${AETHER_DSP_FLAGS})

enable_testing()

add_executable(test_common tests/test_common.cpp)
target_link_libraries(test_common PRIVATE aether_dsp)
target_compile_options(test_common PRIVATE ${AETHER_WARNINGS})
add_test(NAME common COMMAND test_common)
