#include "parser/parser.hpp"
#include "core/logger.hpp"
#include "core/null_logger.hpp"

namespace parser {

// bp - short for binding power
// k - notation for constants
namespace bp { 
    const constexpr int kAssign = 2; // =, +=, -=, /=, *=
    const constexpr int kEquality = 5; // ==, !=
    const constexpr int kAdditive = 10; // +, - (binary)
    const constexpr int kMultiplicative = 20; // *, /
    const constexpr int kPrefix = 30; // -a, !a (unary)
}

using TokenType = lexer::TokenType;
using Token = lexer::Token;

ast::Location to_loc(const lexer::SourceLocation& source) {
    return {
        static_cast<size_t>(source.line),
        static_cast<size_t>(source.column)
    };
}

Parser::Parser(size_t arena_size)
: m_arena{arena_size} 
, m_logger{std::make_shared<core::logger::NullLogger>()}
{}

Parser::Parser(size_t arena_size, std::shared_ptr<core::logger::ILogger> logger)
: m_arena{arena_size} 
, m_logger{logger}
{}

std::expected<ast::Program, std::vector<ParserErr>> Parser::parse(std::vector<lexer::Token>&& tokens) {
    m_curr = 0;
    m_tokens = tokens;
    m_errors.clear();
    
    ast::Program prog = {};

    while(peek(0).type != TokenType::EndOfFile) {
        ast::Decl* decl = parse_decl();
        if (decl == nullptr) {
            synchronize();
        } else {
            prog.decls.push_back(decl);
        }
    }
    if (!m_errors.empty()) {
        return std::unexpected(m_errors);
    }
    return prog;
}

ast::Decl* Parser::parse_decl() {
    Token t = peek();
    while (t.type != TokenType::EndOfFile) {
        switch (t.type) {
            case TokenType::KEYWORD_FN: {
                return parse_func_decl();
            }
            case TokenType::KEYWORD_INT: {
                return parse_global_var_decl();
            }
            default:
                add_error(err_unexpected_token("Func/var declaration", t));
                return nullptr;
        } 
    }
    return nullptr;
}

ast::FuncDecl* Parser::parse_func_decl() {
    return nullptr;
}

ast::GlobalVarDecl* Parser::parse_global_var_decl() { 
    Token t = consume();
    auto* var = m_arena.create<ast::GlobalVarDecl>(to_loc(t.source));
    switch (t.type) {
        case TokenType::KEYWORD_INT:
            var->type = ast::Types::INT;
            break;
        default:
            add_error(err_unexpected_token("Variable type", t));
            return nullptr;
    }
    t = consume();
    if (t.type != TokenType::IDENTIFIER) {
        add_error(err_unexpected_token("Variable name", t));
        return nullptr;
    }
    var->name = t.value;
    t = consume();
    if (t.type == TokenType::SEMICOLON) {
        var->val = nullptr;
    } else if (t.type == TokenType::OPERATOR_ASSIGN) {
        var->val = parse_expression(0);
        if (!var->val) return nullptr;
        if (peek().type != TokenType::SEMICOLON) {
            add_error(err_unexpected_token(";", peek()));
            return nullptr;
        }
        consume();
    } else {
        var = nullptr;
    }
    m_logger->info("Parsed variable {}", var->name);
    return var;
}

// pratt parsing
ast::Expr* Parser::parse_expression(int min_bp) {
    ast::Expr* lhs = parse_prefix(); 
    if (!lhs) {
        return nullptr; 
    }
    while(true) {
        Token curr = peek();
        auto bp = infix_binding_power(curr.type);
        if (!bp || bp->left < min_bp) break;
        consume();
        ast::Expr* rhs = parse_expression(bp->right);
        if (!rhs) return nullptr;
        auto loc = to_loc(curr.source);
        switch (curr.type) {
            case TokenType::OPERATOR_ADD:
                m_logger->info("Parsed addition");
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::ADD, lhs, rhs);
                break;

            case TokenType::OPERATOR_SUB:
                m_logger->info("Parsed substraction");
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::SUB, lhs, rhs);
                break;

            case TokenType::OPERATOR_MUL:
                m_logger->info("Parsed multiplication");
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::MUL, lhs, rhs);
                break;

            case TokenType::OPERATOR_DIV:
                m_logger->info("Parsed division");
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::DIV, lhs, rhs);
                break;

            case TokenType::OPERATOR_EQUAL:
                m_logger->info("Parsed equal");
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::EQUAL, lhs, rhs);
                break;
            case TokenType::OPERATOR_NOT_EQUAL:
                m_logger->info("Parsed not equal");
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::NOT_EQUAL, lhs, rhs);
                break;

            case TokenType::OPERATOR_ASSIGN:
            case TokenType::OPERATOR_ADD_ASSIGN:
            case TokenType::OPERATOR_SUB_ASSIGN:
            case TokenType::OPERATOR_MUL_ASSIGN:
            case TokenType::OPERATOR_DIV_ASSIGN: {
                auto* var = dynamic_cast<ast::VarRef*>(lhs);
                if (!var) {
                    add_error(err_unexpected_token("Variable", peek()));
                    return nullptr;
                }
                ast::AssignOp assign_op;
                switch (curr.type) {
                    case TokenType::OPERATOR_ASSIGN:
                        assign_op = ast::AssignOp::ASSIGN;
                        break;
                    case TokenType::OPERATOR_ADD_ASSIGN:
                        assign_op = ast::AssignOp::ADD_ASSIGN;
                        break;
                    case TokenType::OPERATOR_SUB_ASSIGN:
                        assign_op = ast::AssignOp::SUB_ASSIGN;
                        break;
                    case TokenType::OPERATOR_MUL_ASSIGN:
                        assign_op = ast::AssignOp::MUL_ASSIGN;
                        break;
                    default:
                        assign_op = ast::AssignOp::DIV_ASSIGN;
                        break;
                }
                lhs = m_arena.create<ast::AssignExpr>(loc, assign_op, var->name, rhs);
                m_logger->info("Parsed assign");
                break;
            }
            default:
                return nullptr;
        }
    }
    return lhs;
}

ast::Expr* Parser::parse_prefix() {
    Token t = consume();
    switch (t.type) {
        case TokenType::INT_LITERAL: {
            std::int64_t v = std::stoll(t.value);
            m_logger->info("Parsed int literal {}", t.value);
            return m_arena.create<ast::IntLit>(to_loc(t.source), v);
        }
        case TokenType::IDENTIFIER: {
            auto loc = to_loc(t.source);
            std::string name = t.value;

            // Identifier is function 
            if (peek().type == TokenType::LPAREN) {
                std::vector<ast::Expr*> args;
                consume(); 
                if (peek().type != TokenType::RPAREN) {
                    while (true) {
                        auto* arg = parse_expression(0);
                        if (!arg) return nullptr;
                        args.push_back(arg);
                        if (peek().type != TokenType::COMMA) break;
                        consume();
                    }
                }
                if (peek().type != TokenType::RPAREN) {
                    add_error(err_unexpected_token(")", peek()));
                    return nullptr;
                }
                consume();
                m_logger->info("Parsed function call {}", name);
                return m_arena.create<ast::ExprFuncCall>(loc, name, args);
            }
            // Identifier is variable reference
            m_logger->info("Parsed variable reference {}", name);
            return m_arena.create<ast::VarRef>(loc, name);
        }
        case TokenType::OPERATOR_NOT:
        case TokenType::OPERATOR_SUB: {
            auto loc = to_loc(t.source);
            ast::Op op = t.type == TokenType::OPERATOR_SUB ? ast::Op::NEG : ast::Op::NOT;
            auto* operand = parse_expression(bp::kPrefix);
            if (!operand) return nullptr;
            m_logger->info("parsed prefix operator");
            return m_arena.create<ast::UnaryExpr>(loc, op, operand);
        }
        case TokenType::LPAREN: {
            auto* e = parse_expression(0);
            if (!e) return nullptr;
            if (peek().type != TokenType::RPAREN) {
                add_error(err_unexpected_token(")", t));
                return nullptr;
            }
            m_logger->info("parsed ()");
            consume();
            return e;
        }
        case TokenType::KEYWORD_TRUE:
            m_logger->info("parsed keyword treu");
            return m_arena.create<ast::BoolLit>(to_loc(t.source), true);
        case TokenType::KEYWORD_FALSE:
            m_logger->info("parsed keyword false");
            return m_arena.create<ast::BoolLit>(to_loc(t.source), false);
        default:
            add_error(err_unexpected_token("Expression", t));
            return nullptr;
    }
}

lexer::Token Parser::consume() noexcept {
    if (m_curr >= m_tokens.size()) return m_tokens.back();
    return m_tokens[m_curr++];
}

lexer::Token Parser::peek(unsigned int offset) const noexcept {
    if (m_curr+offset >= m_tokens.size()) return m_tokens.back();
    return m_tokens[m_curr+offset];
}

void Parser::add_error(ParserErr err) {
    m_logger->error("[Parser] {}", err.message);
    m_errors.push_back(err);
}

std::optional<BindingPower> Parser::infix_binding_power(TokenType type) {
    switch (type) {
        // Right-associative assignment
        case TokenType::OPERATOR_ASSIGN:
        case TokenType::OPERATOR_ADD_ASSIGN:
        case TokenType::OPERATOR_SUB_ASSIGN:
        case TokenType::OPERATOR_MUL_ASSIGN:
        case TokenType::OPERATOR_DIV_ASSIGN:
            return BindingPower{bp::kAssign, bp::kAssign};
        // Left-associative equality
        case TokenType::OPERATOR_EQUAL:
        case TokenType::OPERATOR_NOT_EQUAL:
            return BindingPower{bp::kEquality, bp::kEquality+1};
        // Left-associative addition/subtraction
        case TokenType::OPERATOR_ADD:
        case TokenType::OPERATOR_SUB:
            return BindingPower{bp::kAdditive, bp::kAdditive+1};
        // Left-associative multiplication/division
        case TokenType::OPERATOR_MUL:
        case TokenType::OPERATOR_DIV:
            return BindingPower{bp::kMultiplicative, bp::kMultiplicative+1};
        default:
            return std::nullopt;
    }
}

void Parser::synchronize() {
    auto is_sync_token = [](TokenType type) -> bool {
        switch (type) {
            case TokenType::EndOfFile:
            case TokenType::RPAREN:
            case TokenType::RBRACE:
            case TokenType::SEMICOLON:
                return true;
            default:
                break;
        }
        return false; 
    };
    while(!is_sync_token(peek().type)) {
        consume(); 
    }
    if (peek().type != TokenType::EndOfFile) {
        consume(); 
    }
}

} //namespace parser
