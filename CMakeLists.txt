cmake_minimum_required(VERSION 3.20)
project(webgl_minimal)

set(CMAKE_CXX_STANDARD 17)

add_executable(webgl_minimal src/main.cpp)

if (EMSCRIPTEN)
    set_target_properties(webgl_minimal PROPERTIES
        SUFFIX ".html"
    )
    target_link_options(webgl_minimal PRIVATE
        -sUSE_WEBGL2=1
        -sFULL_ES3=1
        -sALLOW_MEMORY_GROWTH=1
        --shell-file "${CMAKE_SOURCE_DIR}/shell.html"
    )
endif()
