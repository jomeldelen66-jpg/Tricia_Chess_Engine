#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

int main() {
    constexpr int FEATURES = 768;
    constexpr int HIDDEN = 256;
    constexpr int PIECE_CP[6] = {100, 320, 330, 500, 900, 0};

    // Standard piece-square tables from White's perspective (a1=0 .. h8=63)
    constexpr int PST[6][64] = {
        // Pawn
        {
             0,  0,  0,  0,  0,  0,  0,  0,
             5, 10, 10,-20,-20, 10, 10,  5,
             5, -5,-10,  0,  0,-10, -5,  5,
             0,  0,  0, 20, 20,  0,  0,  0,
             5,  5, 10, 25, 25, 10,  5,  5,
            10, 10, 20, 30, 30, 20, 10, 10,
            50, 50, 50, 50, 50, 50, 50, 50,
             0,  0,  0,  0,  0,  0,  0,  0
        },
        // Knight
        {
           -50,-40,-30,-30,-30,-30,-40,-50,
           -40,-20,  0,  5,  5,  0,-20,-40,
           -30,  5, 10, 15, 15, 10,  5,-30,
           -30,  0, 15, 20, 20, 15,  0,-30,
           -30,  5, 15, 20, 20, 15,  5,-30,
           -30,  0, 10, 15, 15, 10,  0,-30,
           -40,-20,  0,  0,  0,  0,-20,-40,
           -50,-40,-30,-30,-30,-30,-40,-50
        },
        // Bishop
        {
           -20,-10,-10,-10,-10,-10,-10,-20,
           -10,  5,  0,  0,  0,  0,  5,-10,
           -10, 10, 10, 10, 10, 10, 10,-10,
           -10,  0, 10, 10, 10, 10,  0,-10,
           -10,  5,  5, 10, 10,  5,  5,-10,
           -10,  0,  5, 10, 10,  5,  0,-10,
           -10,  0,  0,  0,  0,  0,  0,-10,
           -20,-10,-10,-10,-10,-10,-10,-20
        },
        // Rook
        {
             0,  0,  5, 10, 10,  5,  0,  0,
            -5,  0,  0,  0,  0,  0,  0, -5,
            -5,  0,  0,  0,  0,  0,  0, -5,
            -5,  0,  0,  0,  0,  0,  0, -5,
            -5,  0,  0,  0,  0,  0,  0, -5,
            -5,  0,  0,  0,  0,  0,  0, -5,
             5, 10, 10, 10, 10, 10, 10,  5,
             0,  0,  0,  0,  0,  0,  0,  0
        },
        // Queen
        {
           -20,-10,-10, -5, -5,-10,-10,-20,
           -10,  0,  5,  0,  0,  0,  0,-10,
           -10,  5,  5,  5,  5,  5,  0,-10,
             0,  0,  5,  5,  5,  5,  0, -5,
            -5,  0,  5,  5,  5,  5,  0, -5,
           -10,  0,  5,  5,  5,  5,  0,-10,
           -10,  0,  0,  0,  0,  0,  0,-10,
           -20,-10,-10, -5, -5,-10,-10,-20
        },
        // King (middlegame safety)
        {
            20, 30, 10,  0,  0, 10, 30, 20,
            20, 20,  0,  0,  0,  0, 20, 20,
           -10,-20,-20,-20,-20,-20,-20,-10,
           -20,-30,-30,-40,-40,-30,-30,-20,
           -30,-40,-40,-50,-50,-40,-40,-30,
           -30,-40,-40,-50,-50,-40,-40,-30,
           -30,-40,-40,-50,-50,-40,-40,-30,
           -30,-40,-40,-50,-50,-40,-40,-30
        }
    };

    std::vector<int16_t> wInput(FEATURES * HIDDEN, 0);
    std::vector<int16_t> bHidden(HIDDEN, 0);
    std::vector<int16_t> wOutput(HIDDEN, 0);
    int32_t bOutput = 0;

    // Hidden slots 0..11: White/Black material + PST mapped cleanly to [0, 127]
    // Each piece activates its own slot proportional to (base + PST) shifted positive.
    constexpr int OFFSET = 60; // keeps king/knight penalties > 0 before clamping
    for (int c = 0; c < 2; ++c) {
        int sign = (c == 0) ? 1 : -1;
        for (int p = 0; p < 6; ++p) {
            int slot = c * 6 + p;
            wOutput[slot] = static_cast<int16_t>(sign * 64); // cancels /64 in C++ -> ~1 cp per unit
            for (int sq = 0; sq < 64; ++sq) {
                int pst_sq = (c == 0) ? sq : (sq ^ 56); // flip vertically for Black
                int val = PIECE_CP[p] + PST[p][pst_sq] + OFFSET;
                int clamped = std::clamp(val / 10, 0, 127);
                int feat = (c * 6 + p) * 64 + sq;
                wInput[feat * HIDDEN + slot] = static_cast<int16_t>(clamped);
            }
        }
    }

    std::ofstream out("tricia.nnue", std::ios::binary);
    out.write(reinterpret_cast<const char*>(wInput.data()), wInput.size() * sizeof(int16_t));
    out.write(reinterpret_cast<const char*>(bHidden.data()), bHidden.size() * sizeof(int16_t));
    out.write(reinterpret_cast<const char*>(wOutput.data()), wOutput.size() * sizeof(int16_t));
    out.write(reinterpret_cast<const char*>(&bOutput), sizeof(int32_t));
    out.close();

    std::cout << "Wrote PST tricia.nnue\n";
    return 0;
}
