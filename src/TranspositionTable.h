#pragma once
#include "Board.h"
#include <atomic>

class TranspositionTable {
public:
    enum Flag {
        EXACT,
        ALPHA,
        BETA
    };

    struct Entry {
        std::atomic<unsigned long long> key;
        std::atomic<unsigned long long> data; // Packed: move(16), score(16), depth(8), flag(2)
    };

    TranspositionTable(size_t sizeMB);
    ~TranspositionTable();

    void clear();
    void store(unsigned long long key, int score, int depth, Flag flag, Move bestMove);
    bool probe(unsigned long long key, int depth, int alpha, int beta, int& score, Move& bestMove);

private:
    Entry* table;
    size_t numEntries;
};
