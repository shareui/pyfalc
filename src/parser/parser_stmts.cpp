#include "parser.hpp"
#include "parser_helpers.hpp"

namespace falc {

StmtPtr Parser::parseSet() {
    int line = peek().line;
    expect(TokenKind::KwSet, "expected 'set'");

    if (check(TokenKind::LBrace)) {
        advance();
        DestructureMapStmt d;
        d.line = line;
        while (!check(TokenKind::RBrace) && !atEnd()) {
            std::string key = expect(TokenKind::Ident, "expected field name").value;
            std::string local = key;
            if (match(TokenKind::Colon)) {
                local = expect(TokenKind::Ident, "expected local name").value;
            }
            d.bindings.push_back({key, local});
            if (!match(TokenKind::Comma)) break;
        }
        expect(TokenKind::RBrace, "expected '}'");
        expect(TokenKind::Eq, "expected '='");
        d.source = parseExpr();
        return makeStmt(std::move(d), line);
    }

    // destructure array: set [ ... ] = expr
    if (check(TokenKind::LBracket)) {
        advance();
        DestructureArrayStmt d;
        d.line = line;
        while (!check(TokenKind::RBracket) && !atEnd()) {
            if (check(TokenKind::Underscore)) {
                advance();
                d.bindings.push_back("_");
            } else {
                d.bindings.push_back(expect(TokenKind::Ident, "expected name").value);
            }
            if (!match(TokenKind::Comma)) break;
        }
        expect(TokenKind::RBracket, "expected ']'");
        expect(TokenKind::Eq, "expected '='");
        d.source = parseExpr();
        return makeStmt(std::move(d), line);
    }

    // set this.field = val
    if (check(TokenKind::KwThis)) {
        advance();
        auto target = makeExpr(ThisExpr{line}, line);
        while (check(TokenKind::Dot)) {
            advance();
            std::string member = expect(TokenKind::Ident, "expected field name").value;
            MemberExpr m;
            m.obj = std::move(target);
            m.member = member;
            m.line = line;
            target = makeExpr(std::move(m), line);
        }
        std::string op = "=";
        static const std::vector<TokenKind> thisOps = {
            TokenKind::Eq, TokenKind::PlusEq, TokenKind::MinusEq,
            TokenKind::StarEq, TokenKind::SlashEq, TokenKind::StarStarEq
        };
        for (auto k : thisOps) {
            if (check(k)) { op = advance().value; break; }
        }
        AssignStmt a;
        a.line = line;
        a.target = std::move(target);
        a.op = op;
        a.value = parseExpr();
        return makeStmt(std::move(a), line);
    }

    // set a, b = expr
    std::string firstName = expect(TokenKind::Ident, "expected variable name").value;
    if (check(TokenKind::Comma)) {
        MultiAssignStmt m;
        m.line = line;
        m.targets.push_back(firstName);
        while (match(TokenKind::Comma)) {
            m.targets.push_back(expect(TokenKind::Ident, "expected name").value);
        }
        expect(TokenKind::Eq, "expected '='");
        m.value = parseExpr();
        return makeStmt(std::move(m), line);
    }

    // regular set with optional type annotation
    SetStmt s;
    s.line = line;
    s.name = firstName;

    auto buildMemberAssign = [&](ExprPtr target) -> StmtPtr {
        while (check(TokenKind::Dot)) {
            advance();
            std::string member = expect(TokenKind::Ident, "expected field name").value;
            MemberExpr m;
            m.obj = std::move(target);
            m.member = member;
            m.line = line;
            target = makeExpr(std::move(m), line);
        }
        std::string op = "=";
        static const std::vector<TokenKind> ops = {
            TokenKind::Eq, TokenKind::PlusEq, TokenKind::MinusEq,
            TokenKind::StarEq, TokenKind::SlashEq, TokenKind::StarStarEq
        };
        for (auto k : ops) {
            if (check(k)) { op = advance().value; break; }
        }
        AssignStmt a;
        a.line = line;
        a.target = std::move(target);
        a.op = op;
        a.value = parseExpr();
        return makeStmt(std::move(a), line);
    };

    if (check(TokenKind::Dot)) {
        auto target = makeExpr(IdentExpr{firstName, line}, line);
        return buildMemberAssign(std::move(target));
    }

    if (match(TokenKind::Colon)) {
        s.typeAnn = parseTypeIdent();
    }

    // set x += expr
    static const std::vector<TokenKind> compoundOps = {
        TokenKind::Eq, TokenKind::PlusEq, TokenKind::MinusEq,
        TokenKind::StarEq, TokenKind::SlashEq, TokenKind::StarStarEq
    };

    for (auto op : compoundOps) {
        if (check(op)) {
            if (op != TokenKind::Eq) {
                std::string opStr = advance().value;
                AssignStmt a;
                a.line = line;
                a.target = makeExpr(IdentExpr{s.name, line}, line);
                a.op = opStr;
                a.value = parseExpr();
                return makeStmt(std::move(a), line);
            }
            advance();
            break;
        }
    }

    s.value = parseExpr();
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseStatic() {
    int line = peek().line;
    expect(TokenKind::KwStatic, "expected 'static'");
    StaticStmt s;
    s.line = line;
    s.name = expect(TokenKind::Ident, "expected name").value;
    expect(TokenKind::Eq, "expected '='");
    s.value = parseExpr();
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseFun(bool isExportable, bool isPure, bool isAsync) {
    int line = peek().line;
    expect(TokenKind::KwFun, "expected 'fun'");
    FunDecl f;
    f.line = line;
    f.isExportable = isExportable;
    f.isPure = isPure;
    f.isAsync = isAsync;
    f.name = expect(TokenKind::Ident, "expected function name").value;
    f.params = parseParams();

    if (match(TokenKind::Arrow)) {
        f.returnType = expect(TokenKind::Ident, "expected return type").value;
    }

    f.body = parseBlock();
    return makeStmt(std::move(f), line);
}

StmtPtr Parser::parseClass(bool isExportable) {
    int line = peek().line;
    expect(TokenKind::KwClass, "expected 'class'");
    ClassDecl c;
    c.line = line;
    c.isExportable = isExportable;
    c.name = expect(TokenKind::Ident, "expected class name").value;

    if (match(TokenKind::KwFrom)) {
        c.parents.push_back(expect(TokenKind::Ident, "expected parent class").value);
        while (match(TokenKind::Comma)) {
            c.parents.push_back(expect(TokenKind::Ident, "expected parent class").value);
        }
    }

    expect(TokenKind::LBrace, "expected '{'");
    while (!check(TokenKind::RBrace) && !atEnd()) {
        bool methExportable = match(TokenKind::KwExportable);
        bool methPure       = match(TokenKind::KwPure);
        bool methAsync      = match(TokenKind::KwAsync);
        expect(TokenKind::KwFun, "expected 'fun' in class body");

        FunDecl m;
        m.line = peek().line;
        m.isExportable = methExportable;
        m.isPure = methPure;
        m.isAsync = methAsync;
        m.name = expect(TokenKind::Ident, "expected method name").value;
        m.params = parseParams();
        if (match(TokenKind::Arrow)) {
            m.returnType = expect(TokenKind::Ident, "expected return type").value;
        }
        m.body = parseBlock();
        c.methods.push_back(std::move(m));
    }
    expect(TokenKind::RBrace, "expected '}'");
    return makeStmt(std::move(c), line);
}

StmtPtr Parser::parseInterface() {
    int line = peek().line;
    expect(TokenKind::KwInterface, "expected 'interface'");
    InterfaceDecl iface;
    iface.line = line;
    iface.name = expect(TokenKind::Ident, "expected interface name").value;

    expect(TokenKind::LBrace, "expected '{'");
    while (!check(TokenKind::RBrace) && !atEnd()) {
        expect(TokenKind::KwFun, "expected 'fun' in interface");
        InterfaceDecl::Method m;
        m.name = expect(TokenKind::Ident, "expected method name").value;
        m.params = parseParams();
        if (match(TokenKind::Arrow)) {
            m.returnType = expect(TokenKind::Ident, "expected return type").value;
        }
        iface.methods.push_back(std::move(m));
    }
    expect(TokenKind::RBrace, "expected '}'");
    return makeStmt(std::move(iface), line);
}

StmtPtr Parser::parseEnum(bool isExportable) {
    int line = peek().line;
    expect(TokenKind::KwEnum, "expected 'enum'");
    EnumDecl e;
    e.line = line;
    e.isExportable = isExportable;
    e.name = expect(TokenKind::Ident, "expected enum name").value;

    expect(TokenKind::LBrace, "expected '{'");
    while (!check(TokenKind::RBrace) && !atEnd()) {
        EnumDecl::Member m;
        m.name = expect(TokenKind::Ident, "expected member name").value;
        if (match(TokenKind::Eq)) {
            m.value = parseExpr();
        }
        e.members.push_back(std::move(m));
    }
    expect(TokenKind::RBrace, "expected '}'");
    return makeStmt(std::move(e), line);
}

StmtPtr Parser::parseImport() {
    int line = peek().line;
    expect(TokenKind::KwImport, "expected 'import'");
    ImportStmt imp;
    imp.line = line;
    imp.useAll = false;

    if (check(TokenKind::StringLit)) {
        imp.path = advance().value;
    } else {
        imp.path = expect(TokenKind::Ident, "expected module path").value;
        while (check(TokenKind::Slash) || (check(TokenKind::Dot) && peekAt(1).kind == TokenKind::Slash)) {
            if (check(TokenKind::Dot)) advance();
            advance();
            imp.path += "/" + expect(TokenKind::Ident, "expected path segment").value;
        }
    }

    expect(TokenKind::KwUse, "expected 'use'");

    if (match(TokenKind::Star)) {
        imp.useAll = true;
    } else {
        while (true) {
            ImportStmt::Item item;
            if (check(TokenKind::StringLit)) item.name = advance().value;
            else item.name = expect(TokenKind::Ident, "expected import name").value;
            imp.items.push_back(std::move(item));
            if (!match(TokenKind::Comma)) break;
        }
        if (match(TokenKind::KwAlias)) {
            for (size_t i = 0; i < imp.items.size(); i++) {
                std::string alias;
                if (check(TokenKind::StringLit)) alias = advance().value;
                else alias = expect(TokenKind::Ident, "expected alias").value;
                imp.items[i].alias = alias;
                if (i + 1 < imp.items.size() && !match(TokenKind::Comma)) break;
            }
        }
    }

    return makeStmt(std::move(imp), line);
}

StmtPtr Parser::parseIf() {
    int line = peek().line;
    expect(TokenKind::KwIf, "expected 'if'");
    IfStmt s;
    s.line = line;
    s.cond = parseExpr();
    s.then = parseBlock();

    while (check(TokenKind::KwElif)) {
        advance();
        IfStmt::Elif elif;
        elif.cond = parseExpr();
        elif.body = parseBlock();
        s.elifs.push_back(std::move(elif));
    }

    if (match(TokenKind::KwElse)) {
        s.else_ = parseBlock();
    }

    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseWhile() {
    int line = peek().line;
    expect(TokenKind::KwWhile, "expected 'while'");
    WhileStmt s;
    s.line = line;
    s.cond = parseExpr();
    s.body = parseBlock();
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseFor() {
    int line = peek().line;
    expect(TokenKind::KwFor, "expected 'for'");

    std::string var = expect(TokenKind::Ident, "expected loop variable").value;

    // for i, item in arr
    if (check(TokenKind::Comma)) {
        advance();
        std::string indexVar = var;
        std::string itemVar = expect(TokenKind::Ident, "expected item variable").value;
        expect(TokenKind::KwIn, "expected 'in'");
        ExprPtr iterable = parseExpr();
        Block body = parseBlock();

        ForInStmt s;
        s.line = line;
        s.var = itemVar;
        s.indexVar = indexVar;
        s.iterable = std::move(iterable);
        s.body = std::move(body);
        return makeStmt(std::move(s), line);
    }

    expect(TokenKind::KwIn, "expected 'in'");
    ExprPtr start = parseAddSub(); // not parseExpr

    if (check(TokenKind::DotDot) || check(TokenKind::DotDotEq)) {
        bool inclusive = check(TokenKind::DotDotEq);
        advance();
        ExprPtr end = parseAddSub();
        Block body = parseBlock();

        ForRangeStmt s;
        s.line = line;
        s.var = var;
        s.start = std::move(start);
        s.end = std::move(end);
        s.inclusive = inclusive;
        s.body = std::move(body);
        return makeStmt(std::move(s), line);
    }

    Block body = parseBlock();
    ForInStmt s;
    s.line = line;
    s.var = var;
    s.iterable = std::move(start);
    s.body = std::move(body);
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseLoop() {
    int line = peek().line;
    expect(TokenKind::KwLoop, "expected 'loop'");
    LoopStmt s;
    s.line = line;
    s.body = parseBlock();
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseSwitch() {
    int line = peek().line;
    expect(TokenKind::KwSwitch, "expected 'switch'");
    SwitchStmt s;
    s.line = line;
    s.expr = parseExpr();
    expect(TokenKind::LBrace, "expected '{'");

    while (!check(TokenKind::RBrace) && !atEnd()) {
        if (check(TokenKind::KwElse)) {
            advance();
            expect(TokenKind::Arrow, "expected '->'");
            if (check(TokenKind::LBrace)) s.else_ = parseBlock();
            else { Block b; b.push_back(parseStmt()); s.else_ = std::move(b); }
            break;
        }

        SwitchStmt::Case c;
        c.value = parseExpr();
        expect(TokenKind::Arrow, "expected '->'");
        if (check(TokenKind::LBrace)) c.body = parseBlock();
        else c.body.push_back(parseStmt());
        s.cases.push_back(std::move(c));
    }

    expect(TokenKind::RBrace, "expected '}'");
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseSus() {
    int line = peek().line;
    expect(TokenKind::KwSus, "expected 'sus'");
    SusCatchStmt s;
    s.line = line;
    s.tryBlock = parseBlock();
    expect(TokenKind::KwCatch, "expected 'catch'");
    s.errVar = expect(TokenKind::Ident, "expected error variable").value;
    s.catchBlock = parseBlock();
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parsePanic() {
    int line = peek().line;
    expect(TokenKind::KwPanic, "expected 'panic'");
    expect(TokenKind::LParen, "expected '('");
    PanicStmt s;
    s.line = line;
    s.message = parseExpr();
    expect(TokenKind::RParen, "expected ')'");
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseReturn() {
    int line = peek().line;
    expect(TokenKind::KwReturn, "expected 'return'");
    ReturnStmt s;
    s.line = line;

    if (!atEnd() && !check(TokenKind::RBrace) && !check(TokenKind::Semicolon)) {
        s.values.push_back(parseExpr());
        while (match(TokenKind::Comma)) {
            s.values.push_back(parseExpr());
        }
    }
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseRecur() {
    int line = peek().line;
    expect(TokenKind::KwRecur, "expected 'recur'");
    expect(TokenKind::LParen, "expected '('");
    RecurStmt s;
    s.line = line;
    s.args = parseArgList();
    expect(TokenKind::RParen, "expected ')'");
    return makeStmt(std::move(s), line);
}

StmtPtr Parser::parseExprStmt() {
    int line = peek().line;
    ExprPtr e = parseExpr();

    static const std::vector<TokenKind> compoundOps = {
        TokenKind::PlusEq, TokenKind::MinusEq,
        TokenKind::StarEq, TokenKind::SlashEq, TokenKind::StarStarEq
    };
    for (auto op : compoundOps) {
        if (check(op)) {
            std::string opStr = advance().value;
            ExprPtr val = parseExpr();
            AssignStmt a;
            a.line = line;
            a.target = std::move(e);
            a.op = opStr;
            a.value = std::move(val);
            return makeStmt(std::move(a), line);
        }
    }

    if (check(TokenKind::Eq)) {
        advance();
        ExprPtr val = parseExpr();
        AssignStmt a;
        a.line = line;
        a.target = std::move(e);
        a.op = "=";
        a.value = std::move(val);
        return makeStmt(std::move(a), line);
    }

    match(TokenKind::Semicolon);
    ExprStmt es;
    es.line = line;
    es.expr = std::move(e);
    return makeStmt(std::move(es), line);
}

}
namespace falc {

StmtPtr Parser::parseMetainfo() {
    int line = peek().line;
    expect(TokenKind::KwMetainfo, "expected 'metainfo'");
    expect(TokenKind::LBrace, "expected '{' after 'metainfo'");

    MetainfoStmt m;
    m.line = line;

    while (!check(TokenKind::RBrace) && !atEnd()) {
        std::string key = expect(TokenKind::Ident, "expected field name in metainfo").value;
        expect(TokenKind::Colon, "expected ':' after metainfo field name");
        ExprPtr val = parseExpr();
        m.fields.push_back({std::move(key), std::move(val)});
        match(TokenKind::Comma);
    }

    expect(TokenKind::RBrace, "expected '}' to close 'metainfo'");
    return makeStmt(std::move(m), line);
}

}
