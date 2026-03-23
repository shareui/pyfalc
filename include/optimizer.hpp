#pragma once

#include "ast.hpp"
#include <unordered_map>
#include <string>

namespace falc {

struct ConstVal {
    enum class Kind { Int, Float, String, Bool } kind;
    long long   ival = 0;
    double      fval = 0.0;
    std::string sval;
    bool        bval = false;
};

class Optimizer {
public:
    // run all passes over the program in place
    void run(Program& prog);

private:
    std::unordered_map<std::string, ConstVal> statics;

    void inlineStatics(Program& prog);
    void inlineStaticsBlock(Block& block);
    void inlineStaticsExpr(ExprPtr& expr);
    void inlineStaticsStmt(StmtPtr& stmt);

    void foldConstants(Program& prog);
    void foldBlock(Block& block);
    void foldExpr(ExprPtr& expr);
    void foldStmt(StmtPtr& stmt);
    bool tryFoldBinary(const BinaryExpr& b, ConstVal& out);
    bool tryFoldUnary(const UnaryExpr& u, ConstVal& out);
    ExprPtr constValToExpr(const ConstVal& v, int line);
    bool exprToConstVal(const Expr& expr, ConstVal& out);
    void expandRecur(Program& prog);
    void expandRecurFun(FunDecl& f);
    bool blockHasRecur(const Block& block);
};

}
