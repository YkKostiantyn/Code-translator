#include "LexicalAnalyzer.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <limits>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <fstream> // Для запису у файл

namespace {
    bool isLatinLetter(char ch) {
        return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
    }

    bool isIdentifierStart(char ch) {
        return isLatinLetter(ch) || ch == '_';
    }

    bool isIdentifierChar(char ch) {
        return isLatinLetter(ch) || std::isdigit(static_cast<unsigned char>(ch)) || ch == '_';
    }
}

void LexicalAnalyzer::analyze(const std::string& filename) {
    resetState();

    inputFile.open(filename);
    if (!inputFile.is_open()) {
        std::cerr << "Error opening file: " << filename << std::endl;
        return;
    }

    while (getNextChar()) {
        if (std::isspace(static_cast<unsigned char>(currentChar))) {
            if (currentChar == '\n') {
                ++currentLine;
            }
            continue;
        }

        if (currentChar == '?' && peekNextChar() == '?') {
            getNextChar();
            processComment();
            continue;
        }

        if (currentChar == '\"' || currentChar == '\'') {
            processLiteral();
            continue;
        }

        if (isIdentifierStart(currentChar)) {
            processIdentifierOrKeywordOrOperator();
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(currentChar)) ||
            (currentChar == '-' && std::isdigit(static_cast<unsigned char>(peekNextChar())))) {
            processNumber();
            continue;
        }

        processOperatorOrDelimiter();
    }

    inputFile.close();
}

void LexicalAnalyzer::printTokenTable() const {
    if (tokens.empty()) {
        std::cout << "No tokens were found." << std::endl;
        return;
    }

    // Відкриваємо файл для запису
    std::ofstream tokenFile("lexemes.txt");
    if (!tokenFile.is_open()) {
        std::cerr << "Error: Could not create lexemes.txt" << std::endl;
    }

    const std::string headers[] = {
        "line number", "token", "value", "token code", "type of token"
    };

    constexpr std::size_t columnCount = sizeof(headers) / sizeof(headers[0]);

    std::size_t columnWidths[columnCount] = {
        headers[0].length(),
        headers[1].length(),
        headers[2].length(),
        headers[3].length(),
        headers[4].length()
    };

    auto tokenValue = [&](const Token& token) -> std::string {
        if (token.tokenType == "IntegerNumber" ||
            token.tokenType == "RealNumber" ||
            token.tokenType == "LogicalLiteral" ||
            token.tokenType == "CharLiteral") {
            return token.tokenName;
        }

        if (token.tokenType == "StringLiteral") {
            if (!token.tokenName.empty() && token.tokenName[0] == '@') {
                try {
                    int index = std::stoi(token.tokenName.substr(1));
                    if (index >= 0 && index < literals.size()) {
                        return "\"" + literals[index].value + "\"";
                    }
                }
                catch (...) {}
            }
            return token.tokenName;
        }

        return "0";
        };

    // Підрахунок ширини колонок
    for (const auto& token : tokens) {
        columnWidths[0] = std::max<std::size_t>(columnWidths[0], std::to_string(token.lineNumber).length());
        columnWidths[1] = std::max<std::size_t>(columnWidths[1], token.tokenName.length());

        std::string value = tokenValue(token);
        columnWidths[2] = std::max<std::size_t>(columnWidths[2], value.length());

        columnWidths[3] = std::max<std::size_t>(columnWidths[3], std::to_string(token.tokenCode).length());
        columnWidths[4] = std::max<std::size_t>(columnWidths[4], token.tokenType.length());
    }

    std::size_t totalWidth = 0;
    for (std::size_t width : columnWidths) {
        totalWidth += width + 3;
    }
    if (totalWidth > 0) totalWidth -= 1;

    // Лямбда для друку рядка у два потоки (консоль і файл)
    auto printLine = [&](const std::string& line) {
        std::cout << line << std::endl;
        if (tokenFile.is_open()) tokenFile << line << std::endl;
        };

    std::string separator = std::string(totalWidth, '-');

    printLine(separator);

    // Формуємо рядок заголовка
    std::ostringstream headerStream;
    headerStream << "| ";
    for (std::size_t i = 0; i < columnCount; ++i) {
        headerStream << std::left << std::setw(static_cast<int>(columnWidths[i])) << headers[i];
        if (i + 1 < columnCount) headerStream << " | ";
        else headerStream << " |";
    }
    printLine(headerStream.str());
    printLine(separator);

    for (const auto& token : tokens) {
        std::string value = tokenValue(token);

        std::ostringstream rowStream;
        rowStream << "| "
            << std::left << std::setw(static_cast<int>(columnWidths[0])) << token.lineNumber << " | "
            << std::setw(static_cast<int>(columnWidths[1])) << token.tokenName << " | "
            << std::setw(static_cast<int>(columnWidths[2])) << value << " | "
            << std::setw(static_cast<int>(columnWidths[3])) << token.tokenCode << " | "
            << std::setw(static_cast<int>(columnWidths[4])) << token.tokenType << " | ";

        printLine(rowStream.str());
    }

    if (tokenFile.is_open()) {
        tokenFile.close();
        std::cout << "\n[INFO] Token table saved to 'lexemes.txt'\n";
    }

    printLiteralsTable();
}

bool LexicalAnalyzer::getNextChar() {
    int next = inputFile.get();
    if (next == std::char_traits<char>::eof()) {
        currentChar = '\0';
        return false;
    }

    currentChar = static_cast<char>(next);
    return true;
}

char LexicalAnalyzer::peekNextChar() {
    int next = inputFile.peek();
    if (next == std::char_traits<char>::eof()) {
        return '\0';
    }

    return static_cast<char>(next);
}

void LexicalAnalyzer::processLiteral() {
    const char quoteChar = currentChar;
    const int literalStartLine = currentLine;
    std::string literalValue;

    // Читаємо символи доки не знайдемо закриваючу лапку.
    while (getNextChar()) {
        if (currentChar == quoteChar) {
            std::size_t literalIndex = literals.size();
            literals.push_back(LiteralEntry{ quoteChar, literalValue, literalStartLine });
            addToken("@" + std::to_string(literalIndex), 303, "StringLiteral", "LiteralOut");
            return;
        }

        if (currentChar == '\r') {
            continue;
        }

        if (currentChar == '\n') {
            ++currentLine;
            addToken(literalValue, 999, "Unknown", "LiteralOut");
            logError("String literal not closed (started at line " + std::to_string(literalStartLine) + ")");
            return;
        }

        literalValue.push_back(currentChar);
    }

    addToken(literalValue, 999, "Unknown", "LiteralOut");
    logError("String literal not closed before EOF (started at line " + std::to_string(literalStartLine) + ")");
}

void LexicalAnalyzer::processNumber() {
    std::string buffer;
    bool hasDecimalPoint = false;
    bool hasFractionDigits = false;

    // Обробляємо можливий унарний мінус перед числом.
    if (currentChar == '-') {
        buffer += currentChar;
        if (!getNextChar()) {
            addToken(buffer, 999, "Unknown", "NumberOut");
            logError("Dangling '-' is not a valid number");
            return;
        }
    }

    if (!std::isdigit(static_cast<unsigned char>(currentChar))) {
        buffer += currentChar;
        addToken(buffer, 999, "Unknown", "NumberOut");
        logError("Invalid number start near '" + buffer + "'");
        return;
    }

    buffer += currentChar;

    // Зчитуємо послідовність цифр цілої частини.
    while (std::isdigit(static_cast<unsigned char>(peekNextChar()))) {
        getNextChar();
        buffer += currentChar;
    }

    if (peekNextChar() == '.') {
        hasDecimalPoint = true;
        getNextChar();
        buffer += currentChar;

        // Фіксуємо дробову частину числа після крапки.
        while (std::isdigit(static_cast<unsigned char>(peekNextChar()))) {
            getNextChar();
            buffer += currentChar;
            hasFractionDigits = true;
        }

        if (!hasFractionDigits) {
            addToken(buffer, 999, "Unknown", "NumberOut");
            logError("Expected digit after decimal point in number '" + buffer + "'");
            return;
        }
    }

    if (hasDecimalPoint) {
        try {
            static_cast<void>(std::stof(buffer));
            addToken(buffer, 301, "RealNumber", "NumberOut");
        }
        catch (const std::exception&) {
            addToken(buffer, 999, "Unknown", "NumberOut");
            logError("Invalid real number '" + buffer + "'");
        }
        return;
    }

    try {
        long long value = std::stoll(buffer);
        if (value < std::numeric_limits<int64_t>::min() || value > std::numeric_limits<int64_t>::max()) {
            addToken(buffer, 999, "Unknown", "NumberOut");
            logError("Integer '" + buffer + "' is out of int64 range");
            return;
        }

        addToken(buffer, 300, "IntegerNumber", "NumberOut");
    }
    catch (const std::exception&) {
        addToken(buffer, 999, "Unknown", "NumberOut");
        logError("Invalid integer number '" + buffer + "'");
    }
}

void LexicalAnalyzer::processIdentifierOrKeywordOrOperator() {
    std::string buffer;
    buffer += currentChar;

    while (true) {
        char nextChar = peekNextChar();
        if (nextChar == '\0') {
            break;
        }

        if (!isIdentifierChar(nextChar)) {
            break;
        }

        getNextChar();
        buffer += currentChar;
    }

    auto keyword = keywords.find(buffer);
    if (keyword != keywords.end()) {
        addToken(buffer, keyword->second.first, keyword->second.second, "KeywordOut");
        return;
    }

    if (buffer == "True" || buffer == "False") {
        addToken(buffer, 302, "LogicalLiteral", "LiteralOut");
        return;
    }

    auto op = operators.find(buffer);
    if (op != operators.end()) {
        addToken(buffer, op->second.first, op->second.second, "OperatorOut");
        return;
    }

    auto isValidIdentifier = [&buffer]() -> bool {
        if (buffer.size() < 2) {
            return false;
        }

        if (buffer.front() != '_') {
            return false;
        }

        const std::string body = buffer.substr(1);
        if (body.empty() || body.length() > 6) {
            return false;
        }

        auto isLowerLatin = [](char ch) {
            return ch >= 'a' && ch <= 'z';
            };

        for (char ch : body) {
            if (!isLowerLatin(ch) && !std::isdigit(static_cast<unsigned char>(ch))) {
                return false;
            }
        }

        return true;
        };

    if (isValidIdentifier()) {
        addIdentifierToSymbolTable(buffer);
        addToken(buffer, 200, "Identifier", "IdentifierOut");
        return;
    }

    addToken(buffer, 999, "Unknown", "IdentifierOut");
    logError("Invalid identifier or keyword '" + buffer + "'");
}

void LexicalAnalyzer::processOperatorOrDelimiter() {
    std::string op(1, currentChar);

    char nextChar = peekNextChar();
    if (nextChar != '\0') {
        // Перевіряємо, чи утворюється двосимвольний оператор або роздільник.
        std::string twoCharCandidate = op + nextChar;
        auto twoCharOperator = operators.find(twoCharCandidate);
        auto twoCharDelimiter = delimiters.find(twoCharCandidate);
        if (twoCharOperator != operators.end() || twoCharDelimiter != delimiters.end()) {
            getNextChar();
            op = twoCharCandidate;
        }
    }

    auto opInfo = operators.find(op);
    if (opInfo != operators.end()) {
        addToken(op, opInfo->second.first, opInfo->second.second, "OperatorOut");
        return;
    }

    auto delimInfo = delimiters.find(op);
    if (delimInfo != delimiters.end()) {
        addToken(op, delimInfo->second.first, delimInfo->second.second, "DelimiterOut");
        return;
    }

    addToken(op, 999, "Unknown", "DelimiterOut");
    logError("Unknown operator or delimiter '" + op + "'");
}

void LexicalAnalyzer::processComment() {
    // Рядковий коментар ?? – пропускаємо до кінця рядка
    while (getNextChar()) {
        if (currentChar == '\r') {
            continue;
        }

        if (currentChar == '\n') {
            ++currentLine;
            return;
        }
    }
    // Коментар закінчився разом з файлом - це нормально для рядкового коментаря
}

void LexicalAnalyzer::addToken(const std::string& tokenName, int code, const std::string& type, const std::string& tokenOut) {
    tokens.push_back(Token{ tokenName, currentLine, code, type, tokenOut });
}

void LexicalAnalyzer::printLiteralsTable() const {
    if (literals.empty()) {
        return;
    }

    std::size_t indexWidth = std::string("Index").length();
    /*std::size_t quoteWidth = std::string("Quote").length();*/
    std::size_t literalWidth = std::string("Literal").length();
    std::size_t lineWidth = std::string("Line").length();

    for (std::size_t i = 0; i < literals.size(); ++i) {
        indexWidth = std::max<std::size_t>(indexWidth, ("@" + std::to_string(i)).length());
        literalWidth = std::max<std::size_t>(literalWidth, literals[i].value.length());
        /*quoteWidth = std::max<std::size_t>(quoteWidth, std::string(1, literals[i].quote).length());*/
        lineWidth = std::max<std::size_t>(lineWidth, std::to_string(literals[i].line).length());
    }

    std::size_t totalWidth = indexWidth /*+ quoteWidth*/ + literalWidth + lineWidth + 10;

    std::cout << "\nLiterals Table:\n";
    std::cout << std::string(totalWidth, '-') << std::endl;
    std::cout << std::left
        << std::setw(static_cast<int>(indexWidth)) << "Index" << " | "
        /*<< std::setw(static_cast<int>(quoteWidth)) << "Quote" << " | "*/
        << std::setw(static_cast<int>(literalWidth)) << "Literal" << " | "
        << std::setw(static_cast<int>(lineWidth)) << "Line" << std::endl;
    std::cout << std::string(totalWidth, '-') << std::endl;

    for (std::size_t i = 0; i < literals.size(); ++i) {
        const auto& literal = literals[i];
        std::cout << std::left
            << std::setw(static_cast<int>(indexWidth)) << ("@" + std::to_string(i)) << " | "
            /*<< std::setw(static_cast<int>(quoteWidth)) << std::string(1, literal.quote) << " | "*/
            << std::setw(static_cast<int>(literalWidth)) << literal.value << " | "
            << std::setw(static_cast<int>(lineWidth)) << literal.line
            << std::endl;
    }

    std::cout << std::string(totalWidth, '-') << std::endl;
    std::cout << "\n Identifier Table: \n";
}

void LexicalAnalyzer::printSymbolTable() const {
    if (symbolTable.empty()) {
        std::cout << "\nSymbol Table is empty (no identifiers found)." << std::endl;
        return;
    }

    std::size_t nameWidth = std::string("Name").length();
    std::size_t typeWidth = std::string("Type").length();
    std::size_t sizeWidth = std::string("Size").length();
    std::size_t declWidth = std::string("DeclLine").length();
    /*std::size_t usageWidth = std::string("UsageLines").length();*/

    auto usageToString = [](const SymbolTableItem& item) {
        if (item.linesOfUsage.empty()) {
            return std::string("-");
        }

        std::ostringstream oss;
        for (std::size_t i = 0; i < item.linesOfUsage.size(); ++i) {
            if (i != 0) {
                oss << ", ";
            }
            oss << item.linesOfUsage[i];
        }
        return oss.str();
        };

    for (const auto& item : symbolTable) {
        const std::string usageText = usageToString(item);
        nameWidth = std::max<std::size_t>(nameWidth, item.name.length());
        typeWidth = std::max<std::size_t>(typeWidth, item.type.empty() ? static_cast<std::size_t>(1) : item.type.length());
        sizeWidth = std::max<std::size_t>(sizeWidth, item.size == 0 ? static_cast<std::size_t>(1) : std::to_string(item.size).length());
        declWidth = std::max<std::size_t>(declWidth, item.lineOfDeclaration < 0 ? static_cast<std::size_t>(1) : std::to_string(item.lineOfDeclaration).length());
        /*usageWidth = std::max<std::size_t>(usageWidth, usageText.length());*/
    }

    std::size_t totalWidth = nameWidth + typeWidth + sizeWidth + declWidth /*+ usageWidth*/ + 12;

    std::cout << "\nSymbol Table:\n";
    std::cout << std::string(totalWidth, '-') << std::endl;
    std::cout << std::left
        << std::setw(static_cast<int>(nameWidth)) << "Name" << " | "
        << std::setw(static_cast<int>(typeWidth)) << "Type" << " | "
        << std::setw(static_cast<int>(sizeWidth)) << "Size" << " | "
        << std::setw(static_cast<int>(declWidth)) << "DeclLine" << " | ";
    /*std::cout << std::endl;*/
        /*<< std::setw(static_cast<int>(usageWidth)) << "UsageLines" << std::endl;*/
    /*std::cout << std::string(totalWidth, '-') << std::endl;*/

    for (const auto& item : symbolTable) {
        std::string type = item.type.empty() ? "-" : item.type;
        std::string size = item.size == 0 ? "-" : std::to_string(item.size);
        std::string declLine = item.lineOfDeclaration < 0 ? "-" : std::to_string(item.lineOfDeclaration);
        std::string usage = usageToString(item);

        std::cout << std::left
            << std::setw(static_cast<int>(nameWidth)) << item.name << " | "
            << std::setw(static_cast<int>(typeWidth)) << type << " | "
            << std::setw(static_cast<int>(sizeWidth)) << size << " | "
            << std::setw(static_cast<int>(declWidth)) << declLine << " | ";
        /*<< std::setw(static_cast<int>(usageWidth)) << usage << std::endl;*/
    }

    std::cout << std::string(totalWidth, '-') << std::endl;
}

void LexicalAnalyzer::addIdentifierToSymbolTable(const std::string& identifier) {
    auto it = std::find_if(symbolTable.begin(), symbolTable.end(),
        [&identifier](const SymbolTableItem& item) {
            return item.name == identifier;
        });

    if (it != symbolTable.end()) {
        if (it->linesOfUsage.empty() || it->linesOfUsage.back() != currentLine) {
            it->linesOfUsage.push_back(currentLine);
        }
        return;
    }

    symbolTable.push_back(SymbolTableItem{ identifier, "", 0, currentLine, { currentLine } });
}

void LexicalAnalyzer::printErrors() const {
    for (const auto& err : errors) {
        std::cerr << err << std::endl;
    }
}

void LexicalAnalyzer::logError(const std::string& message) {
    std::string errorMsg = "Lexical error at line " + std::to_string(currentLine) + ": " + message;
    errors.push_back(errorMsg);
}

void LexicalAnalyzer::resetState() {
    tokens.clear();
    literals.clear();
    symbolTable.clear();
    errors.clear();
    currentChar = '\0';
    currentLine = 1;

    if (inputFile.is_open()) {
        inputFile.close();
    }
}