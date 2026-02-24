#pragma once

#include <string>
#include <vector>
#include <memory>
#include <iostream>
#include <stdexcept>
#include "LexicalAnalyzer.h"

// --- Базовий клас ---
struct ASTNode {
    int line = 0; // Номер рядка для виводу помилок

    virtual ~ASTNode() = default;

    // Метод друку з префіксами для побудови дерева
    virtual void print(const std::string& prefix = "", bool isLast = true) const = 0;

    virtual void checkSemantic(const std::vector<SymbolTableItem>& table) const {}

protected:
    // Допоміжний метод для друку "голови" вузла
    void printHead(const std::string& prefix, bool isLast, const std::string& text) const {
        std::cout << prefix;
        std::cout << (isLast ? "L-- " : "|-- ");
        std::cout << text << "\n";
    }

    // Допоміжний метод для обчислення префікса дітей
    std::string getChildPrefix(const std::string& prefix, bool isLast) const {
        return prefix + (isLast ? "    " : "|   ");
    }
};

// --- Допоміжний клас для виводу терміналів ---
struct TerminalNode {
    static void print(const std::string& val, const std::string& prefix, bool isLast) {
        std::cout << prefix << (isLast ? "L-- " : "|-- ") << "'" << val << "'\n";
    }
};

struct ExpressionNode : ASTNode {
    virtual std::string checkType(const std::vector<SymbolTableItem>& table) const = 0;
};

struct StatementNode : ASTNode {};

// --- Вузли виразів ---

struct LiteralNode : ExpressionNode {
    std::string value;
    std::string type;

    LiteralNode(std::string v, std::string t, int l = 0) : value(std::move(v)), type(std::move(t)) {
        this->line = l;
    }

    void print(const std::string& prefix, bool isLast) const override {
        std::string nodeName = (type == "String") ? "<literal>" : ((type == "Boolean") ? "<boolean>" : "<number>");
        printHead(prefix, isLast, nodeName + " (" + value + ")");
    }

    std::string checkType(const std::vector<SymbolTableItem>& table) const override {
        if (type == "Integer") return "LongInt";
        return type;
    }
};

struct IdentifierNode : ExpressionNode {
    std::string name;
    std::unique_ptr<ExpressionNode> index;

    IdentifierNode(std::string n, int l, std::unique_ptr<ExpressionNode> idx = nullptr)
        : name(std::move(n)), index(std::move(idx)) {
        this->line = l;
    }

    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<identifier> (" + name + ")");
        if (index) {
            std::string childPrefix = getChildPrefix(prefix, isLast);
            TerminalNode::print("[", childPrefix, false);
            index->print(childPrefix, false);
            TerminalNode::print("]", childPrefix, true);
        }
    }

    std::string checkType(const std::vector<SymbolTableItem>& table) const override {
        // 1. Якщо це масив, перевіряємо індекс
        if (index) {
            std::string t = index->checkType(table);
            if (t != "LongInt" && t != "Integer") {
                throw std::runtime_error("Semantic Error (Line " + std::to_string(line) + "): Array index must be an integer");
            }
        }

        // 2. Шукаємо змінну в таблиці символів
        for (const auto& item : table) {
            if (item.name == name) {
                return item.type;
            }
        }

        throw std::runtime_error("Semantic Error (Line " + std::to_string(line) + "): Variable '" + name + "' not declared!");
    }
};

struct BinaryOpNode : ExpressionNode {
    std::unique_ptr<ExpressionNode> left;
    std::string op;
    std::unique_ptr<ExpressionNode> right;

    BinaryOpNode(std::unique_ptr<ExpressionNode> l, std::string o, std::unique_ptr<ExpressionNode> r, int lNum)
        : left(std::move(l)), op(std::move(o)), right(std::move(r)) {
        this->line = lNum;
    }

    void print(const std::string& prefix, bool isLast) const override {
        std::string displayOp = op;
        if (op == "Add") displayOp = "+";
        else if (op == "Sub") displayOp = "-";
        else if (op == "Multiply") displayOp = "*";
        else if (op == "Divide") displayOp = "/";
        else if (op == "DivideRemainder") displayOp = "%";
        else if (op == "Assignment") displayOp = "->";
        else if (op == "Equal") displayOp = "==";
        else if (op == "NotEqual") displayOp = "!=";
        else if (op == "GreaterThan") displayOp = ">";
        else if (op == "LessThan") displayOp = "<";
        else if (op == "And") displayOp = "&&";
        else if (op == "Or") displayOp = "||";

        std::string nodeName = "<operation>";
        if (displayOp == "==" || displayOp == "!=" || displayOp == ">" || displayOp == "<") {
            nodeName = "<comparison operation>";
        }

        printHead(prefix, isLast, nodeName + " (" + displayOp + ")");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        if (left) left->print(childPrefix, false);
        if (right) right->print(childPrefix, true);
    }

    std::string checkType(const std::vector<SymbolTableItem>& table) const override {
        std::string l = left->checkType(table);
        std::string r = right->checkType(table);

        if (op == "DivideRemainder" && (l != "LongInt" || r != "LongInt"))
            throw std::runtime_error("Semantic Error (Line " + std::to_string(line) + "): Mod requires integers");

        if (op == "Add" || op == "Sub" || op == "Multiply" || op == "Divide") {
            if (l == "Real" || r == "Real") return "Real";
            return "LongInt";
        }
        // Логічні операції повертають Boolean
        return "Boolean";
    }
};

struct UnaryOpNode : ExpressionNode {
    std::string op;
    std::unique_ptr<ExpressionNode> operand;

    UnaryOpNode(std::string o, std::unique_ptr<ExpressionNode> e, int lNum)
        : op(std::move(o)), operand(std::move(e)) {
        this->line = lNum;
    }

    void print(const std::string& prefix, bool isLast) const override {
        std::string displayOp = (op == "!" || op == "Not") ? "NOT" : op;
        printHead(prefix, isLast, "<unary operation> ('" + displayOp + "')");
        if (operand) {
            operand->print(getChildPrefix(prefix, isLast), true);
        }
    }

    std::string checkType(const std::vector<SymbolTableItem>& table) const override {
        return operand->checkType(table);
    }
};

// --- Вузли операторів ---

struct VarDeclNode : ASTNode {
    std::string type;
    std::vector<std::string> names;
    std::vector<int> sizes;

    VarDeclNode(std::string t) : type(std::move(t)) {}

    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<variable declaration> (" + type + ")");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        TerminalNode::print(type, childPrefix, false);
        for (size_t i = 0; i < names.size(); ++i) {
            // Для візуалізації тимчасово створюємо IdentifierNode з фейковим рядком 0
            IdentifierNode id(names[i], 0);
            bool isLastInList = (i == names.size() - 1);
            if (sizes[i] > 0) {
                id.print(childPrefix, false);
                TerminalNode::print("[", childPrefix, false);
                LiteralNode(std::to_string(sizes[i]), "Integer").print(childPrefix, false);
                TerminalNode::print("]", childPrefix, !isLastInList);
            }
            else {
                id.print(childPrefix, !isLastInList);
            }
            if (!isLastInList) TerminalNode::print(",", childPrefix, false);
        }
        TerminalNode::print(";", childPrefix, true);
    }
};

struct AssignmentNode : StatementNode {
    std::unique_ptr<IdentifierNode> target;
    std::unique_ptr<ExpressionNode> expression;

    AssignmentNode(std::unique_ptr<IdentifierNode> t, std::unique_ptr<ExpressionNode> e, int l)
        : target(std::move(t)), expression(std::move(e)) {
        this->line = l;
    }

    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<assignment>");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        target->print(childPrefix, false);
        TerminalNode::print("->", childPrefix, false);
        expression->print(childPrefix, false);
        TerminalNode::print(";", childPrefix, true);
    }

    void checkSemantic(const std::vector<SymbolTableItem>& table) const override {
        std::string t = target->checkType(table);
        std::string e = expression->checkType(table);
        if (t == "Real" && e == "LongInt") return;
        if (t != e) throw std::runtime_error("Semantic Error (Line " + std::to_string(line) + "): Type mismatch: " + t + " <- " + e);
    }
};

struct InputNode : StatementNode {
    std::unique_ptr<IdentifierNode> target;
    InputNode(std::unique_ptr<IdentifierNode> t) : target(std::move(t)) {}

    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<input>");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        TerminalNode::print("Scan", childPrefix, false);
        target->print(childPrefix, false);
        TerminalNode::print(";", childPrefix, true);
    }

    void checkSemantic(const std::vector<SymbolTableItem>& table) const override { target->checkType(table); }
};

struct OutputNode : StatementNode {
    std::unique_ptr<ASTNode> expression;
    OutputNode(std::unique_ptr<ASTNode> e) : expression(std::move(e)) {}

    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<output>");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        TerminalNode::print("Print", childPrefix, false);
        if (auto exp = dynamic_cast<const ExpressionNode*>(expression.get()))
            exp->print(childPrefix, false);
        else if (auto lit = dynamic_cast<const LiteralNode*>(expression.get()))
            lit->print(childPrefix, false);
        TerminalNode::print(";", childPrefix, true);
    }

    void checkSemantic(const std::vector<SymbolTableItem>& table) const override {
        if (auto e = dynamic_cast<const ExpressionNode*>(expression.get())) e->checkType(table);
    }
};

struct GotoNode : StatementNode {
    std::string label;
    GotoNode(std::string l) : label(std::move(l)) {}
    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<goto>");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        TerminalNode::print("Goto", childPrefix, false);
        // Тут просто візуалізація
        IdentifierNode(label, 0).print(childPrefix, false);
        TerminalNode::print(";", childPrefix, true);
    }
};

struct LabelNode : StatementNode {
    std::string label;
    LabelNode(std::string l) : label(std::move(l)) {}
    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<label>");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        IdentifierNode(label, 0).print(childPrefix, false);
        TerminalNode::print(":", childPrefix, true);
    }
};

// Forward declaration
struct BlockNode;

struct IfNode : StatementNode {
    std::unique_ptr<ExpressionNode> condition;
    std::unique_ptr<StatementNode> thenBranch;

    IfNode(std::unique_ptr<ExpressionNode> c, std::unique_ptr<StatementNode> t, int l)
        : condition(std::move(c)), thenBranch(std::move(t)) {
        this->line = l;
    }

    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<conditional statement>");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        TerminalNode::print("If", childPrefix, false);
        condition->print(childPrefix, false);
        thenBranch->print(childPrefix, true);
    }

    void checkSemantic(const std::vector<SymbolTableItem>& table) const override {
        if (condition->checkType(table) != "Boolean")
            throw std::runtime_error("Semantic Error (Line " + std::to_string(line) + "): If condition must be Boolean");
        thenBranch->checkSemantic(table);
    }
};

struct BlockNode : StatementNode {
    std::vector<std::unique_ptr<StatementNode>> statements;

    void print(const std::string& prefix, bool isLast) const override {
        for (size_t i = 0; i < statements.size(); ++i) {
            bool isLastStmt = (i == statements.size() - 1);
            printHead(prefix, isLastStmt, "<statement>");
            std::string childPrefix = getChildPrefix(prefix, isLastStmt);
            statements[i]->print(childPrefix, true);
        }
    }

    void checkSemantic(const std::vector<SymbolTableItem>& table) const override {
        for (const auto& s : statements) s->checkSemantic(table);
    }
};

struct ForNode : StatementNode {
    std::unique_ptr<IdentifierNode> iterator;
    std::unique_ptr<ExpressionNode> start;
    std::unique_ptr<ExpressionNode> end;
    std::unique_ptr<BlockNode> body;

    ForNode(std::unique_ptr<IdentifierNode> i, std::unique_ptr<ExpressionNode> s, std::unique_ptr<ExpressionNode> e, std::unique_ptr<BlockNode> b, int l)
        : iterator(std::move(i)), start(std::move(s)), end(std::move(e)), body(std::move(b)) {
        this->line = l;
    }

    void print(const std::string& prefix, bool isLast) const override {
        printHead(prefix, isLast, "<loop>");
        std::string childPrefix = getChildPrefix(prefix, isLast);
        TerminalNode::print("For", childPrefix, false);
        iterator->print(childPrefix, false);
        TerminalNode::print("->", childPrefix, false);
        start->print(childPrefix, false);
        TerminalNode::print("To", childPrefix, false);
        end->print(childPrefix, false);
        TerminalNode::print("Do", childPrefix, false);
        printHead(childPrefix, true, "<compound statement>");
        std::string bodyPrefix = getChildPrefix(childPrefix, true);
        body->print(bodyPrefix, true);
    }

    void checkSemantic(const std::vector<SymbolTableItem>& table) const override {
        if (iterator->checkType(table) != "LongInt")
            throw std::runtime_error("Semantic Error (Line " + std::to_string(line) + "): Iterator must be integer");
        body->checkSemantic(table);
    }
};

struct ProgramNode : ASTNode {
    std::string name;
    std::vector<std::unique_ptr<VarDeclNode>> variables;
    std::unique_ptr<BlockNode> body;

    ProgramNode(std::string n) : name(std::move(n)) {}

    void print(const std::string& prefix = "", bool isLast = true) const override {
        printHead(prefix, isLast, "<program>");
        std::string childPrefix = getChildPrefix(prefix, isLast);

        TerminalNode::print("MainProgram", childPrefix, false);
        // Візуалізація імені
        IdentifierNode(name, 0).print(childPrefix, false);
        TerminalNode::print(";", childPrefix, false);
        TerminalNode::print("Start", childPrefix, false);
        TerminalNode::print("Data", childPrefix, false);

        if (!variables.empty()) {
            printHead(childPrefix, false, "<variable declarations>");
            std::string varPrefix = getChildPrefix(childPrefix, false);
            for (size_t i = 0; i < variables.size(); ++i) {
                variables[i]->print(varPrefix, i == variables.size() - 1);
            }
        }

        TerminalNode::print("Start", childPrefix, false);
        if (body) {
            body->print(childPrefix, false);
        }
        TerminalNode::print("End", childPrefix, true);
    }

    void checkSemantic(const std::vector<SymbolTableItem>& table) const override {
        if (body) body->checkSemantic(table);
    }
};