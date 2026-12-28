cmake_minimum_required(VERSION 3.14)
project(concurrent_etl CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(TSAN "Build with ThreadSanitizer" OFF)
add_compile_options(-Wall -Wextra)
if(TSAN)
  add_compile_options(-fsanitize=thread -g)
  add_link_options(-fsanitize=thread)
endif()

find_package(PostgreSQL REQUIRED)
find_package(Threads REQUIRED)

add_library(etl src/database.cpp src/transform.cpp src/pipeline.cpp)
target_include_directories(etl PUBLIC include)
target_link_libraries(etl PUBLIC PostgreSQL::PostgreSQL Threads::Threads)

add_executable(etl_engine src/main.cpp)
target_link_libraries(etl_engine PRIVATE etl)

enable_testing()
add_executable(unit_tests tests/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE etl)
add_test(NAME unit COMMAND unit_tests)
