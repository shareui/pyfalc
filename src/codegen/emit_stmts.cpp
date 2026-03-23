#include "codegen.hpp"

namespace falc {

void Codegen::emitStmt(const Stmt& stmt) {
    if (opts.debug) {
        emitLine("# line " + std::to_string(stmt.line));
    }

    std::visit([&](auto& node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, SetStmt>) {
            std::string val = emitExpr(*node.value);
            emitLine(node.name + " = " + val);
        }

        else if constexpr (std::is_same_v<T, StaticStmt>) {
            emitLine("# static " + node.name + " (not inlined)");
        }

        else if constexpr (std::is_same_v<T, AssignStmt>) {
            std::string target = emitExpr(*node.target);
            std::string val    = emitExpr(*node.value);
            emitLine(target + " " + node.op + " " + val);
        }

        else if constexpr (std::is_same_v<T, MultiAssignStmt>) {
            std::string lhs;
            for (size_t i = 0; i < node.targets.size(); i++) {
                if (i > 0) lhs += ", ";
                lhs += node.targets[i];
            }
            emitLine(lhs + " = " + emitExpr(*node.value));
        }

        else if constexpr (std::is_same_v<T, DestructureMapStmt>) {
            for (auto& b : node.bindings) {
                std::string src = emitExpr(*node.source);
                emitLine(b.localName + " = " + src + "[\"" + b.key + "\"]");
            }
        }

        else if constexpr (std::is_same_v<T, DestructureArrayStmt>) {
            std::string src = emitExpr(*node.source);
            for (size_t i = 0; i < node.bindings.size(); i++) {
                if (node.bindings[i] == "_") continue;
                emitLine(node.bindings[i] + " = " + src + "[" + std::to_string(i) + "]");
            }
        }

        else if constexpr (std::is_same_v<T, ReturnStmt>) {
            if (node.values.empty()) {
                emitLine("return");
            } else if (node.values.size() == 1) {
                emitLine("return " + emitExpr(*node.values[0]));
            } else {
                std::string vals;
                for (size_t i = 0; i < node.values.size(); i++) {
                    if (i > 0) vals += ", ";
                    vals += emitExpr(*node.values[i]);
                }
                emitLine("return " + vals);
            }
        }

        else if constexpr (std::is_same_v<T, RecurStmt>) {
            // should be removed by optimizer
            emitLine("# recur (not expanded)");
        }

        else if constexpr (std::is_same_v<T, SpaceStmt>) {
            emitLine("pass");
        }

        else if constexpr (std::is_same_v<T, BreakStmt>) {
            emitLine("break");
        }

        else if constexpr (std::is_same_v<T, ContinueStmt>) {
            emitLine("continue");
        }

        else if constexpr (std::is_same_v<T, ExprStmt>) {
            emitLine(emitExpr(*node.expr));
        }

        else if constexpr (std::is_same_v<T, IfStmt>) {
            emitLine("if " + emitExpr(*node.cond) + ":");
            push(); emitBlock(node.then); pop();
            for (auto& elif : node.elifs) {
                emitLine("elif " + emitExpr(*elif.cond) + ":");
                push(); emitBlock(elif.body); pop();
            }
            if (node.else_) {
                emitLine("else:");
                push(); emitBlock(*node.else_); pop();
            }
        }

        else if constexpr (std::is_same_v<T, WhileStmt>) {
            emitLine("while " + emitExpr(*node.cond) + ":");
            push(); emitBlock(node.body); pop();
        }

        else if constexpr (std::is_same_v<T, ForInStmt>) {
            std::string iter = emitExpr(*node.iterable);
            if (node.indexVar) {
                emitLine("for " + *node.indexVar + ", " + node.var + " in enumerate(" + iter + "):");
            } else {
                emitLine("for " + node.var + " in " + iter + ":");
            }
            push(); emitBlock(node.body); pop();
        }

        else if constexpr (std::is_same_v<T, ForRangeStmt>) {
            std::string start = emitExpr(*node.start);
            std::string end   = emitExpr(*node.end);
            std::string stop  = node.inclusive
                ? "(" + end + ") + 1"
                : end;
            emitLine("for " + node.var + " in range(" + start + ", " + stop + "):");
            push(); emitBlock(node.body); pop();
        }

        else if constexpr (std::is_same_v<T, LoopStmt>) {
            emitLine("while True:");
            push(); emitBlock(node.body); pop();
        }

        else if constexpr (std::is_same_v<T, SwitchStmt>) {
            std::string expr = emitExpr(*node.expr);
            emitLine("match " + expr + ":");
            push();
            for (auto& c : node.cases) {
                emitLine("case " + emitExpr(*c.value) + ":");
                push(); emitBlock(c.body); pop();
            }
            if (node.else_) {
                emitLine("case _:");
                push(); emitBlock(*node.else_); pop();
            }
            pop();
        }

        else if constexpr (std::is_same_v<T, SusCatchStmt>) {
            emitLine("try:");
            push(); emitBlock(node.tryBlock); pop();
            emitLine("except Exception as " + node.errVar + ":");
            push();
            emitBlock(node.catchBlock);
            pop();
        }

        else if constexpr (std::is_same_v<T, PanicStmt>) {
            emitLine("raise RuntimeError(" + emitExpr(*node.message) + ")");
        }

        else if constexpr (std::is_same_v<T, FunDecl>) {
            emitFunDecl(node, false);
        }

        else if constexpr (std::is_same_v<T, ClassDecl>) {
            emitClassDecl(node);
        }

        else if constexpr (std::is_same_v<T, InterfaceDecl>) {
            emitInterfaceDecl(node);
        }

        else if constexpr (std::is_same_v<T, EnumDecl>) {
            emitEnumDecl(node);
        }

        else if constexpr (std::is_same_v<T, ImportStmt>) {
            emitImportStmt(node);
        }

        else if constexpr (std::is_same_v<T, MetainfoStmt>) {
            for (auto& f : node.fields) {
                emitLine("__" + f.key + "__ = " + emitExpr(*f.value));
            }
        }

    }, stmt.node);
}

void Codegen::emitBlock(const Block& block) {
    blockDepth++;
    if (block.empty()) {
        emitLine("pass");
    } else {
        for (auto& s : block) emitStmt(*s);
    }
    popShadowsAtDepth(blockDepth);
    blockDepth--;
}

}
