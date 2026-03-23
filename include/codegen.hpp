#pragma once

#include "ast.hpp"
#include <string>
#include <sstream>
#include <unordered_set>
#include <vector>

namespace falc {

struct CodegenOptions {
    bool debug   = false;  // emit source line comments
    bool runtime = true;   // emit _rt imports (inline mode)
};

class Codegen {
public:
    explicit Codegen(CodegenOptions opts = {});

    // generate Python source from an optimized AST
    std::string generate(const Program& prog);

private:
    CodegenOptions opts;
    std::ostringstream out;
    int indent = 0;
    int anonCount = 0;

    // symbols that are mutated in closures
    std::vector<std::unordered_set<std::string>> scopeStack;
    // shadowing: depth -> original name -> shadowed name
    struct ShadowFrame { int depth; std::string orig; std::string mangled; };
    std::vector<ShadowFrame> shadows;
    int blockDepth = 0;

    // runtime helpers needed
    std::unordered_set<std::string> rtNeeded;

    // collected __all__ exports
    std::vector<std::string> exports;

    void emit(const std::string& s);
    void emitLine(const std::string& s = "");
    void emitIndent();
    std::string ind() const;         // current indent string
    void push();
    void pop();

    // name resolution 
    std::string resolveName(const std::string& name) const;
    void defineShadow(const std::string& name);
    void popShadowsAtDepth(int depth);

    // top level 
    void emitProgram(const Program& prog);
    void emitImports();
    void emitExports();

    // statements 
    void emitStmt(const Stmt& stmt);
    void emitBlock(const Block& block);
    void emitFunDecl(const FunDecl& f, bool isMethod = false);
    void emitClassDecl(const ClassDecl& c);
    void emitInterfaceDecl(const InterfaceDecl& i);
    void emitEnumDecl(const EnumDecl& e);
    void emitImportStmt(const ImportStmt& imp);

    // expressions 
    std::string emitExpr(const Expr& expr);
    std::string emitBinary(const BinaryExpr& b);
    std::string emitUnary(const UnaryExpr& u);
    std::string emitCall(const CallExpr& c);
    std::string emitMethodCall(const MethodCallExpr& m);
    std::string emitAnonFun(const AnonFunExpr& a);
    std::string emitString(const std::string& raw); // handle ${...} interpolation
    std::string emitPyAccess(const PyAccessExpr& p);

    // closure analysis 
    // collect names mutated inside anon fun / nested fun
    void collectMutated(const Block& block, std::unordered_set<std::string>& result);
    std::unordered_set<std::string> findNonlocals(
        const Block& body,
        const std::unordered_set<std::string>& outerDefined
    );
};

}
