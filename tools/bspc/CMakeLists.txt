cmake_minimum_required(VERSION 3.16)

project(ce_bspc VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE CE_BSPC_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp"
)

add_executable(ce_bspc ${CE_BSPC_SOURCES})

target_link_directories(ce_bspc glm::glm)

target_include_directories(ce_bspc
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)