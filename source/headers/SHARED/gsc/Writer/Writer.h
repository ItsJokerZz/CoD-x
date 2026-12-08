#pragma once

#include "IW.h"

inline Binary Write(const Code& code, Codename title, Platform platform, const std::string& name, std::vector<ScriptError>& errors)
{
    (void)name;

    if (!IsIw(FormatOf(title, platform)) || IsVm(FormatOf(title, platform))) {
        errors.push_back({ 0, 0, std::string("file output for ") + g_titles[(size_t)title].tag + " is not part of this build" });
        return {};
    }

    IwWriter writer = { code, title, platform, GetIwLayout(title, platform), GetNames(title, platform), errors };

    writer.WriteFile();
    return { writer.script, writer.stack };
}
