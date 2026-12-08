#pragma once

inline void Emitter::IwLocal(const std::string& name, VarScope& scope, uint32_t id)
{
    static constexpr Op ops[] = { Op::EvalLocalVariableCached0, Op::EvalLocalVariableCached1, Op::EvalLocalVariableCached2, Op::EvalLocalVariableCached3, Op::EvalLocalVariableCached4, Op::EvalLocalVariableCached5 };

    const int index = VariableAccess(name, scope, id);

    if (index < (int)(sizeof(ops) / sizeof(ops[0])))
        Emit(ops[index], id);
    else
        Emit(Op::EvalLocalVariableCached, id).value = index;
}

inline void Emitter::IwLocalRef(const std::string& name, VarScope& scope, bool set, uint32_t id)
{
    if (constants.count(name) || defines.count(name)) {
        Fail(id, "'" + name + "' is a constant");
        return;
    }

    if (set && !VariableInitialized(name, scope)) {
        const int slot = VariableInitialize(name, scope, id);

        if (Has(Op::SetNewLocalVariableFieldCached0)) {
            Emit(Op::SetNewLocalVariableFieldCached0, id).value = slot;
        } else {
            Emit(Op::CreateLocalVariable, id).value = slot;
            Emit(Op::SetLocalVariableFieldCached0, id);
        }

        return;
    }

    const int index = VariableAccess(name, scope, id);

    if (set && index == 0)
        Emit(Op::SetLocalVariableFieldCached0, id);
    else if (set)
        Emit(Op::SetLocalVariableFieldCached, id).value = index;
    else if (index == 0)
        Emit(Op::EvalLocalVariableRefCached0, id);
    else
        Emit(Op::EvalLocalVariableRefCached, id).value = index;
}

inline void Emitter::IwElementRef(const std::string& name, VarScope& scope, uint32_t id)
{
    const int index = VariableAccess(name, scope, id);

    if (index == 0)
        Emit(Op::EvalLocalArrayRefCached0, id);
    else
        Emit(Op::EvalLocalArrayRefCached, id).value = index;
}

inline void Emitter::IwClearLocal(const std::string& name, VarScope& scope, uint32_t id)
{
    if (!Has(Op::ClearLocalVariableFieldCached))
        return;

    const int index = VariableAccess(name, scope, id);

    if (index == 0)
        Emit(Op::ClearLocalVariableFieldCached0, id);
    else
        Emit(Op::ClearLocalVariableFieldCached, id).value = index;
}

inline void Emitter::IwExpression(uint32_t id, VarScope& scope)
{
    switch (KindOf(id)) {
    case NodeKind::Ternary: {
        const int other = NewLabel();
        const int end   = NewLabel();

        IwJumpUnless(Child(id, 0), other, scope);
        IwExpression(Child(id, 1), scope);
        EmitJump(Op::Jump, end, id);
        Place(other);
        IwExpression(Child(id, 2), scope);
        Place(end);
        break;
    }

    case NodeKind::Binary:
        IwBinary(id, scope);
        break;

    case NodeKind::Unary:
        IwUnary(id, scope);
        break;

    case NodeKind::Name:
        IwName(id, scope);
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

    case NodeKind::Interpolated: {
        const bool text = Count(id) && KindOf(Child(id, 0)) == NodeKind::Text;

        Emit(Op::GetString, id).text = text ? SegmentValue(At(Child(id, 0)).token.text) : "";

        for (size_t i = text ? 1 : 0; i < Count(id); i++) {
            const uint32_t part = Child(id, i);

            if (KindOf(part) == NodeKind::Text)
                Emit(Op::GetString, part).text = SegmentValue(At(part).token.text);
            else
                IwExpression(part, scope);

            Emit(Op::Plus, part);
        }
        break;
    }

    case NodeKind::Field: {
        int64_t member = 0;

        if (EnumValue(id, member)) {
            EmitNumber(member, id);
        } else if (SameWord(At(id).token.text, "size")) {
            IwExpression(Child(id, 0), scope);
            Emit(Op::Size, id);
        } else {
            IwField(id, scope);
        }
        break;
    }

    case NodeKind::Index:
        IwIndex(id, scope);
        break;

    case NodeKind::Vector:
        IwVector(id, scope);
        break;

    case NodeKind::Array:
        if (literals.count(id)) {
            IwKeyed(id, scope);
            break;
        }

        Emit(Op::EmptyArray, id);

        for (const uint32_t element : At(id).children) {
            IwExpression(element, scope);
            Emit(Op::AddArray, element);
        }
        break;

    case NodeKind::FuncRef:
        IwReference(id);
        break;

    case NodeKind::Anim:
    case NodeKind::AnimTree: {
        const bool        tree  = KindOf(id) == NodeKind::AnimTree;
        const std::string named = Count(id) ? Text(Child(id, 0)) : animtree;
        const bool        own   = named == animtree;

        if (named.empty()) {
            Fail(id, "no #using_animtree before this");
            break;
        }

        Instruction& ins = Emit(tree ? Op::GetAnimTree : Op::GetAnimation, id);

        (tree ? ins.text : ins.scope) = own && animLoaded && !IsVm(format) ? "" : named;

        if (!tree)
            ins.text = Text(id);

        animLoaded = animLoaded || own;
        break;
    }

    case NodeKind::Call:
    case NodeKind::PointerCall:
    case NodeKind::BuiltinCall:
    case NodeKind::Thread:
    case NodeKind::ChildThread:
        IwCall(id, scope, false);
        break;

    default:
        Unavailable(id, NodeName(KindOf(id)));
        break;
    }
}

inline void Emitter::IwBinary(uint32_t id, VarScope& scope)
{
    const TokenKind kind = At(id).token.kind;

    if (kind == TokenKind::LogicalAnd || kind == TokenKind::LogicalOr) {
        const int end = NewLabel();

        const uint32_t right   = Child(id, 1);
        const bool     negated = Has(Op::BoolNotAfterAnd) && KindOf(right) == NodeKind::Unary && At(right).token.kind == TokenKind::Bang;

        IwExpression(Child(id, 0), scope);
        EmitJump(kind == TokenKind::LogicalAnd ? Op::JumpOnFalseExpr : Op::JumpOnTrueExpr, end, id);
        IwExpression(negated ? Child(right, 0) : right, scope);
        Emit(negated ? Op::BoolNotAfterAnd : Op::CastBool, id);
        Place(end);
        return;
    }

    const Op op = OperatorToOp(kind);

    if (op == Op::Count || !Has(op)) {
        Unavailable(id, ("'" + std::string(At(id).token.text) + "'").c_str());
        return;
    }

    IwExpression(Child(id, 0), scope);
    IwExpression(Child(id, 1), scope);
    Emit(op, id);
}

inline void Emitter::IwUnary(uint32_t id, VarScope& scope)
{
    const uint32_t value = Child(id, 0);

    switch (At(id).token.kind) {
    case TokenKind::Bang:
        IwExpression(value, scope);
        Emit(Op::BoolNot, id);
        break;

    case TokenKind::Tilde:
        IwExpression(value, scope);
        Emit(Op::BoolComplement, id);
        break;

    default:
        if (KindOf(value) == NodeKind::Integer) {
            EmitInteger(value, true);
        } else if (KindOf(value) == NodeKind::Float) {
            Emit(Op::GetFloat, value).text = "-" + Text(value);
        } else {
            Emit(Op::GetZero, id);
            IwExpression(value, scope);
            Emit(Op::Minus, id);
        }
        break;
    }
}

inline void Emitter::IwName(uint32_t id, VarScope& scope)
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
    else if (name == "thisthread")
        Emit(Op::GetThisThread, id);
    else if (constants.count(name))
        IwExpression(constants[name], scope);
    else if (!defines.count(name) && SameWord(name, "codename") && LocalIndex(name) < 0)
        Emit(Op::GetString, id).text = g_titles[(size_t)title].tag;
    else if (!defines.count(name))
        IwLocal(name, scope, id);
    else if (expanding >= 32)
        Fail(id, "'" + name + "' is defined in terms of itself");
    else {
        expanding++;
        IwExpression(defines[name], scope);
        expanding--;
    }
}

inline void Emitter::IwIndex(uint32_t id, VarScope& scope)
{
    const uint32_t object = Child(id, 0);

    IwExpression(Child(id, 1), scope);

    if (IsVariableName(object)) {
        Emit(Op::EvalLocalArrayCached, id).value = VariableAccess(Text(object), scope, object);
        return;
    }

    IwExpression(object, scope);
    Emit(Op::EvalArray, id);
}

inline void Emitter::IwField(uint32_t id, VarScope& scope)
{
    const uint32_t    object = Child(id, 0);
    const std::string field  = FieldName(id);

    if (IsWord(object, "level")) {
        Emit(Op::EvalLevelFieldVariable, id).text = field;
    } else if (IsWord(object, "anim")) {
        Emit(Op::EvalAnimFieldVariable, id).text = field;
    } else if (IsWord(object, "self")) {
        Emit(Op::EvalSelfFieldVariable, id).text = field;
    } else {
        IwObject(object, scope);
        Emit(Op::EvalFieldVariable, id).text = field;
    }
}

inline void Emitter::IwObject(uint32_t id, VarScope& scope)
{
    if (IsWord(id, "level")) {
        Emit(Op::GetLevelObject, id);
    } else if (IsWord(id, "anim")) {
        Emit(Op::GetAnimObject, id);
    } else if (IsWord(id, "self")) {
        Emit(Op::GetSelfObject, id);
    } else if (IsVariableName(id)) {
        Emit(Op::EvalLocalVariableObjectCached, id).value = VariableAccess(Text(id), scope, id);
    } else if (IsWord(id, "game") || KindOf(id) == NodeKind::Integer || KindOf(id) == NodeKind::Float || KindOf(id) == NodeKind::String) {
        Fail(id, "this is not an object");
    } else {
        IwExpression(id, scope);
        Emit(Op::CastFieldObject, id);
    }
}

inline void Emitter::IwVector(uint32_t id, VarScope& scope)
{
    std::string text;
    bool        constant = (!IsLegacy(platform) || IsVm(format)) && Has(Op::GetVector);

    for (size_t i = 0; i < 3 && constant; i++) {
        uint32_t value    = Child(id, i);
        bool     negative = KindOf(value) == NodeKind::Unary && At(value).token.kind == TokenKind::Minus;

        if (negative)
            value = Child(value, 0);

        if (IsVm(format) && KindOf(value) == NodeKind::Name && constants.count(Text(value)))
            value = constants[Text(value)];
        else if (IsVm(format) && KindOf(value) == NodeKind::Name && defines.count(Text(value)))
            value = defines[Text(value)];

        if (IsVm(format) && KindOf(value) == NodeKind::Unary && At(value).token.kind == TokenKind::Minus) {
            negative = !negative;
            value    = Child(value, 0);
        }

        if (KindOf(value) != NodeKind::Integer && KindOf(value) != NodeKind::Float) {
            constant = false;
            break;
        }

        text += i ? " " : "";
        text += negative ? "-" : "";
        text += KindOf(value) == NodeKind::Integer ? std::to_string(IntegerValue(At(value).token.text)) : Text(value);
    }

    if (constant) {
        Emit(Op::GetVector, id).text = text;
        return;
    }

    IwExpression(Child(id, 2), scope);
    IwExpression(Child(id, 1), scope);
    IwExpression(Child(id, 0), scope);
    Emit(Op::Vector, id);
}

inline void Emitter::IwRef(uint32_t id, VarScope& scope, bool set)
{
    switch (KindOf(id)) {
    case NodeKind::Name:
        if (variadic && Text(id) == "vararg")
            Fail(id, "'vararg' is reserved in a function that takes '...'");

        IwLocalRef(Text(id), scope, set, id);
        return;

    case NodeKind::Field: {
        const uint32_t    object = Child(id, 0);
        const std::string field  = FieldName(id);

        if (IsWord(object, "level")) {
            Emit(set ? Op::SetLevelFieldVariableField : Op::EvalLevelFieldVariableRef, id).text = field;
            return;
        }

        if (IsWord(object, "anim")) {
            Emit(set ? Op::SetAnimFieldVariableField : Op::EvalAnimFieldVariableRef, id).text = field;
            return;
        }

        if (IsWord(object, "self")) {
            Emit(set ? Op::SetSelfFieldVariableField : Op::EvalSelfFieldVariableRef, id).text = field;
            return;
        }

        IwObject(object, scope);
        Emit(Op::EvalFieldVariableRef, id).text = field;
        break;
    }

    case NodeKind::Index: {
        const uint32_t object = Child(id, 0);

        IwExpression(Child(id, 1), scope);

        if (IsWord(object, "game")) {
            Emit(Op::GetGameRef, id);
            Emit(Op::EvalArrayRef, id);
        } else if (KindOf(object) == NodeKind::Index || KindOf(object) == NodeKind::Field) {
            IwRef(object, scope, false);
            Emit(Op::EvalArrayRef, id);
        } else if (!IsVariableName(object)) {
            Fail(object, "this array cannot be assigned to");
            return;
        } else if (!VariableInitialized(Text(object), scope)) {
            if (!set)
                Fail(object, "variable '" + Text(object) + "' is used before it is given a value");

            const int slot = VariableInitialize(Text(object), scope, object);

            if (Has(Op::EvalNewLocalArrayRefCached0)) {
                Emit(Op::EvalNewLocalArrayRefCached0, id).value = slot;
            } else {
                Emit(Op::CreateLocalVariable, id).value = slot;
                Emit(Op::EvalLocalArrayRefCached0, id);
            }
        } else {
            const int index = VariableAccess(Text(object), scope, object);

            if (index == 0)
                Emit(Op::EvalLocalArrayRefCached0, id);
            else
                Emit(Op::EvalLocalArrayRefCached, id).value = index;
        }
        break;
    }

    default:
        Fail(id, "this cannot be assigned to");
        return;
    }

    if (set)
        Emit(Op::SetVariableField, id);
}
