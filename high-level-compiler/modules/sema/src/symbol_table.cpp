#include "sema/symbol_table.hpp"

namespace sema {

SymbolTable::SymbolTable()
    : m_scope_layers(1)
{}

void SymbolTable::clear() {
    m_scope_layers.clear();
    m_functions.clear();
    m_scope_layers.push_back({});
}

bool SymbolTable::ascend_level() {
    if (m_scope_layers.size() <= 1) return false;
    m_scope_layers.pop_back();
    return true;
}

void SymbolTable::descend_level() {
    m_scope_layers.push_back({});
}

std::optional<Variable> SymbolTable::get_variable(std::string name) {
    for (auto it=m_scope_layers.rbegin(); it!=m_scope_layers.rend(); it++) {
        auto var = it->find(name);
        if (var != it->end()) {
            return var->second;
        }
    }
    return std::nullopt;
}

std::optional<Function> SymbolTable::get_function(std::string name) {
    auto func = m_functions.find(name);
    if (func != m_functions.end()) {
        return func->second;
    }
    return std::nullopt;
}

SymbolTableEC SymbolTable::add_function(Function func) {
    auto found = m_functions.find(func.name);
    if (found != m_functions.end()) {
        m_functions.insert({func.name, func});
        return SymbolTableEC::Ok;
    }
    if (func.is_definition && !found->second.is_definition) {
        if (func.args.size() != found->second.args.size()) return SymbolTableEC::ArgumentsMissmatch;
        if (func.ret_type != found->second.ret_type) return SymbolTableEC::ReturnTypeMissmatch;
        for (size_t i=0; i<func.args.size(); ++i) {
            if (func.args[i].type != found->second.args[i].type) return SymbolTableEC::ReturnTypeMissmatch;
        }
        found->second.def_loc = func.def_loc;
    } 
    return SymbolTableEC::AlreadyDefined;
}

SymbolTableEC SymbolTable::add_variable(Variable var) {
    auto& top = m_scope_layers.back();
    if (top.contains(var.name)) return SymbolTableEC::AlreadyDefined;
    top.insert({var.name, var});
    return SymbolTableEC::Ok;

}

std::unordered_map<std::string, Function> SymbolTable::get_functions() {
    return m_functions;
}

} //namespace sema

