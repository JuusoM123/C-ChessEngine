#include "TranspositionTable.h"
#include <cstring>
#include <iostream>

TranspositionTable::TranspositionTable(size_t sizeMB) {
    size_t sizeBytes = sizeMB * 1024 * 1024;
    numEntries = sizeBytes / sizeof(Entry);
    table = new Entry[numEntries];
    clear();
    std::cout << "TT initialized with " << numEntries << " entries (" << sizeMB << " MB)." << std::endl;
}

TranspositionTable::~TranspositionTable() {
    delete[] table;
}

void TranspositionTable::clear() {
    for (size_t i = 0; i < numEntries; ++i) {
        table[i].key.store(0, std::memory_order_relaxed);
        table[i].data.store(0, std::memory_order_relaxed);
    }
}

void TranspositionTable::store(unsigned long long key, int score, int depth, Flag flag, Move bestMove) {
    size_t index = key % numEntries;
    
    // Read current data to check depth
    unsigned long long currentData = table[index].data.load(std::memory_order_acquire);
    int currentDepth = (int)((currentData >> 48) & 0xFF);
    unsigned long long currentKey = table[index].key.load(std::memory_order_acquire);

    // Replacement strategy:
    // 1. Empty entry
    // 2. Same position, deeper or equal search
    // 3. Collision (different key), always replace (or could use age/depth check)
    // For simplicity and Lazy SMP, we just overwrite if depth is sufficient or it's a new position.
    
    if (currentKey == 0 || currentKey != key || depth >= currentDepth) {
        unsigned long long data = (unsigned long long)bestMove;
        data |= ((unsigned long long)(unsigned int)score) << 16; // Cast to unsigned int to preserve bits
        data |= ((unsigned long long)depth) << 48;
        data |= ((unsigned long long)flag) << 56;

        // IMPORTANT FOR MULTI-THREADING:
        // If we are overwriting a collision (different key), a reader could otherwise see
        // the old key with the new data (because key update happens last).
        // Invalidate the entry first to prevent false hits.
        if (currentKey != 0 && currentKey != key) {
            table[index].key.store(0, std::memory_order_release);
        }

        // Store data first, then publish key.
        table[index].data.store(data, std::memory_order_release);
        table[index].key.store(key, std::memory_order_release);
    }
}

bool TranspositionTable::probe(unsigned long long key, int depth, int alpha, int beta, int& score, Move& bestMove) {
    size_t index = key % numEntries;
    
    // Read key first with acquire semantics
    unsigned long long entryKey = table[index].key.load(std::memory_order_acquire);
    
    if (entryKey == key) {
        // Read data with acquire semantics
        unsigned long long data = table[index].data.load(std::memory_order_acquire);
        
        // Verify key didn't change (read with acquire again)
        if (table[index].key.load(std::memory_order_acquire) != key) {
            return false;
        }

        // Extract fields from data
        Move move = (Move)(data & 0xFFFF);
        int entryScore = (int)((data >> 16) & 0xFFFFFFFF);
        int entryDepth = (int)((data >> 48) & 0xFF);
        Flag entryFlag = (Flag)((data >> 56) & 0x3);
        
        // Only set output parameters after all verification passes
        bestMove = move;

        if (entryDepth >= depth) {
            if (entryFlag == EXACT) {
                score = entryScore;
                return true;
            }
            if (entryFlag == ALPHA && entryScore <= alpha) {
                score = entryScore;
                return true;
            }
            if (entryFlag == BETA && entryScore >= beta) {
                score = entryScore;
                return true;
            }
        }
    }
    return false;
}
