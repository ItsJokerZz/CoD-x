#pragma once

enum class VmAlign : uint8_t {
    None,
    Strict,
    Line
};

struct VmLayout {
    bool    known   = false;
    bool    big     = false;
    VmAlign align   = VmAlign::None;
    int     pointer = 4;
    int     integer = 4;
    int     counts  = 4;
    bool    first   = false;
    int     reach   = 4;
};

inline VmLayout GetVmLayout(Codename c, Platform p)
{
    const GscTitle* const title = GscFindTitle(c, p, g_mode);

    if (!title || !title->vm.known)
        return {};

    return { true, title->vm.big, (VmAlign)title->vm.align, title->vm.pointer, title->vm.integer, title->vm.counts, title->vm.first, title->vm.reach };
}

inline constexpr size_t g_vmLine = 32;

inline constexpr size_t VmPad(VmAlign align, size_t pos, int size, bool whole = false)
{
    if (align == VmAlign::None || size < 2)
        return 0;

    const size_t unit = size >= 4 ? 4 : 2;
    const size_t gap  = (unit - pos % unit) % unit;

    if (align == VmAlign::Strict || whole)
        return gap;

    return pos % g_vmLine + unit > g_vmLine ? gap : 0;
}

enum class VmFix : uint8_t {
    None,
    String,
    Field,
    Variable,
    Function,
    Method,
    Local,
    Far,
    Animation,
    AnimTree,
    Case,
    Count
};

inline constexpr bool VmFixPaired(VmFix kind)
{
    return kind == VmFix::Far || kind == VmFix::Animation;
}

enum class VmForm : uint8_t {
    None,
    U8,
    U16,
    Integer,
    Float,
    Vector,
    String,
    Name,
    Field,
    Animation,
    AnimTree,
    Builtin,
    BuiltinArgs,
    Call,
    CallCount,
    Count,
    CountWide,
    JumpShort,
    JumpBack,
    JumpLong,
    Switch,
    EndSwitch,
    Unknown
};

inline constexpr VmForm VmFormOf(Op op, bool first)
{
    switch (op) {
    case Op::GetByte:
    case Op::GetNegByte:
    case Op::RemoveLocalVariables:
    case Op::EvalLocalVariableCached:
    case Op::EvalLocalArrayCached:
    case Op::EvalLocalArrayRefCached:
    case Op::SafeSetVariableFieldCached:
    case Op::SafeSetWaitTillVariableFieldCached:
    case Op::EvalLocalVariableRefCached:
    case Op::SetLocalVariableFieldCached:
    case Op::EvalLocalVariableObjectCached:
    case Op::ClearLocalVariableFieldCached:
        return VmForm::U8;

    case Op::GetUnsignedShort:
    case Op::GetNegUnsignedShort:
        return VmForm::U16;

    case Op::GetInteger:   return VmForm::Integer;
    case Op::GetFloat:     return VmForm::Float;
    case Op::GetVector:    return VmForm::Vector;
    case Op::GetAnimation: return VmForm::Animation;
    case Op::GetAnimTree:  return VmForm::AnimTree;

    case Op::GetString:
    case Op::GetIString:
        return VmForm::String;

    case Op::CreateLocalVariable:
    case Op::SafeCreateVariableFieldCached:
    case Op::EvalNewLocalArrayRefCached0:
    case Op::SetNewLocalVariableFieldCached0:
    case Op::EvalLocalVariable:
    case Op::EvalLocalVariableRef:
    case Op::ClearLocalVariable:
    case Op::SafeSetVariableField:
    case Op::SafeSetWaitTillVariableField:
        return VmForm::Name;

    case Op::EvalLevelFieldVariable:
    case Op::EvalAnimFieldVariable:
    case Op::EvalSelfFieldVariable:
    case Op::EvalFieldVariable:
    case Op::EvalLevelFieldVariableRef:
    case Op::EvalAnimFieldVariableRef:
    case Op::EvalSelfFieldVariableRef:
    case Op::EvalFieldVariableRef:
    case Op::ClearFieldVariable:
    case Op::SetLevelFieldVariableField:
    case Op::SetAnimFieldVariableField:
    case Op::SetSelfFieldVariableField:
        return VmForm::Field;

    case Op::CallBuiltin:
    case Op::CallBuiltinMethod:
        return VmForm::BuiltinArgs;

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
        return VmForm::Builtin;

    case Op::GetFunction:
    case Op::GetLocalFunction:
        return VmForm::Call;

    case Op::ScriptFunctionCall:
    case Op::ScriptFunctionCall2:
    case Op::ScriptMethodCall:
    case Op::ScriptLocalFunctionCall:
    case Op::ScriptLocalFunctionCall2:
    case Op::ScriptLocalMethodCall:
        return first ? VmForm::CallCount : VmForm::Call;

    case Op::ScriptThreadCall:
    case Op::ScriptMethodThreadCall:
    case Op::ScriptLocalThreadCall:
    case Op::ScriptLocalChildThreadCall:
    case Op::ScriptLocalMethodThreadCall:
    case Op::ScriptLocalMethodChildThreadCall:
        return VmForm::CallCount;

    case Op::ScriptFunctionCallPointer:
    case Op::ScriptMethodCallPointer:
        return first ? VmForm::CountWide : VmForm::None;

    case Op::ScriptThreadCallPointer:
    case Op::ScriptMethodThreadCallPointer:
    case Op::ScriptChildThreadCallPointer:
    case Op::ScriptMethodChildThreadCallPointer:
        return VmForm::CountWide;

    case Op::WaitTillMatch:
    case Op::CallBuiltinPointer:
    case Op::CallBuiltinMethodPointer:
        return VmForm::Count;

    case Op::JumpOnFalse:
    case Op::JumpOnTrue:
    case Op::JumpOnFalseExpr:
    case Op::JumpOnTrueExpr:
        return VmForm::JumpShort;

    case Op::JumpBack:  return VmForm::JumpBack;
    case Op::Jump:      return VmForm::JumpLong;
    case Op::Switch:    return VmForm::Switch;
    case Op::EndSwitch: return VmForm::EndSwitch;

    case Op::Object:
    case Op::ThreadObject:
    case Op::ProfBegin:
    case Op::ProfEnd:
    case Op::DevBlockBegin:
    case Op::DevBlockEnd:
        return VmForm::Unknown;

    default:
        return VmForm::None;
    }
}

inline constexpr Operands VmOperandsOf(Op op, bool first)
{
    switch (VmFormOf(op, first)) {
    case VmForm::U8:
    case VmForm::U16:
    case VmForm::Integer:
        return Operands::Value;

    case VmForm::Float:
    case VmForm::Vector:
    case VmForm::String:
    case VmForm::Name:
    case VmForm::Field:
    case VmForm::AnimTree:
        return Operands::Text;

    case VmForm::Animation:
        return Operands::Animation;

    case VmForm::Builtin:
    case VmForm::BuiltinArgs:
    case VmForm::Call:
    case VmForm::CallCount:
        return Operands::Import;

    case VmForm::Count:
    case VmForm::CountWide:
        return Operands::Count;

    case VmForm::JumpShort:
    case VmForm::JumpBack:
    case VmForm::JumpLong:
    case VmForm::Switch:
        return Operands::Label;

    case VmForm::EndSwitch:
        return Operands::Cases;

    default:
        return Operands::None;
    }
}
