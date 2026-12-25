#pragma once

struct T7Import {
    uint32_t              name   = 0;
    uint32_t              space  = 0;
    int                   params = 0;
    int                   flags  = 0;
    std::vector<uint32_t> refs;
};

struct T7String {
    std::string           text;
    std::vector<uint32_t> refs;
};

struct T7Node {
    std::string name;
    uint32_t    ref = 0;
};

struct T7Tree {
    std::string           name;
    std::vector<uint32_t> refs;
    std::vector<T7Node>   nodes;
};

struct T7Writer {
    const Code&               code;
    Codename                  title;
    Platform                  platform;
    std::vector<ScriptError>& errors;
    std::vector<uint8_t>      bytes;
    std::vector<T7String>     strings;
    std::vector<T7Import>     imports;
    std::vector<T7Tree>       trees;
    std::vector<uint32_t>     starts;
    std::vector<uint32_t>     ends;
    std::string               space;
    bool                      legacy = false;
    bool                      final  = false;

    uint32_t Pos() const
    {
        return (uint32_t)bytes.size();
    }

    uint32_t Slot() const
    {
        return legacy ? 4 : 8;
    }

    uint32_t Hash(const std::string& name) const
    {
        return HashT7(name, legacy);
    }

    void Put(uint64_t value, int size)
    {
        for (int i = 0; i < size; i++)
            bytes.push_back((uint8_t)(value >> 8 * (legacy ? size - 1 - i : i)));
    }

    void Set(uint32_t at, uint64_t value, int size)
    {
        for (int i = 0; i < size; i++)
            bytes[at + i] = (uint8_t)(value >> 8 * (legacy ? size - 1 - i : i));
    }

    void Align(uint32_t size)
    {
        while (bytes.size() % size)
            bytes.push_back(0);
    }

    uint32_t PutText(const std::string& text)
    {
        const uint32_t at = Pos();

        bytes.insert(bytes.end(), text.begin(), text.end());
        bytes.push_back(0);
        return at;
    }

    void Fail(const Instruction& ins, const std::string& message)
    {
        if (final)
            errors.push_back({ ins.line, 0, message });
    }

    void AddString(const std::string& text, uint32_t ref)
    {
        if (!final)
            return;

        for (T7String& entry : strings) {
            if (entry.text == text) {
                entry.refs.push_back(ref);
                return;
            }
        }

        strings.push_back({ text, { ref } });
    }

    void AddImport(const Instruction& ins, int params, uint32_t ref)
    {
        if (!final)
            return;

        const bool     resolved = ins.scope.empty();
        const uint32_t name     = Hash(ins.text);
        const uint32_t scope    = Hash(resolved ? space : ins.scope);
        const int      flags    = (ins.flags & (ImportFlag::Kind | ImportFlag::Developer)) | (resolved ? T7ImportFlag::Resolved : 0);

        for (T7Import& import : imports) {
            if (import.name == name && import.space == scope && import.params == params && import.flags == flags && import.refs.size() < 0xFFFF) {
                import.refs.push_back(ref);
                return;
            }
        }

        imports.push_back({ name, scope, params, flags, { ref } });
    }

    T7Tree& Tree(const std::string& name)
    {
        for (T7Tree& tree : trees)
            if (tree.name == name)
                return tree;

        trees.push_back({ name });
        return trees.back();
    }

    void PutCall(const Instruction& ins, uint32_t at, bool counted)
    {
        if (counted)
            Put(0, 1);

        Align(Slot());
        AddImport(ins, counted ? ins.count : 0, at);
        Put(0, (int)Slot());
    }

    void PutHash(const std::string& name)
    {
        Align(4);
        Put(Hash(name), 4);
    }

    void PutJump(const Instruction& ins, uint32_t target)
    {
        Align(2);

        const int64_t delta = (int64_t)target - (int64_t)(Pos() + 2);

        if (delta < INT16_MIN || delta > INT16_MAX)
            Fail(ins, "jump too far for a 16-bit offset");

        Put((uint64_t)(int16_t)delta, 2);
    }

    void Shift(uint32_t by);
    void WriteFunction(const CodeFunction& function);
    void WriteInstruction(const CodeFunction& function, const Instruction& ins, uint32_t at, const std::vector<uint32_t>& address, size_t index);
    void WriteCases(const CodeFunction& function, const Instruction& ins, const std::vector<uint32_t>& address, size_t index);
    void WriteTexts(const std::string& name, std::vector<uint32_t>& includeAt, uint32_t& nameAt, std::map<std::string, uint32_t>& textAt);
    void WriteFile(const std::string& name);
};

inline void T7Writer::WriteCases(const CodeFunction& function, const Instruction& ins, const std::vector<uint32_t>& address, size_t index)
{
    std::vector<SwitchCase> cases = function.switches[(size_t)ins.value];

    std::stable_partition(cases.begin(), cases.end(), [](const SwitchCase& entry) { return !entry.isDefault; });

    const bool defaulted = !cases.empty() && cases.back().isDefault;
    const bool zeroLast  = !cases.empty() && !defaulted && !cases.back().isString && cases.back().value == 0;

    Align(4);
    Put(cases.size() + (zeroLast ? 1 : 0), 4);

    for (const SwitchCase& entry : cases) {
        Align(4);

        if (entry.isString)
            AddString(entry.text, Pos() + (legacy ? 2 : 0));

        Put(entry.isDefault || entry.isString ? 0 : (uint32_t)entry.value, 4);
        Align(4);
        Put((uint32_t)(address[(size_t)function.labels[entry.label]] - (Pos() + 4)), 4);
    }

    if (zeroLast) {
        Put(0, 4);
        Put((uint32_t)(address[index + 1] - (Pos() + 4)), 4);
    }
}

inline void T7Writer::WriteInstruction(const CodeFunction& function, const Instruction& ins, uint32_t at, const std::vector<uint32_t>& address, size_t index)
{
    const int id = OpId(title, platform, ins.op, g_mode);

    if (id < 0)
        Fail(ins, std::string(OpName(ins.op)) + " has no id in " + g_titles[(size_t)title].tag);

    Put((uint32_t)id, legacy ? 1 : 2);

    switch (ins.op) {
    case Op::GetInteger:
        Align(4);

        if (!ins.scope.empty() && final)
            Tree(ins.scope).refs.push_back(Pos());

        Put((uint32_t)ins.value, 4);
        return;

    case Op::GetUnsignedShort:
    case Op::GetNegUnsignedShort:
        Align(2);
        Put((uint32_t)ins.value, 2);
        return;

    case Op::GetUIntPointer:
    case Op::ProfBegin:
        Align(Slot());
        Put((uint64_t)ins.value, (int)Slot());
        return;

    case Op::GetLongUndefined:
        Align(4);
        Put(0, 4);
        return;

    case Op::GetFloat: {
        const float value = strtof(ins.text.c_str(), nullptr);
        uint32_t    bits  = 0;

        memcpy(&bits, &value, sizeof(bits));
        Align(4);
        Put(bits, 4);
        return;
    }

    case Op::GetVector: {
        const char* text = ins.text.c_str();
        char*       next = nullptr;

        Align(4);

        for (int part = 0; part < 3; part++) {
            const float value = strtof(text, &next);
            uint32_t    bits  = 0;

            memcpy(&bits, &value, sizeof(bits));
            Put(bits, 4);
            text = next;
        }
        return;
    }

    case Op::EvalLocalVariableCachedDebug:
    case Op::EvalLocalVariableRefCachedDebug:
    case Op::GetHash:
        Align(4);
        Put((uint32_t)strtoul(ins.text.c_str(), nullptr, 16), 4);
        return;

    case Op::GetString:
    case Op::GetIString:
        Align(legacy ? 2 : 4);
        AddString(ins.text, Pos());
        Put(0, legacy ? 2 : 4);
        return;

    case Op::EvalFieldVariable:
    case Op::EvalFieldVariableRef:
    case Op::ClearFieldVariable:
    case Op::EvalLevelFieldVariable:
    case Op::EvalLevelFieldVariableRef:
    case Op::EvalSelfFieldVariable:
    case Op::EvalSelfFieldVariableRef:
    case Op::EvalLocalVariable:
    case Op::EvalLocalVariableRef:
    case Op::GetObjectType:
        PutHash(ins.text);
        return;

    case Op::ClassFunctionCall:
    case Op::ClassFunctionThreadCall:
        Put((uint32_t)ins.count, 1);
        PutHash(ins.text);
        return;

    case Op::ScriptFunctionCall:
    case Op::ScriptThreadCall:
    case Op::ScriptMethodCall:
    case Op::ScriptMethodThreadCall:
    case Op::CallBuiltin:
    case Op::CallBuiltinMethod:
        PutCall(ins, at, true);
        return;

    case Op::GetFunction:
    case Op::GetApiFunction:
        PutCall(ins, at, false);
        return;

    case Op::GetAnimation:
        Align(Slot());

        if (final)
            Tree(ins.scope).nodes.push_back({ ins.text, Pos() });

        Put(0, (int)Slot());
        return;

    case Op::SafeCreateLocalVariables:
        Put(function.locals.size(), 1);

        for (const std::string& local : function.locals) {
            PutHash(local);
            Put(std::find(function.refs.begin(), function.refs.end(), local) != function.refs.end() ? 1 : 0, 1);
        }
        return;

    case Op::Switch: {
        const uint32_t table = (address[(size_t)function.labels[ins.label]] + (legacy ? 1 : 2) + 3) & ~3u;

        Align(4);
        Put(table - (Pos() + 4), 4);
        return;
    }

    case Op::EndSwitch:
        WriteCases(function, ins, address, index);
        return;

    default:
        break;
    }

    switch (T7OperandsOf(ins.op)) {
    case Operands::Value:
    case Operands::Count:
        Put((uint32_t)(T7OperandsOf(ins.op) == Operands::Count ? ins.count : ins.value), 1);
        break;

    case Operands::Label:
        PutJump(ins, address[(size_t)function.labels[ins.label]]);
        break;

    default:
        break;
    }
}

inline void T7Writer::WriteFunction(const CodeFunction& function)
{
    if (legacy) {
        Align(4);
    } else {
        Align(16);
        Put(0, 8);
    }

    const uint32_t        start = Pos();
    std::vector<uint32_t> address(function.code.size() + 1);

    for (int pass = 0; pass < 2; pass++) {
        final = pass == 1;
        bytes.resize(start);

        for (size_t i = 0; i < function.code.size(); i++) {
            if (!legacy)
                Align(2);

            address[i] = Pos();
            WriteInstruction(function, function.code[i], address[i], address, i);
        }

        if (!legacy)
            Align(2);

        address[function.code.size()] = Pos();
    }

    starts.push_back(start);
    ends.push_back(Pos());
}

inline void T7Writer::WriteTexts(const std::string& name, std::vector<uint32_t>& includeAt, uint32_t& nameAt, std::map<std::string, uint32_t>& textAt)
{
    for (const std::string& include : code.includes)
        includeAt.push_back(PutText(include));

    nameAt = PutText(name);

    for (const T7String& entry : strings)
        if (!textAt.count(entry.text))
            textAt[entry.text] = PutText(entry.text);

    for (const T7Tree& tree : trees) {
        if (!textAt.count(tree.name))
            textAt[tree.name] = PutText(tree.name);

        for (const T7Node& node : tree.nodes)
            if (!textAt.count(node.name))
                textAt[node.name] = PutText(node.name);
    }
}

inline void T7Writer::Shift(uint32_t by)
{
    for (uint32_t& at : starts)
        at += by;
    for (uint32_t& at : ends)
        at += by;

    for (T7String& entry : strings)
        for (uint32_t& ref : entry.refs)
            ref += by;

    for (T7Import& import : imports)
        for (uint32_t& ref : import.refs)
            ref += by;

    for (T7Tree& tree : trees) {
        for (uint32_t& ref : tree.refs)
            ref += by;
        for (T7Node& node : tree.nodes)
            node.ref += by;
    }
}

inline void T7Writer::WriteFile(const std::string& name)
{
    std::string file = name;

    file = file.substr(file.find_last_of("/\\") + 1);
    file = file.substr(0, file.find('.'));

    bytes.assign(g_t7HeaderSize, 0);

    const uint32_t includeOffset = code.includes.empty() ? 0 : Pos();

    for (size_t i = 0; i < code.includes.size(); i++)
        Put(0, 4);

    uint32_t exportOffset = Pos();

    bytes.resize(bytes.size() + 20 * code.functions.size());

    uint32_t codeOffset = Pos();

    for (const CodeFunction& function : code.functions) {
        space = function.space.empty() ? file : function.space;
        WriteFunction(function);
    }

    const uint32_t codeSize = Pos() - codeOffset;

    std::vector<uint32_t>           includeAt;
    std::map<std::string, uint32_t> textAt;
    uint32_t                        nameAt = 0;

    if (legacy) {
        const std::vector<uint8_t> body(bytes.begin() + exportOffset, bytes.end());

        bytes.resize(exportOffset);
        WriteTexts(name, includeAt, nameAt, textAt);
        Align(4);

        if (Pos() > g_t7LegacyNear)
            errors.push_back({ 0, 0, "the strings of this script do not fit in the first 64 KB that the console version can address" });

        const uint32_t by = Pos() - exportOffset;

        bytes.insert(bytes.end(), body.begin(), body.end());
        Shift(by);
        exportOffset += by;
        codeOffset += by;
        Align(4);
    } else {
        WriteTexts(name, includeAt, nameAt, textAt);
    }

    for (size_t i = 0; i < code.includes.size(); i++)
        Set(includeOffset + 4 * (uint32_t)i, includeAt[i], 4);

    for (size_t i = 0; i < code.functions.size(); i++) {
        const CodeFunction& function = code.functions[i];
        const uint32_t      at       = exportOffset + 20 * (uint32_t)i;

        Set(at, Crc32(bytes.data() + starts[i], ends[i] - starts[i]), 4);
        Set(at + 4, starts[i], 4);
        Set(at + 8, Hash(function.name), 4);
        Set(at + 12, Hash(function.space.empty() ? file : function.space), 4);
        Set(at + 16, (uint32_t)function.params, 1);
        Set(at + 17, (uint32_t)T7ExportFlags(function.flags), 1);
    }

    const uint32_t stringOffset = Pos();
    uint32_t       stringCount  = 0;

    for (const T7String& entry : strings) {
        for (size_t first = 0; first < entry.refs.size(); first += g_t7MaxStringRefs) {
            const size_t count = std::min(g_t7MaxStringRefs, entry.refs.size() - first);

            Put(textAt[entry.text], legacy ? 2 : 4);
            Put(count, 1);
            Put(0, 1);

            if (!legacy)
                Put(0, 2);

            for (size_t i = 0; i < count; i++)
                Put(entry.refs[first + i], 4);

            stringCount++;
        }
    }

    const uint32_t treeOffset = Pos();

    for (const T7Tree& tree : trees) {
        Put(textAt[tree.name], legacy ? 2 : 4);
        Put(tree.refs.size(), 2);
        Put(tree.nodes.size(), 2);

        if (legacy)
            Put(0, 2);

        for (const uint32_t ref : tree.refs)
            Put(ref, 4);

        for (const T7Node& node : tree.nodes) {
            Put(textAt[node.name], (int)Slot());
            Put(node.ref, (int)Slot());
        }
    }

    const uint32_t importOffset = Pos();

    for (const T7Import& import : imports) {
        Put(import.name, 4);
        Put(import.space, 4);
        Put(import.refs.size(), 2);
        Put((uint32_t)import.params, 1);
        Put((uint32_t)import.flags, 1);

        for (const uint32_t ref : import.refs)
            Put(ref, 4);
    }

    const uint32_t crc = legacy ? 0 : Crc32(bytes.data(), Pos());

    memcpy(bytes.data(), g_t7Magic, sizeof(g_t7Magic));

    if (legacy)
        bytes[7] = g_t7LegacyVersion;

    Set(0x08, crc, 4);
    Set(0x0C, includeOffset, 4);
    Set(0x10, treeOffset, 4);
    Set(0x14, codeOffset, 4);
    Set(0x18, stringOffset, 4);
    Set(0x1C, legacy ? 0 : Pos(), 4);
    Set(0x20, exportOffset, 4);
    Set(0x24, importOffset, 4);
    Set(0x30, codeSize, 4);

    if (legacy) {
        Set(0x34, nameAt, 2);
        Set(0x36, stringCount, 2);
        Set(0x38, code.functions.size(), 2);
        Set(0x3A, imports.size(), 2);
        Set(0x42, code.includes.size(), 1);
        Set(0x43, trees.size(), 1);
        return;
    }

    Set(0x2C, Pos(), 4);
    Set(0x34, nameAt, 4);
    Set(0x38, stringCount, 2);
    Set(0x3A, code.functions.size(), 2);
    Set(0x3C, imports.size(), 2);
    Set(0x44, code.includes.size(), 1);
    Set(0x45, trees.size(), 1);
}
