#include "typechecker.hpp"

namespace falc {

TypeChecker::TypeChecker(const std::string& filename)
    : filename(filename) {}

Scope* TypeChecker::currentScope() {
    return scopes.back();
}

void TypeChecker::pushScope() {
    Scope* parent = scopes.empty() ? nullptr : scopes.back();
    scopes.push_back(new Scope(parent));
}

void TypeChecker::popScope() {
    delete scopes.back();
    scopes.pop_back();
}

void TypeChecker::define(const std::string& name, Symbol sym) {
    currentScope()->define(name, std::move(sym));
}

Symbol* TypeChecker::lookup(const std::string& name, int /*line*/) {
    return currentScope()->lookup(name);
}

TypeInfo TypeChecker::typeFromAnnotation(const std::string& ann, int line) {
    if (ann == "int")    return TypeInfo::intT();
    if (ann == "fl")     return TypeInfo::floatT();
    if (ann == "bool")   return TypeInfo::boolT();
    if (ann == "string") return TypeInfo::stringT();
    if (ann == "char")   return TypeInfo::charT();
    if (ann == "null")   return TypeInfo::nullT();
    if (ann == "any" || ann == "unknown") {
        return TypeInfo::unknown();
    }
    return TypeInfo::named(ann);
}

void TypeChecker::collectExports(const Program& prog) {
    for (auto& stmt : prog.stmts) {
        std::visit([&](auto& node) {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, FunDecl>) {
                if (node.isExportable) {
                    Symbol sym;
                    sym.name = node.name;
                    sym.type = {TypeKind::Fun, node.name};
                    sym.isExportable = true;
                    sym.line = node.line;
                    exports[node.name] = sym;
                }
            } else if constexpr (std::is_same_v<T, ClassDecl>) {
                if (node.isExportable) {
                    Symbol sym;
                    sym.name = node.name;
                    sym.type = TypeInfo::named(node.name);
                    sym.isExportable = true;
                    sym.line = node.line;
                    exports[node.name] = sym;
                }
            } else if constexpr (std::is_same_v<T, EnumDecl>) {
                if (node.isExportable) {
                    Symbol sym;
                    sym.name = node.name;
                    sym.type = TypeInfo::named(node.name);
                    sym.isExportable = true;
                    sym.line = node.line;
                    exports[node.name] = sym;
                }
            }
        }, stmt->node);
    }
}

void TypeChecker::check(const Program& prog) {
    pushScope();
    collectExports(prog);
    for (auto& stmt : prog.stmts) {
        checkStmt(*stmt);
    }
    popScope();
}

void TypeChecker::checkBlock(const Block& block) {
    pushScope();
    for (auto& stmt : block) {
        checkStmt(*stmt);
    }
    popScope();
}

void TypeChecker::checkRecurIsLast(const Block& block, int /*funLine*/) {
    for (size_t i = 0; i < block.size(); i++) {
        if (std::holds_alternative<RecurStmt>(block[i]->node) && i != block.size() - 1) {
            throw RecurError("recur must be the last statement in the function", block[i]->line);
        }
        if (std::holds_alternative<IfStmt>(block[i]->node)) {
            auto& ifS = std::get<IfStmt>(block[i]->node);
            auto checkBranch = [&](const Block& b) {
                for (size_t j = 0; j < b.size(); j++) {
                    if (std::holds_alternative<RecurStmt>(b[j]->node) && j != b.size() - 1) {
                        throw RecurError("recur must be the last statement in its branch", b[j]->line);
                    }
                }
            };
            checkBranch(ifS.then);
            for (auto& elif : ifS.elifs) checkBranch(elif.body);
            if (ifS.else_) checkBranch(*ifS.else_);
        }
    }
}

void TypeChecker::checkStmt(const Stmt& stmt) {
    std::visit([&](auto& node) {
        using T = std::decay_t<decltype(node)>;

        if constexpr (std::is_same_v<T, SetStmt>) {
            TypeInfo valType = inferExpr(*node.value);

            if (node.typeAnn.has_value()) {
                TypeInfo annType = typeFromAnnotation(*node.typeAnn, node.line);
                if (!annType.compatible(valType) && !valType.isUnknown()) {
                    throw TypeError(
                        "type mismatch: annotated '" + annType.str() +
                        "' but got '" + valType.str() + "'",
                        node.line, filename
                    );
                }
                valType = annType;
            }

            auto* existing = currentScope()->lookupLocal(node.name);
            if (existing) {
                if (!existing->type.compatible(valType) && !valType.isUnknown()) {
                    throw TypeError(
                        "cannot reassign '" + node.name + "' to incompatible type '" +
                        valType.str() + "' (was '" + existing->type.str() + "')",
                        node.line, filename
                    );
                }
            } else {
                Symbol sym;
                sym.name = node.name;
                sym.type = valType;
                sym.line = node.line;
                define(node.name, sym);
            }
        }

        else if constexpr (std::is_same_v<T, StaticStmt>) {
            TypeInfo valType = inferExpr(*node.value);
            Symbol sym;
            sym.name = node.name;
            sym.type = valType;
            sym.isStatic = true;
            sym.isMutable = false;
            sym.line = node.line;
            define(node.name, sym);
        }

        else if constexpr (std::is_same_v<T, AssignStmt>) {
            inferExpr(*node.target);
            inferExpr(*node.value);
        }

        else if constexpr (std::is_same_v<T, MultiAssignStmt>) {
            inferExpr(*node.value);
            for (auto& name : node.targets) {
                if (!currentScope()->lookup(name)) {
                    Symbol sym; sym.name = name; sym.type = TypeInfo::unknown(); sym.line = node.line;
                    define(name, sym);
                }
            }
        }

        else if constexpr (std::is_same_v<T, DestructureMapStmt>) {
            inferExpr(*node.source);
            for (auto& b : node.bindings) {
                Symbol sym; sym.name = b.localName; sym.type = TypeInfo::unknown(); sym.line = node.line;
                define(b.localName, sym);
            }
        }

        else if constexpr (std::is_same_v<T, DestructureArrayStmt>) {
            inferExpr(*node.source);
            for (auto& name : node.bindings) {
                if (name == "_") continue;
                Symbol sym; sym.name = name; sym.type = TypeInfo::unknown(); sym.line = node.line;
                define(name, sym);
            }
        }

        else if constexpr (std::is_same_v<T, FunDecl>)       { checkFunDecl(node); }
        else if constexpr (std::is_same_v<T, ClassDecl>)     { checkClassDecl(node); }
        else if constexpr (std::is_same_v<T, InterfaceDecl>) { checkInterfaceDecl(node); }
        else if constexpr (std::is_same_v<T, EnumDecl>)      { checkEnumDecl(node); }

        else if constexpr (std::is_same_v<T, ImportStmt>) {
            if (!node.useAll) {
                for (auto& item : node.items) {
                    std::string localName = item.alias.value_or(item.name);
                    Symbol sym; sym.name = localName; sym.type = TypeInfo::unknown(); sym.line = node.line;
                    define(localName, sym);
                }
            }
        }

        else if constexpr (std::is_same_v<T, IfStmt>) {
            inferExpr(*node.cond);
            checkBlock(node.then);
            for (auto& elif : node.elifs) { inferExpr(*elif.cond); checkBlock(elif.body); }
            if (node.else_) checkBlock(*node.else_);
        }

        else if constexpr (std::is_same_v<T, WhileStmt>) {
            inferExpr(*node.cond);
            bool prev = inLoop; inLoop = true;
            checkBlock(node.body);
            inLoop = prev;
        }

        else if constexpr (std::is_same_v<T, ForInStmt>) {
            inferExpr(*node.iterable);
            bool prev = inLoop; inLoop = true;
            pushScope();
            Symbol sym; sym.name = node.var; sym.type = TypeInfo::unknown(); sym.line = node.line;
            define(node.var, sym);
            if (node.indexVar) {
                Symbol isym; isym.name = *node.indexVar; isym.type = TypeInfo::intT(); isym.line = node.line;
                define(*node.indexVar, isym);
            }
            for (auto& s : node.body) checkStmt(*s);
            popScope();
            inLoop = prev;
        }

        else if constexpr (std::is_same_v<T, ForRangeStmt>) {
            inferExpr(*node.start);
            inferExpr(*node.end);
            bool prev = inLoop; inLoop = true;
            pushScope();
            Symbol sym; sym.name = node.var; sym.type = TypeInfo::intT(); sym.line = node.line;
            define(node.var, sym);
            for (auto& s : node.body) checkStmt(*s);
            popScope();
            inLoop = prev;
        }

        else if constexpr (std::is_same_v<T, LoopStmt>) {
            bool prev = inLoop; inLoop = true;
            checkBlock(node.body);
            inLoop = prev;
        }

        else if constexpr (std::is_same_v<T, BreakStmt>) {
            if (!inLoop) throw TypeError("'break' outside of loop", node.line, filename);
        }

        else if constexpr (std::is_same_v<T, ContinueStmt>) {
            if (!inLoop) throw TypeError("'continue' outside of loop", node.line, filename);
        }

        else if constexpr (std::is_same_v<T, SwitchStmt>) {
            inferExpr(*node.expr);
            for (auto& c : node.cases) { inferExpr(*c.value); checkBlock(c.body); }
            if (node.else_) checkBlock(*node.else_);
        }

        else if constexpr (std::is_same_v<T, SusCatchStmt>) {
            checkBlock(node.tryBlock);
            pushScope();
            Symbol sym; sym.name = node.errVar; sym.type = TypeInfo::unknown(); sym.line = node.line;
            define(node.errVar, sym);
            for (auto& s : node.catchBlock) checkStmt(*s);
            popScope();
        }

        else if constexpr (std::is_same_v<T, PanicStmt>)  { inferExpr(*node.message); }
        else if constexpr (std::is_same_v<T, ReturnStmt>) { for (auto& v : node.values) inferExpr(*v); }
        else if constexpr (std::is_same_v<T, RecurStmt>)  { for (auto& a : node.args)   inferExpr(*a); }
        else if constexpr (std::is_same_v<T, ExprStmt>)   { inferExpr(*node.expr); }

    }, stmt.node);
}

void TypeChecker::checkFunDecl(const FunDecl& f) {
    Symbol funSym;
    funSym.name = f.name;
    funSym.type = {TypeKind::Fun, f.name};
    funSym.isExportable = f.isExportable;
    funSym.line = f.line;
    define(f.name, funSym);

    bool prevPure = inPureFun;
    auto prevReturn = currentReturnType;
    inPureFun = f.isPure;
    currentReturnType = f.returnType
        ? std::optional<TypeInfo>(typeFromAnnotation(*f.returnType, f.line))
        : std::nullopt;

    pushScope();

    for (auto& p : f.params) {
        TypeInfo pType = p.typeAnn
            ? typeFromAnnotation(*p.typeAnn, f.line)
            : TypeInfo::unknown();
        Symbol sym; sym.name = p.name; sym.type = pType; sym.line = f.line;
        define(p.name, sym);
    }

    if (f.isPure) checkPureBody(f.body);

    bool hasRecur = false;
    for (auto& s : f.body) {
        if (std::holds_alternative<RecurStmt>(s->node)) { hasRecur = true; break; }
    }
    if (hasRecur) checkRecurIsLast(f.body, f.line);

    for (auto& s : f.body) checkStmt(*s);

    popScope();
    inPureFun = prevPure;
    currentReturnType = prevReturn;
}

void TypeChecker::checkClassDecl(const ClassDecl& c) {
    Symbol classSym;
    classSym.name = c.name;
    classSym.type = TypeInfo::named(c.name);
    classSym.isExportable = c.isExportable;
    classSym.line = c.line;
    define(c.name, classSym);

    pushScope();
    Symbol thisSym; thisSym.name = "this"; thisSym.type = TypeInfo::named(c.name); thisSym.line = c.line;
    define("this", thisSym);

    for (auto& m : c.methods) checkFunDecl(m);
    popScope();
}

void TypeChecker::checkInterfaceDecl(const InterfaceDecl& iface) {
    Symbol sym;
    sym.name = iface.name;
    sym.type = TypeInfo::named(iface.name);
    sym.line = iface.line;
    define(iface.name, sym);
}

void TypeChecker::checkEnumDecl(const EnumDecl& e) {
    Symbol sym;
    sym.name = e.name;
    sym.type = TypeInfo::named(e.name);
    sym.isExportable = e.isExportable;
    sym.line = e.line;
    define(e.name, sym);

    for (auto& m : e.members) {
        if (m.value) inferExpr(**m.value);
    }
}

void TypeChecker::checkPureBody(const Block& block) {
    for (auto& stmt : block) {
        if (std::holds_alternative<ExprStmt>(stmt->node)) {
            auto& es = std::get<ExprStmt>(stmt->node);
            if (exprHasSideEffect(*es.expr)) {
                throw TypeError("pure function contains side effects", stmt->line, filename);
            }
        }
    }
}

bool TypeChecker::exprHasSideEffect(const Expr& expr) {
    return std::visit([&](auto& node) -> bool {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, CallExpr>)       return true;
        if constexpr (std::is_same_v<T, MethodCallExpr>) return true;
        if constexpr (std::is_same_v<T, AwaitExpr>)      return true;
        if constexpr (std::is_same_v<T, SpawnExpr>)      return true;
        return false;
    }, expr.node);
}

}
