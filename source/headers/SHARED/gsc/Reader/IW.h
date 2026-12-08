#pragma once

struct IwReader {
    const std::vector<uint8_t>& script;
    const std::vector<uint8_t>& stack;
    Codename                    title;
    Platform                    platform;
    IwLayout                    layout;
    const NameSet&              names;
    std::vector<ScriptError>&   errors;
    size_t                      pos    = 1;
    size_t                      top    = 0;
    bool                        failed = false;

    void Fail(const std::string& message)
    {
        if (!failed)
            errors.push_back({ 0, 0, message });

        failed = true;
    }

    uint64_t Take(const std::vector<uint8_t>& from, size_t& at, int size)
    {
        uint64_t value = 0;

        if (at + size > from.size()) {
            Fail("the file ends too early");
            at = from.size();
            return 0;
        }

        for (int i = 0; i < size; i++)
            value |= (uint64_t)from[at + i] << 8 * (layout.big ? size - 1 - i : i);

        at += size;
        return value;
    }

    uint32_t Get(int size)
    {
        return (uint32_t)Take(script, pos, size);
    }

    uint32_t Pull(int size)
    {
        return (uint32_t)Take(stack, top, size);
    }

    std::string PullRaw()
    {
        std::string text;

        while (top < stack.size() && stack[top])
            text += (char)stack[top++];

        top++;
        return text;
    }

    std::string Hashed(uint64_t id) const
    {
        return NameOfHash(names.tokens, id, g_tokenPrefix);
    }

    std::string PullText()
    {
        std::string text;

        while (top < stack.size() && stack[top])
            text += (char)stack[top++];

        top++;
        return ShownString(text);
    }

    std::string PullName()
    {
        const uint32_t id = Pull(layout.wideTokens ? 4 : 2);

        return id ? NameOfId(names.tokens, id, g_tokenPrefix) : PullText();
    }

    int32_t Offset()
    {
        uint32_t raw = 0;

        for (int i = 0; i < 3; i++)
            raw |= Get(1) << 8 * (layout.big ? 2 - i : i);

        return (int32_t)(raw << 8) >> layout.shift;
    }

    std::string Float()
    {
        char           text[32];
        float          value = 0;
        const uint32_t bits  = Get(4);

        memcpy(&value, &bits, sizeof(value));
        snprintf(text, sizeof(text), "%.9g", value);
        return text;
    }

    bool ReadHashed(CodeFunction& function, Instruction& ins, uint32_t at, std::vector<uint32_t>& targets);
    void ReadFunction(Code& code, std::vector<uint32_t>& starts);
    Code ReadFile();
};

inline bool IwReader::ReadHashed(CodeFunction& function, Instruction& ins, uint32_t at, std::vector<uint32_t>& targets)
{
    const IwForm form = IwFormOf(ins.op);

    if (IsVariableMaker(ins.op)) {
        ins.text = Hashed(Take(script, pos, 8));
        return true;
    }

    switch (form) {
    case IwForm::Field:
        ins.text = Hashed(Take(script, pos, 8));
        return true;

    case IwForm::Builtin:
    case IwForm::BuiltinArgs: {
        ins.count = form == IwForm::BuiltinArgs ? (int)Get(1) : 0;
        ins.text  = PullRaw();
        pos      += 2;

        if (ins.text.rfind(g_builtinMark, 0) == 0)
            ins.text = NameOfHash(BuiltinList(names, ins.op), strtoull(ins.text.c_str() + g_builtinMark.size(), nullptr, 16), BuiltinPrefix(ins.op));

        return true;
    }

    case IwForm::Far:
    case IwForm::FarThread: {
        const int32_t offset = (int32_t)Get(4);

        ins.count = form == IwForm::FarThread ? (int)Get(1) : 0;

        const uint64_t file = Take(stack, top, 8);
        const uint64_t name = Take(stack, top, 8);

        if (file) {
            ins.scope = NameOfHash(names.paths, file, g_tokenPrefix, true);
            ins.text  = Hashed(name);
        } else {
            ins.value = (int64_t)at + 1 + offset;
        }

        return true;
    }

    case IwForm::EndSwitch: {
        std::vector<SwitchCase> cases;
        const uint32_t          count = Get(2);
        uint32_t                index = at + 3;

        for (uint32_t i = 0; i < count && !failed; i++, index += 8) {
            SwitchCase     entry;
            const uint32_t value  = Get(4);
            const int32_t  offset = (int32_t)(Get(3) << 8) >> 8;
            const uint32_t kind   = Get(1);

            entry.isDefault = kind == 0;
            entry.isString  = kind == 2;
            entry.value     = (int32_t)value;
            entry.text      = entry.isString ? PullRaw() : "";
            entry.label     = (int)targets.size();

            targets.push_back(index + 4 + offset);
            cases.push_back(entry);
        }

        ins.value = (int64_t)function.switches.size();
        function.switches.push_back(cases);
        return true;
    }

    case IwForm::Params:
        ins.count = (int)Get(1);

        for (int i = 0; i < ins.count; i++)
            ins.text += (i ? " " : "") + Hashed(Take(script, pos, 8));

        return true;

    default:
        return false;
    }
}

inline void IwReader::ReadFunction(Code& code, std::vector<uint32_t>& starts)
{
    CodeFunction          function;
    std::vector<uint32_t> address;
    std::vector<uint32_t> targets;
    const uint32_t        size  = Pull(4);
    const uint32_t        start = (uint32_t)pos;

    function.name = layout.hashed ? Hashed(Take(stack, top, 8)) : PullName();

    while (pos < start + size && !failed) {
        const uint32_t at = (uint32_t)pos;
        const int      id = (int)Get(1);
        const Op       op = OpAt(title, platform, id, g_mode);
        Instruction    ins;

        if (op == Op::Count) {
            char place[48];

            snprintf(place, sizeof(place), "unknown opcode %02X at %X in '", id, at);
            Fail(place + function.name + "'");
            break;
        }

        ins.op = op;

        if (layout.hashed && ReadHashed(function, ins, at, targets)) {
            address.push_back(at);
            function.code.push_back(ins);
            continue;
        }

        switch (IwFormOf(op)) {
        case IwForm::U32:   ins.value = Get(4); break;
        case IwForm::I64:   ins.value = (int64_t)Take(script, pos, 8); break;
        case IwForm::U40:   ins.value = (int64_t)Take(script, pos, 5); break;
        case IwForm::Hash64:
        case IwForm::Hash32: {
            const bool     wide  = IwFormOf(op) == IwForm::Hash64;
            const uint64_t value = wide ? Take(script, pos, 8) : Get(4);

            ins.text  = NumberedName("", value, wide ? 16 : 8);
            ins.scope = HashFormName(names, op, value);
            break;
        }
        case IwForm::U8:    ins.value = Get(1); break;
        case IwForm::Count: ins.count = (int)Get(1); break;
        case IwForm::U16:   ins.value = Get(2); break;
        case IwForm::I32:   ins.value = (int32_t)Get(4); break;
        case IwForm::F32:   ins.text = Float(); break;

        case IwForm::Vector:
            if (layout.big)
                pos = (pos + 3) / 4 * 4;

            ins.text = Float();
            ins.text += " " + Float();
            ins.text += " " + Float();
            break;

        case IwForm::String:
            pos += layout.wideStrings ? 4 : 2;
            ins.text = PullText();
            break;

        case IwForm::Animation:
            pos += layout.wideStrings ? 8 : 4;
            ins.scope = PullText();
            ins.text  = PullText();
            break;

        case IwForm::AnimTree:
            pos += 1;
            ins.text = PullText();
            break;

        case IwForm::Field: {
            const uint32_t field = Get(layout.wideTokens ? 4 : 2);

            if (field <= layout.strings) {
                ins.text = NameOfId(names.tokens, field, g_tokenPrefix);

                if (ins.text.find_first_of("/\\. ") != std::string::npos)
                    ins.text = NumberedName(g_tokenPrefix, field);
            } else {
                const uint32_t extra = Pull(layout.wideTokens ? 4 : 2);
                ins.text = extra ? std::to_string(extra) : PullText();
            }
            break;
        }

        case IwForm::BuiltinArgs:
            ins.count = (int)Get(1);
            ins.text  = NameOfId(BuiltinList(names, op), Get(2), BuiltinPrefix(op));
            break;

        case IwForm::Builtin:
            ins.text = NameOfId(BuiltinList(names, op), Get(2), BuiltinPrefix(op));
            break;

        case IwForm::Local:
        case IwForm::LocalThread:
            ins.value = (int64_t)at + 1 + Offset();
            ins.count = IwFormOf(op) == IwForm::LocalThread ? (int)Get(1) : 0;
            break;

        case IwForm::Far:
        case IwForm::FarThread:
            pos += 3;
            ins.count = IwFormOf(op) == IwForm::FarThread ? (int)Get(1) : 0;
            ins.scope = PullName();
            ins.text  = PullName();
            break;

        case IwForm::JumpShort:
            ins.label = (int)targets.size();
            targets.push_back(at + 3 + (int16_t)Get(2));
            break;

        case IwForm::JumpBack:
            ins.label = (int)targets.size();
            targets.push_back(at + 3 - Get(2));
            break;

        case IwForm::JumpLong:
            ins.label = (int)targets.size();
            targets.push_back(at + 5 + (int32_t)Get(4));
            break;

        case IwForm::Switch:
            ins.label = (int)targets.size();
            targets.push_back(at + 4 + (int32_t)Get(4));
            break;

        case IwForm::EndSwitch: {
            std::vector<SwitchCase> cases;
            const uint32_t          count = Get(2);
            uint32_t                index = at + 3;

            for (uint32_t i = 0; i < count && !failed; i++, index += 7) {
                SwitchCase     entry;
                const uint32_t value = Get(4);

                entry.isDefault = value == 0;
                entry.isString  = value != 0 && value < 0x100000;

                if (entry.isDefault)
                    PullText();
                else if (entry.isString)
                    entry.text = PullText();
                else
                    entry.value = (value - 0x800000) & 0xFFFFFF;

                entry.label = (int)targets.size();
                targets.push_back(index + 4 + Offset());
                cases.push_back(entry);
            }

            ins.value = (int64_t)function.switches.size();
            function.switches.push_back(cases);
            break;
        }

        case IwForm::Params:
            ins.count = (int)Get(1);

            for (int i = 0; i < ins.count; i++)
                ins.text += (i ? " " : "") + std::to_string(Get(1));
            break;

        case IwForm::Unknown:
            Fail(std::string("the operands of ") + OpName(op) + " are not known, in '" + function.name + "'");
            break;

        default:
            break;
        }

        address.push_back(at);
        function.code.push_back(ins);
    }

    for (const uint32_t target : targets) {
        int index = (int)function.code.size();

        for (size_t i = 0; i < address.size(); i++) {
            if (address[i] == target) {
                index = (int)i;
                break;
            }
        }

        function.labels.push_back(index);
    }

    starts.push_back(start);
    code.functions.push_back(function);
}

inline Code IwReader::ReadFile()
{
    Code                  code;
    std::vector<uint32_t> starts;

    code.format = layout.hashed ? Format::Hash : Format::IW;

    while (pos < script.size() && top < stack.size() && !failed)
        ReadFunction(code, starts);

    for (CodeFunction& function : code.functions) {
        for (Instruction& ins : function.code) {
            const IwForm form = IwFormOf(ins.op);

            const bool inside = layout.hashed && (form == IwForm::Far || form == IwForm::FarThread) && ins.scope.empty();

            if (form != IwForm::Local && form != IwForm::LocalThread && !inside)
                continue;

            for (size_t i = 0; i < starts.size(); i++)
                if (starts[i] == (uint32_t)ins.value)
                    ins.text = code.functions[i].name;

            if (ins.text.empty())
                Fail("a call in '" + function.name + "' points at no function");

            ins.value = 0;
        }
    }

    code.errors = errors;
    return code;
}
