/*
 * main.cpp
 * C++ Source Code Similarity Analyzer  (Course Design I)
 *
 * Basic requirement:
 *   Builds a hash table of C++ keywords, counts occurrences in two source
 *   files, forms frequency vectors X1 and X2, and computes the relative
 *   distance  s_kw = sqrt( sum (x1_i - x2_i)^2 ).
 *
 * Advanced requirement:
 *   Also builds a user-identifier hash table for each file, compares
 *   identifier frequencies, and reports a combined weighted distance.
 *
 * Usage:
 *   CodeSimilarityWeb.exe                     interactive mode
 *   CodeSimilarityWeb.exe file1.cpp file2.cpp direct comparison
 *   CodeSimilarityWeb.exe --demo              bundled sample files
 */
#include "Analyzer.h"
#include "Tokenizer.h"
#include "HashTable.h"
#include <filesystem>
#include <iostream>
#include <string>

// ---- Helpers ----------------------------------------------------------
// Strip surrounding whitespace and quotes pasted by "Copy as path" on Windows.
static std::string cleanPath(std::string s) {
    auto b = s.find_first_not_of(" \t\r\n");
    auto e = s.find_last_not_of(" \t\r\n");
    if (b == std::string::npos) return "";
    if (e > b && s[b] == '"' && s[e] == '"') return s.substr(b + 1, e - b - 1);
    return s.substr(b, e - b + 1);
}

static bool runComparison(const std::filesystem::path& path1, const std::filesystem::path& path2,
                          bool json = false) {
    AnalysisResult a = Analyzer::analyzeFile(path1);
    AnalysisResult b = Analyzer::analyzeFile(path2);

    if (!a.valid || !b.valid) return false;
    if (json) Analyzer::printJsonReport(a, b);
    else Analyzer::printReport(a, b);
    return true;
}

// ---- Demo mode --------------------------------------------------------
// Sample basenames, shared by the source and build output directories.
static const char* DEMO_FILES[] = {
    "p1_sort_original.cpp",
    "p2_sort_renamed.cpp",
    "p3_linked_list.cpp",
    "p4_matrix.cpp",
};

static std::filesystem::path findSampleDirectory(const std::filesystem::path& executable) {
    namespace fs = std::filesystem;
    const fs::path candidates[] = {
        executable.parent_path() / "samples",
        "samples",
        fs::path("CodeSimilarityWeb") / "samples",
    };
    for (const auto& dir : candidates) {
        bool complete = true;
        for (auto name : DEMO_FILES) {
            std::error_code error;
            if (!fs::is_regular_file(dir / name, error)) {
                complete = false;
                break;
            }
        }
        if (complete) return dir;
    }
    return {};
}

static bool runDemo(const std::filesystem::path& executable) {
    auto dir = findSampleDirectory(executable);
    if (dir.empty()) {
        std::cerr << "[Error] Bundled demo files not found. Build the project or run from its source directory.\n";
        return false;
    }

    std::cout << "\n[DEMO] Comparing bundled sample programs...\n";
    const int pairs[][2] = {
        {0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}
    };
    bool success = true;
    for (const auto& pr : pairs) {
        auto first = dir / DEMO_FILES[pr[0]];
        auto second = dir / DEMO_FILES[pr[1]];
        std::cout << "\n### " << first.string() << "  vs  " << second.string() << "\n";
        if (!runComparison(first, second)) success = false;
    }
    return success;
}

// ---- Interactive mode -------------------------------------------------
static void interactiveLoop(const std::filesystem::path& executable) {
    std::cout << "\nCommands:\n"
              << "  <path1> then <path2>   compare two files\n"
              << "  demo                   run bundled sample comparisons\n"
              << "  hash                   print the keyword hash table\n"
              << "  quit                   exit\n\n";

    while (true) {
        std::cout << "File 1 (or command): ";
        std::string line;
        if (!std::getline(std::cin, line)) break;
        line = cleanPath(line);
        if (line.empty()) continue;

        if (line == "quit" || line == "exit") break;

        if (line == "demo") {
            runDemo(executable);
            continue;
        }

        if (line == "hash") {
            // Print the keyword hash table structure for educational view.
            HashTable kwTable;
            for (const auto& kw : Tokenizer::allKeywords()) kwTable.insert(kw);
            std::cout << "\nC++ keyword hash table:\n";
            kwTable.print();
            continue;
        }

        std::string path1 = line;
        std::cout << "File 2: ";
        std::string path2;
        if (!std::getline(std::cin, path2)) break;
        path2 = cleanPath(path2);
        if (path2.empty()) { std::cout << "Empty path, skipping.\n"; continue; }

        runComparison(path1, path2);
    }
    std::cout << "Bye.\n";
}

// ---- Entry point -------------------------------------------------------
int main(int argc, char* argv[]) {
    if (argc == 4 && std::string(argv[1]) == "--json")
        return runComparison(argv[2], argv[3], true) ? 0 : 1;

    std::cout << "=========================================================\n"
              << "   C++ Source Code Similarity Analyzer\n"
              << "   Hash-table based keyword & identifier frequency\n"
              << "=========================================================\n";

    // Direct comparison via command-line arguments.
    if (argc == 3 && std::string(argv[1]) != "--demo" && std::string(argv[1]) != "--json")
        return runComparison(argv[1], argv[2]) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--demo")
        return runDemo(argv[0]) ? 0 : 1;
    if (argc != 1) {
        std::cerr << "Usage: CodeSimilarityWeb.exe [--demo | [--json] file1.cpp file2.cpp]\n";
        return 2;
    }

    // Interactive REPL.
    interactiveLoop(argv[0]);
    return 0;
}
