#pragma once
#include "Video.h"
#include "Trie.h"
#include <ctime>
#include <map>
#include <string>
namespace mfe
{
    // Captions are the main criterion (0.40): they carry the brainrot-phrase penalty.
    struct ScoreWeights
    {
        double informational = .20, metadata = .10, captions = .40, freshness = .05, relevance = .15, quality = .10;
    };
    struct AnalyzerConfig
    {
        ScoreWeights weights;
        std::map<std::string, double> categoryValue;     // 0-100, manual heuristic per category
        std::map<std::string, double> categoryRelevance; // 0-100, manual per category
        bool rejectAnyMatch = true;                      // filter policy: any Trie match -> filtered
        double brainrotStrength = 20;                    // caption points lost per brainrot hit per 100 words (capped at 100)
        int brainrotMinWords = 50;                       // density denominator floor so tiny captions are not over-penalised
        std::time_t now = 0;                             // reference time for freshness; 0 = system clock (tests set it)
    };
    // Filtering (eligibility) and scoring are separate steps; analyze() runs both.
    // Missing-data policy: captions and freshness are EXCLUDED (weight redistributed over the
    // remaining components) when unavailable, so missing data neither rewards nor penalises.
    class ContentAnalyzer
    {
        AnalyzerConfig config_;
        const Trie &filter_;
        const Trie *brainrot_;

    public:
        ContentAnalyzer(const Trie &filter, AnalyzerConfig config = {}, const Trie *brainrot = nullptr);
        void evaluateFilter(Video &video) const; // sets filtered + filterMatches only
        double computeScore(Video &video) const; // sets nutritionalScore + scoreComponents only
        void analyze(Video &video) const;
    };
}
