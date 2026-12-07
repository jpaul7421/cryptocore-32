# CryptoCore-32
Tiny RISC ISA + assembler + simulator with a ChaCha quarter-round instruction (QR), in C++17.
Build and run: `make` (verifies ChaCha20 block vs RFC 7539 and prints cycle counts).
Files: cryptocore.hpp (assembler/CPU), chacha.hpp (reference + asm generator), test_cryptocore.cpp, Makefile.
