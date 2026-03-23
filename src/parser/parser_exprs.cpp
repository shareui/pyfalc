#include "parser.hpp"
#include "parser_helpers.hpp"

namespace falc {

std::vector<ExprPtr> Parser::parseArgList() {
    std::vector<ExprPtr> args;
    while (!check(TokenKind::RParen) && !atEnd()) {
        // named arg
        bool isNamedArg = false;
        if (peekAt(1).kind == TokenKind::Colon) {
            TokenKind k = peek().kind;
            isNamedArg = (k == TokenKind::Ident) ||
                         (k == TokenKind::KwTimeout) ||
                         (k == TokenKind::KwAll) ||
                         (k == TokenKind::KwAny) ||
                         (k == TokenKind::KwIn) ||
                         (k == TokenKind::KwIs);
        }
        if (isNamedArg) {
            int line = peek().line;
            std::string key = advance().value;
            advance(); // consume ':'
            auto val = parseExpr();
            NamedArgExpr n;
            n.key = key;
            n.value = std::move(val);
            n.line = line;
            args.push_back(makeExpr(std::move(n), line));
        } else {
            args.push_back(parseExpr());
        }
        if (!match(TokenKind::Comma)) break;
    }
    return args;
}

ExprPtr Parser::parseExpr() {
    return parseTernary();
}

ExprPtr Parser::parseTernary() {
    auto e = parseOr();
    if (match(TokenKind::Question)) {
        int line = e->line;
        auto then = parseExpr();
        expect(TokenKind::Colon, "expected ':' in ternary");
        auto else_ = parseTernary();
        TernaryExpr t;
        t.cond = std::move(e); t.then = std::move(then);
        t.else_ = std::move(else_); t.line = line;
        return makeExpr(std::move(t), line);
    }
    return e;
}

ExprPtr Parser::parseOr() {
    auto e = parseAnd();
    while (check(TokenKind::PipePipe)) {
        int line = peek().line;
        std::string op = advance().value;
        auto right = parseAnd();
        BinaryExpr b;
        b.op = op; b.left = std::move(e); b.right = std::move(right); b.line = line;
        e = makeExpr(std::move(b), line);
    }
    return e;
}

ExprPtr Parser::parseAnd() {
    auto e = parseEquality();
    while (check(TokenKind::AmpAmp)) {
        int line = peek().line;
        std::string op = advance().value;
        auto right = parseEquality();
        BinaryExpr b;
        b.op = op; b.left = std::move(e); b.right = std::move(right); b.line = line;
        e = makeExpr(std::move(b), line);
    }
    return e;
}

ExprPtr Parser::parseEquality() {
    auto e = parseComparison();
    while (check(TokenKind::EqEq) || check(TokenKind::BangEq)) {
        int line = peek().line;
        std::string op = advance().value;
        auto right = parseComparison();
        BinaryExpr b;
        b.op = op; b.left = std::move(e); b.right = std::move(right); b.line = line;
        e = makeExpr(std::move(b), line);
    }
    return e;
}

ExprPtr Parser::parseComparison() {
    auto e = parseRange();
    while (check(TokenKind::Gt) || check(TokenKind::Lt) ||
           check(TokenKind::GtEq) || check(TokenKind::LtEq)) {
        int line = peek().line;
        std::string op = advance().value;
        auto right = parseRange();
        BinaryExpr b;
        b.op = op; b.left = std::move(e); b.right = std::move(right); b.line = line;
        e = makeExpr(std::move(b), line);
    }
    return e;
}

ExprPtr Parser::parseRange() {
    auto e = parseAddSub();
    if (check(TokenKind::DotDot) || check(TokenKind::DotDotEq)) {
        int line = peek().line;
        bool inclusive = check(TokenKind::DotDotEq);
        advance();
        auto end = parseAddSub();
        RangeExpr r;
        r.start = std::move(e); r.end = std::move(end);
        r.inclusive = inclusive; r.line = line;
        return makeExpr(std::move(r), line);
    }
    return e;
}

ExprPtr Parser::parseAddSub() {
    auto e = parseMulDiv();
    while (check(TokenKind::Plus) || check(TokenKind::Minus)) {
        int line = peek().line;
        std::string op = advance().value;
        auto right = parseMulDiv();
        BinaryExpr b;
        b.op = op; b.left = std::move(e); b.right = std::move(right); b.line = line;
        e = makeExpr(std::move(b), line);
    }
    return e;
}

ExprPtr Parser::parseMulDiv() {
    auto e = parsePow();
    while (check(TokenKind::Star) || check(TokenKind::Slash) || check(TokenKind::Percent)) {
        int line = peek().line;
        std::string op = advance().value;
        auto right = parsePow();
        BinaryExpr b;
        b.op = op; b.left = std::move(e); b.right = std::move(right); b.line = line;
        e = makeExpr(std::move(b), line);
    }
    return e;
}

ExprPtr Parser::parsePow() {
    auto e = parseUnary();
    if (check(TokenKind::StarStar)) {
        int line = peek().line;
        std::string op = advance().value;
        auto right = parsePow(); // right-associative
        BinaryExpr b;
        b.op = op; b.left = std::move(e); b.right = std::move(right); b.line = line;
        return makeExpr(std::move(b), line);
    }
    return e;
}

ExprPtr Parser::parseUnary() {
    int line = peek().line;
    if (check(TokenKind::Bang)) {
        std::string op = advance().value;
        auto e = parseUnary();
        UnaryExpr u; u.op = op; u.expr = std::move(e); u.line = line;
        return makeExpr(std::move(u), line);
    }
    if (check(TokenKind::Minus)) {
        std::string op = advance().value;
        auto e = parseUnary();
        UnaryExpr u; u.op = op; u.expr = std::move(e); u.line = line;
        return makeExpr(std::move(u), line);
    }
    return parsePostfix();
}

ExprPtr Parser::parsePostfix() {
    auto e = parsePrimary();

    while (true) {
        int line = peek().line;

        if (check(TokenKind::Dot)) {
            advance();
            std::string member = expect(TokenKind::Ident, "expected member name").value;

            if (check(TokenKind::LParen)) {
                advance();
                auto args = parseArgList();
                expect(TokenKind::RParen, "expected ')'");
                MethodCallExpr mc;
                mc.obj = std::move(e); mc.method = member;
                mc.args = std::move(args); mc.line = line;
                e = makeExpr(std::move(mc), line);
            } else {
                MemberExpr m;
                m.obj = std::move(e); m.member = member; m.line = line;
                e = makeExpr(std::move(m), line);
            }
            continue;
        }

        if (check(TokenKind::LParen)) {
            advance();
            auto args = parseArgList();
            expect(TokenKind::RParen, "expected ')'");
            CallExpr c;
            c.callee = std::move(e); c.args = std::move(args); c.line = line;
            e = makeExpr(std::move(c), line);
            continue;
        }

        // index or slice: arr[i] or arr[1..3]
        if (check(TokenKind::LBracket)) {
            advance();
            auto idx = parseAddSub(); // not parseExpr — avoids consuming .. as RangeExpr

            if (check(TokenKind::DotDot) || check(TokenKind::DotDotEq)) {
                bool inclusive = check(TokenKind::DotDotEq);
                advance();
                auto end = parseExpr();
                expect(TokenKind::RBracket, "expected ']'");
                SliceExpr s;
                s.obj = std::move(e); s.start = std::move(idx);
                s.end = std::move(end); s.inclusive = inclusive; s.line = line;
                e = makeExpr(std::move(s), line);
            } else {
                expect(TokenKind::RBracket, "expected ']'");
                IndexExpr i;
                i.obj = std::move(e); i.index = std::move(idx); i.line = line;
                e = makeExpr(std::move(i), line);
            }
            continue;
        }

        if (check(TokenKind::KwIs)) {
            advance();
            std::string type = expect(TokenKind::Ident, "expected type").value;
            IsExpr is;
            is.expr = std::move(e); is.type = type; is.line = line;
            e = makeExpr(std::move(is), line);
            continue;
        }

        break;
    }

    return e;
}

ExprPtr Parser::parseArrayLit() {
    int line = peek().line;
    expect(TokenKind::LBracket, "expected '['");
    ArrayLitExpr a;
    a.line = line;
    while (!check(TokenKind::RBracket) && !atEnd()) {
        a.items.push_back(parseExpr());
        if (!match(TokenKind::Comma)) break;
    }
    expect(TokenKind::RBracket, "expected ']'");
    return makeExpr(std::move(a), line);
}

ExprPtr Parser::parseMapLit() {
    int line = peek().line;
    expect(TokenKind::LBrace, "expected '{'");

    // empty map
    if (check(TokenKind::RBrace)) {
        advance();
        MapLitExpr m;
        m.line = line;
        return makeExpr(std::move(m), line);
    }

    auto firstExpr = parseExpr();

    if (check(TokenKind::Colon)) {
        advance();
        auto valExpr = parseExpr();

        if (check(TokenKind::KwFor)) {
            advance();
            std::string var = expect(TokenKind::Ident, "expected variable in comprehension").value;
            expect(TokenKind::KwIn, "expected 'in' in comprehension");
            auto iterable = parseExpr();
            DictComprehensionExpr dc;
            dc.line = line;
            dc.key = std::move(firstExpr);
            dc.value = std::move(valExpr);
            dc.var = var;
            dc.iterable = std::move(iterable);
            if (check(TokenKind::KwIf)) {
                advance();
                dc.condition = parseExpr();
            }
            expect(TokenKind::RBrace, "expected '}'");
            return makeExpr(std::move(dc), line);
        }

        // regular map literal
        MapLitExpr m;
        m.line = line;
        m.pairs.push_back({std::move(firstExpr), std::move(valExpr)});
        while (match(TokenKind::Comma)) {
            if (check(TokenKind::RBrace)) break;
            auto key = parseExpr();
            expect(TokenKind::Colon, "expected ':'");
            auto val = parseExpr();
            m.pairs.push_back({std::move(key), std::move(val)});
        }
        expect(TokenKind::RBrace, "expected '}'");
        return makeExpr(std::move(m), line);
    }

    if (check(TokenKind::KwFor)) {
        advance();
        std::string var = expect(TokenKind::Ident, "expected variable in comprehension").value;
        expect(TokenKind::KwIn, "expected 'in' in comprehension");
        auto iterable = parseExpr();
        SetComprehensionExpr sc;
        sc.line = line;
        sc.element = std::move(firstExpr);
        sc.var = var;
        sc.iterable = std::move(iterable);
        if (check(TokenKind::KwIf)) {
            advance();
            sc.condition = parseExpr();
        }
        expect(TokenKind::RBrace, "expected '}'");
        return makeExpr(std::move(sc), line);
    }

    expect(TokenKind::RBrace, "expected '}'");
    MapLitExpr m;
    m.line = line;
    return makeExpr(std::move(m), line);
}

ExprPtr Parser::parseAnonFun() {
    int line = peek().line;
    expect(TokenKind::KwFun, "expected 'fun'");
    AnonFunExpr a;
    a.line = line;
    a.params = parseParams();
    a.body = parseBlock();
    return makeExpr(std::move(a), line);
}

ExprPtr Parser::parsePrimary() {
    int line = peek().line;

    if (check(TokenKind::KwAwait)) {
        advance();
        if (check(TokenKind::KwAll)) {
            advance();
            expect(TokenKind::LParen, "expected '('");
            AsyncAllExpr a; a.line = line;
            a.tasks = parseArgList();
            expect(TokenKind::RParen, "expected ')'");
            return makeExpr(std::move(a), line);
        }
        if (check(TokenKind::KwAny)) {
            advance();
            expect(TokenKind::LParen, "expected '('");
            AsyncAnyExpr a; a.line = line;
            a.tasks = parseArgList();
            expect(TokenKind::RParen, "expected ')'");
            return makeExpr(std::move(a), line);
        }
        if (check(TokenKind::KwTimeout)) {
            advance();
            expect(TokenKind::LParen, "expected '('");
            TimeoutExpr t; t.line = line;
            t.expr = parseExpr();
            expect(TokenKind::Comma, "expected ','");
            t.ms = parseExpr();
            expect(TokenKind::RParen, "expected ')'");
            return makeExpr(std::move(t), line);
        }
        auto inner = parseExpr();
        AwaitExpr a; a.expr = std::move(inner); a.line = line;
        return makeExpr(std::move(a), line);
    }

    if (check(TokenKind::KwSpawn)) {
        advance();
        auto inner = parseExpr();
        SpawnExpr s; s.expr = std::move(inner); s.line = line;
        return makeExpr(std::move(s), line);
    }

    if (check(TokenKind::KwFun)) return parseAnonFun();

    if (check(TokenKind::KwPy)) {
        advance();
        expect(TokenKind::Dot, "expected '.' after 'py'");
        PyAccessExpr p; p.line = line;
        p.path.push_back(expect(TokenKind::Ident, "expected identifier").value);
        while (check(TokenKind::Dot)) {
            advance();
            p.path.push_back(expect(TokenKind::Ident, "expected identifier").value);
        }
        return makeExpr(std::move(p), line);
    }

    if (check(TokenKind::KwThis))  { advance(); return makeExpr(ThisExpr{line}, line); }
    if (check(TokenKind::KwSuper)) { advance(); return makeExpr(SuperExpr{line}, line); }

    if (check(TokenKind::IntLit)) {
        long long v = std::stoll(peek().value); advance();
        return makeExpr(IntLitExpr{v, line}, line);
    }
    if (check(TokenKind::FloatLit)) {
        double v = std::stod(peek().value); advance();
        return makeExpr(FloatLitExpr{v, line}, line);
    }
    if (check(TokenKind::StringLit) || check(TokenKind::MultilineStringLit)) {
        std::string v = advance().value;
        return makeExpr(StringLitExpr{v, line}, line);
    }
    if (check(TokenKind::BoolLit)) {
        bool v = (peek().value == "true"); advance();
        return makeExpr(BoolLitExpr{v, line}, line);
    }
    if (check(TokenKind::NullLit)) {
        advance();
        return makeExpr(NullLitExpr{line}, line);
    }
    if (check(TokenKind::CharLit)) {
        std::string v = advance().value;
        return makeExpr(CharLitExpr{v, line}, line);
    }
    if (check(TokenKind::Ident)) {
        std::string name = advance().value;
        return makeExpr(IdentExpr{name, line}, line);
    }
    if (check(TokenKind::LParen)) {
        advance();
        auto e = parseExpr();
        expect(TokenKind::RParen, "expected ')'");
        return e;
    }
    if (check(TokenKind::LBracket)) return parseArrayLit();
    if (check(TokenKind::LBrace))   return parseMapLit();

    throw ParseError("unexpected token '" + peek().value + "'", line);
}

}
