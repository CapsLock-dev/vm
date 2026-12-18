#include "lexer/tokenizer.hpp"
#include "core/sync_logger.hpp"
#include "parser/parser.hpp"
#include "parser/ast.hpp"
#include "sema/semantic.hpp"
#include <fstream>
#include <utility>
#include <print>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::println("Usage {} [file path]", argv[0]);
        return 0;
    }
    std::string contents{};
    {
        std::fstream input(argv[1]);
        std::stringstream contents_stream;
        if (!input.is_open()) {
            LOG_ERROR("Can't open file");
            return 1;
        }
        contents_stream << input.rdbuf();
        contents = contents_stream.str();
        input.close();
    }
    using namespace core::logger;
    std::shared_ptr<ILogger> logger = std::make_shared<LoggerSync>(LogLevel::DEBUG, std::cout);

    auto tokenizer = lexer::Tokenizer(logger);
    auto res = tokenizer.tokenize(std::move(contents));

    if (!res) {
        LOG_ERROR("Lexer failed");
        return 1;
    }

    parser::ArenaAllocator arena{1000};
    auto parser = parser::Parser(arena, logger);
    auto parser_res = parser.parse(std::move(*res));

    if (!parser_res) {
        LOG_ERROR("Parser failed");
        for (auto err : parser_res.error()) {
            LOG_ERROR("Parser error: {}", err.message);
        }
        return 1;
    }

    sema::SemanticAnalyzer analyzer;
    if (auto errors = analyzer.analyze(&*parser_res)) {
        for (const auto& err : *errors) {
            std::println(stderr, "{}:{}:{}: {}", argv[1], err.location.line, err.location.col, err.message);
        }
        return 1;
    }

    parser::ast::printProgram(*parser_res, std::cout);

    return 0;
}
