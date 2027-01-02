#pragma once
#include "board.h"
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

// Clean HalfKP-lite style interface ready for real trained weights
constexpr int NNUE_FEATURES = 2 * 6 * 64; // [color][piece][square] = 768
constexpr int NNUE_HIDDEN   = 256;

struct NNUEAccumulator {
    int16_t values[NNUE_HIDDEN]{};
};

class NNUEEvaluator {
public:
    bool loaded = false;
    bool enabled = false;

    std::vector<int16_t> wInput;   // [NNUE_FEATURES * NNUE_HIDDEN]
    std::vector<int16_t> bHidden;  // [NNUE_HIDDEN]
    std::vector<int16_t> wOutput;  // [NNUE_HIDDEN]
    int32_t bOutput = 0;

    static inline int featureIndex(int color, int piece, int sq) {
        return (color * 6 + piece) * 64 + sq;
    }

    bool loadWeights(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        if (!f) {
            loaded = false;
            return false;
        }

        wInput.resize(NNUE_FEATURES * NNUE_HIDDEN);
        bHidden.resize(NNUE_HIDDEN);
        wOutput.resize(NNUE_HIDDEN);

        f.read(reinterpret_cast<char*>(wInput.data()),  wInput.size() * sizeof(int16_t));
        f.read(reinterpret_cast<char*>(bHidden.data()), bHidden.size() * sizeof(int16_t));
        f.read(reinterpret_cast<char*>(wOutput.data()), wOutput.size() * sizeof(int16_t));
        f.read(reinterpret_cast<char*>(&bOutput), sizeof(int32_t));

        char extra; loaded = !f.fail() && !f.get(extra);
        return loaded;
    }

    void refreshAccumulator(const Board& b, NNUEAccumulator& acc) const {
        for (int i = 0; i < NNUE_HIDDEN; ++i) acc.values[i] = bHidden[i];
        for (int c = 0; c < 2; ++c) {
            for (int p = 0; p < 6; ++p) {
                Bitboard bb = b.bb[c][p];
                while (bb) {
                    int sq = __builtin_ctzll(bb);
                    bb &= bb - 1;
                    int idx = featureIndex(c, p, sq) * NNUE_HIDDEN;
                    for (int h = 0; h < NNUE_HIDDEN; ++h) {
                        acc.values[h] += wInput[idx + h];
                    }
                }
            }
        }
    }

    // Clipped ReLU evaluation (returns centipawns from side-to-move POV)
    int evaluate(const Board& b) const {
        if (!loaded) return 0;
        NNUEAccumulator acc;
        refreshAccumulator(b, acc);

        int64_t sum = bOutput;
        for (int h = 0; h < NNUE_HIDDEN; ++h) {
            int16_t v = std::clamp<int16_t>(acc.values[h], 0, 127);
            sum += int64_t(v) * wOutput[h];
        }
        int cp = static_cast<int>(sum / 64);
        return cp;
    }
};

inline NNUEEvaluator gNNUE;
