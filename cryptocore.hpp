// CryptoCore-32: tiny RISC-style ISA with a ChaCha quarter-round instruction (QR).
// Assembler (text -> 32-bit words) + cycle-counting simulator. CS 240 final project, Part 1.
#pragma once
#include <cstdint>
#include <map>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace cc {

enum Op : uint32_t {
    ADD = 0x01, SUB = 0x02, XOR = 0x03, AND = 0x04, OR = 0x05, ROL = 0x06,
    ADDI = 0x07, ORI = 0x08, LUI = 0x09, LW = 0x0A, SW = 0x0B,
    BEQ = 0x0C, BNE = 0x0D, JMP = 0x0E, QR = 0x0F, HALT = 0x3F
};
enum class Fmt { R, I, U, M, B, J, Q, N };

// Cycle model ASSUMPTION: base instructions = 1 cycle, QR = QR_LATENCY (validate in Part 2).
constexpr int QR_LATENCY = 4;

inline const std::map<std::string, std::pair<Op, Fmt>>& opTable() {
    static const std::map<std::string, std::pair<Op, Fmt>> t = {
        {"ADD", {ADD, Fmt::R}}, {"SUB", {SUB, Fmt::R}}, {"XOR", {XOR, Fmt::R}},
        {"AND", {AND, Fmt::R}}, {"OR", {OR, Fmt::R}},   {"ROL", {ROL, Fmt::I}},
        {"ADDI", {ADDI, Fmt::I}}, {"ORI", {ORI, Fmt::I}}, {"LUI", {LUI, Fmt::U}},
        {"LW", {LW, Fmt::M}}, {"SW", {SW, Fmt::M}},
        {"BEQ", {BEQ, Fmt::B}}, {"BNE", {BNE, Fmt::B}}, {"JMP", {JMP, Fmt::J}},
        {"QR", {QR, Fmt::Q}}, {"HALT", {HALT, Fmt::N}}};
    return t;
}

inline uint32_t rol32(uint32_t x, unsigned n) {
    n &= 31;
    return n ? (x << n) | (x >> (32 - n)) : x;
}

inline void quarterRound(uint32_t& a, uint32_t& b, uint32_t& c, uint32_t& d) {
    a += b; d = rol32(d ^ a, 16);
    c += d; b = rol32(b ^ c, 12);
    a += b; d = rol32(d ^ a, 8);
    c += d; b = rol32(b ^ c, 7);
}

inline uint32_t parseReg(const std::string& s) {
    static const std::regex re("[rR](\\d+)");
    std::smatch m;
    if (!std::regex_match(s, m, re) || std::stoi(m[1]) > 31) throw std::runtime_error("bad register " + s);
    return std::stoul(m[1]);
}

inline std::vector<uint32_t> assemble(const std::string& src) {
    std::vector<std::string> lines;
    std::map<std::string, int> labels;
    std::istringstream in(src);
    std::string raw;
    while (std::getline(in, raw)) {
        auto h = raw.find('#');
        if (h != std::string::npos) raw.erase(h);
        auto trim = [](std::string s) {
            size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
            return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
        };
        std::string line = trim(raw);
        size_t c;
        while ((c = line.find(':')) != std::string::npos) {
            labels[trim(line.substr(0, c))] = (int)lines.size();
            line = trim(line.substr(c + 1));
        }
        if (!line.empty()) lines.push_back(line);
    }
    std::vector<uint32_t> words;
    for (size_t pc = 0; pc < lines.size(); ++pc) {
        std::string l = lines[pc];
        for (char& ch : l) if (ch == ',') ch = ' ';
        std::istringstream ls(l);
        std::string name;
        ls >> name;
        for (char& ch : name) ch = toupper(ch);
        std::vector<std::string> a;
        for (std::string t; ls >> t;) a.push_back(t);
        auto it = opTable().find(name);
        if (it == opTable().end()) throw std::runtime_error("unknown instruction " + name);
        auto [op, fmt] = it->second;
        uint32_t w = op << 26;
        auto imm16 = [](const std::string& s) { return (uint32_t)(std::stol(s, nullptr, 0) & 0xFFFF); };
        switch (fmt) {
            case Fmt::R: w |= parseReg(a[0]) << 21 | parseReg(a[1]) << 16 | parseReg(a[2]) << 11; break;
            case Fmt::I: w |= parseReg(a[0]) << 21 | parseReg(a[1]) << 16 | imm16(a[2]); break;
            case Fmt::U: w |= parseReg(a[0]) << 21 | imm16(a[1]); break;
            case Fmt::M: {  // rd, imm(rs)
                static const std::regex re("(-?\\w+)\\((r\\d+)\\)");
                std::smatch m;
                if (!std::regex_match(a[1], m, re)) throw std::runtime_error("bad mem operand " + a[1]);
                w |= parseReg(a[0]) << 21 | parseReg(m[2]) << 16 | imm16(m[1]);
                break;
            }
            case Fmt::B: {
                int off = labels.at(a[2]) - (int)(pc + 1);
                w |= parseReg(a[0]) << 21 | parseReg(a[1]) << 16 | ((uint32_t)off & 0xFFFF);
                break;
            }
            case Fmt::J: w |= (uint32_t)labels.at(a[0]) & 0x3FFFFFF; break;
            case Fmt::Q:
                w |= parseReg(a[0]) << 21 | parseReg(a[1]) << 16 | parseReg(a[2]) << 11 | parseReg(a[3]) << 6;
                break;
            case Fmt::N: break;
        }
        words.push_back(w);
    }
    return words;
}

struct CPU {
    std::vector<uint32_t> prog;
    uint32_t r[32] = {0};
    std::vector<uint32_t> mem;
    uint32_t pc = 0;
    uint64_t cycles = 0, instrs = 0, qrCount = 0;

    explicit CPU(std::vector<uint32_t> p, size_t memWords = 1024) : prog(std::move(p)), mem(memWords, 0) {}

    static int32_t sx16(uint32_t v) { return (int32_t)(int16_t)(v & 0xFFFF); }

    void run(uint64_t maxSteps = 10000000) {
        while (instrs < maxSteps) {
            uint32_t w = prog.at(pc++);
            uint32_t op = w >> 26, rd = (w >> 21) & 31, rs = (w >> 16) & 31, rt = (w >> 11) & 31, imm = w & 0xFFFF;
            int cost = 1;
            switch (op) {
                case ADD: r[rd] = r[rs] + r[rt]; break;
                case SUB: r[rd] = r[rs] - r[rt]; break;
                case XOR: r[rd] = r[rs] ^ r[rt]; break;
                case AND: r[rd] = r[rs] & r[rt]; break;
                case OR: r[rd] = r[rs] | r[rt]; break;
                case ROL: r[rd] = rol32(r[rs], imm); break;
                case ADDI: r[rd] = r[rs] + (uint32_t)sx16(imm); break;
                case ORI: r[rd] = r[rs] | imm; break;
                case LUI: r[rd] = imm << 16; break;
                case LW: r[rd] = mem.at(r[rs] + (uint32_t)sx16(imm)); break;
                case SW: mem.at(r[rs] + (uint32_t)sx16(imm)) = r[rd]; break;
                case BEQ: if (r[rd] == r[rs]) pc += sx16(imm); break;
                case BNE: if (r[rd] != r[rs]) pc += sx16(imm); break;
                case JMP: pc = w & 0x3FFFFFF; break;
                case QR: {
                    uint32_t d = (w >> 6) & 31;
                    quarterRound(r[rd], r[rs], r[rt], r[d]);
                    cost = QR_LATENCY;
                    ++qrCount;
                    break;
                }
                case HALT: ++cycles; ++instrs; return;
                default: throw std::runtime_error("illegal opcode");
            }
            r[0] = 0;
            cycles += cost;
            ++instrs;
        }
        throw std::runtime_error("step limit hit");
    }
};

}  // namespace cc
