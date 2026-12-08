#pragma once

inline void Emitter::IwFile()
{
    CollectGlobals(0);
    IwIncludes(0);

    for (const auto& entry : functions)
        if (!IsVm(format) && (IsBuiltin(entry.first, false) || IsBuiltin(entry.first, true)))
            code.errors.push_back({ 0, 0, "function '" + entry.first + "' has the name of a built-in" });

    if (Hashed()) {
        int next = 0;

        IwNumberTemps(0, next);
    }

    IwItems(0);
}

inline void Emitter::IwNumberTemps(uint32_t id, int& next)
{
    if (KindOf(id) == NodeKind::DevBlock)
        return;

    if (KindOf(id) == NodeKind::Assign && KindOf(Child(id, 0)) == NodeKind::Array)
        temps[Child(id, 0)] = ++next;

    for (const uint32_t child : At(id).children)
        IwNumberTemps(child, next);

    if (KindOf(id) == NodeKind::Foreach) {
        temps[id] = next + 1;
        next     += 2;
    }
}

inline void Emitter::IwItems(uint32_t id)
{
    for (const uint32_t item : At(id).children) {
        switch (KindOf(item)) {
        case NodeKind::UsingAnimtree:
            if (Count(item) != 1 || KindOf(Child(item, 0)) != NodeKind::String) {
                Fail(item, "#using_animtree needs one name in quotes");
            } else {
                animtree   = StringValue(At(Child(item, 0)).token.text);
                animLoaded = false;
            }
            break;

        case NodeKind::Function:
            IwFunction(item);
            break;

        case NodeKind::Include:
        case NodeKind::Using:
        case NodeKind::DevBlock:
        case NodeKind::Define:
        case NodeKind::Enum:
        case NodeKind::Redirect:
            break;

        default:
            Unavailable(item, NodeName(KindOf(item)));
            break;
        }
    }
}

inline void Emitter::IwPrepare(uint32_t id, int extras, std::vector<std::string>& hidden)
{
    const uint32_t params = Child(id, 0);
    const uint32_t body   = Child(id, 1);

    loops.clear();
    blocks.clear();
    steps.clear();
    breaks.clear();
    continues.clear();
    literals.clear();
    hidden.clear();
    function.locals.clear();

    loopCount    = 0;
    literalCount = 0;

    VarScope& scope = blocks[body];

    for (const uint32_t param : At(params).children)
        if (KindOf(param) == NodeKind::Param)
            VariableRegister(Text(param), scope);

    if (variadic) {
        VariableRegister("_t", scope);
        VariableRegister("vararg", scope);

        for (int i = 0; i < extras; i++)
            VariableRegister("_e" + std::to_string(i + 1), scope);
    }

    IwHidden(params, hidden);
    IwHidden(body, hidden);

    if (variadic)
        hidden.push_back("_p");

    for (const std::string& name : hidden)
        VariableRegister(name, scope);

    ProcessStatement(body, scope);
}

inline void Emitter::IwFunction(uint32_t id)
{
    const uint32_t           params = Child(id, 0);
    const uint32_t           body   = Child(id, 1);
    std::vector<std::string> hidden;
    std::vector<std::string> given;

    function        = {};
    function.name   = Text(id);
    function.line   = At(id).token.line;
    function.params = (int)Count(params);

    scopes.clear();
    constants.clear();
    snapshots.clear();

    variadic = false;

    for (size_t i = 0; i < Count(params); i++) {
        const uint32_t param = Child(params, i);

        if (KindOf(param) == NodeKind::Param && Text(param) == "vararg")
            Fail(param, "'vararg' is reserved and cannot be a parameter name");
        else if (KindOf(param) == NodeKind::Param)
            given.push_back(Text(param));
        else if (KindOf(param) == NodeKind::ParamVariadic && i + 1 == Count(params))
            variadic = true;
        else if (KindOf(param) == NodeKind::ParamVariadic)
            Fail(param, "'...' has to be the last parameter");
        else
            Unavailable(param, NodeName(KindOf(param)));
    }

    IwPrepare(id, 0, hidden);

    if (variadic) {
        const int room  = g_maxLocals - (int)function.locals.size();
        const int slots = std::max(0, std::min(spreadLimit - 2, room));

        IwPrepare(id, slots, hidden);

        given.push_back("_t");
        given.push_back("vararg");

        for (int i = 0; i < slots; i++)
            given.push_back("_e" + std::to_string(i + 1));

        function.params = (int)given.size();
    }

    VarScope& scope = blocks[body];

    if (Has(Op::FormalParams) && !given.empty()) {
        std::string slots;

        for (const std::string& name : given)
            slots += (slots.empty() ? "" : " ") + std::to_string(VariableInitialize(name, scope, id));

        Instruction& ins = Emit(Op::FormalParams, id);

        ins.text  = slots;
        ins.count = (int)given.size();
    } else {
        for (const std::string& name : given)
            Emit(Op::SafeCreateVariableFieldCached, id).value = VariableInitialize(name, scope, id);

        Emit(Op::CheckClearParams, id);
    }

    for (const std::string& name : hidden)
        Emit(Op::CreateLocalVariable, id).value = VariableInitialize(name, scope, id);

    for (const uint32_t param : At(params).children) {
        if (KindOf(param) != NodeKind::Param || !Count(param))
            continue;

        const int end = NewLabel();

        IwLocal(Text(param), scope, param);
        IwIsDefined(param);
        EmitJump(Op::JumpOnTrue, end, param);
        IwExpression(Child(param, 0), scope);
        IwLocalRef(Text(param), scope, true, param);
        Place(end);
    }

    if (variadic)
        IwVarargEntry(id, scope);

    IwStatement(body, scope, true);
    Emit(Op::End, id);

    if (format == Format::First)
        IwFirst();

    for (Instruction& ins : function.code) {
        if (!IsVm(format))
            break;

        if (IsVariableMaker(ins.op))
            ins.text = function.locals[(size_t)ins.value];

        if (!Has(ins.op))
            ins.op = LocalCall(ins.op);

        if (!Has(ins.op))
            ins.op = PlainCall(ins.op);

        if (!Has(ins.op) && ins.op != Op::GetAnimTree)
            code.errors.push_back({ ins.line, 0, std::string(OpSyntax(ins.op)) + " is not available in " + g_titles[(size_t)title].tag });
    }

    for (Instruction& ins : function.code) {
        if (!Hashed())
            break;

        if (IsVariableMaker(ins.op))
            ins.text = function.locals[(size_t)ins.value];

        if (ins.op == Op::FormalParams) {
            ins.text.clear();

            for (int i = 0; i < ins.count; i++)
                ins.text += (i ? " " : "") + given[(size_t)i];
        }
    }

    code.functions.push_back(std::move(function));
}

inline void Emitter::IwVarargEntry(uint32_t id, VarScope& scope)
{
    const int   positional = NewLabel();
    const int   filled     = NewLabel();
    const int   done       = NewLabel();
    std::string slot       = "_t";

    IwLocal("_t", scope, id);
    IwIsDefined(id);
    EmitJump(Op::JumpOnTrue, positional, id);
    IwLocal("vararg", scope, id);
    IwIsDefined(id);
    EmitJump(Op::JumpOnTrue, done, id);
    Emit(Op::EmptyArray, id);
    IwLocalRef("vararg", scope, true, id);
    EmitJump(Op::Jump, done, id);

    Place(positional);
    Emit(Op::EmptyArray, id);
    IwLocalRef("_p", scope, true, id);

    for (int64_t i = 0; scope.Find(0, slot) >= 0; i++) {
        if (i) {
            IwLocal(slot, scope, id);
            IwIsDefined(id);
            EmitJump(Op::JumpOnFalse, filled, id);
        }

        IwLocal(slot, scope, id);
        EmitNumber(i, id);
        IwElementRef("_p", scope, id);
        Emit(Op::SetVariableField, id);

        slot = i ? "_e" + std::to_string(i) : "vararg";
    }

    Place(filled);
    IwLocal("_p", scope, id);
    IwLocalRef("vararg", scope, true, id);
    Place(done);
}

inline void Emitter::IwRemove(const VarScope& scope, uint32_t id)
{
    if (scope.abort == Abort::None && scope.created > scope.shared)
        Emit(Op::RemoveLocalVariables, id).value = (int64_t)(scope.created - scope.shared);
}

inline void Emitter::IwCreate(VarScope& scope, uint32_t id)
{
    if (scope.created == scope.shared)
        return;

    for (size_t i = scope.created; i < scope.shared && i < scope.vars.size(); i++) {
        Emit(Op::CreateLocalVariable, id).value = scope.vars[i].slot;
        scope.vars[i].init = true;
    }

    scope.created = scope.shared;
}

inline void Emitter::IwJumpUnless(uint32_t condition, int label, VarScope& scope)
{
    const bool inverted = KindOf(condition) == NodeKind::Unary && At(condition).token.kind == TokenKind::Bang;

    IwExpression(inverted ? Child(condition, 0) : condition, scope);
    EmitJump(inverted ? Op::JumpOnTrue : Op::JumpOnFalse, label, condition);
}

inline void Emitter::IwStatement(uint32_t id, VarScope& scope, bool last)
{
    switch (KindOf(id)) {
    case NodeKind::Block:
        for (size_t i = 0; i < Count(id); i++)
            IwStatement(Child(id, i), scope, last && i + 1 == Count(id));
        break;

    case NodeKind::DevBlock:
    case NodeKind::Empty:
    case NodeKind::Breakpoint:
        break;

    case NodeKind::If:
        if (Count(id) == 3)
            IwIfElse(id, scope, last);
        else
            IwIf(id, scope, last);
        break;

    case NodeKind::While:
        IwWhile(id, scope);
        break;

    case NodeKind::DoWhile:
        IwDoWhile(id, scope);
        break;

    case NodeKind::For:
        IwFor(id, scope);
        break;

    case NodeKind::Foreach:
        IwForeach(id, scope);
        break;

    case NodeKind::Switch:
        IwSwitch(id, scope);
        break;

    case NodeKind::Break:
        IwLeave(id, scope, true);
        break;

    case NodeKind::Continue:
        IwLeave(id, scope, false);
        break;

    case NodeKind::Return:
        if (scope.abort == Abort::None)
            scope.abort = Abort::Return;

        if (Count(id))
            IwExpression(Child(id, 0), scope);

        Emit(Count(id) ? Op::Return : Op::End, id);
        break;

    case NodeKind::Wait:
        IwExpression(Child(id, 0), scope);
        Emit(Op::Wait, id);
        break;

    case NodeKind::WaitFrame:
        if (Has(Op::WaitFrame))
            Emit(Op::WaitFrame, id);
        else
            Unavailable(id, "'waitframe'");
        break;

    case NodeKind::WaitTillFrameEnd:
        Emit(Op::WaitTillFrameEnd, id);
        break;

    case NodeKind::Const:
        if (constants.count(Text(id)) || LocalIndex(Text(id)) >= 0)
            Fail(id, "'" + Text(id) + "' is already defined");
        else
            constants[Text(id)] = Child(id, 0);
        break;

    case NodeKind::Assign:
        IwAssign(id, scope);
        break;

    case NodeKind::Increment:
    case NodeKind::Decrement:
        IwRef(Child(id, 0), scope, false);
        Emit(KindOf(id) == NodeKind::Increment ? Op::Inc : Op::Dec, id);
        Emit(Op::SetVariableField, id);
        break;

    case NodeKind::Call:
    case NodeKind::PointerCall:
    case NodeKind::BuiltinCall:
    case NodeKind::Thread:
    case NodeKind::ChildThread:
        IwCall(id, scope, true);
        break;

    default:
        Unavailable(id, NodeName(KindOf(id)));
        break;
    }
}

inline void Emitter::IwIf(uint32_t id, VarScope& scope, bool last)
{
    const int end  = NewLabel();
    VarScope& body = blocks[Child(id, 1)];

    IwJumpUnless(Child(id, 0), end, scope);

    scope.Transfer(body);
    IwStatement(Child(id, 1), body, last);

    if (last)
        Emit(Op::End, id);
    else
        IwRemove(body, id);

    Place(end);
}

inline void Emitter::IwIfElse(uint32_t id, VarScope& scope, bool last)
{
    std::vector<VarScope*> children;
    const int              other    = NewLabel();
    const int              end      = NewLabel();
    VarScope&              then     = blocks[Child(id, 1)];
    VarScope&              fallback = blocks[Child(id, 2)];

    IwJumpUnless(Child(id, 0), other, scope);

    scope.Transfer(then);
    IwStatement(Child(id, 1), then, last);
    IwRemove(then, id);

    if (then.abort == Abort::None)
        children.push_back(&then);

    if (last)
        Emit(Op::End, id);
    else
        EmitJump(Op::Jump, end, id);

    Place(other);

    scope.Transfer(fallback);
    IwStatement(Child(id, 2), fallback, last);

    if (last)
        Emit(Op::End, id);
    else
        IwRemove(fallback, id);

    if (fallback.abort == Abort::None)
        children.push_back(&fallback);

    Place(end);
    scope.Init(children);
}

inline void Emitter::IwWhile(uint32_t id, VarScope& scope)
{
    const std::vector<VarScope*> oldBreaks    = breaks;
    const std::vector<VarScope*> oldContinues = continues;
    const int                    exit         = NewLabel();
    const int                    next         = NewLabel();
    const int                    begin        = NewLabel();
    VarScope&                    body         = blocks[Child(id, 1)];

    breaks.clear();
    continues.clear();

    scope.Transfer(body);
    body.breakLabel    = exit;
    body.continueLabel = next;

    IwCreate(body, id);
    scope.Init(body);
    Place(begin);

    const bool constant = ConstantCondition(Child(id, 0), true);

    if (!constant)
        IwJumpUnless(Child(id, 0), exit, scope);

    IwEnter(exit, next, true, &body);
    IwStatement(Child(id, 1), body, false);
    IwExit();

    Place(next);
    EmitJump(Op::JumpBack, begin, id);
    Place(exit);

    if (constant)
        scope.Init(breaks);

    breaks      = oldBreaks;
    continues   = oldContinues;
}

inline void Emitter::IwDoWhile(uint32_t id, VarScope& scope)
{
    const std::vector<VarScope*> oldBreaks    = breaks;
    const std::vector<VarScope*> oldContinues = continues;
    const int                    exit         = NewLabel();
    const int                    next         = NewLabel();
    const int                    begin        = NewLabel();
    VarScope&                    body         = blocks[Child(id, 0)];

    breaks.clear();
    continues.clear();

    scope.Transfer(body);
    body.breakLabel    = exit;
    body.continueLabel = next;

    IwCreate(body, id);
    scope.Init(body);
    Place(begin);

    IwEnter(exit, next, true, &body);
    IwStatement(Child(id, 0), body, false);
    IwExit();
    Place(next);

    const bool constant = ConstantCondition(Child(id, 1), true);

    if (!constant)
        IwJumpUnless(Child(id, 1), exit, scope);

    EmitJump(Op::JumpBack, begin, id);
    Place(exit);

    if (constant)
        scope.Init(breaks);

    breaks      = oldBreaks;
    continues   = oldContinues;
}

inline void Emitter::IwFor(uint32_t id, VarScope& scope)
{
    const std::vector<VarScope*> oldBreaks    = breaks;
    const std::vector<VarScope*> oldContinues = continues;
    const int                    exit         = NewLabel();
    const int                    next         = NewLabel();
    const int                    begin        = NewLabel();
    VarScope&                    body         = blocks[Child(id, 3)];
    VarScope&                    step         = steps[id];

    breaks.clear();
    continues.clear();

    IwStatement(Child(id, 0), scope, false);

    scope.Transfer(body);
    body.breakLabel    = exit;
    body.continueLabel = next;

    IwCreate(body, id);
    scope.Init(body);
    scope.Transfer(step);
    Place(begin);

    const bool constant = ConstantCondition(Child(id, 1), true);

    if (!constant)
        IwJumpUnless(Child(id, 1), exit, scope);

    IwEnter(exit, next, true, &body);
    IwStatement(Child(id, 3), body, false);
    IwExit();

    if (body.abort == Abort::None)
        continues.push_back(&body);

    Place(next);
    step.Init(continues);

    IwStatement(Child(id, 2), step, false);
    EmitJump(Op::JumpBack, begin, id);
    Place(exit);

    if (constant)
        scope.Init(breaks);

    breaks      = oldBreaks;
    continues   = oldContinues;
}

inline void Emitter::IwForeach(uint32_t id, VarScope& scope)
{
    const std::vector<VarScope*> oldBreaks    = breaks;
    const std::vector<VarScope*> oldContinues = continues;
    const bool                   keyed        = KindOf(Child(id, 1)) != NodeKind::Empty;
    const bool                   indexed      = Hashed() && keyed;
    const std::string            array        = HiddenName(id, "_a");
    const std::string            key          = keyed && !Hashed() ? Text(Child(id, 0)) : HiddenName(id, "_k", 1);
    const std::string            value        = Text(Child(id, keyed ? 1 : 0));
    const int                    exit         = NewLabel();
    const int                    next         = NewLabel();
    const int                    begin        = NewLabel();
    const bool                   listed       = foreachStyle == ForeachStyle::KeyList;
    const bool                   counted      = foreachStyle == ForeachStyle::Indexed;
    const std::string            keys         = HiddenName(id, "_s");
    const std::string            index        = HiddenName(id, "_i");
    VarScope&                    body         = blocks[Child(id, 3)];
    VarScope&                    step         = steps[id];

    breaks.clear();
    continues.clear();

    IwExpression(Child(id, 2), scope);
    IwLocalRef(array, scope, true, id);

    if (listed) {
        IwLocal(array, scope, id);
        IwBuiltin("getarraykeys", 1, false, id);
        IwLocalRef(keys, scope, true, id);
        IwLocal(keys, scope, id);
        Emit(Op::Size, id);
        EmitNumber(1, id);
        Emit(Op::Minus, id);
        IwLocalRef(index, scope, true, id);
    } else if (counted) {
        EmitNumber(0, id);
        IwLocalRef(key, scope, true, id);
    } else {
        IwLocal(array, scope, id);
        IwBuiltin("getfirstarraykey", 1, false, id);
        IwLocalRef(key, scope, true, id);
    }

    if (indexed) {
        Emit(Op::GetUndefined, id);
        IwLocalRef(Text(Child(id, 0)), scope, true, id);
    }

    scope.Transfer(body);
    body.breakLabel    = exit;
    body.continueLabel = next;

    IwCreate(body, id);
    scope.Init(body);
    scope.Transfer(step);
    Place(begin);

    if (listed) {
        IwLocal(index, scope, id);
        EmitNumber(0, id);
        Emit(Op::GreaterEqual, id);
    } else if (counted) {
        IwLocal(key, scope, id);
        IwLocal(array, scope, id);
        Emit(Op::Size, id);
        Emit(Op::Less, id);
    } else {
        IwLocal(key, scope, id);
        IwIsDefined(id);
    }

    EmitJump(Op::JumpOnFalse, exit, id);

    if (listed) {
        IwLocal(index, body, id);
        Emit(Op::EvalLocalArrayCached, id).value = VariableAccess(keys, body, id);
        IwLocalRef(key, body, true, id);
    }

    IwLocal(key, body, id);
    Emit(Op::EvalLocalArrayCached, id).value = VariableAccess(array, body, id);
    IwLocalRef(value, body, true, id);

    if (indexed) {
        IwLocal(key, body, id);
        IwLocalRef(Text(Child(id, 0)), body, true, id);
    }

    IwEnter(exit, next, true, &body);
    IwStatement(Child(id, 3), body, false);
    IwExit();

    if (body.abort == Abort::None)
        continues.push_back(&body);

    Place(next);
    step.Init(continues);

    if (listed || counted) {
        IwLocalRef(listed ? index : key, step, false, id);
        Emit(listed ? Op::Dec : Op::Inc, id);
        Emit(Op::SetVariableField, id);
    } else {
        IwLocal(key, step, id);
        IwLocal(array, step, id);
        IwBuiltin("getnextarraykey", 2, false, id);
        IwLocalRef(key, step, true, id);
    }

    EmitJump(Op::JumpBack, begin, id);
    Place(exit);

    IwClearLocal(array, scope, id);

    if (listed)
        IwClearLocal(keys, scope, id);

    if ((!keyed || Hashed()) && !listed && !counted)
        IwClearLocal(key, scope, id);

    breaks      = oldBreaks;
    continues   = oldContinues;
}

inline void Emitter::IwSwitch(uint32_t id, VarScope& scope)
{
    const std::vector<VarScope*> oldBreaks = breaks;
    const int                    table     = NewLabel();
    const int                    exit      = NewLabel();
    std::vector<SwitchCase>      cases;
    SwitchCase                   other;
    VarScope*                    fallback  = nullptr;
    VarScope*                    trailing  = nullptr;
    bool                         strings   = false;
    bool                         numbers   = false;

    breaks.clear();

    IwExpression(Child(id, 0), scope);
    EmitJump(Op::Switch, table, id);

    for (size_t i = 1; i < Count(id); i++) {
        const uint32_t group = Child(id, i);
        VarScope&      body  = blocks[group];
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

            (entry.isString ? strings : numbers) = true;
        }

        Place(entry.label);

        if (entry.isDefault) {
            other    = entry;
            fallback = &body;
        } else {
            cases.push_back(entry);
        }

        trailing = &body;
        scope.Transfer(body);
        body.breakLabel = exit;

        IwEnter(exit, -1, false, &body);

        for (size_t s = entry.isDefault ? 0 : 1; s < Count(group); s++)
            IwStatement(Child(group, s), body, false);

        IwExit();

        if (Count(group) > (entry.isDefault ? 0u : 1u))
            IwRemove(body, group);
    }

    if (strings && numbers && !Hashed() && !IsVm(format))
        Fail(id, "the cases of a switch have to be all numbers or all strings");

    if (fallback) {
        cases.push_back(other);

        if (fallback->abort == Abort::None)
            breaks.push_back(fallback);

        if (IsVm(format) && trailing != fallback && trailing->abort == Abort::None)
            breaks.push_back(trailing);

        scope.Init(breaks);
    }

    Place(table);
    Emit(Op::EndSwitch, id).value = (int64_t)function.switches.size();
    function.switches.push_back(cases);
    Place(exit);

    breaks   = oldBreaks;
}

inline void Emitter::IwEnter(int breakLabel, int continueLabel, bool loop, VarScope* body)
{
    LoopScope entry;

    entry.breakLabel    = breakLabel;
    entry.continueLabel = continueLabel;
    entry.loop          = loop;
    entry.body          = body;

    scopes.push_back(entry);
}

inline void Emitter::IwExit()
{
    breaks.insert(breaks.end(), scopes.back().breaks.begin(), scopes.back().breaks.end());
    continues.insert(continues.end(), scopes.back().continues.begin(), scopes.back().continues.end());
    scopes.pop_back();
}

inline void Emitter::IwLeave(uint32_t id, VarScope& scope, bool leave)
{
    int64_t    levels = Count(id) ? std::max<int64_t>(1, IntegerValue(At(Child(id, 0)).token.text)) : 1;
    LoopScope* target = nullptr;
    int        passed = 0;

    for (size_t i = scopes.size(); i-- > 0 && levels > 0;) {
        if (!leave && !scopes[i].loop)
            continue;

        target = &scopes[i];
        levels--;
        passed++;
    }

    if (!target) {
        Fail(id, leave ? "'break' outside a loop or switch" : "'continue' outside a loop");
        return;
    }

    if (scope.abort != Abort::None)
        return;

    const size_t keep = target->body->shared;

    if (passed == 1 && keep >= scope.shared) {
        (leave ? breaks : continues).push_back(&scope);
        IwRemove(scope, id);
        scope.abort = leave ? Abort::Break : Abort::Continue;
    } else {
        if (scope.created > keep)
            Emit(Op::RemoveLocalVariables, id).value = (int64_t)(scope.created - keep);

        snapshots.push_back(scope);
        snapshots.back().shared  = keep;
        snapshots.back().created = std::min(scope.created, keep);

        (leave ? target->breaks : target->continues).push_back(&snapshots.back());
        scope.abort = passed > 1 ? Abort::Return : leave ? Abort::Break : Abort::Continue;
    }

    EmitJump(Op::Jump, leave ? target->breakLabel : target->continueLabel, id);
}

inline void Emitter::IwHidden(uint32_t id, std::vector<std::string>& names)
{
    const bool     called = KindOf(id) == NodeKind::Call || KindOf(id) == NodeKind::PointerCall || KindOf(id) == NodeKind::BuiltinCall;
    const uint32_t last   = called && Count(id) > 2 ? Child(id, Count(id) - 1) : 0;
    bool           keyed  = false;

    if (KindOf(id) == NodeKind::DevBlock)
        return;

    for (const uint32_t child : At(id).children)
        keyed = keyed || (KindOf(id) == NodeKind::Array && KindOf(child) == NodeKind::Pair);

    const std::string callee = called && !Has(Op::AddArray) ? LocalTarget(id) : "";
    const bool        spread = last && (KindOf(last) == NodeKind::Unpack || KindOf(last) == NodeKind::Forward);
    const bool        extras = !callee.empty() && !spread && functions[callee].variadic && (int)Count(id) - 2 > functions[callee].fixed;
    const bool        tuple  = KindOf(id) == NodeKind::Assign && KindOf(Child(id, 0)) == NodeKind::Array;

    if (keyed || extras || (KindOf(id) == NodeKind::Array && Count(id) && !Has(Op::AddArray))) {
        literals[id] = ++literalCount;
        names.push_back("_l" + std::to_string(literalCount));
    }

    if (tuple) {
        for (const uint32_t entry : At(Child(id, 0)).children)
            IwHidden(entry, names);

        IwHidden(Child(id, 1), names);
        return;
    }

    if (last && KindOf(last) == NodeKind::Unpack) {
        const std::string name = LocalTarget(id);
        const bool        rest = !name.empty() && functions[name].variadic && (int)Count(id) - 3 < functions[name].fixed;

        literals[id] = ++literalCount;
        names.push_back("_u" + std::to_string(literalCount));

        if (rest) {
            names.push_back("_r" + std::to_string(literalCount));
            names.push_back("_n" + std::to_string(literalCount));
        }
    }

    for (const uint32_t child : At(id).children)
        IwHidden(child, names);
}

inline void Emitter::IwKeyed(uint32_t id, VarScope& scope)
{
    const std::string hidden = "_l" + std::to_string(literals[id]);
    int64_t           index  = 0;

    Emit(Op::EmptyArray, id);
    IwLocalRef(hidden, scope, true, id);

    for (const uint32_t element : At(id).children) {
        const bool keyed = KindOf(element) == NodeKind::Pair;

        IwExpression(keyed ? Child(element, 1) : element, scope);

        if (keyed)
            IwExpression(Child(element, 0), scope);
        else
            EmitNumber(index++, element);

        IwElementRef(hidden, scope, element);
        Emit(Op::SetVariableField, element);
    }

    IwLocal(hidden, scope, id);
}

inline void Emitter::IwTuple(uint32_t id, VarScope& scope)
{
    const uint32_t    target = Child(id, 0);
    const std::string hidden = HiddenName(target, "_x");
    int64_t           index  = 0;

    if (At(id).token.kind != TokenKind::Assign) {
        Fail(id, "a list of variables can only be given values with '='");
        return;
    }

    IwExpression(Child(id, 1), scope);
    IwLocalRef(hidden, scope, true, id);

    for (const uint32_t entry : At(target).children) {
        EmitNumber(index++, entry);
        Emit(Op::EvalLocalArrayCached, entry).value = VariableAccess(hidden, scope, entry);
        IwRef(entry, scope, true);
    }

    IwClearLocal(hidden, scope, id);
}

inline void Emitter::IwAssign(uint32_t id, VarScope& scope)
{
    const uint32_t target = Child(id, 0);
    const uint32_t value  = Child(id, 1);

    if (KindOf(target) == NodeKind::Array) {
        IwTuple(id, scope);
        return;
    }

    if (At(id).token.kind == TokenKind::Assign) {
        if (IsWord(value, "undefined")) {
            IwClear(target, scope);
            return;
        }

        IwExpression(value, scope);
        IwRef(target, scope, true);
        return;
    }

    IwExpression(target, scope);
    IwExpression(value, scope);
    Emit(OperatorToOp(At(id).token.kind), id);
    IwRef(target, scope, true);
}

inline void Emitter::IwClear(uint32_t id, VarScope& scope)
{
    switch (KindOf(id)) {
    case NodeKind::Index:
        IwExpression(Child(id, 1), scope);

        if (IsWord(Child(id, 0), "game"))
            Emit(Op::GetGameRef, id);
        else
            IwRef(Child(id, 0), scope, false);

        Emit(Op::ClearArray, id);
        break;

    case NodeKind::Field:
        IwObject(Child(id, 0), scope);
        Emit(Op::ClearFieldVariable, id).text = FieldName(id);
        break;

    case NodeKind::Name:
        Emit(Op::GetUndefined, id);
        IwLocalRef(Text(id), scope, true, id);
        break;

    default:
        Fail(id, "this cannot be cleared");
        break;
    }
}
