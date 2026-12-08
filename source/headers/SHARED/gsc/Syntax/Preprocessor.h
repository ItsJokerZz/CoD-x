#pragma once

struct Branch {
    bool parent;
    bool taken;
    bool closed;
    int  line;
    int  column;
};

inline bool IsSymbol(const std::vector<std::string>& symbols, std::string_view name)
{
    for (const std::string& symbol : symbols)
        if (Lower(symbol) == Lower(name))
            return true;

    return false;
}

inline std::vector<Token> Preprocess(const std::vector<Token>& tokens, std::vector<std::string> symbols, std::vector<ScriptError>& errors)
{
    std::vector<Token>  kept;
    std::vector<Branch> branches;
    bool                active = true;
    int                 shift  = 0;

    for (size_t i = 0; i < tokens.size(); i++) {
        const Token&           token     = tokens[i];
        const bool             directive = token.kind == TokenKind::Hash && i + 1 < tokens.size() && tokens[i + 1].kind == TokenKind::Name;
        const std::string_view word      = directive ? tokens[i + 1].text : std::string_view();

        if (directive && SameWord(word, "line")) {
            const bool numbered = i + 2 < tokens.size() && tokens[i + 2].kind == TokenKind::Integer;

            if (!numbered)
                errors.push_back({ token.line, token.column, "expected a line number after '#line'" });
            else if (active)
                shift = (int)IntegerValue(tokens[i + 2].text) - (token.line + 1);

            i += numbered ? 2 : 1;
        } else if (directive && (SameWord(word, "ifdef") || SameWord(word, "ifndef"))) {
            const bool named = i + 2 < tokens.size() && tokens[i + 2].kind == TokenKind::Name;
            const bool taken = named && IsSymbol(symbols, tokens[i + 2].text) == SameWord(word, "ifdef");

            if (!named)
                errors.push_back({ token.line, token.column, "expected a name after '#" + Lower(word) + "'" });

            branches.push_back({ active, taken, false, token.line, token.column });
            active = active && taken;
            i += named ? 2 : 1;
        } else if (directive && SameWord(word, "else")) {
            if (branches.empty() || branches.back().closed) {
                errors.push_back({ token.line, token.column, "'#else' without '#ifdef'" });
            } else {
                branches.back().closed = true;
                active = branches.back().parent && !branches.back().taken;
            }

            i++;
        } else if (directive && SameWord(word, "endif")) {
            if (branches.empty()) {
                errors.push_back({ token.line, token.column, "'#endif' without '#ifdef'" });
            } else {
                active = branches.back().parent;
                branches.pop_back();
            }

            i++;
        } else if (active && directive && SameWord(word, "define") && i + 2 < tokens.size() && tokens[i + 2].kind == TokenKind::Name
                   && tokens[i + 2].line == token.line && (i + 3 >= tokens.size() || tokens[i + 3].line != token.line || tokens[i + 3].kind == TokenKind::End)) {
            symbols.push_back(std::string(tokens[i + 2].text));
            i += 2;
        } else if (active || token.kind == TokenKind::End) {
            if (directive && SameWord(word, "define") && i + 2 < tokens.size() && tokens[i + 2].kind == TokenKind::Name)
                symbols.push_back(std::string(tokens[i + 2].text));

            kept.push_back(token);
            kept.back().line += shift;
        }
    }

    for (const Branch& branch : branches)
        errors.push_back({ branch.line, branch.column, "'#ifdef' without '#endif'" });

    return kept;
}

inline Ast ParseScript(std::string_view source, const std::vector<std::string>& symbols)
{
    std::vector<ScriptError> errors;
    const std::vector<Token> tokens = Preprocess(Lex(source), symbols, errors);

    Ast ast = Parse(tokens);

    ast.errors.insert(ast.errors.begin(), errors.begin(), errors.end());
    return ast;
}
