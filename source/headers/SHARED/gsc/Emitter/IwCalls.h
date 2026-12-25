#pragma once

inline constexpr std::string_view g_sourceExtensions[] = { ".gsc", ".gsh", ".csc" };
inline constexpr std::string_view g_silentCalls[]      = { "assert", "assertex", "assertmsg" };

inline constexpr bool IsSilentCall(std::string_view name)
{
    for (const std::string_view silent : g_silentCalls)
        if (SameWord(name, silent))
            return true;

    return false;
}

inline std::string ScriptFile(std::string path, bool client = false)
{
    for (char& c : path)
        if (c == '\\')
            c = '/';

    if (path.size() > 4 && (EndsWith(path, ".gsc") || (EndsWith(path, ".csc") && !client)))
        path.resize(path.size() - 4);

    return path;
}

inline bool Emitter::IsBuiltin(const std::string& name, bool method) const
{
    const NameSet&         names  = GetNames(title, platform);
    const NameList&        list   = method ? names.methods : names.functions;
    const std::string_view prefix = method ? "_meth_" : "_func_";

    return name.compare(0, prefix.size(), prefix) == 0 || RowOfName(list, name.c_str()) != nullptr;
}

struct ParsedInclude {
    bool                     parsed = false;
    std::string              source;
    std::vector<std::string> functions;
};

inline std::map<std::string, ParsedInclude> g_parsedIncludes;

inline bool Emitter::LoadIncluded(IncludedFile& file)
{
    std::string name;

    for (size_t i = 0; i < sizeof(g_platforms) / sizeof(g_platforms[0]); i++)
        if (g_platforms[i].platform == platform)
            name = g_platforms[i].name;

    for (const std::string_view extension : g_sourceExtensions) {
        const std::string path = file.path + (HasScriptExtension(file.path) ? "" : std::string(extension));
        std::string       source;

        if (!ReadText(path.c_str(), source))
            continue;

        ParsedInclude& parsed = g_parsedIncludes[std::string(g_titles[(size_t)title].tag) + "|" + name + "|" + path];

        if (!parsed.parsed || parsed.source != source) {
            const Ast other = ParseScript(source, { g_titles[(size_t)title].tag, name });

            parsed.functions.clear();

            for (const uint32_t item : other.nodes[0].children)
                if (other.nodes[item].kind == NodeKind::Function)
                    parsed.functions.push_back(Lower(other.nodes[item].token.text));

            parsed.parsed = true;
            parsed.source = std::move(source);
        }

        file.functions.insert(file.functions.end(), parsed.functions.begin(), parsed.functions.end());
        return true;
    }

    Binary binary;

    if (!LoadBinary(file.path + std::string(g_packedExtension), format, binary))
        return false;

    for (const CodeFunction& entry : Read(binary, title, platform).functions)
        file.functions.push_back(entry.name);

    return true;
}

inline void Emitter::IwIncludes(uint32_t id)
{
    for (const uint32_t item : At(id).children) {
        if ((KindOf(item) != NodeKind::Include && KindOf(item) != NodeKind::Using) || !Count(item))
            continue;

        IncludedFile file;
        bool         twice = false;

        file.path = ScriptFile(Text(Child(item, 0)), !IsVm(format));

        for (const IncludedFile& other : included)
            twice = twice || other.path == file.path;

        if (twice) {
            Fail(item, "'" + file.path + "' is included twice");
            continue;
        }

        aliases[file.path.substr(file.path.find_last_of('/') + 1)] = file.path;

        const bool loaded = LoadIncluded(file);

        if (!loaded && IsVm(format) && !Named())
            Fail(item, "'" + file.path + "' was not found, and on this title the included files are what tells a script function from a built-in");
        else if (!loaded)
            blind.push_back(file.path);

        included.push_back(file);
    }
}

inline IwTarget Emitter::IwResolve(uint32_t callee)
{
    IwTarget target;

    target.name = Text(callee);

    if (Count(callee)) {
        const std::string path  = ScriptFile(Text(Child(callee, 0)), !IsVm(format));
        const bool        plain = path.find('/') == std::string::npos;

        target.type  = CallType::Far;
        target.scope = plain && aliases.count(path) ? aliases[path] : path;

        if (plain && !aliases.count(path) && !NumberOfName(path, g_tokenPrefix) && !IsVm(format))
            Fail(callee, "'" + path + "' is not an included file, write the full path");

        return target;
    }

    if (overrides.count(target.name) && overrides[target.name] != function.name) {
        target.name = overrides[target.name];
    } else if (!functions.count(target.name) && callRedirects.count(target.name)) {
        const CallTarget to = callRedirects[target.name];

        target.name = to.name;

        if (!to.scope.empty()) {
            target.type  = CallType::Far;
            target.scope = to.scope;
            return target;
        }
    }

    if (!IsVm(format) && (IsBuiltin(target.name, false) || IsBuiltin(target.name, true))) {
        target.type = CallType::Builtin;
        return target;
    }

    if (functions.count(target.name))
        return target;

    target.type = CallType::Far;

    for (const IncludedFile& file : included) {
        if (std::find(file.functions.begin(), file.functions.end(), target.name) != file.functions.end()) {
            target.scope = file.path;
            return target;
        }
    }

    if (IsVm(format) && (!Named() || IsBuiltin(target.name, false) || IsBuiltin(target.name, true))) {
        target.type  = CallType::Builtin;
        target.scope = "";
        return target;
    }

    if (blind.size() == 1) {
        target.scope = blind.front();
        return target;
    }

    if (blind.size() > 1)
        Fail(callee, "'" + target.name + "' is not in this file or a built-in and could be in any of the included files that were not found, write it as path::" + target.name);
    else
        Fail(callee, "'" + target.name + "' is not in this file, a built-in or in an included file");

    return target;
}

inline void Emitter::IwBuiltin(const std::string& name, int count, bool method, uint32_t id)
{
    static constexpr Op functions[] = { Op::CallBuiltin0, Op::CallBuiltin1, Op::CallBuiltin2, Op::CallBuiltin3, Op::CallBuiltin4, Op::CallBuiltin5 };
    static constexpr Op methods[]   = { Op::CallBuiltinMethod0, Op::CallBuiltinMethod1, Op::CallBuiltinMethod2, Op::CallBuiltinMethod3, Op::CallBuiltinMethod4, Op::CallBuiltinMethod5 };

    if ((!IsVm(format) || Named()) && !IsBuiltin(name, method)) {
        Fail(id, method ? "'" + name + "' is a built-in function, it takes no object before it" : "'" + name + "' is a built-in method, it needs an object before it");
        return;
    }

    if (count < (int)(sizeof(functions) / sizeof(functions[0])) && Has(Op::CallBuiltin0)) {
        Emit((method ? methods : functions)[count], id).text = name;
        return;
    }

    Instruction& ins = Emit(method ? Op::CallBuiltinMethod : Op::CallBuiltin, id);

    ins.text  = name;
    ins.count = count;
}

inline void Emitter::IwIsDefined(uint32_t id)
{
    if (Has(Op::IsDefined))
        Emit(Op::IsDefined, id);
    else
        IwBuiltin("isdefined", 1, false, id);
}

inline void Emitter::IwReference(uint32_t id)
{
    const IwTarget target = IwResolve(id);
    Op             op     = Has(Op::GetLocalFunction) ? Op::GetLocalFunction : Op::GetFarFunction;

    if (target.type == CallType::Far)
        op = Op::GetFarFunction;
    else if (target.type == CallType::Builtin)
        op = IsBuiltin(target.name, false) || (IsVm(format) && !IsBuiltin(target.name, true)) ? Op::GetBuiltinFunction : Op::GetBuiltinMethod;

    Instruction& ins = Emit(op, id);

    ins.text  = target.name;
    ins.scope = target.scope;
}

inline void Emitter::IwArguments(uint32_t call, size_t first, VarScope& scope)
{
    for (size_t i = Count(call); i-- > first;) {
        if (KindOf(Child(call, i)) == NodeKind::Forward || KindOf(Child(call, i)) == NodeKind::Unpack)
            Fail(Child(call, i), "'...' cannot be used with '" + Text(call) + "'");
        else
            IwExpression(Child(call, i), scope);
    }
}

inline void Emitter::IwArgument(const Argument& argument, VarScope& scope, uint32_t id)
{
    if (argument.list && !argument.local.empty()) {
        int64_t index = 0;

        Emit(Op::EmptyArray, id);
        IwLocalRef(argument.local, scope, true, id);

        for (const uint32_t item : argument.items) {
            IwExpression(item, scope);
            EmitNumber(index++, item);
            IwElementRef(argument.local, scope, item);
            Emit(Op::SetVariableField, item);
        }

        IwLocal(argument.local, scope, id);
    } else if (argument.list) {
        Emit(Op::EmptyArray, id);

        for (const uint32_t item : argument.items) {
            IwExpression(item, scope);
            Emit(Op::AddArray, item);
        }
    } else if (argument.node) {
        IwExpression(argument.node, scope);
    } else if (argument.local.empty()) {
        Emit(Op::GetUndefined, id);
    } else if (argument.index < 0) {
        IwLocal(argument.local, scope, id);
    } else {
        EmitNumber(argument.index, id);
        Emit(Op::EvalLocalArrayCached, id).value = VariableAccess(argument.local, scope, id);
    }
}

inline void Emitter::IwRest(const std::string& hidden, int64_t used, VarScope& scope, uint32_t id)
{
    const std::string number = hidden.substr(2);
    const std::string rest   = "_r" + number;
    const std::string index  = "_n" + number;
    const int         begin  = NewLabel();
    const int         end    = NewLabel();

    Emit(Op::EmptyArray, id);
    IwLocalRef(rest, scope, true, id);
    EmitNumber(used, id);
    IwLocalRef(index, scope, true, id);

    Place(begin);
    IwLocal(index, scope, id);
    IwLocal(hidden, scope, id);
    Emit(Op::Size, id);
    Emit(Op::Less, id);
    EmitJump(Op::JumpOnFalse, end, id);

    IwLocal(index, scope, id);
    Emit(Op::EvalLocalArrayCached, id).value = VariableAccess(hidden, scope, id);
    IwLocal(rest, scope, id);
    Emit(Op::Size, id);
    IwElementRef(rest, scope, id);
    Emit(Op::SetVariableField, id);

    IwLocalRef(index, scope, false, id);
    Emit(Op::Inc, id);
    Emit(Op::SetVariableField, id);
    EmitJump(Op::JumpBack, begin, id);
    Place(end);
}

inline bool Emitter::IwMarked(const IwSite& site, bool filled) const
{
    if (site.pointer)
        return site.mode == 0;

    const bool bare = Has(Op::ScriptFarFunctionCall2) || Has(Op::ScriptLocalFunctionCall2) || Has(Op::ScriptFunctionCall2);

    return site.target.type != CallType::Builtin && site.mode == 0 && (site.method || filled || !bare);
}

inline void Emitter::IwCallOp(const IwSite& site, int count, bool marked, bool statement)
{
    static constexpr Op pointers[2][4] = {
        { Op::ScriptFunctionCallPointer, Op::ScriptThreadCallPointer,       Op::ScriptChildThreadCallPointer,       Op::CallBuiltinPointer },
        { Op::ScriptMethodCallPointer,   Op::ScriptMethodThreadCallPointer, Op::ScriptMethodChildThreadCallPointer, Op::CallBuiltinMethodPointer },
    };

    static constexpr Op locals[2][3] = {
        { Op::ScriptLocalFunctionCall, Op::ScriptLocalThreadCall,       Op::ScriptLocalChildThreadCall },
        { Op::ScriptLocalMethodCall,   Op::ScriptLocalMethodThreadCall, Op::ScriptLocalMethodChildThreadCall },
    };

    static constexpr Op fars[2][3] = {
        { Op::ScriptFarFunctionCall, Op::ScriptFarThreadCall,       Op::ScriptFarChildThreadCall },
        { Op::ScriptFarMethodCall,   Op::ScriptFarMethodThreadCall, Op::ScriptFarMethodChildThreadCall },
    };

    if (site.pointer) {
        Emit(pointers[site.method][site.mode], site.call).count = site.mode || format == Format::First ? count : 0;
    } else if (site.target.type == CallType::Builtin) {
        IwBuiltin(site.target.name, count, site.method, site.call);
    } else {
        const bool other = site.target.type == CallType::Far || !Has(Op::ScriptLocalFunctionCall);
        Op         op    = (other ? fars : locals)[site.method][site.mode];

        if (!site.method && site.mode == 0 && !marked)
            op = other ? Op::ScriptFarFunctionCall2 : Op::ScriptLocalFunctionCall2;

        Instruction& ins = Emit(op, site.call);

        ins.text  = site.target.name;
        ins.scope = site.target.scope;
        ins.count = site.mode || format == Format::First ? count : 0;
    }

    if (statement)
        Emit(Op::DecTop, site.call);
}

inline void Emitter::IwCallWith(const IwSite& site, const std::vector<Argument>& plan, VarScope& scope, bool statement)
{
    const bool marked = IwMarked(site, !plan.empty());

    if (marked)
        Emit(Op::PreScriptCall, site.call);

    for (size_t i = plan.size(); i-- > 0;)
        IwArgument(plan[i], scope, site.call);

    if (site.method)
        IwExpression(Child(site.call, 1), scope);

    if (site.pointer)
        IwExpression(Child(site.call, 0), scope);

    IwCallOp(site, (int)plan.size(), marked, statement);
}

inline void Emitter::IwUnpacked(const IwSite& site, const std::vector<Argument>& plan, const std::string& hidden, VarScope& scope, bool statement)
{
    const bool              counted = site.mode != 0 || (!site.pointer && site.target.type == CallType::Builtin) || format == Format::First;
    const bool              marked  = IwMarked(site, true);
    const int               pushes  = NewLabel();
    std::vector<SwitchCase> pushCases((size_t)spreadLimit + 1);
    std::vector<SwitchCase> callCases((size_t)spreadLimit + 1);

    if (marked)
        Emit(Op::PreScriptCall, site.call);

    IwLocal(hidden, scope, site.call);
    Emit(Op::Size, site.call);
    EmitJump(Op::Switch, pushes, site.call);
    Place(pushes);

    const size_t table = function.switches.size();

    Emit(Op::EndSwitch, site.call).value = (int64_t)table;
    function.switches.emplace_back();

    for (int64_t count = spreadLimit; count >= 0; count--) {
        SwitchCase& entry = pushCases[(size_t)count];

        entry.value     = count;
        entry.label     = NewLabel();
        entry.isDefault = count == spreadLimit;

        Place(entry.label);

        if (count)
            IwArgument({ 0, hidden, count - 1 }, scope, site.call);
    }

    function.switches[table] = pushCases;

    for (size_t i = plan.size(); i-- > 0;)
        IwArgument(plan[i], scope, site.call);

    if (site.method)
        IwExpression(Child(site.call, 1), scope);

    if (site.pointer)
        IwExpression(Child(site.call, 0), scope);

    if (!counted) {
        IwCallOp(site, 0, true, statement);
        return;
    }

    const int calls = NewLabel();
    const int end   = NewLabel();

    IwLocal(hidden, scope, site.call);
    Emit(Op::Size, site.call);
    EmitJump(Op::Switch, calls, site.call);
    Place(calls);

    const size_t other = function.switches.size();

    Emit(Op::EndSwitch, site.call).value = (int64_t)other;
    function.switches.emplace_back();

    for (int64_t count = 0; count <= spreadLimit; count++) {
        SwitchCase& entry = callCases[(size_t)count];

        entry.value     = count;
        entry.label     = NewLabel();
        entry.isDefault = count == spreadLimit;

        Place(entry.label);
        IwCallOp(site, (int)plan.size() + (int)count, marked, statement);
        EmitJump(Op::Jump, end, site.call);
    }

    function.switches[other] = callCases;
    Place(end);
}

inline bool Emitter::IwEvent(uint32_t call, VarScope& scope, bool statement)
{
    const std::string_view name   = At(call).token.text;
    const uint32_t         object = Child(call, 1);

    if (!statement || Count(call) < 3) {
        Fail(call, statement ? "'" + Lower(name) + "' needs an event name" : "'" + Lower(name) + "' cannot be used as a value");
        return true;
    }

    const uint32_t event = Child(call, 2);

    if (SameWord(name, "waittill")) {
        IwExpression(event, scope);
        IwExpression(object, scope);
        Emit(Op::WaitTill, call);

        for (size_t i = 3; i < Count(call); i++) {
            const uint32_t output = Child(call, i);

            if (IsSkip(output))
                Emit(Op::SafeSetWaitTillVariableFieldCached, output).value = VariableCreate("_w", scope, output);
            else if (!IsVariableName(output))
                Fail(output, "a waittill output has to be a variable");
            else
                Emit(Op::SafeSetWaitTillVariableFieldCached, output).value = VariableCreate(Text(output), scope, output);
        }

        Emit(Op::ClearParams, call);
    } else if (SameWord(name, "notify")) {
        Emit(Op::VoidCodePos, call);
        IwArguments(call, 3, scope);
        IwExpression(event, scope);
        IwExpression(object, scope);
        Emit(Op::Notify, call);
    } else if (SameWord(name, "endon")) {
        IwExpression(event, scope);
        IwExpression(object, scope);
        Emit(Op::EndOn, call);
    } else {
        IwArguments(call, 3, scope);
        IwExpression(event, scope);
        IwExpression(object, scope);
        Emit(Op::WaitTillMatch, call).count = (int)Count(call) - 3;

        if (Has(Op::WaitTillMatch2))
            Emit(Op::WaitTillMatch2, call);
        Emit(Op::ClearParams, call);
    }

    return true;
}

inline void Emitter::IwCall(uint32_t id, VarScope& scope, bool statement)
{
    const bool     threaded = KindOf(id) == NodeKind::Thread || KindOf(id) == NodeKind::ChildThread;
    const uint32_t call     = threaded ? Child(id, 0) : id;
    IwSite         site;

    site.call    = call;
    site.pointer = KindOf(call) == NodeKind::PointerCall || KindOf(call) == NodeKind::BuiltinCall;

    if (KindOf(call) != NodeKind::Call && !site.pointer) {
        Unavailable(call, NodeName(KindOf(call)));
        return;
    }

    const uint32_t callee  = Child(call, 0);
    const uint32_t last    = Count(call) > 2 ? Child(call, Count(call) - 1) : 0;
    const bool     forward = last && KindOf(last) == NodeKind::Forward;
    const bool     unpack  = last && KindOf(last) == NodeKind::Unpack;
    const int      given   = (int)Count(call) - 2 - (forward || unpack ? 1 : 0);
    const bool     bare    = !site.pointer && !Count(callee) && !threaded;

    site.method = KindOf(Child(call, 1)) != NodeKind::Empty;
    site.mode   = KindOf(id) == NodeKind::Thread ? 1 : KindOf(id) == NodeKind::ChildThread ? 2 : KindOf(call) == NodeKind::BuiltinCall ? 3 : 0;

    if (bare && site.method && IsEventCall(At(call).token.text)) {
        IwEvent(call, scope, statement);
        return;
    }

    if (bare && !site.method && statement && IsSilentCall(At(call).token.text))
        return;

    if (bare && !site.method && statement && IsVm(format) && (SameWord(At(call).token.text, "prof_begin") || SameWord(At(call).token.text, "prof_end")))
        return;

    if (bare && !site.method && statement && !given && !last && SameWord(At(call).token.text, "waitframe") && Has(Op::WaitFrame)) {
        Emit(Op::WaitFrame, call);
        return;
    }

    if (bare && !site.method && given == 1 && !forward && !unpack) {
        const bool defined = SameWord(At(call).token.text, "isdefined") && Has(Op::IsDefined);
        const bool truth   = SameWord(At(call).token.text, "istrue") && Has(Op::IsTrue);

        if (defined || truth) {
            IwExpression(Child(call, 2), scope);
            Emit(defined ? Op::IsDefined : Op::IsTrue, call);

            if (statement)
                Emit(Op::DecTop, call);
            return;
        }
    }

    if (!site.pointer)
        site.target = IwResolve(callee);

    if (!site.pointer && site.target.type == CallType::Builtin && threaded) {
        Fail(call, IsVm(format) ? "'" + site.target.name + "' is not a function of this file or its includes, and a built-in cannot be called with 'thread'" : "a built-in cannot be called with 'thread'");
        return;
    }

    const bool        local     = !site.pointer && site.target.type == CallType::Local && functions.count(site.target.name);
    const Signature   signature = local ? functions[site.target.name] : Signature();
    const std::string hidden    = literals.count(call) ? "_u" + std::to_string(literals[call]) : "";

    std::vector<Argument> plan;

    for (int i = 0; i < given; i++)
        plan.push_back({ Child(call, 2 + (size_t)i) });

    if (forward && !variadic) {
        Fail(last, "'...' can only be forwarded from inside a function that takes '...'");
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
        IwExpression(Child(last, 0), scope);
        IwLocalRef(hidden, scope, true, last);

        for (int64_t i = 0; local && (int)plan.size() < signature.fixed; i++)
            plan.push_back({ 0, hidden, i });

        if (signature.variadic)
            plan.push_back({});

        if (signature.variadic && given < signature.fixed) {
            IwRest(hidden, signature.fixed - given, scope, last);
            plan.push_back({ 0, "_r" + hidden.substr(2) });
        } else if (signature.variadic) {
            plan.push_back({ 0, hidden });
        }
    } else if (signature.variadic && given > signature.fixed) {
        Argument packed;

        packed.list  = true;
        packed.local = literals.count(call) ? "_l" + std::to_string(literals[call]) : "";

        for (int i = signature.fixed; i < given; i++)
            packed.items.push_back(plan[(size_t)i].node);

        plan.resize((size_t)signature.fixed);
        plan.push_back({});
        plan.push_back(packed);
    }

    if (unpack && !local)
        IwUnpacked(site, plan, hidden, scope, statement);
    else
        IwCallWith(site, plan, scope, statement);
}
