#include "includes.hpp"
#include "TITLES/IW6/core/title.hpp"
#include "TITLES/S1/core/title.hpp"
#include "TITLES/H1/core/title.hpp"
#include "TITLES/T7/core/title.hpp"

const title_t* title_for(game id)
{
    switch (id)
    {
    case game::IW6:
        return iw6_title();
    case game::S1:
        return s1_title();
    case game::H1:
        return h1_title();
    case game::T7:
        return t7_title();
    default:
        return nullptr;
    }
}
