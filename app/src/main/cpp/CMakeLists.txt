cmake_minimum_required(VERSION 3.22.1)
project("asample")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB_RECURSE SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_library(${CMAKE_PROJECT_NAME} SHARED
    ${SRC}
)

target_compile_options(${CMAKE_PROJECT_NAME}
    PRIVATE -O1
)

target_link_libraries(${CMAKE_PROJECT_NAME}
    EGL GLESv3
    android
    log
)