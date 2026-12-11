cmake_minimum_required(VERSION 3.16)

project(ce_bspc VERSION 1.0.0 LANGUAGES CXX)

find_package(glm CONFIG REQUIRED)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE CE_BSPC_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp"
)

add_executable(ce_bspc ${CE_BSPC_SOURCES})

target_link_libraries(
    ce_bspc 
    glm::glm
    ce_common
)

target_include_directories(ce_bspc
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

# Add a standalone brush split test executable
file(GLOB_RECURSE CE_BSPC_TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
)

add_executable(ce_bspc_test ${CE_BSPC_TEST_SOURCES})

target_link_libraries(
    ce_bspc_test
    glm::glm
    ce_common
)

target_include_directories(ce_bspc_test
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

# Link brush geometry implementation files into the test executable
target_sources(ce_bspc_test
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/source/geometry/brush.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/geometry/geometry.cpp"
)

# Register the test with CTest
enable_testing()
add_test(NAME ce_bspc_test COMMAND ce_bspc_test)