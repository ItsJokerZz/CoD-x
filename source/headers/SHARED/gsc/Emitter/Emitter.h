#pragma once

#include "IwScopes.h"
#include "Core.h"
#include "Locals.h"
#include "Items.h"
#include "Statements.h"
#include "Expressions.h"
#include "Calls.h"
#include "IwProcess.h"
#include "IwStatements.h"
#include "IwExpressions.h"
#include "IwCalls.h"
#include "IwFirst.h"
#include "Classes.h"

inline Code Emit(const Ast& ast, Codename title, Platform platform)
{
    Code      code;
    const Ast lowered = FormatOf(title, platform) == Format::T7 ? LowerClasses(ast, title, platform, code.errors) : Ast();
    Emitter   emitter = { FormatOf(title, platform) == Format::T7 ? lowered : ast, code, title, platform, GetForeachStyle(title) };

    emitter.format = FormatOf(title, platform);
    code.format    = emitter.format;

    if (IsIw(emitter.format))
        emitter.IwFile();
    else if (title == Codename::T6 || title == Codename::T7)
        emitter.EmitFile();
    else
        code.errors.push_back({ 0, 0, std::string("code generation for ") + g_titles[(size_t)title].tag + " is not written yet" });

    return code;
}
