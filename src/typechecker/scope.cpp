#include "typechecker.hpp"

namespace falc {

void Scope::define(const std::string& name, Symbol sym) {
    symbols[name] = std::move(sym);
}

Symbol* Scope::lookup(const std::string& name) {
    auto it = symbols.find(name);
    if (it != symbols.end()) return &it->second;
    if (parent) return parent->lookup(name);
    return nullptr;
}

Symbol* Scope::lookupLocal(const std::string& name) {
    auto it = symbols.find(name);
    if (it != symbols.end()) return &it->second;
    return nullptr;
}

bool Scope::has(const std::string& name) const {
    return symbols.count(name) > 0;
}

}
