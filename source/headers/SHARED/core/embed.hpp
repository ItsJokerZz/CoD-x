#pragma once

#include <stddef.h>
#include <stdint.h>

#define EMBED_SLOT(symbol, path, extra)                                     \
    ".pushsection .debug_codx_embed,\"\",@progbits\n"                       \
    "9000:\n"                                                               \
    ".incbin \"" path "\"\n"                                                \
    "9001:\n"                                                               \
    ".popsection\n"                                                         \
    ".pushsection .bss\n"                                                   \
    ".balign 16\n"                                                          \
    ".global " #symbol "\n"                                                 \
    ".hidden " #symbol "\n"                                                 \
    #symbol ":\n"                                                           \
    ".zero 9001b - 9000b + " #extra "\n"                                    \
    ".popsection\n"                                                         \
    ".pushsection .rodata\n"                                                \
    "9002:\n"                                                               \
    ".asciz \"" path "\"\n"                                                 \
    ".popsection\n"                                                         \
    ".pushsection codx_embed,\"aw\",@progbits\n"                            \
    ".balign 8\n"                                                           \
    ".quad " #symbol "\n"                                                   \
    ".quad 9001b - 9000b\n"                                                 \
    ".quad 9002b\n"                                                         \
    ".popsection\n"

#define EMBED_TEXT(symbol, path)                \
    extern "C" const char symbol[];             \
    __asm__(EMBED_SLOT(symbol, path, 1))

#define EMBED_FILE(symbol, path)                       \
    extern "C" const unsigned char symbol[];           \
    extern "C" const unsigned char symbol##_end[];     \
    __asm__(EMBED_SLOT(symbol, path, 0)                \
        ".global " #symbol "_end\n"                    \
        ".hidden " #symbol "_end\n"                    \
        ".set " #symbol "_end, " #symbol " + (9001b - 9000b)\n")

#define EMBED_RODATA(symbol, path)                     \
    extern "C" const unsigned char symbol[];           \
    extern "C" const unsigned char symbol##_end[];     \
    __asm__(".pushsection .rodata\n"                   \
            ".balign 16\n"                             \
            ".global " #symbol "\n"                    \
            ".hidden " #symbol "\n"                    \
            #symbol ":\n"                              \
            ".incbin \"" path "\"\n"                   \
            ".global " #symbol "_end\n"                \
            ".hidden " #symbol "_end\n"                \
            #symbol "_end:\n"                          \
            ".popsection\n")

bool embed_unpack();
bool embed_decode(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size);
