#pragma once

#include "Parser/Core.h"
#include "Parser/Items.h"
#include "Parser/Statements.h"
#include "Parser/Expressions.h"

inline constexpr bool IsStringSign(TokenKind kind)
{
    return kind == TokenKind::At || kind == TokenKind::Percent || kind == TokenKind::Hash || kind == TokenKind::Dollar || kind == TokenKind::Ampersand;
}

inline bool Touches(const Token& a, const Token& b)
{
    return a.text.data() + a.text.size() == b.text.data();
}

inline Token Joined(const Token& first, const Token& last, TokenKind kind)
{
    return { kind, { first.text.data(), (size_t)(last.text.data() + last.text.size() - first.text.data()) }, first.line, first.column };
}

inline std::vector<Token> JoinTokens(const std::vector<Token>& tokens)
{
    std::vector<Token> joined;

    for (size_t i = 0; i < tokens.size(); i++) {
        const Token& a     = tokens[i];
        const bool   more  = i + 1 < tokens.size();
        const Token& b     = tokens[more ? i + 1 : i];
        const bool   first = i == 0 || tokens[i - 1].line < a.line;
        const bool   last  = i + 2 >= tokens.size() || tokens[i + 2].line > b.line;
        size_t       end   = i;

        while (a.kind == TokenKind::Name && end + 2 < tokens.size() && tokens[end + 1].kind == TokenKind::Slash && tokens[end + 2].kind == TokenKind::Name && Touches(tokens[end], tokens[end + 1]) && Touches(tokens[end + 1], tokens[end + 2]))
            end += 2;

        if (end > i && end + 1 < tokens.size() && tokens[end + 1].kind == TokenKind::DoubleColon) {
            joined.push_back(Joined(a, tokens[end], TokenKind::Path));
            i = end;
        } else if (more && a.kind == TokenKind::Minus && b.kind == TokenKind::Greater && a.line == b.line) {
            joined.push_back(Joined(a, b, TokenKind::Arrow));
            i++;
        } else if (more && IsStringSign(a.kind) && b.kind == TokenKind::String && b.text.front() == '"' && a.line == b.line) {
            joined.push_back(Joined(a, b, TokenKind::String));
            i++;
        } else if (more && a.kind == TokenKind::Slash && b.kind == TokenKind::Hash && first) {
            joined.push_back(Joined(a, b, TokenKind::DevBegin));
            i++;
        } else if (more && a.kind == TokenKind::Hash && b.kind == TokenKind::Slash && (first || last)) {
            joined.push_back(Joined(a, b, TokenKind::DevEnd));
            i++;
        } else {
            joined.push_back(a);
        }
    }

    return joined;
}

inline void CheckTreeDepth(Ast& ast)
{
    std::vector<std::pair<uint32_t, int>> pending = { { 0, 1 } };
    bool cut = false;

    while (!pending.empty()) {
        const auto [id, depth] = pending.back();
        pending.pop_back();

        Node& node = ast.nodes[id];

        if (depth == g_maxTreeDepth && !node.children.empty()) {
            if (!cut)
                ast.errors.push_back({ node.token.line, node.token.column, "nested too deeply" });

            node.children.clear();
            cut = true;
        }

        for (const uint32_t child : node.children)
            pending.push_back({ child, depth + 1 });
    }
}

inline Ast Parse(const std::vector<Token>& tokens)
{
    const std::vector<Token> joined = JoinTokens(tokens);

    Ast    ast;
    Parser parser = { joined, ast };

    const uint32_t root = parser.Make(NodeKind::File, joined.front());
    parser.MatchBrackets();
    parser.ParseItems(root, TokenKind::End);

    CheckTreeDepth(ast);
    return ast;
}
