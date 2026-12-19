cmake_minimum_required(VERSION 3.14)
project(IsraaBus CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# all classes except main.cpp form a library, shared by the server and the unit tests
file(GLOB_RECURSE IB_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(REMOVE_ITEM IB_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(israa_core STATIC ${IB_SOURCES})
target_include_directories(israa_core PUBLIC include)

find_package(Threads REQUIRED)
target_link_libraries(israa_core PUBLIC Threads::Threads)
if(WIN32)
  target_link_libraries(israa_core PUBLIC ws2_32)
  target_compile_definitions(israa_core PUBLIC _WIN32_WINNT=0x0A00)
endif()
if(MSVC)
  target_compile_options(israa_core PUBLIC /utf-8 /bigobj /W3)
else()
  target_compile_options(israa_core PRIVATE -Wall -Wextra)
endif()

add_executable(israa_bus src/main.cpp)
target_link_libraries(israa_bus PRIVATE israa_core)

# unit tests:  ctest  (or run ./israa_tests)
enable_testing()
add_executable(israa_tests tests/test_main.cpp)
target_link_libraries(israa_tests PRIVATE israa_core)
add_test(NAME unit_tests COMMAND israa_tests)
