#pragma once
#include <vector>
#include <expected>
#include <memory>
#include "core/logger.hpp"
#include "lexer/tokens.hpp"
#include "parser/ast.hpp"
#include "parser/errors.hpp"
#include "parser/arena_allocator.hpp"

namespace parser {

struct BindingPower {
    int left;
    int right;
};

class Parser {
public:
    Parser(size_t arena_size);
    Parser(size_t arena_size, std::shared_ptr<core::logger::ILogger> logger);
    std::expected<ast::Program, std::vector<ParserErr>> parse(std::vector<lexer::Token>&& tokens);
private:
    ast::Decl* parse_decl();
    ast::FuncDecl* parse_func_decl();
    ast::GlobalVarDecl* parse_global_var_decl();
    ast::Expr* parse_expression(int min_bp);
    ast::Expr* parse_prefix();
    void synchronize() {};

    lexer::Token peek(unsigned int offset=0) const noexcept;
    lexer::Token consume() noexcept;
    void add_error(ParserErr err);
    std::optional<BindingPower> infix_binding_power(lexer::TokenType type);
    std::vector<lexer::Token> m_tokens;
    uint64_t m_curr=0;

    ArenaAllocator m_arena;
    std::vector<ParserErr> m_errors;
    std::shared_ptr<core::logger::ILogger> m_logger;
};

} //namespace parser
