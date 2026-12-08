#pragma once

inline constexpr int g_maxDepth     = 256;
inline constexpr int g_maxTreeDepth = 1024;

struct BinaryOperator {
    TokenKind kind;
    int       precedence;
};

inline constexpr BinaryOperator g_binaryOperators[] = {
    { TokenKind::LogicalOr,      1 },
    { TokenKind::LogicalAnd,     2 },
    { TokenKind::Pipe,           3 },
    { TokenKind::Caret,          4 },
    { TokenKind::Ampersand,      5 },
    { TokenKind::Equal,          6 },
    { TokenKind::NotEqual,       6 },
    { TokenKind::StrictEqual,    6 },
    { TokenKind::StrictNotEqual, 6 },
    { TokenKind::Less,           7 },
    { TokenKind::Greater,        7 },
    { TokenKind::LessEqual,      7 },
    { TokenKind::GreaterEqual,   7 },
    { TokenKind::ShiftLeft,      8 },
    { TokenKind::ShiftRight,     8 },
    { TokenKind::Plus,           9 },
    { TokenKind::Minus,          9 },
    { TokenKind::Star,           10 },
    { TokenKind::Slash,          10 },
    { TokenKind::Percent,        10 },
};

enum class DirectiveForm : uint8_t {
    Path,
    Call,
    Line
};

struct Directive {
    std::string_view name;
    NodeKind         kind;
    DirectiveForm    form;
};

inline constexpr Directive g_directives[] = {
    { "include",        NodeKind::Include,       DirectiveForm::Path },
    { "using",          NodeKind::Using,         DirectiveForm::Path },
    { "insert",         NodeKind::Insert,        DirectiveForm::Path },
    { "namespace",      NodeKind::Namespace,     DirectiveForm::Path },
    { "using_animtree", NodeKind::UsingAnimtree, DirectiveForm::Call },
    { "precache",       NodeKind::Precache,      DirectiveForm::Call },
};

inline constexpr int BinaryPrecedence(TokenKind kind)
{
    for (const BinaryOperator& op : g_binaryOperators)
        if (op.kind == kind)
            return op.precedence;

    return 0;
}

inline constexpr bool IsAssignOperator(TokenKind kind)
{
    return kind == TokenKind::Assign || (kind >= TokenKind::PlusAssign && kind <= TokenKind::ShiftRightAssign);
}

inline constexpr bool IsCallKind(NodeKind kind)
{
    switch (kind) {
    case NodeKind::Call:
    case NodeKind::PointerCall:
    case NodeKind::BuiltinCall:
    case NodeKind::ClassCall:
    case NodeKind::Thread:
    case NodeKind::ChildThread:
        return true;

    default:
        return false;
    }
}

inline constexpr bool IsTargetKind(NodeKind kind)
{
    return kind == NodeKind::Name || kind == NodeKind::Field || kind == NodeKind::DynamicField || kind == NodeKind::Index;
}

inline constexpr bool SameWord(std::string_view text, std::string_view word)
{
    if (text.size() != word.size())
        return false;

    for (size_t i = 0; i < text.size(); i++) {
        const char c = text[i] >= 'A' && text[i] <= 'Z' ? (char)(text[i] + ('a' - 'A')) : text[i];
        if (c != word[i])
            return false;
    }

    return true;
}

inline std::string Quote(const Token& token)
{
    if (token.kind == TokenKind::End)
        return "the end of the file";

    return "'" + std::string(token.text) + "'";
}

struct Parser {
    const std::vector<Token>& tokens;
    Ast&                      ast;
    size_t                    pos    = 0;
    size_t                    failed = 0;
    int                       depth  = 0;
    bool                      panic  = false;
    std::vector<size_t>       closers;

    const Token& Peek(size_t ahead = 0) const
    {
        return pos + ahead < tokens.size() ? tokens[pos + ahead] : tokens.back();
    }

    bool At(TokenKind kind, size_t ahead = 0) const
    {
        return Peek(ahead).kind == kind;
    }

    bool AtWord(std::string_view word, size_t ahead = 0) const
    {
        return At(TokenKind::Name, ahead) && SameWord(Peek(ahead).text, word);
    }

    Token Advance()
    {
        const Token token = Peek();
        if (pos + 1 < tokens.size())
            pos++;

        return token;
    }

    bool Accept(TokenKind kind)
    {
        if (!At(kind))
            return false;

        Advance();
        return true;
    }

    void Fail(const Token& token, const std::string& message)
    {
        if (!panic) {
            ast.errors.push_back({ token.line, token.column, message });
            failed = pos;
        }

        panic = true;
    }

    bool Expect(TokenKind kind, const char* what)
    {
        if (Accept(kind))
            return true;

        Fail(Peek(), std::string("expected ") + what + " before " + Quote(Peek()));
        return false;
    }

    void Recover()
    {
        const TokenKind previous = pos ? tokens[pos - 1].kind : TokenKind::End;
        const bool      finished = pos > failed && (previous == TokenKind::Semicolon || previous == TokenKind::RightBrace);

        int braces = 0;

        while (!finished && !At(TokenKind::End)) {
            const TokenKind kind = Peek().kind;

            if (kind == TokenKind::RightBrace && !braces)
                break;

            Advance();

            if (kind == TokenKind::LeftBrace)
                braces++;
            else if (kind == TokenKind::RightBrace && --braces == 0)
                break;
            else if (kind == TokenKind::Semicolon && !braces)
                break;
        }

        panic = false;
    }

    bool Enter()
    {
        if (depth < g_maxDepth) {
            depth++;
            return true;
        }

        Fail(Peek(), "nested too deeply");
        return false;
    }

    uint32_t Make(NodeKind kind, Token token)
    {
        ast.nodes.push_back({ kind, token, {} });
        return (uint32_t)ast.nodes.size() - 1;
    }

    void Add(uint32_t parent, uint32_t child)
    {
        ast.nodes[parent].children.push_back(child);
    }

    NodeKind KindOf(uint32_t node) const
    {
        return ast.nodes[node].kind;
    }

    bool IsTarget(uint32_t node, bool unpack) const
    {
        if (IsTargetKind(KindOf(node)))
            return true;
        if (!unpack || KindOf(node) != NodeKind::Array || ast.nodes[node].children.empty())
            return false;

        for (const uint32_t child : ast.nodes[node].children)
            if (!IsTargetKind(KindOf(child)))
                return false;

        return true;
    }

    uint32_t MakeEmpty()
    {
        return Make(NodeKind::Empty, Peek());
    }

    uint32_t ParseName(const char* what)
    {
        if (At(TokenKind::Name))
            return Make(NodeKind::Name, Advance());

        Fail(Peek(), std::string("expected ") + what + " before " + Quote(Peek()));
        return MakeEmpty();
    }

    void MatchBrackets()
    {
        std::vector<size_t> open;

        closers.assign(tokens.size(), 0);

        for (size_t i = 0; i < tokens.size(); i++) {
            if (tokens[i].kind == TokenKind::LeftBracket) {
                open.push_back(i);
            } else if (tokens[i].kind == TokenKind::RightBracket && !open.empty()) {
                closers[open.back()] = i;
                open.pop_back();
            }
        }
    }

    size_t MatchBracket(size_t ahead) const
    {
        const size_t close = pos + ahead < closers.size() ? closers[pos + ahead] : 0;
        return close ? close - pos : 0;
    }

    bool IsPointerCall(size_t ahead = 0) const
    {
        if (!At(TokenKind::LeftBracket, ahead) || !At(TokenKind::LeftBracket, ahead + 1))
            return false;

        const size_t close = MatchBracket(ahead + 1);
        return close && At(TokenKind::RightBracket, close + 1) && (At(TokenKind::LeftParen, close + 2) || At(TokenKind::Arrow, close + 2));
    }

    bool IsBuiltinCall(size_t ahead = 0) const
    {
        return (AtWord("call", ahead) || AtWord("builtin", ahead)) && IsPointerCall(ahead + 1);
    }

    bool IsCallee(size_t ahead = 0) const
    {
        if (At(TokenKind::Name, ahead) && At(TokenKind::LeftParen, ahead + 1))
            return true;

        const bool rooted = At(TokenKind::DoubleColon, ahead) && (At(TokenKind::Name, ahead + 1) || At(TokenKind::Path, ahead + 1));

        if (rooted && At(TokenKind::DoubleColon, ahead + 2) && At(TokenKind::Name, ahead + 3) && At(TokenKind::LeftParen, ahead + 4))
            return true;

        const bool scope = At(TokenKind::Name, ahead) || At(TokenKind::Path, ahead);
        if (scope && At(TokenKind::DoubleColon, ahead + 1) && At(TokenKind::Name, ahead + 2) && At(TokenKind::LeftParen, ahead + 3))
            return true;

        return IsPointerCall(ahead) || IsBuiltinCall(ahead);
    }

    bool IsFunctionModifier(size_t ahead = 0) const
    {
        return AtWord("private", ahead) || AtWord("autoexec", ahead) || AtWord("event_handler", ahead);
    }

    bool IsFunction() const
    {
        size_t ahead = 0;

        for (;;) {
            const bool event = AtWord("event_handler", ahead) && At(TokenKind::LeftBracket, ahead + 1) && At(TokenKind::Name, ahead + 2) && At(TokenKind::RightBracket, ahead + 3);

            if (!event && !(IsFunctionModifier(ahead) && At(TokenKind::Name, ahead + 1)))
                break;

            ahead += event ? 4 : 1;
        }

        if (AtWord("function", ahead) && At(TokenKind::Name, ahead + 1))
            return true;

        return At(TokenKind::Name, ahead) && At(TokenKind::LeftParen, ahead + 1);
    }

    bool IsThread(size_t ahead = 0) const
    {
        return (AtWord("thread", ahead) || AtWord("childthread", ahead)) && IsCallee(ahead + 1);
    }

    void     ParseItems(uint32_t parent, TokenKind end);
    void     ParseItem(uint32_t parent);
    void     ParseDirective(uint32_t parent);
    void     ParseFunction(uint32_t parent);
    void     ParseMethod(uint32_t parent, NodeKind kind);
    void     ParseClass(uint32_t parent);
    void     ParseEnum(uint32_t parent);
    uint32_t ParseParams();

    void     ParseStatements(uint32_t parent, TokenKind end);
    uint32_t ParseStatement();
    uint32_t ParseKeyword();
    uint32_t ParseBlock();
    uint32_t ParseIf();
    uint32_t ParseIfHead();
    uint32_t ParseWhile();
    uint32_t ParseDoWhile();
    uint32_t ParseFor();
    uint32_t ParseForeach();
    uint32_t ParseSwitch();
    uint32_t ParseSimple();

    uint32_t ParseExpression();
    uint32_t ParseBinary(int minimum);
    uint32_t ParseUnary();
    uint32_t ParsePostfix(uint32_t node);
    uint32_t ParsePrimary();
    uint32_t ParseParen();
    uint32_t ParseArray();
    uint32_t ParseStruct();
    uint32_t ParseInterpolated();
    uint32_t ParseFuncRef();
    uint32_t ParseThread(uint32_t object);
    uint32_t ParseCall(uint32_t object);
    void     ParseArguments(uint32_t node);
};
