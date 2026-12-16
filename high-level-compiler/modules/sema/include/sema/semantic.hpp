#pragma once
#include "sema/errors.hpp"
#include "sema/symbol_table.hpp"
#include "parser/ast.hpp"
#include <optional>

namespace sema {

class SemanticAnalyzer {
public:
    SemanticAnalyzer() = default;
    std::optional<std::vector<SemaErr>> analyze(parser::ast::Program* prog);
private:
    void analyze_global_scope(parser::ast::Program* prog);
    void analyze_block_scope(parser::ast::Block* block);
    std::vector<SemaErr> m_errors;
    SymbolTable m_table;
};

} // namespace sema
