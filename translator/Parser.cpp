#include "Parser.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

Parser::Parser(const std::vector<Token>& tokens, const std::vector<SymbolTableItem>& initialSymbols)
    : tokens(tokens), currentTokenIndex(0), hadError(false), initialSymbolTable(initialSymbols) {
    for (size_t i = 0; i < symbolTable.size(); ++i) symbolIndex[symbolTable[i].name] = i;
}

std::unique_ptr<ProgramNode> Parser::parse() {
    resetState();
    auto root = program();

    if (!hadError && !isAtEnd()) {
        error("Unexpected tokens after program end");
    }

    if (hadError) return nullptr;
    return root;
}

// ------------------------------------------------------------------
// Äîïîì³æí³ ìåòîäè (printSymbolTable, printErrors, resetState...)
// ------------------------------------------------------------------

void Parser::printSymbolTable() const {
    if (symbolTable.empty()) {
        std::cout << "Symbol table is empty." << std::endl;
        return;
    }
    std::size_t nameWidth = std::string("name").length();
    std::size_t typeWidth = std::string("type").length();
    std::size_t sizeWidth = std::string("size").length();
    std::size_t declWidth = std::string("decl line").length();

    for (const auto& item : symbolTable) {
        nameWidth = std::max<std::size_t>(nameWidth, item.name.length());
        typeWidth = std::max<std::size_t>(typeWidth, item.type.length());
        sizeWidth = std::max<std::size_t>(sizeWidth, std::to_string(item.size).length());
        declWidth = std::max<std::size_t>(declWidth, std::to_string(item.lineOfDeclaration).length());
    }

    const std::size_t totalWidth = nameWidth + typeWidth + sizeWidth + declWidth + 15;
    auto separator = [totalWidth]() { std::cout << std::string(totalWidth, '-') << std::endl; };

    separator();
    std::cout << "| " << std::left << std::setw(static_cast<int>(nameWidth)) << "name"
        << " | " << std::setw(static_cast<int>(typeWidth)) << "type"
        << " | " << std::setw(static_cast<int>(sizeWidth)) << "size"
        << " | " << std::setw(static_cast<int>(declWidth)) << "decl line";
    std::cout << " |" << std::endl;
    separator();

    for (const auto& item : symbolTable) {
        std::cout << "| " << std::left << std::setw(static_cast<int>(nameWidth)) << item.name
            << " | " << std::setw(static_cast<int>(typeWidth)) << item.type
            << " | " << std::setw(static_cast<int>(sizeWidth)) << item.size
            << " | " << std::setw(static_cast<int>(declWidth)) << item.lineOfDeclaration
            << " |" << std::endl;
        separator();
    }
}

void Parser::printErrors() const {
    for (const auto& err : errors) {
        std::cerr << err << std::endl;
    }
}

void Parser::resetState() {
    currentTokenIndex = 0;
    hadError = false;
    symbolTable = initialSymbolTable;
    symbolIndex.clear();
    for (size_t i = 0; i < symbolTable.size(); ++i) {
        symbolIndex[symbolTable[i].name] = i;
    }
    errors.clear();
}

bool Parser::isAtEnd() const {
    return currentTokenIndex >= tokens.size();
}

const Token& Parser::current() const {
    return tokens[currentTokenIndex];
}

const Token* Parser::peek(size_t offset) const {
    size_t index = currentTokenIndex + offset;
    if (index >= tokens.size()) {
        return nullptr;
    }
    return &tokens[index];
}

bool Parser::check(const std::string& tokenType, size_t lookahead) const {
    const Token* candidate = peek(lookahead);
    return candidate != nullptr && candidate->tokenType == tokenType;
}

void Parser::advance() {
    if (!isAtEnd()) {
        ++currentTokenIndex;
    }
}

bool Parser::isTerminator(const std::vector<std::string>& terminators) const {
    for (const auto& term : terminators) {
        if (check(term)) return true;
    }
    return false;
}

void Parser::error(const std::string& message) {
    int line = currentTokenIndex < tokens.size() ? tokens[currentTokenIndex].lineNumber :
        (tokens.empty() ? 1 : tokens.back().lineNumber);
    std::string tokenInfo = currentTokenIndex < tokens.size() ?
        " (token: '" + tokens[currentTokenIndex].tokenName + "')" : " (at EOF)";
    errors.push_back("Syntax error at line " + std::to_string(line) + ": " + message + tokenInfo);
    hadError = true;
}

void Parser::errorExpected(const std::string& expected) {
    std::string got = currentTokenIndex < tokens.size() ?
        tokens[currentTokenIndex].tokenType + " ('" + tokens[currentTokenIndex].tokenName + "')" : "<EOF>";
    int line = currentTokenIndex < tokens.size() ? tokens[currentTokenIndex].lineNumber :
        (tokens.empty() ? 1 : tokens.back().lineNumber);
    errors.push_back("Syntax error at line " + std::to_string(line) + ": expected " + expected + ", but found " + got);
    hadError = true;
}

void Parser::errorExpectedList(std::initializer_list<const char*> expectedList) {
    std::string combined;
    size_t i = 0;
    for (auto it = expectedList.begin(); it != expectedList.end(); ++it, ++i) {
        combined += *it;
        if (i + 1 < expectedList.size()) combined += " | ";
    }
    errorExpected(combined);
}

void Parser::match(const std::string& expectedType) {
    if (isAtEnd()) {
        error("Expected " + expectedType + " but reached end of file");
        return;
    }
    if (current().tokenType == expectedType) {
        advance();
    }
    else {
        error("Expected " + expectedType + " but found " + current().tokenType);
        advance();
    }
}

bool Parser::checkComparisonOperator() const {
    return check("LessThan") || check("GreaterThan") || check("Equal") || check("NotEqual");
}

bool Parser::isStatementStart(size_t lookahead) const {
    const Token* token = peek(lookahead);
    if (!token) return false;
    const std::string& type = token->tokenType;
    return type == "Identifier" || type == "Input" || type == "Output" ||
        type == "If" || type == "For" || type == "Goto" || type == "StartProgram";
}

const SymbolTableItem* Parser::findSymbol(const std::string& name) const {
    auto it = symbolIndex.find(name);
    if (it == symbolIndex.end()) return nullptr;
    return &symbolTable[it->second];
}

void Parser::declareSymbol(const Token& token, const std::string& type, size_t size, bool isLabel) {
    if (token.tokenName.empty()) return;
    size_t declaredSize = isLabel ? 0 : size;
    auto it = symbolIndex.find(token.tokenName);
    if (it != symbolIndex.end()) {
        SymbolTableItem& existing = symbolTable[it->second];
        if (!existing.type.empty()) {
            errors.push_back("Syntax error at line " + std::to_string(token.lineNumber) + ": identifier '" + token.tokenName + "' redeclared");
            hadError = true;
            return;
        }
        existing.type = type;
        existing.size = declaredSize;
        existing.lineOfDeclaration = token.lineNumber;
        return;
    }
    if (!isLabel && declaredSize == 0) {
        errors.push_back("Syntax error at line " + std::to_string(token.lineNumber) + ": array size for '" + token.tokenName + "' must be positive");
        hadError = true;
        declaredSize = 1;
    }
    SymbolTableItem item{ token.tokenName, type, declaredSize, token.lineNumber, {} };
    symbolIndex[token.tokenName] = symbolTable.size();
    symbolTable.push_back(std::move(item));
}

void Parser::recordUsage(const Token& token) {
    if (token.tokenName.empty()) return;
    auto it = symbolIndex.find(token.tokenName);
    if (it == symbolIndex.end()) {
        SymbolTableItem item{ token.tokenName, "", 0, -1, { token.lineNumber } };
        symbolIndex[token.tokenName] = symbolTable.size();
        symbolTable.push_back(std::move(item));
        return;
    }
    symbolTable[it->second].linesOfUsage.push_back(token.lineNumber);
}

// ------------------------------------------------------------------
// ĞÅÀË²ÇÀÖ²ß AST ËÎÃ²ÊÈ
// ------------------------------------------------------------------

std::unique_ptr<ProgramNode> Parser::program() {
    match("BeginProgram");
    Token idToken = identifier_token();
    match("Semicolon");
    match("StartProgram");
    match("Variable");

    auto progNode = std::make_unique<ProgramNode>(idToken.tokenName);
    progNode->variables = variable_declarations();

    match("StartProgram");
    progNode->body = program_body();
    match("StopProgram");

    return progNode;
}

std::vector<std::unique_ptr<VarDeclNode>> Parser::variable_declarations() {
    std::vector<std::unique_ptr<VarDeclNode>> decls;
    bool hadAny = false;
    while (check("IntType") || check("DecType") || check("BoolType")) {
        hadAny = true;
        decls.push_back(type_declaration());
        match("Semicolon");
    }
    if (!hadAny) {
        errorExpected("type declaration (LongInt, Real, or Boolean)");
    }
    return decls;
}

std::unique_ptr<VarDeclNode> Parser::type_declaration() {
    std::string typeName = type();
    auto declNode = std::make_unique<VarDeclNode>(typeName);
    variable_list(declNode.get(), typeName);
    return declNode;
}

std::string Parser::type() {
    if (check("IntType") || check("DecType") || check("BoolType")) {
        std::string typeName = current().tokenName;
        advance();
        return typeName;
    }
    error("Expected type");
    return "Unknown";
}

void Parser::variable_list(VarDeclNode* declNode, const std::string& typeName) {
    declaration(declNode, typeName);
    while (check("Comma")) {
        advance();
        declaration(declNode, typeName);
    }
}

void Parser::declaration(VarDeclNode* declNode, const std::string& typeName) {
    if (!check("Identifier")) {
        error("Expected identifier");
        advance();
        return;
    }
    if (check("LSquare", 1)) {
        array_declaration(declNode, typeName);
    }
    else {
        Token idToken = identifier_token(false);
        declareSymbol(idToken, typeName, 1);
        declNode->names.push_back(idToken.tokenName);
        declNode->sizes.push_back(0);
    }
}

void Parser::array_declaration(VarDeclNode* declNode, const std::string& typeName) {
    Token idToken = identifier_token(false);
    match("LSquare");
    auto sizeNode = integer();
    long long sizeValue = 1;
    try { sizeValue = std::stoll(sizeNode->value); }
    catch (...) {}
    match("RSquare");

    size_t size = sizeValue > 0 ? static_cast<size_t>(sizeValue) : 0;
    declareSymbol(idToken, typeName, size == 0 ? 1 : size);

    declNode->names.push_back(idToken.tokenName);
    declNode->sizes.push_back((int)size);
}

Token Parser::identifier_token(bool recordUsageFlag) {
    Token idToken;
    if (check("Identifier")) {
        idToken = current();
    }
    else {
        errorExpected("identifier");
    }
    match("Identifier");
    if (recordUsageFlag && !idToken.tokenName.empty()) {
        recordUsage(idToken);
    }
    return idToken;
}

std::unique_ptr<IdentifierNode> Parser::identifier_node() {
    Token idToken = identifier_token();
    // ÏÅĞÅÄÀªÌÎ ÍÎÌÅĞ ĞßÄÊÀ Ó ÂÓÇÎË
    return std::make_unique<IdentifierNode>(idToken.tokenName, idToken.lineNumber, nullptr);
}

std::unique_ptr<BlockNode> Parser::program_body(const std::vector<std::string>& terminators) {
    auto block = std::make_unique<BlockNode>();
    while (!isAtEnd()) {
        if (isTerminator(terminators)) break;
        if (!isStatementStart()) {
            error("Expected statement");
            advance();
            continue;
        }
        auto stmt = statement();
        if (stmt) block->statements.push_back(std::move(stmt));
    }
    return block;
}

std::unique_ptr<StatementNode> Parser::statement() {
    if (isAtEnd()) return nullptr;
    if (check("Identifier") && check("Colon", 1)) return label_statement();
    else if (check("Identifier")) return assignment_statement();
    else if (check("Input")) return input_statement();
    else if (check("Output")) return output_statement();
    else if (check("If")) return conditional_statement();
    else if (check("Goto")) return unconditional_statement();
    else if (check("For")) return loop_statement();
    else if (check("StartProgram")) return compound_statement();
    else {
        error("Expected statement");
        advance();
        return nullptr;
    }
}

std::unique_ptr<StatementNode> Parser::compound_statement() {
    match("StartProgram");
    auto block = program_body();
    match("StopProgram");
    return block;
}

std::unique_ptr<StatementNode> Parser::assignment_statement() {
    // Çáåğ³ãàºìî ğÿäîê ïî÷àòêó îïåğàòîğà äëÿ ïîìèëêè
    int line = current().lineNumber;
    auto target = logical_operand();
    match("Assignment");

    std::unique_ptr<ExpressionNode> expr;
    if (check("LogicalLiteral")) expr = boolean_literal();
    else {
        size_t savedIndex = currentTokenIndex;
        bool foundLogicalOp = false;
        for (size_t i = currentTokenIndex; i < tokens.size(); ++i) {
            if (tokens[i].tokenType == "Semicolon") break;
            if (tokens[i].tokenType == "Or" || tokens[i].tokenType == "And" ||
                tokens[i].tokenType == "Not" || tokens[i].tokenType == "Equal" ||
                tokens[i].tokenType == "NotEqual" || tokens[i].tokenType == "LessThan" ||
                tokens[i].tokenType == "GreaterThan") {
                foundLogicalOp = true; break;
            }
        }
        if (foundLogicalOp) expr = logical_expression();
        else expr = arithmetic_expression();
    }
    match("Semicolon");
    // ÏÅĞÅÄÀªÌÎ line
    return std::make_unique<AssignmentNode>(std::move(target), std::move(expr), line);
}

std::unique_ptr<IdentifierNode> Parser::logical_operand() {
    Token idToken = identifier_token();
    std::unique_ptr<ExpressionNode> idx = nullptr;
    if (check("LSquare")) {
        advance();
        idx = arithmetic_expression();
        match("RSquare");
    }
    // ÏÅĞÅÄÀªÌÎ line
    return std::make_unique<IdentifierNode>(idToken.tokenName, idToken.lineNumber, std::move(idx));
}

std::unique_ptr<ExpressionNode> Parser::arithmetic_expression() {
    auto node = term();
    while (check("Add") || check("Sub")) {
        Token opToken = current();
        std::string op = opToken.tokenType;
        advance();
        auto right = term();
        // ÏÅĞÅÄÀªÌÎ opToken.lineNumber
        node = std::make_unique<BinaryOpNode>(std::move(node), op, std::move(right), opToken.lineNumber);
    }
    return node;
}

std::unique_ptr<ExpressionNode> Parser::term() {
    auto node = factor();
    while (check("Multiply") || check("Divide") || check("DivideRemainder")) {
        Token opToken = current();
        std::string op = opToken.tokenType;
        advance();
        auto right = factor();
        // ÏÅĞÅÄÀªÌÎ opToken.lineNumber
        node = std::make_unique<BinaryOpNode>(std::move(node), op, std::move(right), opToken.lineNumber);
    }
    return node;
}

std::unique_ptr<ExpressionNode> Parser::factor() {
    if (check("Sub")) {
        Token opToken = current();
        std::string op = "-";
        advance();
        // ÏÅĞÅÄÀªÌÎ opToken.lineNumber
        return std::make_unique<UnaryOpNode>(op, factor(), opToken.lineNumber);
    }
    else if (check("Identifier")) return logical_operand();
    else if (check("IntegerNumber") || check("RealNumber")) return number();
    else if (check("LParen")) {
        advance();
        auto expr = arithmetic_expression();
        match("RParen");
        return expr;
    }
    else {
        error("Expected factor");
        advance();
        return nullptr;
    }
}

std::unique_ptr<StatementNode> Parser::input_statement() {
    match("Input");
    auto target = logical_operand();
    match("Semicolon");
    return std::make_unique<InputNode>(std::move(target));
}

std::unique_ptr<StatementNode> Parser::output_statement() {
    match("Output");
    std::unique_ptr<ASTNode> content;
    if (check("Identifier")) content = logical_operand();
    else if (check("StringLiteral")) content = string_constant();
    else errorExpected("identifier or string");
    match("Semicolon");
    return std::make_unique<OutputNode>(std::move(content));
}

std::unique_ptr<StatementNode> Parser::loop_statement() {
    Token forToken = current(); // Çàïàì'ÿòîâóºìî ğÿäîê 'For'
    match("For");
    auto iter = identifier_node();
    match("Assignment");
    std::unique_ptr<ExpressionNode> start;
    if (check("Identifier")) start = identifier_node();
    else if (check("IntegerNumber")) start = integer();
    else errorExpected("id or int");
    match("To");
    std::unique_ptr<ExpressionNode> end;
    if (check("Identifier")) end = identifier_node();
    else if (check("IntegerNumber")) end = integer();
    else errorExpected("id or int");
    auto body = std::make_unique<BlockNode>();
    while (!isAtEnd() && !check("Next")) {
        auto s = statement();
        if (s) body->statements.push_back(std::move(s));
    }
    match("Next");
    if (check("Identifier")) advance();
    match("Semicolon");
    // ÏÅĞÅÄÀªÌÎ forToken.lineNumber
    return std::make_unique<ForNode>(std::move(iter), std::move(start), std::move(end), std::move(body), forToken.lineNumber);
}

std::unique_ptr<StatementNode> Parser::conditional_statement() {
    Token ifToken = current(); // Çàïàì'ÿòîâóºìî ğÿäîê 'If'
    match("If");
    auto cond = logical_expression();
    auto stmt = unconditional_statement();
    // ÏÅĞÅÄÀªÌÎ ifToken.lineNumber
    return std::make_unique<IfNode>(std::move(cond), std::move(stmt), ifToken.lineNumber);
}

std::unique_ptr<StatementNode> Parser::unconditional_statement() {
    match("Goto");
    Token id = identifier_token();
    match("Semicolon");
    return std::make_unique<GotoNode>(id.tokenName);
}

std::unique_ptr<StatementNode> Parser::label_statement() {
    Token labelToken = identifier_token(false);
    match("Colon");
    declareSymbol(labelToken, "label", 0, true);
    return std::make_unique<LabelNode>(labelToken.tokenName);
}

std::unique_ptr<ExpressionNode> Parser::logical_expression() {
    auto node = expression1();
    while (check("Or")) {
        Token opToken = current();
        std::string op = "Or";
        advance();
        auto right = expression1();
        // ÏÅĞÅÄÀªÌÎ opToken.lineNumber
        node = std::make_unique<BinaryOpNode>(std::move(node), op, std::move(right), opToken.lineNumber);
    }
    return node;
}

std::unique_ptr<ExpressionNode> Parser::expression1() {
    auto node = comparison();
    while (check("And")) {
        Token opToken = current();
        std::string op = "And";
        advance();
        auto right = comparison();
        // ÏÅĞÅÄÀªÌÎ opToken.lineNumber
        node = std::make_unique<BinaryOpNode>(std::move(node), op, std::move(right), opToken.lineNumber);
    }
    return node;
}

std::unique_ptr<ExpressionNode> Parser::comparison() {
    if (check("Not")) {
        Token opToken = current();
        advance();
        match("LParen");
        auto expr = logical_expression();
        match("RParen");
        return std::make_unique<UnaryOpNode>("!", std::move(expr), opToken.lineNumber);
    }
    if (check("LParen")) {
        advance();
        auto expr = logical_expression();
        match("RParen");
        return expr;
    }
    size_t savedIndex = currentTokenIndex;
    bool foundCompOp = false;
    int parenDepth = 0;
    for (size_t i = currentTokenIndex; i < tokens.size(); ++i) {
        if (tokens[i].tokenType == "LParen" || tokens[i].tokenType == "LSquare") parenDepth++;
        else if (tokens[i].tokenType == "RParen" || tokens[i].tokenType == "RSquare") { parenDepth--; if (parenDepth < 0) break; }
        else if (parenDepth == 0) {
            if (tokens[i].tokenType == "Semicolon" || tokens[i].tokenType == "Or" || tokens[i].tokenType == "And" || tokens[i].tokenType == "Goto" || tokens[i].tokenType == "Next") break;
            if (tokens[i].tokenType == "Equal" || tokens[i].tokenType == "NotEqual" || tokens[i].tokenType == "LessThan" || tokens[i].tokenType == "GreaterThan") { foundCompOp = true; break; }
        }
    }
    if (foundCompOp) {
        std::unique_ptr<ExpressionNode> left;
        if (check("LogicalLiteral")) left = boolean_operand();
        else left = arithmetic_expression();
        return comparison_operation(std::move(left));
    }
    else {
        return boolean_operand();
    }
}

std::unique_ptr<ExpressionNode> Parser::comparison_operation(std::unique_ptr<ExpressionNode> left) {
    Token opToken = current(); // Çàïàì'ÿòîâóºìî îïåğàòîğ ïîğ³âíÿííÿ
    std::string op = less_greater();
    std::unique_ptr<ExpressionNode> right;
    if (check("LogicalLiteral")) right = boolean_operand();
    else right = arithmetic_expression();
    // ÏÅĞÅÄÀªÌÎ opToken.lineNumber
    return std::make_unique<BinaryOpNode>(std::move(left), op, std::move(right), opToken.lineNumber);
}

std::string Parser::less_greater() {
    std::string op = current().tokenType;
    if (checkComparisonOperator()) {
        advance();
        return op;
    }
    error("Expected comp op");
    advance();
    return "??";
}

std::unique_ptr<ExpressionNode> Parser::boolean_operand() {
    if (check("LogicalLiteral")) return boolean_literal();
    return logical_operand();
}

std::unique_ptr<LiteralNode> Parser::boolean_literal() {
    Token t = current();
    std::string val = t.tokenName;
    match("LogicalLiteral");
    return std::make_unique<LiteralNode>(val, "Boolean", t.lineNumber);
}

std::unique_ptr<LiteralNode> Parser::number() {
    if (check("IntegerNumber")) return integer();
    if (check("RealNumber")) return real_number();
    advance(); return nullptr;
}

std::unique_ptr<LiteralNode> Parser::integer() {
    Token t = current();
    std::string val = t.tokenName;
    match("IntegerNumber");
    return std::make_unique<LiteralNode>(val, "Integer", t.lineNumber);
}

std::unique_ptr<LiteralNode> Parser::real_number() {
    Token t = current();
    std::string val = t.tokenName;
    match("RealNumber");
    return std::make_unique<LiteralNode>(val, "Real", t.lineNumber);
}

std::unique_ptr<LiteralNode> Parser::string_constant() {
    Token t = current();
    std::string val = t.tokenName;
    match("StringLiteral");
    return std::make_unique<LiteralNode>(val, "String", t.lineNumber);
}