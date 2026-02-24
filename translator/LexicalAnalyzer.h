#pragma once

#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

struct Token {
    std::string tokenName;
    int lineNumber = 0;
    int tokenCode = 0;
    std::string tokenType;
    std::string tokenOut;
};

struct LiteralEntry {
    char quote;
    std::string value;
    int line;
};

struct SymbolTableItem {
    std::string name;
    std::string type;
    int size;
    int lineOfDeclaration;
    std::vector<int> linesOfUsage;
};

class LexicalAnalyzer {
public:
    void analyze(const std::string& filename);
    void printTokenTable() const;
    void printErrors() const;

    const std::vector<Token>& getTokens() const { return tokens; }
    const std::vector<SymbolTableItem>& getSymbolTable() const { return symbolTable; }
    const std::vector<LiteralEntry>& getLiterals() const { return literals; }
    const std::vector<std::string>& getErrors() const { return errors; }
    bool hasErrors() const { return !errors.empty(); }

private:
    bool getNextChar();
    char peekNextChar();
    void processLiteral();
    void processNumber();
    void processIdentifierOrKeywordOrOperator();
    void processOperatorOrDelimiter();
    void processComment();
    void addToken(const std::string& tokenName, int code, const std::string& type, const std::string& tokenOut);
    void printLiteralsTable() const;
    void printSymbolTable() const;
    void addIdentifierToSymbolTable(const std::string& identifier);
    void logError(const std::string& message);
    void resetState();

    const std::map<std::string, std::pair<int, std::string>> keywords = {
        {"MainProgram", {100, "BeginProgram"}}, {"Start", {101, "StartProgram"}},
        {"Data", {102, "Variable"}}, {"Scan", {103, "Input"}},
        {"Print", {104, "Output"}}, {"LongInt", {105, "IntType"}},
        {"Real", {106, "DecType"}}, {"Boolean", {107, "BoolType"}},
        {"End", {108, "StopProgram"}}, {"If", {109, "If"}},
        {"Goto", {110, "Goto"}}, {"For", {111, "For"}},
        {"To", {112, "To"}}, {"Next", {113, "Next"}}
    };

    const std::map<std::string, std::pair<int, std::string>> operators = {
        {"->", {400, "Assignment"}}, {"|", {412, "Or"}},
        {"+", {401, "Add"}}, {"-", {402, "Sub"}},
        {"Mul", {403, "Multiply"}}, {"Div", {404, "Divide"}},
        {"Mod", {405, "DivideRemainder"}}, {"Eq", {406, "Equal"}},
        {"Ne", {407, "NotEqual"}}, {">>", {408, "GreaterThan"}},
        {"<<", {409, "LessThan"}}, {"!", {410, "Not"}},
        {"And", {411, "And"}}, {"Or", {412, "Or"}}
    };

    const std::map<std::string, std::pair<int, std::string>> delimiters = {
        {";", {500, "Semicolon"}}, {",", {501, "Comma"}}, {":", {502, "Colon"}},
        {"(", {503, "LParen"}}, {")", {504, "RParen"}},
        {"[", {505, "LSquare"}}, {"]", {506, "RSquare"}}
    };

    std::ifstream inputFile;
    std::vector<Token> tokens;
    std::vector<LiteralEntry> literals;
    std::vector<SymbolTableItem> symbolTable;
    std::vector<std::string> errors;
    char currentChar = '\0';
    int currentLine = 1;
};