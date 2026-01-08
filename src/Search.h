#ifndef SEARCH_H
#define SEARCH_H

#include "Board.h"
#include "TranspositionTable.h"
#include <chrono>
#include <atomic>

class Search{
public:
    Search(TranspositionTable& tt, std::atomic<bool>& stopFlag, std::atomic<unsigned long long>& globalNodes, bool silent = false) 
        : tt(tt), stop(stopFlag), globalNodes(globalNodes), silent(silent) {}
    Move search(Board &board, int maxDepth, int timeLimitMs = 0);
    static const int MAX_DEPTH = 64;
    Move killerMoves[MAX_DEPTH][2];
    void clearKillers();
    int historyTable[2][64][64];
    void clearHistory();
    void updateHistory(int side, int from, int to, int depth, int bonus);
private:
    TranspositionTable& tt;
    unsigned long long localNodes;
    std::atomic<unsigned long long>& globalNodes;
    std::chrono::time_point<std::chrono::high_resolution_clock> startTime;
    int timeLimit;
    std::atomic<bool>& stop;
    bool silent;

    void checkTime();
    int alphaBeta(Board &board, int alpha, int beta, int depth, int ply, bool isPvNode = true);
    int quiescence(Board &board, int alpha, int beta, int ply);
    void sortMoves(Board &board, Board::MoveList &moves, int ply, Move ttMove = 0);
    int scoreMove(Board &board, Move move, int ply, Move ttMove = 0);
};

#endif
