#include "parser/errors.hpp"
#include <format>

namespace parser {

ParserErr err_unexpected_token(const std::string& wanted, lexer::Token got) {
    auto message = std::format("Unexpected token at {}:{}. Wanted {}, got {}", got.source.line, got.source.line, wanted, got.value);
    return ParserErr{.message=message,.location=got.source,.wanted_token=wanted,.got_token=got.value};
}

}
