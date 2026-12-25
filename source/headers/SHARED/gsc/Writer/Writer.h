#pragma once

#include "T7.h"
#include "IW.h"

inline Binary Write(const Code& code, Codename title, Platform platform, const std::string& name, std::vector<ScriptError>& errors)
{
    if (FormatOf(title, platform) == Format::T7) {
        T7Writer writer = { code, title, platform, errors };

        writer.legacy = IsLegacy(platform);
        writer.WriteFile(name);
        return { writer.bytes, {} };
    }

    if (!IsIw(FormatOf(title, platform)) || IsVm(FormatOf(title, platform))) {
        errors.push_back({ 0, 0, std::string("file output for ") + g_titles[(size_t)title].tag + " is not part of this build" });
        return {};
    }

    IwWriter writer = { code, title, platform, GetIwLayout(title, platform), GetNames(title, platform), errors };

    writer.WriteFile();
    return { writer.script, writer.stack };
}
