#pragma once

inline constexpr int32_t g_iwJumpLimit = 0x7FFF;
inline constexpr int32_t g_iwBackLimit = 0xFFFF;

struct IwWriter {
    const Code&                        code;
    Codename                           title;
    Platform                           platform;
    IwLayout                           layout;
    const NameSet&                     names;
    std::vector<ScriptError>&          errors;
    std::vector<uint8_t>               script;
    std::vector<uint8_t>               stack;
    std::vector<std::vector<uint32_t>> address;
    size_t                             current = 0;
    bool                               final   = false;

    uint32_t Pos() const
    {
        return (uint32_t)script.size();
    }

    int NameSize() const
    {
        return layout.wideTokens ? 4 : 2;
    }

    void Fail(const Instruction& ins, const std::string& message)
    {
        if (final)
            errors.push_back({ ins.line, 0, message });
    }

    void Add(std::vector<uint8_t>& to, uint64_t value, int size)
    {
        for (int i = 0; i < size; i++)
            to.push_back((uint8_t)(value >> 8 * (layout.big ? size - 1 - i : i)));
    }

    void Put(uint64_t value, int size)
    {
        Add(script, value, size);
    }

    void Push(uint64_t value, int size)
    {
        Add(stack, value, size);
    }

    void PushText(const std::string& text)
    {
        const std::string raw = StoredString(text);

        stack.insert(stack.end(), raw.begin(), raw.end());
        stack.push_back(0);
    }

    void PushName(const std::string& name)
    {
        const uint64_t id = IdOfName(names.tokens, name, g_tokenPrefix);

        Push(id, NameSize());

        if (!id)
            PushText(name);
    }

    void PutOffset(int32_t offset)
    {
        const uint32_t raw = (uint32_t)((int32_t)((uint32_t)offset << layout.shift) >> 8);

        for (int i = 0; i < 3; i++)
            script.push_back((uint8_t)(raw >> 8 * (layout.big ? 2 - i : i)));
    }

    void PutFloat(const char* text, char** next)
    {
        const float value = strtof(text, next);
        uint32_t    bits  = 0;

        memcpy(&bits, &value, sizeof(bits));
        Put(bits, 4);
    }

    int32_t Target(const CodeFunction& function, int label) const
    {
        return final ? (int32_t)address[current][(size_t)function.labels[(size_t)label]] : 0;
    }

    int32_t Start(const Instruction& ins)
    {
        for (size_t i = 0; i < code.functions.size() && final; i++)
            if (code.functions[i].name == ins.text)
                return (int32_t)address[i].front();

        Fail(ins, "'" + ins.text + "' is not a function in this file");
        return 0;
    }

    bool WriteHashed(const CodeFunction& function, const Instruction& ins, int32_t at);
    void WriteInstruction(const CodeFunction& function, const Instruction& ins);
    void WriteFile();
};

inline bool IwWriter::WriteHashed(const CodeFunction& function, const Instruction& ins, int32_t at)
{
    const IwForm form = IwFormOf(ins.op);

    if (IsVariableMaker(ins.op) || form == IwForm::Field) {
        Put(HashOfName(ins.text, g_tokenPrefix), 8);
        return true;
    }

    switch (form) {
    case IwForm::Builtin:
    case IwForm::BuiltinArgs: {
        char text[32];

        snprintf(text, sizeof(text), "%llx", (unsigned long long)HashOfName(ins.text, BuiltinPrefix(ins.op)));

        if (form == IwForm::BuiltinArgs)
            Put((uint64_t)ins.count, 1);

        Put(0, 2);
        PushText(std::string(g_builtinMark) + text);
        return true;
    }

    case IwForm::Far:
    case IwForm::FarThread:
        Put(ins.scope.empty() ? (uint64_t)(Start(ins) - at - 1) : 0, 4);

        if (form == IwForm::FarThread)
            Put((uint64_t)ins.count, 1);

        Push(ins.scope.empty() ? 0 : HashOfName(ins.scope, g_tokenPrefix, true), 8);
        Push(ins.scope.empty() ? 0 : HashOfName(ins.text, g_tokenPrefix), 8);
        return true;

    case IwForm::EndSwitch: {
        const std::vector<SwitchCase>& cases = function.switches[(size_t)ins.value];
        int32_t                        index = at + 3;

        Put(cases.size(), 2);

        for (const SwitchCase& entry : cases) {
            const int32_t offset = Target(function, entry.label) - index - 4;

            if (final && (offset > g_iwJumpLimit || offset < -g_iwJumpLimit - 1))
                Fail(ins, "this switch is too long for the game to store");

            Put(entry.isDefault || entry.isString ? 0 : (uint64_t)(uint32_t)entry.value, 4);

            if (entry.isString) {
                stack.insert(stack.end(), entry.text.begin(), entry.text.end());
                stack.push_back(0);
            }

            Put((uint64_t)offset & 0xFFFFFF, 3);
            Put(entry.isDefault ? 0 : entry.isString ? 2 : 1, 1);
            index += 8;
        }

        return true;
    }

    case IwForm::Params: {
        size_t start = 0;

        Put((uint64_t)ins.count, 1);

        for (int i = 0; i < ins.count; i++) {
            const size_t stop = std::min(ins.text.find(' ', start), ins.text.size());

            Put(HashOfName(ins.text.substr(start, stop - start), g_tokenPrefix), 8);
            start = stop + 1;
        }

        return true;
    }

    default:
        return false;
    }
}

inline void IwWriter::WriteInstruction(const CodeFunction& function, const Instruction& ins)
{
    const int32_t at   = (int32_t)Pos();
    const IwForm  form = IwFormOf(ins.op);
    const int     id   = OpId(title, platform, ins.op, g_mode);

    if (id < 0)
        Fail(ins, std::string(OpName(ins.op)) + " is not an instruction on this title");

    Put((uint32_t)id, 1);

    if (layout.hashed && WriteHashed(function, ins, at))
        return;

    switch (form) {
    case IwForm::U32:    Put((uint64_t)ins.value, 4); break;
    case IwForm::I64:    Put((uint64_t)ins.value, 8); break;
    case IwForm::U40:    Put((uint64_t)ins.value, 5); break;
    case IwForm::Hash64: Put(strtoull(ins.text.c_str(), nullptr, 16), 8); break;
    case IwForm::Hash32: Put(strtoull(ins.text.c_str(), nullptr, 16), 4); break;
    case IwForm::U8:    Put((uint64_t)ins.value, 1); break;
    case IwForm::Count: Put((uint64_t)ins.count, 1); break;
    case IwForm::U16:   Put((uint64_t)ins.value, 2); break;
    case IwForm::I32:   Put((uint64_t)ins.value, 4); break;
    case IwForm::F32:   PutFloat(ins.text.c_str(), nullptr); break;

    case IwForm::Vector: {
        const char* text = ins.text.c_str();
        char*       next = nullptr;

        while (layout.big && script.size() % 4)
            script.push_back(0);

        for (int part = 0; part < 3; part++) {
            PutFloat(text, &next);
            text = next;
        }
        break;
    }

    case IwForm::String:
        Put(0, layout.wideStrings ? 4 : 2);
        PushText(ins.text);
        break;

    case IwForm::Animation:
        Put(0, layout.wideStrings ? 8 : 4);
        PushText(ins.scope);
        PushText(ins.text);
        break;

    case IwForm::AnimTree:
        Put(0, 1);
        PushText(ins.text);
        break;

    case IwForm::Field: {
        const uint64_t field = IdOfName(names.tokens, ins.text, g_tokenPrefix);

        Put(field ? field : 0xFFFFFFFF, NameSize());

        if (!field) {
            Push(0, NameSize());
            PushText(ins.text);
        }
        break;
    }

    case IwForm::Builtin:
    case IwForm::BuiltinArgs: {
        const uint64_t builtin = IdOfName(BuiltinList(names, ins.op), ins.text, BuiltinPrefix(ins.op));

        if (!builtin)
            Fail(ins, "'" + ins.text + "' is not a built-in on this title");

        if (form == IwForm::BuiltinArgs)
            Put((uint64_t)ins.count, 1);

        Put(builtin, 2);
        break;
    }

    case IwForm::Local:
    case IwForm::LocalThread:
        PutOffset(Start(ins) - at - 1);

        if (form == IwForm::LocalThread)
            Put((uint64_t)ins.count, 1);
        break;

    case IwForm::Far:
    case IwForm::FarThread:
        Put(0, 3);

        if (form == IwForm::FarThread)
            Put((uint64_t)ins.count, 1);

        PushName(ins.scope);
        PushName(ins.text);
        break;

    case IwForm::JumpShort: {
        const int32_t offset = Target(function, ins.label) - at - 3;

        if (offset > g_iwJumpLimit || offset < -g_iwJumpLimit - 1)
            Fail(ins, "this jump is too far for the game to store");

        Put((uint64_t)offset, 2);
        break;
    }

    case IwForm::JumpBack: {
        const int32_t offset = at + 3 - Target(function, ins.label);

        if (final && (offset < 0 || offset > g_iwBackLimit))
            Fail(ins, "this loop is too long for the game to store");

        Put((uint64_t)offset, 2);
        break;
    }

    case IwForm::JumpLong:
        Put((uint64_t)(Target(function, ins.label) - at - 5), 4);
        break;

    case IwForm::Switch:
        Put((uint64_t)(Target(function, ins.label) - at - 4), 4);
        break;

    case IwForm::EndSwitch: {
        const std::vector<SwitchCase>& cases = function.switches[(size_t)ins.value];
        int32_t                        index = at + 3;

        Put(cases.size(), 2);

        for (size_t i = 0; i < cases.size(); i++, index += 7) {
            const SwitchCase& entry = cases[i];

            if (entry.isDefault) {
                Put(0, 4);
                PushText("\x01");
            } else if (entry.isString) {
                Put(i + 1, 4);
                PushText(entry.text);
            } else {
                Put(((uint64_t)entry.value & 0xFFFFFF) + 0x800000, 4);
            }

            PutOffset(Target(function, entry.label) - index - 4);
        }
        break;
    }

    case IwForm::Params: {
        const char* text = ins.text.c_str();
        char*       next = nullptr;

        Put((uint64_t)ins.count, 1);

        for (int i = 0; i < ins.count; i++) {
            Put(strtoull(text, &next, 10), 1);
            text = next;
        }
        break;
    }

    case IwForm::Unknown:
        Fail(ins, std::string("the operands of ") + OpName(ins.op) + " are not known");
        break;

    default:
        break;
    }
}

inline void IwWriter::WriteFile()
{
    for (int pass = 0; pass < 2; pass++) {
        std::vector<std::vector<uint32_t>> next;

        final = pass == 1;
        script.clear();
        stack.clear();
        Put((uint32_t)OpId(title, platform, Op::End, g_mode), 1);

        for (current = 0; current < code.functions.size(); current++) {
            const CodeFunction&   function = code.functions[current];
            std::vector<uint32_t> places;

            Push(final ? address[current].back() - address[current].front() : 0, 4);
            if (layout.hashed)
                Push(HashOfName(function.name, g_tokenPrefix), 8);
            else
                PushName(function.name);

            for (const Instruction& ins : function.code) {
                places.push_back(Pos());
                WriteInstruction(function, ins);
            }

            places.push_back(Pos());
            next.push_back(places);
        }

        address = next;
    }
}
