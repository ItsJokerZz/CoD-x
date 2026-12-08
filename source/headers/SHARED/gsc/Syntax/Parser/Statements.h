#pragma once

inline void Parser::ParseStatements(uint32_t parent, TokenKind end)
{
    while (!At(end) && !At(TokenKind::RightBrace) && !At(TokenKind::End)) {
        const size_t start = pos;

        Add(parent, ParseStatement());

        if (panic)
            Recover();
        if (pos == start)
            Advance();
    }
}

inline uint32_t Parser::ParseStatement()
{
    if (!Enter())
        return MakeEmpty();

    uint32_t node = 0;

    if (At(TokenKind::LeftBrace)) {
        node = ParseBlock();
    } else if (At(TokenKind::DevBegin)) {
        node = Make(NodeKind::DevBlock, Advance());
        ParseStatements(node, TokenKind::DevEnd);

        if (!At(TokenKind::RightBrace) || !At(TokenKind::DevEnd, 1))
            Expect(TokenKind::DevEnd, "'#/'");
    } else if (At(TokenKind::Semicolon)) {
        node = Make(NodeKind::Empty, Advance());
    } else {
        node = ParseKeyword();

        if (!node) {
            node = ParseSimple();
            Expect(TokenKind::Semicolon, "';'");
        }
    }

    depth--;
    return node;
}

inline uint32_t Parser::ParseKeyword()
{
    if (!At(TokenKind::Name))
        return 0;

    const bool paren = At(TokenKind::LeftParen, 1);
    const bool end   = At(TokenKind::Semicolon, 1);
    const bool value = !IsAssignOperator(Peek(1).kind) && !At(TokenKind::Dot, 1) && !At(TokenKind::Increment, 1) && !At(TokenKind::Decrement, 1);

    if (AtWord("if") && paren)
        return ParseIf();
    if (AtWord("while") && paren)
        return ParseWhile();
    if (AtWord("do") && (At(TokenKind::LeftBrace, 1) || At(TokenKind::Name, 1)))
        return ParseDoWhile();
    if (AtWord("for") && paren)
        return ParseFor();
    if (AtWord("foreach") && paren)
        return ParseForeach();
    if (AtWord("switch") && paren)
        return ParseSwitch();

    if ((AtWord("break") || AtWord("continue")) && At(TokenKind::Integer, 1) && At(TokenKind::Semicolon, 2)) {
        const NodeKind leave = AtWord("break") ? NodeKind::Break : NodeKind::Continue;
        const uint32_t node  = Make(leave, Advance());

        Add(node, Make(NodeKind::Integer, Advance()));
        Advance();
        return node;
    }

    NodeKind kind = NodeKind::Count;

    if (AtWord("break") && end)
        kind = NodeKind::Break;
    else if (AtWord("continue") && end)
        kind = NodeKind::Continue;
    else if (AtWord("waitframe") && end)
        kind = NodeKind::WaitFrame;
    else if (AtWord("waittillframeend") && end)
        kind = NodeKind::WaitTillFrameEnd;
    else if (AtWord("breakpoint") && end)
        kind = NodeKind::Breakpoint;

    if (kind != NodeKind::Count) {
        const uint32_t node = Make(kind, Advance());
        Advance();
        return node;
    }

    if (AtWord("return") && value) {
        const uint32_t node = Make(NodeKind::Return, Advance());

        if (!At(TokenKind::Semicolon))
            Add(node, ParseExpression());

        Expect(TokenKind::Semicolon, "';'");
        return node;
    }

    if (AtWord("wait") && value && !end && (!At(TokenKind::LeftBracket, 1) || IsPointerCall(1))) {
        const uint32_t node = Make(NodeKind::Wait, Advance());
        Add(node, ParseExpression());
        Expect(TokenKind::Semicolon, "';'");
        return node;
    }

    if (AtWord("const") && At(TokenKind::Name, 1) && At(TokenKind::Assign, 2)) {
        Advance();

        const uint32_t node = Make(NodeKind::Const, Advance());
        Advance();
        Add(node, ParseExpression());
        Expect(TokenKind::Semicolon, "';'");
        return node;
    }

    if (AtWord("goto") && At(TokenKind::Name, 1) && At(TokenKind::Semicolon, 2)) {
        Advance();

        const uint32_t node = Make(NodeKind::Goto, Advance());
        Advance();
        return node;
    }

    if (At(TokenKind::Colon, 1)) {
        const uint32_t node = Make(NodeKind::Label, Advance());
        Advance();
        return node;
    }

    return 0;
}

inline uint32_t Parser::ParseBlock()
{
    const uint32_t node = Make(NodeKind::Block, Peek());

    if (!Expect(TokenKind::LeftBrace, "'{'"))
        return node;

    ParseStatements(node, TokenKind::RightBrace);
    Expect(TokenKind::RightBrace, "'}'");
    return node;
}

inline uint32_t Parser::ParseIfHead()
{
    const uint32_t node = Make(NodeKind::If, Advance());

    Expect(TokenKind::LeftParen, "'('");
    Add(node, ParseExpression());
    Expect(TokenKind::RightParen, "')'");
    Add(node, ParseStatement());
    return node;
}

inline uint32_t Parser::ParseIf()
{
    const uint32_t first = ParseIfHead();
    uint32_t       last  = first;

    while (AtWord("else")) {
        Advance();

        if (!AtWord("if") || !At(TokenKind::LeftParen, 1)) {
            Add(last, ParseStatement());
            break;
        }

        const uint32_t next = ParseIfHead();
        Add(last, next);
        last = next;
    }

    return first;
}

inline uint32_t Parser::ParseWhile()
{
    const uint32_t node = Make(NodeKind::While, Advance());

    Expect(TokenKind::LeftParen, "'('");
    Add(node, ParseExpression());
    Expect(TokenKind::RightParen, "')'");
    Add(node, ParseStatement());
    return node;
}

inline uint32_t Parser::ParseDoWhile()
{
    const uint32_t node = Make(NodeKind::DoWhile, Advance());

    Add(node, ParseStatement());

    if (AtWord("while"))
        Advance();
    else
        Fail(Peek(), "expected 'while' before " + Quote(Peek()));

    Expect(TokenKind::LeftParen, "'('");
    Add(node, ParseExpression());
    Expect(TokenKind::RightParen, "')'");
    Expect(TokenKind::Semicolon, "';'");
    return node;
}

inline uint32_t Parser::ParseFor()
{
    const uint32_t node = Make(NodeKind::For, Advance());

    Expect(TokenKind::LeftParen, "'('");
    Add(node, At(TokenKind::Semicolon) ? MakeEmpty() : ParseSimple());
    Expect(TokenKind::Semicolon, "';'");
    Add(node, At(TokenKind::Semicolon) ? MakeEmpty() : ParseExpression());
    Expect(TokenKind::Semicolon, "';'");
    Add(node, At(TokenKind::RightParen) ? MakeEmpty() : ParseSimple());
    Expect(TokenKind::RightParen, "')'");
    Add(node, ParseStatement());
    return node;
}

inline uint32_t Parser::ParseForeach()
{
    const uint32_t node = Make(NodeKind::Foreach, Advance());

    Expect(TokenKind::LeftParen, "'('");
    Add(node, ParseName("a variable name"));
    Add(node, Accept(TokenKind::Comma) ? ParseName("a variable name") : MakeEmpty());

    if (AtWord("in"))
        Advance();
    else
        Fail(Peek(), "expected 'in' before " + Quote(Peek()));

    Add(node, ParseExpression());
    Expect(TokenKind::RightParen, "')'");
    Add(node, ParseStatement());
    return node;
}

inline uint32_t Parser::ParseSwitch()
{
    const uint32_t node = Make(NodeKind::Switch, Advance());

    Expect(TokenKind::LeftParen, "'('");
    Add(node, ParseExpression());
    Expect(TokenKind::RightParen, "')'");

    if (!Expect(TokenKind::LeftBrace, "'{'"))
        return node;

    uint32_t group = node;

    while (!At(TokenKind::RightBrace) && !At(TokenKind::End)) {
        const size_t start = pos;

        if (AtWord("case")) {
            group = Make(NodeKind::Case, Advance());
            Add(node, group);
            Add(group, ParseExpression());
            Expect(TokenKind::Colon, "':'");
        } else if (AtWord("default") && At(TokenKind::Colon, 1)) {
            group = Make(NodeKind::Default, Advance());
            Add(node, group);
            Advance();
        } else if (group == node) {
            Fail(Peek(), "expected 'case' or 'default' before " + Quote(Peek()));
        } else {
            Add(group, ParseStatement());
        }

        if (panic)
            Recover();
        if (pos == start)
            Advance();
    }

    Expect(TokenKind::RightBrace, "'}'");
    return node;
}

inline uint32_t Parser::ParseSimple()
{
    const Token first = Peek();

    if (At(TokenKind::Increment) || At(TokenKind::Decrement)) {
        const NodeKind kind   = At(TokenKind::Increment) ? NodeKind::Increment : NodeKind::Decrement;
        const uint32_t node   = Make(kind, Advance());
        const uint32_t target = ParseUnary();

        if (!IsTarget(target, false))
            Fail(first, "expected a variable after " + Quote(first));

        Add(node, target);
        return node;
    }

    const uint32_t left = ParseExpression();

    if (IsAssignOperator(Peek().kind) || At(TokenKind::Increment) || At(TokenKind::Decrement)) {
        if (!IsTarget(left, At(TokenKind::Assign)))
            Fail(first, "cannot assign to the expression before " + Quote(Peek()));

        const bool     assign = IsAssignOperator(Peek().kind);
        const NodeKind kind   = assign ? NodeKind::Assign : At(TokenKind::Increment) ? NodeKind::Increment : NodeKind::Decrement;
        const uint32_t node   = Make(kind, Advance());

        Add(node, left);

        if (assign)
            Add(node, ParseExpression());

        return node;
    }

    if (!IsCallKind(KindOf(left)))
        Fail(first, "expected a statement before " + Quote(first));

    return left;
}
