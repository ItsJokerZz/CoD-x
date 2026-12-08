#pragma once

struct root_cert_t
{
    const uint8_t* der;
    size_t         size;
};

const root_cert_t* https_roots(size_t* count);
