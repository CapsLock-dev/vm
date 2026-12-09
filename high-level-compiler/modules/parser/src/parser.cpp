#include "parser/parser.hpp"
#include "core/logger.hpp"
#include "core/null_logger.hpp"
#include <string>

namespace parser {

// bp - short for binding power
// k - notation for constants
namespace bp { 
    const constexpr int kAssign = 2; // =, +=, -=, /=, *=
    const constexpr int kLogicalOR = 3; // ||
    const constexpr int kLogicalAND = 4; // &&
    const constexpr int kEquality = 5; // ==, !=
    const constexpr int kComparisons = 7; // <, >, <=, >=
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

Parser::Parser(ArenaAllocator& arena)
: m_arena{arena} 
, m_logger{std::make_shared<core::logger::NullLogger>()}
{}

Parser::Parser(ArenaAllocator& arena, std::shared_ptr<core::logger::ILogger> logger)
: m_arena{arena} 
, m_logger{logger}
{}

std::expected<ast::Program, std::vector<ParserErr>> Parser::parse(std::vector<lexer::Token>&& tokens) {
    m_curr = 0;
    m_tokens = std::move(tokens);
    m_errors.clear();
    
    ast::Program prog = {};

    while(peek(0).type != TokenType::EndOfFile) {
        ast::Decl* decl = parse_decl();
        if (!decl) {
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
    if (t.type != TokenType::EndOfFile) {
        switch (t.type) {
            case TokenType::KEYWORD_FN: {
                return parse_func_decl();
            }
            case TokenType::KEYWORD_BOOL: 
            case TokenType::KEYWORD_FLOAT: 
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
    Token t = consume(); // fn
    auto* f = m_arena.create<ast::FuncDecl>(to_loc(t.source));

    switch (peek(0).type) {
        case TokenType::KEYWORD_INT:
            f->return_type = ast::Types::INT;
            break;
        case TokenType::KEYWORD_BOOL:
            f->return_type= ast::Types::BOOL;
            break;
        case TokenType::KEYWORD_FLOAT:
            f->return_type = ast::Types::FLOAT;
            break;
        case TokenType::KEYWORD_VOID:
            f->return_type = ast::Types::VOID;
            break;
        default:
            add_error(err_unexpected_token("Function return type", peek(0)));
            return nullptr;
    }
    consume();

    if (peek(0).type != TokenType::IDENTIFIER) {  
        add_error(err_unexpected_token("Function identifier", peek(0)));
        return nullptr;
    }
    t = consume();
    f->name = t.value;
    
    if (peek(0).type != TokenType::LPAREN) {
        add_error(err_unexpected_token("(", peek(0)));
        return nullptr;
    }
    t = consume();
    if (peek(0).type != TokenType::RPAREN) {
        std::string name;
        ast::Types type;
        while (true) {
            switch (peek(0).type) {
                case TokenType::KEYWORD_INT:
                    type = ast::Types::INT;
                    break;
                case TokenType::KEYWORD_BOOL:
                    type = ast::Types::BOOL;
                    break;
                case TokenType::KEYWORD_FLOAT:
                    type = ast::Types::FLOAT;
                    break;
                default:
                    add_error(err_unexpected_token("Argument type", peek(0)));
                    return nullptr;
            }
            t = consume();
            if (peek(0).type != TokenType::IDENTIFIER) {
                add_error(err_unexpected_token("Argument identifier", peek(0)));
                return nullptr;
            }
            t = consume();
            name = t.value;
            f->args.emplace_back(ast::FuncArgs{.loc = to_loc(t.source), .name=name, .type=type});
            if (peek(0).type != TokenType::COMMA) break;
            consume();
        }
    }
    if (peek(0).type != TokenType::RPAREN) {
        add_error(err_unexpected_token(")", peek(0)));
        return nullptr;
    }
    consume();

    // function is declaration
    if (peek(0).type == TokenType::SEMICOLON) {
        f->content = nullptr;
        consume();
        return f;
    } 

    f->content = parse_block();
    if (!f->content) {
        return nullptr;
    }

    return f;
}

ast::Block* Parser::parse_block() {
    if (peek(0).type != TokenType::LBRACE) {
        add_error(err_unexpected_token("{", peek(0)));
        return nullptr;
    }
    auto block = m_arena.create<ast::Block>(to_loc(peek(0).source));
    consume();

    while (peek(0).type != TokenType::RBRACE && peek(0).type != TokenType::EndOfFile) {
        ast::Stmt* stmt = parse_statement();
        if (!stmt) {
            synchronize_statement();
            continue;
        }
        block->content.push_back(stmt);
    }

    if (peek(0).type != TokenType::RBRACE) {
        add_error(err_unexpected_token("}", peek(0)));
        return nullptr;
    } 
    consume();

    return block;
}

ast::Stmt* Parser::parse_statement() {
    switch (peek().type) {
        case TokenType::KEYWORD_INT:
        case TokenType::KEYWORD_FLOAT:
        case TokenType::KEYWORD_BOOL:
            return parse_local_var_decl();
        case TokenType::KEYWORD_IF:
            return parse_if_statement();
        case TokenType::KEYWORD_WHILE:
            return parse_while_statement();
        case TokenType::KEYWORD_RETURN:
            return parse_return_statement();
        case TokenType::LBRACE:
            return parse_block();
        default:
            return parse_expression_statement();
    }
}

ast::LocalVarDecl* Parser::parse_local_var_decl() {
    Token t = consume();
    auto var = m_arena.create<ast::LocalVarDecl>(to_loc(t.source));

    switch (t.type) {
        case TokenType::KEYWORD_INT:
            var->type = ast::Types::INT;
            break;
        case TokenType::KEYWORD_FLOAT:
            var->type = ast::Types::FLOAT;
            break;
        case TokenType::KEYWORD_BOOL:
            var->type = ast::Types::BOOL;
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

    if (peek(0).type == TokenType::OPERATOR_ASSIGN) {
        consume();
        var->val = parse_expression(0);
        if (!var->val) {
            return nullptr;
        }
    }
    if (peek(0).type != TokenType::SEMICOLON) {
        add_error(err_unexpected_token(";", peek()));
        return nullptr;
    }
    consume();
    return var;
}

ast::Stmt* Parser::parse_if_statement() {
    Token t = consume(); // if
    ast::IfStmt* stmt = m_arena.create<ast::IfStmt>(to_loc(t.source));
    if (peek(0).type != TokenType::LPAREN) {
        add_error(err_unexpected_token("(", peek()));
        return nullptr;
    }
    consume();
    stmt->condition = parse_expression(0);
    if (!stmt->condition) return nullptr;
    if (peek(0).type != TokenType::RPAREN) {
        add_error(err_unexpected_token(")", peek()));
        return nullptr;
    }
    consume();
    stmt->then_branch = parse_statement();
    if (!stmt->then_branch) return nullptr;
    if (peek(0).type == TokenType::KEYWORD_ELSE) {
        consume();
        stmt->else_branch = parse_statement();
        if (!stmt->else_branch) return nullptr;
    } else if (peek(0).type == TokenType::KEYWORD_ELIF) {
        stmt->else_branch = parse_if_statement();
        if (!stmt->else_branch) return nullptr;
    }
    return stmt; 
}

ast::Stmt* Parser::parse_while_statement() {
    Token t = consume(); // while
    if (peek(0).type != TokenType::LPAREN) {
        add_error(err_unexpected_token("(", peek()));
        return nullptr;
    }
    consume();
    auto while_stmt = m_arena.create<ast::WhileStmt>(to_loc(t.source));

    while_stmt->condition = parse_expression(0);
    if (!while_stmt->condition) return nullptr;

    if (peek(0).type != TokenType::RPAREN) {
        add_error(err_unexpected_token(")", peek()));
        return nullptr;
    }
    consume();
    
    while_stmt->content = parse_statement();
    if (!while_stmt->content) return nullptr;

    return while_stmt;
}

ast::Stmt* Parser::parse_return_statement() {
    Token t = consume(); // return
    auto ret_stmt = m_arena.create<ast::ReturnStmt>(to_loc(t.source));

    if (peek(0).type == TokenType::SEMICOLON) {
        ret_stmt->val = nullptr; 
    } else {
        ret_stmt->val = parse_expression(0);
        if (!ret_stmt->val) return nullptr;

        if (peek(0).type != TokenType::SEMICOLON) {
            add_error(err_unexpected_token(";", peek()));
            return nullptr;
        }
    }

    consume();    

    return ret_stmt;
}

ast::Stmt* Parser::parse_expression_statement() {
    auto expr_stmt = m_arena.create<ast::ExprStmt>(to_loc(peek(0).source));

    expr_stmt->expr = parse_expression(0);
    if (!expr_stmt->expr) return nullptr;

    if (peek(0).type != TokenType::SEMICOLON) {
        add_error(err_unexpected_token(";", peek()));
        return nullptr;
    }
    consume();

    return expr_stmt;
}

ast::GlobalVarDecl* Parser::parse_global_var_decl() { 
    Token t = consume();
    auto* var = m_arena.create<ast::GlobalVarDecl>(to_loc(t.source));
    switch (t.type) {
        case TokenType::KEYWORD_INT:
            var->type = ast::Types::INT;
            break;
        case TokenType::KEYWORD_FLOAT:
            var->type = ast::Types::FLOAT;
            break;
        case TokenType::KEYWORD_BOOL:
            var->type = ast::Types::BOOL;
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
    if (peek(0).type == TokenType::SEMICOLON) {
        consume();
        var->val = nullptr;
    } else if (t.type == TokenType::OPERATOR_ASSIGN) {
        consume();
        var->val = parse_expression(0);
        if (!var->val) return nullptr;
        if (peek().type != TokenType::SEMICOLON) {
            add_error(err_unexpected_token(";", peek()));
            return nullptr;
        }
        consume();
    } else {
        add_error(err_unexpected_token("; or assignment", peek()));
        return nullptr;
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
            case TokenType::OPERATOR_MORE:
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::MORE, lhs, rhs);
                break;
            case TokenType::OPERATOR_LESS:
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::LESS, lhs, rhs);
                break;
            case TokenType::OPERATOR_MORE_OR_EQUAL:
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::MORE_OR_EQUAL, lhs, rhs);
                break;
            case TokenType::OPERATOR_LESS_OR_EQUAL:
                lhs = m_arena.create<ast::BinExpr>(loc, ast::Op::LESS_OR_EQUAL, lhs, rhs);
                break;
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
            try {
                int64_t v = std::stoll(t.value);
                m_logger->info("Parsed int literal {}", t.value);
                return m_arena.create<ast::IntLit>(to_loc(t.source), v);
            } catch (const std::exception& e) {
                add_error(err_invalid_int(t));
                return nullptr;
            }
        }
        case TokenType::FLOAT_LITERAL: {
            try {
                double v = std::stod(t.value);
                m_logger->info("Parsed float literal {}", t.value);
                return m_arena.create<ast::FloatLit>(to_loc(t.source), v);
            } catch (const std::exception& e) {
                add_error(err_invalid_float(t));
                return nullptr;
            }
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
                add_error(err_unexpected_token(")", peek()));
                return nullptr;
            }
            m_logger->info("parsed ()");
            consume();
            return e;
        }
        case TokenType::KEYWORD_TRUE:
            m_logger->info("parsed keyword true");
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
        case TokenType::OPERATOR_MORE:
        case TokenType::OPERATOR_LESS:
        case TokenType::OPERATOR_MORE_OR_EQUAL:
        case TokenType::OPERATOR_LESS_OR_EQUAL:
            return BindingPower{bp::kComparisons, bp::kComparisons+1};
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

void Parser::synchronize_statement() {
    auto is_sync_token = [](TokenType type) -> bool {
        switch (type) {
            case TokenType::EndOfFile:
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
    if (peek().type == TokenType::SEMICOLON) {
        consume();
    }
}

} //namespace parser
