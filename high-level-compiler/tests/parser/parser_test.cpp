#include <catch2/catch_test_macros.hpp>
#include <string>
#include "parser/parser.hpp"
#include "lexer/tokenizer.hpp"

TEST_CASE("Parse function", "[parser]") {
    using namespace parser;

    std::string text = "fn int main(int arg_1, int arg_2, int arg_3) {\nreturn 0;\n}";
    lexer::Tokenizer tokenizer{text};
    auto res_opt = tokenizer.tokenize();
    REQUIRE(res_opt.has_value());
    REQUIRE(!res_opt->empty());

    Parser p{std::move(*res_opt)}; 
}
