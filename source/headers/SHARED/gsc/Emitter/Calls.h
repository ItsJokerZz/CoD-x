#pragma once

inline std::string Emitter::ResolveScope(uint32_t callee)
{
    if (!Count(callee))
        return "";

    std::string path = Text(Child(callee, 0));

    if (title == Codename::T7)
        return path;

    for (char& c : path)
        if (c == '\\')
            c = '/';

    if (path.find('/') == std::string::npos) {
        if (!aliases.count(path)) {
            Fail(callee, "'" + path + "' is not an included file, write the full path");
            return path;
        }

        path = aliases[path];
    }

    UsePath(path);
    return path;
}

inline void Emitter::UsePath(const std::string& path)
{
    for (const std::string& include : code.includes)
        if (include == path)
            return;

    code.includes.push_back(path);
}

inline std::string Emitter::FieldName(uint32_t id)
{
    const std::string name = Text(id);

    return fieldRedirects.count(name) ? fieldRedirects[name] : name;
}

inline CallTarget Emitter::ResolveTarget(uint32_t callee)
{
    CallTarget target;

    target.name = Text(callee);

    if (Count(callee)) {
        target.scope = ResolveScope(callee);
        return target;
    }

    target.bare = true;

    if (overrides.count(target.name) && overrides[target.name] != function.name) {
        target.name = overrides[target.name];
    } else if (!functions.count(target.name) && callRedirects.count(target.name)) {
        target         = callRedirects[target.name];
        target.renamed = true;

        if (!target.scope.empty())
            UsePath(target.scope);
    }

    return target;
}

inline std::string Emitter::LocalTarget(uint32_t call)
{
    if (KindOf(call) != NodeKind::Call || Count(Child(call, 0)))
        return "";

    std::string name = Text(Child(call, 0));

    if (overrides.count(name) && overrides[name] != function.name)
        name = overrides[name];

    return functions.count(name) ? name : "";
}

inline void Emitter::BeginCall(uint32_t id)
{
    Emit(Op::PreScriptCall, id);
}

inline void Emitter::EndCall(const char* name, int count, uint32_t id)
{
    Instruction& ins = Emit(Op::ScriptFunctionCall, id);

    ins.text  = name;
    ins.count = count;
    ins.flags = ImportFlag::Call | (developer ? ImportFlag::Developer : 0);
}

inline void Emitter::EmitIsDefined(const std::string& name, uint32_t id)
{
    if (Has(Op::IsDefined)) {
        EmitLocal(name, id);
        Emit(Op::IsDefined, id);
        return;
    }

    BeginCall(id);
    EmitLocal(name, id);
    EndCall("isdefined", 1, id);
}

inline void Emitter::EmitArguments(uint32_t call, size_t first)
{
    for (size_t i = Count(call); i-- > first;)
        EmitExpression(Child(call, i));
}

inline bool Emitter::EmitEvent(uint32_t call, bool statement)
{
    const std::string_view name   = At(call).token.text;
    const uint32_t         object = Child(call, 1);
    const bool             known  = SameWord(name, "waittill") || SameWord(name, "notify") || SameWord(name, "endon") || SameWord(name, "waittillmatch");

    if (!known || KindOf(object) == NodeKind::Empty)
        return false;

    if (!statement) {
        Unavailable(call, ("'" + Lower(name) + "' as a value").c_str());
        return true;
    }

    if (Count(call) < 3) {
        Fail(call, "'" + Lower(name) + "' needs an event name");
        return true;
    }

    const uint32_t event = Child(call, 2);

    if (SameWord(name, "waittill")) {
        EmitExpression(event);
        EmitExpression(object);
        Emit(Op::WaitTill, call);

        for (size_t i = 3; i < Count(call); i++) {
            const uint32_t output = Child(call, i);

            if (IsSkip(output) && Has(Op::SafeDecTop))
                Emit(Op::SafeDecTop, output);
            else if (IsSkip(output))
                Emit(Op::SafeSetWaitTillVariableFieldCached, output).value = LocalIndex("_w");
            else if (KindOf(output) != NodeKind::Name)
                Fail(output, "a waittill output has to be a variable");
            else
                Emit(Op::SafeSetWaitTillVariableFieldCached, output).value = LocalIndex(Text(output));
        }

        Emit(Op::ClearParams, call);
    } else if (SameWord(name, "notify")) {
        Emit(Has(Op::VoidCodePos) ? Op::VoidCodePos : Op::PreScriptCall, call);
        EmitArguments(call, 3);
        EmitExpression(event);
        EmitExpression(object);
        Emit(Op::Notify, call);
    } else if (SameWord(name, "endon")) {
        EmitExpression(event);
        EmitExpression(object);
        Emit(Op::EndOn, call);
    } else {
        EmitArguments(call, 3);
        EmitExpression(event);
        EmitExpression(object);
        Emit(Op::WaitTillMatch, call).count = (int)Count(call) - 3;
        Emit(Op::ClearParams, call);
    }

    return true;
}

inline bool Emitter::EmitOpCall(uint32_t call)
{
    for (const OpCall& entry : g_opCalls) {
        if (!SameWord(At(call).token.text, entry.name) || Count(call) - 2 != entry.args || !Has(entry.op))
            continue;

        EmitArguments(call, 2);
        Emit(entry.op, call);
        return true;
    }

    return false;
}

inline void Emitter::EmitArgument(const Argument& argument, uint32_t id)
{
    if (argument.node) {
        EmitExpression(argument.node);
    } else if (argument.local.empty()) {
        Emit(Op::GetUndefined, id);
    } else if (argument.index < 0) {
        EmitLocal(argument.local, id);
    } else {
        EmitNumber(argument.index, id);
        EmitLocal(argument.local, id);
        Emit(Op::EvalArray, id);
    }
}

inline void Emitter::EmitRest(const std::string& hidden, int64_t used, uint32_t id)
{
    const std::string number = hidden.substr(2);
    const std::string rest   = "_r" + number;
    const std::string index  = "_n" + number;
    const int         begin  = NewLabel();
    const int         end    = NewLabel();

    Emit(Op::EmptyArray, id);
    EmitLocalRef(rest, id, true);
    EmitNumber(used, id);
    EmitLocalRef(index, id, true);

    Place(begin);
    EmitLocal(index, id);
    EmitLocal(hidden, id);
    Emit(Op::Size, id);
    Emit(Op::Less, id);
    EmitJump(Op::JumpOnFalse, end, id);

    EmitLocal(index, id);
    EmitLocal(hidden, id);
    Emit(Op::EvalArray, id);
    EmitLocal(rest, id);
    Emit(Op::Size, id);
    EmitLocalRef(rest, id, false);
    Emit(Op::EvalArrayRef, id);
    Emit(Op::SetVariableField, id);

    EmitLocalRef(index, id, false);
    Emit(Op::Inc, id);
    EmitJump(Op::Jump, begin, id);
    Place(end);
}

inline void Emitter::EmitCallObject(uint32_t call, const CallTarget& target)
{
    if (KindOf(Child(call, 1)) != NodeKind::Empty)
        EmitExpression(Child(call, 1));

    if (target.pointer)
        EmitExpression(Child(call, 0));
}

inline void Emitter::EmitCallOp(uint32_t call, bool thread, bool statement, const CallTarget& target, int count)
{
    static constexpr Op pointerOps[2][2] = {
        { Op::ScriptFunctionCallPointer, Op::ScriptThreadCallPointer },
        { Op::ScriptMethodCallPointer,   Op::ScriptMethodThreadCallPointer },
    };

    static constexpr Op ops[2][2] = {
        { Op::ScriptFunctionCall, Op::ScriptThreadCall },
        { Op::ScriptMethodCall,   Op::ScriptMethodThreadCall },
    };

    static constexpr int flags[2][2] = {
        { ImportFlag::Call,       ImportFlag::ThreadCall },
        { ImportFlag::MethodCall, ImportFlag::MethodThreadCall },
    };

    const bool method = KindOf(Child(call, 1)) != NodeKind::Empty;

    if (target.pointer) {
        Emit(pointerOps[method][thread], call).count = count;
    } else {
        Instruction& ins = Emit(ops[method][thread], call);

        ins.text  = target.name;
        ins.scope = target.scope;
        ins.count = count;
        ins.flags = flags[method][thread] | (developer ? ImportFlag::Developer : 0);
    }

    if (statement)
        Emit(Op::DecTop, call);
}

inline void Emitter::EmitCallWith(uint32_t call, bool thread, bool statement, const CallTarget& target, const std::vector<Argument>& plan)
{
    Emit(Op::PreScriptCall, call);

    for (size_t i = plan.size(); i-- > 0;)
        EmitArgument(plan[i], call);

    EmitCallObject(call, target);
    EmitCallOp(call, thread, statement, target, (int)plan.size());
}

inline void Emitter::EmitUnpackedCall(uint32_t call, bool thread, bool statement, const CallTarget& target, const std::vector<Argument>& plan, const std::string& hidden)
{
    const int pushes = NewLabel();
    const int calls  = NewLabel();
    const int end    = NewLabel();

    std::vector<SwitchCase> pushCases((size_t)spreadLimit + 1);
    std::vector<SwitchCase> callCases((size_t)spreadLimit + 1);

    Emit(Op::PreScriptCall, call);
    EmitLocal(hidden, call);
    Emit(Op::Size, call);
    EmitJump(Op::Switch, pushes, call);

    for (int64_t count = spreadLimit; count >= 0; count--) {
        SwitchCase& entry = pushCases[(size_t)count];

        entry.value     = count;
        entry.label     = NewLabel();
        entry.isDefault = count == spreadLimit;

        Place(entry.label);

        if (count)
            EmitArgument({ 0, hidden, count - 1 }, call);
    }

    for (size_t i = plan.size(); i-- > 0;)
        EmitArgument(plan[i], call);

    EmitCallObject(call, target);
    EmitLocal(hidden, call);
    Emit(Op::Size, call);
    EmitJump(Op::Switch, calls, call);

    for (int64_t count = 0; count <= spreadLimit; count++) {
        SwitchCase& entry = callCases[(size_t)count];

        entry.value     = count;
        entry.label     = NewLabel();
        entry.isDefault = count == spreadLimit;

        Place(entry.label);
        EmitCallOp(call, thread, statement, target, (int)plan.size() + (int)count);
        EmitJump(Op::Jump, end, call);
    }

    Place(pushes);
    Emit(Op::EndSwitch, call).value = (int64_t)function.switches.size();
    function.switches.push_back(pushCases);

    Place(calls);
    Emit(Op::EndSwitch, call).value = (int64_t)function.switches.size();
    function.switches.push_back(callCases);

    Place(end);
}

inline void Emitter::EmitVarargEntry(uint32_t id)
{
    const int positional = NewLabel();
    const int filled     = NewLabel();
    const int done       = NewLabel();

    EmitIsDefined("_t", id);
    EmitJump(Op::JumpOnTrue, positional, id);
    EmitIsDefined("vararg", id);
    EmitJump(Op::JumpOnTrue, done, id);
    Emit(Op::EmptyArray, id);
    EmitLocalRef("vararg", id, true);
    EmitJump(Op::Jump, done, id);

    Place(positional);
    Emit(Op::EmptyArray, id);
    EmitLocalRef("_p", id, true);

    std::string slot = "_t";

    for (int64_t i = 0; LocalIndex(slot) >= 0; i++) {
        if (i) {
            EmitIsDefined(slot, id);
            EmitJump(Op::JumpOnFalse, filled, id);
        }

        EmitLocal(slot, id);
        EmitNumber(i, id);
        EmitLocalRef("_p", id, false);
        Emit(Op::EvalArrayRef, id);
        Emit(Op::SetVariableField, id);

        slot = i ? "_e" + std::to_string(i) : "vararg";
    }

    Place(filled);
    EmitLocal("_p", id);
    EmitLocalRef("vararg", id, true);
    Place(done);
}

inline void Emitter::EmitCall(uint32_t id, bool statement)
{
    const bool     thread  = KindOf(id) == NodeKind::Thread;
    const uint32_t call    = thread ? Child(id, 0) : id;
    const bool     pointer = KindOf(call) == NodeKind::PointerCall;

    if (KindOf(call) == NodeKind::ClassCall) {
        EmitClassCall(call, thread, statement);
        return;
    }

    if (KindOf(call) != NodeKind::Call && !pointer) {
        Unavailable(call, NodeName(KindOf(call)));
        return;
    }

    const bool     method  = KindOf(Child(call, 1)) != NodeKind::Empty;
    const uint32_t last    = Count(call) > 2 ? Child(call, Count(call) - 1) : 0;
    const bool     forward = last && KindOf(last) == NodeKind::Forward;
    const bool     unpack  = last && KindOf(last) == NodeKind::Unpack;
    const int      given   = (int)Count(call) - 2 - (forward || unpack ? 1 : 0);

    CallTarget target = pointer ? CallTarget() : ResolveTarget(Child(call, 0));

    target.pointer = pointer;

    const bool local = target.bare && functions.count(target.name);
    const bool plain = target.bare && !local && !thread;

    if (plain && (forward || unpack) && IsSpecialCall(target.name)) {
        Fail(last, "'...' cannot be used with '" + target.name + "'");
        return;
    }

    if (plain && EmitEvent(call, statement))
        return;

    if (plain && !method && statement && given == 1 && format == Format::T7 && SameWord(target.name, "waitrealtime")) {
        EmitExpression(Child(call, 2));
        Emit(Op::RealWait, call);
        return;
    }

    if (plain && !method && EmitOpCall(call)) {
        if (statement)
            Emit(Op::DecTop, call);
        return;
    }

    const Signature   signature = local ? functions[target.name] : Signature();
    const std::string hidden    = literals.count(call) ? "_u" + std::to_string(literals[call]) : "";

    std::vector<Argument> plan;

    for (int i = 0; i < given; i++)
        plan.push_back({ Child(call, 2 + (size_t)i) });

    if (forward && !variadic) {
        Fail(last, "'...' can only be forwarded from inside a function that takes '...'");
        return;
    }

    if (format == Format::T7 && forward) {
        EmitUnpackedCall(call, thread, statement, target, plan, "vararg");
        return;
    }

    if (format == Format::T7 && unpack && signature.variadic) {
        EmitExpression(Child(last, 0));
        EmitLocalRef(hidden, last, true);
        EmitUnpackedCall(call, thread, statement, target, plan, hidden);
        return;
    }

    if (forward && !signature.variadic) {
        Fail(last, "'...' can only be forwarded to a function of this script that takes '...', write 'vararg...' here");
        return;
    }

    if ((forward || unpack) && signature.variadic && given > signature.fixed) {
        Fail(last, "extra parameters cannot be mixed with '...'");
        return;
    }

    if (forward) {
        plan.resize((size_t)signature.fixed);
        plan.push_back({});
        plan.push_back({ 0, "vararg" });
    } else if (unpack) {
        EmitExpression(Child(last, 0));
        EmitLocalRef(hidden, last, true);

        for (int64_t i = 0; local && (int)plan.size() < signature.fixed; i++)
            plan.push_back({ 0, hidden, i });

        if (signature.variadic)
            plan.push_back({});

        if (signature.variadic && given < signature.fixed) {
            EmitRest(hidden, signature.fixed - given, last);
            plan.push_back({ 0, "_r" + hidden.substr(2) });
        } else if (signature.variadic) {
            plan.push_back({ 0, hidden });
        }
    } else if (signature.variadic && given > signature.fixed && format != Format::T7) {
        Emit(Op::EmptyArray, call);
        EmitLocalRef(hidden, call, true);

        for (int i = signature.fixed; i < given; i++) {
            EmitExpression(plan[(size_t)i].node);
            EmitNumber(i - signature.fixed, call);
            EmitLocalRef(hidden, call, false);
            Emit(Op::EvalArrayRef, call);
            Emit(Op::SetVariableField, call);
        }

        plan.resize((size_t)signature.fixed);
        plan.push_back({});
        plan.push_back({ 0, hidden });
    }

    if (unpack && !local) {
        EmitUnpackedCall(call, thread, statement, target, plan, hidden);
        return;
    }

    const bool assertion = plain && !method && statement && !developer && target.name == "assert";
    const int  end       = assertion ? NewLabel() : -1;

    if (assertion) {
        developer = true;
        EmitJump(Has(Op::DevBlockBegin) ? Op::DevBlockBegin : Op::Jump, end, call);
    }

    EmitCallWith(call, thread, statement, target, plan);

    if (assertion) {
        Place(end);
        developer = false;
    }
}
