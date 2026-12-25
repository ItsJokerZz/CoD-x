#include "includes.hpp"

bool random_bytes(void* out, size_t size)
{
    if (!out)
        return !size;

    uint8_t* bytes = (uint8_t*)out;

    memset(bytes, 0, size);

    try
    {
        std::random_device device;

        for (size_t done = 0; done < size; done += sizeof(unsigned int))
        {
            const unsigned int word = device();
            const size_t take = size - done < sizeof(word) ? size - done : sizeof(word);

            memcpy(bytes + done, &word, take);
        }
    }
    catch (...)
    {
        memset(bytes, 0, size);
        log_warning("random", "std::random_device failed");
        return false;
    }

    return true;
}
