#include "optimizer.hpp"
#include "parser_helpers.hpp"
#include <cmath>

namespace falc {

void Optimizer::foldConstants(Program& prog) {
    for (auto& stmt : prog.stmts) foldStmt(stmt);
}

void Optimizer::foldStmt(StmtPtr& stmt) {
    std::visit([&](auto& node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, SetStmt>)    { foldExpr(node.value); }
        else if constexpr (std::is_same_v<T, StaticStmt>) { foldExpr(node.value); }
        else if constexpr (std::is_same_v<T, AssignStmt>) { foldExpr(node.value); }
        else if constexpr (std::is_same_v<T, ReturnStmt>) { for (auto& v : node.values) foldExpr(v); }
        else if constexpr (std::is_same_v<T, ExprStmt>)   { foldExpr(node.expr); }
        else if constexpr (std::is_same_v<T, PanicStmt>)  { foldExpr(node.message); }
        else if constexpr (std::is_same_v<T, MetainfoStmt>) {
            for (auto& f : node.fields) foldExpr(f.value);
        }
        else if constexpr (std::is_same_v<T, RecurStmt>)  { for (auto& a : node.args) foldExpr(a); }
        else if constexpr (std::is_same_v<T, IfStmt>) {
            foldExpr(node.cond);
            foldBlock(node.then);
            for (auto& elif : node.elifs) { foldExpr(elif.cond); foldBlock(elif.body); }
            if (node.else_) foldBlock(*node.else_);
        }
        else if constexpr (std::is_same_v<T, WhileStmt>) {
            foldExpr(node.cond); foldBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, ForInStmt>) {
            foldExpr(node.iterable); foldBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, ForRangeStmt>) {
            foldExpr(node.start); foldExpr(node.end); foldBlock(node.body);
        }
        else if constexpr (std::is_same_v<T, LoopStmt>)    { foldBlock(node.body); }
        else if constexpr (std::is_same_v<T, SusCatchStmt>) {
            foldBlock(node.tryBlock); foldBlock(node.catchBlock);
        }
        else if constexpr (std::is_same_v<T, SwitchStmt>) {
            foldExpr(node.expr);
            for (auto& c : node.cases) { foldExpr(c.value); foldBlock(c.body); }
            if (node.else_) foldBlock(*node.else_);
        }
        else if constexpr (std::is_same_v<T, FunDecl>)  { foldBlock(node.body); }
        else if constexpr (std::is_same_v<T, ClassDecl>) {
            for (auto& m : node.methods) foldBlock(m.body);
        }
    }, stmt->node);
}

void Optimizer::foldBlock(Block& block) {
    for (auto& s : block) foldStmt(s);
}

void Optimizer::foldExpr(ExprPtr& expr) {
    std::visit([&](auto& node) {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, BinaryExpr>) {
            foldExpr(node.left); foldExpr(node.right);
        }
        else if constexpr (std::is_same_v<T, UnaryExpr>) { foldExpr(node.expr); }
        else if constexpr (std::is_same_v<T, TernaryExpr>) {
            foldExpr(node.cond); foldExpr(node.then); foldExpr(node.else_);
        }
        else if constexpr (std::is_same_v<T, ArrayLitExpr>) {
            for (auto& item : node.items) foldExpr(item);
        }
        else if constexpr (std::is_same_v<T, CallExpr>) {
            foldExpr(node.callee); for (auto& a : node.args) foldExpr(a);
        }
        else if constexpr (std::is_same_v<T, MethodCallExpr>) {
            foldExpr(node.obj); for (auto& a : node.args) foldExpr(a);
        }
        else if constexpr (std::is_same_v<T, IndexExpr>) {
            foldExpr(node.obj); foldExpr(node.index);
        }
        else if constexpr (std::is_same_v<T, SliceExpr>) {
            foldExpr(node.obj); foldExpr(node.start); foldExpr(node.end);
        }
        else if constexpr (std::is_same_v<T, AwaitExpr>) { foldExpr(node.expr); }
        else if constexpr (std::is_same_v<T, SpawnExpr>) { foldExpr(node.expr); }
    }, expr->node);

    if (std::holds_alternative<BinaryExpr>(expr->node)) {
        ConstVal cv;
        if (tryFoldBinary(std::get<BinaryExpr>(expr->node), cv)) {
            expr = constValToExpr(cv, expr->line);
        }
    }
    else if (std::holds_alternative<UnaryExpr>(expr->node)) {
        ConstVal cv;
        if (tryFoldUnary(std::get<UnaryExpr>(expr->node), cv)) {
            expr = constValToExpr(cv, expr->line);
        }
    }
}

bool Optimizer::exprToConstVal(const Expr& expr, ConstVal& out) {
    if (std::holds_alternative<IntLitExpr>(expr.node)) {
        out = {ConstVal::Kind::Int};
        out.ival = std::get<IntLitExpr>(expr.node).value;
        return true;
    }
    if (std::holds_alternative<FloatLitExpr>(expr.node)) {
        out = {ConstVal::Kind::Float};
        out.fval = std::get<FloatLitExpr>(expr.node).value;
        return true;
    }
    if (std::holds_alternative<StringLitExpr>(expr.node)) {
        out = {ConstVal::Kind::String};
        out.sval = std::get<StringLitExpr>(expr.node).value;
        return true;
    }
    if (std::holds_alternative<BoolLitExpr>(expr.node)) {
        out = {ConstVal::Kind::Bool};
        out.bval = std::get<BoolLitExpr>(expr.node).value;
        return true;
    }
    return false;
}

ExprPtr Optimizer::constValToExpr(const ConstVal& v, int line) {
    switch (v.kind) {
        case ConstVal::Kind::Int:
            return makeExpr(IntLitExpr{v.ival, line}, line);
        case ConstVal::Kind::Float:
            return makeExpr(FloatLitExpr{v.fval, line}, line);
        case ConstVal::Kind::String:
            return makeExpr(StringLitExpr{v.sval, line}, line);
        case ConstVal::Kind::Bool:
            return makeExpr(BoolLitExpr{v.bval, line}, line);
    }
    return makeExpr(NullLitExpr{line}, line);
}

bool Optimizer::tryFoldBinary(const BinaryExpr& b, ConstVal& out) {
    ConstVal lv, rv;
    if (!exprToConstVal(*b.left, lv)) return false;
    if (!exprToConstVal(*b.right, rv)) return false;

    // int op int
    if (lv.kind == ConstVal::Kind::Int && rv.kind == ConstVal::Kind::Int) {
        if (b.op == "+")  { out = {ConstVal::Kind::Int}; out.ival = lv.ival + rv.ival; return true; }
        if (b.op == "-")  { out = {ConstVal::Kind::Int}; out.ival = lv.ival - rv.ival; return true; }
        if (b.op == "*")  { out = {ConstVal::Kind::Int}; out.ival = lv.ival * rv.ival; return true; }
        if (b.op == "%")  { if (rv.ival != 0) { out = {ConstVal::Kind::Int}; out.ival = lv.ival % rv.ival; return true; } }
        if (b.op == "**") { out = {ConstVal::Kind::Float}; out.fval = std::pow((double)lv.ival, (double)rv.ival); return true; }
        if (b.op == "/")  { if (rv.ival != 0) { out = {ConstVal::Kind::Int}; out.ival = lv.ival / rv.ival; return true; } }
        if (b.op == "==") { out = {ConstVal::Kind::Bool}; out.bval = lv.ival == rv.ival; return true; }
        if (b.op == "!=") { out = {ConstVal::Kind::Bool}; out.bval = lv.ival != rv.ival; return true; }
        if (b.op == ">")  { out = {ConstVal::Kind::Bool}; out.bval = lv.ival > rv.ival;  return true; }
        if (b.op == "<")  { out = {ConstVal::Kind::Bool}; out.bval = lv.ival < rv.ival;  return true; }
        if (b.op == ">=") { out = {ConstVal::Kind::Bool}; out.bval = lv.ival >= rv.ival; return true; }
        if (b.op == "<=") { out = {ConstVal::Kind::Bool}; out.bval = lv.ival <= rv.ival; return true; }
    }

    // float arithmetic
    if ((lv.kind == ConstVal::Kind::Float || lv.kind == ConstVal::Kind::Int) &&
        (rv.kind == ConstVal::Kind::Float || rv.kind == ConstVal::Kind::Int)) {
        double l = lv.kind == ConstVal::Kind::Float ? lv.fval : (double)lv.ival;
        double r = rv.kind == ConstVal::Kind::Float ? rv.fval : (double)rv.ival;
        if (lv.kind == ConstVal::Kind::Float || rv.kind == ConstVal::Kind::Float) {
            if (b.op == "+")  { out = {ConstVal::Kind::Float}; out.fval = l + r; return true; }
            if (b.op == "-")  { out = {ConstVal::Kind::Float}; out.fval = l - r; return true; }
            if (b.op == "*")  { out = {ConstVal::Kind::Float}; out.fval = l * r; return true; }
            if (b.op == "/")  { if (r != 0) { out = {ConstVal::Kind::Float}; out.fval = l / r; return true; } }
            if (b.op == "**") { out = {ConstVal::Kind::Float}; out.fval = std::pow(l, r); return true; }
        }
    }

    // string concn
    if (lv.kind == ConstVal::Kind::String && rv.kind == ConstVal::Kind::String && b.op == "+") {
        out = {ConstVal::Kind::String}; out.sval = lv.sval + rv.sval; return true;
    }

    // bool logic
    if (lv.kind == ConstVal::Kind::Bool && rv.kind == ConstVal::Kind::Bool) {
        if (b.op == "&&") { out = {ConstVal::Kind::Bool}; out.bval = lv.bval && rv.bval; return true; }
        if (b.op == "||") { out = {ConstVal::Kind::Bool}; out.bval = lv.bval || rv.bval; return true; }
        if (b.op == "==") { out = {ConstVal::Kind::Bool}; out.bval = lv.bval == rv.bval; return true; }
        if (b.op == "!=") { out = {ConstVal::Kind::Bool}; out.bval = lv.bval != rv.bval; return true; }
    }

    return false;
}

bool Optimizer::tryFoldUnary(const UnaryExpr& u, ConstVal& out) {
    ConstVal v;
    if (!exprToConstVal(*u.expr, v)) return false;

    if (u.op == "!" && v.kind == ConstVal::Kind::Bool) {
        out = {ConstVal::Kind::Bool}; out.bval = !v.bval; return true;
    }
    if (u.op == "-" && v.kind == ConstVal::Kind::Int) {
        out = {ConstVal::Kind::Int}; out.ival = -v.ival; return true;
    }
    if (u.op == "-" && v.kind == ConstVal::Kind::Float) {
        out = {ConstVal::Kind::Float}; out.fval = -v.fval; return true;
    }
    return false;
}

}
