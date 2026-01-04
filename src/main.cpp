#include "Board.h"
#include "UI.h"
#include <filesystem>
#include <iostream>

int main(int argc, char* argv[]) {
    // Get the directory where the executable is located
    std::filesystem::path exePath = std::filesystem::path(argv[0]).parent_path();
    if (exePath.empty()) {
        exePath = std::filesystem::current_path();
    }
    
    Board board;
    UI ui(board, exePath.string());
    ui.run();
    return 0;
}
