#include "lexer/tokenizer.hpp"
#include "lexer/tokens.hpp"
#include "core/null_logger.hpp"
#include "core/logger.hpp"
#include <cctype>
#include <unordered_map>
#include <string_view>
#include <utility>
#include <memory>

namespace lexer {

Tokenizer::Tokenizer() 
    : m_logger{std::make_shared<core::logger::NullLogger>()}
{}

Tokenizer::Tokenizer(std::shared_ptr<core::logger::ILogger> logger)
    : m_logger{logger} 
{}

std::expected<std::vector<Token>, TokenizerEC> Tokenizer::tokenize(std::string text) noexcept {
    m_text = std::move(text);
    m_curr=0;
    m_line=1;
    m_col=1;

    std::vector<Token> tokens;
    std::string_view text_view{m_text};
    while (peek().has_value()) {
        while (peek().has_value() && is_space(peek().value())) {
            next();
        }
        if (!peek().has_value()) break;

        char curr = peek().value();
        std::string_view token{};

        if (std::isalpha(curr)) {
            uint64_t start = m_curr;
            while (peek() && valid_id_symbol(*peek())) next();
            token = text_view.substr(start, m_curr-start);
            m_logger->info("[Tokenizer] Parsed token at {}:{} - {}", m_line, m_col, token);
            
            if (m_keywords.contains(token)) {
                tokens.emplace_back(Token{.type=m_keywords.at(token), .value=std::string(token), .source=get_source()});
            } else {
                tokens.emplace_back(Token{.type=TokenType::IDENTIFIER, .value=std::string(token), .source=get_source()});
            }

        } else if (std::isdigit(curr)) {
            uint64_t start = m_curr;
            TokenType type = TokenType::INT_LITERAL;
            while (peek().has_value() && std::isdigit(peek().value())) next();
            if (peek() && *peek() == '.' && peek(1) && std::isdigit(*peek(1))) {
                type = TokenType::FLOAT_LITERAL;
                next();
                while (peek().has_value() && std::isdigit(peek().value())) next();
            }
            token = text_view.substr(start, m_curr-start);
            m_logger->info("[Tokenizer] Parsed token at {}:{} - {}", m_line, m_col, token); 
            tokens.emplace_back(Token{.type = type, .value=std::string(token), .source=get_source()}) ;

        } else if (m_token_chars.contains(text_view.substr(m_curr, 1)) || ((curr == '&' || curr == '|') && peek(1) && *peek(1) == curr)) {
            std::optional<Token> tok = parse_token_char();
            if (!tok.has_value()) {
                m_logger->error("[Tokenizer] Parsing failed at {}:{} - {}", m_line, m_col, curr);
                return std::unexpected(TokenizerEC::INTERNAL_ERROR);
            }
            m_logger->info("[Tokenizer] Parsed token at {}:{} - {}", m_line, m_col, tok->value);
            tokens.push_back(std::move(tok.value()));

        } else {
            m_logger->error("[Tokenizer] Undefined symbol at {}:{} - {}", m_line, m_col, curr);
            return std::unexpected(TokenizerEC::UNDEFINED_TOKEN);
        }
    } 
    tokens.emplace_back(Token{.type=TokenType::EndOfFile, .value="EOF", .source=get_source()});
    
    return tokens;
}

std::optional<char> Tokenizer::peek(unsigned int offset) const noexcept {
    if (m_curr+offset >= m_text.length()) return std::nullopt;
    return m_text[m_curr+offset];
}

void Tokenizer::next(unsigned int shift) noexcept {
    while (shift-- > 0 && m_curr < m_text.size()) {
        const char c = m_text[m_curr++];

        if (c == '\n') {
            ++m_line;
            m_col = 1;
        } else {
            ++m_col;
        }
    }
}

std::optional<Token> Tokenizer::parse_token_char() noexcept {
    std::string_view view{m_text};
    if ((*peek(0) == '!' || *peek(0) == '-') && peek(1) && valid_id_symbol(*peek(1))) {
        TokenType type = *peek(0) == '!' ? TokenType::OPERATOR_NOT : TokenType::OPERATOR_NEG;
        view = view.substr(m_curr, 1);
        next(1);
        return Token{.type=type, .value=std::string(view), .source=get_source()};
    }
    if ((peek(0) && peek(1) && ((*peek(0) == '&' && *peek(1) == '&') || (*peek(0) == '|' && *peek(1) == '|'))) || (peek(1) && *peek(1) == '=')) {
        view = view.substr(m_curr, 2);
        next(2);
    } else {
    view = view.substr(m_curr, 1);
    next(1);
}
    if (!m_token_chars.contains(view)) return std::nullopt;
    return Token{.type = m_token_chars.at(view), .value=std::string(view), .source=get_source()};
}

SourceLocation Tokenizer::get_source() const noexcept {
    return {.offset = m_curr, .line = m_line, .column = m_col};
}

bool Tokenizer::is_space(char c) const noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

bool Tokenizer::valid_id_symbol(char c) const noexcept {
    return std::isdigit(c) || std::isalpha(c) || c == '_';
}

} // namespace lexer
