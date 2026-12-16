#include "sema/semantic.hpp"
#include <stdexcept>
#include <format>

namespace sema {

namespace ast = parser::ast;

std::optional<std::vector<SemaErr>> SemanticAnalyzer::analyze(ast::Program* prog) {
    m_errors.clear();
    m_table.clear();
    analyze_global_scope(prog);

    if (!m_errors.empty()) return m_errors;
    return std::nullopt;
}

void SemanticAnalyzer::analyze_global_scope(ast::Program* prog) {
    SymbolTable table{};
    for (auto decl : prog->decls) {
        if (auto global_var = dynamic_cast<ast::GlobalVarDecl*>(decl)) {
            table.add_variable(Variable{.name=global_var->name,.type=global_var->type, .decl_loc=global_var->loc});
        } else if (auto func = dynamic_cast<ast::FuncDecl*>(decl)) {  
            table.add_function(Function{.name=func->name, .ret_type=func->return_type, .args=func->args, .decl_loc=func->loc, .is_definition=(func->content != nullptr)});
        } else {
            throw std::logic_error(std::format("Unexpected declaration in global scope at {}:{}", decl->loc.line, decl->loc.col));
        }
    }
    for (auto [name, func] : table.get_functions()) {
    }
    return;
}

void SemanticAnalyzer::analyze_block_scope(parser::ast::Block* block) {

}

} // namespace sema
