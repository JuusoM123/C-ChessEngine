#include "Board.h"
#include <iostream>
#include <bitset>
#include <intrin.h>
#include <random>

// Static Member Definitions
bb Board::pieceKeys[12][64];
bb Board::enPassantKeys[64];
bb Board::castleKeys[16];
bb Board::sideKey;
bool Board::keysInitialized = false;

// Phase weights: P=0, N=1, B=1, R=2, Q=4, K=0
const int phaseWeights[12] = {
    0, 1, 1, 2, 4, 0, // White P, N, B, R, Q, K
    0, 1, 1, 2, 4, 0  // Black p, n, b, r, q, k
};

void Board::initZobristKeys() {
    if (keysInitialized) return;
    
    std::mt19937_64 rng(123456789); // Fixed seed for reproducibility
    std::uniform_int_distribution<unsigned long long> dist;

    for (int p = 0; p < 12; p++) {
        for (int s = 0; s < 64; s++) {
            pieceKeys[p][s] = dist(rng);
        }
    }

    for (int s = 0; s < 64; s++) {
        enPassantKeys[s] = dist(rng);
    }

    for (int c = 0; c < 16; c++) {
        castleKeys[c] = dist(rng);
    }

    sideKey = dist(rng);
    keysInitialized = true;
}

Board::Board()
{
    initZobristKeys();
    reset();
}

Board::Board(const Board& other) {
    // Copy bitboards
    bitboards = other.bitboards;
    
    // Copy mailbox
    for (int i = 0; i < 64; i++) {
        Mailbox[i] = other.Mailbox[i];
    }
    
    // Copy game state
    sideToMove = other.sideToMove;
    enPassantSquare = other.enPassantSquare;
    castleWK = other.castleWK;
    castleWQ = other.castleWQ;
    castleBK = other.castleBK;
    castleBQ = other.castleBQ;
    
    // Copy zobrist hash and history
    zobristHash = other.zobristHash;
    history = other.history;
    
    // Copy history stack
    historyStack = other.historyStack;
    
    // Copy game phase
    gamePhase = other.gamePhase;
    
    // Copy file/rank masks
    AFile = other.AFile;
    HFile = other.HFile;
    BFile = other.BFile;
    GFile = other.GFile;
    rank7 = other.rank7;
    rank2 = other.rank2;
}

void Board::reset()
{
    // Initialize White Pieces
    bitboards.whitePawns   = 0xFF00ULL;                  // Rank 2
    bitboards.whiteKnights = 0x42ULL;                    // b1, g1
    bitboards.whiteBishops = 0x24ULL;                    // c1, f1
    bitboards.whiteRooks   = 0x81ULL;                    // a1, h1
    bitboards.whiteQueens  = 0x8ULL;                     // d1
    bitboards.whiteKing    = 0x10ULL;                    // e1

    // Initialize Black Pieces
    bitboards.blackPawns   = 0xFF000000000000ULL;        // Rank 7
    bitboards.blackKnights = 0x4200000000000000ULL;      // b8, g8
    bitboards.blackBishops = 0x2400000000000000ULL;      // c8, f8
    bitboards.blackRooks   = 0x8100000000000000ULL;      // a8, h8
    bitboards.blackQueens  = 0x800000000000000ULL;       // d8
    bitboards.blackKing    = 0x1000000000000000ULL;      // e8

    initMailbox();
    sideToMove = WHITE;
    
    enPassantSquare = -1;
    castleWK = true;
    castleWQ = true;
    castleBK = true;
    castleBQ = true;

    generateHash();
    history.clear();
    history.push_back(zobristHash);

    historyStack.clear();

    // Initialize Game Phase
    gamePhase = 0;
    // Calculate initial phase based on pieces
    auto countPhase = [&](bb board, int pieceType) {
        int count = 0;
        while (board) {
            count++;
            clearBit(board);
        }
        return count * phaseWeights[pieceType];
    };
    
    gamePhase += countPhase(bitboards.whiteKnights, N);
    gamePhase += countPhase(bitboards.whiteBishops, B);
    gamePhase += countPhase(bitboards.whiteRooks, R);
    gamePhase += countPhase(bitboards.whiteQueens, Q);
    gamePhase += countPhase(bitboards.blackKnights, n);
    gamePhase += countPhase(bitboards.blackBishops, b);
    gamePhase += countPhase(bitboards.blackRooks, r);
    gamePhase += countPhase(bitboards.blackQueens, q);
}

void Board::generateHash() {
    zobristHash = 0;
    
    // Pieces
    for (int square = 0; square < 64; square++) {
        if ((bitboards.whitePawns >> square) & 1) zobristHash ^= pieceKeys[P][square];
        else if ((bitboards.whiteKnights >> square) & 1) zobristHash ^= pieceKeys[N][square];
        else if ((bitboards.whiteBishops >> square) & 1) zobristHash ^= pieceKeys[B][square];
        else if ((bitboards.whiteRooks >> square) & 1) zobristHash ^= pieceKeys[R][square];
        else if ((bitboards.whiteQueens >> square) & 1) zobristHash ^= pieceKeys[Q][square];
        else if ((bitboards.whiteKing >> square) & 1) zobristHash ^= pieceKeys[K][square];
        else if ((bitboards.blackPawns >> square) & 1) zobristHash ^= pieceKeys[p][square];
        else if ((bitboards.blackKnights >> square) & 1) zobristHash ^= pieceKeys[n][square];
        else if ((bitboards.blackBishops >> square) & 1) zobristHash ^= pieceKeys[b][square];
        else if ((bitboards.blackRooks >> square) & 1) zobristHash ^= pieceKeys[r][square];
        else if ((bitboards.blackQueens >> square) & 1) zobristHash ^= pieceKeys[q][square];
        else if ((bitboards.blackKing >> square) & 1) zobristHash ^= pieceKeys[k][square];
    }

    // Side to move
    if (sideToMove == BLACK) {
        zobristHash ^= sideKey;
    }

    // Castling rights
    int castleMask = 0;
    if (castleWK) castleMask |= 1;
    if (castleWQ) castleMask |= 2;
    if (castleBK) castleMask |= 4;
    if (castleBQ) castleMask |= 8;
    zobristHash ^= castleKeys[castleMask];

    // En Passant
    if (enPassantSquare != -1) {
        zobristHash ^= enPassantKeys[enPassantSquare];
    }
}

bool Board::isRepetition() const {
    int count = 0;
    // Check history (excluding current position which is at the back)
    // We need to find if the current hash exists at least twice before in the history
    // for a 3-fold repetition claim.
    // However, standard engines often return draw on 1 repetition (2nd occurrence) 
    // to avoid the cycle.
    // Let's stick to strict 3-fold: current position + 2 previous occurrences.
    
    for (int i = static_cast<int>(history.size()) - 2; i >= 0; i--) {
        if (history[i] == zobristHash) {
            count++;
            if (count >= 2) return true;
        }
    }
    return false;
}

void Board::parseFEN(std::string fen)
{
    // Clear board
    bitboards.whitePawns = 0; bitboards.whiteKnights = 0; bitboards.whiteBishops = 0; bitboards.whiteRooks = 0; bitboards.whiteQueens = 0; bitboards.whiteKing = 0;
    bitboards.blackPawns = 0; bitboards.blackKnights = 0; bitboards.blackBishops = 0; bitboards.blackRooks = 0; bitboards.blackQueens = 0; bitboards.blackKing = 0;
    
    castleWK = false; castleWQ = false; castleBK = false; castleBQ = false;
    enPassantSquare = -1;

    size_t i = 0;
    int rank = 7;
    int file = 0;

    // 1. Piece Placement
    while (rank >= 0 && i < fen.length()) {
        char c = fen[i++];
        if (c == ' ') break; // End of piece placement
        if (c == '/') {
            rank--;
            file = 0;
        } else if (isdigit(c)) {
            file += (c - '0');
        } else {
            int square = rank * 8 + file;
            bb bit = 1ULL << square;
            switch (c) {
                case 'P': bitboards.whitePawns |= bit; break;
                case 'N': bitboards.whiteKnights |= bit; break;
                case 'B': bitboards.whiteBishops |= bit; break;
                case 'R': bitboards.whiteRooks |= bit; break;
                case 'Q': bitboards.whiteQueens |= bit; break;
                case 'K': bitboards.whiteKing |= bit; break;
                case 'p': bitboards.blackPawns |= bit; break;
                case 'n': bitboards.blackKnights |= bit; break;
                case 'b': bitboards.blackBishops |= bit; break;
                case 'r': bitboards.blackRooks |= bit; break;
                case 'q': bitboards.blackQueens |= bit; break;
                case 'k': bitboards.blackKing |= bit; break;
            }
            file++;
        }
    }

    // 2. Side to Move
    if (i < fen.length()) {
        sideToMove = (fen[i++] == 'w') ? WHITE : BLACK;
        i++; // Skip space
    }

    // 3. Castling Rights
    while (i < fen.length()) {
        char c = fen[i++];
        if (c == ' ') break;
        if (c == 'K') castleWK = true;
        if (c == 'Q') castleWQ = true;
        if (c == 'k') castleBK = true;
        if (c == 'q') castleBQ = true;
    }

    // 4. En Passant
    if (i < fen.length()) {
        char c = fen[i++];
        if (c != '-') {
            int f = c - 'a';
            int r = fen[i++] - '1';
            enPassantSquare = r * 8 + f;
        }
    }

    initMailbox();
    generateHash();
    history.clear();
    history.push_back(zobristHash);

    historyStack.clear();
}

void Board::print()
{
    std::cout << "Board initialized." << std::endl;
    std::cout << " Whole board occupancy:   " <<std::bitset<64>(getOccupancyBB()) << std::endl;
    std::cout << " White occupancy:         " <<std::bitset<64>(getWhiteOccupancyBB()) << std::endl;
    std::cout << " Black occupancy:         " <<std::bitset<64>(getBlackOccupancyBB()) << std::endl;
    printMailbox();

}

bb Board::getOccupancyBB()
{
    return bitboards.whitePawns   |
           bitboards.whiteKnights |
           bitboards.whiteBishops |
           bitboards.whiteRooks   |
           bitboards.whiteQueens  |
           bitboards.whiteKing    |
           bitboards.blackPawns   |
           bitboards.blackKnights |
           bitboards.blackBishops |
           bitboards.blackRooks   |
           bitboards.blackQueens  |
           bitboards.blackKing;
}

bb Board::getWhiteOccupancyBB()
{
    return bitboards.whitePawns   |
           bitboards.whiteKnights |
           bitboards.whiteBishops |
           bitboards.whiteRooks   |
           bitboards.whiteQueens  |
           bitboards.whiteKing;
}

bb Board::getBlackOccupancyBB()
{
    return bitboards.blackPawns   |
           bitboards.blackKnights |
           bitboards.blackBishops |
           bitboards.blackRooks   |
           bitboards.blackQueens  |
           bitboards.blackKing;
}

void Board::initMailbox()
{
    // 1. Clear the mailbox (set all to -1 for Empty)
    for(int i = 0; i < 64; i++)
    {
        Mailbox[i] = -1;
    }

    // 2. Map bitboards to the mailbox
    // We check each bitboard and if a bit is set, we place the piece in the mailbox
    
    auto fill = [&](bb board, int piece) {
        for (int i = 0; i < 64; i++)
        {
            if ((board >> i) & 1)
            {
                Mailbox[i] = piece;
            };
        }
    };

    fill(bitboards.whitePawns,   P);
    fill(bitboards.whiteKnights, N);
    fill(bitboards.whiteBishops, B);
    fill(bitboards.whiteRooks,   R);
    fill(bitboards.whiteQueens,  Q);
    fill(bitboards.whiteKing,    K);

    fill(bitboards.blackPawns,   p);
    fill(bitboards.blackKnights, n);
    fill(bitboards.blackBishops, b);
    fill(bitboards.blackRooks,   r);
    fill(bitboards.blackQueens,  q);
    fill(bitboards.blackKing,    k);
}

void Board::printMailbox()
{
    std::cout << "\nMailbox Representation:\n" << std::endl;
    
    // ASCII characters for pieces: P, N, B, R, Q, K, p, n, b, r, q, k
    const char pieceChars[] = "PNBRQKpnbrqk";

    for (int rank = 7; rank >= 0; rank--)
    {
        std::cout << rank + 1 << "  "; // Print rank number
        for (int file = 0; file < 8; file++)
        {
            int square = rank * 8 + file;
            int piece = Mailbox[square];

            if (piece == -1)
            {
                std::cout << ". ";
            } 
            else
            {
                std::cout << pieceChars[piece] << " ";
            }
        }
        std::cout << std::endl;
    }
    std::cout << "\n   a b c d e f g h" << std::endl;
}

void Board::clearBit(bb &bitboard)
{
    bitboard &= (bitboard - 1); // Clever bit-hack to remove the lowest set bit
}

int Board::getLSB(bb bitboard)
{
    unsigned long index;
    _BitScanForward64(&index, bitboard);
    return index;
}

Move Board::createMove(int source, int target, int flags)
{
    return source | target << 6 | flags << 12;
}

int Board::getSource(Move m)
{
    return m & 0b111111;
}

int Board::getTarget(Move m)
{
    return (m >> 6) & 0b111111;
}

int Board::getFlag(Move m)
{
    return (m >> 12) & 0b1111;
}

void Board::changeTurn()
{
    if( sideToMove == WHITE)
    {
        sideToMove = BLACK;
    }
    else
    {
        sideToMove = WHITE;
    }
}

Board::MoveList Board::generateMoves(bool onlyCaptures)
{
    MoveList moveList;
    if(sideToMove == WHITE)
    {
        generatePawnMoves(moveList, WHITE, onlyCaptures);
        generatePieceMoves(moveList, WHITE, onlyCaptures);
    }
    else
    {
        generatePawnMoves(moveList, BLACK, onlyCaptures);
        generatePieceMoves(moveList, BLACK, onlyCaptures);
    }
    return moveList;
}

void Board::generatePawnMoves(MoveList &moveList, int color, bool onlyCaptures)
{
    if(color == WHITE)
    {
        bb allOccupancy = getOccupancyBB();
        bb opponentsPieces = getBlackOccupancyBB();
        bb WhitePawns = bitboards.whitePawns;

        if (!onlyCaptures) {
            //Generate pushing moves
            bb singlePush = WhitePawns << 8 & ~allOccupancy;
            while (singlePush) {
                int targetSquare = getLSB(singlePush);
                int sourceSquare = targetSquare - 8;
                int flag = QUIET;
                if( targetSquare >= 56) {
                    flag = PROMOTION;
                }
                moveList.add(createMove(sourceSquare, targetSquare, flag));
                clearBit(singlePush);
            }

            //Generate double pushing moves
            bb doublePush = ((WhitePawns & rank2) << 8 & ~allOccupancy) << 8 & ~allOccupancy;
            while (doublePush) {
                int targetSquare = getLSB(doublePush);
                int sourceSquare = targetSquare - 16;
                int flag = DOUBLE_PUSH;
                moveList.add(createMove(sourceSquare, targetSquare, flag));
                clearBit(doublePush);
            }
        }

        bb rightCapture = (WhitePawns << 9 & ~AFile) & opponentsPieces;
        while (rightCapture) {
            int targetSquare = getLSB(rightCapture);
            int sourceSquare = targetSquare - 9;
            int flag = CAPTURE;
            if( targetSquare >= 56) {
                flag = PROMOTION_CAPTURE;
            }
            moveList.add(createMove(sourceSquare, targetSquare, flag));
            clearBit(rightCapture);
        }

        bb leftCapture = (WhitePawns << 7 & ~HFile) & opponentsPieces;
        while (leftCapture) {
            int targetSquare = getLSB(leftCapture);
            int sourceSquare = targetSquare - 7;
            int flag = CAPTURE;
            if( targetSquare >= 56) {
                flag = PROMOTION_CAPTURE;
            }
            moveList.add(createMove(sourceSquare, targetSquare, flag));
            clearBit(leftCapture);
        }

        // En Passant
        if (enPassantSquare != -1) {
            // Check capture to the left (from source - 9)
            // Target is enPassantSquare. Source must be enPassantSquare - 9.
            // We must check if there is a white pawn at (enPassantSquare - 9)
            // AND that we are not wrapping around files.
            
            // Capture Left (White Pawn at enPassantSquare - 9 captures to enPassantSquare)
            // This corresponds to a shift of << 9.
            // Check if enPassantSquare is a valid target for a pawn at (enPassantSquare - 9)
            // (enPassantSquare - 9) must be on the board and NOT on H-File (wrapping)
            // Actually, simpler:
            // If we have a pawn at (enPassantSquare - 9) and it's not on H-File (so it can capture "right" relative to itself, "left" relative to board view? No, White Pawn at index X captures index X+9 (NorthEast) or X+7 (NorthWest))
            
            // Let's stick to bitboard logic:
            bb epTarget = 1ULL << enPassantSquare;
            
            // Pawns that can capture "Right" (NorthEast, +9) into EP square
            // Source must be at (enPassantSquare - 9)
            if ((WhitePawns >> 9 & ~HFile) & (1ULL << (enPassantSquare - 9))) {
                 // Wait, logic error.
                 // Let's do: Find pawns that can capture the EP square.
                 // Pawns at (enPassantSquare - 9) capture +9 to EP.
                 // Pawns at (enPassantSquare - 7) capture +7 to EP.
            }

            // Correct Logic:
            // 1. Attackers from South-West (index - 9) -> Capture North-East (+9)
            // Check if there is a white pawn at (enPassantSquare - 9)
            // And ensure (enPassantSquare - 9) is not on H-File (which would wrap to A-file)
            int sourceSW = enPassantSquare - 9;
            if (sourceSW >= 0 && (sourceSW % 8) != 7 && ((WhitePawns >> sourceSW) & 1)) {
                moveList.add(createMove(sourceSW, enPassantSquare, EN_PASSANT));
            }

            // 2. Attackers from South-East (index - 7) -> Capture North-West (+7)
            int sourceSE = enPassantSquare - 7;
            if (sourceSE >= 0 && (sourceSE % 8) != 0 && ((WhitePawns >> sourceSE) & 1)) {
                moveList.add(createMove(sourceSE, enPassantSquare, EN_PASSANT));
            }
        }
    }
    else
    {
        bb allOccupancy = getOccupancyBB();
        bb opponentsPieces = getWhiteOccupancyBB();
        bb BlackPawns = bitboards.blackPawns;

        if (!onlyCaptures) {
            //Generate pushing moves
            bb singlePush = BlackPawns >> 8 & ~allOccupancy;
            while (singlePush) {
                int targetSquare = getLSB(singlePush);
                int sourceSquare = targetSquare + 8;
                int flag = QUIET;
                if( targetSquare <= 7) {
                    flag = PROMOTION;
                }
                moveList.add(createMove(sourceSquare, targetSquare, flag));
                clearBit(singlePush);
            }

            //Generate double pushing moves
            bb doublePush = ((BlackPawns & rank7) >> 8 & ~allOccupancy) >> 8 & ~allOccupancy;
            while (doublePush) {
                int targetSquare = getLSB(doublePush);
                int sourceSquare = targetSquare + 16;
                int flag = DOUBLE_PUSH;
                moveList.add(createMove(sourceSquare, targetSquare, flag));
                clearBit(doublePush);
            }
        }

        //Generate capture to left
        bb rightCapture = (BlackPawns >> 9 & ~HFile) & opponentsPieces;
        while (rightCapture) {
            int targetSquare = getLSB(rightCapture);
            int sourceSquare = targetSquare + 9;
            int flag = CAPTURE;
            if( targetSquare <= 7) {
                flag = PROMOTION_CAPTURE;
            }
            moveList.add(createMove(sourceSquare, targetSquare, flag));
            clearBit(rightCapture);
        }

        //Generate capture to right
        bb leftCapture = (BlackPawns >> 7 & ~AFile) & opponentsPieces;
        while (leftCapture) {
            int targetSquare = getLSB(leftCapture);
            int sourceSquare = targetSquare + 7;
            int flag = CAPTURE;
            if( targetSquare <= 7) {
                flag = PROMOTION_CAPTURE;
            }
            moveList.add(createMove(sourceSquare, targetSquare, flag));
            clearBit(leftCapture);
        }

        // En Passant (Black)
        if (enPassantSquare != -1) {
            // 1. Attackers from North-West (index + 9) -> Capture South-East (-9)
            int sourceNW = enPassantSquare + 9;
            if (sourceNW < 64 && (sourceNW % 8) != 0 && ((BlackPawns >> sourceNW) & 1)) {
                moveList.add(createMove(sourceNW, enPassantSquare, EN_PASSANT));
            }

            // 2. Attackers from North-East (index + 7) -> Capture South-West (-7)
            int sourceNE = enPassantSquare + 7;
            if (sourceNE < 64 && (sourceNE % 8) != 7 && ((BlackPawns >> sourceNE) & 1)) {
                moveList.add(createMove(sourceNE, enPassantSquare, EN_PASSANT));
            }
        }
    }
}

void Board::generateKingMoves(MoveList &moveList, int color, bool onlyCaptures)
{
    bb ownKing = (color == WHITE ) ? bitboards.whiteKing : bitboards.blackKing;
    bb ownPieces = (color == WHITE) ? getWhiteOccupancyBB() : getBlackOccupancyBB();
    bb enemyPieces = (color == WHITE) ? getBlackOccupancyBB() : getWhiteOccupancyBB();
    int sourceSquare = getLSB(ownKing);

    bb attacks = 0;
    attacks |= ownKing << 1 & ~AFile;
    attacks |= ownKing << 7 & ~HFile;
    attacks |= ownKing << 8;
    attacks |= ownKing << 9 & ~AFile;

    attacks |= ownKing >> 1 & ~HFile;
    attacks |= ownKing >> 7 & ~AFile;
    attacks |= ownKing >> 8;
    attacks |= ownKing >> 9 & ~HFile;

    //Filter out squares that have own piece on it.
    attacks &= ~ownPieces;

    while (attacks)
    {
        int targetSquare = getLSB(attacks);

        int flag = QUIET;
        if (1ULL << targetSquare & enemyPieces) {
            flag = CAPTURE;
        }

        if (!onlyCaptures || flag == CAPTURE) {
            moveList.add(createMove(sourceSquare, targetSquare, flag));
        }
        clearBit(attacks);
    }
    if (!onlyCaptures) {
        generateCastlingMoves(moveList, color);
    }
}

//helpers for rooks and bishops attack squares
bb Board::getRookAttacks(int source, bb allOccupancy)
{
    bb attacks = 0;

    // North
    for (int r = source + 8; r < 64; r += 8)
    {
        attacks |= (1ULL << r);
        if ((1ULL << r) & allOccupancy) break;
    }

    // South
    for (int r = source - 8; r >= 0; r -= 8)
    {
        attacks |= (1ULL << r);
        if ((1ULL << r) & allOccupancy) break;
    }

    // East
    for (int r = source + 1; (r % 8) != 0; r++)
    {
        attacks |= (1ULL << r);
        if ((1ULL << r) & allOccupancy) break;
    }

    // West
    for (int r = source - 1; (r % 8) != 7 && r >= 0; r--)
    {
        attacks |= (1ULL << r);
        if ((1ULL << r) & allOccupancy) break;
    }

    return attacks;
}

bb Board::getBishopAttacks(int source, bb allOccupancy)
{
    bb attacks = 0;

    // North East
    int r = source + 9;
    while (r < 64 && (r % 8) != 0) // Check bounds and wrap-around (if we hit A-file, we wrapped)
    {
        attacks |= (1ULL << r);
        if ((1ULL << r) & allOccupancy) break;
        r += 9;
    }

    // North West
    r = source + 7;
    while (r < 64 && (r % 8) != 7) // Check bounds and wrap-around (if we hit H-file, we wrapped)
    {
        attacks |= (1ULL << r);
        if ((1ULL << r) & allOccupancy) break;
        r += 7;
    }

    // South East
    r = source - 7;
    while (r >= 0 && (r % 8) != 0)
    {
        attacks |= (1ULL << r);
        if ((1ULL << r) & allOccupancy) break;
        r -= 7;
    }

    // South West
    r = source - 9;
    while (r >= 0 && (r % 8) != 7)
    {
        attacks |= (1ULL << r);
        if ((1ULL << r) & allOccupancy) break;
        r -= 9;
    }

    return attacks;
}

void Board::generateSlidingMoves(MoveList &moveList, int color, bool onlyCaptures)
{
    bb ownPieces = (color == WHITE) ? getWhiteOccupancyBB() : getBlackOccupancyBB();
    bb enemyPieces = (color == WHITE) ? getBlackOccupancyBB() : getWhiteOccupancyBB();
    bb allOccupancy = ownPieces | enemyPieces;

    //Rooks
    bb rooks = (color == WHITE) ? bitboards.whiteRooks : bitboards.blackRooks;
    while (rooks)
    {
        int sourceSquare = getLSB(rooks);
        clearBit(rooks);

        bb attacks = getRookAttacks(sourceSquare, allOccupancy);
        attacks &= ~ownPieces;

        while (attacks)
        {
            int targetSquare = getLSB(attacks);
            clearBit(attacks);
            int flag = QUIET;
            if (1ULL << targetSquare & enemyPieces) {
                flag = CAPTURE;
            }
            if (!onlyCaptures || flag == CAPTURE) {
                moveList.add(createMove(sourceSquare, targetSquare, flag));
            }
        }
    }

    //Bishops
    bb bishops = (color == WHITE) ? bitboards.whiteBishops : bitboards.blackBishops;
    while (bishops)
    {
        int sourceSquare = getLSB(bishops);
        clearBit(bishops);

        bb attacks = getBishopAttacks(sourceSquare, allOccupancy);
        attacks &= ~ownPieces;

        while (attacks)
        {
            int targetSquare = getLSB(attacks);
            clearBit(attacks);
            int flag = QUIET;
            if (1ULL << targetSquare & enemyPieces) {
                flag = CAPTURE;
            }
            if (!onlyCaptures || flag == CAPTURE) {
                moveList.add(createMove(sourceSquare, targetSquare, flag));
            }
        }
    }

    //Queens
    bb queens = (color == WHITE) ? bitboards.whiteQueens : bitboards.blackQueens;
    while (queens)
    {
        int sourceSquare = getLSB(queens);
        clearBit(queens);

        bb attacks = getRookAttacks(sourceSquare, allOccupancy) | getBishopAttacks(sourceSquare, allOccupancy);
        attacks &= ~ownPieces;

        while (attacks)
        {
            int targetSquare = getLSB(attacks);
            clearBit(attacks);
            int flag = QUIET;
            if (1ULL << targetSquare & enemyPieces) {
                flag = CAPTURE;
            }
            if (!onlyCaptures || flag == CAPTURE) {
                moveList.add(createMove(sourceSquare, targetSquare, flag));
            }
        }
    }
}

void Board::generateKnightMoves(MoveList &moveList, int color, bool onlyCaptures)
{
    bb knights = (color == WHITE) ? bitboards.whiteKnights : bitboards.blackKnights;
    bb ownPieces = (color == WHITE) ? getWhiteOccupancyBB() : getBlackOccupancyBB();
    bb enemyPieces = (color == WHITE) ? getBlackOccupancyBB() : getWhiteOccupancyBB();

    while (knights)
    {
        int sourceSquare = getLSB(knights);
        bb knightBB = 1ULL << sourceSquare;
        
        // Remove this knight to process the next one in the next iteration
        clearBit(knights);

        bb attacks = 0;
        // North moves (Positive shifts)
        attacks |= (knightBB << 17) & ~AFile;           // NNE
        attacks |= (knightBB << 15) & ~HFile;           // NNW
        attacks |= (knightBB << 10) & ~AFile & ~BFile;  // EEN
        attacks |= (knightBB << 6)  & ~HFile & ~GFile;  // WWN

        // South moves (Negative shifts)
        attacks |= (knightBB >> 17) & ~HFile;           // SSW
        attacks |= (knightBB >> 15) & ~AFile;           // SSE
        attacks |= (knightBB >> 10) & ~HFile & ~GFile;  // WWS
        attacks |= (knightBB >> 6)  & ~AFile & ~BFile;  // EES

        // Filter out squares occupied by own pieces
        attacks &= ~ownPieces;

        while (attacks)
        {
            int targetSquare = getLSB(attacks);
            
            int flag = QUIET;
            if ((1ULL << targetSquare) & enemyPieces) {
                flag = CAPTURE;
            }

            if (!onlyCaptures || flag == CAPTURE) {
                moveList.add(createMove(sourceSquare, targetSquare, flag));
            }
            clearBit(attacks);
        }
    }
}

void Board::generateCastlingMoves(MoveList &moveList, int color)
{
    int enemy = (color == WHITE) ? BLACK : WHITE;
    bb allOccupancy = getOccupancyBB();

    if (color == WHITE)
    {
        // King Side (e1 -> g1)
        if (castleWK)
        {
            // Check occupancy (f1, g1 must be empty)
            if (!((1ULL << 5) & allOccupancy) && !((1ULL << 6) & allOccupancy))
            {
                // Check attacks (e1, f1, g1 must not be attacked)
                if (!isSquareAttacked(4, enemy) && !isSquareAttacked(5, enemy) && !isSquareAttacked(6, enemy))
                {
                    moveList.add(createMove(4, 6, CASTLING));
                }
            }
        }
        // Queen Side (e1 -> c1)
        if (castleWQ)
        {
            // Check occupancy (d1, c1, b1 must be empty)
            if (!((1ULL << 3) & allOccupancy) && !((1ULL << 2) & allOccupancy) && !((1ULL << 1) & allOccupancy))
            {
                // Check attacks (e1, d1, c1 must not be attacked)
                if (!isSquareAttacked(4, enemy) && !isSquareAttacked(3, enemy) && !isSquareAttacked(2, enemy))
                {
                    moveList.add(createMove(4, 2, CASTLING));
                }
            }
        }
    }
    else
    {
        // King Side (e8 -> g8)
        if (castleBK)
        {
            if (!((1ULL << 61) & allOccupancy) && !((1ULL << 62) & allOccupancy))
            {
                if (!isSquareAttacked(60, enemy) && !isSquareAttacked(61, enemy) && !isSquareAttacked(62, enemy))
                {
                    moveList.add(createMove(60, 62, CASTLING));
                }
            }
        }
        // Queen Side (e8 -> c8)
        if (castleBQ)
        {
            if (!((1ULL << 59) & allOccupancy) && !((1ULL << 58) & allOccupancy) && !((1ULL << 57) & allOccupancy))
            {
                if (!isSquareAttacked(60, enemy) && !isSquareAttacked(59, enemy) && !isSquareAttacked(58, enemy))
                {
                    moveList.add(createMove(60, 58, CASTLING));
                }
            }
        }
    }
}

bool Board::isSquareAttacked(int square, int attackerColor)
{
    bb allOccupancy = getOccupancyBB();

    // 1. Pawns
    if (attackerColor == WHITE)
    {
        // Attacked by White Pawns from below?
        if (square >= 7 && (square % 8) != 7 && ((bitboards.whitePawns >> (square - 7)) & 1)) return true;
        if (square >= 9 && (square % 8) != 0 && ((bitboards.whitePawns >> (square - 9)) & 1)) return true;
    }
    else
    {
        // Attacked by Black Pawns from above?
        if (square <= 56 && (square % 8) != 0 && ((bitboards.blackPawns >> (square + 7)) & 1)) return true;
        if (square <= 54 && (square % 8) != 7 && ((bitboards.blackPawns >> (square + 9)) & 1)) return true;
    }

    // 2. Knights
    bb knights = (attackerColor == WHITE) ? bitboards.whiteKnights : bitboards.blackKnights;
    bb targetBB = (1ULL << square);
    bb attacks = 0;
    attacks |= (targetBB << 17) & ~AFile;
    attacks |= (targetBB << 15) & ~HFile;
    attacks |= (targetBB << 10) & ~AFile & ~BFile;
    attacks |= (targetBB << 6)  & ~HFile & ~GFile;
    attacks |= (targetBB >> 17) & ~HFile;
    attacks |= (targetBB >> 15) & ~AFile;
    attacks |= (targetBB >> 10) & ~HFile & ~GFile;
    attacks |= (targetBB >> 6)  & ~AFile & ~BFile;
    
    if (attacks & knights) return true;

    // 3. King
    bb king = (attackerColor == WHITE) ? bitboards.whiteKing : bitboards.blackKing;
    attacks = 0;
    attacks |= (targetBB << 1) & ~AFile;
    attacks |= (targetBB << 7) & ~HFile;
    attacks |= (targetBB << 8);
    attacks |= (targetBB << 9) & ~AFile;
    attacks |= (targetBB >> 1) & ~HFile;
    attacks |= (targetBB >> 7) & ~AFile;
    attacks |= (targetBB >> 8);
    attacks |= (targetBB >> 9) & ~HFile;
    
    if (attacks & king) return true;

    // 4. Rooks & Queens (Sliding)
    bb rooksQueens = (attackerColor == WHITE) ? (bitboards.whiteRooks | bitboards.whiteQueens) : (bitboards.blackRooks | bitboards.blackQueens);
    if (getRookAttacks(square, allOccupancy) & rooksQueens) return true;

    // 5. Bishops & Queens (Sliding)
    bb bishopsQueens = (attackerColor == WHITE) ? (bitboards.whiteBishops | bitboards.whiteQueens) : (bitboards.blackBishops | bitboards.blackQueens);
    if (getBishopAttacks(square, allOccupancy) & bishopsQueens) return true;

    return false;
}

void Board::generatePieceMoves(MoveList &moveList, int color, bool onlyCaptures)
{
    generateKingMoves(moveList, color, onlyCaptures);
    generateSlidingMoves(moveList, color, onlyCaptures);
    generateKnightMoves(moveList, color, onlyCaptures);
}

void Board::makeMove(Move move)
{
    int source = getSource(move);
    int target = getTarget(move);
    int flags = getFlag(move);

    GameState state = {};
    state.history = zobristHash;
    state.castleBK = castleBK;
    state.castleBQ = castleBQ;
    state.castleWK = castleWK;
    state.castleWQ = castleWQ;
    state.enPassantSquare = enPassantSquare;
    int capturedPiece = -1;
    
    // --- Zobrist: Remove old global state ---
    if (enPassantSquare != -1) zobristHash ^= enPassantKeys[enPassantSquare];
    
    int castleMask = 0;
    if (castleWK) castleMask |= 1;
    if (castleWQ) castleMask |= 2;
    if (castleBK) castleMask |= 4;
    if (castleBQ) castleMask |= 8;
    zobristHash ^= castleKeys[castleMask];

    // Identify the piece moving
    bb* pieceBB = nullptr;
    int pieceType = -1; // 0-5 White, 6-11 Black
    
    if (sideToMove == WHITE) {
        if ((bitboards.whitePawns >> source) & 1) { pieceBB = &bitboards.whitePawns; pieceType = P; }
        else if ((bitboards.whiteKnights >> source) & 1) { pieceBB = &bitboards.whiteKnights; pieceType = N; }
        else if ((bitboards.whiteBishops >> source) & 1) { pieceBB = &bitboards.whiteBishops; pieceType = B; }
        else if ((bitboards.whiteRooks >> source) & 1) { pieceBB = &bitboards.whiteRooks; pieceType = R; }
        else if ((bitboards.whiteQueens >> source) & 1) { pieceBB = &bitboards.whiteQueens; pieceType = Q; }
        else if ((bitboards.whiteKing >> source) & 1) { pieceBB = &bitboards.whiteKing; pieceType = K; }
    } else {
        if ((bitboards.blackPawns >> source) & 1) { pieceBB = &bitboards.blackPawns; pieceType = p; }
        else if ((bitboards.blackKnights >> source) & 1) { pieceBB = &bitboards.blackKnights; pieceType = n; }
        else if ((bitboards.blackBishops >> source) & 1) { pieceBB = &bitboards.blackBishops; pieceType = b; }
        else if ((bitboards.blackRooks >> source) & 1) { pieceBB = &bitboards.blackRooks; pieceType = r; }
        else if ((bitboards.blackQueens >> source) & 1) { pieceBB = &bitboards.blackQueens; pieceType = q; }
        else if ((bitboards.blackKing >> source) & 1) { pieceBB = &bitboards.blackKing; pieceType = k; }
    }

    if (flags == CAPTURE || flags == PROMOTION_CAPTURE) {
        if (sideToMove == WHITE) {
            // White moves, so check Black pieces
            if ((bitboards.blackPawns >> target) & 1)        capturedPiece = p;
            else if ((bitboards.blackKnights >> target) & 1) capturedPiece = n;
            else if ((bitboards.blackBishops >> target) & 1) capturedPiece = b;
            else if ((bitboards.blackRooks >> target) & 1)   capturedPiece = r;
            else if ((bitboards.blackQueens >> target) & 1)  capturedPiece = q;
            // King cannot be captured
        } else {
            // Black moves, so check White pieces
            if ((bitboards.whitePawns >> target) & 1)        capturedPiece = P;
            else if ((bitboards.whiteKnights >> target) & 1) capturedPiece = N;
            else if ((bitboards.whiteBishops >> target) & 1) capturedPiece = B;
            else if ((bitboards.whiteRooks >> target) & 1)   capturedPiece = R;
            else if ((bitboards.whiteQueens >> target) & 1)  capturedPiece = Q;
        }
    }

    state.capturedPiece = capturedPiece;
    historyStack.push_back(state);      //Save the board history before making the current move.

    // Update Game Phase (Captures)
    if (capturedPiece != -1) {
        gamePhase -= phaseWeights[capturedPiece];
    }

    // Handle captures FIRST (remove enemy piece at target BEFORE moving our piece there)
    bb* allBBs[] = {
        &bitboards.whitePawns, &bitboards.whiteKnights, &bitboards.whiteBishops, &bitboards.whiteRooks, &bitboards.whiteQueens, &bitboards.whiteKing,
        &bitboards.blackPawns, &bitboards.blackKnights, &bitboards.blackBishops, &bitboards.blackRooks, &bitboards.blackQueens, &bitboards.blackKing
    };
    
    for (int i = 0; i < 12; i++) {
        bb* bbPtr = allBBs[i];
        if (bbPtr != pieceBB) {
            if ((*bbPtr >> target) & 1) {
                *bbPtr &= ~(1ULL << target);
                zobristHash ^= pieceKeys[i][target]; // Remove captured piece
            }
        }
    }

    if (pieceBB) {
        // --- Zobrist: Move Piece ---
        zobristHash ^= pieceKeys[pieceType][source]; // Remove from source
        zobristHash ^= pieceKeys[pieceType][target]; // Add to target

        // Remove from source
        *pieceBB &= ~(1ULL << source);
        // Add to target
        *pieceBB |= (1ULL << target);
    }
    
    // Handle Castling (Move the Rook)
    if (flags == CASTLING) {
        if (target == 6) { // g1 (White King Side)
            bitboards.whiteRooks &= ~(1ULL << 7); // Remove h1
            bitboards.whiteRooks |= (1ULL << 5);  // Add f1
            zobristHash ^= pieceKeys[R][7];
            zobristHash ^= pieceKeys[R][5];
        } else if (target == 2) { // c1 (White Queen Side)
            bitboards.whiteRooks &= ~(1ULL << 0); // Remove a1
            bitboards.whiteRooks |= (1ULL << 3);  // Add d1
            zobristHash ^= pieceKeys[R][0];
            zobristHash ^= pieceKeys[R][3];
        } else if (target == 62) { // g8 (Black King Side)
            bitboards.blackRooks &= ~(1ULL << 63); // Remove h8
            bitboards.blackRooks |= (1ULL << 61);  // Add f8
            zobristHash ^= pieceKeys[r][63];
            zobristHash ^= pieceKeys[r][61];
        } else if (target == 58) { // c8 (Black Queen Side)
            bitboards.blackRooks &= ~(1ULL << 56); // Remove a8
            bitboards.blackRooks |= (1ULL << 59);  // Add d8
            zobristHash ^= pieceKeys[r][56];
            zobristHash ^= pieceKeys[r][59];
        }
    }

    // Handle En Passant Capture (remove the pawn behind the target)
    if (flags == EN_PASSANT) {
        if (sideToMove == WHITE) {
            // White captured en passant, remove black pawn at target - 8
            bitboards.blackPawns &= ~(1ULL << (target - 8));
            zobristHash ^= pieceKeys[p][target - 8];
        } else {
            // Black captured en passant, remove white pawn at target + 8
            bitboards.whitePawns &= ~(1ULL << (target + 8));
            zobristHash ^= pieceKeys[P][target + 8];
        }
    }

    // Handle Promotion
    if (flags == PROMOTION || flags == PROMOTION_CAPTURE) {
        // Remove the pawn from the target square (it was just moved there)
        if (sideToMove == WHITE) {
            bitboards.whitePawns &= ~(1ULL << target);
            bitboards.whiteQueens |= (1ULL << target); // Auto-queen for now
            zobristHash ^= pieceKeys[P][target];
            zobristHash ^= pieceKeys[Q][target];
            gamePhase += phaseWeights[Q]; // Add Queen weight (Pawn is 0)
        } else {
            bitboards.blackPawns &= ~(1ULL << target);
            bitboards.blackQueens |= (1ULL << target); // Auto-queen for now
            zobristHash ^= pieceKeys[p][target];
            zobristHash ^= pieceKeys[q][target];
            gamePhase += phaseWeights[q]; // Add Queen weight (Pawn is 0)
        }
    }

    // --- Mailbox update (incremental) ---
    // Mailbox is used for move ordering (MVV/LVA) and debug printing.
    // Keep it consistent with bitboards to avoid stale-piece lookups.
    if (pieceType != -1) {
        Mailbox[source] = -1;
        int placedPiece = pieceType;
        if (flags == PROMOTION || flags == PROMOTION_CAPTURE) {
            placedPiece = (sideToMove == WHITE) ? Q : q; // auto-queen
        }
        Mailbox[target] = placedPiece;
    }

    if (flags == EN_PASSANT) {
        int capturedSq = (sideToMove == WHITE) ? (target - 8) : (target + 8);
        if (capturedSq >= 0 && capturedSq < 64) {
            Mailbox[capturedSq] = -1;
        }
    }

    if (flags == CASTLING) {
        if (target == 6) { // g1
            Mailbox[7] = -1;
            Mailbox[5] = R;
        } else if (target == 2) { // c1
            Mailbox[0] = -1;
            Mailbox[3] = R;
        } else if (target == 62) { // g8
            Mailbox[63] = -1;
            Mailbox[61] = r;
        } else if (target == 58) { // c8
            Mailbox[56] = -1;
            Mailbox[59] = r;
        }
    }

    // --- Update Game State ---

    // 1. En Passant
    if (flags == DOUBLE_PUSH) {
        // Set EP square to the square behind the pawn
        if (sideToMove == WHITE) enPassantSquare = target - 8;
        else                     enPassantSquare = target + 8;
    } else {
        enPassantSquare = -1;
    }

    // 2. Castling Rights
    // If King moves, lose rights
    if (pieceType == K) { castleWK = false; castleWQ = false; }
    if (pieceType == k) { castleBK = false; castleBQ = false; }

    // If Rook moves, lose specific right
    if (pieceType == R) {
        if (source == 0) castleWQ = false; // a1
        if (source == 7) castleWK = false; // h1
    }
    if (pieceType == r) {
        if (source == 56) castleBQ = false; // a8
        if (source == 63) castleBK = false; // h8
    }

    // If Rook is captured, lose specific right
    // We don't know exactly which piece was captured easily without checking before, 
    // but we can check the target square.
    if (target == 0) castleWQ = false; // a1 rook captured
    if (target == 7) castleWK = false; // h1 rook captured
    if (target == 56) castleBQ = false; // a8 rook captured
    if (target == 63) castleBK = false; // h8 rook captured
    
    // --- Zobrist: Add new global state ---
    if (enPassantSquare != -1) zobristHash ^= enPassantKeys[enPassantSquare];
    
    castleMask = 0;
    if (castleWK) castleMask |= 1;
    if (castleWQ) castleMask |= 2;
    if (castleBK) castleMask |= 4;
    if (castleBQ) castleMask |= 8;
    zobristHash ^= castleKeys[castleMask];

    zobristHash ^= sideKey;

    //initMailbox(); // Refresh mailbox
    changeTurn();
    
    //generateHash();
    
    history.push_back(zobristHash);
}

Board::MoveList Board::getLegalMoves(MoveList pseudoMoves)
{
    MoveList legalMoves;
    for (int i = 0; i < pseudoMoves.count; i++)
    {
        Move move = pseudoMoves.moves[i];
        makeMove(move);

        int kingSquare = -1;

        int moverSide = (sideToMove == WHITE) ? BLACK : WHITE;
        
        if (moverSide == WHITE) {
            if (bitboards.whiteKing)
                kingSquare = getLSB(bitboards.whiteKing);
        } else {
            if (bitboards.blackKing)
                kingSquare = getLSB(bitboards.blackKing);
        }

        if (kingSquare != -1) {
            // Check if the king is attacked by the *current* side to move (the opponent)
            if (!isSquareAttacked(kingSquare, sideToMove)) {
                legalMoves.add(move);
            }
        }
        unMakeMove(move);
    }
    return legalMoves;
}

unsigned long long Board::perft(int depth)
{
    if (depth == 0)
    {
        return 1ULL;
    }

    MoveList moves = generateMoves();
    // MoveList legalMoves = getLegalMoves(moves); // Optimization: Don't filter separately
    
    unsigned long long nodes = 0;

    for (int i = 0; i < moves.count; i++)
    {
        makeMove(moves.moves[i]);
        
        int moverSide = (sideToMove == WHITE) ? BLACK : WHITE;
        int kingSquare = -1;
        
        if (moverSide == WHITE) {
            if (bitboards.whiteKing)
                kingSquare = getLSB(bitboards.whiteKing);
        } else {
            if (bitboards.blackKing)
                kingSquare = getLSB(bitboards.blackKing);
        }

        if (kingSquare != -1) {
            // Check if the king is attacked by the *current* side to move (the opponent)
            if (isSquareAttacked(kingSquare, sideToMove)) {
                // Illegal move, king is in check
                unMakeMove(moves.moves[i]);
                continue;
            }
        }

        nodes += perft(depth - 1);
        unMakeMove(moves.moves[i]);
    }

    return nodes;
}
void Board::perftRoot(int depth)
{
    MoveList moves = generateMoves();
    unsigned long long totalNodes = 0;

    std::cout << "Perft " << depth << " Breakdown:" << std::endl;

    for (int i = 0; i < moves.count; i++)
    {
        Board nextBoard = *this;
        nextBoard.makeMove(moves.moves[i]);

        int moverSide = (nextBoard.sideToMove == WHITE) ? BLACK : WHITE;
        int kingSquare = -1;
        
        if (moverSide == WHITE) {
            if (nextBoard.bitboards.whiteKing)
                kingSquare = getLSB(nextBoard.bitboards.whiteKing);
        } else {
            if (nextBoard.bitboards.blackKing)
                kingSquare = getLSB(nextBoard.bitboards.blackKing);
        }

        if (kingSquare != -1) {
            if (nextBoard.isSquareAttacked(kingSquare, nextBoard.sideToMove)) {
                continue;
            }
        }

        unsigned long long nodes = nextBoard.perft(depth - 1);
        totalNodes += nodes;
        
        int source = getSource(moves.moves[i]);
        int target = getTarget(moves.moves[i]);
        int flag = getFlag(moves.moves[i]);
        
        std::cout << (char)('a' + (source % 8)) << (char)('1' + (source / 8))
                  << (char)('a' + (target % 8)) << (char)('1' + (target / 8));
        if (flag == PROMOTION || flag == PROMOTION_CAPTURE) std::cout << "q";
        std::cout << ": " << nodes << std::endl;
    }
    std::cout << "Total: " << totalNodes << std::endl;
}

void Board::unMakeMove(Move move)
{
    changeTurn(); // Back to the side that made the move
    
    GameState state = historyStack.back();
    historyStack.pop_back();
    history.pop_back();

    int source = getSource(move);
    int target = getTarget(move);
    int flags = getFlag(move);

    // Restore state
    enPassantSquare = state.enPassantSquare;
    castleWK = state.castleWK;
    castleWQ = state.castleWQ;
    castleBK = state.castleBK;
    castleBQ = state.castleBQ;
    zobristHash = state.history;

    // 1. Move the piece back (from target to source)
    bb* pieceBB = nullptr;

    if (sideToMove == WHITE) {
        if (flags == PROMOTION || flags == PROMOTION_CAPTURE) {
            // Remove promoted piece (Queen)
            if ((bitboards.whiteQueens >> target) & 1) { pieceBB = &bitboards.whiteQueens; }
            if (pieceBB) *pieceBB &= ~(1ULL << target);
            
            // Place Pawn at source
            bitboards.whitePawns |= (1ULL << source);
            gamePhase -= phaseWeights[Q]; // Remove Queen weight
        } else {
            if ((bitboards.whitePawns >> target) & 1)        { pieceBB = &bitboards.whitePawns; }
            else if ((bitboards.whiteKnights >> target) & 1) { pieceBB = &bitboards.whiteKnights; }
            else if ((bitboards.whiteBishops >> target) & 1) { pieceBB = &bitboards.whiteBishops; }
            else if ((bitboards.whiteRooks >> target) & 1)   { pieceBB = &bitboards.whiteRooks; }
            else if ((bitboards.whiteQueens >> target) & 1)  { pieceBB = &bitboards.whiteQueens; }
            else if ((bitboards.whiteKing >> target) & 1)    { pieceBB = &bitboards.whiteKing; }
            
            if (pieceBB) {
                *pieceBB &= ~(1ULL << target);
                *pieceBB |= (1ULL << source);
            }
        }
    } else {
        if (flags == PROMOTION || flags == PROMOTION_CAPTURE) {
             if ((bitboards.blackQueens >> target) & 1) { pieceBB = &bitboards.blackQueens; }
             if (pieceBB) *pieceBB &= ~(1ULL << target);
             bitboards.blackPawns |= (1ULL << source);
             gamePhase -= phaseWeights[q]; // Remove Queen weight
        } else {
            if ((bitboards.blackPawns >> target) & 1)        { pieceBB = &bitboards.blackPawns; }
            else if ((bitboards.blackKnights >> target) & 1) { pieceBB = &bitboards.blackKnights; }
            else if ((bitboards.blackBishops >> target) & 1) { pieceBB = &bitboards.blackBishops; }
            else if ((bitboards.blackRooks >> target) & 1)   { pieceBB = &bitboards.blackRooks; }
            else if ((bitboards.blackQueens >> target) & 1)  { pieceBB = &bitboards.blackQueens; }
            else if ((bitboards.blackKing >> target) & 1)    { pieceBB = &bitboards.blackKing; }

            if (pieceBB) {
                *pieceBB &= ~(1ULL << target);
                *pieceBB |= (1ULL << source);
            }
        }
    }

    // 2. Restore Captured Piece
    if (state.capturedPiece != -1) {
        gamePhase += phaseWeights[state.capturedPiece]; // Restore phase
        bb* capturedBB = nullptr;
        switch (state.capturedPiece) {
            case P: capturedBB = &bitboards.whitePawns; break;
            case N: capturedBB = &bitboards.whiteKnights; break;
            case B: capturedBB = &bitboards.whiteBishops; break;
            case R: capturedBB = &bitboards.whiteRooks; break;
            case Q: capturedBB = &bitboards.whiteQueens; break;
            case K: capturedBB = &bitboards.whiteKing; break;
            case p: capturedBB = &bitboards.blackPawns; break;
            case n: capturedBB = &bitboards.blackKnights; break;
            case b: capturedBB = &bitboards.blackBishops; break;
            case r: capturedBB = &bitboards.blackRooks; break;
            case q: capturedBB = &bitboards.blackQueens; break;
            case k: capturedBB = &bitboards.blackKing; break;
        }
        if (capturedBB) *capturedBB |= (1ULL << target);
    }

    // 3. Handle En Passant Capture Restoration
    if (flags == EN_PASSANT) {
        if (sideToMove == WHITE) {
            bitboards.blackPawns |= (1ULL << (target - 8));
        } else {
            bitboards.whitePawns |= (1ULL << (target + 8));
        }
    }

    // 4. Handle Castling Rook Restoration
    if (flags == CASTLING) {
        if (target == 6) { // g1
            bitboards.whiteRooks &= ~(1ULL << 5); // Remove f1
            bitboards.whiteRooks |= (1ULL << 7);  // Add h1
        } else if (target == 2) { // c1
            bitboards.whiteRooks &= ~(1ULL << 3); // Remove d1
            bitboards.whiteRooks |= (1ULL << 0);  // Add a1
        } else if (target == 62) { // g8
            bitboards.blackRooks &= ~(1ULL << 61); // Remove f8
            bitboards.blackRooks |= (1ULL << 63);  // Add h8
        } else if (target == 58) { // c8
            bitboards.blackRooks &= ~(1ULL << 59); // Remove d8
            bitboards.blackRooks |= (1ULL << 56);  // Add a8
        }
    }

    // --- Mailbox update (incremental) ---
    // After unmake, restore the moved piece to source and restore any captured piece.
    if (flags == PROMOTION || flags == PROMOTION_CAPTURE) {
        Mailbox[source] = (sideToMove == WHITE) ? P : p;
        Mailbox[target] = (state.capturedPiece != -1) ? state.capturedPiece : -1;
    } else if (flags == EN_PASSANT) {
        Mailbox[source] = (sideToMove == WHITE) ? P : p;
        Mailbox[target] = -1;
        int capturedSq = (sideToMove == WHITE) ? (target - 8) : (target + 8);
        if (capturedSq >= 0 && capturedSq < 64) {
            Mailbox[capturedSq] = (state.capturedPiece != -1) ? state.capturedPiece : ((sideToMove == WHITE) ? p : P);
        }
    } else if (flags == CASTLING) {
        // King back
        Mailbox[source] = (sideToMove == WHITE) ? K : k;
        Mailbox[target] = -1;
        // Rook back
        if (target == 6) { // g1
            Mailbox[7] = R;
            Mailbox[5] = -1;
        } else if (target == 2) { // c1
            Mailbox[0] = R;
            Mailbox[3] = -1;
        } else if (target == 62) { // g8
            Mailbox[63] = r;
            Mailbox[61] = -1;
        } else if (target == 58) { // c8
            Mailbox[56] = r;
            Mailbox[59] = -1;
        }
    } else {
        int movedPiece = Mailbox[target];
        Mailbox[source] = movedPiece;
        Mailbox[target] = (state.capturedPiece != -1) ? state.capturedPiece : -1;
    }
}


void Board::makeNullMove()
{
    // 1. Create a GameState to save current metadata (just like in makeMove)
    GameState state = {};
    state.history = zobristHash;
    state.castleBK = castleBK;
    state.castleBQ = castleBQ;
    state.castleWK = castleWK;
    state.castleWQ = castleWQ;
    state.enPassantSquare = enPassantSquare;
    state.capturedPiece = -1; // No piece is captured in a null move

    historyStack.push_back(state);

    // 2. Update Zobrist Hash
    // Remove current en passant square from hash if it exists
    if (enPassantSquare != -1) {
        zobristHash ^= enPassantKeys[enPassantSquare];
    }

    // Flip the side to move in the hash
    zobristHash ^= sideKey;

    // 3. Update Board State
    enPassantSquare = -1; // Clear en passant
    changeTurn();         // Switch sides

    // 4. Update history path
    history.push_back(zobristHash);
}

void Board::unMakeNullMove()
{
    // 1. Flip the turn back
    changeTurn();

    // 2. Retrieve the state from before the null move
    GameState state = historyStack.back();
    historyStack.pop_back();
    history.pop_back();

    // 3. Restore the metadata
    enPassantSquare = state.enPassantSquare;
    castleWK = state.castleWK;
    castleWQ = state.castleWQ;
    castleBK = state.castleBK;
    castleBQ = state.castleBQ;
    zobristHash = state.history;
}

bool Board::hasNonPawnMaterial(int color) {
    if (color == WHITE) {
        return bitboards.whiteKnights || bitboards.whiteBishops || 
               bitboards.whiteRooks   || bitboards.whiteQueens;
    } else {
        return bitboards.blackKnights || bitboards.blackBishops || 
               bitboards.blackRooks   || bitboards.blackQueens;
    }
}