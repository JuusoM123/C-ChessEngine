#include "Evaluation.h"
#include <intrin.h>
#include <algorithm>

namespace {

constexpr bb A_FILE = 0x0101010101010101ULL;
constexpr bb B_FILE = 0x0202020202020202ULL;
constexpr bb G_FILE = 0x4040404040404040ULL;
constexpr bb H_FILE = 0x8080808080808080ULL;

inline int popcount(bb x) {
    return static_cast<int>(__popcnt64(x));
}

inline int fileOf(int sq) { return sq & 7; }
inline int rankOf(int sq) { return sq >> 3; }

inline bb fileMask(int f) { return A_FILE << f; }

inline bool inBoard(int f, int r) {
    return f >= 0 && f < 8 && r >= 0 && r < 8;
}

int kingSquare(Board& board, int color) {
    bb kbb = (color == WHITE) ? board.bitboards.whiteKing : board.bitboards.blackKing;
    bb tmp = kbb;
    return board.getLSB(tmp);
}

int knightMobility(int sq, bb ownOcc) {
    bb from = 1ULL << sq;
    bb m = 0;
    m |= (from << 17) & ~A_FILE;
    m |= (from << 15) & ~H_FILE;
    m |= (from << 10) & ~A_FILE & ~B_FILE;
    m |= (from << 6)  & ~H_FILE & ~G_FILE;
    m |= (from >> 17) & ~H_FILE;
    m |= (from >> 15) & ~A_FILE;
    m |= (from >> 10) & ~H_FILE & ~G_FILE;
    m |= (from >> 6)  & ~A_FILE & ~B_FILE;
    m &= ~ownOcc;
    return popcount(m);
}

int kingMobility(int sq, bb ownOcc) {
    bb from = 1ULL << sq;
    bb m = 0;
    m |= (from << 1) & ~A_FILE;
    m |= (from << 7) & ~H_FILE;
    m |= (from << 8);
    m |= (from << 9) & ~A_FILE;
    m |= (from >> 1) & ~H_FILE;
    m |= (from >> 7) & ~A_FILE;
    m |= (from >> 8);
    m |= (from >> 9) & ~H_FILE;
    m &= ~ownOcc;
    return popcount(m);
}

int rayMobility(int sq, int df, int dr, bb ownOcc, bb oppOcc) {
    int f = fileOf(sq);
    int r = rankOf(sq);
    int count = 0;
    while (true) {
        f += df;
        r += dr;
        if (!inBoard(f, r)) break;
        int to = r * 8 + f;
        bb toBB = 1ULL << to;
        if (ownOcc & toBB) break;
        count++;
        if (oppOcc & toBB) break;
    }
    return count;
}

int bishopMobility(int sq, bb ownOcc, bb oppOcc) {
    return rayMobility(sq, 1, 1, ownOcc, oppOcc)
        +  rayMobility(sq, 1, -1, ownOcc, oppOcc)
        +  rayMobility(sq, -1, 1, ownOcc, oppOcc)
        +  rayMobility(sq, -1, -1, ownOcc, oppOcc);
}

int rookMobility(int sq, bb ownOcc, bb oppOcc) {
    return rayMobility(sq, 1, 0, ownOcc, oppOcc)
        +  rayMobility(sq, -1, 0, ownOcc, oppOcc)
        +  rayMobility(sq, 0, 1, ownOcc, oppOcc)
        +  rayMobility(sq, 0, -1, ownOcc, oppOcc);
}

int queenMobility(int sq, bb ownOcc, bb oppOcc) {
    return bishopMobility(sq, ownOcc, oppOcc) + rookMobility(sq, ownOcc, oppOcc);
}

bool isPassedPawn(Board& board, int pawnSq, int color) {
    int f = fileOf(pawnSq);
    int r = rankOf(pawnSq);
    bb enemyPawns = (color == WHITE) ? board.bitboards.blackPawns : board.bitboards.whitePawns;

    bb files = fileMask(f);
    if (f > 0) files |= fileMask(f - 1);
    if (f < 7) files |= fileMask(f + 1);

    bb aheadMask = 0;
    if (color == WHITE) {
        int start = (r + 1) * 8;
        if (start < 64) aheadMask = ~0ULL << start;
    } else {
        int end = r * 8;
        if (end > 0) aheadMask = (1ULL << end) - 1ULL;
    }

    return (enemyPawns & files & aheadMask) == 0;
}

int passedPawnScore(Board& board, int color, int mgPhase, int egPhase) {
    // Rank-based bonuses (relative to the pawn's advancement).
    // Kept intentionally modest as a first tuning pass.
    static constexpr int MG_BY_REL_RANK[8] = {0, 0, 10, 15, 25, 40, 60, 0};
    static constexpr int EG_BY_REL_RANK[8] = {0, 0, 20, 30, 45, 65, 90, 0};

    bb pawns = (color == WHITE) ? board.bitboards.whitePawns : board.bitboards.blackPawns;
    int score = 0;
    while (pawns) {
        int sq = board.getLSB(pawns);
        board.clearBit(pawns);
        if (!isPassedPawn(board, sq, color)) continue;

        int r = rankOf(sq);
        int relRank = (color == WHITE) ? r : (7 - r);
        int mg = MG_BY_REL_RANK[relRank];
        int eg = EG_BY_REL_RANK[relRank];
        score += (mg * mgPhase + eg * egPhase) / 24;
    }
    return score;
}

int mobilityScore(Board& board, int color, int mgPhase, int egPhase) {
    bb ownOcc = (color == WHITE) ? board.getWhiteOccupancyBB() : board.getBlackOccupancyBB();
    bb oppOcc = (color == WHITE) ? board.getBlackOccupancyBB() : board.getWhiteOccupancyBB();

    auto blended = [&](int mgCoeff, int egCoeff) {
        return (mgCoeff * mgPhase + egCoeff * egPhase) / 24;
    };

    int score = 0;

    bb knights = (color == WHITE) ? board.bitboards.whiteKnights : board.bitboards.blackKnights;
    while (knights) {
        int sq = board.getLSB(knights);
        board.clearBit(knights);
        score += knightMobility(sq, ownOcc) * blended(4, 3);
    }

    bb bishops = (color == WHITE) ? board.bitboards.whiteBishops : board.bitboards.blackBishops;
    while (bishops) {
        int sq = board.getLSB(bishops);
        board.clearBit(bishops);
        score += bishopMobility(sq, ownOcc, oppOcc) * blended(4, 4);
    }

    bb rooks = (color == WHITE) ? board.bitboards.whiteRooks : board.bitboards.blackRooks;
    bb ownPawns = (color == WHITE) ? board.bitboards.whitePawns : board.bitboards.blackPawns;
    bb oppPawns = (color == WHITE) ? board.bitboards.blackPawns : board.bitboards.whitePawns;
    while (rooks) {
        int sq = board.getLSB(rooks);
        board.clearBit(rooks);
        score += rookMobility(sq, ownOcc, oppOcc) * blended(2, 4);

        // Rooks like semi-open/open files.
        int f = fileOf(sq);
        bb fm = fileMask(f);
        bool friendlyPawnOnFile = (ownPawns & fm) != 0;
        bool enemyPawnOnFile = (oppPawns & fm) != 0;
        int semiOpenMg = 10, semiOpenEg = 12;
        int openMg = 18, openEg = 20;
        if (!friendlyPawnOnFile) {
            int mg = enemyPawnOnFile ? semiOpenMg : openMg;
            int eg = enemyPawnOnFile ? semiOpenEg : openEg;
            score += (mg * mgPhase + eg * egPhase) / 24;
        }
    }

    bb queens = (color == WHITE) ? board.bitboards.whiteQueens : board.bitboards.blackQueens;
    while (queens) {
        int sq = board.getLSB(queens);
        board.clearBit(queens);
        score += queenMobility(sq, ownOcc, oppOcc) * blended(1, 1);
    }

    // (Optional) king mobility is mostly endgame; keep very small.
    int ksq = kingSquare(board, color);
    score += kingMobility(ksq, ownOcc) * blended(0, 1);

    return score;
}

int hangingAndProtectedScore(Board& board, int color) {
    int opp = (color == WHITE) ? BLACK : WHITE;

    auto scorePieceBB = [&](bb bbPieces, int hangingPenalty, int defendedWhenAttackedBonus) {
        int s = 0;
        while (bbPieces) {
            int sq = board.getLSB(bbPieces);
            board.clearBit(bbPieces);
            bool attacked = board.isSquareAttacked(sq, opp);
            if (!attacked) continue;
            bool defended = board.isSquareAttacked(sq, color);
            if (!defended) s -= hangingPenalty;
            else s += defendedWhenAttackedBonus;
        }
        return s;
    };

    int score = 0;
    if (color == WHITE) {
        score += scorePieceBB(board.bitboards.whitePawns,   8,  1);
        score += scorePieceBB(board.bitboards.whiteKnights, 15, 3);
        score += scorePieceBB(board.bitboards.whiteBishops, 15, 3);
        score += scorePieceBB(board.bitboards.whiteRooks,   25, 4);
        score += scorePieceBB(board.bitboards.whiteQueens,  40, 6);
    } else {
        score += scorePieceBB(board.bitboards.blackPawns,   8,  1);
        score += scorePieceBB(board.bitboards.blackKnights, 15, 3);
        score += scorePieceBB(board.bitboards.blackBishops, 15, 3);
        score += scorePieceBB(board.bitboards.blackRooks,   25, 4);
        score += scorePieceBB(board.bitboards.blackQueens,  40, 6);
    }
    return score;
}

int kingSafetyPenalty(Board& board, int color, int mgPhase) {
    // Safety is primarily a middlegame concept.
    // We compute a raw penalty and then scale it by mgPhase.
    int opp = (color == WHITE) ? BLACK : WHITE;

    int ksq = kingSquare(board, color);
    int kf = fileOf(ksq);
    int kr = rankOf(ksq);

    bb friendlyPawns = (color == WHITE) ? board.bitboards.whitePawns : board.bitboards.blackPawns;
    bb enemyPawns = (color == WHITE) ? board.bitboards.blackPawns : board.bitboards.whitePawns;

    int penalty = 0;

    // 1) Pawn shield in front of king (first + second rank ahead).
    auto countPawnAt = [&](int sq) -> int {
        if (sq < 0 || sq >= 64) return 0;
        return ((friendlyPawns >> sq) & 1ULL) ? 1 : 0;
    };

    int dir = (color == WHITE) ? 1 : -1;
    auto aheadSq = [&](int df, int drMul) -> int {
        int f = kf + df;
        int r = kr + dir * drMul;
        if (!inBoard(f, r)) return -1;
        return r * 8 + f;
    };

    int shield1 = countPawnAt(aheadSq(-1, 1)) + countPawnAt(aheadSq(0, 1)) + countPawnAt(aheadSq(1, 1));
    int shield2 = countPawnAt(aheadSq(-1, 2)) + countPawnAt(aheadSq(0, 2)) + countPawnAt(aheadSq(1, 2));
    penalty += (3 - shield1) * 12;
    penalty += (3 - shield2) * 6;

    // 2) Open/semi-open files around the king (king file + adjacent).
    for (int df = -1; df <= 1; df++) {
        int f = kf + df;
        if (f < 0 || f > 7) continue;
        bb fm = fileMask(f);
        bool friendlyPawnOnFile = (friendlyPawns & fm) != 0;
        bool enemyPawnOnFile = (enemyPawns & fm) != 0;
        if (!friendlyPawnOnFile) {
            penalty += 8;
            if (!enemyPawnOnFile) penalty += 6;
        }
    }

    // 3) Enemy attacks into the king zone (king + adjacent squares).
    for (int df = -1; df <= 1; df++) {
        for (int dr = -1; dr <= 1; dr++) {
            int f = kf + df;
            int r = kr + dr;
            if (!inBoard(f, r)) continue;
            int sq = r * 8 + f;
            if (board.isSquareAttacked(sq, opp)) {
                penalty += (df == 0 && dr == 0) ? 8 : 4;
            }
        }
    }

    // 4) King in the center during middlegame.
    bool centralFile = (kf >= 2 && kf <= 5);
    bool centralRank = (kr >= 2 && kr <= 5);
    if (mgPhase >= 12 && centralFile && centralRank) {
        penalty += 20;
    }

    penalty = (penalty * mgPhase) / 24;
    return penalty;
}

} // namespace

// Piece-Square Tables
// Rank 1 (index 0-7) to Rank 8 (index 56-63)

const int pawn_score[64] = {
    0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
    5,  5, 10, 25, 25, 10,  5,  5,
    0,  0,  0, 20, 20,  0,  0,  0,
    5, -5,-10,  0,  0,-10, -5,  5,
    5, 10, 10,-20,-20, 10, 10,  5,
    0,  0,  0,  0,  0,  0,  0,  0
};

const int knight_score[64] = {
    -50,-40,-30,-30,-30,-30,-40,-50,
    -40,-20,  0,  0,  0,  0,-20,-40,
    -30,  0, 10, 15, 15, 10,  0,-30,
    -30,  5, 15, 20, 20, 15,  5,-30,
    -30,  0, 15, 20, 20, 15,  0,-30,
    -30,  5, 10, 15, 15, 10,  5,-30,
    -40,-20,  0,  5,  5,  0,-20,-40,
    -50,-40,-30,-30,-30,-30,-40,-50
};

const int bishop_score[64] = {
    -20,-10,-10,-10,-10,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5, 10, 10,  5,  0,-10,
    -10,  5,  5, 10, 10,  5,  5,-10,
    -10,  0, 10, 10, 10, 10,  0,-10,
    -10, 10, 10, 10, 10, 10, 10,-10,
    -10,  5,  0,  0,  0,  0,  5,-10,
    -20,-10,-10,-10,-10,-10,-10,-20
};

const int rook_score[64] = {
    0,  0,  0,  0,  0,  0,  0,  0,
    5, 10, 10, 10, 10, 10, 10,  5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    0,  0,  0,  5,  5,  0,  0,  0
};

const int queen_score[64] = {
    -20,-10,-10, -5, -5,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5,  5,  5,  5,  0,-10,
    -5,  0,  5,  5,  5,  5,  0, -5,
    0,  0,  5,  5,  5,  5,  0, -5,
    -10,  5,  5,  5,  5,  5,  0,-10,
    -10,  0,  5,  0,  0,  0,  0,-10,
    -20,-10,-10, -5, -5,-10,-10,-20
};

const int king_score[64] = {
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -20,-30,-30,-40,-40,-30,-30,-20,
    -10,-20,-20,-20,-20,-20,-20,-10,
    20, 20,  0,  0,  0,  0, 20, 20,
    20, 30, 10,  0,  0, 10, 30, 20
};

const int king_endgame_score[64] = {
    -50,-40,-30,-20,-20,-30,-40,-50,
    -30,-20,-10,  0,  0,-10,-20,-30,
    -30,-10, 20, 30, 30, 20,-10,-30,
    -30,-10, 30, 40, 40, 30,-10,-30,
    -30,-10, 30, 40, 40, 30,-10,-30,
    -30,-10, 20, 30, 30, 20,-10,-30,
    -30,-30,  0,  0,  0,  0,-30,-30,
    -50,-30,-30,-30,-30,-30,-30,-50
};

int Evaluation::evaluate(Board &board)
{
    int eval = 0;
    int mgPhase = board.gamePhase;
    if (mgPhase > 24) mgPhase = 24;
    int egPhase = 24 - mgPhase;

    auto countBits = [&](bb bitboard, const int* mgTable, const int* egTable, int val, bool white) {
        int score = 0;
        while(bitboard) {
            int sq = board.getLSB(bitboard);
            board.clearBit(bitboard);
            
            int tableIdx = white ? (sq ^ 56) : sq;
            
            int mgScore = val + mgTable[tableIdx];
            int egScore = val + (egTable ? egTable[tableIdx] : mgTable[tableIdx]);
            
            score += (mgScore * mgPhase + egScore * egPhase) / 24;
        }
        return score;
    };

    // White Material & Positional
    eval += countBits(board.bitboards.whitePawns, pawn_score, nullptr, 100, true);
    eval += countBits(board.bitboards.whiteKnights, knight_score, nullptr, 320, true);
    eval += countBits(board.bitboards.whiteBishops, bishop_score, nullptr, 330, true);
    eval += countBits(board.bitboards.whiteRooks, rook_score, nullptr, 500, true);
    eval += countBits(board.bitboards.whiteQueens, queen_score, nullptr, 900, true);
    eval += countBits(board.bitboards.whiteKing, king_score, king_endgame_score, 0, true);

    // Black Material & Positional
    eval -= countBits(board.bitboards.blackPawns, pawn_score, nullptr, 100, false);
    eval -= countBits(board.bitboards.blackKnights, knight_score, nullptr, 320, false);
    eval -= countBits(board.bitboards.blackBishops, bishop_score, nullptr, 330, false);
    eval -= countBits(board.bitboards.blackRooks, rook_score, nullptr, 500, false);
    eval -= countBits(board.bitboards.blackQueens, queen_score, nullptr, 900, false);
    eval -= countBits(board.bitboards.blackKing, king_score, king_endgame_score, 0, false);

    // --- New evaluation terms (first tuning pass) ---
    // Passed pawns
    eval += passedPawnScore(board, WHITE, mgPhase, egPhase);
    eval -= passedPawnScore(board, BLACK, mgPhase, egPhase);

    // Piece activity / mobility
    eval += mobilityScore(board, WHITE, mgPhase, egPhase);
    eval -= mobilityScore(board, BLACK, mgPhase, egPhase);

    // Protected pieces / hanging penalties
    eval += hangingAndProtectedScore(board, WHITE);
    eval -= hangingAndProtectedScore(board, BLACK);

    // King safety (middlegame weighted)
    eval -= kingSafetyPenalty(board, WHITE, mgPhase);
    eval += kingSafetyPenalty(board, BLACK, mgPhase);

    return eval;
}
