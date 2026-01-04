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
