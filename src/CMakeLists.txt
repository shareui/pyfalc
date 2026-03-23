cmake_minimum_required(VERSION 3.20)

add_library(pyfalc_core STATIC
    lexer/token.cpp
    lexer/lexer.cpp
)

target_include_directories(pyfalc_core PUBLIC
    ${CMAKE_SOURCE_DIR}/include
)
