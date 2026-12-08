#pragma once

inline constexpr Op FieldOwner(Op op)
{
    switch (op) {
    case Op::EvalLevelFieldVariable:
    case Op::EvalLevelFieldVariableRef:
    case Op::SetLevelFieldVariableField:
        return Op::GetLevelObject;

    case Op::EvalAnimFieldVariable:
    case Op::EvalAnimFieldVariableRef:
    case Op::SetAnimFieldVariableField:
        return Op::GetAnimObject;

    case Op::EvalSelfFieldVariable:
    case Op::EvalSelfFieldVariableRef:
    case Op::SetSelfFieldVariableField:
        return Op::GetSelfObject;

    default:
        return Op::Count;
    }
}

inline void Emitter::IwFirst()
{
    std::vector<Instruction> made;
    std::vector<int>         moved(function.code.size() + 1);

    for (size_t i = 0; i < function.code.size(); i++) {
        const Instruction& ins = function.code[i];

        moved[i] = (int)made.size();

        const auto add = [&](Op op, const std::string& text = "", int64_t value = 0) {
            Instruction next;

            next.op    = op;
            next.line  = ins.line;
            next.text  = text;
            next.value = value;
            made.push_back(next);
        };

        switch (ins.op) {
        case Op::CreateLocalVariable:
        case Op::RemoveLocalVariables:
            break;

        case Op::EvalLocalVariableCached0:
        case Op::EvalLocalVariableCached1:
        case Op::EvalLocalVariableCached2:
        case Op::EvalLocalVariableCached3:
        case Op::EvalLocalVariableCached4:
        case Op::EvalLocalVariableCached5:
        case Op::EvalLocalVariableCached:
            add(Op::EvalLocalVariable, ins.text);
            break;

        case Op::EvalLocalVariableRefCached0:
        case Op::EvalLocalVariableRefCached:
            add(Op::EvalLocalVariableRef, ins.text);
            break;

        case Op::SetLocalVariableFieldCached0:
        case Op::SetLocalVariableFieldCached:
            add(Op::EvalLocalVariableRef, ins.text);
            add(Op::SetVariableField);
            break;

        case Op::EvalLocalArrayCached:
            add(Op::EvalLocalVariable, ins.text);
            add(Op::EvalArray);
            break;

        case Op::EvalLocalArrayRefCached0:
        case Op::EvalLocalArrayRefCached:
            add(Op::EvalLocalVariableRef, ins.text);
            add(Op::EvalArrayRef);
            break;

        case Op::SafeCreateVariableFieldCached:
            add(Op::SafeSetVariableField, ins.text);
            break;

        case Op::SafeSetWaitTillVariableFieldCached:
            add(Op::SafeSetWaitTillVariableField, ins.text);
            break;

        case Op::EvalLocalVariableObjectCached:
            add(Op::EvalLocalVariable, ins.text);
            add(Op::CastFieldObject);
            break;

        case Op::GetZero:
            add(Op::GetInteger);
            break;

        case Op::GetByte:
        case Op::GetUnsignedShort:
            add(Op::GetInteger, "", ins.value);
            break;

        case Op::GetNegByte:
        case Op::GetNegUnsignedShort:
            add(Op::GetInteger, "", -ins.value);
            break;

        case Op::EvalLevelFieldVariable:
        case Op::EvalAnimFieldVariable:
        case Op::EvalSelfFieldVariable:
            add(FieldOwner(ins.op));
            add(Op::EvalFieldVariable, ins.text);
            break;

        case Op::EvalLevelFieldVariableRef:
        case Op::EvalAnimFieldVariableRef:
        case Op::EvalSelfFieldVariableRef:
            add(FieldOwner(ins.op));
            add(Op::EvalFieldVariableRef, ins.text);
            break;

        case Op::SetLevelFieldVariableField:
        case Op::SetAnimFieldVariableField:
        case Op::SetSelfFieldVariableField:
            add(FieldOwner(ins.op));
            add(Op::EvalFieldVariableRef, ins.text);
            add(Op::SetVariableField);
            break;

        default:
            made.push_back(ins);
            break;
        }
    }

    moved[function.code.size()] = (int)made.size();

    for (int& label : function.labels)
        if (label >= 0)
            label = moved[(size_t)label];

    function.code = std::move(made);
}
