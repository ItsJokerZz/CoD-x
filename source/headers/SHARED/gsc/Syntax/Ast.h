#pragma once

enum class NodeKind : uint8_t {
    File,
    Include,
    Using,
    Insert,
    Namespace,
    UsingAnimtree,
    Precache,
    Directive,
    Define,
    Enum,
    EnumMember,
    Redirect,
    Function,
    Modifier,
    Override,
    Params,
    Param,
    ParamRef,
    ParamVariadic,
    Class,
    ClassParent,
    Var,
    Constructor,
    Destructor,
    Block,
    DevBlock,
    Empty,
    If,
    While,
    DoWhile,
    For,
    Foreach,
    Switch,
    Case,
    Default,
    Break,
    Continue,
    Return,
    Wait,
    WaitFrame,
    WaitTillFrameEnd,
    Breakpoint,
    Const,
    Goto,
    Label,
    Assign,
    Increment,
    Decrement,
    Ternary,
    Binary,
    Unary,
    Name,
    Integer,
    Float,
    String,
    Interpolated,
    Hash,
    Anim,
    AnimTree,
    Vector,
    Array,
    Struct,
    Pair,
    Field,
    DynamicField,
    Index,
    FuncRef,
    Call,
    PointerCall,
    BuiltinCall,
    ClassCall,
    Thread,
    ChildThread,
    New,
    Forward,
    Unpack,
    Text,
    Count
};

struct NodeInfo {
    const char* name;
    bool        text;
};

inline constexpr NodeInfo g_nodes[] = {
    { "File",             false },
    { "Include",          false },
    { "Using",            false },
    { "Insert",           false },
    { "Namespace",        false },
    { "UsingAnimtree",    false },
    { "Precache",         false },
    { "Directive",        true  },
    { "Define",           true  },
    { "Enum",             true  },
    { "EnumMember",       true  },
    { "Redirect",         true  },
    { "Function",         true  },
    { "Modifier",         true  },
    { "Override",         true  },
    { "Params",           false },
    { "Param",            true  },
    { "ParamRef",         true  },
    { "ParamVariadic",    false },
    { "Class",            true  },
    { "ClassParent",      true  },
    { "Var",              true  },
    { "Constructor",      false },
    { "Destructor",       false },
    { "Block",            false },
    { "DevBlock",         false },
    { "Empty",            false },
    { "If",               false },
    { "While",            false },
    { "DoWhile",          false },
    { "For",              false },
    { "Foreach",          false },
    { "Switch",           false },
    { "Case",             false },
    { "Default",          false },
    { "Break",            false },
    { "Continue",         false },
    { "Return",           false },
    { "Wait",             false },
    { "WaitFrame",        false },
    { "WaitTillFrameEnd", false },
    { "Breakpoint",       false },
    { "Const",            true  },
    { "Goto",             true  },
    { "Label",            true  },
    { "Assign",           true  },
    { "Increment",        false },
    { "Decrement",        false },
    { "Ternary",          false },
    { "Binary",           true  },
    { "Unary",            true  },
    { "Name",             true  },
    { "Integer",          true  },
    { "Float",            true  },
    { "String",           true  },
    { "Interpolated",     false },
    { "Hash",             true  },
    { "Anim",             true  },
    { "AnimTree",         false },
    { "Vector",           false },
    { "Array",            false },
    { "Struct",           false },
    { "Pair",             false },
    { "Field",            true  },
    { "DynamicField",     false },
    { "Index",            false },
    { "FuncRef",          true  },
    { "Call",             false },
    { "PointerCall",      false },
    { "BuiltinCall",      false },
    { "ClassCall",        false },
    { "Thread",           false },
    { "ChildThread",      false },
    { "New",              true  },
    { "Forward",          false },
    { "Unpack",           false },
    { "Text",             true  },
};

static_assert(sizeof(g_nodes) / sizeof(g_nodes[0]) == (size_t)NodeKind::Count);

struct Node {
    NodeKind              kind;
    Token                 token;
    std::vector<uint32_t> children;
};

struct ScriptError {
    int         line;
    int         column;
    std::string message;
};

struct Ast {
    std::vector<Node>       nodes;
    std::vector<ScriptError> errors;
    std::deque<std::string> texts;
};

inline constexpr const char* NodeName(NodeKind kind)
{
    return kind < NodeKind::Count ? g_nodes[(size_t)kind].name : "?";
}

inline constexpr bool NodeHasText(NodeKind kind)
{
    return kind < NodeKind::Count && g_nodes[(size_t)kind].text;
}
