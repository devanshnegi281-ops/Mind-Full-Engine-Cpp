#include "ContentAnalyzer.h"
#include <algorithm>
#include "TextPreprocessor.h"
#include <cstdlib>
#include <sstream>

namespace mfe
{
    ContentAnalyzer::ContentAnalyzer(const Trie &f, AnalyzerConfig c, const Trie *b) : config_(std::move(c)), filter_(f), brainrot_(b) {}
    static double clamp(double x)
    {
        return std::max(0.0, std::min(100.0, x));
    }

    // Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm).
    static long daysFromCivil(long y, unsigned m, unsigned d)
    {
        y -= m <= 2;
        const long era = (y >= 0 ? y : y - 399) / 400;
        const unsigned yoe = static_cast<unsigned>(y - era * 400);
        const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
        const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        return era * 146097 + static_cast<long>(doe) - 719468;
    }
    static bool parseDate(const std::string &s, long &days)
    {
        if (s.size() < 10 || s[4] != '-' || s[7] != '-')
            return false;
        for (int i : {0, 1, 2, 3, 5, 6, 8, 9})
        {
            if (s[i] < '0' || s[i] > '9')
                return false;
        }
        const long y = std::atol(s.substr(0, 4).c_str());
        const long m = std::atol(s.substr(5, 2).c_str());
        const long d = std::atol(s.substr(8, 2).c_str());
        if (m < 1 || m > 12 || d < 1 || d > 31)
            return false;
        days = daysFromCivil(y, static_cast<unsigned>(m), static_cast<unsigned>(d));
        return true;
    }

    void ContentAnalyzer::evaluateFilter(Video &v) const
    {
        v.filterMatches.clear();
        auto add = [&](const std::string &s, const std::string &field)
        {
            auto x = filter_.findMatches(s, field, "Configured keyword/phrase policy");
            v.filterMatches.insert(v.filterMatches.end(), x.begin(), x.end());
        };
        add(v.title, "title");
        add(v.description, "description");
        add(v.captions, "captions");
        for (const auto &t : v.tags)
            add(t, "tags");
        v.filtered = config_.rejectAnyMatch && !v.filterMatches.empty();
    }

    double ContentAnalyzer::computeScore(Video &v) const
    {
        std::vector<ScoreComponent> c;
        auto add = [&](const std::string &name, double raw, double weight, bool applicable, const std::string &why)
        {
            ScoreComponent s;
            s.name = name;
            s.raw = applicable ? clamp(raw) : 0;
            s.weight = weight;
            s.applicable = applicable;
            s.explanation = why;
            c.push_back(s);
        };
        const auto &w = config_.weights;
        double info = 50;
        auto it = config_.categoryValue.find(v.category);
        if (it != config_.categoryValue.end())
            info = clamp(it->second);
        add("informational_value", info, w.informational, true, "Manual category heuristic (config); 50 if category unknown. Not a measurement of real educational value.");
        int present = 0;
        present += !v.title.empty();
        present += !v.description.empty();
        present += v.durationSeconds > 0;
        present += v.width > 0 && v.height > 0;
        present += !v.codec.empty();
        add("metadata_completeness", 100.0 * present / 5, w.metadata, true, "Share of title, description, duration, resolution, codec that are present.");
        // Captions component: 100 minus a brainrot-phrase penalty. No captions -> cannot be judged -> excluded.
        v.brainrotHits.clear();
        v.captionWords = 0;
        v.brainrotDensity = 0;
        double capRaw = 100;
        std::string capWhy = "No captions available: component excluded (no penalty).";
        if (!v.captions.empty())
        {
            v.captionWords = static_cast<int>(wordCount(v.captions));
            int hits = 0;
            if (brainrot_)
            {
                v.brainrotHits = brainrot_->countMatches(v.captions);
                for (const auto &h : v.brainrotHits)
                    hits += h.count;
            }
            v.brainrotDensity = 100.0 * hits / std::max(v.captionWords, std::max(1, config_.brainrotMinWords));
            capRaw = 100.0 - std::min(100.0, v.brainrotDensity * config_.brainrotStrength);
            std::ostringstream o;
            o << "100 - min(100, " << config_.brainrotStrength << " x brainrot hits per 100 words). Hits: " << hits << " in " << v.captionWords << " words (density " << v.brainrotDensity << ").";
            capWhy = o.str();
        }
        add("captions", capRaw, w.captions, !v.captions.empty(), capWhy);
        long days = 0;
        bool dated = parseDate(v.publicationDate, days);
        double fresh = 0;
        if (dated)
        {
            const std::time_t now = config_.now ? config_.now : std::time(nullptr);
            const double age = static_cast<double>(now / 86400 - days);
            fresh = age <= 30 ? 100 : (age >= 1825 ? 0 : 100.0 * (1825 - age) / (1825 - 30));
        }
        add("freshness", fresh, w.freshness, dated, dated ? "100 if <=30 days old, falling linearly to 0 at 5 years." : "No reliable publication date: component excluded.");
        double rel = 50;
        auto ri = config_.categoryRelevance.find(v.category);
        if (ri != config_.categoryRelevance.end())
            rel = clamp(ri->second);
        add("category_relevance", rel, w.relevance, true, "Manual per-category relevance (config); 50 if unknown.");
        double q = 100;
        if (v.durationSeconds <= 0)
            q -= 15;
        if (v.width <= 0 || v.height <= 0)
            q -= 10;
        if (v.description.empty())
            q -= 5;
        add("measurable_quality", q, w.quality, true, "Starts at 100; unknown duration -15, unknown resolution -10, missing description -5. Duration length itself is never rewarded.");
        double sum = 0;
        for (auto &s : c)
        {
            if (s.applicable)
                sum += s.weight;
        }
        double total = 0;
        for (auto &s : c)
        {
            if (!s.applicable || sum <= 0)
            {
                s.weight = 0;
                s.contribution = 0;
                continue;
            }
            s.weight /= sum;
            s.contribution = s.raw * s.weight;
            total += s.contribution;
        }
        v.scoreComponents = std::move(c);
        v.nutritionalScore = clamp(total);
        return v.nutritionalScore;
    }
    void ContentAnalyzer::analyze(Video &v) const
    {
        evaluateFilter(v);
        computeScore(v);
    }
}
