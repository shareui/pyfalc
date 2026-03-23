#include "parser.hpp"
#include "parser_helpers.hpp"

namespace falc {

Parser::Parser(std::vector<Token> tokens)
    : tokens(std::move(tokens)), pos(0) {}

Token& Parser::peek() {
    return tokens[pos];
}

Token& Parser::peekAt(int offset) {
    int i = pos + offset;
    if (i >= static_cast<int>(tokens.size())) return tokens.back();
    return tokens[i];
}

Token& Parser::advance() {
    Token& t = tokens[pos];
    if (pos < static_cast<int>(tokens.size()) - 1) pos++;
    return t;
}

bool Parser::atEnd() const {
    return tokens[pos].kind == TokenKind::Eof;
}

bool Parser::check(TokenKind k) const {
    return tokens[pos].kind == k;
}

bool Parser::match(TokenKind k) {
    if (check(k)) { advance(); return true; }
    return false;
}

Token Parser::expect(TokenKind k, const char* msg) {
    if (!check(k)) {
        throw ParseError(
            std::string(msg) + ", got '" + tokens[pos].value + "'",
            tokens[pos].line
        );
    }
    return advance();
}

std::string Parser::parseTypeIdent() {
    // regular identifier
    if (check(TokenKind::Ident)) return advance().value;
    // keywords that are valid as type annotations
    static const std::vector<TokenKind> typeKeywords = {
        TokenKind::KwAny, TokenKind::KwAll, // any, all used as type names
    };
    for (auto k : typeKeywords) {
        if (check(k)) return advance().value;
    }
    throw ParseError("expected type, got '" + peek().value + "'", peek().line);
}

Block Parser::parseBlock() {
    expect(TokenKind::LBrace, "expected '{'");
    Block stmts;
    while (!atEnd() && !check(TokenKind::RBrace)) {
        stmts.push_back(parseStmt());
    }
    expect(TokenKind::RBrace, "expected '}'");
    return stmts;
}

std::vector<Param> Parser::parseParams() {
    expect(TokenKind::LParen, "expected '('");
    std::vector<Param> params;

    while (!check(TokenKind::RParen) && !atEnd()) {
        Param p;

        // variadic: ...args
        if (check(TokenKind::DotDot)) {
            advance(); // ..
            expect(TokenKind::Dot, "expected '.' for variadic '...'");
            p.name = expect(TokenKind::Ident, "expected param name").value;
            p.variadic = true;
            params.push_back(std::move(p));
            break;
        }

        p.name = expect(TokenKind::Ident, "expected param name").value;

        if (match(TokenKind::Colon)) {
            p.typeAnn = parseTypeIdent();
        }

        if (match(TokenKind::Eq)) {
            p.defaultVal = parseExpr();
        }

        params.push_back(std::move(p));
        if (!match(TokenKind::Comma)) break;
    }

    expect(TokenKind::RParen, "expected ')'");
    return params;
}

Program Parser::parse() {
    Program prog;
    while (!atEnd()) {
        prog.stmts.push_back(parseStmt());
    }
    return prog;
}

StmtPtr Parser::parseStmt() {
    int line = peek().line;

    while (match(TokenKind::Semicolon)) {}
    if (atEnd()) return makeStmt(SpaceStmt{line}, line);

    bool isExportable = false;
    if (check(TokenKind::KwExportable)) { advance(); isExportable = true; }

    bool isPure = false;
    if (check(TokenKind::KwPure)) { advance(); isPure = true; }

    bool isAsync = false;
    if (check(TokenKind::KwAsync)) { advance(); isAsync = true; }

    if (isPure || isAsync || isExportable) {
        if (check(TokenKind::KwFun))    return parseFun(isExportable, isPure, isAsync);
        if (check(TokenKind::KwClass))  return parseClass(isExportable);
        if (check(TokenKind::KwEnum))   return parseEnum(isExportable);
        if (isExportable && check(TokenKind::KwSet))    return parseSet();
        if (isExportable && check(TokenKind::KwStatic)) return parseStatic();
        throw ParseError("expected fun/class/enum/set after modifier", peek().line);
    }

    switch (peek().kind) {
        case TokenKind::KwSet:       return parseSet();
        case TokenKind::KwStatic:    return parseStatic();
        case TokenKind::KwFun:       return parseFun(false, false, false);
        case TokenKind::KwClass:     return parseClass(false);
        case TokenKind::KwInterface: return parseInterface();
        case TokenKind::KwEnum:      return parseEnum(false);
        case TokenKind::KwImport:    return parseImport();
        case TokenKind::KwMetainfo:  return parseMetainfo();
        case TokenKind::KwIf:        return parseIf();
        case TokenKind::KwWhile:     return parseWhile();
        case TokenKind::KwFor:       return parseFor();
        case TokenKind::KwLoop:      return parseLoop();
        case TokenKind::KwSwitch:    return parseSwitch();
        case TokenKind::KwSus:       return parseSus();
        case TokenKind::KwPanic:     return parsePanic();
        case TokenKind::KwReturn:    return parseReturn();
        case TokenKind::KwRecur:     return parseRecur();
        case TokenKind::KwSpace:     advance(); return makeStmt(SpaceStmt{line}, line);
        case TokenKind::KwBreak:     advance(); return makeStmt(BreakStmt{line}, line);
        case TokenKind::KwContinue:  advance(); return makeStmt(ContinueStmt{line}, line);
        default:                     return parseExprStmt();
    }
}

}
