#pragma once

struct ClassInfo {
    std::string              name;
    std::vector<std::string> vars;
    std::vector<std::string> methods;
    std::vector<std::string> parents;
};

struct ClassLowering {
    Ast&                             ast;
    Platform                         platform;
    std::vector<std::string>         symbols;
    std::map<std::string, ClassInfo> classes;
    std::vector<std::string>         includes;
    std::map<std::string, bool>      loaded;
    std::vector<std::string>         defines;
};

inline std::string MethodName(const Node& node)
{
    if (node.kind == NodeKind::Constructor)
        return "__constructor";

    if (node.kind == NodeKind::Destructor)
        return "__destructor";

    return Lower(node.token.text);
}

inline ClassInfo ReadClass(const Ast& ast, uint32_t id)
{
    ClassInfo info;

    info.name = Lower(ast.nodes[id].token.text);

    for (const uint32_t child : ast.nodes[id].children) {
        const Node& node = ast.nodes[child];

        if (node.kind == NodeKind::ClassParent)
            info.parents.push_back(Lower(node.token.text));
        else if (node.kind == NodeKind::Var)
            info.vars.push_back(Lower(node.token.text));
        else if (node.kind == NodeKind::Function || node.kind == NodeKind::Constructor || node.kind == NodeKind::Destructor)
            info.methods.push_back(MethodName(node));
    }

    return info;
}

inline void LoadClasses(ClassLowering& lowering, const std::string& include, int depth)
{
    if (depth > 4 || lowering.loaded[include])
        return;

    lowering.loaded[include] = true;

    std::vector<std::string> paths = { include };

    if (include.rfind("scripts/", 0) == 0)
        paths.push_back(include.substr(8));

    for (const std::string& path : paths) {
        for (const char* extension : { ".gsc", ".csc", ".gsh" }) {
            std::string source;

            if (!ReadText((path + extension).c_str(), source))
                continue;

            const Ast other = ParseScript(source, lowering.symbols);

            for (const uint32_t item : other.nodes[0].children) {
                const Node& node = other.nodes[item];

                if (node.kind == NodeKind::Class && !lowering.classes.count(Lower(node.token.text)))
                    lowering.classes[Lower(node.token.text)] = ReadClass(other, item);
                else if ((node.kind == NodeKind::Include || node.kind == NodeKind::Using) && !node.children.empty())
                    LoadClasses(lowering, ScriptFile(std::string(other.nodes[node.children[0]].token.text)), depth + 1);
            }

            return;
        }
    }
}

inline const ClassInfo* FindClass(ClassLowering& lowering, const std::string& name)
{
    for (size_t i = 0; !lowering.classes.count(name) && i < lowering.includes.size(); i++)
        LoadClasses(lowering, lowering.includes[i], 0);

    const auto found = lowering.classes.find(name);
    return found == lowering.classes.end() ? nullptr : &found->second;
}

inline bool ClassTable(ClassLowering& lowering, const std::string& name, std::vector<std::pair<std::string, std::string>>& table, std::vector<std::string>& vars, int depth, std::string& missing)
{
    const ClassInfo* info = FindClass(lowering, name);

    if (!info || depth > 16) {
        missing = name;
        return false;
    }

    const ClassInfo copy = *info;

    for (const std::string& method : copy.methods)
        if (std::none_of(table.begin(), table.end(), [&](const auto& entry) { return entry.first == method; }))
            table.push_back({ method, copy.name });

    for (const std::string& var : copy.vars)
        if (std::find(vars.begin(), vars.end(), var) == vars.end())
            vars.push_back(var);

    for (const std::string& parent : copy.parents)
        if (!ClassTable(lowering, parent, table, vars, depth + 1, missing))
            return false;

    return true;
}

inline uint32_t AddNode(Ast& ast, NodeKind kind, Token token)
{
    ast.nodes.push_back({ kind, token, {} });
    return (uint32_t)ast.nodes.size() - 1;
}

inline constexpr std::string_view g_classKeywords[] = { "self", "level", "game", "anim", "world", "classes", "undefined", "true", "false", "vararg" };

inline void CollectAssigned(const Ast& ast, uint32_t id, std::vector<std::string>& names)
{
    const Node&                 node   = ast.nodes[id];
    std::vector<uint32_t>       targets;

    if (node.kind == NodeKind::Const)
        names.push_back(Lower(node.token.text));

    if ((node.kind == NodeKind::Assign || node.kind == NodeKind::Increment || node.kind == NodeKind::Decrement) && !node.children.empty())
        targets.push_back(node.children[0]);
    else if (node.kind == NodeKind::Foreach && node.children.size() > 1)
        targets = { node.children[0], node.children[1] };
    else if (node.kind == NodeKind::Call && SameWord(node.token.text, "waittill"))
        targets.assign(node.children.begin() + std::min<size_t>(3, node.children.size()), node.children.end());

    for (const uint32_t target : targets)
        if (ast.nodes[target].kind == NodeKind::Name)
            names.push_back(Lower(ast.nodes[target].token.text));

    for (const uint32_t child : node.children)
        CollectAssigned(ast, child, names);
}

inline void RewriteMembers(Ast& ast, uint32_t id, const std::vector<std::string>& members, const std::vector<std::string>& shadow)
{
    const NodeKind kind = ast.nodes[id].kind;

    if (kind == NodeKind::Name) {
        const std::string name = Lower(ast.nodes[id].token.text);

        const bool member = std::find(members.begin(), members.end(), name) != members.end();
        const bool local  = std::find(shadow.begin(), shadow.end(), name) != shadow.end();

        if (member ? local : local || std::find(std::begin(g_classKeywords), std::end(g_classKeywords), name) != std::end(g_classKeywords))
            return;

        Token self = ast.nodes[id].token;

        self.text                = "self";
        const uint32_t object    = AddNode(ast, NodeKind::Name, self);
        ast.nodes[id].kind       = NodeKind::Field;
        ast.nodes[id].children   = { object };
        return;
    }

    if (kind == NodeKind::FuncRef || kind == NodeKind::Text || kind == NodeKind::Modifier || kind == NodeKind::Override)
        return;

    const std::vector<uint32_t> children = ast.nodes[id].children;
    const size_t                first    = kind == NodeKind::Call || kind == NodeKind::ClassCall ? 1 : 0;

    for (size_t i = first; i < children.size(); i++)
        RewriteMembers(ast, children[i], members, shadow);
}

inline uint32_t Graft(Ast& ast, const std::string& source, const std::vector<std::string>& symbols, std::vector<ScriptError>& errors)
{
    ast.texts.push_back(source);

    const Ast      other  = ParseScript(ast.texts.back(), symbols);
    const uint32_t offset = (uint32_t)ast.nodes.size();

    errors.insert(errors.end(), other.errors.begin(), other.errors.end());

    for (Node node : other.nodes) {
        for (uint32_t& child : node.children)
            child += offset;

        ast.nodes.push_back(node);
    }

    return other.nodes[0].children.empty() ? 0 : other.nodes[0].children[0] + offset;
}

inline void LowerClass(ClassLowering& lowering, uint32_t id, std::vector<ScriptError>& errors)
{
    Ast&              ast  = lowering.ast;
    const std::string name = Lower(ast.nodes[id].token.text);
    std::vector<std::pair<std::string, std::string>> table;
    std::vector<std::string>                         members;
    std::string                                      missing;

    if (!ClassTable(lowering, name, table, members, 0, missing)) {
        errors.push_back({ ast.nodes[id].token.line, ast.nodes[id].token.column, "class '" + missing + "' is not defined in this file or the files it includes" });
        return;
    }

    std::vector<uint32_t> head, methods;
    bool                  constructor = false, destructor = false;

    for (const uint32_t child : ast.nodes[id].children) {
        Node& node = ast.nodes[child];

        if (node.kind == NodeKind::Constructor || node.kind == NodeKind::Destructor) {
            (node.kind == NodeKind::Constructor ? constructor : destructor) = true;
            node.token.text = node.kind == NodeKind::Constructor ? "__constructor" : "__destructor";
            node.kind       = NodeKind::Function;
        }

        (node.kind == NodeKind::Function ? methods : head).push_back(child);
    }

    std::string empty;

    if (!destructor)
        empty = "function __destructor()\n{\n}\n" + empty;
    if (!constructor)
        empty = "function __constructor()\n{\n}\n" + empty;

    if (!empty.empty()) {
        ast.texts.push_back(empty);

        const Ast      other  = ParseScript(ast.texts.back(), lowering.symbols);
        const uint32_t offset = (uint32_t)ast.nodes.size();

        for (Node node : other.nodes) {
            for (uint32_t& child : node.children)
                child += offset;

            ast.nodes.push_back(node);
        }

        std::vector<uint32_t> added;

        for (const uint32_t item : other.nodes[0].children)
            added.push_back(item + offset);

        methods.insert(methods.begin(), added.begin(), added.end());

        if (!constructor)
            table.insert(table.begin(), { "__constructor", name });
        if (!destructor)
            table.insert(table.begin() + (constructor ? 0 : 1), { "__destructor", name });
    }

    const auto rank = [&](uint32_t method) {
        const std::string text = Lower(ast.nodes[method].token.text);
        return text == "__constructor" ? 0 : text == "__destructor" ? 1 : 2;
    };

    std::stable_sort(methods.begin(), methods.end(), [&](uint32_t a, uint32_t b) { return rank(a) < rank(b); });

    for (const uint32_t method : methods) {
        std::vector<std::string> params;

        for (const uint32_t param : ast.nodes[ast.nodes[method].children[0]].children)
            params.push_back(Lower(ast.nodes[param].token.text));

        std::vector<std::string> locals = params;

        CollectAssigned(ast, method, locals);
        locals.insert(locals.end(), lowering.defines.begin(), lowering.defines.end());

        std::vector<std::string> shadow;

        for (const std::string& local : locals)
            if (std::find(members.begin(), members.end(), local) == members.end() || std::find(params.begin(), params.end(), local) != params.end())
                shadow.push_back(local);

        for (size_t i = 0; i < ast.nodes[method].children.size(); i++)
            RewriteMembers(ast, ast.nodes[method].children[i], members, shadow);
    }

    std::vector<std::string> own;

    for (const uint32_t method : methods)
        own.push_back(Lower(ast.nodes[method].token.text));

    std::string source = "function autoexec private " + name + "()\n{\n    classes." + name + "[0] = spawnstruct();\n";
    const bool  legacy = IsLegacy(lowering.platform);

    const auto add = [&](const std::string& method, const std::string& owner) {
        source += "    classes." + name + "[0].__vtable[" + std::to_string((int32_t)HashT7(method, legacy)) + "] = &" + owner + "::" + method + ";\n";
    };

    for (size_t i = own.size(); i-- > 0;)
        add(own[i], name);

    for (const auto& [method, owner] : table)
        if (owner != name && std::find(own.begin(), own.end(), method) == own.end())
            add(method, owner);

    source += "}\n";

    const uint32_t registration = Graft(ast, source, lowering.symbols, errors);

    head.insert(head.end(), methods.begin(), methods.end());

    if (registration)
        head.push_back(registration);

    ast.nodes[id].children = head;
}

inline Ast LowerClasses(const Ast& source, Codename title, Platform platform, std::vector<ScriptError>& errors)
{
    Ast           ast      = source;
    ClassLowering lowering = { ast, platform };

    lowering.symbols.push_back(g_titles[(size_t)title].tag);

    for (const PlatformAlias& alias : g_platforms)
        if (alias.platform == platform)
            lowering.symbols.push_back(alias.name);

    std::vector<uint32_t> found;

    for (const uint32_t item : ast.nodes[0].children) {
        const Node& node = ast.nodes[item];

        if (node.kind == NodeKind::Class) {
            lowering.classes[Lower(node.token.text)] = ReadClass(ast, item);
            found.push_back(item);
        } else if ((node.kind == NodeKind::Include || node.kind == NodeKind::Using) && !node.children.empty()) {
            lowering.includes.push_back(ScriptFile(std::string(ast.nodes[node.children[0]].token.text)));
        } else if (node.kind == NodeKind::Define || node.kind == NodeKind::Enum) {
            lowering.defines.push_back(Lower(node.token.text));
        }
    }

    for (const uint32_t item : found)
        LowerClass(lowering, item, errors);

    return ast;
}

inline void Emitter::EmitClass(uint32_t id)
{
    if (format != Format::T7 || !Has(Op::GetObjectType)) {
        Unavailable(id, "class");
        return;
    }

    const std::string saved = space;
    const size_t      count = Count(id);

    for (size_t i = 0; i < count; i++) {
        const uint32_t child = Child(id, i);

        if (KindOf(child) != NodeKind::Function)
            continue;

        space = i + 1 == count ? saved : Text(id);
        EmitFunction(child);
    }

    space = saved;
}

inline void Emitter::EmitNew(uint32_t id, bool statement)
{
    if (!Has(Op::GetObjectType)) {
        Unavailable(id, "'new'");
        return;
    }

    if (Count(id))
        Fail(id, "'new' takes no arguments: the game calls the constructor with none");

    Emit(Op::GetObjectType, id).text = Text(id);

    Instruction& call = Emit(Op::ClassFunctionCall, id);

    call.text  = "__constructor";
    call.count = 0;
    Emit(Op::DecTop, id);

    if (statement)
        Emit(Op::DecTop, id);
}

inline void Emitter::EmitClassCall(uint32_t call, bool thread, bool statement)
{
    if (!Has(Op::ClassFunctionCall)) {
        Unavailable(call, "a class method call");
        return;
    }

    Emit(Op::PreScriptCall, call);
    EmitArguments(call, 2);
    EmitExpression(Child(call, 1));

    Instruction& ins = Emit(thread ? Op::ClassFunctionThreadCall : Op::ClassFunctionCall, call);

    ins.text  = Text(Child(call, 0));
    ins.count = (int)Count(call) - 2;

    if (statement)
        Emit(Op::DecTop, call);
}
