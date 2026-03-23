#pragma once

#include "ast.hpp"
#include <string>
#include <unordered_map>
#include <vector>
#include <optional>
#include <stdexcept>
#include <functional>

namespace falc {

// err

struct TypeError : std::runtime_error {
    int line;
    std::string file;
    TypeError(const std::string& msg, int line, const std::string& file = "")
        : std::runtime_error(msg), line(line), file(file) {}
};

struct RecurError : std::runtime_error {
    int line;
    RecurError(const std::string& msg, int line)
        : std::runtime_error(msg), line(line) {}
};

struct ExportError : std::runtime_error {
    int line;
    ExportError(const std::string& msg, int line)
        : std::runtime_error(msg), line(line) {}
};

struct ImportError : std::runtime_error {
    int line;
    ImportError(const std::string& msg, int line)
        : std::runtime_error(msg), line(line) {}
};

// type repres

enum class TypeKind {
    Int, Float, Bool, String, Char, Null,
    Array, Map, Fun, Class, Interface, Enum,
    Unknown, // inference pending
    Any,
};

struct TypeInfo {
    TypeKind kind = TypeKind::Unknown;
    std::string name;

    static TypeInfo intT()    { return {TypeKind::Int,    "int"}; }
    static TypeInfo floatT()  { return {TypeKind::Float,  "fl"}; }
    static TypeInfo boolT()   { return {TypeKind::Bool,   "bool"}; }
    static TypeInfo stringT() { return {TypeKind::String, "string"}; }
    static TypeInfo charT()   { return {TypeKind::Char,   "char"}; }
    static TypeInfo nullT()   { return {TypeKind::Null,   "null"}; }
    static TypeInfo unknown() { return {TypeKind::Unknown, "?"}; }
    static TypeInfo named(const std::string& n) { return {TypeKind::Class, n}; }

    bool isUnknown() const { return kind == TypeKind::Unknown; }
    bool compatible(const TypeInfo& other) const {
        if (kind == TypeKind::Unknown || other.kind == TypeKind::Unknown) return true;
        if (kind == TypeKind::Null || other.kind == TypeKind::Null) return true;
        if (kind == TypeKind::Class) return name == other.name;
        return kind == other.kind;
    }

    std::string str() const { return name.empty() ? "?" : name; }
};

// symbols

struct Symbol {
    std::string name;
    TypeInfo type;
    bool isStatic  = false;
    bool isMutable = true;
    bool isExportable = false;
    int line = 0;
};

//scope

class Scope {
public:
    explicit Scope(Scope* parent = nullptr) : parent(parent) {}

    void define(const std::string& name, Symbol sym);
    Symbol* lookup(const std::string& name);
    Symbol* lookupLocal(const std::string& name);
    bool has(const std::string& name) const;

    Scope* parent = nullptr;
    std::unordered_map<std::string, Symbol> symbols;
};

class TypeChecker {
public:
    explicit TypeChecker(const std::string& filename = "");
    void check(const Program& prog);

    // exported symbols for cross module use
    std::unordered_map<std::string, Symbol> exports;

private:
    std::string filename;
    std::vector<Scope*> scopes;

    Scope* currentScope();
    void pushScope();
    void popScope();
    void define(const std::string& name, Symbol sym);
    Symbol* lookup(const std::string& name, int line);

    // context flags
    bool inPureFun = false;
    bool inLoop    = false;
    std::optional<TypeInfo> currentReturnType;

    // recur tracking
    bool funHasRecur = false;

    // collect exportable symbols
    void collectExports(const Program& prog);

    // statement
    void checkStmt(const Stmt& stmt);
    void checkFunDecl(const FunDecl& f);
    void checkClassDecl(const ClassDecl& c);
    void checkInterfaceDecl(const InterfaceDecl& i);
    void checkEnumDecl(const EnumDecl& e);
    void checkBlock(const Block& block);
    void checkRecurIsLast(const Block& block, int funLine);

    // expression type inference
    TypeInfo inferExpr(const Expr& expr);
    TypeInfo inferBinary(const BinaryExpr& b);

    TypeInfo typeFromAnnotation(const std::string& ann, int line);

    // pure function side effect
    void checkPureBody(const Block& block);
    bool exprHasSideEffect(const Expr& expr);
};

}
