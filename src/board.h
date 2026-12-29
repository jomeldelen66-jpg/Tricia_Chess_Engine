#pragma once
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>

using Bitboard = uint64_t;

enum Color { WHITE = 0, BLACK = 1 };
enum Piece { PAWN = 0, KNIGHT, BISHOP, ROOK, QUEEN, KING, NO_PIECE };

inline char pieceChar(int color, int piece) {
    static const char w[] = "PNBRQK";
    static const char b[] = "pnbrqk";
    return color == WHITE ? w[piece] : b[piece];
}

struct Board {
    Bitboard bb[2][6]{};   // [color][piece]
    Bitboard occ[2]{};     // White occupancy, Black occupancy
    Bitboard all = 0;      // Combined occupancy
    int side = WHITE;
    int epSquare = -1;
    uint8_t castling = 0;  // 1=WK, 2=WQ, 4=BK, 8=BQ

    void clear() {
        *this = Board{};
    }

    void updateOccupancy() {
        occ[WHITE] = occ[BLACK] = 0;
        for (int p = 0; p < 6; ++p) {
            occ[WHITE] |= bb[WHITE][p];
            occ[BLACK] |= bb[BLACK][p];
        }
        all = occ[WHITE] | occ[BLACK];
    }

    void setFEN(const std::string& fen) {
        clear();
        std::istringstream iss(fen);
        std::string placement, turn, castle, ep;
        iss >> placement >> turn >> castle >> ep;

        int rank = 7, file = 0;
        for (char c : placement) {
            if (c == '/') {
                rank--;
                file = 0;
            } else if (c >= '1' && c <= '8') {
                file += (c - '0');
            } else {
                int color = (c >= 'A' && c <= 'Z') ? WHITE : BLACK;
                char low = (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
                int piece = NO_PIECE;
                if (low == 'p') piece = PAWN;
                else if (low == 'n') piece = KNIGHT;
                else if (low == 'b') piece = BISHOP;
                else if (low == 'r') piece = ROOK;
                else if (low == 'q') piece = QUEEN;
                else if (low == 'k') piece = KING;

                if (piece != NO_PIECE) {
                    int sq = rank * 8 + file;
                    bb[color][piece] |= (1ULL << sq);
                    file++;
                }
            }
        }

        side = (turn == "b") ? BLACK : WHITE;

        for (char c : castle) {
            if (c == 'K') castling |= 1;
            else if (c == 'Q') castling |= 2;
            else if (c == 'k') castling |= 4;
            else if (c == 'q') castling |= 8;
        }

        if (ep != "-" && ep.size() == 2) {
            int f = ep[0] - 'a';
            int r = ep[1] - '1';
            epSquare = r * 8 + f;
        }

        updateOccupancy();
    }

    void print() const {
        for (int rank = 7; rank >= 0; --rank) {
            std::cout << (rank + 1) << "  ";
            for (int file = 0; file < 8; ++file) {
                int sq = rank * 8 + file;
                Bitboard mask = 1ULL << sq;
                char out = '.';
                for (int c = 0; c < 2; ++c) {
                    for (int p = 0; p < 6; ++p) {
                        if (bb[c][p] & mask) out = pieceChar(c, p);
                    }
                }
                std::cout << out << ' ';
            }
            std::cout << '\n';
        }
        std::cout << "\n   a b c d e f g h\n";
        std::cout << "Turn: " << (side == WHITE ? "White" : "Black") << "\n";
    }
};
