#pragma once

#include "AST.h"
#include "LexicalAnalyzer.h"
#include <fstream>
#include <string>
#include <vector>

class CodeGenerator {
public:
    // Конструктор приймає ім'я файлу, таблицю символів (для типів) та літерали (для рядків)
    CodeGenerator(const std::string& outputFilename,
        const std::vector<SymbolTableItem>& symbolTable,
        const std::vector<LiteralEntry>& literals);
    ~CodeGenerator();

    void generate(const ASTNode* root);

private:
    std::ofstream outFile;
    const std::vector<SymbolTableItem>& symbolTable;
    const std::vector<LiteralEntry>& literals;

    // Головний диспетчер
    void generateNode(const ASTNode* node);

    // Методи для генерації конкретних вузлів
    void genProgram(const ProgramNode* node);
    void genVarDecl(const VarDeclNode* node);
    void genBlock(const BlockNode* node);
    void genAssignment(const AssignmentNode* node);
    void genInput(const InputNode* node);
    void genOutput(const OutputNode* node);
    void genIf(const IfNode* node);
    void genFor(const ForNode* node);
    void genGoto(const GotoNode* node);
    void genLabel(const LabelNode* node);

    // Вирази
    void genExpression(const ExpressionNode* node);
    void genBinaryOp(const BinaryOpNode* node);
    void genUnaryOp(const UnaryOpNode* node);
    void genIdentifier(const IdentifierNode* node);
    void genLiteral(const LiteralNode* node);

    // Допоміжні методи для C
    std::string getCType(const std::string& myType);
    std::string getFormatSpecifier(const std::string& varName);
    std::string inferExpressionType(const ASTNode* node);
};