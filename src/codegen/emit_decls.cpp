#include "codegen.hpp"

namespace falc {

void Codegen::emitFunDecl(const FunDecl& f, bool isMethod) {
    std::string params;
    if (isMethod) params = "self";
    for (auto& p : f.params) {
        if (!params.empty()) params += ", ";
        if (p.variadic) {
            params += "*" + p.name;
        } else {
            params += p.name;
            if (p.defaultVal) {
                params += "=" + emitExpr(**p.defaultVal);
            }
        }
    }

    if (f.isPure) {
        rtNeeded.insert("lru_cache");
        emitLine("@functools.lru_cache(maxsize=None)");
    }

    std::string prefix = (f.isAsync ? "async " : "") + std::string("def ");
    std::string name   = (f.name == "init" && isMethod) ? "__init__" : f.name;

    emitLine(prefix + name + "(" + params + "):");
    push();
    if (f.body.empty()) {
        emitLine("pass");
    } else {
        emitBlock(f.body);
    }
    pop();
    emitLine();
}

void Codegen::emitClassDecl(const ClassDecl& c) {
    std::string base;
    if (!c.parents.empty()) {
        for (size_t i = 0; i < c.parents.size(); i++) {
            if (i > 0) base += ", ";
            base += c.parents[i];
        }
    }

    emitLine("class " + c.name + (base.empty() ? "" : "(" + base + ")") + ":");
    push();
    if (c.methods.empty()) {
        emitLine("pass");
    } else {
        for (auto& m : c.methods) {
            emitFunDecl(m, true);
        }
    }
    pop();
    emitLine();
}

void Codegen::emitInterfaceDecl(const InterfaceDecl& iface) {
    rtNeeded.insert("abc");
    emitLine("class " + iface.name + "(ABC):");
    push();
    if (iface.methods.empty()) {
        emitLine("pass");
    } else {
        for (auto& m : iface.methods) {
            emitLine("@abstractmethod");
            std::string params = "self";
            for (auto& p : m.params) {
                params += ", " + p.name;
            }
            emitLine("def " + m.name + "(" + params + "): ...");
            emitLine();
        }
    }
    pop();
    emitLine();
}

void Codegen::emitEnumDecl(const EnumDecl& e) {
    rtNeeded.insert("enum");
    emitLine("class " + e.name + "(Enum):");
    push();
    if (e.members.empty()) {
        emitLine("pass");
    } else {
        int autoVal = 0;
        for (auto& m : e.members) {
            if (m.value) {
                emitLine(m.name + " = " + emitExpr(**m.value));
            } else {
                emitLine(m.name + " = " + std::to_string(autoVal));
                autoVal++;
            }
        }
    }
    pop();
    emitLine();
}

void Codegen::emitImportStmt(const ImportStmt& imp) {
    std::string pyPath = imp.path;
    for (char& c : pyPath) {
        if (c == '/') c = '.';
        if (c == ' ') c = '_';
    }

    if (imp.useAll) {
        emitLine("from " + pyPath + " import *");
        return;
    }

    std::string items;
    for (size_t i = 0; i < imp.items.size(); i++) {
        if (i > 0) items += ", ";
        items += imp.items[i].name;
        if (imp.items[i].alias) {
            items += " as " + *imp.items[i].alias;
        }
    }
    emitLine("from " + pyPath + " import " + items);
}

}
