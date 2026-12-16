#pragma once
#include "parser/ast.hpp"
#include <vector>
#include <unordered_map>
#include <optional>

namespace sema {

struct Variable {
    std::string name;
    parser::ast::Types type;
    parser::ast::Location decl_loc;
};

struct Function {
    std::string name;
    parser::ast::Types ret_type;
    std::vector<parser::ast::FuncArgs> args;
    parser::ast::Location decl_loc;
    parser::ast::Location def_loc;
    bool is_definition=false;
};

enum class SymbolTableEC {
    AlreadyDefined,
    ArgumentsMissmatch,
    ReturnTypeMissmatch,
    Ok,
};

class SymbolTable {
public:
    SymbolTable();
    void clear();
    bool ascend_level();
    void descend_level();
    std::optional<Variable> get_variable(std::string name);
    std::optional<Function> get_function(std::string name);
    std::unordered_map<std::string, Function> get_functions();
    SymbolTableEC add_function(Function func);
    SymbolTableEC add_variable(Variable var);
private:
    std::vector<std::unordered_map<std::string, Variable>> m_scope_layers; 
    std::unordered_map<std::string, Function> m_functions;
};

} // namespace sema
