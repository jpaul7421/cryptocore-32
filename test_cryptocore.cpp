// Runs ChaCha20 block on CryptoCore-32 (software vs QR) and checks vs RFC 7539 section 2.3.2.
#include <cstdio>
#include <fstream>
#include "chacha.hpp"

int main() {
    // key 00..1f, counter 1, nonce 00:00:00:09:00:00:00:4a:00:00:00:00 (little-endian words)
    std::array<uint32_t, 16> state = {
        0x61707865, 0x3320646e, 0x79622d32, 0x6b206574,
        0x03020100, 0x07060504, 0x0b0a0908, 0x0f0e0d0c,
        0x13121110, 0x17161514, 0x1b1a1918, 0x1f1e1d1c,
        0x00000001, 0x09000000, 0x4a000000, 0x00000000};
    const uint32_t rfcFirst[4] = {0xe4e7f110, 0x15593bd1, 0x1fdd0f50, 0xc47120a3};
    const uint32_t rfcLast[4] = {0xd19c12b5, 0xb94e16de, 0xe883d0cb, 0x4e3c50a2};

    auto ref = chacha::blockRef(state);
    for (int i = 0; i < 4; ++i)
        if (ref[i] != rfcFirst[i] || ref[12 + i] != rfcLast[i]) {
            std::puts("FAIL: C++ reference != RFC 7539");
            return 1;
        }
    std::puts("C++ reference matches RFC 7539 test vector: OK");

    uint64_t cyc[2] = {0, 0};
    for (int useQr = 0; useQr < 2; ++useQr) {
        std::string src = chacha::gen(useQr);
        std::ofstream(useQr ? "chacha_qr.asm" : "chacha_sw.asm") << src;
        cc::CPU cpu(cc::assemble(src));
        for (int i = 0; i < 16; ++i) cpu.mem[i] = state[i];
        cpu.run();
        bool ok = true;
        for (int i = 0; i < 16; ++i) ok &= cpu.mem[16 + i] == ref[i];
        std::printf("%-15s correct=%s  program=%zu words  instructions=%llu  cycles=%llu  QR ops=%llu\n",
                    useQr ? "QR instruction" : "software", ok ? "true" : "false", cpu.prog.size(),
                    (unsigned long long)cpu.instrs, (unsigned long long)cpu.cycles,
                    (unsigned long long)cpu.qrCount);
        if (!ok) return 1;
        cyc[useQr] = cpu.cycles;
    }
    std::printf("Speedup (cycle model, QR latency=%d): %.2fx\n", cc::QR_LATENCY, (double)cyc[0] / cyc[1]);
    std::printf("Output block:");
    for (auto w : ref) std::printf(" %08x", w);
    std::puts("");
    return 0;
}
