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
    // Comparison
    MORE,
    LESS,
    MORE_OR_EQUAL,
    LESS_OR_EQUAL
};

enum class Types {
    UNRESOLVED,
    INT,
    FLOAT,
    BOOL,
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

struct FloatLit : Expr {
    FloatLit(Location loc_, double val_): Expr(loc_), val(val_)  {}
    double val;
};

struct BoolLit : Expr {
    BoolLit(Location loc_, bool val_): Expr(loc_), val(val_)  {}
    bool val;
};

struct BinExpr : Expr {
    BinExpr(Location loc_): Expr(loc_) {}
    BinExpr(Location loc_, Op op_, Expr* lhs_, Expr* rhs_): Expr(loc_), op(op_), lhs(lhs_), rhs(rhs_)  {}
    Op op; 
    Expr* lhs=nullptr;
    Expr* rhs=nullptr;
};

struct UnaryExpr : Expr {
    UnaryExpr(Location loc_, Op op_, Expr* lhs_): Expr(loc_), op(op_), lhs(lhs_)  {}
    Op op; 
    Expr* lhs=nullptr;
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
    ReturnStmt(Location loc_): Stmt(loc_) {}
    // no type field, because expression already holds type
    Expr* val; // nullptr - for "return;"
};

struct LocalVarDecl: Stmt {
    LocalVarDecl(Location loc_): Stmt(loc_) {}
    std::string name;
    Types type;
    Expr* val;
};

struct Block : Stmt {
    explicit Block(Location loc_): Stmt(loc_) {}
    std::vector<Node*> content;
};

struct IfStmt : Stmt {
    IfStmt(Location loc_): Stmt(loc_) {}
    Expr* condition=nullptr;
    Stmt* then_branch=nullptr;
    Stmt* else_branch=nullptr; // nullptr - no else branch
};

struct WhileStmt : Stmt {
    WhileStmt(Location loc_): Stmt(loc_) {}
    Expr* condition=nullptr;
    Stmt* content=nullptr;
};

struct ExprStmt : Stmt {
    ExprStmt(Location loc_): Stmt(loc_) {}
    Expr* expr=nullptr;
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
    Expr* val=nullptr;
};

struct FuncDecl : Decl {
    FuncDecl(Location loc_): Decl(loc_) {}
    std::string name;
    std::vector<FuncArgs> args;
    Types return_type;
    Block* content=nullptr; // nullptr - function is declaration
};

struct Program {
    std::vector<Decl*> decls;
};

void printProgram(const Program& program, std::ostream& out);

}
