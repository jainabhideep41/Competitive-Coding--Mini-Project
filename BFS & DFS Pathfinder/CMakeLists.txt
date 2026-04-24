cmake_minimum_required(VERSION 3.14)
project(DAA_Pathfinder LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Output executable to bin/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)

# ── SFML (dynamic linking – avoids MSVCRT vs UCRT static lib clash) ──────────
set(SFML_ROOT "${CMAKE_SOURCE_DIR}/SFML")

if(NOT EXISTS "${SFML_ROOT}/include/SFML/Graphics.hpp")
    message(FATAL_ERROR
        "\n\n  SFML folder not found at: ${SFML_ROOT}\n"
        "  Place the extracted SFML folder (renamed to 'SFML') in the project root.\n")
endif()

message(STATUS "SFML found at: ${SFML_ROOT}")

# ── Main Executable ───────────────────────────────────────────────────────────
set(SOURCES
    src/main.cpp
    src/graph.cpp
    src/map_parser.cpp
    src/bfs.cpp
    src/dfs.cpp
    src/renderer.cpp
)

add_executable(DAA_Pathfinder ${SOURCES})

target_include_directories(DAA_Pathfinder PRIVATE
    include
    "${SFML_ROOT}/include"
)

# Link against SFML import libs (dynamic – uses the .dll at runtime)
target_link_libraries(DAA_Pathfinder
    "${SFML_ROOT}/lib/libsfml-graphics.a"
    "${SFML_ROOT}/lib/libsfml-window.a"
    "${SFML_ROOT}/lib/libsfml-system.a"
)

# ── Copy SFML DLLs next to the .exe ──────────────────────────────────────────
if(WIN32)
    file(GLOB SFML_DLLS "${SFML_ROOT}/bin/*.dll")
    foreach(DLL ${SFML_DLLS})
        add_custom_command(TARGET DAA_Pathfinder POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${DLL}"
                "$<TARGET_FILE_DIR:DAA_Pathfinder>"
        )
    endforeach()
endif()

# ── Test Executable (no SFML needed) ─────────────────────────────────────────
add_executable(test_algorithms
    src/test_algorithms.cpp
    src/graph.cpp
    src/bfs.cpp
    src/dfs.cpp
)
target_include_directories(test_algorithms PRIVATE include)
