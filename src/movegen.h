#pragma once
#include "board.h"
#include <vector>
#include <cstdint>

struct Move {
    uint8_t from = 0;
    uint8_t to = 0;
    uint8_t promo = NO_PIECE; // KNIGHT, BISHOP, ROOK, QUEEN, or NO_PIECE
    uint8_t flags = 0;        // 1=capture, 2=ep, 4=castle

    std::string toUCI() const {
        std::string s;
        s += char('a' + (from % 8));
        s += char('1' + (from / 8));
        s += char('a' + (to % 8));
        s += char('1' + (to / 8));
        if (promo != NO_PIECE) {
            static const char p[] = "pnbrqk";
            s += p[promo];
        }
        return s;
    }
};

inline int pieceAt(const Board& b, int sq, int& colorOut) {
    Bitboard m = 1ULL << sq;
    for (int c = 0; c < 2; ++c) {
        if (!(b.occ[c] & m)) continue;
        for (int p = 0; p < 6; ++p) {
            if (b.bb[c][p] & m) {
                colorOut = c;
                return p;
            }
        }
    }
    colorOut = -1;
    return NO_PIECE;
}

inline bool isSquareAttacked(const Board& b, int sq, int byColor) {
    int r = sq / 8, f = sq % 8;

    // Pawns
    if (byColor == WHITE) {
        if (r > 0 && f > 0 && (b.bb[WHITE][PAWN] & (1ULL << (sq - 9)))) return true;
        if (r > 0 && f < 7 && (b.bb[WHITE][PAWN] & (1ULL << (sq - 7)))) return true;
    } else {
        if (r < 7 && f > 0 && (b.bb[BLACK][PAWN] & (1ULL << (sq + 7)))) return true;
        if (r < 7 && f < 7 && (b.bb[BLACK][PAWN] & (1ULL << (sq + 9)))) return true;
    }

    // Knights
    static const int kdr[8] = {-2,-2,-1,-1,1,1,2,2};
    static const int kdf[8] = {-1,1,-2,2,-2,2,-1,1};
    for (int i = 0; i < 8; ++i) {
        int nr = r + kdr[i], nf = f + kdf[i];
        if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            if (b.bb[byColor][KNIGHT] & (1ULL << (nr * 8 + nf))) return true;
        }
    }

    // King
    for (int dr = -1; dr <= 1; ++dr) {
        for (int df = -1; df <= 1; ++df) {
            if (!dr && !df) continue;
            int nr = r + dr, nf = f + df;
            if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
                if (b.bb[byColor][KING] & (1ULL << (nr * 8 + nf))) return true;
            }
        }
    }

    // Bishops / Queens (diagonals)
    static const int bdr[4] = {-1,-1,1,1};
    static const int bdf[4] = {-1,1,-1,1};
    for (int d = 0; d < 4; ++d) {
        int nr = r + bdr[d], nf = f + bdf[d];
        while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            Bitboard m = 1ULL << (nr * 8 + nf);
            if (b.all & m) {
                if ((b.bb[byColor][BISHOP] | b.bb[byColor][QUEEN]) & m) return true;
                break;
            }
            nr += bdr[d]; nf += bdf[d];
        }
    }

    // Rooks / Queens (orthogonals)
    static const int rdr[4] = {-1,1,0,0};
    static const int rdf[4] = {0,0,-1,1};
    for (int d = 0; d < 4; ++d) {
        int nr = r + rdr[d], nf = f + rdf[d];
        while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            Bitboard m = 1ULL << (nr * 8 + nf);
            if (b.all & m) {
                if ((b.bb[byColor][ROOK] | b.bb[byColor][QUEEN]) & m) return true;
                break;
            }
            nr += rdr[d]; nf += rdf[d];
        }
    }

    return false;
}

inline int kingSquare(const Board& b, int color) {
    Bitboard k = b.bb[color][KING];
    return k ? __builtin_ctzll(k) : -1;
}

inline bool inCheck(const Board& b, int color) {
    int ks = kingSquare(b, color);
    return ks >= 0 && isSquareAttacked(b, ks, 1 - color);
}

inline Board makeMove(const Board& b, const Move& m) {
    Board nb = b;
    int us = b.side, them = 1 - us;
    int dummyColor;
    int piece = pieceAt(b, m.from, dummyColor);
    Bitboard fromM = 1ULL << m.from;
    Bitboard toM = 1ULL << m.to;

    nb.bb[us][piece] ^= fromM;

    if (m.flags & 2) { // En passant
        int capSq = (us == WHITE) ? (m.to - 8) : (m.to + 8);
        nb.bb[them][PAWN] ^= (1ULL << capSq);
    } else if (m.flags & 1) { // Capture
        int capColor, capPiece = pieceAt(b, m.to, capColor);
        if (capPiece != NO_PIECE) nb.bb[them][capPiece] ^= toM;
    }

    int placed = (m.promo != NO_PIECE) ? m.promo : piece;
    nb.bb[us][placed] ^= toM;

    if (m.flags & 4) { // Castling rook move
        if (m.to == 6) { nb.bb[WHITE][ROOK] ^= (1ULL << 7) | (1ULL << 5); }
        else if (m.to == 2) { nb.bb[WHITE][ROOK] ^= (1ULL << 0) | (1ULL << 3); }
        else if (m.to == 62) { nb.bb[BLACK][ROOK] ^= (1ULL << 63) | (1ULL << 61); }
        else if (m.to == 58) { nb.bb[BLACK][ROOK] ^= (1ULL << 56) | (1ULL << 59); }
    }

    // Update castling rights
    if (piece == KING) nb.castling &= (us == WHITE) ? ~3 : ~12;
    if (m.from == 0 || m.to == 0) nb.castling &= ~2;
    if (m.from == 7 || m.to == 7) nb.castling &= ~1;
    if (m.from == 56 || m.to == 56) nb.castling &= ~8;
    if (m.from == 63 || m.to == 63) nb.castling &= ~4;

    // En passant square
    nb.epSquare = -1;
    if (piece == PAWN && std::abs(int(m.to) - int(m.from)) == 16) {
        nb.epSquare = (m.from + m.to) / 2;
    }

    nb.side = them;
    nb.updateOccupancy();
    return nb;
}

inline void addPawnMove(std::vector<Move>& moves, int from, int to, uint8_t flags, int us) {
    int toRank = to / 8;
    if ((us == WHITE && toRank == 7) || (us == BLACK && toRank == 0)) {
        for (int pr = KNIGHT; pr <= QUEEN; ++pr) {
            moves.push_back({uint8_t(from), uint8_t(to), uint8_t(pr), flags});
        }
    } else {
        moves.push_back({uint8_t(from), uint8_t(to), NO_PIECE, flags});
    }
}

inline void generateLegalMoves(const Board& b, std::vector<Move>& legal) {
    std::vector<Move> pseudo;
    pseudo.reserve(64);
    int us = b.side, them = 1 - us;
    int dir = (us == WHITE) ? 8 : -8;
    int startRank = (us == WHITE) ? 1 : 6;

    // Pawns
    Bitboard pawns = b.bb[us][PAWN];
    while (pawns) {
        int sq = __builtin_ctzll(pawns);
        pawns &= pawns - 1;
        int r = sq / 8, f = sq % 8;

        int one = sq + dir;
        if (one >= 0 && one < 64 && !(b.all & (1ULL << one))) {
            addPawnMove(pseudo, sq, one, 0, us);
            if (r == startRank) {
                int two = sq + dir * 2;
                if (!(b.all & (1ULL << two))) {
                    pseudo.push_back({uint8_t(sq), uint8_t(two), NO_PIECE, 0});
                }
            }
        }
        for (int df : {-1, 1}) {
            int nf = f + df;
            if (nf < 0 || nf > 7) continue;
            int cap = sq + dir + df;
            if (cap < 0 || cap >= 64) continue;
            if (b.occ[them] & (1ULL << cap)) {
                addPawnMove(pseudo, sq, cap, 1, us);
            } else if (cap == b.epSquare) {
                pseudo.push_back({uint8_t(sq), uint8_t(cap), NO_PIECE, 3});
            }
        }
    }

    // Knights
    static const int kdr[8] = {-2,-2,-1,-1,1,1,2,2};
    static const int kdf[8] = {-1,1,-2,2,-2,2,-1,1};
    Bitboard knights = b.bb[us][KNIGHT];
    while (knights) {
        int sq = __builtin_ctzll(knights);
        knights &= knights - 1;
        int r = sq / 8, f = sq % 8;
        for (int i = 0; i < 8; ++i) {
            int nr = r + kdr[i], nf = f + kdf[i];
            if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
            int to = nr * 8 + nf;
            Bitboard m = 1ULL << to;
            if (b.occ[us] & m) continue;
            pseudo.push_back({uint8_t(sq), uint8_t(to), NO_PIECE, uint8_t((b.occ[them] & m) ? 1 : 0)});
        }
    }

    // Sliders (B, R, Q)
    auto genSlide = [&](Bitboard pieces, const int* dr, const int* df, int nd) {
        while (pieces) {
            int sq = __builtin_ctzll(pieces);
            pieces &= pieces - 1;
            int r = sq / 8, f = sq % 8;
            for (int d = 0; d < nd; ++d) {
                int nr = r + dr[d], nf = f + df[d];
                while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
                    int to = nr * 8 + nf;
                    Bitboard m = 1ULL << to;
                    if (b.occ[us] & m) break;
                    pseudo.push_back({uint8_t(sq), uint8_t(to), NO_PIECE, uint8_t((b.occ[them] & m) ? 1 : 0)});
                    if (b.occ[them] & m) break;
                    nr += dr[d]; nf += df[d];
                }
            }
        }
    };
    static const int bdr[4] = {-1,-1,1,1}, bdf[4] = {-1,1,-1,1};
    static const int rdr[4] = {-1,1,0,0}, rdf[4] = {0,0,-1,1};
    genSlide(b.bb[us][BISHOP] | b.bb[us][QUEEN], bdr, bdf, 4);
    genSlide(b.bb[us][ROOK]   | b.bb[us][QUEEN], rdr, rdf, 4);

    // King
    int ks = kingSquare(b, us);
    if (ks >= 0) {
        int r = ks / 8, f = ks % 8;
        for (int dr = -1; dr <= 1; ++dr) {
            for (int df = -1; df <= 1; ++df) {
                if (!dr && !df) continue;
                int nr = r + dr, nf = f + df;
                if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
                int to = nr * 8 + nf;
                Bitboard m = 1ULL << to;
                if (b.occ[us] & m) continue;
                pseudo.push_back({uint8_t(ks), uint8_t(to), NO_PIECE, uint8_t((b.occ[them] & m) ? 1 : 0)});
            }
        }
        // Castling
        if (us == WHITE && ks == 4) {
            if ((b.castling & 1) && !(b.all & ((1ULL << 5) | (1ULL << 6))) &&
                !isSquareAttacked(b, 4, BLACK) && !isSquareAttacked(b, 5, BLACK) && !isSquareAttacked(b, 6, BLACK))
                pseudo.push_back({4, 6, NO_PIECE, 4});
            if ((b.castling & 2) && !(b.all & ((1ULL << 1) | (1ULL << 2) | (1ULL << 3))) &&
                !isSquareAttacked(b, 4, BLACK) && !isSquareAttacked(b, 3, BLACK) && !isSquareAttacked(b, 2, BLACK))
                pseudo.push_back({4, 2, NO_PIECE, 4});
        } else if (us == BLACK && ks == 60) {
            if ((b.castling & 4) && !(b.all & ((1ULL << 61) | (1ULL << 62))) &&
                !isSquareAttacked(b, 60, WHITE) && !isSquareAttacked(b, 61, WHITE) && !isSquareAttacked(b, 62, WHITE))
                pseudo.push_back({60, 62, NO_PIECE, 4});
            if ((b.castling & 8) && !(b.all & ((1ULL << 57) | (1ULL << 58) | (1ULL << 59))) &&
                !isSquareAttacked(b, 60, WHITE) && !isSquareAttacked(b, 59, WHITE) && !isSquareAttacked(b, 58, WHITE))
                pseudo.push_back({60, 58, NO_PIECE, 4});
        }
    }

    legal.clear();
    for (const auto& m : pseudo) {
        Board nb = makeMove(b, m);
        if (!inCheck(nb, us)) legal.push_back(m);
    }
}

inline uint64_t perft(const Board& b, int depth) {
    if (depth == 0) return 1;
    std::vector<Move> moves;
    generateLegalMoves(b, moves);
    if (depth == 1) return moves.size();
    uint64_t nodes = 0;
    for (const auto& m : moves) {
        nodes += perft(makeMove(b, m), depth - 1);
    }
    return nodes;
}
