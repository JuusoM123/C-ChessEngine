#ifndef EVALUATION_H
#define EVALUATION_H

#include "Board.h"

class Evaluation {
public:
    // Returns a score in centipawns (e.g., 100 = 1 pawn advantage)
    static int evaluate(Board& board);
};

#endif