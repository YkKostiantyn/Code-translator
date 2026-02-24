#define _CRT_SECURE_NO_WARNINGS

#include "LexicalAnalyzer.h"
#include "Parser.h"
#include "CodeGenerator.h"

#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include <fstream>
#include <windows.h> // WinAPI

// --- Äîïîì³æíà ôóíêö³ÿ äëÿ çàïèñó ïîìèëîê ---
void logErrorsToFile(std::ofstream& file, const std::vector<std::string>& errors, const std::string& stage) {
    if (!file.is_open()) return;
    file << "=== Errors during " << stage << " ===\n";
    for (const auto& err : errors) {
        file << err << "\n";
    }
    file << "\n";
    file.flush();
}

// --- ÂÈÏĞÀÂËÅÍÀ ÔÓÍÊÖ²ß (ANSI âåğñ³ÿ) ---
void showAvailableFiles() {
    std::cout << "Available .y30 files:\n";
    std::cout << "------------------------\n";

    // 1. ÂÈÏĞÀÂËÅÍÍß: Âèêîğèñòîâóºìî ñòğóêòóğó ç ñóô³êñîì 'A'
    WIN32_FIND_DATAA findFileData;

    // 2. ÂÈÏĞÀÂËÅÍÍß: Âèêîğèñòîâóºìî ôóíêö³ş ç ñóô³êñîì 'A'
    HANDLE hFind = FindFirstFileA("*.y30", &findFileData);

    if (hFind == INVALID_HANDLE_VALUE) {
        std::cout << "  (No .y30 files found)\n";
    }
    else {
        do {
            if (!(findFileData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::cout << "  > " << findFileData.cFileName << "\n";
            }
            // 3. ÂÈÏĞÀÂËÅÍÍß: FindNextFileA
        } while (FindNextFileA(hFind, &findFileData) != 0);

        FindClose(hFind);
    }
    std::cout << "------------------------\n";
}

std::string selectFile() {
    std::string filename;
    while (true) {
        std::cout << "\n=== Compiler Interface ===\n";
        showAvailableFiles();

        std::cout << "Enter source file name (e.g. program.y30) or '0' to exit:\n";
        std::cout << "> ";

        if (!(std::cin >> filename)) {
            std::cin.clear();
            std::cin.ignore(10000, '\n');
            continue;
        }
        if (filename == "0") exit(0);

        if (filename.length() < 4 || filename.substr(filename.length() - 4) != ".y30") {
            std::cout << "[Info] Adding .y30 extension...\n";
            filename += ".y30";
        }

        std::ifstream f(filename);
        if (f.good()) {
            f.close();
            return filename;
        }
        else {
            std::cout << "[Error] File '" << filename << "' not found. Try again.\n";
        }
    }
}

// --- Îñíîâíà ôóíêö³ÿ òğàíñëÿö³¿ ---
bool translateFile(const std::string& filename, const std::string& outCFile, bool isDebug) {
    std::streambuf* coutBackup = std::cout.rdbuf();
    std::ofstream voidStream;
    std::ofstream errFile;

    if (!isDebug) {
        errFile.open("errors.txt", std::ios::out | std::ios::trunc);
        if (!errFile.is_open()) {
            std::cerr << "[CRITICAL WARNING] Could not create 'errors.txt'. Check permissions.\n";
        }
        voidStream.open("nul");
        if (voidStream.is_open()) {
            std::cout.rdbuf(voidStream.rdbuf());
        }
    }

    // 1. ËÅÊÑÈ×ÍÈÉ ÀÍÀË²Ç
    LexicalAnalyzer analyzer;
    if (isDebug) {
        std::cout.rdbuf(coutBackup);
        std::cout << "\n[1/3] Lexical Analysis... ";
    }

    analyzer.analyze(filename);

    if (isDebug) analyzer.printTokenTable();

    if (analyzer.hasErrors()) {
        if (!isDebug) {
            std::cout.rdbuf(coutBackup);
            logErrorsToFile(errFile, analyzer.getErrors(), "Lexical Analysis");
            errFile.close();
        }
        std::cout << "FAILED (Lexical). See errors.txt\n";
        if (isDebug) analyzer.printErrors();
        return false;
    }
    if (isDebug) std::cout << "OK\n";


    // 2. ÑÈÍÒÀÊÑÈ×ÍÈÉ ÀÍÀË²Ç
    if (isDebug) std::cout << "[2/3] Syntax Analysis... ";

    Parser parser(analyzer.getTokens(), analyzer.getSymbolTable());
    auto astRoot = parser.parse();

    if (parser.hasErrors() || !astRoot) {
        if (!isDebug) {
            std::cout.rdbuf(coutBackup);
            logErrorsToFile(errFile, parser.getErrors(), "Syntax Analysis");
            errFile.close();
        }
        std::cout << "FAILED (Syntax). See errors.txt\n";
        if (isDebug) parser.printErrors();
        return false;
    }
    if (isDebug) std::cout << "OK\n";

    // --- ËÎÃ²ÊÀ ÇÁÅĞÅÆÅÍÍß ÔÀÉË²Â ÄËß ĞÅË²ÇÓ (ÊÍÎÏÊÀ 2) ---
    if (!isDebug) {
        // À) Çáåğåæåííÿ äåğåâà (AST) ó tree.txt
        std::ofstream treeFile("tree.txt");
        if (treeFile.is_open()) {
            std::cout.rdbuf(treeFile.rdbuf());
            std::cout << "--- Abstract Syntax Tree ---\n";
            if (astRoot) astRoot->print();
            std::cout << "\n----------------------------\n";
            std::cout.rdbuf(voidStream.rdbuf());
            treeFile.close();
        }

        // Á) Çáåğåæåííÿ ë³òåğàë³â ó literals.txt
        std::ofstream litFile("literals.txt");
        if (litFile.is_open()) {
            litFile << "=== Literals Table ===\n";
            const auto& literals = analyzer.getLiterals();
            int id = 0;
            for (const auto& lit : literals) {
                 litFile << "[" << id++ << "]: " << lit.value << "\n";
            }
            litFile.close();
        }
    }

    if (isDebug) {
        parser.printSymbolTable();
        std::cout << "\n--- Abstract Syntax Tree ---\n";
        astRoot->print();
        std::cout << "----------------------------\n";
    }

    // 3. ÑÅÌÀÍÒÈ×ÍÈÉ ÀÍÀË²Ç ÒÀ ÃÅÍÅĞÀÖ²ß
    if (isDebug) std::cout << "[3/3] Semantic Analysis & Code Gen... ";

    std::remove(outCFile.c_str());

    try {
        astRoot->checkSemantic(parser.getSymbolTable());

        CodeGenerator generator(outCFile, parser.getSymbolTable(), analyzer.getLiterals());
        generator.generate(astRoot.get());

        if (isDebug) {
            std::cout << "OK\n";
            std::cout << "-> Generated C code: " << outCFile << "\n";
        }
    }
    catch (const std::exception& e) {
        if (!isDebug) {
            std::cout.rdbuf(coutBackup);
            if (errFile.is_open()) {
                errFile << "=== Semantic Error ===\n" << e.what() << "\n";
                errFile.close();
            }
        }
        std::cout << "FAILED (Semantic). See errors.txt\n";
        if (isDebug) std::cerr << "Semantic Error: " << e.what() << "\n";
        return false;
    }

    if (!isDebug) {
        std::cout.rdbuf(coutBackup);
        if (errFile.is_open()) {
            errFile << "No errors found. Compilation successful.\n";
            errFile.close();
        }
    }

    return true;
}

bool compileC(const std::string& cFile, const std::string& exeFile) {
    std::cout << "Compiling C code (" << cFile << ") -> (" << exeFile << ")...\n";
    std::string cmd = "gcc " + cFile + " -o " + exeFile;
    int ret = std::system(cmd.c_str());
    if (ret == 0) {
        std::cout << "Compilation successful.\n";
        return true;
    }
    else {
        std::cout << "Compilation FAILED.\n";
        std::cout << "Make sure 'gcc' is installed and added to PATH.\n";
        return false;
    }
}

void runExe(const std::string& exeFile) {
    std::cout << "------------------------------------------\n";
    std::cout << "Running " << exeFile << "...\n";
    std::cout << "------------------------------------------\n";
    std::system(exeFile.c_str());
    std::cout << "\n------------------------------------------\n";
    std::cout << "Program finished.\n";
}

void processFile(const std::string& filename) {
    std::string baseName = filename.substr(0, filename.find_last_of("."));
    std::string cFile = baseName + ".c";
    std::string exeFile = baseName + ".exe";

    while (true) {
        std::cout << "\nFile selected: [" << filename << "]\n";
        std::cout << "--------------------------------------\n";
        std::cout << "  1. Translate\n";
        std::cout << "  2. Compile and Run\n";
        std::cout << "  3. <-- Change another file (Back)\n";
        std::cout << "  0. Exit\n";
        std::cout << "--------------------------------------\n";
        std::cout << "Action: ";

        int action;
        if (!(std::cin >> action)) {
            std::cin.clear();
            std::cin.ignore(10000, '\n');
            continue;
        }

        if (action == 0) exit(0);
        if (action == 3) return;

        system("cls");

        if (action == 1) {
            translateFile(filename, cFile, true);
            std::cout << "\nPress Enter to continue...";
            std::cin.ignore(); std::cin.get();
        }
        else if (action == 2) {
            FILE* f = fopen(cFile.c_str(), "r");
            if (f) fclose(f);

            if (!translateFile(filename, cFile, false)) {
                std::cout << "\n[ERROR] Translation failed. Check 'errors.txt'.\n";
                std::cout << "\nPress Enter to continue...";
                std::cin.ignore(); std::cin.get();
                continue;
            }

            if (compileC(cFile, exeFile)) {
                runExe(exeFile);
            }
            std::cout << "\nPress Enter to continue...";
            std::cin.ignore(); std::cin.get();
        }
    }
}

int main() {
    system("chcp 1251 > nul");
    while (true) {
        std::string file = selectFile();
        if (file.empty()) break;
        processFile(file);
    }
    return 0;
}