#pragma once

struct Instruction {
    Op          op;
    int         line  = 0;
    int64_t     value = 0;
    int         count = 0;
    int         flags = 0;
    int         label = -1;
    std::string text;
    std::string scope;
};

struct SwitchCase {
    bool        isDefault = false;
    bool        isString  = false;
    int64_t     value     = 0;
    std::string text;
    int         label     = -1;
};

struct CodeFunction {
    std::string                          name;
    int                                  line   = 0;
    int                                  params = 0;
    int                                  flags  = 0;
    std::string                          space;
    std::vector<std::string>             locals;
    std::vector<std::string>             refs;
    std::vector<Instruction>             code;
    std::vector<int>                     labels;
    std::vector<std::vector<SwitchCase>> switches;
};

enum class Format : uint8_t {
    T6,
    T7,
    IW,
    Hash,
    Vm,
    First
};

inline constexpr bool IsIw(Format format)
{
    return format != Format::T6 && format != Format::T7;
}

inline constexpr bool IsVm(Format format)
{
    return format == Format::Vm || format == Format::First;
}

struct Code {
    Format                    format         = Format::T6;
    bool                      plainDevBlocks = false;
    bool                      legacy         = false;
    std::vector<std::string>  includes;
    std::vector<CodeFunction> functions;
    std::vector<ScriptError>  errors;
};

struct Binary {
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> stack;
};

enum class Operands : uint8_t {
    None,
    Value,
    Text,
    Label,
    Count,
    Import,
    Locals,
    Cases,
    Animation,
    Names
};

inline constexpr Operands OperandsOf(Op op)
{
    switch (op) {
    case Op::GetByte:
    case Op::GetNegByte:
    case Op::GetUnsignedShort:
    case Op::GetNegUnsignedShort:
    case Op::GetInteger:
    case Op::VectorConstant:
    case Op::EvalLocalVariableCached:
    case Op::EvalLocalVariableRefCached:
    case Op::SafeSetWaitTillVariableFieldCached:
    case Op::RemoveLocalVariables:
    case Op::EvalLocalArrayRefCached:
        return Operands::Value;

    case Op::GetFloat:
    case Op::GetVector:
    case Op::GetString:
    case Op::GetIString:
    case Op::EvalLocalVariableCachedDebug:
    case Op::EvalLocalVariableRefCachedDebug:
    case Op::GetHash:
    case Op::EvalFieldVariable:
    case Op::EvalFieldVariableRef:
    case Op::ClearFieldVariable:
        return Operands::Text;

    case Op::JumpOnFalse:
    case Op::JumpOnTrue:
    case Op::JumpOnFalseExpr:
    case Op::JumpOnTrueExpr:
    case Op::Jump:
    case Op::JumpBack:
    case Op::DevBlockBegin:
    case Op::Switch:
        return Operands::Label;

    case Op::ScriptFunctionCallPointer:
    case Op::ScriptThreadCallPointer:
    case Op::ScriptMethodCallPointer:
    case Op::ScriptMethodThreadCallPointer:
    case Op::WaitTillMatch:
        return Operands::Count;

    case Op::GetFunction:
    case Op::ScriptFunctionCall:
    case Op::ScriptThreadCall:
    case Op::ScriptMethodCall:
    case Op::ScriptMethodThreadCall:
        return Operands::Import;

    case Op::SafeCreateLocalVariables:
        return Operands::Locals;

    case Op::EndSwitch:
        return Operands::Cases;

    case Op::GetAnimation:
        return Operands::Animation;

    default:
        return Operands::None;
    }
}

namespace ImportFlag {
    inline constexpr int Kind             = 0x0F;
    inline constexpr int Reference        = 1;
    inline constexpr int Call             = 2;
    inline constexpr int ThreadCall       = 3;
    inline constexpr int MethodCall       = 4;
    inline constexpr int MethodThreadCall = 5;
    inline constexpr int Developer        = 0x10;
}

namespace ExportFlag {
    inline constexpr int Autoexec = 0x02;
    inline constexpr int Private  = 0x10;
    inline constexpr int Variadic = 0x20;
}
