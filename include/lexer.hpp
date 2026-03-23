#pragma once

#include "token.hpp"
#include <string>
#include <vector>
#include <stdexcept>

namespace falc {

struct LexError : std::runtime_error {
    int line;
    LexError(const std::string& msg, int line)
        : std::runtime_error(msg), line(line) {}
};

class Lexer {
public:
    explicit Lexer(std::string source);
    std::vector<Token> tokenize();

private:
    std::string src;
    int pos;
    int line;

    char peek() const;
    char peekAt(int offset) const;
    char advance();
    bool atEnd() const;

    void skipWhitespace();
    void skipLineComment();
    void skipBlockComment();

    Token nextToken();

    Token readString();
    Token readMultilineString();
    Token readChar();
    Token readNumber();
    Token readIdentOrKeyword();

    // checks for keyword, returns Ident if not found
    TokenKind identKind(const std::string& s) const;
};

}
