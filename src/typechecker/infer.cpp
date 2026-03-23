#include "typechecker.hpp"

namespace falc {

TypeInfo TypeChecker::inferExpr(const Expr& expr) {
    return std::visit([&](auto& node) -> TypeInfo {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, IntLitExpr>)    return TypeInfo::intT();
        if constexpr (std::is_same_v<T, FloatLitExpr>)  return TypeInfo::floatT();
        if constexpr (std::is_same_v<T, BoolLitExpr>)   return TypeInfo::boolT();
        if constexpr (std::is_same_v<T, NullLitExpr>)   return TypeInfo::nullT();
        if constexpr (std::is_same_v<T, CharLitExpr>)   return TypeInfo::charT();
        if constexpr (std::is_same_v<T, StringLitExpr>) return TypeInfo::stringT();

        if constexpr (std::is_same_v<T, IdentExpr>) {
            auto* sym = lookup(node.name, node.line);
            if (sym) return sym->type;
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, ThisExpr>)  return TypeInfo::unknown();
        if constexpr (std::is_same_v<T, SuperExpr>) return TypeInfo::unknown();

        if constexpr (std::is_same_v<T, BinaryExpr>) return inferBinary(node);

        if constexpr (std::is_same_v<T, UnaryExpr>) {
            inferExpr(*node.expr);
            if (node.op == "!") return TypeInfo::boolT();
            return inferExpr(*node.expr);
        }

        if constexpr (std::is_same_v<T, TernaryExpr>) {
            inferExpr(*node.cond);
            auto t = inferExpr(*node.then);
            inferExpr(*node.else_);
            return t;
        }

        if constexpr (std::is_same_v<T, CallExpr>) {
            inferExpr(*node.callee);
            for (auto& a : node.args) inferExpr(*a);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, MethodCallExpr>) {
            inferExpr(*node.obj);
            for (auto& a : node.args) inferExpr(*a);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, MemberExpr>) {
            inferExpr(*node.obj);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, IndexExpr>) {
            inferExpr(*node.obj);
            inferExpr(*node.index);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, SliceExpr>) {
            inferExpr(*node.obj);
            inferExpr(*node.start);
            inferExpr(*node.end);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, RangeExpr>) {
            inferExpr(*node.start);
            inferExpr(*node.end);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, IsExpr>) {
            inferExpr(*node.expr);
            return TypeInfo::boolT();
        }

        if constexpr (std::is_same_v<T, ArrayLitExpr>) {
            for (auto& item : node.items) inferExpr(*item);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, MapLitExpr>) {
            for (auto& [k, v] : node.pairs) { inferExpr(*k); inferExpr(*v); }
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, AnonFunExpr>) {
            pushScope();
            for (auto& p : node.params) {
                TypeInfo pType = p.typeAnn
                    ? typeFromAnnotation(*p.typeAnn, node.line)
                    : TypeInfo::unknown();
                Symbol sym; sym.name = p.name; sym.type = pType; sym.line = node.line;
                define(p.name, sym);
            }
            for (auto& s : node.body) checkStmt(*s);
            popScope();
            return {TypeKind::Fun, ""};
        }

        if constexpr (std::is_same_v<T, AwaitExpr>) {
            inferExpr(*node.expr);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, SpawnExpr>) {
            inferExpr(*node.expr);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, AsyncAllExpr> || std::is_same_v<T, AsyncAnyExpr>) {
            for (auto& t : node.tasks) inferExpr(*t);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, TimeoutExpr>) {
            inferExpr(*node.expr);
            inferExpr(*node.ms);
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, PyAccessExpr>) {
            return TypeInfo::unknown();
        }

        if constexpr (std::is_same_v<T, NamedArgExpr>) {
            return inferExpr(*node.value);
        }

        return TypeInfo::unknown();
    }, expr.node);
}

TypeInfo TypeChecker::inferBinary(const BinaryExpr& b) {
    TypeInfo left  = inferExpr(*b.left);
    TypeInfo right = inferExpr(*b.right);

    static const std::vector<std::string> boolOps = {
        "==", "!=", ">", "<", ">=", "<=", "&&", "||"
    };
    for (auto& op : boolOps) {
        if (b.op == op) return TypeInfo::boolT();
    }

    if (b.op == "+" || b.op == "-" || b.op == "*" || b.op == "/" || b.op == "%" || b.op == "**") {
        if (left.kind == TypeKind::Float || right.kind == TypeKind::Float) return TypeInfo::floatT();
        if (left.kind == TypeKind::Int   && right.kind == TypeKind::Int)   return TypeInfo::intT();
        if (b.op == "+" && left.kind == TypeKind::String) return TypeInfo::stringT();
    }

    return TypeInfo::unknown();
}

}
