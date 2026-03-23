#include "codegen.hpp"
#include <sstream>

namespace falc {

std::string Codegen::emitExpr(const Expr& expr) {
    return std::visit([&](auto& node) -> std::string {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, IntLitExpr>)
            return std::to_string(node.value);

        if constexpr (std::is_same_v<T, FloatLitExpr>) {
            std::ostringstream ss;
            ss << node.value;
            std::string s = ss.str();
            if (s.find('.') == std::string::npos && s.find('e') == std::string::npos)
                s += ".0";
            return s;
        }

        if constexpr (std::is_same_v<T, BoolLitExpr>)
            return node.value ? "True" : "False";

        if constexpr (std::is_same_v<T, NullLitExpr>)
            return "None";

        if constexpr (std::is_same_v<T, CharLitExpr>)
            return "\"" + node.value + "\"";

        if constexpr (std::is_same_v<T, StringLitExpr>)
            return emitString(node.value);

        if constexpr (std::is_same_v<T, IdentExpr>)
            return resolveName(node.name);

        if constexpr (std::is_same_v<T, ThisExpr>)  return "self";
        if constexpr (std::is_same_v<T, SuperExpr>) return "super()";

        if constexpr (std::is_same_v<T, BinaryExpr>)  return emitBinary(node);
        if constexpr (std::is_same_v<T, UnaryExpr>)   return emitUnary(node);

        if constexpr (std::is_same_v<T, TernaryExpr>) {
            return emitExpr(*node.then) + " if " + emitExpr(*node.cond) + " else " + emitExpr(*node.else_);
        }

        if constexpr (std::is_same_v<T, CallExpr>)       return emitCall(node);
        if constexpr (std::is_same_v<T, MethodCallExpr>) return emitMethodCall(node);

        if constexpr (std::is_same_v<T, MemberExpr>) {
            return emitExpr(*node.obj) + "." + node.member;
        }

        if constexpr (std::is_same_v<T, IndexExpr>) {
            return emitExpr(*node.obj) + "[" + emitExpr(*node.index) + "]";
        }

        if constexpr (std::is_same_v<T, SliceExpr>) {
            std::string start = emitExpr(*node.start);
            std::string end   = emitExpr(*node.end);
            if (node.inclusive) {
                end = "(" + end + ") + 1";
            }
            return emitExpr(*node.obj) + "[" + start + ":" + end + "]";
        }

        if constexpr (std::is_same_v<T, RangeExpr>) {
            std::string start = emitExpr(*node.start);
            std::string end   = emitExpr(*node.end);
            std::string stop  = node.inclusive ? "(" + end + ") + 1" : end;
            return "range(" + start + ", " + stop + ")";
        }

        if constexpr (std::is_same_v<T, IsExpr>) {
            return "isinstance(" + emitExpr(*node.expr) + ", " + node.type + ")";
        }

        if constexpr (std::is_same_v<T, ArrayLitExpr>) {
            std::string s = "[";
            for (size_t i = 0; i < node.items.size(); i++) {
                if (i > 0) s += ", ";
                s += emitExpr(*node.items[i]);
            }
            return s + "]";
        }

        if constexpr (std::is_same_v<T, MapLitExpr>) {
            std::string s = "{";
            for (size_t i = 0; i < node.pairs.size(); i++) {
                if (i > 0) s += ", ";
                s += emitExpr(*node.pairs[i].first) + ": " + emitExpr(*node.pairs[i].second);
            }
            return s + "}";
        }

        if constexpr (std::is_same_v<T, AnonFunExpr>) return emitAnonFun(node);

        if constexpr (std::is_same_v<T, AwaitExpr>) {
            return "await " + emitExpr(*node.expr);
        }

        if constexpr (std::is_same_v<T, SpawnExpr>) {
            rtNeeded.insert("asyncio");
            return "asyncio.create_task(" + emitExpr(*node.expr) + ")";
        }

        if constexpr (std::is_same_v<T, AsyncAllExpr>) {
            rtNeeded.insert("asyncio");
            std::string args;
            for (size_t i = 0; i < node.tasks.size(); i++) {
                if (i > 0) args += ", ";
                args += emitExpr(*node.tasks[i]);
            }
            return "await asyncio.gather(" + args + ")";
        }

        if constexpr (std::is_same_v<T, AsyncAnyExpr>) {
            rtNeeded.insert("asyncio");
            std::string args = "[";
            for (size_t i = 0; i < node.tasks.size(); i++) {
                if (i > 0) args += ", ";
                args += emitExpr(*node.tasks[i]);
            }
            args += "]";
            return "await asyncio.wait(" + args + ", return_when=asyncio.FIRST_COMPLETED)";
        }

        if constexpr (std::is_same_v<T, TimeoutExpr>) {
            rtNeeded.insert("asyncio");
            std::string ms = emitExpr(*node.ms);
            return "await asyncio.wait_for(" + emitExpr(*node.expr) + ", timeout=(" + ms + ")/1000)";
        }

        if constexpr (std::is_same_v<T, PyAccessExpr>) return emitPyAccess(node);

        if constexpr (std::is_same_v<T, NamedArgExpr>)
            return node.key + "=" + emitExpr(*node.value);

        if constexpr (std::is_same_v<T, SetComprehensionExpr>) {
            std::string elem = emitExpr(*node.element);
            std::string iter = emitExpr(*node.iterable);
            std::string result = "{" + elem + " for " + node.var + " in " + iter;
            if (node.condition.has_value()) {
                result += " if " + emitExpr(*node.condition.value());
            }
            return result + "}";
        }

        if constexpr (std::is_same_v<T, DictComprehensionExpr>) {
            std::string key  = emitExpr(*node.key);
            std::string val  = emitExpr(*node.value);
            std::string iter = emitExpr(*node.iterable);
            std::string result = "{" + key + ": " + val + " for " + node.var + " in " + iter;
            if (node.condition.has_value()) {
                result += " if " + emitExpr(*node.condition.value());
            }
            return result + "}";
        }

        return "None";
    }, expr.node);
}

std::string Codegen::emitBinary(const BinaryExpr& b) {
    std::string l = emitExpr(*b.left);
    std::string r = emitExpr(*b.right);

    std::string op = b.op;
    if (op == "&&") op = "and";
    if (op == "||") op = "or";

    return "(" + l + " " + op + " " + r + ")";
}

std::string Codegen::emitUnary(const UnaryExpr& u) {
    std::string op = u.op;
    if (op == "!") op = "not ";
    return "(" + op + emitExpr(*u.expr) + ")";
}

std::string Codegen::emitCall(const CallExpr& c) {
    std::string callee = emitExpr(*c.callee);
    std::string args;
    for (size_t i = 0; i < c.args.size(); i++) {
        if (i > 0) args += ", ";
        args += emitExpr(*c.args[i]);
    }
    return callee + "(" + args + ")";
}

std::string Codegen::emitMethodCall(const MethodCallExpr& m) {
    std::string obj = emitExpr(*m.obj);

    std::string args;
    for (size_t i = 0; i < m.args.size(); i++) {
        if (i > 0) args += ", ";
        args += emitExpr(*m.args[i]);
    }

    if (m.method == "trim")      return obj + ".strip()";
    if (m.method == "trimStart") return obj + ".lstrip()";
    if (m.method == "trimEnd")   return obj + ".rstrip()";
    if (m.method == "len")       return "len(" + obj + ")";
    if (m.method == "first")     return obj + "[0]";
    if (m.method == "last")      return obj + "[-1]";
    if (m.method == "isEmpty")   return "(len(" + obj + ") == 0)";
    if (m.method == "contains")  return "(" + args + " in " + obj + ")";
    if (m.method == "del")       { return "__import__('builtins').None if " + obj + ".__delitem__(" + args + ") is None else None"; }
    if (m.method == "flat")      return "[_x for _sub in " + obj + " for _x in _sub]";
    if (m.method == "unique")    return "list(dict.fromkeys(" + obj + "))";
    if (m.method == "sum")       return "sum(" + obj + ")";
    if (m.method == "min")       return "min(" + obj + ")";
    if (m.method == "max")       return "max(" + obj + ")";
    if (m.method == "toInt")     return "int(" + obj + ")";
    if (m.method == "toFloat")   return "float(" + obj + ")";
    if (m.method == "toString")  return "str(" + obj + ")";
    if (m.method == "abs")       return "abs(" + obj + ")";
    if (m.method == "round")     return "round(" + obj + ")";
    if (m.method == "floor")     return "__import__('math').floor(" + obj + ")";
    if (m.method == "ceil")      return "__import__('math').ceil(" + obj + ")";
    if (m.method == "pow")       return "(" + obj + " ** " + args + ")";
    if (m.method == "clamp") {
        return "max(" + obj + ", min(" + obj + ", " + args + "))";
    }
    if (m.method == "repeat")    return "(" + obj + " * " + args + ")";
    if (m.method == "padStart")  return obj + ".rjust(" + args + ")";
    if (m.method == "padEnd")    return obj + ".ljust(" + args + ")";
    if (m.method == "count") {
        if (!m.args.empty()) return "sum(1 for _x in " + obj + " if " + args + "(_x))";
        return "len(" + obj + ")";
    }
    if (m.method == "any") {
        if (!m.args.empty()) return "any(" + args + "(_x) for _x in " + obj + ")";
        return "any(" + obj + ")";
    }
    if (m.method == "all") {
        if (!m.args.empty()) return "all(" + args + "(_x) for _x in " + obj + ")";
        return "all(" + obj + ")";
    }
    if (m.method == "map")      return "list(map(" + args + ", " + obj + "))";
    if (m.method == "filter")   return "list(filter(" + args + ", " + obj + "))";
    if (m.method == "reduce")   return "functools.reduce(" + args + ", " + obj + ")";
    if (m.method == "forEach")  return "[" + args + "(_x) for _x in " + obj + "]";
    if (m.method == "sortBy")   return obj + ".sort(key=" + args + ")";
    if (m.method == "zip")      return "list(zip(" + obj + ", " + args + "))";
    if (m.method == "slice")    return obj + "[" + args + "]";
    if (m.method == "indexOf")  return obj + ".index(" + args + ")";
    if (m.method == "reverse" && m.args.empty()) return obj + "[::-1]";
    if (m.method == "keys")     return obj + ".keys()";
    if (m.method == "values")   return obj + ".values()";
    if (m.method == "entries")  return obj + ".items()";
    if (m.method == "has")      return "(" + args + " in " + obj + ")";
    if (m.method == "merge")    return "{**" + obj + ", **" + args + "}";
    if (m.method == "del" && !m.args.empty()) {
        return "(lambda d, k: d.pop(k, None))(" + obj + ", " + args + ")";
    }
    if (m.method == "message" && m.args.empty()) {
        return "(" + obj + ".args[0] if " + obj + ".args else str(" + obj + "))";
    }

    return obj + "." + m.method + "(" + args + ")";
}

std::string Codegen::emitAnonFun(const AnonFunExpr& a) {
    if (a.body.size() == 1 && std::holds_alternative<ReturnStmt>(a.body[0]->node)) {
        auto& ret = std::get<ReturnStmt>(a.body[0]->node);
        if (ret.values.size() == 1) {
            std::string params;
            for (size_t i = 0; i < a.params.size(); i++) {
                if (i > 0) params += ", ";
                params += a.params[i].name;
            }
            return "lambda " + params + ": " + emitExpr(*ret.values[0]);
        }
    }

    // multi-statement body
    std::string name = "_anon_" + std::to_string(++anonCount);

    std::string params;
    for (size_t i = 0; i < a.params.size(); i++) {
        if (i > 0) params += ", ";
        if (a.params[i].variadic) params += "*" + a.params[i].name;
        else params += a.params[i].name;
    }

    emit(ind() + "def " + name + "(" + params + "):\n");
    push();
    if (a.body.empty()) {
        emitLine("pass");
    } else {
        emitBlock(const_cast<Block&>(a.body));
    }
    pop();

    return name;
}

std::string Codegen::emitString(const std::string& raw) {
    if (raw.find("${") == std::string::npos) {
        return "\"" + raw + "\"";
    }

// f
    std::string result = "f\"";
    size_t i = 0;
    while (i < raw.size()) {
        if (raw[i] == '\\' && i + 1 < raw.size() && raw[i+1] == '$') {
            result += "{{";
            i += 2;
        } else if (raw[i] == '$' && i + 1 < raw.size() && raw[i+1] == '{') {
            i += 2;
            int depth = 1;
            std::string inner;
            while (i < raw.size() && depth > 0) {
                if (raw[i] == '{') depth++;
                else if (raw[i] == '}') { depth--; if (depth == 0) break; }
                inner += raw[i++];
            }
            if (i < raw.size()) i++;
            result += "{" + inner + "}";
        } else if (raw[i] == '{') {
            result += "{{";
            i++;
        } else if (raw[i] == '}') {
            result += "}}";
            i++;
        } else {
            result += raw[i++];
        }
    }
    result += "\"";
    return result;
}

std::string Codegen::emitPyAccess(const PyAccessExpr& p) {
    std::string result;
    for (size_t i = 0; i < p.path.size(); i++) {
        if (i > 0) result += ".";
        result += p.path[i];
    }
    return result;
}

}
