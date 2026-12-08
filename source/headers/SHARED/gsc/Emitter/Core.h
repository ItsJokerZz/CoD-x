#pragma once

struct OperatorOp {
    TokenKind kind;
    Op        op;
};

inline constexpr OperatorOp g_operatorOps[] = {
    { TokenKind::Pipe,             Op::BitOr },
    { TokenKind::Caret,            Op::BitExOr },
    { TokenKind::Ampersand,        Op::BitAnd },
    { TokenKind::Equal,            Op::Equality },
    { TokenKind::NotEqual,         Op::Inequality },
    { TokenKind::StrictEqual,      Op::SuperEqual },
    { TokenKind::StrictNotEqual,   Op::SuperNotEqual },
    { TokenKind::Less,             Op::Less },
    { TokenKind::Greater,          Op::Greater },
    { TokenKind::LessEqual,        Op::LessEqual },
    { TokenKind::GreaterEqual,     Op::GreaterEqual },
    { TokenKind::ShiftLeft,        Op::ShiftLeft },
    { TokenKind::ShiftRight,       Op::ShiftRight },
    { TokenKind::Plus,             Op::Plus },
    { TokenKind::Minus,            Op::Minus },
    { TokenKind::Star,             Op::Multiply },
    { TokenKind::Slash,            Op::Divide },
    { TokenKind::Percent,          Op::Mod },
    { TokenKind::OrAssign,         Op::BitOr },
    { TokenKind::XorAssign,        Op::BitExOr },
    { TokenKind::AndAssign,        Op::BitAnd },
    { TokenKind::ShiftLeftAssign,  Op::ShiftLeft },
    { TokenKind::ShiftRightAssign, Op::ShiftRight },
    { TokenKind::PlusAssign,       Op::Plus },
    { TokenKind::MinusAssign,      Op::Minus },
    { TokenKind::StarAssign,       Op::Multiply },
    { TokenKind::SlashAssign,      Op::Divide },
    { TokenKind::PercentAssign,    Op::Mod },
};

struct OpCall {
    std::string_view name;
    Op               op;
    size_t           args;
};

inline constexpr OpCall g_opCalls[] = {
    { "isdefined",          Op::IsDefined,          1 },
    { "vectorscale",        Op::VectorScale,        2 },
    { "anglestoup",         Op::AnglesToUp,         1 },
    { "anglestoright",      Op::AnglesToRight,      1 },
    { "anglestoforward",    Op::AnglesToForward,    1 },
    { "angleclamp180",      Op::AngleClamp180,      1 },
    { "vectortoangles",     Op::VectorToAngles,     1 },
    { "abs",                Op::Abs,                1 },
    { "gettime",            Op::GetTime,            0 },
    { "getdvar",            Op::GetDvar,            1 },
    { "getdvarint",         Op::GetDvarInt,         1 },
    { "getdvarfloat",       Op::GetDvarFloat,       1 },
    { "getdvarvector",      Op::GetDvarVector,      1 },
    { "getdvarcolorred",    Op::GetDvarColorRed,    1 },
    { "getdvarcolorgreen",  Op::GetDvarColorGreen,  1 },
    { "getdvarcolorblue",   Op::GetDvarColorBlue,   1 },
    { "getdvarcoloralpha",  Op::GetDvarColorAlpha,  1 },
    { "getfirstarraykey",   Op::FirstArrayKey,      1 },
    { "getnextarraykey",    Op::NextArrayKey,       2 },
};

enum class ForeachStyle : uint8_t {
    KeyOps,
    KeyCalls,
    KeyList,
    Indexed
};

inline constexpr ForeachStyle GetForeachStyle(Codename c)
{
    switch (c) {
    case Codename::COD1:
    case Codename::CODUO:
    case Codename::COD2:
        return ForeachStyle::Indexed;

    case Codename::IW3:
    case Codename::T4:
    case Codename::QOS:
    case Codename::T5:
        return ForeachStyle::KeyList;

    case Codename::T6:
    case Codename::T7:
    case Codename::T8:
    case Codename::T9:
    case Codename::T10:
        return ForeachStyle::KeyOps;

    default:
        return ForeachStyle::KeyCalls;
    }
}

inline constexpr Op LocalCall(Op op)
{
    switch (op) {
    case Op::GetFarFunction:                 return Op::GetLocalFunction;
    case Op::ScriptFarFunctionCall2:         return Op::ScriptLocalFunctionCall2;
    case Op::ScriptFarFunctionCall:          return Op::ScriptLocalFunctionCall;
    case Op::ScriptFarMethodCall:            return Op::ScriptLocalMethodCall;
    case Op::ScriptFarThreadCall:            return Op::ScriptLocalThreadCall;
    case Op::ScriptFarChildThreadCall:       return Op::ScriptLocalChildThreadCall;
    case Op::ScriptFarMethodThreadCall:      return Op::ScriptLocalMethodThreadCall;
    case Op::ScriptFarMethodChildThreadCall: return Op::ScriptLocalMethodChildThreadCall;
    default:                                 return op;
    }
}

inline constexpr Op PlainCall(Op op)
{
    switch (op) {
    case Op::GetLocalFunction:                   return Op::GetFunction;
    case Op::ScriptLocalFunctionCall2:           return Op::ScriptFunctionCall2;
    case Op::ScriptLocalFunctionCall:            return Op::ScriptFunctionCall;
    case Op::ScriptLocalMethodCall:              return Op::ScriptMethodCall;
    case Op::ScriptLocalThreadCall:
    case Op::ScriptLocalChildThreadCall:         return Op::ScriptThreadCall;
    case Op::ScriptLocalMethodThreadCall:
    case Op::ScriptLocalMethodChildThreadCall:   return Op::ScriptMethodThreadCall;
    case Op::ScriptChildThreadCallPointer:       return Op::ScriptThreadCallPointer;
    case Op::ScriptMethodChildThreadCallPointer: return Op::ScriptMethodThreadCallPointer;
    default:                                     return op;
    }
}

inline constexpr const char* OpSyntax(Op op)
{
    switch (op) {
    case Op::GetThisThread:            return "thisthread";
    case Op::WaitTillFrameEnd:         return "waittillframeend";
    case Op::GetBuiltinFunction:
    case Op::GetBuiltinMethod:
    case Op::CallBuiltinPointer:
    case Op::CallBuiltinMethodPointer: return "a built-in used through a function pointer";
    default:                           return OpName(op);
    }
}

inline constexpr bool IsLocalOp(Op op)
{
    switch (op) {
    case Op::EvalLocalVariableCached0:
    case Op::EvalLocalVariableCached1:
    case Op::EvalLocalVariableCached2:
    case Op::EvalLocalVariableCached3:
    case Op::EvalLocalVariableCached4:
    case Op::EvalLocalVariableCached5:
    case Op::EvalLocalVariableCached:
    case Op::EvalLocalVariableRefCached0:
    case Op::EvalLocalVariableRefCached:
    case Op::SetLocalVariableFieldCached0:
    case Op::SetLocalVariableFieldCached:
    case Op::EvalLocalArrayCached:
    case Op::EvalLocalArrayRefCached0:
    case Op::EvalLocalArrayRefCached:
    case Op::SafeCreateVariableFieldCached:
    case Op::SafeSetWaitTillVariableFieldCached:
    case Op::EvalLocalVariableObjectCached:
        return true;

    default:
        return false;
    }
}

struct LoopScope {
    int                    breakLabel    = -1;
    int                    continueLabel = -1;
    bool                   loop          = true;
    VarScope*              body          = nullptr;
    std::vector<VarScope*> breaks;
    std::vector<VarScope*> continues;
};

inline constexpr std::string_view g_reservedNames[] = { "self", "level", "game", "anim", "undefined", "true", "false" };

inline constexpr bool IsReservedName(std::string_view text)
{
    for (const std::string_view name : g_reservedNames)
        if (SameWord(text, name))
            return true;

    return false;
}

inline std::string Lower(std::string_view text)
{
    std::string out(text);

    for (char& c : out)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + ('a' - 'A'));

    return out;
}

inline std::string HashedName(const std::string& name)
{
    char     text[16];
    uint32_t hash = 5381;

    if (name.size() == 12 && Lower(name).substr(0, 4) == "_id_")
        hash = (uint32_t)strtoul(name.c_str() + 4, nullptr, 16);
    else
        for (const char c : Lower(name))
            hash = hash * 33 + (uint8_t)c;

    snprintf(text, sizeof(text), "%08x", hash);
    return text;
}

inline int64_t IntegerValue(std::string_view text)
{
    const std::string digits(text);
    const bool        prefixed = digits.size() > 2 && digits[0] == '0';

    if (prefixed && (digits[1] == 'x' || digits[1] == 'X'))
        return (int64_t)strtoull(digits.c_str() + 2, nullptr, 16);
    if (prefixed && (digits[1] == 'b' || digits[1] == 'B'))
        return (int64_t)strtoull(digits.c_str() + 2, nullptr, 2);

    return (int64_t)strtoull(digits.c_str(), nullptr, 10);
}

inline std::string StringValue(std::string_view text)
{
    const size_t open = text.find('"');
    std::string  out;

    if (open == std::string_view::npos || text.size() < open + 2)
        return out;

    for (size_t i = open + 1; i + 1 < text.size(); i++) {
        if (text[i] != '\\' || i + 2 >= text.size()) {
            out += text[i];
            continue;
        }

        const char c = text[++i];
        out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
    }

    return out;
}

inline std::string SegmentValue(std::string_view text)
{
    std::string out;

    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];

        if (c == '\\' && i + 1 < text.size()) {
            c = text[++i];
            c = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
        } else if ((c == '{' || c == '}') && i + 1 < text.size() && text[i + 1] == c) {
            i++;
        }

        out += c;
    }

    return out;
}

inline constexpr Op OperatorToOp(TokenKind kind)
{
    for (const OperatorOp& entry : g_operatorOps)
        if (entry.kind == kind)
            return entry.op;

    return Op::Count;
}

inline constexpr std::string_view g_eventCalls[] = { "waittill", "notify", "endon", "waittillmatch" };

inline constexpr int g_maxLocals = 64;

inline constexpr bool IsSpecialCall(std::string_view name)
{
    for (const std::string_view event : g_eventCalls)
        if (SameWord(name, event))
            return true;

    for (const OpCall& entry : g_opCalls)
        if (SameWord(name, entry.name))
            return true;

    return false;
}

struct Signature {
    int  fixed    = 0;
    bool variadic = false;
};

struct Argument {
    uint32_t              node  = 0;
    std::string           local;
    int64_t               index = -1;
    std::vector<uint32_t> items;
    bool                  list  = false;
};

struct CallTarget {
    bool        pointer = false;
    bool        bare    = false;
    bool        renamed = false;
    std::string scope;
    std::string name;
};

enum class CallType : uint8_t {
    Local,
    Far,
    Builtin
};

struct IwTarget {
    CallType    type = CallType::Local;
    std::string scope;
    std::string name;
};

inline constexpr bool IsEventCall(std::string_view name)
{
    for (const std::string_view event : g_eventCalls)
        if (SameWord(name, event))
            return true;

    return false;
}

inline Ast  ParseScript(std::string_view source, const std::vector<std::string>& symbols);
inline Code Read(const Binary& binary, Codename title, Platform platform);

struct IwSite {
    uint32_t call    = 0;
    int      mode    = 0;
    bool     method  = false;
    bool     pointer = false;
    IwTarget target;
};

struct Emitter {
    const Ast&                         ast;
    Code&                              code;
    Codename                           title;
    Platform                           platform;
    ForeachStyle                       foreachStyle = ForeachStyle::KeyOps;
    CodeFunction                       function;
    std::vector<LoopScope>             scopes;
    std::map<uint32_t, int>            loops;
    std::map<std::string, uint32_t>    constants;
    std::map<std::string, std::string> aliases;
    std::map<std::string, uint32_t>    defines;
    std::map<std::string, Signature>   functions;
    std::map<std::string, std::string> overrides;
    std::map<std::string, std::string> fieldRedirects;
    std::map<std::string, CallTarget>  callRedirects;
    std::map<uint32_t, int>            literals;

    std::map<std::string, std::map<std::string, int64_t>> enums;

    std::string                        animtree;
    std::string                        space;
    std::string                        touched;
    int                                loopCount = 0;
    int                                literalCount = 0;
    int                                expanding = 0;
    int                                spreadLimit = g_maxLocals;
    int                                depth     = 0;
    bool                               developer = false;
    bool                               returned  = false;
    bool                               variadic  = false;

    Format                             format      = Format::T6;
    std::map<uint32_t, VarScope>       blocks;
    std::map<uint32_t, VarScope>       steps;
    std::vector<VarScope*>             breaks;
    std::vector<VarScope*>             continues;
    std::vector<IncludedFile>          included;
    std::vector<std::string>           blind;
    std::deque<VarScope>               snapshots;
    std::map<uint32_t, int>            temps;
    bool                               animLoaded  = false;

    const Node& At(uint32_t id) const
    {
        return ast.nodes[id];
    }

    NodeKind KindOf(uint32_t id) const
    {
        return ast.nodes[id].kind;
    }

    uint32_t Child(uint32_t id, size_t index) const
    {
        return ast.nodes[id].children[index];
    }

    size_t Count(uint32_t id) const
    {
        return ast.nodes[id].children.size();
    }

    std::string Text(uint32_t id) const
    {
        return Lower(ast.nodes[id].token.text);
    }

    bool IsWord(uint32_t id, std::string_view word) const
    {
        return KindOf(id) == NodeKind::Name && SameWord(At(id).token.text, word);
    }

    bool Has(Op op) const
    {
        return OpId(title, platform, op, g_mode) >= 0;
    }

    bool Hashed() const
    {
        return format == Format::Hash;
    }

    bool Named() const
    {
        return GetNames(title, platform).functions.count != 0;
    }

    std::string HiddenName(uint32_t node, const char* prefix, int offset = 0)
    {
        return Hashed() ? "_temp_" + std::to_string(temps[node] + offset) : prefix + std::to_string(loops[node]);
    }

    void Fail(uint32_t id, const std::string& message)
    {
        code.errors.push_back({ At(id).token.line, At(id).token.column, message });
    }

    void Unavailable(uint32_t id, const char* what)
    {
        Fail(id, std::string(what) + " is not available in " + g_titles[(size_t)title].tag);
    }

    Instruction& Emit(Op op, uint32_t id)
    {
        function.code.push_back({ op, At(id).token.line });

        if (format == Format::First && IsLocalOp(op))
            function.code.back().text = touched;

        return function.code.back();
    }

    void EmitJump(Op op, int label, uint32_t id)
    {
        Emit(op, id).label = label;
    }

    int NewLabel()
    {
        function.labels.push_back(-1);
        return (int)function.labels.size() - 1;
    }

    void Place(int label)
    {
        function.labels[label] = (int)function.code.size();
    }

    void     Register(const std::string& name);
    int      LocalIndex(const std::string& name) const;
    void     CollectTarget(uint32_t id);
    void     CollectLocals(uint32_t id);
    void     CollectLiterals(uint32_t id);
    void     EmitLocal(const std::string& name, uint32_t id);
    void     EmitLocalRef(const std::string& name, uint32_t id, bool set);

    void     EmitFile();
    void     EmitInclude(uint32_t id);
    void     EmitFunction(uint32_t id);
    void     EmitClass(uint32_t id);
    void     EmitNew(uint32_t id, bool statement);
    void     EmitClassCall(uint32_t call, bool thread, bool statement);
    void     EmitItems(uint32_t id);
    void     CollectGlobals(uint32_t id);

    void     EmitStatement(uint32_t id);
    void     EmitBody(uint32_t id);
    void     EmitLeave(uint32_t id, bool leave);
    void     EmitDevBlock(uint32_t id);
    void     EmitIf(uint32_t id);
    void     EmitWhile(uint32_t id);
    void     EmitDoWhile(uint32_t id);
    void     EmitFor(uint32_t id);
    void     EmitForeach(uint32_t id);
    void     EmitTreyarchForeach(uint32_t id);
    void     EmitSwitch(uint32_t id);
    void     EmitAssign(uint32_t id);
    void     EmitTuple(uint32_t id);
    void     EmitClear(uint32_t id);
    void     EmitJumpUnless(uint32_t condition, int label);
    void     EmitJumpIf(uint32_t condition, int label);
    bool     IsAlwaysTrue(uint32_t condition);

    void     EmitExpression(uint32_t id);
    void     EmitBinary(uint32_t id);
    void     EmitUnary(uint32_t id);
    void     EmitName(uint32_t id);
    void     EmitDefine(const std::string& name);
    void     EmitInteger(uint32_t id, bool negative);
    void     EmitNumber(int64_t value, uint32_t id);
    void     EmitField(uint32_t id);
    void     EmitArray(uint32_t id);
    void     EmitInterpolated(uint32_t id);
    bool     EnumValue(uint32_t id, int64_t& value);
    void     EmitString(uint32_t id);
    void     EmitVector(uint32_t id);
    void     EmitObject(uint32_t id);
    void     EmitRef(uint32_t id, bool set);

    void     EmitCall(uint32_t id, bool statement);
    void     EmitCallWith(uint32_t call, bool thread, bool statement, const CallTarget& target, const std::vector<Argument>& plan);
    void     EmitCallObject(uint32_t call, const CallTarget& target);
    void     EmitCallOp(uint32_t call, bool thread, bool statement, const CallTarget& target, int count);
    void     EmitUnpackedCall(uint32_t call, bool thread, bool statement, const CallTarget& target, const std::vector<Argument>& plan, const std::string& hidden);
    void     EmitVarargEntry(uint32_t id);
    void     EmitArgument(const Argument& argument, uint32_t id);
    void     EmitRest(const std::string& hidden, int64_t used, uint32_t id);
    void     UsePath(const std::string& path);
    bool     EmitEvent(uint32_t call, bool statement);
    bool     EmitOpCall(uint32_t call);
    void     EmitArguments(uint32_t call, size_t first);
    void     BeginCall(uint32_t id);
    void     EndCall(const char* name, int count, uint32_t id);
    void     EmitIsDefined(const std::string& name, uint32_t id);

    std::string ResolveScope(uint32_t callee);
    std::string FieldName(uint32_t id);
    bool        CompactField(uint32_t id, bool ref);
    std::string LocalTarget(uint32_t call);
    CallTarget  ResolveTarget(uint32_t callee);

    void     VariableRegister(const std::string& name, VarScope& scope);
    bool     VariableInitialized(const std::string& name, const VarScope& scope) const;
    int      VariableInitialize(const std::string& name, VarScope& scope, uint32_t id);
    int      VariableCreate(const std::string& name, VarScope& scope, uint32_t id);
    int      VariableAccess(const std::string& name, const VarScope& scope, uint32_t id);
    bool     IsVariableName(uint32_t id) const;
    bool     IsSkip(uint32_t id) const;
    bool     ConstantCondition(uint32_t condition, bool report);
    void     ProcessTarget(uint32_t id, VarScope& scope);
    void     ProcessStatement(uint32_t id, VarScope& scope);
    void     ProcessIf(uint32_t id, VarScope& scope);
    void     ProcessIfElse(uint32_t id, VarScope& scope);
    void     ProcessLoop(uint32_t id, uint32_t condition, uint32_t statement, VarScope& scope);
    void     ProcessFor(uint32_t id, VarScope& scope);
    void     ProcessForeach(uint32_t id, VarScope& scope);
    void     ProcessSwitch(uint32_t id, VarScope& scope);

    void     IwFile();
    void     IwItems(uint32_t id);
    void     IwNumberTemps(uint32_t id, int& next);
    void     IwFunction(uint32_t id);
    void     IwRemove(const VarScope& scope, uint32_t id);
    void     IwCreate(VarScope& scope, uint32_t id);
    void     IwJumpUnless(uint32_t condition, int label, VarScope& scope);
    void     IwStatement(uint32_t id, VarScope& scope, bool last);
    void     IwIf(uint32_t id, VarScope& scope, bool last);
    void     IwIfElse(uint32_t id, VarScope& scope, bool last);
    void     IwWhile(uint32_t id, VarScope& scope);
    void     IwDoWhile(uint32_t id, VarScope& scope);
    void     IwFor(uint32_t id, VarScope& scope);
    void     IwForeach(uint32_t id, VarScope& scope);
    void     IwFirst();
    void     IwSwitch(uint32_t id, VarScope& scope);
    void     IwLeave(uint32_t id, VarScope& scope, bool leave);
    void     IwEnter(int breakLabel, int continueLabel, bool loop, VarScope* body);
    void     IwExit();
    void     IwHidden(uint32_t id, std::vector<std::string>& names);
    void     IwKeyed(uint32_t id, VarScope& scope);
    void     IwAssign(uint32_t id, VarScope& scope);
    void     IwTuple(uint32_t id, VarScope& scope);
    void     IwClear(uint32_t id, VarScope& scope);

    void     IwLocal(const std::string& name, VarScope& scope, uint32_t id);
    void     IwLocalRef(const std::string& name, VarScope& scope, bool set, uint32_t id);
    void     IwClearLocal(const std::string& name, VarScope& scope, uint32_t id);
    void     IwExpression(uint32_t id, VarScope& scope);
    void     IwBinary(uint32_t id, VarScope& scope);
    void     IwUnary(uint32_t id, VarScope& scope);
    void     IwName(uint32_t id, VarScope& scope);
    void     IwIndex(uint32_t id, VarScope& scope);
    void     IwField(uint32_t id, VarScope& scope);
    void     IwObject(uint32_t id, VarScope& scope);
    void     IwVector(uint32_t id, VarScope& scope);
    void     IwRef(uint32_t id, VarScope& scope, bool set);

    bool     IsBuiltin(const std::string& name, bool method) const;
    bool     LoadIncluded(IncludedFile& file);
    void     IwIncludes(uint32_t id);
    void     IwBuiltin(const std::string& name, int count, bool method, uint32_t id);
    void     IwIsDefined(uint32_t id);
    void     IwReference(uint32_t id);
    void     IwArguments(uint32_t call, size_t first, VarScope& scope);
    void     IwArgument(const Argument& argument, VarScope& scope, uint32_t id);
    void     IwElementRef(const std::string& name, VarScope& scope, uint32_t id);
    void     IwPrepare(uint32_t id, int extras, std::vector<std::string>& hidden);
    void     IwVarargEntry(uint32_t id, VarScope& scope);
    void     IwRest(const std::string& hidden, int64_t used, VarScope& scope, uint32_t id);
    bool     IwMarked(const IwSite& site, bool filled) const;
    void     IwCallOp(const IwSite& site, int count, bool marked, bool statement);
    void     IwCallWith(const IwSite& site, const std::vector<Argument>& plan, VarScope& scope, bool statement);
    void     IwUnpacked(const IwSite& site, const std::vector<Argument>& plan, const std::string& hidden, VarScope& scope, bool statement);
    bool     IwEvent(uint32_t call, VarScope& scope, bool statement);
    void     IwCall(uint32_t id, VarScope& scope, bool statement);
    IwTarget IwResolve(uint32_t callee);
};
