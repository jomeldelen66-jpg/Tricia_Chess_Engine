#pragma once
#include "board.h"
#include "movegen.h"
#include <cstdint>
#include <vector>

enum TTFlag : uint8_t { TT_NONE = 0, TT_EXACT = 1, TT_LOWER = 2, TT_UPPER = 3 };

struct TTEntry {
    uint64_t key = 0;
    int score = 0;
    Move bestMove{};
    int8_t depth = -1;
    uint8_t flag = TT_NONE;
};

struct Zobrist {
    uint64_t piece[2][6][64]{};
    uint64_t castle[16]{};
    uint64_t ep[8]{};
    uint64_t side = 0;

    static uint64_t splitmix64(uint64_t& x) {
        uint64_t z = (x += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }

    Zobrist() {
        uint64_t seed = 0x545249434941ULL; // "TRICIA"
        for (int c = 0; c < 2; ++c)
            for (int p = 0; p < 6; ++p)
                for (int sq = 0; sq < 64; ++sq)
                    piece[c][p][sq] = splitmix64(seed);
        for (int i = 0; i < 16; ++i) castle[i] = splitmix64(seed);
        for (int i = 0; i < 8; ++i) ep[i] = splitmix64(seed);
        side = splitmix64(seed);
    }

    uint64_t hash(const Board& b) const {
        uint64_t h = 0;
        for (int c = 0; c < 2; ++c) {
            for (int p = 0; p < 6; ++p) {
                Bitboard bb = b.bb[c][p];
                while (bb) {
                    int sq = __builtin_ctzll(bb);
                    bb &= bb - 1;
                    h ^= piece[c][p][sq];
                }
            }
        }
        h ^= castle[b.castling & 15];
        if (b.epSquare >= 0) h ^= ep[b.epSquare % 8];
        if (b.side == BLACK) h ^= side;
        return h;
    }
};

struct TranspositionTable {
    std::vector<TTEntry> table;
    uint64_t mask = 0;

    TranspositionTable(size_t mb = 32) {
        size_t bytes = mb * 1024 * 1024;
        size_t count = 1;
        while ((count * 2) * sizeof(TTEntry) <= bytes) count *= 2;
        table.assign(count, TTEntry{});
        mask = count - 1;
    }

    TTEntry* probe(uint64_t key) {
        TTEntry& e = table[key & mask];
        return (e.key == key && e.flag != TT_NONE) ? &e : nullptr;
    }

    void store(uint64_t key, int score, const Move& best, int depth, TTFlag flag) {
        TTEntry& e = table[key & mask];
        if (e.key != key || depth >= e.depth) {
            e = {key, score, best, int8_t(depth), flag};
        }
    }
};

inline Zobrist gZobrist;
inline TranspositionTable gTT(32);
