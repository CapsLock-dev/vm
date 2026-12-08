#pragma once
#include "lexer/tokens.hpp"

namespace parser {

struct ParserErr {
    std::string message;
    lexer::SourceLocation location;
    std::string wanted_token;
    std::string got_token;
};

ParserErr err_unexpected_token(const std::string& wanted, lexer::Token got);

} // namespace parser
