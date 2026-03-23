#pragma once

#include "ast.hpp"
#include <memory>

namespace falc {

inline ExprPtr makeExpr(ExprNode node, int line) {
    auto e = std::make_unique<Expr>();
    e->node = std::move(node);
    e->line = line;
    return e;
}

inline StmtPtr makeStmt(StmtNode node, int line) {
    auto s = std::make_unique<Stmt>();
    s->node = std::move(node);
    s->line = line;
    return s;
}

}
