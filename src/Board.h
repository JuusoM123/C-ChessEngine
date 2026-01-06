#ifndef BOARD_H
#define BOARD_H

// Define 'bb' as a 64-bit unsigned integer (Bitboard)
using bb = unsigned long long;
using Move = unsigned short;

// Piece encoding
enum { P, N, B, R, Q, K, p, n, b, r, q, k };
enum {WHITE, BLACK};
enum MoveFlag {
    QUIET           = 0b0000,
    DOUBLE_PUSH     = 0b0001,
    CASTLING        = 0b0010,
    CAPTURE         = 0b0100,
    EN_PASSANT      = 0b0101,
    PROMOTION       = 0b1000,
    PROMOTION_CAPTURE = 0b1100,
};

#include <string>
#include <vector>

class Board {
public:
    struct MoveList {
        Move moves[256];
        int count = 0;

        void add(Move m) {
            moves[count++] = m;
        }
    };

    Board();
    Board(const Board& other); // Copy constructor
    void print();
    bb getOccupancyBB();
    bb getWhiteOccupancyBB();
    bb getBlackOccupancyBB();
    void initMailbox();
    void printMailbox();
    MoveList generateMoves(bool onlyCaptures = false);
    MoveList getLegalMoves(MoveList);
    unsigned long long perft(int depth);
    void perftRoot(int depth);
    void makeMove(Move move);
    bool isSquareAttacked(int square, int attackerColor);
    void changeTurn();
    int getSideToMove() { return sideToMove; }
    void parseFEN(std::string fen);
    void reset();

    void makeNullMove();
    void unMakeNullMove();
    bool hasNonPawnMaterial(int color);

    // Zobrist Hashing
    bb getHash() const { return zobristHash; }
    bool isRepetition() const;
    void generateHash(); // Calculates hash from scratch

    Move createMove(int source, int target, int flags);
    int getSource(Move m);
    int getTarget(Move m);
    int getFlag(Move m);

    bb AFile = 0b0000000100000001000000010000000100000001000000010000000100000001;
    bb HFile = 0b1000000010000000100000001000000010000000100000001000000010000000;
    bb BFile = 0b0000001000000010000000100000001000000010000000100000001000000010;
    bb GFile = 0b0100000001000000010000000100000001000000010000000100000001000000;

    bb rank7 = 0b0000000011111111000000000000000000000000000000000000000000000000;
    bb rank2 = 0b0000000000000000000000000000000000000000000000001111111100000000;

    void clearBit(bb&);
    int getLSB(bb);
    struct {
        bb blackPawns;
        bb blackKnights;
        bb blackBishops;
        bb blackRooks;
        bb blackQueens;
        bb blackKing;
        bb whitePawns;
        bb whiteKnights;
        bb whiteBishops;
        bb whiteRooks;
        bb whiteQueens;
        bb whiteKing;
    } bitboards;
    signed int Mailbox[64];

    struct GameState {
        int enPassantSquare;
        int capturedPiece;
        bool castleWK;
        bool castleWQ;
        bool castleBK;
        bool castleBQ;
        bb history;
    };

    std::vector<GameState> historyStack;

    void unMakeMove(Move move);
    int gamePhase;

private:
    // Zobrist Keys
    bb zobristHash;
    std::vector<bb> history;

    static bb pieceKeys[12][64];
    static bb enPassantKeys[64];
    static bb castleKeys[16];
    static bb sideKey;
    static bool keysInitialized;
    static void initZobristKeys();

    void generatePawnMoves(MoveList &moveList, int color, bool onlyCaptures);
    void generateCastlingMoves(MoveList &moveList, int color);
    void generatePieceMoves(MoveList &moveList, int color, bool onlyCaptures);

    void generateKingMoves(MoveList &moveList, int color, bool onlyCaptures);
    void generateSlidingMoves(MoveList &moveList, int color, bool onlyCaptures); // For Bishops, Rooks, Queens
    void generateKnightMoves(MoveList &moveList, int color, bool onlyCaptures);

    bb getRookAttacks(int source, bb allOccupancy);
    bb getBishopAttacks(int source, bb allOccupancy);
    
    // Game State
    int sideToMove;      // 0 = White, 1 = Black
    int enPassantSquare; // 0-63, or -1 if none
    
    // Castling Rights (True if allowed)
    bool castleWK;
    bool castleWQ;
    bool castleBK;
    bool castleBQ;

};

#endif

