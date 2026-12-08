#pragma once

enum class TokenKind : uint8_t {
    End,
    Invalid,
    Name,
    Path,
    Integer,
    Float,
    String,
    DevBegin,
    DevEnd,
    LeftParen,
    RightParen,
    LeftBrace,
    RightBrace,
    LeftBracket,
    RightBracket,
    Comma,
    Semicolon,
    Colon,
    DoubleColon,
    Dot,
    Ellipsis,
    Arrow,
    Question,
    DoubleQuestion,
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Ampersand,
    Pipe,
    Caret,
    Tilde,
    Bang,
    Less,
    Greater,
    Assign,
    Increment,
    Decrement,
    ShiftLeft,
    ShiftRight,
    LogicalAnd,
    LogicalOr,
    Equal,
    NotEqual,
    StrictEqual,
    StrictNotEqual,
    LessEqual,
    GreaterEqual,
    PlusAssign,
    MinusAssign,
    StarAssign,
    SlashAssign,
    PercentAssign,
    AndAssign,
    OrAssign,
    XorAssign,
    ShiftLeftAssign,
    ShiftRightAssign,
    Hash,
    At,
    Dollar,
    Count
};

inline constexpr const char* g_tokenNames[] = {
    "End",
    "Invalid",
    "Name",
    "Path",
    "Integer",
    "Float",
    "String",
    "DevBegin",
    "DevEnd",
    "LeftParen",
    "RightParen",
    "LeftBrace",
    "RightBrace",
    "LeftBracket",
    "RightBracket",
    "Comma",
    "Semicolon",
    "Colon",
    "DoubleColon",
    "Dot",
    "Ellipsis",
    "Arrow",
    "Question",
    "DoubleQuestion",
    "Plus",
    "Minus",
    "Star",
    "Slash",
    "Percent",
    "Ampersand",
    "Pipe",
    "Caret",
    "Tilde",
    "Bang",
    "Less",
    "Greater",
    "Assign",
    "Increment",
    "Decrement",
    "ShiftLeft",
    "ShiftRight",
    "LogicalAnd",
    "LogicalOr",
    "Equal",
    "NotEqual",
    "StrictEqual",
    "StrictNotEqual",
    "LessEqual",
    "GreaterEqual",
    "PlusAssign",
    "MinusAssign",
    "StarAssign",
    "SlashAssign",
    "PercentAssign",
    "AndAssign",
    "OrAssign",
    "XorAssign",
    "ShiftLeftAssign",
    "ShiftRightAssign",
    "Hash",
    "At",
    "Dollar",
};

static_assert(sizeof(g_tokenNames) / sizeof(g_tokenNames[0]) == (size_t)TokenKind::Count);

struct Token {
    TokenKind        kind;
    std::string_view text;
    int              line;
    int              column;
};

struct Operator {
    std::string_view text;
    TokenKind        kind;
};

inline constexpr Operator g_operators[] = {
    { "<<=", TokenKind::ShiftLeftAssign },
    { ">>=", TokenKind::ShiftRightAssign },
    { "===", TokenKind::StrictEqual },
    { "!==", TokenKind::StrictNotEqual },
    { "...", TokenKind::Ellipsis },
    { "/#",  TokenKind::DevBegin },
    { "#/",  TokenKind::DevEnd },
    { "::",  TokenKind::DoubleColon },
    { "->",  TokenKind::Arrow },
    { "??",  TokenKind::DoubleQuestion },
    { "++",  TokenKind::Increment },
    { "--",  TokenKind::Decrement },
    { "<<",  TokenKind::ShiftLeft },
    { ">>",  TokenKind::ShiftRight },
    { "&&",  TokenKind::LogicalAnd },
    { "||",  TokenKind::LogicalOr },
    { "==",  TokenKind::Equal },
    { "!=",  TokenKind::NotEqual },
    { "<=",  TokenKind::LessEqual },
    { ">=",  TokenKind::GreaterEqual },
    { "+=",  TokenKind::PlusAssign },
    { "-=",  TokenKind::MinusAssign },
    { "*=",  TokenKind::StarAssign },
    { "/=",  TokenKind::SlashAssign },
    { "%=",  TokenKind::PercentAssign },
    { "&=",  TokenKind::AndAssign },
    { "|=",  TokenKind::OrAssign },
    { "^=",  TokenKind::XorAssign },
    { "(",   TokenKind::LeftParen },
    { ")",   TokenKind::RightParen },
    { "{",   TokenKind::LeftBrace },
    { "}",   TokenKind::RightBrace },
    { "[",   TokenKind::LeftBracket },
    { "]",   TokenKind::RightBracket },
    { ",",   TokenKind::Comma },
    { ";",   TokenKind::Semicolon },
    { ":",   TokenKind::Colon },
    { ".",   TokenKind::Dot },
    { "?",   TokenKind::Question },
    { "+",   TokenKind::Plus },
    { "-",   TokenKind::Minus },
    { "*",   TokenKind::Star },
    { "/",   TokenKind::Slash },
    { "%",   TokenKind::Percent },
    { "&",   TokenKind::Ampersand },
    { "|",   TokenKind::Pipe },
    { "^",   TokenKind::Caret },
    { "~",   TokenKind::Tilde },
    { "!",   TokenKind::Bang },
    { "<",   TokenKind::Less },
    { ">",   TokenKind::Greater },
    { "=",   TokenKind::Assign },
    { "#",   TokenKind::Hash },
    { "@",   TokenKind::At },
    { "$",   TokenKind::Dollar },
};

inline constexpr const char* TokenName(TokenKind kind)
{
    return kind < TokenKind::Count ? g_tokenNames[(size_t)kind] : "?";
}

inline constexpr bool IsNameStart(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

inline constexpr bool IsDigit(char c)
{
    return c >= '0' && c <= '9';
}

inline constexpr bool IsHexDigit(char c)
{
    return IsDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

inline constexpr bool IsNameChar(char c)
{
    return IsNameStart(c) || IsDigit(c);
}

inline constexpr bool ScriptExtension(std::string_view text)
{
    if (text.size() != 3 || (text[1] != 's' && text[1] != 'S') || (text[2] != 'c' && text[2] != 'C'))
        return false;

    return text[0] == 'g' || text[0] == 'G' || text[0] == 'c' || text[0] == 'C';
}

inline constexpr bool IsStringPrefix(char c)
{
    return c == '#' || c == '@' || c == '%' || c == '&' || c == '$';
}

struct Lexer {
    std::string_view source;
    size_t           pos    = 0;
    int              line   = 1;
    int              column = 1;

    char Peek(size_t ahead = 0) const
    {
        return pos + ahead < source.size() ? source[pos + ahead] : '\0';
    }

    void Advance(size_t count = 1)
    {
        for (; count && pos < source.size(); count--, pos++) {
            if (source[pos] == '\n') {
                line++;
                column = 1;
            } else {
                column++;
            }
        }
    }

    bool SkipBlank()
    {
        for (;;) {
            const char c = Peek();

            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                Advance();
            } else if (c == '/' && Peek(1) == '/') {
                while (pos < source.size() && Peek() != '\n')
                    Advance();
            } else if (c == '/' && Peek(1) == '*') {
                const size_t end = source.find("*/", pos + 2);
                if (end == std::string_view::npos)
                    return false;

                Advance(end + 2 - pos);
            } else {
                return true;
            }
        }
    }

    size_t StringLength() const
    {
        size_t prefix = 0;

        if (IsStringPrefix(Peek())) {
            prefix = 1;
            while (prefix < 3 && IsNameStart(Peek(prefix)))
                prefix++;
        } else if (IsNameStart(Peek()) && Peek(1) == '"') {
            prefix = 1;
        }

        if (Peek(prefix) != '"')
            return 0;

        const bool spliced = Peek() == '$';
        int        depth   = 0;

        for (size_t i = pos + prefix + 1; i < source.size() && source[i] != '\n'; i++) {
            const char c = source[i];

            if (c == '\\') {
                i++;
            } else if (spliced && !depth && (c == '{' || c == '}') && i + 1 < source.size() && source[i + 1] == c) {
                i++;
            } else if (spliced && c == '{') {
                depth++;
            } else if (spliced && c == '}' && depth) {
                depth--;
            } else if (c == '"' && depth) {
                for (i++; i < source.size() && source[i] != '"' && source[i] != '\n'; i++)
                    if (source[i] == '\\')
                        i++;
            } else if (c == '"') {
                return i + 1 - pos;
            }
        }

        return std::string_view::npos;
    }

    size_t NumberLength(TokenKind& kind) const
    {
        size_t n = 0;
        kind = TokenKind::Integer;

        if (Peek() == '0' && (Peek(1) == 'x' || Peek(1) == 'X') && IsHexDigit(Peek(2))) {
            n = 2;
            while (IsHexDigit(Peek(n)))
                n++;
        } else if (Peek() == '0' && (Peek(1) == 'b' || Peek(1) == 'B') && (Peek(2) == '0' || Peek(2) == '1')) {
            n = 2;
            while (Peek(n) == '0' || Peek(n) == '1')
                n++;
        } else {
            while (IsDigit(Peek(n)))
                n++;

            if (Peek(n) == '.' && (IsDigit(Peek(n + 1)) || (n && !IsNameStart(Peek(n + 1)) && Peek(n + 1) != '.'))) {
                kind = TokenKind::Float;
                n++;
                while (IsDigit(Peek(n)))
                    n++;
            }

            if (n && (Peek(n) == 'e' || Peek(n) == 'E')) {
                const size_t sign = Peek(n + 1) == '+' || Peek(n + 1) == '-' ? 1 : 0;

                if (IsDigit(Peek(n + 1 + sign))) {
                    kind = TokenKind::Float;
                    n += 1 + sign;
                    while (IsDigit(Peek(n)))
                        n++;
                }
            }
        }

        if (!n)
            return 0;

        if (IsNameChar(Peek(n))) {
            kind = TokenKind::Invalid;
            while (IsNameChar(Peek(n)))
                n++;
        }

        return n;
    }

    size_t NameLength(TokenKind& kind) const
    {
        size_t n = 0;
        kind = TokenKind::Name;

        while (IsNameChar(Peek(n)))
            n++;

        while (Peek(n) == '\\' && IsNameStart(Peek(n + 1))) {
            kind = TokenKind::Path;
            n++;
            while (IsNameChar(Peek(n)))
                n++;
        }

        if (kind == TokenKind::Path && Peek(n) == '.' && ScriptExtension(source.substr(pos + n + 1, 3)) && !IsNameChar(Peek(n + 4)))
            n += 4;

        return n;
    }

    Token Next()
    {
        if (!SkipBlank()) {
            const Token token = { TokenKind::Invalid, source.substr(pos, 2), line, column };
            Advance(source.size() - pos);
            return token;
        }

        Token token = { TokenKind::End, source.substr(pos, 0), line, column };
        size_t length = 0;

        if (pos >= source.size())
            return token;

        const char c = Peek();

        if (const size_t string = StringLength()) {
            token.kind = string == std::string_view::npos ? TokenKind::Invalid : TokenKind::String;
            length = string == std::string_view::npos ? source.find('\n', pos) - pos : string;
            length = length > source.size() - pos ? source.size() - pos : length;
        } else if (IsDigit(c) || (c == '.' && IsDigit(Peek(1)))) {
            length = NumberLength(token.kind);
        } else if (IsNameStart(c)) {
            length = NameLength(token.kind);
        } else {
            token.kind = TokenKind::Invalid;
            length = 1;

            for (const Operator& op : g_operators) {
                if (source.substr(pos, op.text.size()) == op.text) {
                    token.kind = op.kind;
                    length = op.text.size();
                    break;
                }
            }
        }

        token.text = source.substr(pos, length);
        Advance(length);
        return token;
    }
};

inline std::vector<Token> Lex(std::string_view source)
{
    if (source.substr(0, 3) == "\xEF\xBB\xBF")
        source.remove_prefix(3);

    Lexer lexer = { source };
    std::vector<Token> tokens;

    for (;;) {
        tokens.push_back(lexer.Next());
        if (tokens.back().kind == TokenKind::End)
            return tokens;
    }
}
