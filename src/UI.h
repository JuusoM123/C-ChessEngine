#ifndef UI_H
#define UI_H

#include "Board.h"
#include <string>
#include "OpeningBook.h"
#include "TranspositionTable.h"
#include <thread>
#include <vector>
#include <atomic>
#include <memory>

class UI {
public:
    UI(Board& board, const std::string& exeDir = ".");
    void run();

private:
    Board& board;
    OpeningBook book;
    TranspositionTable tt;
    bool positionValid = true;
    bool bookEnabled = true;

    // UCI options (only Threads is supported right now)
    int uciThreads = std::thread::hardware_concurrency();
    
    void printHelp();
    void handleInput(const std::string& input);
    int parseSquare(const std::string& squareStr);
    std::string formatMove(Move move);
};

#endif
