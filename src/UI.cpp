#include "UI.h"
#include "Search.h"
#include "Evaluation.h"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <chrono>
#include <optional>
#include <thread>
#include <memory>
#include <atomic>
#include <vector>
#include <filesystem>

UI::UI(Board& b, const std::string& exeDir) : board(b), book((std::filesystem::path(exeDir) / ".." / "grandmaster_games.txt").string()), tt(64) {} // 64MB TT


void UI::run() {
    // Check if we are running in UCI mode (usually no arguments, but we can just listen)
    // For now, we keep the prompt but handle UCI commands.
    // Standard UCI engines don't print prompts, but for hybrid use it's okay.
    // If the first command is "uci", we should probably stop printing prompts.
    
    std::string input;
    bool uciMode = false;

    while (true) {
        if (!uciMode) std::cout << "\n> ";
        if (!std::getline(std::cin, input)) break;
        
        // Trim whitespace
        input.erase(0, input.find_first_not_of(" \t\n\r\f\v"));
        input.erase(input.find_last_not_of(" \t\n\r\f\v") + 1);

        if (input.empty()) continue;
        if (input == "quit" || input == "exit") break;
        
        if (input == "uci") {
            uciMode = true;
            std::cout << "id name ChessEngine (" << __DATE__ << " " << __TIME__ << ")" << std::endl;
            std::cout << "id author Juuso Makinen" << std::endl;
            std::cout << "option name Threads type spin default " << uciThreads << " min 1 max 128" << std::endl;
            std::cout << "uciok" << std::endl;
            continue;
        }

        if (input.rfind("setoption", 0) == 0) {
            // Minimal UCI option handling
            // Supported: setoption name Threads value N
            std::stringstream ss(input);
            std::string tok;
            ss >> tok; // setoption
            ss >> tok; // name
            std::string name;
            while (ss >> tok) {
                if (tok == "value") break;
                if (!name.empty()) name += " ";
                name += tok;
            }
            std::string valueStr;
            ss >> valueStr;

            if (name == "Threads") {
                try {
                    int n = std::stoi(valueStr);
                    if (n < 1) n = 1;
                    if (n > 128) n = 128;
                    uciThreads = n;
                } catch (...) {
                    // Ignore invalid
                }
            }
            continue;
        }

        if (input == "isready") {
            std::cout << "readyok" << std::endl;
            continue;
        }

        if (input == "ucinewgame") {
            board.reset();
            book.reset();
            tt.clear();
            bookEnabled = true;
            continue;
        }

        if (input.substr(0, 8) == "position") {
            positionValid = true;
            std::stringstream ss(input);
            std::string command, type;
            ss >> command >> type;
            
            if (type == "startpos") {
                board.reset();
                book.reset();
                bookEnabled = true;
                std::string movesKeyword;
                if (ss >> movesKeyword && movesKeyword == "moves") {
                    Board snapshot = board;
                    std::string moveStr;
                    while (ss >> moveStr) {
                        // Parse and make move
                        Board::MoveList moves = board.generateMoves();
                        moves = board.getLegalMoves(moves);
                        int src = parseSquare(moveStr.substr(0, 2));
                        int tgt = parseSquare(moveStr.substr(2, 2));
                        char promo = (moveStr.length() > 4) ? moveStr[4] : ' ';

                        bool found = false;
                        for (int i = 0; i < moves.count; i++) {
                            Move m = moves.moves[i];
                            if (board.getSource(m) == src && board.getTarget(m) == tgt) {
                                // Check promotion
                                if (promo != ' ') {
                                    int flag = board.getFlag(m);
                                    if (flag == PROMOTION || flag == PROMOTION_CAPTURE) {
                                        // Simplified: Assume Queen promotion for now as engine only generates auto-queen
                                        // To support underpromotion, we need to update move generation/flagging
                                        // For now, just match source/target
                                    }
                                }
                                book.updateGames(book.moveToSAN(board, m));
                                board.makeMove(m);
                                found = true;
                                break;
                            }
                        }

                        if (!found) {
                            std::cout << "info string error: could not apply GUI move '" << moveStr << "'" << std::endl;
                            positionValid = false;
                            board = snapshot;
                            book.reset();
                            bookEnabled = false;
                            break;
                        }
                    }
                }
            } else if (type == "fen") {
                // Parse FEN
                // We need to read the rest of the line to get the full FEN string (which contains spaces)
                std::string rest;
                std::getline(ss, rest);
                
                // Trim leading whitespace from rest
                size_t first = rest.find_first_not_of(" \t");
                if (first != std::string::npos) {
                    rest = rest.substr(first);
                }

                size_t movesPos = rest.find("moves");
                std::string fenPart = rest;
                std::string movesPart = "";
                
                if (movesPos != std::string::npos) {
                    fenPart = rest.substr(0, movesPos);
                    movesPart = rest.substr(movesPos + 6); // skip "moves "
                }
                
                board.parseFEN(fenPart);
                book.reset();
                bookEnabled = false; // Book only makes sense when tracking from startpos
                
                if (!movesPart.empty()) {
                    Board snapshot = board;
                    std::stringstream movesSS(movesPart);
                    std::string moveStr;
                    while (movesSS >> moveStr) {
                         Board::MoveList moves = board.generateMoves();
                        moves = board.getLegalMoves(moves);
                        int src = parseSquare(moveStr.substr(0, 2));
                        int tgt = parseSquare(moveStr.substr(2, 2));

                        bool found = false;
                        for (int i = 0; i < moves.count; i++) {
                            Move m = moves.moves[i];
                            if (board.getSource(m) == src && board.getTarget(m) == tgt) {
                                book.updateGames(book.moveToSAN(board, m));
                                board.makeMove(m);
                                found = true;
                                break;
                            }
                        }

                        if (!found) {
                            std::cout << "info string error: could not apply GUI move '" << moveStr << "'" << std::endl;
                            positionValid = false;
                            board = snapshot;
                            book.reset();
                            bookEnabled = false;
                            break;
                        }
                    }
                }
            }
            continue;
        }

        if (input.substr(0, 2) == "go") {
            if (!positionValid) {
                std::cout << "info string error: refusing to search because the last 'position' command could not be fully applied" << std::endl;
                std::cout << "bestmove 0000" << std::endl;
                continue;
            }
            // Parse params (wtime, btime, winc, binc, depth, movetime)
            int depth = 64; // Default max depth
            int wtime = -1, btime = -1, winc = 0, binc = 0, movetime = -1;
            bool hasDepthParam = false;
            
            std::stringstream ss(input);
            std::string token;
            while (ss >> token) {
                if (token == "depth") { ss >> depth; hasDepthParam = true; }
                else if (token == "wtime") ss >> wtime;
                else if (token == "btime") ss >> btime;
                else if (token == "winc") ss >> winc;
                else if (token == "binc") ss >> binc;
                else if (token == "movetime") ss >> movetime;
            }
            
            int timeAllocated = 0;
            if (movetime != -1) {
                timeAllocated = movetime;
                timeAllocated -= 50;
                if (timeAllocated < 10) timeAllocated = 10;
            } else if (wtime != -1 && btime != -1) {
                int t = (board.getSideToMove() == WHITE) ? wtime : btime;
                int inc = (board.getSideToMove() == WHITE) ? winc : binc;
                
                // Simple time management: time / 20 + inc
                timeAllocated = t / 20 + inc;

                // Keep a small buffer so we don't flag from overhead.
                int maxAlloc = t - 100;
                if (maxAlloc < 10) maxAlloc = 10;
                if (timeAllocated > maxAlloc) timeAllocated = maxAlloc;
                if (timeAllocated < 50) timeAllocated = 50;
            }

            // If caller specified an explicit fixed depth and did not provide any time controls,
            // run an unlimited-time fixed-depth search.
            if (hasDepthParam && movetime == -1 && wtime == -1 && btime == -1) {
                timeAllocated = 0;
            }

            // Safety: avoid an unlimited search if neither depth nor time controls were provided.
            // Default to 50ms
            if (!hasDepthParam && timeAllocated <= 0) {
                timeAllocated = 50; // milliseconds
            }

            Move bestMove = 0;
            bool isBook = false;
            if (bookEnabled) {
                bestMove = book.getBookMove(board);
                isBook = (bestMove != 0);
            }

            if (bestMove == 0) {
                std::atomic<bool> stopFlag(false);
                std::atomic<unsigned long long> globalNodes(0);
                int numThreads = uciThreads;
                if (numThreads < 1) numThreads = 1;
                
                std::vector<std::thread> threads;
                std::vector<Move> threadResults(numThreads, 0);
                std::vector<std::unique_ptr<Search>> searchers;
                std::vector<Board> threadBoards;
                threadBoards.reserve(numThreads);
                for (int i = 0; i < numThreads; ++i) {
                    threadBoards.push_back(board);
                }
                
                // Create searchers
                for (int i = 0; i < numThreads; ++i) {
                    // Main thread is index 0, helpers are 1..N-1
                    // Helpers are silent
                    bool silent = (i > 0);
                    searchers.push_back(std::make_unique<Search>(tt, stopFlag, globalNodes, silent));
                }
                
                // Start helper threads
                for (int i = 1; i < numThreads; ++i) {
                    threads.emplace_back([&, i]() {
                        threadResults[i] = searchers[i]->search(threadBoards[i], depth, 0); // No time limit for helpers
                    });
                }
                
                // Main thread search
                threadResults[0] = searchers[0]->search(threadBoards[0], depth, timeAllocated);
                
                // Stop helpers
                stopFlag = true;
                for (auto& t : threads) {
                    if (t.joinable()) t.join();
                }
                
                // Use main thread's result
                bestMove = threadResults[0];
            }

            // If there is no legal move (checkmate/stalemate) or search aborted,
            // UCI allows bestmove 0000 (null move) for no legal moves.
            // However, in online play an occasional spurious 0000 can cause an instant loss.
            // If search returned 0 but there *is* at least one legal move, play a safe fallback.
            if (bestMove == 0) {
                Board::MoveList legal = board.getLegalMoves(board.generateMoves());
                if (legal.count > 0) {
                    bestMove = legal.moves[0];
                    std::cout << "info string warning: search returned no bestmove; playing fallback" << std::endl;
                } else {
                    if (isBook) {
                        std::cout << "info string Book move" << std::endl;
                    }
                    std::cout << "bestmove 0000" << std::endl;
                    continue;
                }
            }

            int src = board.getSource(bestMove);
            int tgt = board.getTarget(bestMove);
            std::optional<char> promotion;
            int flag = board.getFlag(bestMove);
            if (flag == PROMOTION || flag == PROMOTION_CAPTURE) {
                promotion = 'q';
            }
            if (isBook) {
                std::cout << "info string Book move" << std::endl;
            }
            if (promotion.has_value())
            {
                std::cout << "bestmove " << (char)('a' + (src % 8)) << (char)('1' + (src / 8))
                        << (char)('a' + (tgt % 8)) << (char)('1' + (tgt / 8)) << promotion.value() << std::endl;
            }
            else
            {
                std::cout << "bestmove " << (char)('a' + (src % 8)) << (char)('1' + (src / 8))
                        << (char)('a' + (tgt % 8)) << (char)('1' + (tgt / 8)) << std::endl;
            }
            continue;
        }

        if (input == "help") {
            printHelp();
            continue;
        }
        
        handleInput(input);
    }
}

void UI::printHelp() {
    std::cout << "Commands:" << std::endl;
    std::cout << "  help        - Show this help" << std::endl;
    std::cout << "  quit/exit   - Exit the program" << std::endl;
    std::cout << "  print       - Print the board" << std::endl;
    std::cout << "  moves       - List all legal moves" << std::endl;
    std::cout << "  perft <d>   - Run perft test to depth d" << std::endl;
    std::cout << "  search <d>  - Search for best move to depth d" << std::endl;
    std::cout << "  eval        - Show static evaluation" << std::endl;
    std::cout << "  e2e4        - Make a move (example)" << std::endl;
}

int UI::parseSquare(const std::string& s) {
    if (s.length() != 2) return -1;
    int file = s[0] - 'a';
    int rank = s[1] - '1';
    if (file < 0 || file > 7 || rank < 0 || rank > 7) return -1;
    return rank * 8 + file;
}

void UI::handleInput(const std::string& input) {
    if (input == "print") {
        board.print();
        return;
    }

    if (input.substr(0, 5) == "perft") {
        int depth = 1;
        try {
            if (input.length() > 6) {
                depth = std::stoi(input.substr(6));
            }
        } catch (...) {
            std::cout << "Invalid depth." << std::endl;
            return;
        }
        
        std::cout << "Running perft depth " << depth << "..." << std::endl;
        auto start = std::chrono::high_resolution_clock::now();
        unsigned long long nodes = board.perft(depth);
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> elapsed = end - start;
        
        std::cout << "Nodes: " << nodes << std::endl;
        std::cout << "Time: " << elapsed.count() << "s" << std::endl;
        if (elapsed.count() > 0) {
            std::cout << "NPS: " << (unsigned long long)(nodes / elapsed.count()) << std::endl;
        }
        return;
    }

    if (input == "eval") {
        int score = Evaluation::evaluate(board);
        std::cout << "Static Evaluation: " << score << std::endl;
        return;
    }

    if (input.substr(0, 6) == "search") {
        int depth = 10;
        try {
            if (input.length() > 7) {
                depth = std::stoi(input.substr(7));
            }
        } catch (...) {
            std::cout << "Invalid depth." << std::endl;
            return;
        }

        std::atomic<bool> stopFlag(false);
        std::atomic<unsigned long long> globalNodes(0);
        Search searcher(tt, stopFlag, globalNodes);
        std::cout << "Searching depth " << depth << "..." << std::endl;
        Move bestMove = searcher.search(board, depth);

        if (bestMove == 0) {
            std::cout << "Best Move: 0000" << std::endl;
            return;
        }
        
        int src = board.getSource(bestMove);
        int tgt = board.getTarget(bestMove);
        std::cout << "Best Move: " << (char)('a' + (src % 8)) << (char)('1' + (src / 8))
                  << (char)('a' + (tgt % 8)) << (char)('1' + (tgt / 8)) << std::endl;
        return;
    }

    Board::MoveList moves = board.generateMoves();
    moves = board.getLegalMoves(moves);

    if (input == "moves") {
        std::cout << "Legal moves (" << moves.count << "): ";
        for (int i = 0; i < moves.count; i++) {
            Move m = moves.moves[i];
            int src = board.getSource(m);
            int tgt = board.getTarget(m);
            std::cout << (char)('a' + (src % 8)) << (char)('1' + (src / 8))
                      << (char)('a' + (tgt % 8)) << (char)('1' + (tgt / 8)) << " ";
        }
        std::cout << std::endl;
        return;
    }

    // Try to parse as move
    if (input.length() == 6) {
        int src = parseSquare(input.substr(0, 2));
        int tgt = parseSquare(input.substr(2, 2));
        
        if (src == -1 || tgt == -1) {
            std::cout << "Invalid square format." << std::endl;
            return;
        }

        bool found = false;
        for (int i = 0; i < moves.count; i++) {
            Move m = moves.moves[i];
            if (board.getSource(m) == src && board.getTarget(m) == tgt) {
                book.updateGames(book.moveToSAN(board, m));
                board.makeMove(m);
                board.print();
                found = true;
                break;
            }
        }

        if (!found) {
            std::cout << "Illegal move." << std::endl;
        }
    } else {
        std::cout << "Unknown command." << std::endl;
    }
}
//rebuild