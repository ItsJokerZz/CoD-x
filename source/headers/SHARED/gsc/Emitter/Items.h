#pragma once

inline void Emitter::EmitFile()
{
    CollectGlobals(0);

    if (defines.count("spread_limit") && KindOf(defines["spread_limit"]) == NodeKind::Integer)
        spreadLimit = (int)std::min<int64_t>(255, IntegerValue(At(defines["spread_limit"]).token.text));

    EmitItems(0);

    std::reverse(code.includes.begin(), code.includes.end());
}

inline void Emitter::EmitItems(uint32_t id)
{
    for (const uint32_t item : At(id).children) {
        switch (KindOf(item)) {
        case NodeKind::Include:
        case NodeKind::Using:
            EmitInclude(item);
            break;

        case NodeKind::Namespace:
            if (Count(item))
                space = Text(Child(item, 0));
            break;

        case NodeKind::UsingAnimtree:
            if (developer)
                Fail(item, "#using_animtree cannot be inside /# #/");
            else if (Count(item) != 1 || KindOf(Child(item, 0)) != NodeKind::String)
                Fail(item, "#using_animtree needs one name in quotes");
            else
                animtree = StringValue(At(Child(item, 0)).token.text);
            break;

        case NodeKind::DevBlock:
            developer = true;
            EmitItems(item);
            developer = false;
            break;

        case NodeKind::Function:
            EmitFunction(item);
            break;

        case NodeKind::Class:
            EmitClass(item);
            break;

        case NodeKind::Define:
        case NodeKind::Enum:
        case NodeKind::Redirect:
            break;

        default:
            Unavailable(item, NodeName(KindOf(item)));
            break;
        }
    }
}

inline void Emitter::EmitInclude(uint32_t id)
{
    if (!Count(id))
        return;

    std::string path = Text(Child(id, 0));

    for (char& c : path)
        if (c == '\\')
            c = '/';

    if (path.size() > 4 && (EndsWith(path, ".gsc") || EndsWith(path, ".csc")))
        path.resize(path.size() - 4);

    for (const std::string& include : code.includes) {
        if (include == path) {
            Fail(id, "'" + path + "' is included twice");
            return;
        }
    }

    aliases[path.substr(path.find_last_of('/') + 1)] = path;
    code.includes.push_back(path);
}

inline void Emitter::EmitFunction(uint32_t id)
{
    const uint32_t params = Child(id, 0);

    function        = {};
    function.name   = Text(id);
    function.space  = space;
    function.line   = At(id).token.line;
    function.params = (int)Count(params);

    scopes.clear();
    loops.clear();
    constants.clear();

    loopCount = 0;
    depth     = 0;
    returned  = false;

    for (size_t i = 2; i < Count(id); i++) {
        const uint32_t modifier = Child(id, i);

        if (KindOf(modifier) == NodeKind::Override)
            continue;

        if (SameWord(At(modifier).token.text, "autoexec"))
            function.flags |= ExportFlag::Autoexec;
        else if (SameWord(At(modifier).token.text, "private"))
            function.flags |= ExportFlag::Private;
    }

    variadic = false;

    for (size_t i = 0; i < Count(params); i++) {
        const uint32_t param = Child(params, i);
        const bool     last  = i + 1 == Count(params);

        if (KindOf(param) == NodeKind::Param && Text(param) == "vararg") {
            Fail(param, "'vararg' is reserved and cannot be a parameter name");
        } else if (KindOf(param) == NodeKind::Param) {
            Register(Text(param));
        } else if (KindOf(param) == NodeKind::ParamRef) {
            Register(Text(param));

            if (format == Format::T7)
                function.refs.push_back(Text(param));
        } else if (KindOf(param) == NodeKind::ParamVariadic && last) {
            if (format != Format::T7)
                Register("_t");

            Register("vararg");
            variadic = true;

            if (format == Format::T7)
                function.flags |= ExportFlag::Variadic;
        } else if (KindOf(param) == NodeKind::ParamVariadic) {
            Fail(param, "'...' has to be the last parameter");
        } else {
            Unavailable(param, NodeName(KindOf(param)));
        }
    }

    CollectLocals(Child(id, 1));

    literals.clear();
    literalCount = 0;

    CollectLiterals(params);
    CollectLiterals(Child(id, 1));

    if (variadic && format != Format::T7) {
        Register("_p");

        const int room  = g_maxLocals - (int)function.locals.size();
        const int slots = std::max(0, std::min(spreadLimit - 2, room));

        for (int i = 0; i < slots; i++)
            function.locals.insert(function.locals.begin() + (int)Count(params) + 1 + i, "_e" + std::to_string(i + 1));

        function.params += slots + 1;
    }

    if (function.locals.empty())
        Emit(Op::CheckClearParams, id);
    else
        Emit(Op::SafeCreateLocalVariables, id).count = (int)function.locals.size();

    for (const uint32_t param : At(params).children) {
        if (KindOf(param) != NodeKind::Param || !Count(param))
            continue;

        const int end = NewLabel();

        EmitLocal(Text(param), param);
        Emit(Op::IsDefined, param);
        EmitJump(Op::JumpOnTrue, end, param);
        EmitExpression(Child(param, 0));
        EmitLocalRef(Text(param), param, true);
        Place(end);
    }

    if (variadic && format != Format::T7)
        EmitVarargEntry(id);

    EmitStatement(Child(id, 1));

    if (!returned)
        Emit(Op::End, id);

    code.functions.push_back(std::move(function));
}

inline void Emitter::CollectGlobals(uint32_t id)
{
    for (const uint32_t item : At(id).children) {
        const std::string name = Text(item);

        if (KindOf(item) == NodeKind::DevBlock) {
            if (!IsIw(format))
                CollectGlobals(item);

            continue;
        }

        if (KindOf(item) == NodeKind::Function) {
            const uint32_t params = Child(item, 0);
            Signature      signature;

            signature.variadic = Count(params) && KindOf(Child(params, Count(params) - 1)) == NodeKind::ParamVariadic;
            signature.fixed    = (int)Count(params) - (signature.variadic ? 1 : 0);
            functions[name]    = signature;

            for (size_t i = 2; i < Count(item); i++) {
                const uint32_t extra = Child(item, i);

                if (KindOf(extra) != NodeKind::Override)
                    continue;

                if (overrides.count(Text(extra)))
                    Fail(extra, "'" + Text(extra) + "' is already overridden");
                else
                    overrides[Text(extra)] = name;
            }

            continue;
        }

        if (KindOf(item) == NodeKind::Redirect && Count(item)) {
            const uint32_t to = Child(item, 0);

            if (KindOf(to) == NodeKind::Name) {
                fieldRedirects[name] = Text(to);
            } else if (KindOf(to) == NodeKind::FuncRef) {
                CallTarget target;

                target.name  = Text(to);
                target.scope = Count(to) ? Text(Child(to, 0)) : "";

                for (char& c : target.scope)
                    if (c == '\\')
                        c = '/';

                callRedirects[name] = target;
            }

            continue;
        }

        if (KindOf(item) != NodeKind::Define && KindOf(item) != NodeKind::Enum)
            continue;

        if (defines.count(name) || enums.count(name) || IsReservedName(name)) {
            Fail(item, "'" + name + "' is already defined");
            continue;
        }

        if (KindOf(item) == NodeKind::Define) {
            defines[name] = Child(item, 0);
            continue;
        }

        std::map<std::string, int64_t>& members = enums[name];
        int64_t                         next    = 0;

        for (const uint32_t member : At(item).children) {
            int64_t value = next;

            if (Count(member)) {
                uint32_t   given    = Child(member, 0);
                const bool negative = KindOf(given) == NodeKind::Unary && At(given).token.kind == TokenKind::Minus;

                if (negative)
                    given = Child(given, 0);

                if (KindOf(given) != NodeKind::Integer) {
                    Fail(given, "an enum value has to be a whole number");
                    continue;
                }

                value = IntegerValue(At(given).token.text) * (negative ? -1 : 1);
            }

            if (members.count(Text(member)))
                Fail(member, "'" + Text(member) + "' is already in enum '" + name + "'");

            for (const auto& other : members)
                if (other.second == value && other.first != Text(member))
                    Fail(member, "'" + Text(member) + "' has the same value as '" + other.first + "'");

            members[Text(member)] = value;
            next = value + 1;
        }
    }
}
