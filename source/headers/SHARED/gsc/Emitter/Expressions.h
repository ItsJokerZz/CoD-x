#pragma once

inline void Emitter::EmitExpression(uint32_t id)
{
    switch (KindOf(id)) {
    case NodeKind::Ternary: {
        const int other = NewLabel();
        const int end   = NewLabel();

        EmitJumpUnless(Child(id, 0), other);
        EmitExpression(Child(id, 1));
        EmitJump(Op::Jump, end, id);
        Place(other);
        EmitExpression(Child(id, 2));
        Place(end);
        break;
    }

    case NodeKind::Binary:
        EmitBinary(id);
        break;

    case NodeKind::Unary:
        EmitUnary(id);
        break;

    case NodeKind::Name:
        EmitName(id);
        break;

    case NodeKind::Integer:
        EmitInteger(id, false);
        break;

    case NodeKind::Float:
        Emit(Op::GetFloat, id).text = Text(id);
        break;

    case NodeKind::String:
        EmitString(id);
        break;

    case NodeKind::Interpolated:
        EmitInterpolated(id);
        break;

    case NodeKind::Field:
        EmitField(id);
        break;

    case NodeKind::Index:
        EmitExpression(Child(id, 1));
        EmitExpression(Child(id, 0));
        Emit(Op::EvalArray, id);
        break;

    case NodeKind::Vector:
        EmitVector(id);
        break;

    case NodeKind::Array:
        EmitArray(id);
        break;

    case NodeKind::FuncRef: {
        const CallTarget target = ResolveTarget(id);
        Instruction&     ins    = Emit(Op::GetFunction, id);

        ins.text  = target.name;
        ins.scope = target.scope;
        ins.flags = ImportFlag::Reference | (developer ? ImportFlag::Developer : 0);
        break;
    }

    case NodeKind::Anim:
    case NodeKind::AnimTree: {
        const std::string named = Count(id) ? Text(Child(id, 0)) : animtree;

        if (named.empty()) {
            Fail(id, "no #using_animtree before this");
            break;
        }

        const bool   tree = KindOf(id) == NodeKind::AnimTree;
        Instruction& ins  = Emit(tree ? Op::GetInteger : Op::GetAnimation, id);

        ins.scope = named;
        ins.text  = tree ? "" : Text(id);
        ins.value = tree ? -1 : 0;
        break;
    }

    case NodeKind::Call:
    case NodeKind::PointerCall:
    case NodeKind::ClassCall:
    case NodeKind::Thread:
        EmitCall(id, false);
        break;

    case NodeKind::New:
        EmitNew(id, false);
        break;

    default:
        Unavailable(id, NodeName(KindOf(id)));
        break;
    }
}

inline void Emitter::EmitBinary(uint32_t id)
{
    const TokenKind kind = At(id).token.kind;

    if (kind == TokenKind::LogicalAnd || kind == TokenKind::LogicalOr) {
        const int end = NewLabel();

        EmitExpression(Child(id, 0));
        EmitJump(kind == TokenKind::LogicalAnd ? Op::JumpOnFalseExpr : Op::JumpOnTrueExpr, end, id);
        EmitExpression(Child(id, 1));
        Place(end);
        return;
    }

    const Op op = OperatorToOp(kind);

    if (op == Op::Count || !Has(op)) {
        Unavailable(id, ("'" + std::string(At(id).token.text) + "'").c_str());
        return;
    }

    EmitExpression(Child(id, 0));
    EmitExpression(Child(id, 1));
    Emit(op, id);
}

inline void Emitter::EmitUnary(uint32_t id)
{
    const uint32_t value = Child(id, 0);

    switch (At(id).token.kind) {
    case TokenKind::Bang:
        EmitExpression(value);
        Emit(Op::BoolNot, id);
        break;

    case TokenKind::Tilde:
        EmitExpression(value);
        Emit(Op::BoolComplement, id);
        break;

    default:
        if (KindOf(value) == NodeKind::Integer) {
            EmitInteger(value, true);
        } else if (KindOf(value) == NodeKind::Float) {
            Emit(Op::GetFloat, value).text = "-" + Text(value);
        } else {
            Emit(Op::GetZero, id);
            EmitExpression(value);
            Emit(Op::Minus, id);
        }
        break;
    }
}

inline void Emitter::EmitName(uint32_t id)
{
    const std::string name = Text(id);

    if (name == "undefined")
        Emit(Op::GetUndefined, id);
    else if (name == "true")
        Emit(Op::GetByte, id).value = 1;
    else if (name == "false")
        Emit(Op::GetZero, id);
    else if (name == "self")
        Emit(Op::GetSelf, id);
    else if (name == "level")
        Emit(Op::GetLevel, id);
    else if (name == "game")
        Emit(Op::GetGame, id);
    else if (name == "anim")
        Emit(Op::GetAnim, id);
    else if (name == "world" && Has(Op::GetWorld))
        Emit(Op::GetWorld, id);
    else if (name == "classes" && Has(Op::GetClasses))
        Emit(Op::GetClasses, id);
    else if (constants.count(name))
        EmitExpression(constants[name]);
    else if (!defines.count(name) && SameWord(name, "codename") && LocalIndex(name) < 0)
        Emit(Op::GetString, id).text = g_titles[(size_t)title].tag;
    else if (!defines.count(name))
        EmitLocal(name, id);
    else if (expanding >= 32)
        Fail(id, "'" + name + "' is defined in terms of itself");
    else
        EmitDefine(name);
}

inline void Emitter::EmitDefine(const std::string& name)
{
    expanding++;
    EmitExpression(defines[name]);
    expanding--;
}

inline void Emitter::EmitInteger(uint32_t id, bool negative)
{
    const int64_t value = IntegerValue(At(id).token.text);

    EmitNumber(negative ? -value : value, id);
}

inline void Emitter::EmitNumber(int64_t value, uint32_t id)
{
    const bool    negative = value < 0;
    const int64_t size     = negative ? -value : value;

    if (value == 0)
        Emit(Op::GetZero, id);
    else if (size < 256)
        Emit(negative ? Op::GetNegByte : Op::GetByte, id).value = size;
    else if (size < (format == Format::T7 ? 32768 : 65536))
        Emit(negative ? Op::GetNegUnsignedShort : Op::GetUnsignedShort, id).value = size;
    else if (Has(Op::GetInteger))
        Emit(Op::GetInteger, id).value = value;
    else if (size <= UINT32_MAX)
        Emit(negative ? Op::GetNegUnsignedInt : Op::GetUnsignedInt, id).value = size;
    else
        Emit(Op::GetInteger64, id).value = value;
}

inline bool Emitter::EnumValue(uint32_t id, int64_t& value)
{
    if (KindOf(id) != NodeKind::Field || KindOf(Child(id, 0)) != NodeKind::Name)
        return false;

    const std::string name = Text(Child(id, 0));

    if (!enums.count(name) || LocalIndex(name) >= 0)
        return false;

    if (!enums[name].count(Text(id)))
        Fail(id, "'" + Text(id) + "' is not in enum '" + name + "'");

    value = enums[name][Text(id)];
    return true;
}

inline void Emitter::EmitField(uint32_t id)
{
    int64_t member = 0;

    if (EnumValue(id, member)) {
        EmitNumber(member, id);
    } else if (SameWord(At(id).token.text, "size")) {
        EmitExpression(Child(id, 0));
        Emit(Op::Size, id);
    } else if (!CompactField(id, false)) {
        EmitObject(Child(id, 0));
        Emit(Op::EvalFieldVariable, id).text = FieldName(id);
    }
}

inline bool Emitter::CompactField(uint32_t id, bool ref)
{
    const uint32_t object = Child(id, 0);
    const bool     self   = IsWord(object, "self");

    if (format != Format::T7 || (!self && !IsWord(object, "level")))
        return false;

    static constexpr Op ops[2][2] = {
        { Op::EvalLevelFieldVariable, Op::EvalLevelFieldVariableRef },
        { Op::EvalSelfFieldVariable,  Op::EvalSelfFieldVariableRef },
    };

    if (!Has(ops[self][ref]))
        return false;

    Emit(ops[self][ref], id).text = FieldName(id);
    return true;
}

inline void Emitter::EmitArray(uint32_t id)
{
    if (!Count(id)) {
        Emit(Op::EmptyArray, id);
        return;
    }

    if (!literals.count(id)) {
        Fail(id, "an array with values cannot be used here");
        return;
    }

    const std::string hidden = "_l" + std::to_string(literals[id]);
    int64_t           index  = 0;

    Emit(Op::EmptyArray, id);
    EmitLocalRef(hidden, id, true);

    for (const uint32_t element : At(id).children) {
        const bool keyed = KindOf(element) == NodeKind::Pair;

        EmitExpression(keyed ? Child(element, 1) : element);

        if (keyed)
            EmitExpression(Child(element, 0));
        else
            EmitNumber(index++, element);

        EmitLocalRef(hidden, element, false);
        Emit(Op::EvalArrayRef, element);
        Emit(Op::SetVariableField, element);
    }

    EmitLocal(hidden, id);
}

inline void Emitter::EmitInterpolated(uint32_t id)
{
    const bool text = Count(id) && KindOf(Child(id, 0)) == NodeKind::Text;

    Emit(Op::GetString, id).text = text ? SegmentValue(At(Child(id, 0)).token.text) : "";

    for (size_t i = text ? 1 : 0; i < Count(id); i++) {
        const uint32_t part = Child(id, i);

        if (KindOf(part) == NodeKind::Text)
            Emit(Op::GetString, part).text = SegmentValue(At(part).token.text);
        else
            EmitExpression(part);

        Emit(Op::Plus, part);
    }
}

inline void Emitter::EmitString(uint32_t id)
{
    const std::string_view text = At(id).token.text;
    Op                     op   = Op::Count;

    const bool sign = text.find_first_not_of(' ', 1) == text.find('"');

    if (text.front() == '"')
        op = Op::GetString;
    else if (text.front() == '&' && sign)
        op = Op::GetIString;
    else if (text.front() == '#' && sign)
        op = Op::GetHash;
    else
        op = HashFormOf(text.substr(0, text.find('"')));

    if (!HashFormPrefix(op).empty()) {
        if (Has(op))
            Emit(op, id).text = HashFormText(op, StringValue(text));
        else
            Emit(Op::GetString, id).text = StringValue(text);
        return;
    }

    if (op == Op::GetHash && !Has(op) && title == Codename::T5) {
        EmitNumber((int32_t)strtoul(HashedName(StringValue(text)).c_str(), nullptr, 16), id);
        return;
    }

    if (op == Op::Count || !Has(op)) {
        Unavailable(id, "this kind of string");
        return;
    }

    if (op == Op::GetHash && title == Codename::T7) {
        Emit(op, id).text = T7HashText(StringValue(text), IsLegacy(platform));
        return;
    }

    Emit(op, id).text = op == Op::GetHash ? HashedName(StringValue(text)) : StringValue(text);
}

inline void Emitter::EmitVector(uint32_t id)
{
    int  flags    = 0;
    bool constant = true;

    for (size_t i = 0; i < 3 && constant; i++) {
        uint32_t   value    = Child(id, i);
        const bool negative = KindOf(value) == NodeKind::Unary && At(value).token.kind == TokenKind::Minus;

        if (negative)
            value = Child(value, 0);

        if (KindOf(value) != NodeKind::Integer && KindOf(value) != NodeKind::Float) {
            constant = false;
            break;
        }

        const double number = KindOf(value) == NodeKind::Integer ? (double)IntegerValue(At(value).token.text) : strtod(Text(value).c_str(), nullptr);
        const int    shift  = (int)(2 - i) * 2;

        if (number == 1.0)
            flags |= (negative ? 1 : 2) << shift;
        else if (number != 0.0)
            constant = false;
    }

    if (constant) {
        Emit(Op::VectorConstant, id).value = flags;
        return;
    }

    EmitExpression(Child(id, 2));
    EmitExpression(Child(id, 1));
    EmitExpression(Child(id, 0));
    Emit(Op::Vector, id);
}

inline void Emitter::EmitObject(uint32_t id)
{
    if (IsWord(id, "self")) {
        Emit(Op::GetSelfObject, id);
        return;
    }

    if (IsWord(id, "level")) {
        Emit(Op::GetLevelObject, id);
        return;
    }

    if (IsWord(id, "anim")) {
        Emit(Op::GetAnimObject, id);
        return;
    }

    if (IsWord(id, "world") && Has(Op::GetWorldObject)) {
        Emit(Op::GetWorldObject, id);
        return;
    }

    if (IsWord(id, "classes") && Has(Op::GetClassesObject)) {
        Emit(Op::GetClassesObject, id);
        return;
    }

    switch (KindOf(id)) {
    case NodeKind::Name:
        EmitLocal(Text(id), id);
        break;

    case NodeKind::Field:
    case NodeKind::Index:
    case NodeKind::Call:
    case NodeKind::PointerCall:
    case NodeKind::ClassCall:
    case NodeKind::New:
        EmitExpression(id);
        break;

    default:
        Fail(id, "this is not an object");
        return;
    }

    Emit(Op::CastFieldObject, id);
}

inline void Emitter::EmitRef(uint32_t id, bool set)
{
    switch (KindOf(id)) {
    case NodeKind::Name:
        if (variadic && Text(id) == "vararg")
            Fail(id, "'vararg' is reserved in a function that takes '...'");

        EmitLocalRef(Text(id), id, set);
        return;

    case NodeKind::Field:
        if (CompactField(id, true))
            break;

        EmitObject(Child(id, 0));
        Emit(Op::EvalFieldVariableRef, id).text = FieldName(id);
        break;

    case NodeKind::Index: {
        const uint32_t object = Child(id, 0);

        EmitExpression(Child(id, 1));

        if (IsWord(object, "game"))
            Emit(Op::GetGameRef, id);
        else if (IsTargetKind(KindOf(object)))
            EmitRef(object, false);
        else
            Fail(object, "this array cannot be assigned to");

        Emit(Op::EvalArrayRef, id);
        break;
    }

    default:
        Fail(id, "this cannot be assigned to");
        return;
    }

    if (set)
        Emit(Op::SetVariableField, id);
}
