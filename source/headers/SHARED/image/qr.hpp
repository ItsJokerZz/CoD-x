#pragma once

inline constexpr int QR_SIDE_MAX = 41;

struct qr_code_t
{
    int     side;
    uint8_t dark[QR_SIDE_MAX][QR_SIDE_MAX];
};

bool qr_encode(const char* text, qr_code_t* out);
