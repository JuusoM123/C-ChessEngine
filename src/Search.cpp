#include "Search.h"
#include "Evaluation.h"
#include <iostream>
#include <algorithm>
#include <array>
#include <cmath>

#ifndef ENABLE_ROOT_CHECK_EXTENSION
#define ENABLE_ROOT_CHECK_EXTENSION 1
#endif

#ifndef ENABLE_GIVESCHECK_EXTENSION
#define ENABLE_GIVESCHECK_EXTENSION 1
#endif

#ifndef ENABLE_QUIET_CHECKS_QSEARCH
#define ENABLE_QUIET_CHECKS_QSEARCH 0
#endif

static constexpr int INF = 1000000000;
static constexpr int MATE_THRESHOLD = 900000000;
//int Search::lmrTable[Search::MAX_DEPTH][Search::MAX_DEPTH];

static inline int toTTScore(int score, int ply)
{
    if (score > MATE_THRESHOLD) return score + ply;
    if (score < -MATE_THRESHOLD) return score - ply;
    return score;
}

static inline int fromTTScore(int score, int ply)
{
    if (score > MATE_THRESHOLD) return score - ply;
    if (score < -MATE_THRESHOLD) return score + ply;
    return score;
}

static inline int kingSquare(Board& board)
{
    if (board.getSideToMove() == WHITE) {
        if (board.bitboards.whiteKing) return board.getLSB(board.bitboards.whiteKing);
    } else {
        if (board.bitboards.blackKing) return board.getLSB(board.bitboards.blackKing);
    }
    return -1;
}

static inline bool isInCheck(Board& board)
{
    int ks = kingSquare(board);
    if (ks == -1) return false;
    int attacker = (board.getSideToMove() == WHITE) ? BLACK : WHITE;
    return board.isSquareAttacked(ks, attacker);
}

static int repetitionScore(Board &board)
{
    // Return score from the side-to-move perspective.
    // If we're clearly better, a draw by repetition should be slightly bad.
    // If we're clearly worse, a draw by repetition should be slightly good.
    // This reduces "eager to draw in winning positions" without changing draw rules.
    constexpr int CONTEMPT_CP = 20; // 0.20 pawn

    int s = Evaluation::evaluate(board);
    if (board.getSideToMove() == BLACK) s = -s;

    if (s > CONTEMPT_CP) return -CONTEMPT_CP;
    if (s < -CONTEMPT_CP) return CONTEMPT_CP;
    return 0;
}

void Search::sortMoves(Board &board, Board::MoveList &moves, int ply, Move ttMove)
{
    // We can still use a full sort here for QSearch/Root, 
    // but we use the updated scoreMove that prioritizes ttMove.
    struct ScoredMove {
        Move move;
        int score;
    };

    std::array<ScoredMove, 256> scored;
    for (int i = 0; i < moves.count; i++) {
        scored[i].move = moves.moves[i];
        scored[i].score = scoreMove(board, moves.moves[i], ply, ttMove);
    }

    std::sort(scored.begin(), scored.begin() + moves.count,
        [](const ScoredMove& a, const ScoredMove& b) { return a.score > b.score; });

    for (int i = 0; i < moves.count; i++) {
        moves.moves[i] = scored[i].move;
    }
}
/*
int Search::scoreMove(Board &board, Move move, int ply)
{
    int score = 0;
    int flag = board.getFlag(move);

    static constexpr int pieceValue[12] = {
        100, 300, 300, 500, 900, 10000,
        100, 300, 300, 500, 900, 10000
    };
    
    if (flag == CAPTURE || flag == EN_PASSANT || flag == PROMOTION_CAPTURE) {
        int target = board.getTarget(move);
        int source = board.getSource(move);

        int victimVal = 100;
        if (flag != EN_PASSANT) {
            int victimPiece = board.Mailbox[target];
            victimVal = (victimPiece >= 0) ? pieceValue[victimPiece] : 0;
        }

        int attackerPiece = board.Mailbox[source];
        int attackerVal = (attackerPiece >= 0) ? pieceValue[attackerPiece] : 0;

        // MVV-LVA: prioritize high-value victims, prefer low-value attackers
        score = victimVal * 100 - attackerVal;
    }

    if (move == killerMoves[ply][0]) score += 900;
    if (move == killerMoves[ply][1]) score += 800;

    if (flag == PROMOTION || flag == PROMOTION_CAPTURE) {
        score += 20000;
    }
    
    return score;
}
    */
int Search::scoreMove(Board &board, Move move, int ply, Move ttMove)
{
    if (move == ttMove) return 2000000000; // Absolute priority
    int score = 0;
    int flag = board.getFlag(move);

    static constexpr int pieceValue[12] = {
        100, 300, 300, 500, 900, 10000,
        100, 300, 300, 500, 900, 10000
    };
    
    if (flag == CAPTURE || flag == EN_PASSANT || flag == PROMOTION_CAPTURE) {
        int target = board.getTarget(move);
        int source = board.getSource(move);

        int victimVal = 100;
        if (flag != EN_PASSANT) {
            int victimPiece = board.Mailbox[target];
            victimVal = (victimPiece >= 0) ? pieceValue[victimPiece] : 0;
        }

        int attackerPiece = board.Mailbox[source];
        int attackerVal = (attackerPiece >= 0) ? pieceValue[attackerPiece] : 0;

        // MVV-LVA: prioritize high-value victims, prefer low-value attackers
        score = victimVal * 100 - attackerVal;
    }

    if (move == killerMoves[ply][0]) score += 900;
    if (move == killerMoves[ply][1]) score += 800;

    if (flag == PROMOTION || flag == PROMOTION_CAPTURE) {
        score += 20000;
    }
    
    return score;
}

void Search::checkTime() {
    if (timeLimit > 0 && !stop.load(std::memory_order_relaxed)) {
        if ((localNodes & 2047) == 0) {
            auto now = std::chrono::high_resolution_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();
            if (elapsed >= timeLimit) {
                stop.store(true, std::memory_order_relaxed);
            }
        }
    }
}

Move Search::search(Board &board, int maxDepth, int timeLimitMs)
{
    clearKillers();
    Move bestMove = 0;
    localNodes = 0;
    startTime = std::chrono::high_resolution_clock::now();
    timeLimit = timeLimitMs;
    // stop = false; // Managed by caller

    int prevScore = 0;

    for (int depth = 1; depth <= maxDepth; depth++) {
        int bestScore = -INF;
        Move currentBestMove = 0;
        int ply = 0;

        // Aspiration window around previous iteration score.
        int aspirationAlpha = -INF;
        int aspirationBeta = INF;
        if (depth >= 4) {
            constexpr int ASP_WINDOW = 35; // centipawns
            aspirationAlpha = prevScore - ASP_WINDOW;
            aspirationBeta = prevScore + ASP_WINDOW;
        }

        // Search this depth; if aspiration fails, redo once with full window.
        for (int attempt = 0; attempt < 2; attempt++) {
            int alpha = (attempt == 0) ? aspirationAlpha : -INF;
            int beta = (attempt == 0) ? aspirationBeta : INF;
            int rootAlpha = alpha;

            bestScore = -INF;
            currentBestMove = 0;

            Board::MoveList moves = board.getLegalMoves(board.generateMoves());
            sortMoves(board, moves, ply, bestMove);
            if (moves.count == 0) {
                // No legal moves: checkmate/stalemate. Do not signal a global stop.
                // Signaling the shared stop flag here allows a helper thread to
                // abort the main search and can lead to a spurious bestmove 0000.
                break;
            }

            for (int i = 0; i < moves.count; i++)
            {
                Move m = moves.moves[i];
                board.makeMove(m);
                localNodes++;
                globalNodes.fetch_add(1, std::memory_order_relaxed);

                int score;
                if (i == 0) {
                    score = -alphaBeta(board, -beta, -rootAlpha, depth - 1, ply + 1);
                } else {
                    // Root PVS: null-window first, then re-search if it improves alpha
                    score = -alphaBeta(board, -rootAlpha - 1, -rootAlpha, depth - 1, ply + 1);
                    if (score > rootAlpha) {
                        score = -alphaBeta(board, -beta, -rootAlpha, depth - 1, ply + 1);
                    }
                }

                board.unMakeMove(m);

                if (stop.load(std::memory_order_relaxed)) break;

                if (score > bestScore) {
                    bestScore = score;
                    currentBestMove = m;
                }
                if (score > rootAlpha) {
                    rootAlpha = score;
                }
                if (rootAlpha >= beta) {
                    break;
                }
            }

            if (stop.load(std::memory_order_relaxed)) break;

            // Aspiration failed? Retry once with full window.
            if (attempt == 0 && depth >= 4 && (bestScore <= alpha || bestScore >= beta)) {
                continue;
            }
            break;
        }

        if (stop.load(std::memory_order_relaxed)) break;

        bestMove = currentBestMove;
        prevScore = bestScore;
        // Don't store root position in TT - it can cause issues with iterative deepening
        // tt.store(board.getHash(), bestScore, depth, TranspositionTable::EXACT, bestMove);
        
        auto now = std::chrono::high_resolution_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();
        
        if (!silent) {
            std::cout << "info depth " << depth << " score";
            if (bestScore > MATE_THRESHOLD) {
                int plies = INF - bestScore;
                int movesToMate = (plies + 1) / 2;
                std::cout << " mate " << movesToMate;
            } else if (bestScore < -MATE_THRESHOLD) {
                int plies = INF + bestScore; // bestScore is negative
                int movesToMate = (plies + 1) / 2;
                if (movesToMate == 0) std::cout << " mate 0";
                else std::cout << " mate " << -movesToMate;
            } else {
                std::cout << " cp " << bestScore;
            }
            std::cout << " nodes " << globalNodes.load(std::memory_order_relaxed) << " time " << elapsed << std::endl;
        }

           if (timeLimit > 0 && elapsed > timeLimit / 2) {
             break;
        }
    }
    
    return bestMove;
}

int Search::alphaBeta(Board &board, int alpha, int beta, int depth, int ply)
{
    checkTime();
    if (stop.load(std::memory_order_relaxed)) return 0;

    localNodes++;
    globalNodes.fetch_add(1, std::memory_order_relaxed);

    // 2. TRANSPOSITION TABLE (TT) PROBE
    Move ttMove = 0;
    int ttScore = 0;
    
    // Yritetään hakea asema taulukosta
    if (tt.probe(board.getHash(), depth, alpha, beta, ttScore, ttMove)) {
        return fromTTScore(ttScore, ply);
    }

    if (ply > 0 && board.isRepetition()) {
        return repetitionScore(board);
    }

    if (depth == 0)
    {
        return quiescence(board, alpha, beta, ply);
    }

    bool inCheck = isInCheck(board);

#if ENABLE_ROOT_CHECK_EXTENSION
    // Limited check extension: checks are forcing and can cause depth-parity issues.
    // Extend only near the root to keep it fast.
    if (inCheck && depth >= 2 && ply < 4) {
        depth += 1;
    }
#endif

    if (!inCheck && depth >= 3 && ply > 0 && board.hasNonPawnMaterial(board.getSideToMove())) {
        if (Evaluation::evaluate(board) >= beta) {
            board.makeNullMove();
            // Search with a reduced window and reduced depth (R=2 or 3)
            int score = -alphaBeta(board, -beta, -beta + 1, depth - 1 - 2, ply + 1);
            board.unMakeNullMove();

            if (score >= beta) {
                return beta; // Prune this branch!
            }
        }
    }

    Board::MoveList moves = board.getLegalMoves(board.generateMoves());

    if (moves.count == 0)
    {
        // No legal moves: checkmate if in check, otherwise stalemate
        return inCheck ? (-INF + ply) : 0;
    }

    //sortMoves(board, moves, ply, ttMove); // Use TT move for sorting

    int originalAlpha = alpha;
    Move localBestMove = 0;

    for (int i = 0; i < moves.count; i++)
    {
    // --- NEW: SELECTION SORT LOGIC ---
        int bestIdx = i;
        int bestScore = -1e9;

        // Find the move with the highest score from the remaining moves
        for (int j = i; j < moves.count; j++) {
            int s = scoreMove(board, moves.moves[j], ply, ttMove);
            if (s > bestScore) {
                bestScore = s;
                bestIdx = j;
            }
        }
        // Swap the best move to the current position
        std::swap(moves.moves[i], moves.moves[bestIdx]);
        
        Move m = moves.moves[i];
        // --- END SELECTION SORT ---

        board.makeMove(m);

        // If this move gives check, extend slightly near the leaf.
        // Only compute this when depth is low to keep it cheap.
        // (After makeMove, sideToMove has flipped, so isInCheck(board) means the opponent is in check.)
        bool givesCheck = false;
        if (depth <= 3) {
            givesCheck = isInCheck(board);
        }

        int flag = board.getFlag(m);
        bool isCapture = (flag == CAPTURE || flag == EN_PASSANT || flag == PROMOTION_CAPTURE);
        bool isPromotion = (flag == PROMOTION || flag == PROMOTION_CAPTURE);

        int newDepth = depth - 1;

    #if ENABLE_GIVESCHECK_EXTENSION
        if (givesCheck && newDepth >= 1 && newDepth <= 2) {
            newDepth += 1;
        }
    #endif
        int reducedDepth = newDepth;
        // Late Move Reduction (very conservative)
        if (!inCheck && depth >= 3 && i >= 3 && !isCapture && !isPromotion) {
            reducedDepth = newDepth - 1;
        }

        int score;
        if (i == 0) {
            score = -alphaBeta(board, -beta, -alpha, newDepth, ply + 1);
        } else {
            // PVS: search with a null window first
            score = -alphaBeta(board, -alpha - 1, -alpha, reducedDepth, ply + 1);
            if (score > alpha) {
                score = -alphaBeta(board, -beta, -alpha, newDepth, ply + 1);
            }
        }
        
        board.unMakeMove(m);

        if (stop.load(std::memory_order_relaxed)) return 0;

        if (score >= beta) {
            if (!isCapture) {
                if (m != killerMoves[ply][0]) {
                    killerMoves[ply][1] = killerMoves[ply][0]; // Siirretään vanha kakkoseksi
                    killerMoves[ply][0] = m;      // Uusi ykköseksi
                }
            }
            int scoreToStore = toTTScore(beta, ply);
            tt.store(board.getHash(), scoreToStore, depth, TranspositionTable::BETA, m);
            return beta; 
        }
        if (score > alpha) {
            alpha = score;
            localBestMove = m;
        }
    }
    
    int finalScoreToStore = toTTScore(alpha, ply);

    if (alpha > originalAlpha) {
        tt.store(board.getHash(), finalScoreToStore, depth, TranspositionTable::EXACT, localBestMove);
    } else {
        tt.store(board.getHash(), finalScoreToStore, depth, TranspositionTable::ALPHA, 0);
    }

    return alpha;
}

int Search::quiescence(Board &board, int alpha, int beta, int ply)
{
    checkTime();
    if (stop.load(std::memory_order_relaxed)) return 0;

    localNodes++;
    globalNodes.fetch_add(1, std::memory_order_relaxed);
    bool inCheck = isInCheck(board);
    int stand_pat = -INF;
    if (!inCheck) {
        stand_pat = Evaluation::evaluate(board);
        if (board.getSideToMove() == BLACK) stand_pat = -stand_pat;

        if (stand_pat >= beta)
            return beta;
        if (alpha < stand_pat)
            alpha = stand_pat;
    }

    Board::MoveList moves = inCheck
        ? board.getLegalMoves(board.generateMoves())
        : board.getLegalMoves(board.generateMoves(true));

    // Terminal detection at horizon: if we're in check and have no legal evasions, it's mate.
    // If we're not in check and have no captures, it's a quiet position (stand pat already handled).
    if (moves.count == 0) {
        if (inCheck) return -INF + ply;
        return alpha;
    }
    sortMoves(board, moves, ply);

    for (int i = 0; i < moves.count; i++)
    {
        Move m = moves.moves[i];
        
        board.makeMove(m);

        int score = -quiescence(board, -beta, -alpha, ply + 1);
        
        if (score >= beta) {
            board.unMakeMove(m);
            return beta;
        }
        if (score > alpha) {
            alpha = score;
        }
        board.unMakeMove(m);
    }

#if ENABLE_QUIET_CHECKS_QSEARCH
    // Quiet checks / quiet promotions in quiescence (limited)
    // Without this, evaluation can oscillate badly with depth parity on forcing check-sac lines.
    // Keep it limited to avoid a huge qsearch explosion.
    if (!inCheck && ply < 4) {
        Board::MoveList allMoves = board.getLegalMoves(board.generateMoves());
        sortMoves(board, allMoves, ply);

        int searched = 0;
        constexpr int MAX_QUIET_CHECKS = 8;

        for (int i = 0; i < allMoves.count && searched < MAX_QUIET_CHECKS; i++) {
            Move m = allMoves.moves[i];
            int flag = board.getFlag(m);
            bool isCapture = (flag == CAPTURE || flag == EN_PASSANT || flag == PROMOTION_CAPTURE);
            bool isPromotion = (flag == PROMOTION);
            if (isCapture) continue;

            board.makeMove(m);
            bool givesCheck = isInCheck(board);

            if (givesCheck || isPromotion) {
                int score = -quiescence(board, -beta, -alpha, ply + 1);
                if (score >= beta) {
                    board.unMakeMove(m);
                    return beta;
                }
                if (score > alpha) {
                    alpha = score;
                }
                searched++;
            }

            board.unMakeMove(m);
        }
    }
#endif

    return alpha;
}

void Search::clearKillers() {
    for (int i = 0; i < MAX_DEPTH; i++) {
        killerMoves[i][0] = killerMoves[i][1] = 0;
    }
}
/*
void Search::initLMRTable() {
    for (int d = 0; d < 64; d++) {
        for (int m = 0; m < 64; m++) {
            if (d == 0 || m == 0) lmrTable[d][m] = 0;
            else {
                // Common logarithmic reduction formula
                lmrTable[d][m] = static_cast<int>(0.75 + log(d) * log(m) / 2.25);
            }
        }
    }
} */