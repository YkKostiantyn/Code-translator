#include "CodeGenerator.h"
#include <iostream>

CodeGenerator::CodeGenerator(const std::string& outputFilename,
    const std::vector<SymbolTableItem>& table,
    const std::vector<LiteralEntry>& lits)
    : symbolTable(table), literals(lits) {
    outFile.open(outputFilename);
    if (!outFile.is_open()) {
        std::cerr << "Error: Could not create output file: " << outputFilename << std::endl;
    }
}

CodeGenerator::~CodeGenerator() {
    if (outFile.is_open()) outFile.close();
}

void CodeGenerator::generate(const ASTNode* root) {
    if (!outFile.is_open()) return;
    generateNode(root);
}

// ѕеретворюЇмо ваш≥ типи у типи C
std::string CodeGenerator::getCType(const std::string& myType) {
    if (myType == "LongInt") return "long long";
    if (myType == "Real") return "double";
    if (myType == "Boolean") return "bool";
    return "int";
}

// ¬изначаЇмо формат (%lld, %lf) дл€ scanf/printf
std::string CodeGenerator::getFormatSpecifier(const std::string& varName) {
    for (const auto& item : symbolTable) {
        if (item.name == varName) {
            if (item.type == "LongInt") return "%lld";
            if (item.type == "Real") return "%lf";
            if (item.type == "Boolean") return "%d";
        }
    }
    return "%lld";
}

// ¬гадуЇмо тип виразу дл€ printf
std::string CodeGenerator::inferExpressionType(const ASTNode* node) {
    if (auto id = dynamic_cast<const IdentifierNode*>(node)) {
        for (const auto& item : symbolTable) if (item.name == id->name) return item.type;
    }
    if (auto lit = dynamic_cast<const LiteralNode*>(node)) {
        if (lit->type == "Integer") return "LongInt";
        return lit->type;
    }
    // ƒл€ складних вираз≥в спрощено повертаЇмо LongInt (можна покращити)
    return "LongInt";
}

void CodeGenerator::generateNode(const ASTNode* node) {
    if (!node) return;
    if (auto p = dynamic_cast<const ProgramNode*>(node)) { genProgram(p); return; }
    if (auto p = dynamic_cast<const VarDeclNode*>(node)) { genVarDecl(p); return; }
    if (auto p = dynamic_cast<const BlockNode*>(node)) { genBlock(p); return; }
    if (auto p = dynamic_cast<const AssignmentNode*>(node)) { genAssignment(p); return; }
    if (auto p = dynamic_cast<const InputNode*>(node)) { genInput(p); return; }
    if (auto p = dynamic_cast<const OutputNode*>(node)) { genOutput(p); return; }
    if (auto p = dynamic_cast<const IfNode*>(node)) { genIf(p); return; }
    if (auto p = dynamic_cast<const ForNode*>(node)) { genFor(p); return; }
    if (auto p = dynamic_cast<const GotoNode*>(node)) { genGoto(p); return; }
    if (auto p = dynamic_cast<const LabelNode*>(node)) { genLabel(p); return; }
    if (auto p = dynamic_cast<const ExpressionNode*>(node)) { genExpression(p); return; }
}

void CodeGenerator::genProgram(const ProgramNode* node) {
    outFile << "/* Generated C code for " << node->name << " */\n";
    outFile << "#include <stdio.h>\n";
    outFile << "#include <stdbool.h>\n\n";

    outFile << "int main() {\n";

    for (const auto& var : node->variables) generateNode(var.get());
    outFile << "\n";

    if (node->body) {
        for (const auto& stmt : node->body->statements) generateNode(stmt.get());
    }

    outFile << "\n    return 0;\n}\n";
}

void CodeGenerator::genVarDecl(const VarDeclNode* node) {
    outFile << "    " << getCType(node->type) << " ";
    for (size_t i = 0; i < node->names.size(); ++i) {
        outFile << node->names[i];
        if (node->sizes[i] > 0) outFile << "[" << node->sizes[i] << "]";
        if (i < node->names.size() - 1) outFile << ", ";
    }
    outFile << ";\n";
}

void CodeGenerator::genBlock(const BlockNode* node) {
    for (const auto& stmt : node->statements) generateNode(stmt.get());
}

void CodeGenerator::genAssignment(const AssignmentNode* node) {
    outFile << "    "; generateNode(node->target.get());
    outFile << " = "; generateNode(node->expression.get()); outFile << ";\n";
}

void CodeGenerator::genInput(const InputNode* node) {
    std::string fmt = getFormatSpecifier(node->target->name);
    outFile << "    scanf(\"" << fmt << "\", &";
    generateNode(node->target.get()); outFile << ");\n";
}

void CodeGenerator::genOutput(const OutputNode* node) {
    outFile << "    printf(";
    if (auto lit = dynamic_cast<const LiteralNode*>(node->expression.get())) {
        if (lit->type == "String") {
            // «ам≥на @0 на текст з таблиц≥ л≥терал≥в
            if (!lit->value.empty() && lit->value[0] == '@') {
                try {
                    int idx = std::stoi(lit->value.substr(1));
                    if (idx >= 0 && idx < literals.size()) outFile << "\"%s\\n\", \"" << literals[idx].value << "\"";
                    else outFile << "\"%s\\n\", \"UNKNOWN\"";
                }
                catch (...) { outFile << "\"%s\\n\", " << lit->value; }
            }
            else outFile << "\"%s\\n\", " << lit->value;
        }
        else if (lit->type == "Boolean") {
            outFile << "\"%s\\n\", " << (lit->value == "True" ? "true" : "false");
        }
        else {
            std::string fmt = (lit->type == "Real") ? "%g\\n" : "%lld\\n";
            outFile << "\"" << fmt << "\", " << lit->value;
        }
    }
    else if (auto id = dynamic_cast<const IdentifierNode*>(node->expression.get())) {
        std::string type = inferExpressionType(id);
        std::string fmt = (type == "Real") ? "%g\\n" : (type == "Boolean" ? "%d\\n" : "%lld\\n");
        outFile << "\"" << fmt << "\", "; generateNode(node->expression.get());
    }
    else {
        outFile << "\"%lld\\n\", "; generateNode(node->expression.get());
    }
    outFile << ");\n";
}

void CodeGenerator::genIf(const IfNode* node) {
    outFile << "    if ("; generateNode(node->condition.get()); outFile << ") {\n";
    generateNode(node->thenBranch.get()); outFile << "    }\n";
}

void CodeGenerator::genFor(const ForNode* node) {
    outFile << "    for ("; generateNode(node->iterator.get()); outFile << " = ";
    generateNode(node->start.get()); outFile << "; ";
    generateNode(node->iterator.get()); outFile << " <= ";
    generateNode(node->end.get()); outFile << "; ";
    generateNode(node->iterator.get()); outFile << "++) {\n";
    generateNode(node->body.get()); outFile << "    }\n";
}

void CodeGenerator::genGoto(const GotoNode* node) { outFile << "    goto " << node->label << ";\n"; }
void CodeGenerator::genLabel(const LabelNode* node) { outFile << node->label << ":\n"; }

void CodeGenerator::genExpression(const ExpressionNode* node) {
    if (auto p = dynamic_cast<const BinaryOpNode*>(node)) genBinaryOp(p);
    else if (auto p = dynamic_cast<const UnaryOpNode*>(node)) genUnaryOp(p);
    else if (auto p = dynamic_cast<const IdentifierNode*>(node)) genIdentifier(p);
    else if (auto p = dynamic_cast<const LiteralNode*>(node)) genLiteral(p);
}

void CodeGenerator::genBinaryOp(const BinaryOpNode* node) {
    outFile << "("; generateNode(node->left.get());
    std::string op = node->op;
    // “рансл€ц≥€ оператор≥в
    if (op == "Add") op = "+"; else if (op == "Sub") op = "-";
    else if (op == "Multiply") op = "*"; else if (op == "Divide") op = "/";
    else if (op == "DivideRemainder") op = "%"; else if (op == "Equal") op = "==";
    else if (op == "NotEqual") op = "!="; else if (op == "GreaterThan") op = ">";
    else if (op == "LessThan") op = "<"; else if (op == "And") op = "&&";
    else if (op == "Or") op = "||";
    // якщо парсер залишив лексичн≥ токени
    if (op == ">>") op = ">"; if (op == "<<") op = "<";

    outFile << " " << op << " "; generateNode(node->right.get()); outFile << ")";
}

void CodeGenerator::genUnaryOp(const UnaryOpNode* node) {
    outFile << "(";
    if (node->op == "Not" || node->op == "!") outFile << "!"; else outFile << node->op;
    generateNode(node->operand.get()); outFile << ")";
}

void CodeGenerator::genIdentifier(const IdentifierNode* node) {
    outFile << node->name;
    if (node->index) { outFile << "["; generateNode(node->index.get()); outFile << "]"; }
}

void CodeGenerator::genLiteral(const LiteralNode* node) {
    if (node->type == "Boolean") outFile << (node->value == "True" ? "true" : "false");
    else outFile << node->value;
}