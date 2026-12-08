#pragma once

struct IwLayout {
    bool     known       = false;
    bool     big         = false;
    bool     wideStrings = false;
    bool     wideTokens  = false;
    int      shift       = 10;
    uint32_t strings     = 0;
    bool     hashed      = false;
};

inline IwLayout GetIwLayout(Codename c, Platform p)
{
    const GscTitle* const title = GscFindTitle(c, p, g_mode);

    if (!title || !title->iw.known)
        return {};

    return { true, title->iw.big, title->iw.wideStrings, title->iw.wideTokens, title->iw.shift, title->iw.strings, title->iw.hashed };
}

enum class IwForm : uint8_t {
    None,
    U8,
    Count,
    U16,
    I32,
    F32,
    Vector,
    String,
    Animation,
    AnimTree,
    Field,
    Builtin,
    BuiltinArgs,
    Local,
    LocalThread,
    Far,
    FarThread,
    JumpShort,
    JumpBack,
    JumpLong,
    Switch,
    EndSwitch,
    Params,
    U32,
    I64,
    Hash64,
    Hash32,
    U40,
    Unknown
};

inline constexpr IwForm IwFormOf(Op op)
{
    switch (op) {
    case Op::GetByte:
    case Op::GetNegByte:
    case Op::ClearLocalVariableFieldCached:
    case Op::SetLocalVariableFieldCached:
    case Op::RemoveLocalVariables:
    case Op::EvalLocalVariableRefCached:
    case Op::EvalLocalArrayRefCached:
    case Op::SafeSetVariableFieldCached:
    case Op::EvalLocalVariableCached:
    case Op::SafeSetWaitTillVariableFieldCached:
    case Op::EvalLocalVariableObjectCached:
    case Op::EvalLocalArrayCached:
    case Op::CreateLocalVariable:
    case Op::EvalNewLocalArrayRefCached0:
    case Op::SafeCreateVariableFieldCached:
    case Op::SetNewLocalVariableFieldCached0:
    case Op::CreateLocalVariablePrecompiled:
    case Op::EvalNewLocalArrayRefCached0Precompiled:
    case Op::SafeCreateVariableFieldCachedPrecompiled:
    case Op::SetNewLocalVariableFieldCached0Precompiled:
    case Op::ProfEnd:
        return IwForm::U8;

    case Op::WaitTillMatch:
    case Op::CallBuiltinPointer:
    case Op::CallBuiltinMethodPointer:
    case Op::ScriptThreadCallPointer:
    case Op::ScriptChildThreadCallPointer:
    case Op::ScriptMethodThreadCallPointer:
    case Op::ScriptMethodChildThreadCallPointer:
        return IwForm::Count;

    case Op::GetUnsignedShort:
    case Op::GetNegUnsignedShort:
        return IwForm::U16;

    case Op::GetUnsignedInt:
    case Op::GetNegUnsignedInt:
        return IwForm::U32;

    case Op::GetStatHash:
    case Op::GetEnumHash:
    case Op::GetDvarHash:
        return IwForm::Hash64;

    case Op::GetInteger64:
    case Op::Unknown166:
        return IwForm::I64;

    case Op::ProfBegin: return IwForm::U40;
    case Op::GetTagHash:  return IwForm::Hash32;
    case Op::GetInteger:   return IwForm::I32;
    case Op::GetFloat:     return IwForm::F32;
    case Op::GetVector:    return IwForm::Vector;
    case Op::GetString:
    case Op::GetIString:   return IwForm::String;
    case Op::GetAnimation: return IwForm::Animation;
    case Op::GetAnimTree:  return IwForm::AnimTree;

    case Op::EvalSelfFieldVariable:
    case Op::SetLevelFieldVariableField:
    case Op::ClearFieldVariable:
    case Op::EvalFieldVariable:
    case Op::EvalFieldVariableRef:
    case Op::EvalLevelFieldVariable:
    case Op::SetAnimFieldVariableField:
    case Op::SetSelfFieldVariableField:
    case Op::EvalAnimFieldVariableRef:
    case Op::EvalLevelFieldVariableRef:
    case Op::EvalAnimFieldVariable:
    case Op::EvalSelfFieldVariableRef:
        return IwForm::Field;

    case Op::CallBuiltin:
    case Op::CallBuiltinMethod:
        return IwForm::BuiltinArgs;

    case Op::GetBuiltinFunction:
    case Op::GetBuiltinMethod:
    case Op::CallBuiltin0:
    case Op::CallBuiltin1:
    case Op::CallBuiltin2:
    case Op::CallBuiltin3:
    case Op::CallBuiltin4:
    case Op::CallBuiltin5:
    case Op::CallBuiltinMethod0:
    case Op::CallBuiltinMethod1:
    case Op::CallBuiltinMethod2:
    case Op::CallBuiltinMethod3:
    case Op::CallBuiltinMethod4:
    case Op::CallBuiltinMethod5:
        return IwForm::Builtin;

    case Op::GetLocalFunction:
    case Op::ScriptLocalFunctionCall:
    case Op::ScriptLocalFunctionCall2:
    case Op::ScriptLocalMethodCall:
        return IwForm::Local;

    case Op::ScriptLocalThreadCall:
    case Op::ScriptLocalChildThreadCall:
    case Op::ScriptLocalMethodThreadCall:
    case Op::ScriptLocalMethodChildThreadCall:
        return IwForm::LocalThread;

    case Op::GetFarFunction:
    case Op::ScriptFarFunctionCall:
    case Op::ScriptFarFunctionCall2:
    case Op::ScriptFarMethodCall:
        return IwForm::Far;

    case Op::ScriptFarThreadCall:
    case Op::ScriptFarChildThreadCall:
    case Op::ScriptFarMethodThreadCall:
    case Op::ScriptFarMethodChildThreadCall:
        return IwForm::FarThread;

    case Op::JumpOnFalse:
    case Op::JumpOnTrue:
    case Op::JumpOnFalseExpr:
    case Op::JumpOnTrueExpr:
        return IwForm::JumpShort;

    case Op::JumpBack:  return IwForm::JumpBack;
    case Op::Jump:      return IwForm::JumpLong;
    case Op::Switch:       return IwForm::Switch;
    case Op::EndSwitch:    return IwForm::EndSwitch;
    case Op::FormalParams:
    case Op::FormalParamsPrecompiled:
        return IwForm::Params;

    case Op::Nop:
    case Op::Abort:
    case Op::Object:
    case Op::ThreadObject:
    case Op::EvalLocalVariable:
    case Op::EvalLocalVariableRef:
    case Op::Breakpoint:
    case Op::AssignmentBreakpoint:
    case Op::ManualAndAssignmentBreakpoint:
    case Op::NativeGetLocalFunction:
    case Op::NativeLocalFunctionCall:
    case Op::NativeLocalFunctionCall2:
    case Op::NativeLocalMethodCall:
    case Op::NativeLocalFunctionThreadCall:
    case Op::NativeLocalMethodThreadCall:
    case Op::NativeLocalFunctionChildThreadCall:
    case Op::NativeLocalMethodChildThreadCall:
    case Op::NativeGetFarFunction:
    case Op::NativeFarFunctionCall:
    case Op::NativeFarFunctionCall2:
    case Op::NativeFarMethodCall:
    case Op::NativeFarFunctionThreadCall:
    case Op::NativeFarMethodThreadCall:
    case Op::NativeFarFunctionChildThreadCall:
    case Op::NativeFarMethodChildThreadCall:
    case Op::Unknown139:
    case Op::Unknown140:
    case Op::Unknown141:
    case Op::Unknown142:
    case Op::Unknown143:
    case Op::Unknown144:
        return IwForm::Unknown;

    default:
        return IwForm::None;
    }
}

inline constexpr Operands IwOperandsOf(Op op)
{
    switch (IwFormOf(op)) {
    case IwForm::U8:
    case IwForm::U16:
    case IwForm::I32:
    case IwForm::U32:
    case IwForm::I64:
    case IwForm::U40:
        return Operands::Value;

    case IwForm::Hash64:
    case IwForm::Hash32:
        return Operands::Text;

    case IwForm::F32:
    case IwForm::Vector:
    case IwForm::String:
    case IwForm::AnimTree:
    case IwForm::Field:
        return Operands::Text;

    case IwForm::Count:
        return Operands::Count;

    case IwForm::Animation:
        return Operands::Animation;

    case IwForm::Builtin:
    case IwForm::BuiltinArgs:
    case IwForm::Local:
    case IwForm::LocalThread:
    case IwForm::Far:
    case IwForm::FarThread:
        return Operands::Import;

    case IwForm::JumpShort:
    case IwForm::JumpBack:
    case IwForm::JumpLong:
    case IwForm::Switch:
        return Operands::Label;

    case IwForm::EndSwitch:
        return Operands::Cases;

    case IwForm::Params:
        return Operands::Names;

    default:
        return Operands::None;
    }
}

inline constexpr bool IsVariableMaker(Op op)
{
    switch (op) {
    case Op::CreateLocalVariable:
    case Op::EvalNewLocalArrayRefCached0:
    case Op::SafeCreateVariableFieldCached:
    case Op::SetNewLocalVariableFieldCached0:
    case Op::CreateLocalVariablePrecompiled:
    case Op::EvalNewLocalArrayRefCached0Precompiled:
    case Op::SafeCreateVariableFieldCachedPrecompiled:
    case Op::SetNewLocalVariableFieldCached0Precompiled:
        return true;

    default:
        return false;
    }
}

inline Format FormatOf(Codename c, Platform p)
{
    const IwLayout layout = GetIwLayout(c, p);
    const VmLayout old    = GetVmLayout(c, p);

    if (old.known)
        return old.first ? Format::First : Format::Vm;

    if (c == Codename::T7)
        return Format::T7;

    return !layout.known ? Format::T6 : layout.hashed ? Format::Hash : Format::IW;
}

inline constexpr Operands OperandsFor(Format format, Op op)
{
    if (format == Format::Hash && IsVariableMaker(op))
        return Operands::Text;

    if (IsVm(format))
        return VmOperandsOf(op, format == Format::First);

    if (format == Format::T7)
        return T7OperandsOf(op);

    return IsIw(format) ? IwOperandsOf(op) : OperandsOf(op);
}

inline constexpr bool IsBuiltinMethod(Op op)
{
    return op == Op::GetBuiltinMethod || op == Op::CallBuiltinMethod || (op >= Op::CallBuiltinMethod0 && op <= Op::CallBuiltinMethod5);
}

inline constexpr const char*      g_tokenPrefix = "_id_";
inline constexpr std::string_view g_builtinMark = "#xS";

inline constexpr const char* BuiltinPrefix(Op op)
{
    return IsBuiltinMethod(op) ? "_meth_" : "_func_";
}

inline const NameList& BuiltinList(const NameSet& names, Op op)
{
    return IsBuiltinMethod(op) ? names.methods : names.functions;
}

struct HashForm {
    std::string_view prefix;
    Op               op;
};

inline constexpr HashForm g_hashForms[] = {
    { "#d", Op::GetDvarHash },
    { "#s", Op::GetStatHash },
    { "#e", Op::GetEnumHash },
    { "#t", Op::GetTagHash },
    { "@",  Op::GetDvarHash },
    { "%",  Op::GetEnumHash },
    { "t",  Op::GetTagHash },
};

inline constexpr Op HashFormOf(std::string_view prefix)
{
    for (const HashForm& form : g_hashForms)
        if (form.prefix == prefix)
            return form.op;

    return Op::Count;
}

inline constexpr std::string_view HashFormPrefix(Op op)
{
    for (const HashForm& form : g_hashForms)
        if (form.op == op)
            return form.prefix;

    return {};
}

inline uint64_t HashFormValue(Op op, const std::string& name)
{
    const size_t width = op == Op::GetTagHash ? 8 : 16;

    if (name.size() == 4 + width && name.compare(0, 4, g_tokenPrefix) == 0 && name.find_first_not_of("0123456789abcdefABCDEF", 4) == std::string::npos)
        return strtoull(name.c_str() + 4, nullptr, 16);

    switch (op) {
    case Op::GetDvarHash: return HashDvar(name);
    case Op::GetStatHash: return HashStat(name);
    case Op::GetEnumHash: return HashText(name, true);
    default:              return HashTag(name);
    }
}

inline std::string HashFormText(Op op, const std::string& name)
{
    return NumberedName("", HashFormValue(op, name), op == Op::GetTagHash ? 8 : 16);
}

inline std::string HashFormName(const NameSet& names, Op op, uint64_t value)
{
    const NameList&  list  = op == Op::GetDvarHash ? names.dvars : op == Op::GetStatHash ? names.stats : op == Op::GetEnumHash ? names.enums : names.tags;
    const NameTable& table = TableOf(list);
    const auto       found = table.names.find(value);

    return found != table.names.end() && HashFormValue(op, found->second) == value ? found->second : "";
}

inline std::string ShownString(const std::string& raw)
{
    if (raw.empty() || ((uint8_t)raw[0] & 0xC0) != 0x80)
        return raw;

    std::string text = "_encstr_";
    char        hex[4];

    for (const char c : raw) {
        snprintf(hex, sizeof(hex), "%02X", (uint8_t)c);
        text += hex;
    }

    return text;
}

inline std::string StoredString(const std::string& text)
{
    if (text.compare(0, 8, "_encstr_") != 0 || text.size() % 2)
        return text;

    std::string raw;

    for (size_t i = 8; i + 1 < text.size(); i += 2)
        raw += (char)strtoul(text.substr(i, 2).c_str(), nullptr, 16);

    return raw;
}
