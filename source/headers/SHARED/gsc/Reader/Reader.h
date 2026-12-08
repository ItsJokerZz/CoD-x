#pragma once

#include "IW.h"

inline Code Read(const Binary& binary, Codename title, Platform platform)
{
    std::vector<ScriptError> errors;

    if (!IsIw(FormatOf(title, platform)) || IsVm(FormatOf(title, platform))) {
        Code code;

        code.errors.push_back({ 0, 0, std::string("reading compiled scripts for ") + g_titles[(size_t)title].tag + " is not part of this build" });
        return code;
    }

    IwReader reader = { binary.bytes, binary.stack, title, platform, GetIwLayout(title, platform), GetNames(title, platform), errors };

    return reader.ReadFile();
}
