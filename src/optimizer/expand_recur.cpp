#include "optimizer.hpp"
#include "parser_helpers.hpp"

namespace falc {

void Optimizer::expandRecur(Program& prog) {
    for (auto& stmt : prog.stmts) {
        if (std::holds_alternative<FunDecl>(stmt->node)) {
            expandRecurFun(std::get<FunDecl>(stmt->node));
        }
        if (std::holds_alternative<ClassDecl>(stmt->node)) {
            for (auto& m : std::get<ClassDecl>(stmt->node).methods) {
                expandRecurFun(m);
            }
        }
    }
}

bool Optimizer::blockHasRecur(const Block& block) {
    for (auto& s : block) {
        if (std::holds_alternative<RecurStmt>(s->node)) return true;
        if (std::holds_alternative<IfStmt>(s->node)) {
            auto& ifS = std::get<IfStmt>(s->node);
            if (blockHasRecur(ifS.then)) return true;
            for (auto& elif : ifS.elifs) if (blockHasRecur(elif.body)) return true;
            if (ifS.else_ && blockHasRecur(*ifS.else_)) return true;
        }
    }
    return false;
}

// rewrite recur(args...) at end of block into param reassignment + continue
// called recursively on if branches inside the while body
static void rewriteRecurInBlock(Block& block, const std::vector<std::string>& paramNames) {
    for (size_t i = 0; i < block.size(); i++) {
        if (std::holds_alternative<RecurStmt>(block[i]->node)) {
            auto& recur = std::get<RecurStmt>(block[i]->node);
            int line = block[i]->line;

            // generate tuple unpack: param0, param1, ... = arg0, arg1, ...
            // this avoids readafterwrite when params appear in each others args

            // use temps _rt0, _rt1 to break the dependency chain
            Block newStmts;

            // first assign all args to temps
            for (size_t j = 0; j < paramNames.size() && j < recur.args.size(); j++) {
                AssignStmt a;
                a.line = line;
                std::string tmp = "_rt" + std::to_string(j);
                a.target = makeExpr(IdentExpr{tmp, line}, line);
                a.op = "=";
                a.value = std::move(recur.args[j]);
                newStmts.push_back(makeStmt(std::move(a), line));
            }
            // then assign temps to params
            for (size_t j = 0; j < paramNames.size() && j < recur.args.size(); j++) {
                AssignStmt a;
                a.line = line;
                a.target = makeExpr(IdentExpr{paramNames[j], line}, line);
                a.op = "=";
                std::string tmp = "_rt" + std::to_string(j);
                a.value = makeExpr(IdentExpr{tmp, line}, line);
                newStmts.push_back(makeStmt(std::move(a), line));
            }

            block.erase(block.begin() + i);
            for (size_t j = 0; j < newStmts.size(); j++) {
                block.insert(block.begin() + i + j, std::move(newStmts[j]));
            }
            return;
        }

        if (std::holds_alternative<IfStmt>(block[i]->node)) {
            auto& ifS = std::get<IfStmt>(block[i]->node);
            rewriteRecurInBlock(ifS.then, paramNames);
            for (auto& elif : ifS.elifs) rewriteRecurInBlock(elif.body, paramNames);
            if (ifS.else_) rewriteRecurInBlock(*ifS.else_, paramNames);
        }
    }
}

void Optimizer::expandRecurFun(FunDecl& f) {
    if (!blockHasRecur(f.body)) return;

    // collect param names
    std::vector<std::string> paramNames;
    for (auto& p : f.params) {
        if (!p.variadic) paramNames.push_back(p.name);
    }

    // rewrite all recur calls in the body into param assignments
    rewriteRecurInBlock(f.body, paramNames);

    // wrap original body in while True { ... }
    LoopStmt loop;
    loop.line = f.body.empty() ? 0 : f.body[0]->line;
    loop.body = std::move(f.body);

    f.body.clear();
    f.body.push_back(makeStmt(std::move(loop), loop.line));
}

}
