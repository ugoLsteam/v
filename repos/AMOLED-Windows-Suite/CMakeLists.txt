
cmake_minimum_required(VERSION 3.25)

project(AMOLED_Windows_Suite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(AMOLED-Windows-Suite
    src/main.cpp
)

if(MSVC)
    target_compile_options(AMOLED-Windows-Suite PRIVATE /W4 /permissive- /EHsc)
endif()
