#pragma once
#include "board.h"
#include "movegen.h"
#include "nnue.h"
#include <cstdlib>

inline int evaluate(const Board& b) {
    if (gNNUE.enabled && gNNUE.loaded) return gNNUE.evaluate(b);
    static const int pieceVal[6] = {100, 320, 330, 500, 900, 0};

    // Piece-Square Tables (0 = a1 .. 63 = h8 from White's perspective)
    static const int pawnPST[64] = {
         0,  0,  0,  0,  0,  0,  0,  0,
         5, 10, 10,-20,-20, 10, 10,  5,
         5, -5,-10,  0,  0,-10, -5,  5,
         0,  0,  0, 20, 20,  0,  0,  0,
         5,  5, 10, 25, 25, 10,  5,  5,
        10, 10, 20, 30, 30, 20, 10, 10,
        50, 50, 50, 50, 50, 50, 50, 50,
         0,  0,  0,  0,  0,  0,  0,  0
    };

    static const int knightPST[64] = {
        -50,-40,-30,-30,-30,-30,-40,-50,
        -40,-20,  0,  0,  0,  0,-20,-40,
        -30,  0, 10, 15, 15, 10,  0,-30,
        -30,  5, 15, 20, 20, 15,  5,-30,
        -30,  0, 15, 20, 20, 15,  0,-30,
        -30,  5, 10, 15, 15, 10,  5,-30,
        -40,-20,  0,  5,  5,  0,-20,-40,
        -50,-40,-30,-30,-30,-30,-40,-50
    };

    static const int bishopPST[64] = {
        -20,-10,-10,-10,-10,-10,-10,-20,
        -10,  0,  0,  0,  0,  0,  0,-10,
        -10,  0,  5, 10, 10,  5,  0,-10,
        -10,  5,  5, 10, 10,  5,  5,-10,
        -10,  0, 10, 10, 10, 10,  0,-10,
        -10, 10, 10, 10, 10, 10, 10,-10,
        -10,  5,  0,  0,  0,  0,  5,-10,
        -20,-10,-10,-10,-10,-10,-10,-20
    };

    static const int rookPST[64] = {
         0,  0,  0,  5,  5,  0,  0,  0,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
        -5,  0,  0,  0,  0,  0,  0, -5,
         5, 10, 10, 10, 10, 10, 10,  5,
         0,  0,  0,  0,  0,  0,  0,  0
    };

    int score[2] = {0, 0};

    // 1. Material + PST + Rook open/semi-open file bonus
    for (int c = 0; c < 2; ++c) {
        int enemy = 1 - c;
        if (__builtin_popcountll(b.bb[c][BISHOP]) >= 2) score[c] += 35; // Bishop pair

        for (int p = 0; p < 6; ++p) {
            Bitboard bb = b.bb[c][p];
            while (bb) {
                int sq = __builtin_ctzll(bb);
                bb &= bb - 1;
                int idx = (c == WHITE) ? sq : (63 - sq);
                score[c] += pieceVal[p];
                if (p == PAWN) score[c] += pawnPST[idx];
                else if (p == KNIGHT) score[c] += knightPST[idx];
                else if (p == BISHOP) score[c] += bishopPST[idx];
                else if (p == ROOK) {
                    score[c] += rookPST[idx];
                    Bitboard fileMask = 0x0101010101010101ULL << (sq % 8);
                    bool ownPawn = (b.bb[c][PAWN] & fileMask) != 0;
                    bool enemyPawn = (b.bb[enemy][PAWN] & fileMask) != 0;
                    if (!ownPawn && !enemyPawn) score[c] += 20;      // Open file
                    else if (!ownPawn) score[c] += 10;               // Semi-open file
                }
            }
        }
    }

    // 2. Prophylaxis: protect your own king shelter & avoid leaving pieces attacked/undefended
    auto prophylaxisBonus = [&](int c) {
        int enemy = 1 - c;
        int bonus = 0;

        // Keep own castled king's pawn shield intact
        Bitboard kbb = b.bb[c][KING];
        if (kbb) {
            int ksq = __builtin_ctzll(kbb);
            int kf = ksq % 8;
            int shieldRank = (c == WHITE) ? 1 : 6;
            if (kf >= 5) {
                for (int f = 5; f <= 7; ++f) {
                    Bitboard sqMask = 1ULL << (shieldRank * 8 + f);
                    if (b.bb[c][PAWN] & sqMask) bonus += 10;
                    else bonus -= 8;
                }
            } else if (kf <= 2) {
                for (int f = 0; f <= 2; ++f) {
                    Bitboard sqMask = 1ULL << (shieldRank * 8 + f);
                    if (b.bb[c][PAWN] & sqMask) bonus += 8;
                    else bonus -= 6;
                }
            }
        }

        // Penalize hanging minor/heavy pieces attacked by opponent
        for (int p = KNIGHT; p <= QUEEN; ++p) {
            Bitboard bb = b.bb[c][p];
            while (bb) {
                int sq = __builtin_ctzll(bb);
                bb &= bb - 1;
                if (isSquareAttacked(b, sq, enemy) && !isSquareAttacked(b, sq, c)) {
                    bonus -= 18; // Mild static penalty for leaving a piece loose
                }
            }
        }

        return bonus;
    };

    // 3. Kingside-crack detector: reward attacking an enemy king whose f/g/h shield is broken
    auto kingsideCrackBonus = [&](int attacker) {
        int defender = 1 - attacker;
        Bitboard kbb = b.bb[defender][KING];
        if (!kbb) return 0;
        int ksq = __builtin_ctzll(kbb);
        int kf = ksq % 8;
        int kr = ksq / 8;
        if (kf < 5) return 0;

        int shieldRank = (defender == WHITE) ? 1 : 6;
        int crack = 0;
        for (int f = 5; f <= 7; ++f) {
            Bitboard fileMask = 0x0101010101010101ULL << f;
            Bitboard defPawns = b.bb[defender][PAWN] & fileMask;
            if (!defPawns) {
                crack += 25;
            } else {
                Bitboard shieldSq = 1ULL << (shieldRank * 8 + f);
                if (!(defPawns & shieldSq)) crack += 12;
            }
        }

        Bitboard heavy = b.bb[attacker][ROOK] | b.bb[attacker][QUEEN] | b.bb[attacker][BISHOP];
        int attackersNear = 0;
        while (heavy) {
            int sq = __builtin_ctzll(heavy);
            heavy &= heavy - 1;
            if (std::abs((sq % 8) - kf) <= 2 && std::abs((sq / 8) - kr) <= 4) {
                attackersNear++;
            }
        }
        return (crack * attackersNear) / 2;
    };

    score[WHITE] += prophylaxisBonus(WHITE) + kingsideCrackBonus(WHITE);
    score[BLACK] += prophylaxisBonus(BLACK) + kingsideCrackBonus(BLACK);

    int diff = score[WHITE] - score[BLACK];
    return (b.side == WHITE) ? diff : -diff;
}
