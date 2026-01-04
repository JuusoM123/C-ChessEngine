#pragma once
#include <string>
#include <vector>
#include "Board.h"

class OpeningBook {
public:
    OpeningBook(const std::string& filename);
    Move getBookMove(Board& board);
    void updateGames(const std::string& sanMove);
    std::string moveToSAN(Board& board, Move move);
    void reset();

private:
    std::vector<std::vector<std::string>> games;
    std::vector<int> validGameIndices;
    int currentMoveIndex;
    
    void loadGames(const std::string& filename);
};
