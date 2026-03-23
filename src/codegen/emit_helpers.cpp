#include "codegen.hpp"
#include <sstream>
#include <algorithm>

namespace falc {

Codegen::Codegen(CodegenOptions opts) : opts(opts) {}

void Codegen::emit(const std::string& s) {
    out << s;
}

void Codegen::emitLine(const std::string& s) {
    if (!s.empty()) {
        out << ind() << s;
    }
    out << "\n";
}

void Codegen::emitIndent() {
    out << ind();
}

std::string Codegen::ind() const {
    return std::string(indent * 4, ' ');
}

void Codegen::push() { indent++; }
void Codegen::pop()  { indent--; }

std::string Codegen::resolveName(const std::string& name) const {
    // check shadows in reverse
    for (int i = (int)shadows.size() - 1; i >= 0; i--) {
        if (shadows[i].orig == name && shadows[i].depth == blockDepth) {
            return shadows[i].mangled;
        }
    }
    return name;
}

void Codegen::defineShadow(const std::string& name) {
    std::string mangled = name + "_s" + std::to_string(blockDepth);
    shadows.push_back({blockDepth, name, mangled});
}

void Codegen::popShadowsAtDepth(int depth) {
    shadows.erase(
        std::remove_if(shadows.begin(), shadows.end(),
            [depth](const ShadowFrame& f) { return f.depth == depth; }),
        shadows.end()
    );
}

std::string Codegen::generate(const Program& prog) {
    out.str("");
    out.clear();
    exports.clear();
    rtNeeded.clear();
    anonCount = 0;
    indent = 0;

    // collect exports
    for (auto& stmt : prog.stmts) {
        std::visit([&](auto& node) {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, FunDecl>) {
                if (node.isExportable) exports.push_back(node.name);
            } else if constexpr (std::is_same_v<T, ClassDecl>) {
                if (node.isExportable) exports.push_back(node.name);
            } else if constexpr (std::is_same_v<T, EnumDecl>) {
                if (node.isExportable) exports.push_back(node.name);
            } else if constexpr (std::is_same_v<T, SetStmt>) {
                // exportable set handled inline
            }
        }, stmt->node);
    }

    // emit body first to collect rtNeeded
    std::ostringstream body;
    std::swap(out, body);
    emitProgram(prog);
    std::swap(out, body);

    // now emit header
    emitImports();
    emitExports();

    out << body.str();
    return out.str();
}

void Codegen::emitImports() {
    if (rtNeeded.count("lru_cache")) {
        emitLine("import functools");
    }
    if (rtNeeded.count("asyncio")) {
        emitLine("import asyncio");
    }
    if (rtNeeded.count("abc")) {
        emitLine("from abc import ABC, abstractmethod");
    }
    if (rtNeeded.count("enum")) {
        emitLine("from enum import Enum");
    }
    if (!rtNeeded.empty()) emitLine();
}

void Codegen::emitExports() {
    if (exports.empty()) return;
    emit("__all__ = [");
    for (size_t i = 0; i < exports.size(); i++) {
        emit("\"" + exports[i] + "\"");
        if (i + 1 < exports.size()) emit(", ");
    }
    emit("]\n\n");
}

void Codegen::emitProgram(const Program& prog) {
    for (auto& stmt : prog.stmts) {
        emitStmt(*stmt);
    }
}

void Codegen::collectMutated(const Block& block, std::unordered_set<std::string>& result) {
    for (auto& s : block) {
        std::visit([&](auto& node) {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, AssignStmt>) {
                if (std::holds_alternative<IdentExpr>(node.target->node)) {
                    result.insert(std::get<IdentExpr>(node.target->node).name);
                }
            }
            else if constexpr (std::is_same_v<T, SetStmt>) {
                result.insert(node.name);
            }
        }, s->node);
    }
}

std::unordered_set<std::string> Codegen::findNonlocals(
    const Block& body,
    const std::unordered_set<std::string>& outerDefined
) {
    std::unordered_set<std::string> mutated;
    collectMutated(body, mutated);

    std::unordered_set<std::string> result;
    for (auto& name : mutated) {
        if (outerDefined.count(name)) result.insert(name);
    }
    return result;
}

}
