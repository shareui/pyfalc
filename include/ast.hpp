#pragma once

#include <string>
#include <vector>
#include <memory>
#include <optional>
#include <variant>

namespace falc {

// forward declarations
struct Expr;
struct Stmt;
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;
using Block   = std::vector<StmtPtr>;

// expr

struct IntLitExpr    { long long value; int line; };
struct FloatLitExpr  { double value; int line; };
struct StringLitExpr { std::string value; int line; }; // may contain ${...} markers
struct BoolLitExpr   { bool value; int line; };
struct NullLitExpr   { int line; };
struct CharLitExpr   { std::string value; int line; };

struct IdentExpr     { std::string name; int line; };
struct ThisExpr      { int line; };
struct SuperExpr     { int line; };

struct ArrayLitExpr {
    std::vector<ExprPtr> items;
    int line;
};

struct MapLitExpr {
    std::vector<std::pair<ExprPtr, ExprPtr>> pairs;
    int line;
};

struct BinaryExpr {
    std::string op;
    ExprPtr left;
    ExprPtr right;
    int line;
};

struct UnaryExpr {
    std::string op;
    ExprPtr expr;
    int line;
};

struct TernaryExpr {
    ExprPtr cond;
    ExprPtr then;
    ExprPtr else_;
    int line;
};

struct CallExpr {
    ExprPtr callee;
    std::vector<ExprPtr> args;
    int line;
};

struct MethodCallExpr {
    ExprPtr obj;
    std::string method;
    std::vector<ExprPtr> args;
    int line;
};

struct MemberExpr {
    ExprPtr obj;
    std::string member;
    int line;
};

struct IndexExpr {
    ExprPtr obj;
    ExprPtr index;
    int line;
};

struct SliceExpr {
    ExprPtr obj;
    ExprPtr start;
    ExprPtr end;
    bool inclusive;
    int line;
};

struct RangeExpr {
    ExprPtr start;
    ExprPtr end;
    bool inclusive;
    int line;
};

struct IsExpr {
    ExprPtr expr;
    std::string type;
    int line;
};

struct AnonFunExpr;
struct AwaitExpr  { ExprPtr expr; int line; };
struct SpawnExpr  { ExprPtr expr; int line; };

struct AsyncAllExpr {
    std::vector<ExprPtr> tasks;
    int line;
};

struct AsyncAnyExpr {
    std::vector<ExprPtr> tasks;
    int line;
};

struct TimeoutExpr {
    ExprPtr expr;
    ExprPtr ms;
    int line;
};

struct PyAccessExpr {
    std::vector<std::string> path; // py.Mod.Attr ["Mod", "Attr"]
    int line;
};

struct NamedArgExpr {
    std::string key;
    ExprPtr value;
    int line;
};

struct SetComprehensionExpr {
    ExprPtr element;
    std::string var;
    ExprPtr iterable;
    std::optional<ExprPtr> condition;
    int line;
};

struct DictComprehensionExpr {
    ExprPtr key;
    ExprPtr value;
    std::string var;
    ExprPtr iterable;
    std::optional<ExprPtr> condition;
    int line;
};

struct Param {
    std::string name;
    std::optional<std::string> typeAnn;
    std::optional<ExprPtr> defaultVal;
    bool variadic = false;
};

struct AnonFunExpr {
    std::vector<Param> params;
    Block body;
    int line;
};

using ExprNode = std::variant<
    IntLitExpr,
    FloatLitExpr,
    StringLitExpr,
    BoolLitExpr,
    NullLitExpr,
    CharLitExpr,
    IdentExpr,
    ThisExpr,
    SuperExpr,
    ArrayLitExpr,
    MapLitExpr,
    BinaryExpr,
    UnaryExpr,
    TernaryExpr,
    CallExpr,
    MethodCallExpr,
    MemberExpr,
    IndexExpr,
    SliceExpr,
    RangeExpr,
    IsExpr,
    AnonFunExpr,
    AwaitExpr,
    SpawnExpr,
    AsyncAllExpr,
    AsyncAnyExpr,
    TimeoutExpr,
    PyAccessExpr,
    NamedArgExpr,
    SetComprehensionExpr,
    DictComprehensionExpr
>;

struct Expr {
    ExprNode node;
    int line;
};

// stt

struct SetStmt {
    std::string name;
    std::optional<std::string> typeAnn;
    ExprPtr value;
    int line;
};

struct StaticStmt {
    std::string name;
    ExprPtr value;
    int line;
};

struct AssignStmt {
    ExprPtr target;
    std::string op; // = += -= *= /= **=
    ExprPtr value;
    int line;
};

struct MultiAssignStmt {
    std::vector<std::string> targets;
    ExprPtr value;
    int line;
};

struct DestructureMapStmt {
    // set { name, age } = obj  or  set { name: renamed } = obj
    struct Binding { std::string key; std::string localName; };
    std::vector<Binding> bindings;
    ExprPtr source;
    int line;
};

struct DestructureArrayStmt {
    // set [a, _, c] = arr
    std::vector<std::string> bindings; // "_" = skip
    ExprPtr source;
    int line;
};

struct ReturnStmt {
    std::vector<ExprPtr> values; // multiple = multi return
    int line;
};

struct RecurStmt {
    std::vector<ExprPtr> args;
    int line;
};

struct SpaceStmt { int line; };
struct BreakStmt { int line; };
struct ContinueStmt { int line; };

struct ExprStmt {
    ExprPtr expr;
    int line;
};

struct IfStmt {
    ExprPtr cond;
    Block then;
    struct Elif { ExprPtr cond; Block body; };
    std::vector<Elif> elifs;
    std::optional<Block> else_;
    int line;
};

struct WhileStmt {
    ExprPtr cond;
    Block body;
    int line;
};

struct ForInStmt {
    std::string var;
    std::optional<std::string> indexVar; // for i, item in arr
    ExprPtr iterable;
    Block body;
    int line;
};

struct ForRangeStmt {
    std::string var;
    ExprPtr start;
    ExprPtr end;
    bool inclusive;
    Block body;
    int line;
};

struct LoopStmt {
    Block body;
    int line;
};

struct SwitchStmt {
    ExprPtr expr;
    struct Case { ExprPtr value; Block body; };
    std::vector<Case> cases;
    std::optional<Block> else_;
    int line;
};

struct SusCatchStmt {
    Block tryBlock;
    std::string errVar;
    Block catchBlock;
    int line;
};

struct PanicStmt {
    ExprPtr message;
    int line;
};

struct FunDecl {
    std::string name;
    std::vector<Param> params;
    std::optional<std::string> returnType;
    Block body;
    bool isPure;
    bool isAsync;
    bool isExportable;
    int line;
};

struct ClassDecl {
    std::string name;
    std::vector<std::string> parents;
    std::vector<FunDecl> methods;
    bool isExportable;
    int line;
};

struct InterfaceDecl {
    std::string name;
    struct Method { std::string name; std::vector<Param> params; std::optional<std::string> returnType; };
    std::vector<Method> methods;
    int line;
};

struct EnumDecl {
    std::string name;
    struct Member { std::string name; std::optional<ExprPtr> value; };
    std::vector<Member> members;
    bool isExportable;
    int line;
};

struct ImportStmt {
    std::string path;
    struct Item { std::string name; std::optional<std::string> alias; };
    std::vector<Item> items;
    bool useAll; // use *
    int line;
};

struct MetainfoStmt {
    struct Field {
        std::string key;
        ExprPtr     value;
    };
    std::vector<Field> fields;
    int line;
};

using StmtNode = std::variant<
    SetStmt,
    StaticStmt,
    AssignStmt,
    MultiAssignStmt,
    DestructureMapStmt,
    DestructureArrayStmt,
    ReturnStmt,
    RecurStmt,
    SpaceStmt,
    BreakStmt,
    ContinueStmt,
    ExprStmt,
    IfStmt,
    WhileStmt,
    ForInStmt,
    ForRangeStmt,
    LoopStmt,
    SwitchStmt,
    SusCatchStmt,
    PanicStmt,
    FunDecl,
    ClassDecl,
    InterfaceDecl,
    EnumDecl,
    ImportStmt,
    MetainfoStmt
>;

struct Stmt {
    StmtNode node;
    int line;
};

struct Program {
    std::vector<StmtPtr> stmts;
};

}
