#pragma once

#include "token.hpp"
#include "ast.hpp"
#include <vector>
#include <stdexcept>

namespace falc {

struct ParseError : std::runtime_error {
    int line;
    ParseError(const std::string& msg, int line)
        : std::runtime_error(msg), line(line) {}
};

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);
    Program parse();

private:
    std::vector<Token> tokens;
    int pos;

    Token& peek();
    Token& peekAt(int offset);
    Token& advance();
    bool atEnd() const;
    bool check(TokenKind k) const;
    bool match(TokenKind k);
    Token expect(TokenKind k, const char* msg);

    // statements
    StmtPtr parseStmt();
    StmtPtr parseSet();
    StmtPtr parseStatic();
    StmtPtr parseFun(bool isExportable, bool isPure, bool isAsync);
    StmtPtr parseClass(bool isExportable);
    StmtPtr parseInterface();
    StmtPtr parseEnum(bool isExportable);
    StmtPtr parseImport();
    StmtPtr parseIf();
    StmtPtr parseWhile();
    StmtPtr parseFor();
    StmtPtr parseLoop();
    StmtPtr parseSwitch();
    StmtPtr parseSus();
    StmtPtr parsePanic();
    StmtPtr parseReturn();
    StmtPtr parseRecur();
    StmtPtr parseExprStmt();
    StmtPtr parseMetainfo();

    Block parseBlock();
    std::vector<Param> parseParams();
    std::string parseTypeIdent(); // accepts Ident + typekeyword aliases (any, all, etc.)

    // expressions
    ExprPtr parseExpr();
    ExprPtr parseTernary();
    ExprPtr parseOr();
    ExprPtr parseAnd();
    ExprPtr parseEquality();
    ExprPtr parseComparison();
    ExprPtr parseRange();
    ExprPtr parseAddSub();
    ExprPtr parseMulDiv();
    ExprPtr parsePow();
    ExprPtr parseUnary();
    ExprPtr parsePostfix();
    ExprPtr parsePrimary();

    ExprPtr parseAnonFun();
    ExprPtr parseArrayLit();
    ExprPtr parseMapLit();
    std::vector<ExprPtr> parseArgList();
};

}
