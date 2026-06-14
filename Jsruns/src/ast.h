#pragma once
#include "value.h"
#include <string>
#include <vector>
#include <memory>

// ─── AST Node types ───────────────────────────────────────────────────────────
enum class NodeType {
    // Literals
    NumberLit, StringLit, BoolLit, NullLit, UndefLit, ArrayLit, ObjectLit,
    // Expressions
    Identifier, BinaryExpr, UnaryExpr, AssignExpr, MemberExpr,
    CallExpr, NewExpr, ConditionalExpr, SpreadExpr, TemplateLit,
    // Statements
    ExprStmt, BlockStmt, VarDecl, IfStmt, WhileStmt, DoWhileStmt,
    ForStmt, ForOfStmt, ForInStmt, ReturnStmt, BreakStmt, ContinueStmt,
    SwitchStmt, ThrowStmt, TryCatchStmt,
    // Functions
    FuncDecl, FuncExpr, ArrowFunc,
    // Program
    Program
};

struct Node {
    NodeType type;
    int line = 0;

    // literal values
    double      numVal  = 0;
    std::string strVal;
    bool        boolVal = false;

    // operator / name
    std::string op;
    std::string name;

    // children (generic)
    std::vector<NodePtr> children;   // params, body, elements, etc.
    std::vector<NodePtr> altChildren; // else branch, cases, etc.

    // for object literals: keys
    std::vector<std::string> keys;

    // for functions: param names
    std::vector<std::string> params;

    // flags
    bool computed   = false; // member expr: a[b] vs a.b
    bool isSpread   = false;

    Node(NodeType t, int ln=0) : type(t), line(ln) {}
};

// ─── Helpers ─────────────────────────────────────────────────────────────────
inline NodePtr makeNode(NodeType t, int line=0){
    return std::make_shared<Node>(t, line);
}
