#pragma once

inline void Emitter::EmitStatement(uint32_t id)
{
    switch (KindOf(id)) {
    case NodeKind::Block:
        for (const uint32_t child : At(id).children)
            EmitStatement(child);
        break;

    case NodeKind::DevBlock:
        EmitDevBlock(id);
        break;

    case NodeKind::Empty:
        break;

    case NodeKind::If:
        EmitIf(id);
        break;

    case NodeKind::While:
        EmitWhile(id);
        break;

    case NodeKind::DoWhile:
        EmitDoWhile(id);
        break;

    case NodeKind::For:
        EmitFor(id);
        break;

    case NodeKind::Foreach:
        EmitForeach(id);
        break;

    case NodeKind::Switch:
        EmitSwitch(id);
        break;

    case NodeKind::Break:
        EmitLeave(id, true);
        break;

    case NodeKind::Continue:
        EmitLeave(id, false);
        break;

    case NodeKind::Return:
        if (Count(id))
            EmitExpression(Child(id, 0));

        Emit(Count(id) ? Op::Return : Op::End, id);

        if (!depth)
            returned = true;
        break;

    case NodeKind::Wait:
        EmitExpression(Child(id, 0));
        Emit(Op::Wait, id);
        break;

    case NodeKind::WaitTillFrameEnd:
        Emit(Op::WaitTillFrameEnd, id);
        break;

    case NodeKind::Const:
        if (constants.count(Text(id)) || (format != Format::T7 && LocalIndex(Text(id)) >= 0))
            Fail(id, "'" + Text(id) + "' is already defined");
        else
            constants[Text(id)] = Child(id, 0);
        break;

    case NodeKind::Assign:
        EmitAssign(id);
        break;

    case NodeKind::Increment:
    case NodeKind::Decrement:
        EmitRef(Child(id, 0), false);
        Emit(KindOf(id) == NodeKind::Increment ? Op::Inc : Op::Dec, id);
        break;

    case NodeKind::Call:
    case NodeKind::PointerCall:
    case NodeKind::ClassCall:
    case NodeKind::Thread:
        EmitCall(id, true);
        break;

    case NodeKind::New:
        EmitNew(id, true);
        break;

    default:
        Unavailable(id, NodeName(KindOf(id)));
        break;
    }
}

inline void Emitter::EmitBody(uint32_t id)
{
    depth++;
    EmitStatement(id);
    depth--;
}

inline void Emitter::EmitDevBlock(uint32_t id)
{
    const bool outer = developer;
    const int  end   = NewLabel();

    developer = true;

    EmitJump(Has(Op::DevBlockBegin) ? Op::DevBlockBegin : Op::Jump, end, id);

    for (const uint32_t child : At(id).children)
        EmitStatement(child);

    Place(end);

    developer = outer;
}

inline void Emitter::EmitJumpUnless(uint32_t condition, int label)
{
    const bool inverted = KindOf(condition) == NodeKind::Unary && At(condition).token.kind == TokenKind::Bang;

    EmitExpression(inverted ? Child(condition, 0) : condition);
    EmitJump(inverted ? Op::JumpOnTrue : Op::JumpOnFalse, label, condition);
}

inline void Emitter::EmitJumpIf(uint32_t condition, int label)
{
    const bool inverted = format != Format::T7 && KindOf(condition) == NodeKind::Unary && At(condition).token.kind == TokenKind::Bang;

    EmitExpression(inverted ? Child(condition, 0) : condition);
    EmitJump(inverted ? Op::JumpOnFalse : Op::JumpOnTrue, label, condition);
}

inline bool Emitter::IsAlwaysTrue(uint32_t condition)
{
    if (KindOf(condition) == NodeKind::Empty || IsWord(condition, "true"))
        return true;
    if (KindOf(condition) != NodeKind::Integer && !IsWord(condition, "false"))
        return false;

    if (IsWord(condition, "false") || IntegerValue(At(condition).token.text) == 0)
        Fail(condition, "the loop condition is always false");

    return true;
}

inline void Emitter::EmitIf(uint32_t id)
{
    const bool hasElse = Count(id) == 3;
    const int  other   = NewLabel();
    const int  end     = hasElse ? NewLabel() : other;

    EmitJumpUnless(Child(id, 0), other);
    EmitBody(Child(id, 1));

    if (hasElse) {
        EmitJump(Op::Jump, end, id);
        Place(other);
        EmitBody(Child(id, 2));
    }

    Place(end);
}

inline void Emitter::EmitWhile(uint32_t id)
{
    const int exit = NewLabel();
    const int next = NewLabel();

    Place(next);
    EmitJumpUnless(Child(id, 0), exit);

    scopes.push_back({ exit, next });
    EmitBody(Child(id, 1));
    scopes.pop_back();

    EmitJump(Op::Jump, next, id);
    Place(exit);
}

inline void Emitter::EmitDoWhile(uint32_t id)
{
    const int exit  = NewLabel();
    const int next  = NewLabel();
    const int begin = NewLabel();

    Place(begin);

    scopes.push_back({ exit, next });
    EmitBody(Child(id, 0));
    scopes.pop_back();

    Place(next);
    EmitJumpIf(Child(id, 1), begin);
    Place(exit);
}

inline void Emitter::EmitFor(uint32_t id)
{
    EmitStatement(Child(id, 0));

    const int exit  = NewLabel();
    const int next  = NewLabel();
    const int begin = NewLabel();

    Place(begin);

    if (!IsAlwaysTrue(Child(id, 1))) {
        EmitExpression(Child(id, 1));
        EmitJump(Op::JumpOnFalse, exit, id);
    }

    scopes.push_back({ exit, next });
    EmitBody(Child(id, 3));
    scopes.pop_back();

    Place(next);
    EmitStatement(Child(id, 2));
    EmitJump(Op::Jump, begin, id);
    Place(exit);
}

inline void Emitter::EmitTreyarchForeach(uint32_t id)
{
    const bool        keyed  = KindOf(Child(id, 1)) != NodeKind::Empty;
    const int         line   = At(id).token.line;
    const bool        legacy = IsLegacy(platform);
    const std::string array  = T7ForeachLocal('a', line, legacy);
    const std::string key    = keyed ? Text(Child(id, 0)) : T7ForeachLocal('k', line, legacy);
    const std::string after  = T7ForeachNext(line, keyed ? key : "", legacy);
    const std::string value  = Text(Child(id, keyed ? 1 : 0));
    const int         exit   = NewLabel();
    const int         next   = NewLabel();
    const int         begin  = NewLabel();

    EmitExpression(Child(id, 2));
    EmitLocalRef(array, id, true);
    EmitLocal(array, id);
    Emit(Op::FirstArrayKey, id);
    EmitLocalRef(key, id, true);

    Place(begin);
    EmitIsDefined(key, id);
    EmitJump(Op::JumpOnFalse, exit, id);

    EmitLocal(key, id);
    EmitLocal(array, id);
    Emit(Op::EvalArray, id);
    EmitLocalRef(value, id, true);

    EmitLocal(key, id);
    EmitLocal(array, id);
    Emit(Op::NextArrayKey, id);
    EmitLocalRef(after, id, true);

    scopes.push_back({ exit, next });
    EmitBody(Child(id, 3));
    scopes.pop_back();

    Place(next);
    EmitLocal(after, id);
    EmitLocalRef(key, id, true);
    EmitJump(Op::Jump, begin, id);
    Place(exit);
}

inline void Emitter::EmitForeach(uint32_t id)
{
    const bool        keyed  = KindOf(Child(id, 1)) != NodeKind::Empty;
    const std::string number = std::to_string(loops[id]);
    const std::string array  = "_a" + number;
    const std::string keys   = "_s" + number;
    const std::string index  = "_i" + number;
    const std::string key    = keyed ? Text(Child(id, 0)) : "_k" + number;
    const std::string value  = Text(Child(id, keyed ? 1 : 0));

    if (KindOf(Child(id, 0)) != NodeKind::Name)
        return;

    if (format == Format::T7) {
        EmitTreyarchForeach(id);
        return;
    }

    EmitExpression(Child(id, 2));
    EmitLocalRef(array, id, true);

    switch (foreachStyle) {
    case ForeachStyle::KeyOps:
        EmitLocal(array, id);
        Emit(Op::FirstArrayKey, id);
        EmitLocalRef(key, id, true);
        break;

    case ForeachStyle::KeyCalls:
        BeginCall(id);
        EmitLocal(array, id);
        EndCall("getfirstarraykey", 1, id);
        EmitLocalRef(key, id, true);
        break;

    case ForeachStyle::KeyList:
        BeginCall(id);
        EmitLocal(array, id);
        EndCall("getarraykeys", 1, id);
        EmitLocalRef(keys, id, true);
        EmitLocal(keys, id);
        Emit(Op::Size, id);
        Emit(Op::GetByte, id).value = 1;
        Emit(Op::Minus, id);
        EmitLocalRef(index, id, true);
        break;

    case ForeachStyle::Indexed:
        Emit(Op::GetZero, id);
        EmitLocalRef(key, id, true);
        break;
    }

    const int exit  = NewLabel();
    const int next  = NewLabel();
    const int begin = NewLabel();

    Place(begin);

    if (foreachStyle == ForeachStyle::Indexed) {
        EmitLocal(key, id);
        EmitLocal(array, id);
        Emit(Op::Size, id);
        Emit(Op::Less, id);
        EmitJump(Op::JumpOnFalse, exit, id);
    } else if (foreachStyle == ForeachStyle::KeyList) {
        EmitLocal(index, id);
        Emit(Op::GetZero, id);
        Emit(Op::GreaterEqual, id);
        EmitJump(Op::JumpOnFalse, exit, id);
        EmitLocal(index, id);
        EmitLocal(keys, id);
        Emit(Op::EvalArray, id);
        EmitLocalRef(key, id, true);
    } else {
        EmitIsDefined(key, id);
        EmitJump(Op::JumpOnFalse, exit, id);
    }

    EmitLocal(key, id);
    EmitLocal(array, id);
    Emit(Op::EvalArray, id);
    EmitLocalRef(value, id, true);

    scopes.push_back({ exit, next });
    EmitBody(Child(id, 3));
    scopes.pop_back();

    Place(next);

    switch (foreachStyle) {
    case ForeachStyle::KeyOps:
        EmitLocal(key, id);
        EmitLocal(array, id);
        Emit(Op::NextArrayKey, id);
        EmitLocalRef(key, id, true);
        break;

    case ForeachStyle::KeyCalls:
        BeginCall(id);
        EmitLocal(key, id);
        EmitLocal(array, id);
        EndCall("getnextarraykey", 2, id);
        EmitLocalRef(key, id, true);
        break;

    case ForeachStyle::KeyList:
        EmitLocalRef(index, id, false);
        Emit(Op::Dec, id);
        break;

    case ForeachStyle::Indexed:
        EmitLocalRef(key, id, false);
        Emit(Op::Inc, id);
        break;
    }

    EmitJump(Op::Jump, begin, id);
    Place(exit);
}

inline void Emitter::EmitSwitch(uint32_t id)
{
    const int table = NewLabel();
    const int exit  = NewLabel();

    EmitExpression(Child(id, 0));
    EmitJump(Op::Switch, table, id);

    scopes.push_back({ exit, -1, false });

    std::vector<SwitchCase> cases;

    for (size_t i = 1; i < Count(id); i++) {
        const uint32_t group = Child(id, i);
        SwitchCase     entry;

        entry.isDefault = KindOf(group) == NodeKind::Default;
        entry.label     = NewLabel();

        if (!entry.isDefault) {
            uint32_t   value    = Child(group, 0);
            const bool negative = KindOf(value) == NodeKind::Unary && At(value).token.kind == TokenKind::Minus;

            if (negative)
                value = Child(value, 0);

            const bool named = EnumValue(value, entry.value);

            entry.isString = KindOf(value) == NodeKind::String && At(value).token.text.front() == '"';
            entry.text     = entry.isString ? StringValue(At(value).token.text) : "";

            if (!named)
                entry.value = IntegerValue(At(value).token.text) * (negative ? -1 : 1);

            if (!named && !entry.isString && KindOf(value) != NodeKind::Integer)
                Fail(value, "a case label has to be a number, a string or an enum value");
        }

        Place(entry.label);
        cases.push_back(entry);

        depth++;

        for (size_t s = entry.isDefault ? 0 : 1; s < Count(group); s++)
            EmitStatement(Child(group, s));

        depth--;
    }

    scopes.pop_back();

    if (format == Format::T7) {
        std::stable_sort(cases.begin(), cases.end(), [](const SwitchCase& a, const SwitchCase& b) {
            const int x = a.isDefault ? 2 : a.isString ? 1 : 0;
            const int y = b.isDefault ? 2 : b.isString ? 1 : 0;

            if (x != y)
                return x < y;

            return a.isString ? a.text < b.text : a.value < b.value;
        });
    }

    Place(table);
    Emit(Op::EndSwitch, id).value = (int64_t)function.switches.size();
    function.switches.push_back(cases);
    Place(exit);
}

inline void Emitter::EmitTuple(uint32_t id)
{
    const uint32_t    target = Child(id, 0);
    const std::string hidden = "_x" + std::to_string(loops[target]);
    int64_t           index  = 0;

    if (At(id).token.kind != TokenKind::Assign) {
        Fail(id, "a list of variables can only be given values with '='");
        return;
    }

    EmitExpression(Child(id, 1));
    EmitLocalRef(hidden, id, true);

    for (const uint32_t entry : At(target).children) {
        EmitNumber(index++, entry);
        EmitLocal(hidden, entry);
        Emit(Op::EvalArray, entry);
        EmitRef(entry, true);
    }
}

inline void Emitter::EmitAssign(uint32_t id)
{
    const uint32_t target = Child(id, 0);
    const uint32_t value  = Child(id, 1);

    if (KindOf(target) == NodeKind::Array) {
        EmitTuple(id);
        return;
    }

    if (At(id).token.kind == TokenKind::Assign) {
        if (IsWord(value, "undefined")) {
            EmitClear(target);
            return;
        }

        EmitExpression(value);
        EmitRef(target, true);
        return;
    }

    EmitExpression(target);
    EmitExpression(value);
    Emit(OperatorToOp(At(id).token.kind), id);
    EmitRef(target, true);
}

inline void Emitter::EmitClear(uint32_t id)
{
    switch (KindOf(id)) {
    case NodeKind::Index:
        EmitExpression(Child(id, 1));

        if (IsWord(Child(id, 0), "game"))
            Emit(Op::GetGameRef, id);
        else
            EmitRef(Child(id, 0), false);

        Emit(Op::ClearArray, id);
        break;

    case NodeKind::Field:
        EmitObject(Child(id, 0));
        Emit(Op::ClearFieldVariable, id).text = FieldName(id);
        break;

    case NodeKind::Name:
        Emit(Op::GetUndefined, id);
        EmitLocalRef(Text(id), id, true);
        break;

    default:
        Fail(id, "this cannot be cleared");
        break;
    }
}

inline void Emitter::EmitLeave(uint32_t id, bool leave)
{
    int64_t levels = Count(id) ? IntegerValue(At(Child(id, 0)).token.text) : 1;
    int     label  = -1;

    if (levels < 1)
        levels = 1;

    for (size_t i = scopes.size(); i-- > 0 && levels > 0;) {
        if (!leave && !scopes[i].loop)
            continue;

        label = leave ? scopes[i].breakLabel : scopes[i].continueLabel;
        levels--;
    }

    if (label < 0)
        Fail(id, leave ? "'break' outside a loop or switch" : "'continue' outside a loop");
    else
        EmitJump(Op::Jump, label, id);
}
