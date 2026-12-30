// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "token/token.h"

namespace ulang::ast {

enum class NodeKind : std::uint8_t {
    Unknown = 0,
    // Statements
    Program,
    VarDeclaration,
    FuncDeclaration,
    FuncParam,
    StructDeclaration,
    ClassDeclaration,
    MethodDeclaration,
    StructField,
    IfStatement,
    ElifClause,
    WhileStatement,
    ForStatement,
    ForEachStatement,
    LoopStatement,
    BlockStatement,
    ReturnStatement,
    BreakStatement,
    ContinueStatement,
    ExpressionStatement,
    UseStatement,
    WatchStatement,
    TestStatement,
    MockStatement,
    BaStatement,
    BaForStatement,
    ThreadsStatement,
    TxStatement,
    WaitStatement,
    AssertStatement,
    DeferStatement,
    ThrowStatement,
    TryStatement,
    Decorator,
    ExternDirectiveStatement,
    MatchStatement,
    MatchCase,
    // Expressions
    Identifier,
    IntegerLiteral,
    FloatLiteral,
    StringLiteral,
    BooleanLiteral,
    NullLiteral,
    ListLiteral,
    MapPair,
    MapLiteral,
    PrefixExpression,
    InfixExpression,
    CallExpression,
    IndexExpression,
    DotExpression,
    AssignExpression,
    StreamExpression,
    PipeExpression,
    TimeoutExpression,
    ConsoleLiteral,
    LambdaExpression,
    TypeAnnotation,
    ErrExpression,
    RangeLiteral,
    StructInstantiation,
    EnumVariant,
    EnumDeclaration,
    MethodSignature,
    InterfaceDeclaration,
    AwaitExpression
};

// Base interface for all AST nodes
class Node {
public:
    NodeKind kind = NodeKind::Unknown;
    explicit Node(NodeKind k = NodeKind::Unknown) : kind(k) {}
    virtual ~Node() = default;
    virtual std::string tokenLiteral() const = 0;
    virtual std::string toString() const = 0;
};

class Statement : public Node {
public:
    explicit Statement(NodeKind k = NodeKind::Unknown) : Node(k) {}
    virtual void statementNode() = 0;
};

class Expression : public Node {
public:
    explicit Expression(NodeKind k = NodeKind::Unknown) : Node(k) {}
    virtual void expressionNode() = 0;
};

using StatementPtr = std::shared_ptr<Statement>;
using ExpressionPtr = std::shared_ptr<Expression>;

// Forward declarations of concrete AST nodes
class Program;
class VarDeclaration;
class FuncDeclaration;
class FuncParam;
class StructDeclaration;
class ClassDeclaration;
class MethodDeclaration;
class StructField;
class IfStatement;
class ElifClause;
class WhileStatement;
class ForStatement;
class ForEachStatement;
class LoopStatement;
class BlockStatement;
class ReturnStatement;
class BreakStatement;
class ContinueStatement;
class ExpressionStatement;
class UseStatement;
class WatchStatement;
class TestStatement;
class MockStatement;
class BaStatement;
class BaForStatement;
class ThreadsStatement;
class TxStatement;
class WaitStatement;
class AssertStatement;
class Decorator;
class ExternDirectiveStatement;
class MatchStatement;
class MatchCase;

class Identifier;
class IntegerLiteral;
class FloatLiteral;
class StringLiteral;
class BooleanLiteral;
class NullLiteral;
class ListLiteral;
class MapPair;
class MapLiteral;
class PrefixExpression;
class InfixExpression;
class CallExpression;
class IndexExpression;
class DotExpression;
class AssignExpression;
class StreamExpression;
class PipeExpression;
class TimeoutExpression;
class ConsoleLiteral;
class LambdaExpression;
class TypeAnnotation;
class ErrExpression;
class RangeLiteral;
class StructInstantiation;
class EnumVariant;
class EnumDeclaration;
class MethodSignature;
class InterfaceDeclaration;
class AwaitExpression;

// TypeAnnotation represents an explicit type annotation, which may be a union.
class TypeAnnotation : public Expression {
public:
    TypeAnnotation() : Expression(NodeKind::TypeAnnotation) {}
    token::Token token;
    std::vector<std::string> types;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// Decorator represents an annotation (@name or @name(arg))
class Decorator : public Statement {
public:
    Decorator() : Statement(NodeKind::Decorator) {}
    token::Token token;
    std::string name;
    ExpressionPtr arg;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

class ExternDirectiveStatement : public Statement {
public:
    ExternDirectiveStatement() : Statement(NodeKind::ExternDirectiveStatement) {}
    token::Token token;
    std::string libraryName;

    bool singleLine = false;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return "@extern(\"" + libraryName + "\")"; }
};


// Program is the root node of every ULang++ abstract syntax tree.
// It retains ownership of all source buffers (main file + recursively imported
// modules) and all decoded string pools so that Token::literal (string_view)
// and any string_pool views remain valid for the lifetime of the Program.
class Program : public Statement {
public:
    Program() : Statement(NodeKind::Program) {}
    token::Token token;
    std::vector<StatementPtr> statements;

    // Shared ownership of source buffers: main file + every imported module.
    // Kept as shared_ptr<const string> so Token::literal views stay valid.
    std::vector<std::shared_ptr<const std::string>> sourceBuffers;

    // Arenas of decoded strings (STRING/FSTRING/etc. results from the lexer).
    // std::deque is used so that string addresses never invalidate on growth.
    std::vector<std::shared_ptr<std::deque<std::string>>> stringPools;

    void statementNode() override {}
    std::string tokenLiteral() const override;
    std::string toString() const override;
};

// Identifier represents a named identifier.
class Identifier : public Expression {
public:
    Identifier() : Expression(NodeKind::Identifier) {}
    token::Token token;
    std::string value;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return value; }
};

// VarDeclaration represents a variable declaration and optional assignment.
class VarDeclaration : public Statement {
public:
    VarDeclaration() : Statement(NodeKind::VarDeclaration) {}
    token::Token token;
    std::vector<std::shared_ptr<Decorator>> decorators;
    std::shared_ptr<Identifier> name;
    std::shared_ptr<TypeAnnotation> typeAnnotation;
    ExpressionPtr value;
    std::string visibility; // "", "public" or "private"
    bool isConst = false;
    bool isConstexpr = false;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// FuncParam represents a parameter in a function declaration.
class FuncParam : public Statement {
public:
    FuncParam() : Statement(NodeKind::FuncParam) {}
    token::Token token;
    std::string name;
    std::shared_ptr<TypeAnnotation> typeAnnotation;
    ExpressionPtr defaultValue;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// BlockStatement represents a block of statements enclosed in braces or indentation.
class BlockStatement : public Statement {
public:
    BlockStatement() : Statement(NodeKind::BlockStatement) {}
    token::Token token;
    std::vector<StatementPtr> statements;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// FuncDeclaration represents a named function declaration.
class FuncDeclaration : public Statement {
public:
    FuncDeclaration() : Statement(NodeKind::FuncDeclaration) {}
    token::Token token;
    std::vector<std::shared_ptr<Decorator>> decorators;
    bool isPublic = false;
    bool isAsync = false;
    // func ~Foo(self: Foo) - destructor invoked when a local Foo leaves scope.
    bool isDestructor = false;
    bool isOperator = false;
    bool isExternDll = false;
    bool isAutoExtern = false;
    std::string externDllName;
    std::string externExportName;
    std::string name;
    std::string moduleName;
    // Type parameters for generic functions: func max[T](a: T, b: T) -> T
    std::vector<std::string> typeParams;
    std::vector<std::shared_ptr<FuncParam>> params;
    std::shared_ptr<TypeAnnotation> returnType;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// StructField represents a field inside a struct or class declaration.
class StructField : public Statement {
public:
    StructField() : Statement(NodeKind::StructField) {}
    token::Token token;
    std::string name;
    std::shared_ptr<TypeAnnotation> typeAnnotation;
    ExpressionPtr defaultValue;
    std::string visibility;
    bool isConst = false;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// StructDeclaration represents a struct type declaration.
class StructDeclaration : public Statement {
public:
    StructDeclaration() : Statement(NodeKind::StructDeclaration) {}
    token::Token token;
    std::vector<std::shared_ptr<Decorator>> decorators;
    bool isPublic = false;
    std::string name;
    std::vector<std::shared_ptr<StructField>> fields;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// MethodDeclaration represents a method definition inside a class.
class MethodDeclaration : public Node {
public:
    MethodDeclaration() : Node(NodeKind::MethodDeclaration) {}
    token::Token token;
    std::string visibility;
    std::shared_ptr<FuncDeclaration> func;

    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string name() const { return func ? func->name : ""; }
    std::string toString() const override;
};

// ClassDeclaration represents an object-oriented class declaration.
class ClassDeclaration : public Statement {
public:
    ClassDeclaration() : Statement(NodeKind::ClassDeclaration) {}
    token::Token token;
    std::vector<std::shared_ptr<Decorator>> decorators;
    bool isPublic = false;
    std::string name;
    std::string parent;
    token::Token parentToken;
    std::vector<std::shared_ptr<StructField>> fields;
    std::vector<std::shared_ptr<MethodDeclaration>> methods;
    std::vector<std::shared_ptr<StructDeclaration>> nestedStructs;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// ElifClause represents an elif branch in an if-statement.
class ElifClause : public Statement {
public:
    ElifClause() : Statement(NodeKind::ElifClause) {}
    token::Token token;
    ExpressionPtr condition;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// IfStatement represents a conditional branching statement.
class IfStatement : public Statement {
public:
    IfStatement() : Statement(NodeKind::IfStatement) {}
    token::Token token;
    ExpressionPtr condition;
    std::shared_ptr<BlockStatement> consequence;
    std::vector<std::shared_ptr<ElifClause>> alternatives;
    std::shared_ptr<BlockStatement> elseBlock;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// WhileStatement represents a condition-driven while loop.
class WhileStatement : public Statement {
public:
    WhileStatement() : Statement(NodeKind::WhileStatement) {}
    token::Token token;
    ExpressionPtr condition;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// ForStatement represents a loop iterating over a range or collection.
class ForStatement : public Statement {
public:
    ForStatement() : Statement(NodeKind::ForStatement) {}
    token::Token token;
    std::string variable;
    ExpressionPtr iterable;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// ForEachStatement represents a foreach statement.
class ForEachStatement : public Statement {
public:
    ForEachStatement() : Statement(NodeKind::ForEachStatement) {}
    token::Token token;
    std::string variable;
    ExpressionPtr iterable;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// LoopStatement represents an unconditional infinite loop statement.
class LoopStatement : public Statement {
public:
    LoopStatement() : Statement(NodeKind::LoopStatement) {}
    token::Token token;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// ReturnStatement represents a return statement.
class ReturnStatement : public Statement {
public:
    ReturnStatement() : Statement(NodeKind::ReturnStatement) {}
    token::Token token;
    ExpressionPtr value;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// BreakStatement represents a break statement.
class BreakStatement : public Statement {
public:
    BreakStatement() : Statement(NodeKind::BreakStatement) {}
    token::Token token;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return "break"; }
};

// ContinueStatement represents a continue statement.
class ContinueStatement : public Statement {
public:
    ContinueStatement() : Statement(NodeKind::ContinueStatement) {}
    token::Token token;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return "continue"; }
};

// ExpressionStatement represents an expression evaluated as a statement.
class ExpressionStatement : public Statement {
public:
    ExpressionStatement() : Statement(NodeKind::ExpressionStatement) {}
    token::Token token;
    ExpressionPtr expression;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// UseStatement represents an import statement.
class UseStatement : public Statement {
public:
    UseStatement() : Statement(NodeKind::UseStatement) {}
    token::Token token;
    std::string path;
    std::string alias;
    std::vector<std::string> symbols;
    // True when the statement was written as `#include <module>` rather than
    // the legacy `use module` form.  Both produce the same module binding.
    bool isInclude = false;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// WatchStatement represents an observable watch declaration.
class WatchStatement : public Statement {
public:
    WatchStatement() : Statement(NodeKind::WatchStatement) {}
    token::Token token;
    std::shared_ptr<Identifier> target;
    std::shared_ptr<BlockStatement> handler;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// TestStatement represents a testing unit declaration.
class TestStatement : public Statement {
public:
    TestStatement() : Statement(NodeKind::TestStatement) {}
    token::Token token;
    std::string name;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// MockStatement represents a test mocking declaration.
class MockStatement : public Statement {
public:
    MockStatement() : Statement(NodeKind::MockStatement) {}
    token::Token token;
    std::shared_ptr<Identifier> target;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// BaStatement represents a business architecture domain declaration.
class BaStatement : public Statement {
public:
    BaStatement() : Statement(NodeKind::BaStatement) {}
    token::Token token;
    std::string role;
    std::string description;
    std::vector<std::shared_ptr<Decorator>> decorators;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// BaForStatement represents a business-architecture iteration construct.
class BaForStatement : public Statement {
public:
    BaForStatement() : Statement(NodeKind::BaForStatement) {}
    token::Token token;
    std::string variable;
    ExpressionPtr iterable;
    std::vector<std::shared_ptr<Decorator>> decorators;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// ThreadsStatement represents a concurrent threads statement.
class ThreadsStatement : public Statement {
public:
    ThreadsStatement() : Statement(NodeKind::ThreadsStatement) {}
    token::Token token;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// TxStatement represents an atomic transaction block.
class TxStatement : public Statement {
public:
    TxStatement() : Statement(NodeKind::TxStatement) {}
    token::Token token;
    std::string name;
    std::shared_ptr<BlockStatement> body;
    std::shared_ptr<BlockStatement> rollback;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// WaitStatement represents a barrier wait instruction.
class WaitStatement : public Statement {
public:
    WaitStatement() : Statement(NodeKind::WaitStatement) {}
    token::Token token;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return "wait"; }
};

// AssertStatement represents an invariant assertion statement.
class AssertStatement : public Statement {
public:
    AssertStatement() : Statement(NodeKind::AssertStatement) {}
    token::Token token;
    ExpressionPtr condition;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// DeferStatement schedules an expression to run on function exit (RAII).
class DeferStatement : public Statement {
public:
    DeferStatement() : Statement(NodeKind::DeferStatement) {}
    token::Token token;
    ExpressionPtr expression;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return "defer " + (expression ? expression->toString() : ""); }
};

// ThrowStatement raises a value into the global error slot (r14).
class ThrowStatement : public Statement {
public:
    ThrowStatement() : Statement(NodeKind::ThrowStatement) {}
    token::Token token;
    ExpressionPtr value;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return "throw " + (value ? value->toString() : ""); }
};

// TryStatement catches a raised value and clears the error slot.
class TryStatement : public Statement {
public:
    TryStatement() : Statement(NodeKind::TryStatement) {}
    token::Token token;
    std::shared_ptr<BlockStatement> tryBody;
    std::shared_ptr<BlockStatement> catchBody;
    std::string catchParam;
    std::string catchType;
    std::shared_ptr<BlockStatement> finallyBody;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return "try/catch"; }
};

// MatchCase represents a case clause inside a match statement.
class MatchCase : public Statement {
public:
    MatchCase() : Statement(NodeKind::MatchCase) {}
    token::Token token;
    ExpressionPtr pattern;
    std::shared_ptr<BlockStatement> body;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// MatchStatement represents pattern matching branching.
class MatchStatement : public Statement {
public:
    MatchStatement() : Statement(NodeKind::MatchStatement) {}
    token::Token token;
    ExpressionPtr subject;
    std::vector<std::shared_ptr<MatchCase>> cases;
    std::shared_ptr<BlockStatement> defaultCase;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// IntegerLiteral represents an integer constant value.
class IntegerLiteral : public Expression {
public:
    IntegerLiteral() : Expression(NodeKind::IntegerLiteral) {}
    token::Token token;
    int64_t value = 0;
    bool unsignedOverflow = false;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return std::string(token.literal); }
};

// FloatLiteral represents a floating-point constant value.
class FloatLiteral : public Expression {
public:
    FloatLiteral() : Expression(NodeKind::FloatLiteral) {}
    token::Token token;
    double value = 0.0;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return std::string(token.literal); }
};

// StringLiteral represents a string literal value.
class StringLiteral : public Expression {
public:
    StringLiteral() : Expression(NodeKind::StringLiteral) {}
    token::Token token;
    std::string value;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return std::string(token.literal); }
};

// BooleanLiteral represents a boolean true or false literal.
class BooleanLiteral : public Expression {
public:
    BooleanLiteral() : Expression(NodeKind::BooleanLiteral) {}
    token::Token token;
    bool value = false;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return std::string(token.literal); }
};

// NullLiteral represents a null literal constant.
class NullLiteral : public Expression {
public:
    NullLiteral() : Expression(NodeKind::NullLiteral) {}
    token::Token token;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override { return "null"; }
};

// ListLiteral represents an array/list literal expression.
class ListLiteral : public Expression {
public:
    ListLiteral() : Expression(NodeKind::ListLiteral) {}
    token::Token token;
    std::vector<ExpressionPtr> elements;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// MapPair represents a key-value entry inside a map literal.
class MapPair : public Node {
public:
    MapPair() : Node(NodeKind::MapPair) {}
    token::Token token;
    ExpressionPtr key;
    ExpressionPtr value;

    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// MapLiteral represents a dictionary/map literal expression.
class MapLiteral : public Expression {
public:
    MapLiteral() : Expression(NodeKind::MapLiteral) {}
    token::Token token;
    std::vector<std::shared_ptr<MapPair>> pairs;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// PrefixExpression represents a unary prefix operation (e.g. -x, not flag).
class PrefixExpression : public Expression {
public:
    PrefixExpression() : Expression(NodeKind::PrefixExpression) {}
    token::Token token;
    std::string op;
    ExpressionPtr right;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// InfixExpression represents a binary infix operation (e.g. a + b, x == y).
class InfixExpression : public Expression {
public:
    InfixExpression() : Expression(NodeKind::InfixExpression) {}
    token::Token token;
    ExpressionPtr left;
    std::string op;
    ExpressionPtr right;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// CallExpression represents an invocation of a callable target.
class CallExpression : public Expression {
public:
    CallExpression() : Expression(NodeKind::CallExpression) {}
    token::Token token;
    ExpressionPtr function;
    std::vector<ExpressionPtr> arguments;
    std::map<std::string, ExpressionPtr> kwargs;
    std::vector<std::shared_ptr<TypeAnnotation>> argTypes;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// IndexExpression represents indexing into a collection or string (left[index]).
class IndexExpression : public Expression {
public:
    IndexExpression() : Expression(NodeKind::IndexExpression) {}
    token::Token token;
    ExpressionPtr left;
    ExpressionPtr index;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// DotExpression represents member access (left.field).
class DotExpression : public Expression {
public:
    DotExpression() : Expression(NodeKind::DotExpression) {}
    token::Token token;
    ExpressionPtr left;
    std::string field;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// AssignExpression represents an assignment expression (target = value).
class AssignExpression : public Expression {
public:
    AssignExpression() : Expression(NodeKind::AssignExpression) {}
    token::Token token;
    ExpressionPtr target;
    ExpressionPtr value;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// StreamExpression represents Unix-style stream redirection.
class StreamExpression : public Expression {
public:
    StreamExpression() : Expression(NodeKind::StreamExpression) {}
    token::Token token;
    ExpressionPtr source;
    std::string op;
    ExpressionPtr target;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// PipeExpression represents pipeline operations (left |> right).
class PipeExpression : public Expression {
public:
    PipeExpression() : Expression(NodeKind::PipeExpression) {}
    token::Token token;
    ExpressionPtr left;
    ExpressionPtr right;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// TimeoutExpression represents a timeout constraint expression.
class TimeoutExpression : public Expression {
public:
    TimeoutExpression() : Expression(NodeKind::TimeoutExpression) {}
    token::Token token;
    ExpressionPtr expression;
    ExpressionPtr duration;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// ConsoleLiteral represents interactive terminal prompt expressions.
class ConsoleLiteral : public Expression {
public:
    ConsoleLiteral() : Expression(NodeKind::ConsoleLiteral) {}
    token::Token token;
    ExpressionPtr prompt;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// LambdaExpression represents an anonymous inline function.
class LambdaExpression : public Expression {
public:
    LambdaExpression() : Expression(NodeKind::LambdaExpression) {}
    token::Token token;
    std::vector<std::shared_ptr<FuncParam>> params;
    ExpressionPtr body;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// ErrExpression represents a first-class error construction expression.
class ErrExpression : public Expression {
public:
    ErrExpression() : Expression(NodeKind::ErrExpression) {}
    token::Token token;
    ExpressionPtr message;
    ExpressionPtr code;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// RangeLiteral represents range definitions (0..10 or 0..=10).
class RangeLiteral : public Expression {
public:
    RangeLiteral() : Expression(NodeKind::RangeLiteral) {}
    token::Token token;
    ExpressionPtr start;
    ExpressionPtr end;
    bool inclusive = false;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// StructInstantiation represents an instance creation expression.
class StructInstantiation : public Expression {
public:
    StructInstantiation() : Expression(NodeKind::StructInstantiation) {}
    token::Token token;
    std::string name;
    std::vector<ExpressionPtr> args;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// EnumVariant represents a single variant inside an enum declaration.
class EnumVariant : public Node {
public:
    EnumVariant() : Node(NodeKind::EnumVariant) {}
    token::Token token;
    std::string name;
    ExpressionPtr value;

    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// EnumDeclaration represents an enum type declaration.
class EnumDeclaration : public Statement {
public:
    EnumDeclaration() : Statement(NodeKind::EnumDeclaration) {}
    token::Token token;
    std::string name;
    std::vector<std::shared_ptr<EnumVariant>> variants;
    bool isPublic = false;
    std::vector<std::shared_ptr<Decorator>> decorators;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// MethodSignature represents an abstract method inside an interface.
class MethodSignature : public Node {
public:
    MethodSignature() : Node(NodeKind::MethodSignature) {}
    token::Token token;
    std::string name;
    std::vector<std::shared_ptr<FuncParam>> params;
    std::shared_ptr<TypeAnnotation> returnType;

    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// InterfaceDeclaration represents an interface/trait declaration.
class InterfaceDeclaration : public Statement {
public:
    InterfaceDeclaration() : Statement(NodeKind::InterfaceDeclaration) {}
    token::Token token;
    std::string name;
    std::vector<std::shared_ptr<MethodSignature>> methods;
    bool isPublic = false;
    std::vector<std::shared_ptr<Decorator>> decorators;

    void statementNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

// AwaitExpression represents an await operation on an async value.
class AwaitExpression : public Expression {
public:
    AwaitExpression() : Expression(NodeKind::AwaitExpression) {}
    token::Token token;
    ExpressionPtr expression;

    void expressionNode() override {}
    std::string tokenLiteral() const override { return std::string(token.literal); }
    std::string toString() const override;
};

} // namespace ulang::ast
