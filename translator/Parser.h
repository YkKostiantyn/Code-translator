#pragma once

#include "LexicalAnalyzer.h"
#include "AST.h" 
#include <initializer_list>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>

class Parser {
public:
    Parser(const std::vector<Token>& tokens, const std::vector<SymbolTableItem>& initialSymbols = {});

    // Тепер parse повертає вказівник на корінь дерева
    std::unique_ptr<ProgramNode> parse();

    void printSymbolTable() const;
    void printErrors() const;
    const std::vector<SymbolTableItem>& getSymbolTable() const { return symbolTable; }
    const std::vector<std::string>& getErrors() const { return errors; }
    bool hasErrors() const { return !errors.empty(); }

private:
    std::vector<Token> tokens;
    size_t currentTokenIndex;
    bool hadError;
    std::vector<SymbolTableItem> initialSymbolTable;
    std::vector<SymbolTableItem> symbolTable;
    std::unordered_map<std::string, size_t> symbolIndex;
    std::vector<std::string> errors;

    void resetState();
    bool isAtEnd() const;
    const Token& current() const;
    const Token* peek(size_t offset = 0) const;
    bool check(const std::string& tokenType, size_t lookahead = 0) const;
    void advance();
    bool isTerminator(const std::vector<std::string>& terminators) const;

    void error(const std::string& message);
    void errorExpected(const std::string& expected);
    void errorExpectedList(std::initializer_list<const char*> expectedList);
    void match(const std::string& expectedType);

    bool checkComparisonOperator() const;
    bool isStatementStart(size_t lookahead = 0) const;

    const SymbolTableItem* findSymbol(const std::string& name) const;
    void declareSymbol(const Token& token, const std::string& type, size_t size, bool isLabel = false);
    void recordUsage(const Token& token);

    // Методи граматики тепер повертають вузли AST
    std::unique_ptr<ProgramNode> program();
    std::vector<std::unique_ptr<VarDeclNode>> variable_declarations();
    std::unique_ptr<VarDeclNode> type_declaration();
    std::string type();
    void variable_list(VarDeclNode* declNode, const std::string& typeName);
    void declaration(VarDeclNode* declNode, const std::string& typeName);
    void array_declaration(VarDeclNode* declNode, const std::string& typeName);

    Token identifier_token(bool recordUsageFlag = true);
    std::unique_ptr<IdentifierNode> identifier_node();

    std::unique_ptr<BlockNode> program_body(const std::vector<std::string>& terminators = { "StopProgram" });
    std::unique_ptr<StatementNode> statement();
    std::unique_ptr<StatementNode> compound_statement();
    std::unique_ptr<StatementNode> assignment_statement();

    std::unique_ptr<IdentifierNode> logical_operand();
    std::unique_ptr<ExpressionNode> arithmetic_expression();
    std::unique_ptr<ExpressionNode> term();
    std::unique_ptr<ExpressionNode> factor();

    std::unique_ptr<StatementNode> input_statement();
    std::unique_ptr<StatementNode> output_statement();
    std::unique_ptr<StatementNode> loop_statement();
    std::unique_ptr<StatementNode> conditional_statement();
    std::unique_ptr<StatementNode> unconditional_statement();
    std::unique_ptr<StatementNode> label_statement();

    std::unique_ptr<ExpressionNode> logical_expression();
    std::unique_ptr<ExpressionNode> expression1();
    std::unique_ptr<ExpressionNode> comparison();
    std::unique_ptr<ExpressionNode> comparison_operation(std::unique_ptr<ExpressionNode> left);
    std::string less_greater();

    std::unique_ptr<ExpressionNode> boolean_operand();
    std::unique_ptr<LiteralNode> boolean_literal();
    std::unique_ptr<LiteralNode> number();
    std::unique_ptr<LiteralNode> integer();
    std::unique_ptr<LiteralNode> real_number();
    std::unique_ptr<LiteralNode> string_constant();
};