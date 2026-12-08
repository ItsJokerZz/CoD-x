#pragma once

inline uint32_t Parser::ParseExpression()
{
    if (!Enter())
        return MakeEmpty();

    uint32_t node = ParseBinary(1);

    if (At(TokenKind::Question)) {
        const uint32_t ternary = Make(NodeKind::Ternary, Advance());

        Add(ternary, node);
        Add(ternary, ParseExpression());
        Expect(TokenKind::Colon, "':'");
        Add(ternary, ParseExpression());
        node = ternary;
    } else if (At(TokenKind::DoubleQuestion)) {
        const uint32_t binary = Make(NodeKind::Binary, Advance());

        Add(binary, node);
        Add(binary, ParseExpression());
        node = binary;
    }

    depth--;
    return node;
}

inline uint32_t Parser::ParseBinary(int minimum)
{
    uint32_t left = ParseUnary();

    for (;;) {
        const int precedence = BinaryPrecedence(Peek().kind);
        if (precedence < minimum)
            return left;

        const uint32_t node = Make(NodeKind::Binary, Advance());

        Add(node, left);
        Add(node, ParseBinary(precedence + 1));
        left = node;
    }
}

inline uint32_t Parser::ParseUnary()
{
    if (!Enter())
        return MakeEmpty();

    uint32_t node = 0;

    if (At(TokenKind::Bang) || At(TokenKind::Minus) || At(TokenKind::Tilde)) {
        node = Make(NodeKind::Unary, Advance());
        Add(node, ParseUnary());
    } else {
        node = ParsePostfix(ParsePrimary());
    }

    depth--;
    return node;
}

inline uint32_t Parser::ParsePostfix(uint32_t node)
{
    for (;;) {
        if (At(TokenKind::Dot) && At(TokenKind::LeftParen, 1)) {
            const uint32_t field = Make(NodeKind::DynamicField, Advance());

            Advance();
            Add(field, node);
            Add(field, ParseExpression());
            Expect(TokenKind::RightParen, "')'");
            node = field;
        } else if (At(TokenKind::Dot) && At(TokenKind::Name, 1)) {
            Advance();

            const uint32_t field = Make(NodeKind::Field, Advance());
            Add(field, node);
            node = field;
        } else if (IsThread()) {
            node = ParseThread(node);
        } else if (IsCallee()) {
            node = ParseCall(node);
        } else if (At(TokenKind::LeftBracket)) {
            const uint32_t index = Make(NodeKind::Index, Advance());

            Add(index, node);
            Add(index, ParseExpression());
            Expect(TokenKind::RightBracket, "']'");
            node = index;
        } else {
            return node;
        }
    }
}

inline uint32_t Parser::ParsePrimary()
{
    const Token token = Peek();

    switch (token.kind) {
    case TokenKind::Integer:
        return Make(NodeKind::Integer, Advance());

    case TokenKind::Float:
        return Make(NodeKind::Float, Advance());

    case TokenKind::String:
        if (token.text.substr(0, 2) == "$\"")
            return ParseInterpolated();

        return Make(NodeKind::String, Advance());

    case TokenKind::Name:
        if (IsThread())
            return ParseThread(MakeEmpty());

        if (AtWord("new") && At(TokenKind::Name, 1) && At(TokenKind::LeftParen, 2)) {
            Advance();

            const uint32_t node = Make(NodeKind::New, Advance());
            ParseArguments(node);
            return node;
        }

        if (IsCallee())
            return ParseCall(MakeEmpty());
        if (At(TokenKind::DoubleColon, 1) && At(TokenKind::Name, 2))
            return ParseFuncRef();

        return Make(NodeKind::Name, Advance());

    case TokenKind::Path:
        if (IsCallee())
            return ParseCall(MakeEmpty());
        if (At(TokenKind::DoubleColon, 1) && At(TokenKind::Name, 2))
            return ParseFuncRef();
        break;

    case TokenKind::DoubleColon:
        if (IsCallee())
            return ParseCall(MakeEmpty());

        if (At(TokenKind::Name, 1) || At(TokenKind::Path, 1)) {
            Advance();
            return ParseFuncRef();
        }
        break;

    case TokenKind::Ampersand:
        if (At(TokenKind::Name, 1) || (At(TokenKind::Path, 1) && At(TokenKind::DoubleColon, 2) && At(TokenKind::Name, 3))) {
            Advance();
            return ParseFuncRef();
        }
        break;

    case TokenKind::Percent:
        if (At(TokenKind::Name, 1)) {
            Advance();

            const Token first = Advance();

            if (!At(TokenKind::DoubleColon) || !At(TokenKind::Name, 1))
                return Make(NodeKind::Anim, first);

            Advance();

            const uint32_t node = Make(NodeKind::Anim, Advance());
            Add(node, Make(NodeKind::Text, first));
            return node;
        }
        break;

    case TokenKind::Dollar:
        if (At(TokenKind::Name, 1)) {
            const uint32_t node = Make(NodeKind::AnimTree, Advance());
            Add(node, Make(NodeKind::Text, Advance()));
            return node;
        }
        break;

    case TokenKind::Hash:
        if (At(TokenKind::Name, 1)) {
            Advance();

            const NodeKind kind = AtWord("animtree") ? NodeKind::AnimTree : NodeKind::Hash;
            return Make(kind, Advance());
        }
        break;

    case TokenKind::LeftParen:
        return ParseParen();

    case TokenKind::LeftBracket:
        return IsPointerCall() ? ParseCall(MakeEmpty()) : ParseArray();

    case TokenKind::LeftBrace:
        return ParseStruct();

    default:
        break;
    }

    Fail(token, "expected an expression before " + Quote(token));
    return MakeEmpty();
}

inline uint32_t Parser::ParseParen()
{
    const Token    open  = Advance();
    const uint32_t first = ParseExpression();

    if (!At(TokenKind::Comma)) {
        Expect(TokenKind::RightParen, "')'");
        return first;
    }

    const uint32_t node = Make(NodeKind::Vector, open);
    Add(node, first);

    while (Accept(TokenKind::Comma))
        Add(node, ParseExpression());

    Expect(TokenKind::RightParen, "')'");

    if (ast.nodes[node].children.size() != 3)
        Fail(open, "a vector takes three values");

    return node;
}

inline uint32_t Parser::ParseArray()
{
    const uint32_t node = Make(NodeKind::Array, Advance());

    while (!At(TokenKind::RightBracket) && !At(TokenKind::End)) {
        const uint32_t value = ParseExpression();

        if (At(TokenKind::Colon)) {
            const uint32_t pair = Make(NodeKind::Pair, Advance());

            Add(pair, value);
            Add(pair, ParseExpression());
            Add(node, pair);
        } else {
            Add(node, value);
        }

        if (!Accept(TokenKind::Comma))
            break;
    }

    Expect(TokenKind::RightBracket, "']'");
    return node;
}

inline uint32_t Parser::ParseStruct()
{
    const uint32_t node = Make(NodeKind::Struct, Advance());

    while (!At(TokenKind::RightBrace) && !At(TokenKind::End)) {
        const uint32_t key  = ParseExpression();
        const uint32_t pair = Make(NodeKind::Pair, Peek());

        Expect(TokenKind::Colon, "':'");
        Add(pair, key);
        Add(pair, ParseExpression());
        Add(node, pair);

        if (!Accept(TokenKind::Comma))
            break;
    }

    Expect(TokenKind::RightBrace, "'}'");
    return node;
}

inline uint32_t Parser::ParseFuncRef()
{
    const Token first = Advance();

    if (!At(TokenKind::DoubleColon)) {
        if (first.kind != TokenKind::Name)
            Fail(first, "expected a function name before " + Quote(Peek()));

        return Make(NodeKind::FuncRef, first);
    }

    Advance();

    if (!At(TokenKind::Name)) {
        Fail(Peek(), "expected a function name before " + Quote(Peek()));
        return MakeEmpty();
    }

    const uint32_t node = Make(NodeKind::FuncRef, Advance());
    Add(node, Make(NodeKind::Text, first));
    return node;
}

inline uint32_t Parser::ParseThread(uint32_t object)
{
    const NodeKind kind = AtWord("thread") ? NodeKind::Thread : NodeKind::ChildThread;
    const uint32_t node = Make(kind, Advance());

    Add(node, ParseCall(object));
    return node;
}

inline uint32_t Parser::ParseCall(uint32_t object)
{
    const bool builtin = IsBuiltinCall();

    if (builtin)
        Advance();

    if (!At(TokenKind::LeftBracket)) {
        Accept(TokenKind::DoubleColon);

        const uint32_t callee = ParseFuncRef();
        const uint32_t node   = Make(NodeKind::Call, ast.nodes[callee].token);

        Add(node, callee);
        Add(node, object);
        ParseArguments(node);
        return node;
    }

    const Token open = Advance();
    Advance();

    const uint32_t callee = ParseExpression();

    Expect(TokenKind::RightBracket, "']]'");
    Expect(TokenKind::RightBracket, "']]'");

    if (builtin || !(Accept(TokenKind::Arrow) || (At(TokenKind::Minus) && At(TokenKind::Greater, 1) && Accept(TokenKind::Minus) && Accept(TokenKind::Greater)))) {
        const uint32_t node = Make(builtin ? NodeKind::BuiltinCall : NodeKind::PointerCall, open);

        Add(node, callee);
        Add(node, object);
        ParseArguments(node);
        return node;
    }

    if (KindOf(object) != NodeKind::Empty)
        Fail(open, "a class method call takes no object before '[['");

    const uint32_t node = Make(NodeKind::ClassCall, open);

    Add(node, ParseName("a method name"));
    Add(node, callee);
    ParseArguments(node);
    return node;
}

inline void Parser::ParseArguments(uint32_t node)
{
    if (!Expect(TokenKind::LeftParen, "'('"))
        return;

    bool more = !At(TokenKind::RightParen);

    while (more) {
        const Token first = Peek();
        uint32_t    value = At(TokenKind::Ellipsis) ? Make(NodeKind::Forward, Advance()) : ParseExpression();

        if (KindOf(value) != NodeKind::Forward && At(TokenKind::Ellipsis)) {
            const uint32_t unpack = Make(NodeKind::Unpack, Advance());

            Add(unpack, value);
            value = unpack;
        }

        const bool spread = KindOf(value) == NodeKind::Forward || KindOf(value) == NodeKind::Unpack;

        Add(node, value);
        more = Accept(TokenKind::Comma);

        if (more && spread)
            Fail(first, "forwarded and unpacked parameters have to be last");
    }

    Expect(TokenKind::RightParen, "')'");
}

inline uint32_t Parser::ParseInterpolated()
{
    const Token            token = Advance();
    const uint32_t         node  = Make(NodeKind::Interpolated, token);
    const std::string_view body  = token.text.substr(2, token.text.size() - 3);
    size_t                 start = 0;

    for (size_t i = 0; i <= body.size(); i++) {
        const char c = i < body.size() ? body[i] : '{';

        if (c == '\\' || ((c == '{' || c == '}') && i + 1 < body.size() && body[i + 1] == c)) {
            i++;
            continue;
        }

        if (c != '{' && c != '}')
            continue;

        if (i > start)
            Add(node, Make(NodeKind::Text, { TokenKind::String, body.substr(start, i - start), token.line, token.column }));

        if (i >= body.size())
            break;

        size_t close = std::string_view::npos;
        int    open  = c == '{' ? 1 : 0;

        for (size_t j = i + 1; open && j < body.size(); j++) {
            if (body[j] == '"') {
                for (j++; j < body.size() && body[j] != '"'; j++)
                    if (body[j] == '\\')
                        j++;
            } else if (body[j] == '{') {
                open++;
            } else if (body[j] == '}' && --open == 0) {
                close = j;
            }
        }

        if (close == std::string_view::npos) {
            Fail(token, c == '{' ? "'{' is never closed in this string" : "'}' without '{' in this string, write '}}' for a plain one");
            break;
        }

        std::vector<Token> inner = Lex(body.substr(i + 1, close - i - 1));

        for (Token& piece : inner) {
            piece.line   = token.line;
            piece.column = token.column;
        }

        Parser part = { inner, ast };

        part.depth = depth;
        part.MatchBrackets();
        Add(node, part.ParseExpression());

        if (!part.At(TokenKind::End))
            part.Fail(part.Peek(), "expected '}' before " + Quote(part.Peek()) + " in this string");

        start = close + 1;
        i     = close;
    }

    return node;
}
