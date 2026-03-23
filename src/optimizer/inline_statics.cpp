#include "optimizer.hpp"
#include "parser_helpers.hpp"
#include <algorithm>

namespace falc {

void Optimizer::inlineStatics(Program& prog) {
    // first pass
    for (auto& stmt : prog.stmts) {
        if (!std::holds_alternative<StaticStmt>(stmt->node)) continue;
        auto& s = std::get<StaticStmt>(stmt->node);
        ConstVal cv;
        if (exprToConstVal(*s.value, cv)) {
            statics[s.name] = cv;
        }
    }

    // second pass
    for (auto& stmt : prog.stmts) {
        inlineStaticsStmt(stmt);
    }

    // remove static declarations from prog
    prog.stmts.erase(
        std::remove_if(prog.stmts.begin(), prog.stmts.end(), [](const StmtPtr& s) {
            return std::holds_alternative<StaticStmt>(s->node);
        }),
        prog.stmts.end()
    );
}

void Optimizer::inlineStaticsStmt(StmtPtr& stmt) {
    std::visit([&](auto& node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, StaticStmt>) {
            // 123
        }
        else if constexpr (std::is_same_v<T, SetStmt>) {
            inlineStaticsExpr(node.value);
        }
        else if constexpr (std::is_same_v<T, AssignStmt>) {
            inlineStaticsExpr(node.value);
        }
        else if constexpr (std::is_same_v<T, ReturnStmt>) {
            for (auto& v : node.values) inlineStaticsExpr(v);
        }
        else if constexpr (std::is_same_v<T, ExprStmt>) {
            inlineStaticsExpr(node.expr);
        }
        else if constexpr (std::is_same_v<T, IfStmt>) {
            inlineStaticsExpr(node.cond);
            inlineStaticsBlock(node.then);
            for (auto& elif : node.elifs) { inlineStaticsExpr(elif.cond); inlineStaticsBlock(elif.body); }
            if (node.else_) inlineStaticsBlock(*node.else_);
        }
        else if constexpr (std::is_same_v<T, WhileStmt>) {
            inlineStaticsExpr(node.cond);
            inlineStaticsBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, ForInStmt>) {
            inlineStaticsExpr(node.iterable);
            inlineStaticsBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, ForRangeStmt>) {
            inlineStaticsExpr(node.start);
            inlineStaticsExpr(node.end);
            inlineStaticsBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, LoopStmt>) {
            inlineStaticsBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, SwitchStmt>) {
            inlineStaticsExpr(node.expr);
            for (auto& c : node.cases) { inlineStaticsExpr(c.value); inlineStaticsBlock(c.body); }
            if (node.else_) inlineStaticsBlock(*node.else_);
        }
        else if constexpr (std::is_same_v<T, SusCatchStmt>) {
            inlineStaticsBlock(node.tryBlock);
            inlineStaticsBlock(node.catchBlock);
        }
        else if constexpr (std::is_same_v<T, FunDecl>) {
            inlineStaticsBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, ClassDecl>) {
            for (auto& m : node.methods) inlineStaticsBlock(m.body);
        }
        else if constexpr (std::is_same_v<T, RecurStmt>) {
            for (auto& a : node.args) inlineStaticsExpr(a);
        }
        else if constexpr (std::is_same_v<T, PanicStmt>) {
            inlineStaticsExpr(node.message);
        }
        else if constexpr (std::is_same_v<T, MetainfoStmt>) {
            for (auto& f : node.fields) inlineStaticsExpr(f.value);
        }
    }, stmt->node);
}

void Optimizer::inlineStaticsBlock(Block& block) {
    for (auto& s : block) inlineStaticsStmt(s);
}

void Optimizer::inlineStaticsExpr(ExprPtr& expr) {
    if (std::holds_alternative<IdentExpr>(expr->node)) {
        auto& id = std::get<IdentExpr>(expr->node);
        auto it = statics.find(id.name);
        if (it != statics.end()) {
            expr = constValToExpr(it->second, expr->line);
            return;
        }
    }

    // recurse into subexpr
    std::visit([&](auto& node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, BinaryExpr>) {
            inlineStaticsExpr(node.left);
            inlineStaticsExpr(node.right);
        }
        else if constexpr (std::is_same_v<T, UnaryExpr>) {
            inlineStaticsExpr(node.expr);
        }
        else if constexpr (std::is_same_v<T, TernaryExpr>) {
            inlineStaticsExpr(node.cond);
            inlineStaticsExpr(node.then);
            inlineStaticsExpr(node.else_);
        }
        else if constexpr (std::is_same_v<T, CallExpr>) {
            inlineStaticsExpr(node.callee);
            for (auto& a : node.args) inlineStaticsExpr(a);
        }
        else if constexpr (std::is_same_v<T, MethodCallExpr>) {
            inlineStaticsExpr(node.obj);
            for (auto& a : node.args) inlineStaticsExpr(a);
        }
        else if constexpr (std::is_same_v<T, MemberExpr>) {
            inlineStaticsExpr(node.obj);
        }
        else if constexpr (std::is_same_v<T, IndexExpr>) {
            inlineStaticsExpr(node.obj);
            inlineStaticsExpr(node.index);
        }
        else if constexpr (std::is_same_v<T, SliceExpr>) {
            inlineStaticsExpr(node.obj);
            inlineStaticsExpr(node.start);
            inlineStaticsExpr(node.end);
        }
        else if constexpr (std::is_same_v<T, ArrayLitExpr>) {
            for (auto& item : node.items) inlineStaticsExpr(item);
        }
        else if constexpr (std::is_same_v<T, MapLitExpr>) {
            for (auto& [k, v] : node.pairs) { inlineStaticsExpr(k); inlineStaticsExpr(v); }
        }
        else if constexpr (std::is_same_v<T, AnonFunExpr>) {
            inlineStaticsBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, AwaitExpr>) { inlineStaticsExpr(node.expr); }
        else if constexpr (std::is_same_v<T, SpawnExpr>) { inlineStaticsExpr(node.expr); }
        else if constexpr (std::is_same_v<T, AsyncAllExpr> || std::is_same_v<T, AsyncAnyExpr>) {
            for (auto& t : node.tasks) inlineStaticsExpr(t);
        }
        else if constexpr (std::is_same_v<T, TimeoutExpr>) {
            inlineStaticsExpr(node.expr);
            inlineStaticsExpr(node.ms);
        }
        else if constexpr (std::is_same_v<T, IsExpr>) {
            inlineStaticsExpr(node.expr);
        }
        else if constexpr (std::is_same_v<T, NamedArgExpr>) {
            inlineStaticsExpr(node.value);
        }
    }, expr->node);
}

}
