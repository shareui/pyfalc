#include "lexer.hpp"
#include <cctype>
#include <unordered_map>

namespace falc {

static const std::unordered_map<std::string, TokenKind> KEYWORDS = {
    {"set",        TokenKind::KwSet},
    {"static",     TokenKind::KwStatic},
    {"fun",        TokenKind::KwFun},
    {"pure",       TokenKind::KwPure},
    {"async",      TokenKind::KwAsync},
    {"return",     TokenKind::KwReturn},
    {"recur",      TokenKind::KwRecur},
    {"space",      TokenKind::KwSpace},
    {"if",         TokenKind::KwIf},
    {"elif",       TokenKind::KwElif},
    {"else",       TokenKind::KwElse},
    {"while",      TokenKind::KwWhile},
    {"for",        TokenKind::KwFor},
    {"loop",       TokenKind::KwLoop},
    {"break",      TokenKind::KwBreak},
    {"continue",   TokenKind::KwContinue},
    {"switch",     TokenKind::KwSwitch},
    {"class",      TokenKind::KwClass},
    {"from",       TokenKind::KwFrom},
    {"interface",  TokenKind::KwInterface},
    {"enum",       TokenKind::KwEnum},
    {"exportable", TokenKind::KwExportable},
    {"import",     TokenKind::KwImport},
    {"use",        TokenKind::KwUse},
    {"alias",      TokenKind::KwAlias},
    {"in",         TokenKind::KwIn},
    {"is",         TokenKind::KwIs},
    {"sus",        TokenKind::KwSus},
    {"catch",      TokenKind::KwCatch},
    {"panic",      TokenKind::KwPanic},
    {"await",      TokenKind::KwAwait},
    {"spawn",      TokenKind::KwSpawn},
    {"all",        TokenKind::KwAll},
    {"any",        TokenKind::KwAny},
    {"timeout",    TokenKind::KwTimeout},
    {"this",       TokenKind::KwThis},
    {"super",      TokenKind::KwSuper},
    {"py",         TokenKind::KwPy},
    {"metainfo",   TokenKind::KwMetainfo},
    {"true",       TokenKind::BoolLit},
    {"false",      TokenKind::BoolLit},
    {"null",       TokenKind::NullLit},
};

Lexer::Lexer(std::string source)
    : src(std::move(source)), pos(0), line(1) {}

char Lexer::peek() const {
    if (atEnd()) return '\0';
    return src[pos];
}

char Lexer::peekAt(int offset) const {
    int i = pos + offset;
    if (i < 0 || i >= static_cast<int>(src.size())) return '\0';
    return src[i];
}

char Lexer::advance() {
    char c = src[pos++];
    if (c == '\n') line++;
    return c;
}

bool Lexer::atEnd() const {
    return pos >= static_cast<int>(src.size());
}

void Lexer::skipWhitespace() {
    while (!atEnd() && std::isspace(peek())) {
        advance();
    }
}

void Lexer::skipLineComment() {
    // already consumed
    while (!atEnd() && peek() != '\n') advance();
}

void Lexer::skipBlockComment() {
    // already consumed
    while (!atEnd()) {
        if (peek() == '*' && peekAt(1) == '/') {
            advance(); advance();
            return;
        }
        advance();
    }
    throw LexError("unterminated block comment", line);
}

TokenKind Lexer::identKind(const std::string& s) const {
    auto it = KEYWORDS.find(s);
    if (it != KEYWORDS.end()) return it->second;
    return TokenKind::Ident;
}

Token Lexer::readNumber() {
    int startLine = line;
    std::string val;
    bool isFloat = false;

    while (!atEnd() && std::isdigit(peek())) {
        val += advance();
    }

    if (!atEnd() && peek() == '.' && std::isdigit(peekAt(1))) {
        isFloat = true;
        val += advance(); // consume '.'
        while (!atEnd() && std::isdigit(peek())) {
            val += advance();
        }
    }

    return Token(isFloat ? TokenKind::FloatLit : TokenKind::IntLit, val, startLine);
}

Token Lexer::readChar() {
    int startLine = line;
    advance(); // consume opening '
    if (atEnd()) throw LexError("unterminated char literal", startLine);

    std::string val;
    if (peek() == '\\') {
        advance();
        if (atEnd()) throw LexError("unterminated escape in char literal", startLine);
        char esc = advance();
        switch (esc) {
            case 'n':  val = "\n"; break;
            case 't':  val = "\t"; break;
            case '\\': val = "\\"; break;
            case '\'': val = "'";  break;
            default:   val = std::string(1, esc);
        }
    } else {
        val += advance();
    }

    if (atEnd() || peek() != '\'') {
        throw LexError("unterminated char literal", startLine);
    }
    advance(); // consume closing '
    return Token(TokenKind::CharLit, val, startLine);
}

Token Lexer::readString() {
    int startLine = line;
    advance(); // consume opening "
    std::string val;

    while (!atEnd() && peek() != '"') {
        if (peek() == '\n') throw LexError("unterminated string literal", startLine);

        if (peek() == '\\') {
            advance();
            if (atEnd()) throw LexError("unterminated escape in string", startLine);
            char esc = advance();
            switch (esc) {
                case 'n':  val += '\n'; break;
                case 't':  val += '\t'; break;
                case 'r':  val += '\r'; break;
                case '0':  val += '\0'; break;
                case '\\': val += '\\'; break;
                case '"':  val += '"';  break;
                case '$':  val += "\\$"; break; // escaped interpolation
                case 'u': {
                    std::string hex;
                    for (int i = 0; i < 4 && !atEnd(); i++) hex += advance();
                    if (hex.size() == 4) {
                        unsigned cp = std::stoul(hex, nullptr, 16);
                        if (cp < 0x80) {
                            val += (char)cp;
                        } else if (cp < 0x800) {
                            val += (char)(0xC0 | (cp >> 6));
                            val += (char)(0x80 | (cp & 0x3F));
                        } else {
                            val += (char)(0xE0 | (cp >> 12));
                            val += (char)(0x80 | ((cp >> 6) & 0x3F));
                            val += (char)(0x80 | (cp & 0x3F));
                        }
                    }
                    break;
                }
                default:   val += esc;
            }
        } else if (peek() == '$' && peekAt(1) == '{') {
            val += "${";
            advance(); advance();
            // read until matching }
            int depth = 1;
            while (!atEnd() && depth > 0) {
                char c = peek();
                if (c == '{') depth++;
                else if (c == '}') { depth--; if (depth == 0) break; }
                val += advance();
            }
            if (atEnd()) throw LexError("unterminated string interpolation", startLine);
            val += '}';
            advance(); // consume closing }
        } else {
            val += advance();
        }
    }

    if (atEnd()) throw LexError("unterminated string literal", startLine);
    advance(); // consume closing "
    return Token(TokenKind::StringLit, val, startLine);
}

Token Lexer::readMultilineString() {
    int startLine = line;
    // consume """
    advance(); advance(); advance();
    std::string val;

    while (!atEnd()) {
        if (peek() == '"' && peekAt(1) == '"' && peekAt(2) == '"') {
            advance(); advance(); advance();
            return Token(TokenKind::MultilineStringLit, val, startLine);
        }

        if (peek() == '\\') {
            advance();
            if (atEnd()) throw LexError("unterminated escape in multiline string", startLine);
            char esc = advance();
            switch (esc) {
                case 'n':  val += '\n'; break;
                case 't':  val += '\t'; break;
                case 'r':  val += '\r'; break;
                case '0':  val += '\0'; break;
                case '\\': val += '\\'; break;
                case '"':  val += '"';  break;
                case '$':  val += "\\$"; break;
                case 'u': {
                    // \uXXXX
                    std::string hex;
                    for (int i = 0; i < 4 && !atEnd(); i++) hex += advance();
                    if (hex.size() == 4) {
                        unsigned cp = std::stoul(hex, nullptr, 16);
                        // encode as UTF-8
                        if (cp < 0x80) {
                            val += (char)cp;
                        } else if (cp < 0x800) {
                            val += (char)(0xC0 | (cp >> 6));
                            val += (char)(0x80 | (cp & 0x3F));
                        } else {
                            val += (char)(0xE0 | (cp >> 12));
                            val += (char)(0x80 | ((cp >> 6) & 0x3F));
                            val += (char)(0x80 | (cp & 0x3F));
                        }
                    }
                    break;
                }
                default: val += esc; break;
            }
        } else if (peek() == '$' && peekAt(1) == '{') {
            val += "${";
            advance(); advance();
            int depth = 1;
            while (!atEnd() && depth > 0) {
                char c = peek();
                if (c == '{') depth++;
                else if (c == '}') { depth--; if (depth == 0) break; }
                val += advance();
            }
            if (atEnd()) throw LexError("unterminated string interpolation", startLine);
            val += '}';
            advance();
        } else {
            val += advance();
        }
    }
    throw LexError("unterminated multiline string", startLine);
}

Token Lexer::readIdentOrKeyword() {
    int startLine = line;
    std::string val;
    while (!atEnd() && (std::isalnum(peek()) || peek() == '_')) {
        val += advance();
    }
    return Token(identKind(val), val, startLine);
}

Token Lexer::nextToken() {
    skipWhitespace();
    if (atEnd()) return Token(TokenKind::Eof, "", line);

    int startLine = line;
    char c = peek();

    // comments
    if (c == '/' && peekAt(1) == '/') {
        advance(); advance();
        skipLineComment();
        return nextToken();
    }
    if (c == '/' && peekAt(1) == '*') {
        advance(); advance();
        skipBlockComment();
        return nextToken();
    }

    // multiline string
    if (c == '"' && peekAt(1) == '"' && peekAt(2) == '"') {
        return readMultilineString();
    }

    // string
    if (c == '"') return readString();

    // char
    if (c == '\'') return readChar();

    // number
    if (std::isdigit(c)) return readNumber();

    // ident / keyword
    if (std::isalpha(c) || c == '_') {
        // single _ is Underscore token
        if (c == '_' && (atEnd() || (!std::isalnum(peekAt(1)) && peekAt(1) != '_'))) {
            advance();
            return Token(TokenKind::Underscore, "_", startLine);
        }
        return readIdentOrKeyword();
    }

    advance(); // consume current char

    switch (c) {
        case '+':
            if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::PlusEq, "+=", startLine); }
            return Token(TokenKind::Plus, "+", startLine);
        case '-':
            if (!atEnd() && peek() == '>') { advance(); return Token(TokenKind::Arrow, "->", startLine); }
            if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::MinusEq, "-=", startLine); }
            return Token(TokenKind::Minus, "-", startLine);
        case '*':
            if (!atEnd() && peek() == '*') {
                advance();
                if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::StarStarEq, "**=", startLine); }
                return Token(TokenKind::StarStar, "**", startLine);
            }
            if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::StarEq, "*=", startLine); }
            return Token(TokenKind::Star, "*", startLine);
        case '/':
            if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::SlashEq, "/=", startLine); }
            return Token(TokenKind::Slash, "/", startLine);
        case '%':
            return Token(TokenKind::Percent, "%", startLine);
        case '=':
            if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::EqEq, "==", startLine); }
            return Token(TokenKind::Eq, "=", startLine);
        case '!':
            if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::BangEq, "!=", startLine); }
            return Token(TokenKind::Bang, "!", startLine);
        case '>':
            if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::GtEq, ">=", startLine); }
            return Token(TokenKind::Gt, ">", startLine);
        case '<':
            if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::LtEq, "<=", startLine); }
            return Token(TokenKind::Lt, "<", startLine);
        case '&':
            if (!atEnd() && peek() == '&') { advance(); return Token(TokenKind::AmpAmp, "&&", startLine); }
            throw LexError(std::string("unexpected character '&'"), startLine);
        case '|':
            if (!atEnd() && peek() == '|') { advance(); return Token(TokenKind::PipePipe, "||", startLine); }
            throw LexError(std::string("unexpected character '|'"), startLine);
        case '?': return Token(TokenKind::Question, "?", startLine);
        case ':': return Token(TokenKind::Colon, ":", startLine);
        case '.':
            if (!atEnd() && peek() == '.') {
                advance();
                if (!atEnd() && peek() == '=') { advance(); return Token(TokenKind::DotDotEq, "..=", startLine); }
                return Token(TokenKind::DotDot, "..", startLine);
            }
            return Token(TokenKind::Dot, ".", startLine);
        case ',': return Token(TokenKind::Comma, ",", startLine);
        case ';': return Token(TokenKind::Semicolon, ";", startLine);
        case '{': return Token(TokenKind::LBrace, "{", startLine);
        case '}': return Token(TokenKind::RBrace, "}", startLine);
        case '(': return Token(TokenKind::LParen, "(", startLine);
        case ')': return Token(TokenKind::RParen, ")", startLine);
        case '[': return Token(TokenKind::LBracket, "[", startLine);
        case ']': return Token(TokenKind::RBracket, "]", startLine);
        default:
            throw LexError(std::string("unexpected character '") + c + "'", startLine);
    }
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        Token t = nextToken();
        tokens.push_back(t);
        if (t.kind == TokenKind::Eof) break;
    }
    return tokens;
}

}
