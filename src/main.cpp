#include "board.h"
#include "movegen.h"
#include "search.h"
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

static const std::string STARTPOS_FEN =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

static Move parseUCIMove(const Board& b, const std::string& uci) {
    std::vector<Move> legal;
    generateLegalMoves(b, legal);
    for (const auto& m : legal) {
        if (m.toUCI() == uci) return m;
    }
    return Move{};
}

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    Board board;
    board.setFEN(STARTPOS_FEN);
    std::vector<uint64_t> history;

    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "uci") {
            std::cout << "id name Tricia\n";
            std::cout << "id author jomeldelen66-jpg\n";
            std::cout << "option name UseNNUE type check default false\n";
            std::cout << "option name NNUEFile type string default <empty>\n";
            std::cout << "uciok\n";
        } else if (cmd == "isready") {
            std::cout << "readyok\n";
        } else if (cmd == "ucinewgame") {
            board.setFEN(STARTPOS_FEN);
            history.clear();
            std::fill(gTT.table.begin(), gTT.table.end(), TTEntry{});
        } else if (cmd == "setoption") {
            std::string token, name, value;
            while (iss >> token) {
                if (token == "name") {
                    name.clear();
                    while (iss >> token && token != "value") {
                        if (!name.empty()) name += ' ';
                        name += token;
                    }
                }
                if (token == "value") {
                    value.clear();
                    while (iss >> token) {
                        if (!value.empty()) value += ' ';
                        value += token;
                    }
                }
            }
            if (name == "NNUEFile" && !value.empty()) {
                gNNUE.loadWeights(value);
            } else if (name == "UseNNUE") {
                gNNUE.enabled = (value == "true" || value == "1");
            }
        } else if (cmd == "d") {
            board.print();
        } else if (cmd == "perft") {
            int depth = 1;
            iss >> depth;
            std::cout << "perft(" << depth << ") = " << perft(board, depth) << "\n";
        } else if (cmd == "position") {
            history.clear();
            std::string type;
            iss >> type;
            if (type == "startpos") {
                board.setFEN(STARTPOS_FEN);
            } else if (type == "fen") {
                std::string fen, part;
                for (int i = 0; i < 6 && iss >> part; ++i) {
                    if (part == "moves") break;
                    if (!fen.empty()) fen += ' ';
                    fen += part;
                }
                board.setFEN(fen);
            }
            std::string tok;
            while (iss >> tok) {
                if (tok == "moves") continue;
                Move m = parseUCIMove(board, tok);
                if (m.from != m.to) {
                    history.push_back(gZobrist.hash(board));
                    board = makeMove(board, m);
                }
            }
        } else if (cmd == "go") {
            SearchLimits limits;
            bool hasDepth = false;
            std::string tok;
            while (iss >> tok) {
                if (tok == "depth") { iss >> limits.maxDepth; hasDepth = true; }
                else if (tok == "movetime") iss >> limits.movetimeMs;
                else if (tok == "wtime") iss >> limits.wtimeMs;
                else if (tok == "btime") iss >> limits.btimeMs;
                else if (tok == "winc") iss >> limits.wincMs;
                else if (tok == "binc") iss >> limits.bincMs;
            }
            if (!hasDepth && limits.movetimeMs == 0 && limits.wtimeMs == 0 && limits.btimeMs == 0) {
                limits.maxDepth = 6;
            }
            SearchResult res = searchWithLimits(board, limits);
            std::cout << "info depth " << res.depthReached
                      << " score cp " << res.score
                      << " nodes " << res.nodes << "\n";
            std::cout << "bestmove " << res.bestMove.toUCI() << "\n";
        } else if (cmd == "quit") {
            break;
        }
        std::cout.flush();
    }
    return 0;
}
