#pragma once

inline void Parser::ParseItems(uint32_t parent, TokenKind end)
{
    while (!At(end) && !At(TokenKind::End)) {
        const size_t start = pos;

        if (end != TokenKind::DevEnd && Accept(TokenKind::DevEnd))
            continue;

        ParseItem(parent);

        if (panic)
            Recover();
        if (pos == start)
            Advance();
    }
}

inline void Parser::ParseItem(uint32_t parent)
{
    const Token token = Peek();

    if (At(TokenKind::Hash) && At(TokenKind::Name, 1)) {
        ParseDirective(parent);
    } else if (At(TokenKind::DevBegin)) {
        if (!Enter())
            return;

        const uint32_t node = Make(NodeKind::DevBlock, Advance());
        Add(parent, node);
        ParseItems(node, TokenKind::DevEnd);
        Expect(TokenKind::DevEnd, "'#/'");
        depth--;
    } else if (AtWord("class") && At(TokenKind::Name, 1)) {
        ParseClass(parent);
    } else if (AtWord("enum") && At(TokenKind::Name, 1) && At(TokenKind::LeftBrace, 2)) {
        ParseEnum(parent);
    } else if (At(TokenKind::Name) && At(TokenKind::Assign, 1)) {
        const uint32_t define = Make(NodeKind::Define, Advance());

        Advance();
        Add(parent, define);
        Add(define, ParseExpression());
        Expect(TokenKind::Semicolon, "';'");
    } else if (IsFunction()) {
        ParseFunction(parent);
    } else if (!Accept(TokenKind::Semicolon)) {
        Fail(token, "expected a function before " + Quote(token));
    }
}

inline void Parser::ParseDirective(uint32_t parent)
{
    Advance();

    const Token   name = Advance();
    NodeKind      kind = NodeKind::Directive;
    DirectiveForm form = DirectiveForm::Line;

    for (const Directive& directive : g_directives) {
        if (SameWord(name.text, directive.name)) {
            kind = directive.kind;
            form = directive.form;
        }
    }

    if (SameWord(name.text, "redirect")) {
        const bool field = Accept(TokenKind::Dot);

        if (!At(TokenKind::Name) || !At(TokenKind::Assign, 1) || !At(TokenKind::Greater, 2)) {
            Fail(Peek(), "expected 'name => new name' before " + Quote(Peek()));
            return;
        }

        const uint32_t redirect = Make(NodeKind::Redirect, Advance());

        Advance();
        Advance();
        Add(parent, redirect);

        if (field) {
            Expect(TokenKind::Dot, "'.'");
            Add(redirect, ParseName("a field name"));
        } else if (At(TokenKind::Name) || At(TokenKind::Path)) {
            Add(redirect, ParseFuncRef());
        } else {
            Fail(Peek(), "expected a function name before " + Quote(Peek()));
        }

        Expect(TokenKind::Semicolon, "';'");
        return;
    }

    if (SameWord(name.text, "define") && At(TokenKind::Name) && At(TokenKind::Assign, 1)) {
        const uint32_t define = Make(NodeKind::Define, Advance());

        Advance();
        Add(parent, define);
        Add(define, ParseExpression());
        Expect(TokenKind::Semicolon, "';'");
        return;
    }

    const uint32_t node = Make(kind, name);
    Add(parent, node);

    if (form == DirectiveForm::Call) {
        ParseArguments(node);
        Expect(TokenKind::Semicolon, "';'");
        return;
    }

    const Token first = Peek();
    Token       last  = first;
    bool        any   = false;

    while (!At(TokenKind::End) && Peek().line == name.line && (form == DirectiveForm::Line || !At(TokenKind::Semicolon))) {
        last = Advance();
        any  = true;
    }

    if (any) {
        const size_t length = (size_t)(last.text.data() + last.text.size() - first.text.data());
        Add(node, Make(NodeKind::Text, { TokenKind::Path, { first.text.data(), length }, first.line, first.column }));
    }

    if (form == DirectiveForm::Path) {
        if (!any)
            Fail(Peek(), "expected a path before " + Quote(Peek()));

        Expect(TokenKind::Semicolon, "';'");
    }
}

inline void Parser::ParseFunction(uint32_t parent)
{
    std::vector<uint32_t> modifiers;
    bool                  keyword = false;

    while (At(TokenKind::Name) && !At(TokenKind::LeftParen, 1)) {
        if (!keyword && AtWord("function")) {
            keyword = true;
            Advance();
            continue;
        }

        if (!keyword && !IsFunctionModifier())
            break;

        const uint32_t modifier = Make(NodeKind::Modifier, Advance());

        if (Accept(TokenKind::LeftBracket)) {
            Add(modifier, ParseName("an event name"));
            Expect(TokenKind::RightBracket, "']'");
        }

        modifiers.push_back(modifier);
    }

    if (!At(TokenKind::Name)) {
        Fail(Peek(), "expected a function name before " + Quote(Peek()));
        return;
    }

    const uint32_t node = Make(NodeKind::Function, Advance());
    Add(parent, node);
    Add(node, ParseParams());

    if (AtWord("overrides") && At(TokenKind::Name, 1)) {
        Advance();
        modifiers.push_back(Make(NodeKind::Override, Advance()));
    }

    Add(node, ParseBlock());

    for (const uint32_t modifier : modifiers)
        Add(node, modifier);
}

inline void Parser::ParseMethod(uint32_t parent, NodeKind kind)
{
    const uint32_t node = Make(kind, Advance());
    Add(parent, node);
    Add(node, ParseParams());
    Add(node, ParseBlock());
}

inline void Parser::ParseClass(uint32_t parent)
{
    Advance();

    const uint32_t node = Make(NodeKind::Class, Advance());
    Add(parent, node);

    bool more = Accept(TokenKind::Colon);

    while (more) {
        if (At(TokenKind::Name))
            Add(node, Make(NodeKind::ClassParent, Advance()));
        else
            Fail(Peek(), "expected a class name before " + Quote(Peek()));

        more = Accept(TokenKind::Comma);
    }

    if (!Expect(TokenKind::LeftBrace, "'{'"))
        return;

    while (!At(TokenKind::RightBrace) && !At(TokenKind::End)) {
        const size_t start = pos;

        if (AtWord("var") && At(TokenKind::Name, 1)) {
            Advance();
            Add(node, Make(NodeKind::Var, Advance()));
            Expect(TokenKind::Semicolon, "';'");
        } else if (AtWord("constructor") && At(TokenKind::LeftParen, 1)) {
            ParseMethod(node, NodeKind::Constructor);
        } else if (AtWord("destructor") && At(TokenKind::LeftParen, 1)) {
            ParseMethod(node, NodeKind::Destructor);
        } else if (IsFunction()) {
            ParseFunction(node);
        } else {
            Fail(Peek(), "expected a class member before " + Quote(Peek()));
        }

        if (panic)
            Recover();
        if (pos == start)
            Advance();
    }

    Expect(TokenKind::RightBrace, "'}'");
}

inline uint32_t Parser::ParseParams()
{
    const uint32_t node = Make(NodeKind::Params, Peek());

    if (!Expect(TokenKind::LeftParen, "'('"))
        return node;

    bool more = !At(TokenKind::RightParen);

    while (more) {
        if (At(TokenKind::Ellipsis)) {
            Add(node, Make(NodeKind::ParamVariadic, Advance()));
        } else if (At(TokenKind::Ampersand) && At(TokenKind::Name, 1)) {
            Advance();
            Add(node, Make(NodeKind::ParamRef, Advance()));
        } else if (At(TokenKind::Name)) {
            const uint32_t param = Make(NodeKind::Param, Advance());
            Add(node, param);

            if (Accept(TokenKind::Assign))
                Add(param, ParseExpression());
        } else {
            Fail(Peek(), "expected a parameter before " + Quote(Peek()));
            break;
        }

        more = Accept(TokenKind::Comma);
    }

    Expect(TokenKind::RightParen, "')'");
    return node;
}

inline void Parser::ParseEnum(uint32_t parent)
{
    Advance();

    const uint32_t node = Make(NodeKind::Enum, Advance());
    Add(parent, node);
    Advance();

    while (At(TokenKind::Name)) {
        const uint32_t member = Make(NodeKind::EnumMember, Advance());
        Add(node, member);

        if (Accept(TokenKind::Assign))
            Add(member, ParseExpression());

        if (!Accept(TokenKind::Comma))
            break;
    }

    Expect(TokenKind::RightBrace, "'}'");
}
