#include "OpeningBook.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <random>

OpeningBook::OpeningBook(const std::string& filename) {
    loadGames(filename);
    currentMoveIndex = 0;
    // Initially all games are valid
    for (size_t i = 0; i < games.size(); ++i) {
        validGameIndices.push_back((int)i);
    }
}

void OpeningBook::loadGames(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Failed to open opening book: " << filename << std::endl;
        return;
    }

    std::string line;
    std::vector<std::string> currentGameMoves;

    while (std::getline(file, line)) {
        // Trim
        size_t first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) continue;
        line = line.substr(first);
        size_t last = line.find_last_not_of(" \t\r\n");
        if (last != std::string::npos) line = line.substr(0, last + 1);

        if (line.empty()) continue;

        if (line[0] == '[') {
            if (!currentGameMoves.empty()) {
                games.push_back(currentGameMoves);
                currentGameMoves.clear();
            }
            continue;
        }

        // Parse moves
        std::stringstream ss(line);
        std::string token;
        while (ss >> token) {
            // Handle "1." or "1.d4"
            size_t dotPos = token.find('.');
            if (dotPos != std::string::npos) {
                // If it ends with dot (e.g. "1."), ignore this token, the move is next
                if (dotPos == token.length() - 1) continue;
                // If it is "1.d4", take "d4"
                token = token.substr(dotPos + 1);
            }
            
            // Result? 1-0, 0-1, 1/2-1/2
            if (token == "1-0" || token == "0-1" || token == "1/2-1/2") {
                // End of game
                if (!currentGameMoves.empty()) {
                    games.push_back(currentGameMoves);
                    currentGameMoves.clear();
                }
                continue;
            }

            if (!token.empty()) {
                currentGameMoves.push_back(token);
            }
        }
    }
    if (!currentGameMoves.empty()) {
        games.push_back(currentGameMoves);
    }
    std::cout << "Loaded " << games.size() << " games from book." << std::endl;
}

void OpeningBook::reset() {
    currentMoveIndex = 0;
    validGameIndices.clear();
    for (size_t i = 0; i < games.size(); ++i) {
        validGameIndices.push_back((int)i);
    }
}

Move OpeningBook::getBookMove(Board& board) {
    if (validGameIndices.empty()) return 0;

    std::vector<std::string> candidates;
    for (int idx : validGameIndices) {
        if (currentMoveIndex < games[idx].size()) {
            candidates.push_back(games[idx][currentMoveIndex]);
        }
    }

    if (candidates.empty()) return 0;

    // Pick random move
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> distr(0, (int)candidates.size() - 1);
    std::string chosenSan = candidates[distr(gen)];

    // Convert SAN to Move
    // No need to validate legality - book moves are assumed legal
    Board::MoveList moves = board.generateMoves();
    for (int i = 0; i < moves.count; i++) {
        std::string san = moveToSAN(board, moves.moves[i]);
        
        // Strip + and # from both for comparison
        std::string s1 = chosenSan;
        s1.erase(std::remove(s1.begin(), s1.end(), '+'), s1.end());
        s1.erase(std::remove(s1.begin(), s1.end(), '#'), s1.end());
        
        std::string s2 = san;
        s2.erase(std::remove(s2.begin(), s2.end(), '+'), s2.end());
        s2.erase(std::remove(s2.begin(), s2.end(), '#'), s2.end());

        if (s1 == s2) {
            return moves.moves[i];
        }
    }

    // If no match found (should not happen if book is valid and logic is correct), return 0
    return 0;
}

void OpeningBook::updateGames(const std::string& sanMove) {
    std::vector<int> nextValidIndices;
    
    // Strip + and # for comparison
    std::string s1 = sanMove;
    s1.erase(std::remove(s1.begin(), s1.end(), '+'), s1.end());
    s1.erase(std::remove(s1.begin(), s1.end(), '#'), s1.end());

    for (int idx : validGameIndices) {
        if (currentMoveIndex < games[idx].size()) {
            std::string bookMove = games[idx][currentMoveIndex];
            std::string s2 = bookMove;
            s2.erase(std::remove(s2.begin(), s2.end(), '+'), s2.end());
            s2.erase(std::remove(s2.begin(), s2.end(), '#'), s2.end());

            if (s1 == s2) {
                nextValidIndices.push_back(idx);
            }
        }
    }
    validGameIndices = nextValidIndices;
    currentMoveIndex++;
    // std::cout << "Book games remaining: " << validGameIndices.size() << std::endl;
}

std::string OpeningBook::moveToSAN(Board& board, Move move) {
    int source = board.getSource(move);
    int target = board.getTarget(move);
    int flag = board.getFlag(move);
    
    // Piece type
    // We need to know which piece is at source.
    // Board doesn't have getPieceAt(square) easily?
    // It has bitboards.
    int pieceType = -1; // 0=P, 1=N, ...
    int color = board.getSideToMove();
    
    bb bit = 1ULL << source;
    if (color == WHITE) {
        if (board.bitboards.whitePawns & bit) pieceType = P;
        else if (board.bitboards.whiteKnights & bit) pieceType = N;
        else if (board.bitboards.whiteBishops & bit) pieceType = B;
        else if (board.bitboards.whiteRooks & bit) pieceType = R;
        else if (board.bitboards.whiteQueens & bit) pieceType = Q;
        else if (board.bitboards.whiteKing & bit) pieceType = K;
    } else {
        if (board.bitboards.blackPawns & bit) pieceType = p;
        else if (board.bitboards.blackKnights & bit) pieceType = n;
        else if (board.bitboards.blackBishops & bit) pieceType = b;
        else if (board.bitboards.blackRooks & bit) pieceType = r;
        else if (board.bitboards.blackQueens & bit) pieceType = q;
        else if (board.bitboards.blackKing & bit) pieceType = k;
    }

    std::string san = "";
    
    // Castling
    if (flag == CASTLING) {
        if (target > source) return "O-O";
        else return "O-O-O";
    }

    char pieces[] = "PNBRQKpnbrqk";
    char pieceChar = pieces[pieceType];
    
    bool isCapture = (flag == CAPTURE || flag == EN_PASSANT || flag == PROMOTION_CAPTURE);
    
    if (pieceType == P || pieceType == p) {
        if (isCapture) {
            san += (char)('a' + (source % 8));
            san += "x";
        }
        san += (char)('a' + (target % 8));
        san += (char)('1' + (target / 8));
        
        if (flag == PROMOTION || flag == PROMOTION_CAPTURE) {
            san += "=";
            // Assume Queen for now as move doesn't store promo piece type explicitly in flag 
            // Wait, flag PROMOTION just says it is promotion.
            // The Move type might not store which piece it promotes to if it's just 16 bits?
            // Board.h: Move is unsigned short.
            // Flags: PROMOTION = 0b1000.
            // Usually engines encode promotion piece in the move or have separate flags.
            // Let's check Board.h flags again.
            // QUIET, DOUBLE_PUSH, CASTLING, CAPTURE, EN_PASSANT, PROMOTION, PROMOTION_CAPTURE.
            // It seems it doesn't distinguish promotion piece.
            // Standard chess engines often use extra bits or special flags for N,B,R,Q promotion.
            // If this engine only supports Queen promotion (common in simple engines), then =Q.
            san += "Q"; 
        }
    } else {
        san += toupper(pieceChar);
        
        // Disambiguation
        // Find other pieces of same type that can move to target
        Board::MoveList moves = board.generateMoves(); // This generates ALL moves (pseudo-legal?)
        // We need legal moves to be correct? Or pseudo-legal is enough for disambiguation?
        // Standard is legal moves.
        moves = board.getLegalMoves(moves);
        
        bool fileAmb = false;
        bool rankAmb = false;
        bool otherCanMove = false;
        
        for (int i = 0; i < moves.count; i++) {
            Move m = moves.moves[i];
            if (board.getTarget(m) == target && board.getSource(m) != source) {
                // Check if same piece type
                int s = board.getSource(m);
                int pt = -1;
                bb b = 1ULL << s;
                if (color == WHITE) {
                    if (board.bitboards.whitePawns & b) pt = P;
                    else if (board.bitboards.whiteKnights & b) pt = N;
                    else if (board.bitboards.whiteBishops & b) pt = B;
                    else if (board.bitboards.whiteRooks & b) pt = R;
                    else if (board.bitboards.whiteQueens & b) pt = Q;
                    else if (board.bitboards.whiteKing & b) pt = K;
                } else {
                    if (board.bitboards.blackPawns & b) pt = p;
                    else if (board.bitboards.blackKnights & b) pt = n;
                    else if (board.bitboards.blackBishops & b) pt = b;
                    else if (board.bitboards.blackRooks & b) pt = r;
                    else if (board.bitboards.blackQueens & b) pt = q;
                    else if (board.bitboards.blackKing & b) pt = k;
                }
                
                if (pt == pieceType) {
                    otherCanMove = true;
                    if ((s % 8) == (source % 8)) fileAmb = true; // Same file
                    if ((s / 8) == (source / 8)) rankAmb = true; // Same rank
                }
            }
        }
        
        if (otherCanMove) {
            if (!fileAmb) {
                san += (char)('a' + (source % 8));
            } else if (!rankAmb) {
                san += (char)('1' + (source / 8));
            } else {
                san += (char)('a' + (source % 8));
                san += (char)('1' + (source / 8));
            }
        }
        
        if (isCapture) san += "x";
        san += (char)('a' + (target % 8));
        san += (char)('1' + (target / 8));
    }
    
    // Check/Mate detection would go here but we are stripping it anyway for comparison
    return san;
}
