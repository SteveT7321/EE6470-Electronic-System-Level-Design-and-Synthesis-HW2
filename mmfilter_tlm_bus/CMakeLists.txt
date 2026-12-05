cmake_minimum_required(VERSION 3.5)

project (mmfilter)

set (CMAKE_PREFIX_PATH $ENV{SYSTEMC_HOME})
find_package(SystemCLanguage CONFIG REQUIRED)

set (CMAKE_CXX_STANDARD ${SystemC_CXX_STANDARD} CACHE STRING
     "C++ standard to build all targets.")
set (CMAKE_CXX_STANDARD_REQUIRED ${SystemC_CXX_STANDARD_REQUIRED} CACHE BOOL
     "The with CMAKE_CXX_STANDARD selected C++ standard is a requirement.")

# Clock period = 1 ns
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -Wall -D CLOCK_PERIOD=1.0 -D QUANTUM_KEEPER -D USE_BUS")

file(GLOB SRC "*.cpp")
add_executable(mmfilter ${SRC})
target_link_libraries(mmfilter SystemC::systemc)

foreach(IMG house cameraman)
  add_custom_command(OUTPUT ${IMG}_noise_out.bmp
    COMMAND ./mmfilter ${CMAKE_SOURCE_DIR}/${IMG}_noise.bmp ./${IMG}_noise_out.bmp
    DEPENDS mmfilter
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endforeach()
add_custom_target(run DEPENDS house_noise_out.bmp cameraman_noise_out.bmp)

# Compare the outputs with the golden images of the reference model
add_custom_target(check
  COMMAND diff -s ${CMAKE_BINARY_DIR}/house_noise_out.bmp ../golden/house_golden.bmp
  COMMAND diff -s ${CMAKE_BINARY_DIR}/cameraman_noise_out.bmp ../golden/cameraman_golden.bmp
  DEPENDS run
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
