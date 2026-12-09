#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace parser::ast {

struct Location {
    size_t line;
    size_t col;
};

enum class Op {
    // Binary
    ADD,
    SUB,
    MUL,
    DIV,
    EQUAL,
    NOT_EQUAL,
    // Unary
    NEG,
    NOT,
};

enum class Types {
    UNRESOLVED,
    INT,
    VOID
};

struct Node {
    Location loc;
    explicit Node(Location loc_): loc(loc_) {}
    virtual ~Node() = default;
};
struct Expr : Node {
    explicit Expr(Location loc_): Node(loc_) {}
    Types type = Types::UNRESOLVED;
};
struct Stmt : Node {
    explicit Stmt(Location loc_): Node(loc_) {}
};
struct Decl : Node {
    explicit Decl(Location loc_): Node(loc_) {}
};

// =====================================
// Expr
// =====================================
struct IntLit : Expr {
    IntLit(Location loc_, int64_t val_): Expr(loc_), val(val_)  {}
    int64_t val;
};

struct BoolLit : Expr {
    BoolLit(Location loc_, bool val_): Expr(loc_), val(val_)  {}
    bool val;
};

struct BinExpr : Expr {
    BinExpr(Location loc_): Expr(loc_) {}
    BinExpr(Location loc_, Op op_, Expr* lhs_, Expr* rhs_): Expr(loc_), op(op_), lhs(lhs_), rhs(rhs_)  {}
    Op op; 
    Expr* lhs;
    Expr* rhs;
};

struct UnaryExpr : Expr {
    UnaryExpr(Location loc_, Op op_, Expr* lhs_): Expr(loc_), op(op_), lhs(lhs_)  {}
    Op op; 
    Expr* lhs;
};

struct VarRef : Expr {
    VarRef(Location loc_, std::string name_): Expr(loc_), name(name_)  {}
    std::string name;
};

struct ExprFuncCall : Expr {
    ExprFuncCall(Location loc_, std::string name_, std::vector<Expr*> args_): Expr(loc_), name(name_), args(args_) {}
    std::string name;
    std::vector<Expr*> args;
};

enum class AssignOp {
    ASSIGN,
    ADD_ASSIGN,
    SUB_ASSIGN,
    MUL_ASSIGN,
    DIV_ASSIGN
};

struct AssignExpr: Expr {
    AssignExpr(Location loc_, AssignOp op_, std::string name_, Expr* value_): Expr(loc_), op(op_), name(name_), value(value_) {}
    AssignOp op;
    std::string name;
    Expr* value;
};

// =====================================
// Stmt
// =====================================

struct ReturnStmt : Stmt {
    // no type field, because expression already holds type
    Expr* val; 
};

struct LocalVarDecl: Stmt {
    std::string name;
    Types type;
    Expr* val;
};

struct Block : Stmt {
    std::vector<Node*> content;
};

// =====================================
// Decl
// =====================================
struct FuncArgs {
    Location loc;
    std::string name;
    Types type;
};

struct GlobalVarDecl : Decl {
    GlobalVarDecl(Location loc_): Decl(loc_) {}; 
    GlobalVarDecl(Location loc_, std::string name_, Types type_, Expr* val_): Decl(loc_), name(name_), type(type_), val(val_) {}
    std::string name;
    Types type;
    Expr* val;
};

struct FuncDecl : Decl {
    std::string name;
    bool is_definition;
    std::vector<FuncArgs> args;
    Types return_type;
    Block* content;
};

struct Program {
    std::vector<Decl*> decls;
};

void printProgram(const Program& program, std::ostream& out);

}
