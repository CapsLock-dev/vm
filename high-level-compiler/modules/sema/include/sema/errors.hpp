#pragma once
#include <string>
#include "parser/ast.hpp"

namespace sema {

struct SemaErr {
    std::string message;
    parser::ast::Location location;
};

SemaErr err_duplicate_decl(parser::ast::Location old_loc, parser::ast::Location new_loc, std::string name);
SemaErr err_undefined_func();
SemaErr err_undefined_var();

} // namespace parser
