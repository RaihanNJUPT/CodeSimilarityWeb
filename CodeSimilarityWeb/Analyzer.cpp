/*
 * Analyzer.cpp
 * Frequency analysis + similarity computation.
 *
 * Distance families
 * -----------------
 *   Euclidean :  s = sqrt( sum (x1_i - x2_i)^2 )        (assignment formula)
 *   Cosine    :  s = sqrt( 2 - 2*cos(theta) )           (scale-invariant)
 *
 * The cosine variant is used for the combined score because identifier
 * frequencies vary wildly in magnitude between programs; raw Euclidean
 * would let a long file dominate purely by size.
 */
#include "Analyzer.h"
#include "Tokenizer.h"
#include <cmath>
#include <algorithm>
#include <iostream>
#include <iomanip>
#include <sstream>

// ---- analyzeFile ----------------------------------------------------------
AnalysisResult Analyzer::analyzeFile(const std::filesystem::path& filepath) {
    AnalysisResult res;
    res.filename = filepath.string();

    auto source = Tokenizer::readFile(filepath);
    if (!source) {
        std::cerr << "[Error] Cannot read: " << res.filename << "\n";
        return res;
    }
    res.valid = true;

    // --- Keyword hash table:  keyword -> occurrence count -----------------
    res.keywords = Tokenizer::allKeywords();
    HashTable keywordCounts(64);
    for (const auto& kw : res.keywords) keywordCounts.insert(kw);

    // --- Tokenize -----------------------------------------------------------
    auto tokens = Tokenizer::tokenize(*source);

    int depth = 0;
    double identLenSum = 0.0;
    int identCount = 0;

    for (const auto& tok : tokens) {
        switch (tok.type) {
            case Tokenizer::TokenType::KEYWORD:
                keywordCounts.increment(tok.value);
                break;
            case Tokenizer::TokenType::IDENTIFIER:
                res.identTable.increment(tok.value);
                identLenSum += static_cast<double>(tok.value.size());
                ++identCount;
                break;
            case Tokenizer::TokenType::OPEN_BRACE:
                ++depth;
                if (depth > res.maxDepth) res.maxDepth = depth;
                break;
            case Tokenizer::TokenType::CLOSE_BRACE:
                if (depth > 0) --depth;
                break;
            case Tokenizer::TokenType::OTHER:
                break;
        }
    }

    // Structural features
    res.totalTokens = static_cast<int>(tokens.size());
    res.totalIdents = identCount;
    res.avgIdentLen = (identCount > 0) ? identLenSum / identCount : 0.0;

    // Materialize keyword vector X in allKeywords() order.
    res.kwFreq.assign(res.keywords.size(), 0);
    for (size_t i = 0; i < res.keywords.size(); ++i)
        res.kwFreq[i] = keywordCounts.get(res.keywords[i]);

    // Deterministic identifier order for reporting.
    res.identKeys = res.identTable.keys();
    std::sort(res.identKeys.begin(), res.identKeys.end());

    return res;
}

static double cosineDistance(double dot, double na, double nb) {
    if (dot == na && na == nb) return 0.0;
    if (na == 0.0 || nb == 0.0) return std::sqrt(2.0);
    double similarity = std::clamp(dot / (std::sqrt(na) * std::sqrt(nb)), 0.0, 1.0);
    return std::sqrt(2.0 - 2.0 * similarity);
}

// ---- Keyword distances -----------------------------------------------------
double Analyzer::keywordEuclidean(const AnalysisResult& a, const AnalysisResult& b) {
    double sum = 0.0;
    size_t n = std::min(a.kwFreq.size(), b.kwFreq.size());
    for (size_t i = 0; i < n; ++i) {
        double d = static_cast<double>(a.kwFreq[i]) - static_cast<double>(b.kwFreq[i]);
        sum += d * d;
    }
    return std::sqrt(sum);
}

double Analyzer::keywordCosine(const AnalysisResult& a, const AnalysisResult& b) {
    double dot = 0.0, na = 0.0, nb = 0.0;
    size_t n = std::min(a.kwFreq.size(), b.kwFreq.size());
    for (size_t i = 0; i < n; ++i) {
        double x = static_cast<double>(a.kwFreq[i]);
        double y = static_cast<double>(b.kwFreq[i]);
        dot += x * y;  na += x * x;  nb += y * y;
    }
    return cosineDistance(dot, na, nb);
}

// ---- Identifier distances --------------------------------------------------
std::vector<std::string> Analyzer::unionIdentKeys(const AnalysisResult& a,
                                                    const AnalysisResult& b) {
    std::vector<std::string> all = a.identKeys;
    for (const auto& k : b.identKeys)
        if (!a.identTable.contains(k)) all.push_back(k);
    std::sort(all.begin(), all.end());
    return all;
}

double Analyzer::identifierEuclidean(const AnalysisResult& a, const AnalysisResult& b) {
    auto keys = unionIdentKeys(a, b);
    double sum = 0.0;
    for (const auto& k : keys) {
        double d = static_cast<double>(a.identTable.get(k))
                 - static_cast<double>(b.identTable.get(k));
        sum += d * d;
    }
    return std::sqrt(sum);
}

double Analyzer::identifierCosine(const AnalysisResult& a, const AnalysisResult& b) {
    auto keys = unionIdentKeys(a, b);
    double dot = 0.0, na = 0.0, nb = 0.0;
    for (const auto& k : keys) {
        double x = static_cast<double>(a.identTable.get(k));
        double y = static_cast<double>(b.identTable.get(k));
        dot += x * y;  na += x * x;  nb += y * y;
    }
    return cosineDistance(dot, na, nb);
}

// ---- Structural / shape distance ------------------------------------------
// Compares high-level structural features rather than specific names.
// Each feature is normalized to [0,1] before Euclidean combination.
double Analyzer::shapeDistance(const AnalysisResult& a, const AnalysisResult& b) {
    // Features: total tokens, unique identifiers, max depth, avg ident length.
    double fa[4] = {
        static_cast<double>(a.totalTokens),
        static_cast<double>(a.identTable.size()),
        static_cast<double>(a.maxDepth),
        a.avgIdentLen
    };
    double fb[4] = {
        static_cast<double>(b.totalTokens),
        static_cast<double>(b.identTable.size()),
        static_cast<double>(b.maxDepth),
        b.avgIdentLen
    };

    // Normalize each feature by the larger of the two values to get [0,1].
    double sum = 0.0;
    for (int i = 0; i < 4; ++i) {
        double mx = std::max(fa[i], fb[i]);
        double d  = (mx > 0.0) ? std::abs(fa[i] - fb[i]) / mx : 0.0;
        sum += d * d;
    }
    return std::sqrt(sum / 4.0);   // average over features, in [0,1]
}

// ---- Combined score --------------------------------------------------------
double Analyzer::combinedScore(const AnalysisResult& a, const AnalysisResult& b,
                                double kwWeight, double shapeWeight, double idWeight) {
    // Normalize cosine distances from [0, sqrt(2)] to [0,1] for fair weighting.
    double s_kw    = keywordCosine(a, b)    / std::sqrt(2.0);
    double s_id    = identifierCosine(a, b) / std::sqrt(2.0);
    double s_shape = shapeDistance(a, b);

    double total = kwWeight + shapeWeight + idWeight;
    return (kwWeight * s_kw + shapeWeight * s_shape + idWeight * s_id) / total;
}

// ---- Reporting -------------------------------------------------------------
static void sep(char c = '-', int w = 72) { std::cout << std::string(w, c) << "\n"; }

void Analyzer::printReport(const AnalysisResult& a, const AnalysisResult& b) {
    sep('=');
    std::cout << "  C++ SOURCE CODE SIMILARITY ANALYSIS\n";
    sep('=');
    std::cout << "  File 1 : " << a.filename << "\n";
    std::cout << "  File 2 : " << b.filename << "\n\n";

    // ============ [1] KEYWORDS ============
    sep();
    std::cout << "[1] KEYWORD FREQUENCY VECTORS  (X1, X2)\n";
    sep();
    std::cout << std::left
              << std::setw(18) << "Keyword"
              << std::setw(8)  << "X1"
              << std::setw(8)  << "X2"
              << std::setw(8)  << "|d|"
              << "\n";
    sep('-', 42);

    for (size_t i = 0; i < a.keywords.size(); ++i) {
        int v1 = a.kwFreq[i], v2 = b.kwFreq[i];
        std::cout << std::left
                  << std::setw(18) << a.keywords[i]
                  << std::setw(8)  << v1
                  << std::setw(8)  << v2
                  << std::setw(8)  << std::abs(v1 - v2)
                  << "\n";
    }

    auto vecStr = [](const std::vector<int>& v) {
        std::ostringstream ss; ss << "[";
        for (size_t i = 0; i < v.size(); ++i) {
            if (i) ss << ", ";
            ss << v[i];
        }
        ss << "]"; return ss.str();
    };
    std::cout << "\n  X1 = " << vecStr(a.kwFreq) << "\n";
    std::cout << "  X2 = " << vecStr(b.kwFreq) << "\n\n";

    double s_kw_e = keywordEuclidean(a, b);
    double s_kw_c = keywordCosine(a, b);
    std::cout << "  s_kw (Euclidean, assignment) = " << std::fixed << std::setprecision(4) << s_kw_e << "\n";
    std::cout << (s_kw_e == 0.0 ? "  Keyword frequencies match; this does not prove a source match.\n"
                               : "  Keyword frequencies differ; larger distances mean greater differences.\n");
    std::cout << "  s_kw (normalized cosine)     = " << std::fixed << std::setprecision(4) << s_kw_c << "\n";

    // ============ [2] IDENTIFIERS (advanced) ============
    sep();
    std::cout << "[2] USER-IDENTIFIER FREQUENCY COMPARISON\n";
    sep();

    auto allIdents = unionIdentKeys(a, b);
    if (allIdents.empty()) {
        std::cout << "  (no user identifiers found)\n";
    } else {
        std::cout << std::left
                  << std::setw(26) << "Identifier"
                  << std::setw(8)  << "File1"
                  << std::setw(8)  << "File2"
                  << std::setw(8)  << "|d|"
                  << "\n";
        sep('-', 50);
        int shown = 0, MAX = 50;
        for (const auto& k : allIdents) {
            int v1 = a.identTable.get(k), v2 = b.identTable.get(k);
            if (v1 == 0 && v2 == 0) continue;
            if (shown >= MAX) {
                std::cout << "  ... (" << (static_cast<int>(allIdents.size()) - MAX)
                          << " more omitted)\n";
                break;
            }
            std::cout << std::left
                      << std::setw(26) << k
                      << std::setw(8)  << v1
                      << std::setw(8)  << v2
                      << std::setw(8)  << std::abs(v1 - v2)
                      << "\n";
            ++shown;
        }
    }

    double s_id_e = identifierEuclidean(a, b);
    double s_id_c = identifierCosine(a, b);
    std::cout << "\n  Unique identifiers  File1=" << a.identTable.size()
              << "  File2=" << b.identTable.size()
              << "  union=" << allIdents.size() << "\n";
    std::cout << "  s_id (Euclidean)             = " << std::fixed << std::setprecision(4) << s_id_e << "\n";
    std::cout << "  s_id (normalized cosine)     = " << std::fixed << std::setprecision(4) << s_id_c << "\n";

    // ============ [3] STRUCTURAL PROFILE ============
    sep();
    std::cout << "[3] STRUCTURAL PROFILE (shape distance)\n";
    sep();
    std::cout << std::left
              << std::setw(22) << "Feature"
              << std::setw(12) << "File1"
              << std::setw(12) << "File2"
              << "\n";
    sep('-', 46);
    std::cout << std::left << std::setw(22) << "Total tokens"
              << std::setw(12) << a.totalTokens
              << std::setw(12) << b.totalTokens << "\n";
    std::cout << std::left << std::setw(22) << "Unique identifiers"
              << std::setw(12) << a.identTable.size()
              << std::setw(12) << b.identTable.size() << "\n";
    std::cout << std::left << std::setw(22) << "Max brace depth"
              << std::setw(12) << a.maxDepth
              << std::setw(12) << b.maxDepth << "\n";
    std::cout << std::left << std::setw(22) << "Avg identifier length"
              << std::setw(12) << std::fixed << std::setprecision(2) << a.avgIdentLen
              << std::setw(12) << b.avgIdentLen << "\n";

    double s_shape = shapeDistance(a, b);
    std::cout << "\n  s_shape = " << std::fixed << std::setprecision(4) << s_shape
              << "  (0 = matching measured features, 1 = maximally different)\n";

    // ============ [4] COMBINED ============
    sep();
    std::cout << "[4] COMBINED DISTANCE (0 = closest, 1 = farthest)\n";
    sep();
    double s_comb = combinedScore(a, b);
    double n_kw   = s_kw_c   / std::sqrt(2.0);
    double n_id   = s_id_c   / std::sqrt(2.0);
    std::cout << "  s_kw    (normalized) = " << std::fixed << std::setprecision(4) << n_kw    << "  weight 0.60\n";
    std::cout << "  s_shape             = " << std::fixed << std::setprecision(4) << s_shape << "  weight 0.30\n";
    std::cout << "  s_id    (normalized) = " << std::fixed << std::setprecision(4) << n_id    << "  weight 0.10\n";
    std::cout << "  s_comb (weighted)    = " << std::fixed << std::setprecision(4) << s_comb  << "\n\n";

    std::cout << "  VERDICT: " << verdict(a, b, s_comb) << "\n";
    sep('=');
    std::cout << "\n";
}

const char* Analyzer::verdict(const AnalysisResult& a, const AnalysisResult& b, double combined) {
    if (a.totalIdents == 0 && b.totalIdents == 0 &&
        std::none_of(a.kwFreq.begin(), a.kwFreq.end(), [](int count) { return count != 0; }) &&
        std::none_of(b.kwFreq.begin(), b.kwFreq.end(), [](int count) { return count != 0; })) {
        return "NO KEYWORD OR IDENTIFIER EVIDENCE";
    }
    if (combined < 0.05) return "CLOSEST FEATURE MATCH";
    if (combined < 0.20) return "VERY SIMILAR";
    if (combined < 0.40) return "SIMILAR";
    if (combined < 0.65) return "SOMEWHAT DIFFERENT";
    return "SIGNIFICANTLY DIFFERENT";
}

void Analyzer::printJsonReport(const AnalysisResult& a, const AnalysisResult& b) {
    double combined = combinedScore(a, b);
    std::cout << std::setprecision(15)
              << "{\"keywordDistance\":" << keywordEuclidean(a, b)
              << ",\"identifierDistance\":" << identifierEuclidean(a, b)
              << ",\"combinedDistance\":" << combined
              << ",\"verdict\":" << std::quoted(verdict(a, b, combined));

    auto printRow = [](const std::string& name, int first, int second) {
        std::cout << '[' << std::quoted(name) << ',' << first << ',' << second << ']';
    };
    std::cout << ",\"keywords\":[";
    for (size_t i = 0; i < a.keywords.size(); ++i) {
        if (i != 0) std::cout << ',';
        printRow(a.keywords[i], a.kwFreq[i], b.kwFreq[i]);
    }
    std::cout << "],\"identifiers\":[";
    auto names = unionIdentKeys(a, b);
    for (size_t i = 0; i < names.size(); ++i) {
        if (i != 0) std::cout << ',';
        printRow(names[i], a.identTable.get(names[i]), b.identTable.get(names[i]));
    }
    std::cout << "]}\n";
}
