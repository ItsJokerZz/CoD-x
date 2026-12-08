#pragma once

inline void Emitter::VariableRegister(const std::string& name, VarScope& scope)
{
    if (scope.Find(0, name) >= 0)
        return;

    size_t slot = 0;

    while (slot < function.locals.size() && function.locals[slot] != name)
        slot++;

    if (slot == function.locals.size())
        function.locals.push_back(name);

    scope.vars.push_back({ name, (int)slot, false });
}

inline bool Emitter::VariableInitialized(const std::string& name, const VarScope& scope) const
{
    const int at = scope.Find(0, name);

    return at >= 0 && scope.vars[(size_t)at].init;
}

inline int Emitter::VariableInitialize(const std::string& name, VarScope& scope, uint32_t id)
{
    const int at = scope.Find(0, name);

    if (at < 0 || scope.vars[(size_t)at].init) {
        Fail(id, at < 0 ? "variable '" + name + "' is not known here" : "'" + name + "' is declared twice");
        return 0;
    }

    for (size_t i = 0; i < (size_t)at; i++) {
        if (scope.vars[i].init)
            continue;

        scope.vars[i].init = true;
        Emit(Op::CreateLocalVariable, id).value = scope.vars[i].slot;
    }

    scope.vars[(size_t)at].init = true;
    scope.created               = (size_t)at + 1;
    touched                     = name;
    return scope.vars[(size_t)at].slot;
}

inline int Emitter::VariableCreate(const std::string& name, VarScope& scope, uint32_t id)
{
    const int at = scope.Find(0, name);

    if (at < 0) {
        Fail(id, "variable '" + name + "' is not known here");
        return 0;
    }

    if (!scope.vars[(size_t)at].init) {
        const int slot = VariableInitialize(name, scope, id);

        Emit(Op::CreateLocalVariable, id).value = slot;
    }

    touched = name;
    return (int)scope.created - 1 - at;
}

inline int Emitter::VariableAccess(const std::string& name, const VarScope& scope, uint32_t id)
{
    const int at = scope.Find(0, name);

    if (at < 0 || !scope.vars[(size_t)at].init || (size_t)at >= scope.created) {
        Fail(id, "variable '" + name + "' is used before it is given a value");
        return 0;
    }

    touched = name;
    return (int)scope.created - 1 - at;
}

inline bool Emitter::IsVariableName(uint32_t id) const
{
    return KindOf(id) == NodeKind::Name && !IsReservedName(At(id).token.text) && !SameWord(At(id).token.text, "thisthread") && !defines.count(Text(id)) && !constants.count(Text(id));
}

inline bool Emitter::IsSkip(uint32_t id) const
{
    return KindOf(id) == NodeKind::AnimTree && Count(id) && Text(Child(id, 0)) == "_";
}

inline bool Emitter::ConstantCondition(uint32_t condition, bool report)
{
    if (KindOf(condition) == NodeKind::Empty || IsWord(condition, "true"))
        return true;
    if (KindOf(condition) != NodeKind::Integer && !IsWord(condition, "false"))
        return false;

    if (report && (IsWord(condition, "false") || IntegerValue(At(condition).token.text) == 0))
        Fail(condition, "the loop condition is always false");

    return true;
}

inline void Emitter::ProcessTarget(uint32_t id, VarScope& scope)
{
    if (KindOf(id) == NodeKind::Index)
        ProcessTarget(Child(id, 0), scope);
    else if (IsVariableName(id))
        VariableRegister(Text(id), scope);

    if (KindOf(id) != NodeKind::Array)
        return;

    loops[id] = ++loopCount;
    VariableRegister(HiddenName(id, "_x"), scope);

    for (const uint32_t child : At(id).children)
        ProcessTarget(child, scope);
}

inline void Emitter::ProcessStatement(uint32_t id, VarScope& scope)
{
    switch (KindOf(id)) {
    case NodeKind::Block:
        for (const uint32_t child : At(id).children)
            ProcessStatement(child, scope);
        break;

    case NodeKind::Assign:
    case NodeKind::Increment:
    case NodeKind::Decrement:
        ProcessTarget(Child(id, 0), scope);
        break;

    case NodeKind::Call:
        if (SameWord(At(id).token.text, "waittill") && KindOf(Child(id, 1)) != NodeKind::Empty) {
            for (size_t i = 3; i < Count(id); i++) {
                if (IsVariableName(Child(id, i)))
                    VariableRegister(Text(Child(id, i)), scope);
                else if (IsSkip(Child(id, i)))
                    VariableRegister("_w", scope);
            }
        }
        break;

    case NodeKind::If:
        if (Count(id) == 3)
            ProcessIfElse(id, scope);
        else
            ProcessIf(id, scope);
        break;

    case NodeKind::While:
        ProcessLoop(id, Child(id, 0), Child(id, 1), scope);
        break;

    case NodeKind::DoWhile:
        ProcessLoop(id, Child(id, 1), Child(id, 0), scope);
        break;

    case NodeKind::For:
        ProcessFor(id, scope);
        break;

    case NodeKind::Foreach:
        ProcessForeach(id, scope);
        break;

    case NodeKind::Switch:
        ProcessSwitch(id, scope);
        break;

    case NodeKind::Break:
    case NodeKind::Continue:
        if (scope.abort == Abort::None && Count(id) && IntegerValue(At(Child(id, 0)).token.text) > 1) {
            scope.abort = Abort::Return;
        } else if (scope.abort == Abort::None) {
            const bool leave = KindOf(id) == NodeKind::Break;

            (leave ? breaks : continues).push_back(&scope);
            scope.abort = leave ? Abort::Break : Abort::Continue;
        }
        break;

    case NodeKind::Return:
        if (scope.abort == Abort::None)
            scope.abort = Abort::Return;
        break;

    default:
        break;
    }
}

inline void Emitter::ProcessIf(uint32_t id, VarScope& scope)
{
    VarScope& then = blocks[Child(id, 1)];

    scope.Copy(then);
    ProcessStatement(Child(id, 1), then);
    scope.Merge({ &then });
}

inline void Emitter::ProcessIfElse(uint32_t id, VarScope& scope)
{
    std::vector<VarScope*> children;
    Abort                  abort = Abort::Return;
    VarScope&              then  = blocks[Child(id, 1)];
    VarScope&              other = blocks[Child(id, 2)];

    scope.Copy(then);
    ProcessStatement(Child(id, 1), then);

    abort = then.abort;

    if (abort == Abort::None)
        children.push_back(&then);

    scope.Copy(other);
    ProcessStatement(Child(id, 2), other);

    if (other.abort <= abort) {
        abort = other.abort;

        if (abort == Abort::None)
            children.push_back(&other);
    }

    if (scope.abort == Abort::None)
        scope.abort = abort;

    scope.Append(children);
    scope.Merge(children);
}

inline void Emitter::ProcessLoop(uint32_t, uint32_t condition, uint32_t statement, VarScope& scope)
{
    const bool                   constant     = ConstantCondition(condition, false);
    const std::vector<VarScope*> oldBreaks    = breaks;
    const std::vector<VarScope*> oldContinues = continues;
    VarScope&                    body         = blocks[statement];

    breaks.clear();
    continues.clear();

    scope.Copy(body);
    ProcessStatement(statement, body);

    continues.push_back(&body);

    for (VarScope* block : continues)
        scope.Append({ block });

    if (constant)
        scope.Append(breaks);

    scope.Merge({ &body });

    breaks    = oldBreaks;
    continues = oldContinues;
}

inline void Emitter::ProcessFor(uint32_t id, VarScope& scope)
{
    const bool constant = ConstantCondition(Child(id, 1), false);
    VarScope&  body     = blocks[Child(id, 3)];
    VarScope&  step     = steps[id];

    ProcessStatement(Child(id, 0), scope);

    const std::vector<VarScope*> oldBreaks    = breaks;
    const std::vector<VarScope*> oldContinues = continues;

    breaks.clear();
    continues.clear();

    scope.Copy(body);
    scope.Copy(step);

    ProcessStatement(Child(id, 3), body);

    continues.push_back(&body);

    for (VarScope* block : continues)
        scope.Append({ block });

    ProcessStatement(Child(id, 2), step);

    scope.Append({ &step });
    scope.Merge({ &step });

    if (constant)
        scope.Append(breaks);

    scope.Merge({ &body });

    breaks    = oldBreaks;
    continues = oldContinues;
}

inline void Emitter::ProcessForeach(uint32_t id, VarScope& scope)
{
    const bool keyed = KindOf(Child(id, 1)) != NodeKind::Empty;
    VarScope&  body  = blocks[Child(id, 3)];
    VarScope&  step  = steps[id];

    loops[id] = ++loopCount;

    const bool        calls = foreachStyle == ForeachStyle::KeyCalls;
    const std::string key   = keyed && !Hashed() ? Text(Child(id, 0)) : HiddenName(id, "_k", 1);

    VariableRegister(HiddenName(id, "_a"), scope);

    if (foreachStyle == ForeachStyle::KeyList) {
        VariableRegister(HiddenName(id, "_s"), scope);
        VariableRegister(HiddenName(id, "_i"), scope);
    }

    if (Hashed() || foreachStyle == ForeachStyle::Indexed)
        VariableRegister(key, scope);

    if (Hashed() && keyed)
        VariableRegister(Text(Child(id, 0)), scope);

    const std::vector<VarScope*> oldBreaks    = breaks;
    const std::vector<VarScope*> oldContinues = continues;

    breaks.clear();
    continues.clear();

    scope.Copy(body);
    scope.Copy(step);

    if (foreachStyle == ForeachStyle::KeyList)
        VariableRegister(key, body);

    VariableRegister(Text(Child(id, keyed ? 1 : 0)), body);
    ProcessStatement(Child(id, 3), body);

    continues.push_back(&body);

    for (VarScope* block : continues)
        scope.Append({ block });

    if (!Hashed() && calls)
        VariableRegister(key, step);

    scope.Append({ &step });
    scope.Merge({ &step });
    scope.Merge({ &body });

    breaks    = oldBreaks;
    continues = oldContinues;
}

inline void Emitter::ProcessSwitch(uint32_t id, VarScope& scope)
{
    std::vector<VarScope*>       children;
    Abort                        abort     = Abort::Return;
    VarScope*                    fallback  = nullptr;
    VarScope*                    trailing  = nullptr;
    const std::vector<VarScope*> oldBreaks = breaks;

    breaks.clear();

    for (size_t i = 1; i < Count(id); i++) {
        const uint32_t group = Child(id, i);
        const bool     other = KindOf(group) == NodeKind::Default;
        VarScope&      body  = blocks[group];

        trailing = &body;
        scope.Copy(body);

        for (size_t s = other ? 0 : 1; s < Count(group); s++)
            ProcessStatement(Child(group, s), body);

        if (other)
            fallback = &body;

        if (body.abort == Abort::Break) {
            body.abort = Abort::None;
            abort      = Abort::None;
            children.push_back(&body);
        } else if (body.abort != Abort::None && body.abort <= abort) {
            abort = body.abort;
        }
    }

    if (fallback && IsVm(format) && trailing->abort == Abort::None) {
        abort = Abort::None;
        children.push_back(trailing);

        if (trailing != fallback)
            breaks.push_back(trailing);
    }

    if (fallback) {
        if (fallback->abort == Abort::None) {
            breaks.push_back(fallback);

            if (scope.abort == Abort::None)
                scope.abort = abort;
        }

        scope.Append(breaks);
        scope.Merge(children);
    }

    breaks = oldBreaks;
}
