#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

int main() {
    constexpr int FEATURES = 768;
    constexpr int HIDDEN = 256;
    constexpr int PIECE_CP[6] = {100, 320, 330, 500, 900, 0};

    std::vector<int16_t> wInput(FEATURES * HIDDEN, 0);
    std::vector<int16_t> bHidden(HIDDEN, 0);
    std::vector<int16_t> wOutput(HIDDEN, 0);
    int32_t bOutput = 0;

    // Give hidden slots 0..11 a simple material signal so clamped acc stays in [0, 127]
    for (int c = 0; c < 2; ++c) {
        int sign = (c == 0) ? 1 : -1;
        for (int p = 0; p < 6; ++p) {
            int slot = c * 6 + p;
            wOutput[slot] = static_cast<int16_t>(sign * PIECE_CP[p]);
            for (int sq = 0; sq < 64; ++sq) {
                int feat = (c * 6 + p) * 64 + sq;
                wInput[feat * HIDDEN + slot] = 127;
            }
        }
    }

    std::ofstream out("tricia.nnue", std::ios::binary);
    out.write(reinterpret_cast<const char*>(wInput.data()), wInput.size() * sizeof(int16_t));
    out.write(reinterpret_cast<const char*>(bHidden.data()), bHidden.size() * sizeof(int16_t));
    out.write(reinterpret_cast<const char*>(wOutput.data()), wOutput.size() * sizeof(int16_t));
    out.write(reinterpret_cast<const char*>(&bOutput), sizeof(int32_t));
    out.close();

    std::cout << "Wrote tricia.nnue\n";
    return 0;
}
