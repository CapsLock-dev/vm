#include <catch2/catch_test_macros.hpp>
#include <string>
#include "parser/parser.hpp"
#include "lexer/tokenizer.hpp"

TEST_CASE("Parse function", "[parser]") {
    using namespace parser;

    std::string text = "fn int main(int arg_1, int arg_2, int arg_3) {\nreturn 0;\n}";
    lexer::Tokenizer tokenizer{};
    auto tokenizer_res = tokenizer.tokenize(text);
    REQUIRE(tokenizer_res.has_value());
    REQUIRE(!tokenizer_res->empty());

    parser::ArenaAllocator arena{1000};
    Parser p{arena}; 
}
