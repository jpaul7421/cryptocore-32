// ChaCha20 block: C++ reference + assembly generators (software vs QR instruction).
// Register map: r1..r16 = state x0..x15, r17 = loop counter, r19 = temp.
// Memory: words 0..15 input state, words 16..31 output block.
#pragma once
#include <array>
#include <string>
#include "cryptocore.hpp"

namespace chacha {

using Quad = std::array<int, 4>;
const Quad COLS[4] = {{0, 4, 8, 12}, {1, 5, 9, 13}, {2, 6, 10, 14}, {3, 7, 11, 15}};
const Quad DIAG[4] = {{0, 5, 10, 15}, {1, 6, 11, 12}, {2, 7, 8, 13}, {3, 4, 9, 14}};

inline std::array<uint32_t, 16> blockRef(const std::array<uint32_t, 16>& st) {
    auto x = st;
    for (int i = 0; i < 10; ++i) {
        for (auto* set : {COLS, DIAG})
            for (int q = 0; q < 4; ++q)
                cc::quarterRound(x[set[q][0]], x[set[q][1]], x[set[q][2]], x[set[q][3]]);
    }
    for (int i = 0; i < 16; ++i) x[i] += st[i];
    return x;
}

inline std::string R(int i) { return "r" + std::to_string(i + 1); }

inline std::string qrSw(const Quad& q) {
    std::string A = R(q[0]), B = R(q[1]), C = R(q[2]), D = R(q[3]), s;
    auto add = [&](const char* op, const std::string& x, const std::string& y, const std::string& z) {
        s += std::string("    ") + op + " " + x + "," + y + "," + z + "\n";
    };
    add("ADD", A, A, B); add("XOR", D, D, A); add("ROL", D, D, "16");
    add("ADD", C, C, D); add("XOR", B, B, C); add("ROL", B, B, "12");
    add("ADD", A, A, B); add("XOR", D, D, A); add("ROL", D, D, "8");
    add("ADD", C, C, D); add("XOR", B, B, C); add("ROL", B, B, "7");
    return s;
}

inline std::string qrHw(const Quad& q) {
    return "    QR " + R(q[0]) + "," + R(q[1]) + "," + R(q[2]) + "," + R(q[3]) + "\n";
}

inline std::string gen(bool useQr) {
    std::string s = std::string("# ChaCha20 block, ") + (useQr ? "hardware QR" : "software QR") + "\n";
    for (int i = 0; i < 16; ++i) s += "    LW " + R(i) + ", " + std::to_string(i) + "(r0)\n";
    s += "    ADDI r17, r0, 10        # 10 double rounds\nloop:\n";
    for (auto* set : {COLS, DIAG})
        for (int q = 0; q < 4; ++q) s += useQr ? qrHw(set[q]) : qrSw(set[q]);
    s += "    ADDI r17, r17, -1\n    BNE r17, r0, loop\n";
    for (int i = 0; i < 16; ++i) {
        s += "    LW r19, " + std::to_string(i) + "(r0)\n";
        s += "    ADD " + R(i) + ", " + R(i) + ", r19\n";
        s += "    SW " + R(i) + ", " + std::to_string(16 + i) + "(r0)\n";
    }
    s += "    HALT\n";
    return s;
}

}  // namespace chacha
