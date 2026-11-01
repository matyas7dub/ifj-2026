cmake_minimum_required(VERSION 4.0)
project(ifj_2026 C)

set(CMAKE_C_STANDARD 11)

include_directories(.)

add_executable(ifj_2026
        main.c
        scanner.c
        scanner.h)
