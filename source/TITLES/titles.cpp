#include "includes.hpp"
#include "TITLES/IW6/core/title.hpp"

const title_t* title_for(game id)
{
    switch (id)
    {
    case game::IW6:
        return iw6_title();
    default:
        return nullptr;
    }
}
