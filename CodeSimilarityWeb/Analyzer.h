#pragma once
/*
 * Analyzer.h
 * Frequency analysis of C++ source files and similarity computation.
 *
 * Basic requirement  : keyword frequency vectors X1, X2 and the relative
 *                      distance  s = sqrt( sum (x1_i - x2_i)^2 ).
 * Advanced requirement: user-identifier hash tables, identifier distance
 *                      s_id, and a combined weighted score.
 *
 * Three distance families are provided:
 *   *Euclidean – raw  sqrt(sum (a_i - b_i)^2)   (assignment formula)
 *   *Cosine    – normalized  sqrt(2 - 2*cos)    (scale-invariant)
 *   *Shape     – structural profile (identifier count, nesting, etc.)
 */
#include "HashTable.h"
#include <filesystem>
#include <string>
#include <vector>

// ---- Per-file analysis result -------------------------------------------
struct AnalysisResult {
    std::string filename;

    // Keywords: parallel arrays, order = Tokenizer::allKeywords()
    std::vector<std::string> keywords;
    std::vector<int>         kwFreq;          // vector X

    // User-defined identifiers
    HashTable                identTable;      // identifier -> count
    std::vector<std::string> identKeys;       // sorted, deterministic

    // Structural features
    int    totalTokens   = 0;   // emitted tokens, including numbers and braces
    int    totalIdents   = 0;   // total identifier occurrences
    int    maxDepth      = 0;   // max brace nesting depth
    double avgIdentLen   = 0.0; // avg identifier length (naming style)

    bool valid = false;                       // false => file could not be read
};

// ---- Analyzer -----------------------------------------------------------
class Analyzer {
public:
    // Analyze one source file (keywords + identifiers + structure).
    static AnalysisResult analyzeFile(const std::filesystem::path& filepath);

    // ---- Keyword metrics (index-aligned vectors) ----
    static double keywordEuclidean(const AnalysisResult& a, const AnalysisResult& b);
    static double keywordCosine   (const AnalysisResult& a, const AnalysisResult& b);

    // ---- Identifier metrics (union of both files' identifier sets) ----
    static double identifierEuclidean(const AnalysisResult& a, const AnalysisResult& b);
    static double identifierCosine   (const AnalysisResult& a, const AnalysisResult& b);

    // ---- Structural profile distance ----
    // Compares total tokens, unique identifiers, nesting depth, avg name length.
    static double shapeDistance(const AnalysisResult& a, const AnalysisResult& b);

    // ---- Combined score on the normalized [0,1] scale ----
    // Weights: keywords dominate (language structure), shape secondary,
    // identifiers tertiary (names change under renaming).
    static double combinedScore(const AnalysisResult& a, const AnalysisResult& b,
                                double kwWeight = 0.60,
                                double shapeWeight = 0.30,
                                double idWeight = 0.10);

    // Human-readable report.
    static void printReport(const AnalysisResult& a, const AnalysisResult& b);
    static void printJsonReport(const AnalysisResult& a, const AnalysisResult& b);

private:
    static const char* verdict(const AnalysisResult& a, const AnalysisResult& b, double combined);
    // Union of identifier keys from both files (sorted).
    static std::vector<std::string> unionIdentKeys(const AnalysisResult& a,
                                                    const AnalysisResult& b);
};
