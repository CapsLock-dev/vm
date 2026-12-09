#include <catch2/catch_test_macros.hpp>
#include "lexer/tokenizer.hpp"
#include <string>

TEST_CASE("Tokenizer basic example", "[lexer]") {
    using namespace lexer;
    std::expected<std::vector<Token>, TokenizerEC> res;
    {
        std::string text = "fn int main(   int arg_1    ,   int     arg_2    ,  int   arg_3   ) {\n   return 0   ;\n}";
        Tokenizer tokenizer{};
        res = tokenizer.tokenize(text);
        REQUIRE(res.has_value());
        REQUIRE(!res->empty());
    }
    std::vector<Token> want = {
        {.type=TokenType::KEYWORD_FN, .value="fn", .source={}},
        {.type=TokenType::KEYWORD_INT, .value="int", .source={}},
        {.type=TokenType::IDENTIFIER, .value="main", .source={}},
        {.type=TokenType::LPAREN, .value="(", .source={}},
        {.type=TokenType::KEYWORD_INT, .value="int", .source={}},
        {.type=TokenType::IDENTIFIER, .value="arg_1", .source={}},
        {.type=TokenType::COMMA, .value=",", .source={}},
        {.type=TokenType::KEYWORD_INT, .value="int", .source={}},
        {.type=TokenType::IDENTIFIER, .value="arg_2", .source={}},
        {.type=TokenType::COMMA, .value=",", .source={}},
        {.type=TokenType::KEYWORD_INT, .value="int", .source={}},
        {.type=TokenType::IDENTIFIER, .value="arg_3", .source={}},
        {.type=TokenType::RPAREN, .value=")", .source={}},
        {.type=TokenType::LBRACE, .value="{", .source={}},
        {.type=TokenType::KEYWORD_RETURN, .value="return", .source={}},
        {.type=TokenType::INT_LITERAL, .value="0", .source={}},
        {.type=TokenType::SEMICOLON, .value=";", .source={}},
        {.type=TokenType::RBRACE, .value="}", .source={}},
        {.type=TokenType::EndOfFile, .value="EOF", .source={}},
    };
    REQUIRE(res->size() == want.size());
    for (size_t i=0; i<res->size(); ++i) {
        REQUIRE((*res)[i].type == want[i].type);
        REQUIRE((*res)[i].value == want[i].value);
    }
}

TEST_CASE("Tokenizer valid identifier", "[lexer]") {
    using namespace lexer;
    std::expected<std::vector<Token>, TokenizerEC> res;
    {
        std::string text = "int abc_13;";
        Tokenizer tokenizer{};
        res = tokenizer.tokenize(text);
        REQUIRE(res.has_value());
        REQUIRE(!res->empty());
    }
    std::vector<Token> want = {
        {.type=TokenType::KEYWORD_INT, .value="int", .source={}},
        {.type=TokenType::IDENTIFIER, .value="abc_13", .source={}},
        {.type=TokenType::SEMICOLON, .value=";", .source={}},
        {.type=TokenType::EndOfFile, .value="EOF", .source={}},
    };
    REQUIRE(res->size() == want.size());
    for (size_t i=0; i<res->size(); ++i) {
        REQUIRE((*res)[i].type == want[i].type);
        REQUIRE((*res)[i].value == want[i].value);
    }
}

TEST_CASE("Tokenizer all operators", "[lexer]") {
    using namespace lexer;
    std::string text = "+= -= /= *= - = * + != == !a !1 -a -1 < > <= >= && ||";
    Tokenizer tokenizer{};
    auto res = tokenizer.tokenize(std::move(text));
    REQUIRE(res.has_value());
    REQUIRE(!res->empty());
    std::vector<Token> want = {
        {.type=TokenType::OPERATOR_ADD_ASSIGN, .value="+=", .source={}},
        {.type=TokenType::OPERATOR_SUB_ASSIGN, .value="-=", .source={}},
        {.type=TokenType::OPERATOR_DIV_ASSIGN, .value="/=", .source={}},
        {.type=TokenType::OPERATOR_MUL_ASSIGN, .value="*=", .source={}},
        {.type=TokenType::OPERATOR_SUB, .value="-", .source={}},
        {.type=TokenType::OPERATOR_ASSIGN, .value="=", .source={}},
        {.type=TokenType::OPERATOR_MUL, .value="*", .source={}},
        {.type=TokenType::OPERATOR_ADD, .value="+", .source={}},
        {.type=TokenType::OPERATOR_NOT_EQUAL, .value="!=", .source={}},
        {.type=TokenType::OPERATOR_EQUAL, .value="==", .source={}},

        {.type=TokenType::OPERATOR_NOT, .value="!", .source={}},
        {.type=TokenType::IDENTIFIER, .value="a", .source={}},

        {.type=TokenType::OPERATOR_NOT, .value="!", .source={}},
        {.type=TokenType::INT_LITERAL, .value="1", .source={}},

        {.type=TokenType::OPERATOR_NEG, .value="-", .source={}},
        {.type=TokenType::IDENTIFIER, .value="a", .source={}},

        {.type=TokenType::OPERATOR_NEG, .value="-", .source={}},
        {.type=TokenType::INT_LITERAL, .value="1", .source={}},

        {.type=TokenType::OPERATOR_MORE, .value="<", .source={}},
        {.type=TokenType::OPERATOR_LESS, .value=">", .source={}},
        {.type=TokenType::OPERATOR_MORE_OR_EQUAL, .value="<=", .source={}},
        {.type=TokenType::OPERATOR_LESS_OR_EQUAL, .value=">=", .source={}},

        {.type=TokenType::OPERATOR_AND, .value="&&", .source={}},
        {.type=TokenType::OPERATOR_OR, .value="||", .source={}},

        {.type=TokenType::EndOfFile, .value="EOF", .source={}},
    };
    REQUIRE(res->size() == want.size());
    for (size_t i=0; i<res->size(); ++i) {
        INFO((*res)[i].value);
        REQUIRE((*res)[i].type == want[i].type);
        REQUIRE((*res)[i].value == want[i].value);
    }
}
