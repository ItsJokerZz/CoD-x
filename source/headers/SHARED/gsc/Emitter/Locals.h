#pragma once

inline void Emitter::Register(const std::string& name)
{
    for (const std::string& local : function.locals)
        if (local == name)
            return;

    function.locals.push_back(name);
}

inline int Emitter::LocalIndex(const std::string& name) const
{
    for (size_t i = 0; i < function.locals.size(); i++)
        if (function.locals[i] == name)
            return (int)(function.locals.size() - 1 - i);

    return -1;
}

inline void Emitter::CollectTarget(uint32_t id)
{
    if (KindOf(id) == NodeKind::Name && !IsReservedName(At(id).token.text) && !defines.count(Text(id)))
        Register(Text(id));
    else if (KindOf(id) == NodeKind::Index)
        CollectTarget(Child(id, 0));

    if (KindOf(id) != NodeKind::Array)
        return;

    loops[id] = ++loopCount;
    Register("_x" + std::to_string(loopCount));

    for (const uint32_t child : At(id).children)
        CollectTarget(child);
}

inline void Emitter::CollectLocals(uint32_t id)
{
    switch (KindOf(id)) {
    case NodeKind::Block:
    case NodeKind::DevBlock:
    case NodeKind::Default:
        for (const uint32_t child : At(id).children)
            CollectLocals(child);
        break;

    case NodeKind::Const:
        if (format == Format::T7)
            Register(Text(id));
        break;

    case NodeKind::Case:
        for (size_t i = 1; i < Count(id); i++)
            CollectLocals(Child(id, i));
        break;

    case NodeKind::Switch:
        for (size_t i = 1; i < Count(id); i++)
            CollectLocals(Child(id, i));
        break;

    case NodeKind::Assign:
    case NodeKind::Increment:
    case NodeKind::Decrement:
        CollectTarget(Child(id, 0));
        break;

    case NodeKind::Call:
        if (SameWord(At(id).token.text, "waittill") && KindOf(Child(id, 1)) != NodeKind::Empty)
            for (size_t i = 3; i < Count(id); i++) {
                if (!IsSkip(Child(id, i)))
                    CollectTarget(Child(id, i));
                else if (!Has(Op::SafeDecTop))
                    Register("_w");
            }
        break;

    case NodeKind::If:
        for (size_t i = 1; i < Count(id); i++)
            CollectLocals(Child(id, i));
        break;

    case NodeKind::While:
        CollectLocals(Child(id, 1));
        break;

    case NodeKind::DoWhile:
        CollectLocals(Child(id, 0));
        break;

    case NodeKind::For:
        CollectLocals(Child(id, 0));
        CollectLocals(Child(id, 3));
        CollectLocals(Child(id, 2));
        break;

    case NodeKind::Foreach: {
        const int         number = ++loopCount;
        const bool        keyed  = KindOf(Child(id, 1)) != NodeKind::Empty;
        const std::string key    = "_k" + std::to_string(number);

        loops[id] = number;

        if (format == Format::T7) {
            const int  line   = At(id).token.line;
            const bool legacy = IsLegacy(platform);

            CollectTarget(Child(id, 0));

            if (keyed) {
                CollectTarget(Child(id, 1));
                Register(T7ForeachNext(line, Text(Child(id, 0)), legacy));
                Register(T7ForeachLocal('a', line, legacy));
            } else {
                Register(T7ForeachLocal('k', line, legacy));
                Register(T7ForeachLocal('a', line, legacy));
                Register(T7ForeachNext(line, "", legacy));
            }

            CollectLocals(Child(id, 3));
            break;
        }

        if (keyed) {
            CollectTarget(Child(id, 0));
            CollectTarget(Child(id, 1));
        } else {
            CollectTarget(Child(id, 0));
            Register(key);
        }

        Register("_a" + std::to_string(number));

        if (foreachStyle == ForeachStyle::KeyList) {
            Register("_s" + std::to_string(number));
            Register("_i" + std::to_string(number));
        }

        CollectLocals(Child(id, 3));
        break;
    }

    default:
        break;
    }
}

inline void Emitter::EmitLocal(const std::string& name, uint32_t id)
{
    const int index = LocalIndex(name);

    if (index < 0)
        Fail(id, "variable '" + name + "' is used before it is given a value");

    Emit(Op::EvalLocalVariableCached, id).value = index;
}

inline void Emitter::EmitLocalRef(const std::string& name, uint32_t id, bool set)
{
    const int index = LocalIndex(name);

    if (constants.count(name) || defines.count(name))
        Fail(id, "'" + name + "' is a constant");
    else if (index < 0)
        Fail(id, "variable '" + name + "' is used before it is given a value");

    Emit(Op::EvalLocalVariableRefCached, id).value = index;

    if (set)
        Emit(Op::SetVariableField, id);
}

inline void Emitter::CollectLiterals(uint32_t id)
{
    if (KindOf(id) == NodeKind::Array && Count(id)) {
        literals[id] = ++literalCount;
        Register("_l" + std::to_string(literalCount));
    }

    const bool     called = KindOf(id) == NodeKind::Call || KindOf(id) == NodeKind::PointerCall;
    const uint32_t last   = called && Count(id) > 2 ? Child(id, Count(id) - 1) : 0;
    const bool     unpack = last && KindOf(last) == NodeKind::Unpack;
    const bool     spread = last && (unpack || KindOf(last) == NodeKind::Forward);
    const bool     packed = called && !spread && format != Format::T7 && !LocalTarget(id).empty() && functions[LocalTarget(id)].variadic && (int)Count(id) - 2 > functions[LocalTarget(id)].fixed;

    if (unpack || packed) {
        literals[id] = ++literalCount;
        Register("_u" + std::to_string(literalCount));
    }

    if (unpack) {
        Register("_r" + std::to_string(literalCount));
        Register("_n" + std::to_string(literalCount));
    }

    for (const uint32_t child : At(id).children)
        CollectLiterals(child);
}
