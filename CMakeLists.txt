cmake_minimum_required(VERSION 3.10)

# Project name and version
project(ChessEngine VERSION 1.0)

# Specify the C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Add the executable
# We list all the source files here
add_executable(ChessEngine 
    src/main.cpp
    src/Board.cpp
    src/UI.cpp
    src/Search.cpp
    src/Evaluation.cpp
    src/OpeningBook.cpp
    src/TranspositionTable.cpp
)

# Include the src directory so we can include headers easily
target_include_directories(ChessEngine PUBLIC src)

# Baseline variant for A/B testing (disables recent tactical extensions)
add_executable(ChessEngine_baseline
    src/main.cpp
    src/Board.cpp
    src/UI.cpp
    src/Search.cpp
    src/Evaluation.cpp
    src/OpeningBook.cpp
    src/TranspositionTable.cpp
)

target_include_directories(ChessEngine_baseline PUBLIC src)
target_compile_definitions(ChessEngine_baseline PRIVATE
    ENABLE_ROOT_CHECK_EXTENSION=0
    ENABLE_GIVESCHECK_EXTENSION=0
    ENABLE_QUIET_CHECKS_QSEARCH=0
)

if (MINGW OR MSYS)
    # MinGW builds on Windows need their runtime DLLs next to the executable
    get_filename_component(MINGW_RUNTIME_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(MINGW_RUNTIME_DLLS)

    foreach(dll_name libstdc++-6.dll libgcc_s_seh-1.dll)
        unset(_runtime_path CACHE)
        find_file(_runtime_path
            NAMES ${dll_name}
            PATHS "${MINGW_RUNTIME_DIR}"
            NO_DEFAULT_PATH
        )
        if (_runtime_path AND NOT _runtime_path STREQUAL "_runtime_path-NOTFOUND")
            list(APPEND MINGW_RUNTIME_DLLS "${_runtime_path}")
        else()
            message(WARNING "Could not locate ${dll_name} near ${CMAKE_CXX_COMPILER}; the built engine may miss runtime dependencies.")
        endif()
    endforeach()

    if (MINGW_RUNTIME_DLLS)
        foreach(engine_target ChessEngine ChessEngine_baseline)
            add_custom_command(TARGET ${engine_target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${MINGW_RUNTIME_DLLS}
                    $<TARGET_FILE_DIR:${engine_target}>
                COMMENT "Copying MinGW runtime DLLs for ${engine_target}"
            )
        endforeach()
    endif()
endif()
