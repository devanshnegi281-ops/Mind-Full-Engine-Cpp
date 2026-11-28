#include "Config.h"
#include "VideoLibraryScanner.h"
#include "Trie.h"
#include "SessionManager.h"
#include "ContentAnalyzer.h"
#include "RankingEngine.h"
#include <iomanip>
#include <iostream>
#include <vector>
using namespace mfe;

namespace
{
    // The CLI only wires core services together and prints; no scoring/filtering/session rules live here.
    struct App
    {
        AppConfig cfg;
        Trie trie;
        Trie brainrot;
        std::vector<Video> videos;
        std::vector<Video> ranked;
        std::vector<std::string> warnings;
        FeedManager feed;
        SessionManager session;
        App(const AppConfig &c, Trie &&t, Trie &&b) : cfg(c), trie(std::move(t)), brainrot(std::move(b)), feed({}, c.allowRepeat), session(feed, c.sessionTokens, BreakController(c.breakMessage)) {}
        void refresh()
        {
            VideoLibraryScanner scanner(cfg.captionDirectory);
            ScanReport scan = scanner.scan(cfg.libraryDirectory);
            warnings = scan.warnings;
            videos = std::move(scan.videos);
            ContentAnalyzer analyzer(trie, cfg.analyzer, cfg.brainrotTermsFile.empty() ? nullptr : &brainrot);
            for (auto &v : videos)
                analyzer.analyze(v);
            ranked = RankingEngine(cfg.ranking).rank(videos);
            session.end(); // old session refers to the old feed order
            feed = FeedManager(ranked, cfg.allowRepeat);
        }
        void summary() const
        {
            std::cout << "Scanned: " << videos.size() << " | eligible: " << ranked.size() << " | filtered: " << (videos.size() - ranked.size()) << "\n";
        }
    };
    bool wants(const std::string &level, const std::string &at)
    { // error < warn < info < debug
        auto rank = [](const std::string &s)
        {
            return s == "error" ? 0 : s == "warn" ? 1: s == "info"   ? 2: 3;
        };
        return rank(level) >= rank(at);
    }
}

int main(int argc, char **argv)
{
    const std::string configPath = argc > 1 ? argv[1] : "config/config.json";
    AppConfig cfg;
    std::string error;
    if (!loadConfig(configPath, cfg, error))
    {
        std::cerr << "Configuration error: " << error << "\n";
        return 2;
    }
    Trie trie;
    std::size_t termCount = 0;
    // Failing open (running with no filter) would silently deliver content the user wanted blocked.
    if (!loadFilterTerms(cfg.filterTermsFile, trie, termCount, error))
    {
        std::cerr << "Configuration error: " << error << "\n";
        return 2;
    }
    if (termCount == 0 && wants(cfg.logLevel, "warn"))
        std::cerr << "Warning: filter term file contains no terms; nothing will be filtered.\n";
    Trie brainrot;
    std::size_t brainrotCount = 0;
    if (!cfg.brainrotTermsFile.empty() && !loadFilterTerms(cfg.brainrotTermsFile, brainrot, brainrotCount, error))
    {
        std::cerr << "Configuration error: " << error << "\n";
        return 2;
    }
    App app(cfg, std::move(trie), std::move(brainrot));
    app.refresh();
    if (wants(cfg.logLevel, "warn"))
    {
        for (const auto &w : app.warnings)
            std::cerr << "Warning: " << w << "\n";
    }
    std::cout << "Mindful Feed Engine - C++ core\nFilter terms loaded: " << termCount << " | brainrot phrases loaded: " << brainrotCount << "\n";
    app.summary();
    std::string line;
    while (true)
    {
        std::cout << "\nmfe> " << std::flush;
        if (!std::getline(std::cin, line))
            break;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (line == "quit" || line == "exit")
            break;
        if (line == "help")
            std::cout << "scan | list | filters | scores | feed | start | next | status | end | quit\n";
        else if (line == "scan")
        {
            app.refresh();
            if (wants(cfg.logLevel, "warn"))
            {
                for (const auto &w : app.warnings)
                    std::cerr << "Warning: " << w << "\n";
            }
            std::cout << "Library refreshed (session reset). ";
            app.summary();
        }
        else if (line == "list")
        {
            if (app.videos.empty())
                std::cout << "No videos found in " << cfg.libraryDirectory << ".\n";
            for (const auto &v : app.videos)
                std::cout << v.id << " | " << v.title << " | " << std::fixed << std::setprecision(1) << v.durationSeconds << "s | " << v.width << "x" << v.height << " | " << v.codec
                          << " | category: " << (v.category.empty() ? "(none)" : v.category) << " | captions: " << (v.captions.empty() ? "no" : "yes") << "\n";
        }
        else if (line == "filters")
        {
            for (const auto &v : app.videos)
            {
                std::cout << v.title << ": " << (v.filtered ? "FILTERED" : (v.filterMatches.empty() ? "clean" : "matched (policy: not rejected)"));
                for (const auto &m : v.filterMatches)
                    std::cout << " | \"" << m.term << "\" in " << m.field << " (" << m.reason << ")";
                std::cout << std::endl;
            }
        }
        else if (line == "scores")
        {
            for (const auto &v : app.videos)
            {
                std::cout << v.title << " - " << std::fixed << std::setprecision(1) << v.nutritionalScore << "/100" << (v.filtered ? " (FILTERED, not ranked)" : "") << "\n";
                for (const auto &c : v.scoreComponents)
                    std::cout << "  " << c.name << ": " << (c.applicable ? "" : "n/a ") << std::setprecision(1) << c.raw << " x " << std::setprecision(3) << c.weight << " = " << std::setprecision(2) << c.contribution << "  [" << c.explanation << "]\n";
                if (v.captionWords > 0)
                {
                    std::cout << "  caption words: " << v.captionWords << " | brainrot hits per 100 words: " << std::setprecision(2) << v.brainrotDensity;
                    for (const auto &h : v.brainrotHits)
                        std::cout << " | \"" << h.term << "\" x" << h.count;
                    std::cout << "\n";
                }
            }
            std::cout << "Note: heuristic score from configured rules; it does not measure real mental-health benefit.\n";
        }
        else if (line == "feed")
        {
            if (app.ranked.empty())
                std::cout << "Feed is empty (no eligible videos).\n";
            for (std::size_t i = 0; i < app.ranked.size(); ++i)
                std::cout << i + 1 << ". " << app.ranked[i].title << " - ranking " << std::fixed << std::setprecision(2) << app.ranked[i].rankingScore << ", nutrition " << app.ranked[i].nutritionalScore << "\n";
        }
        else if (line == "start")
        {
            app.session.start();
            std::cout << "Session started with " << app.session.remainingTokens() << " tokens.\n";
        }
        else if (line == "next")
        {
            auto r = app.session.next();
            if (r.status == SessionStatus::Delivered)
            {
                std::cout << "Delivered: " << r.video.title << "\nFile: " << r.video.path << "\nTokens remaining: " << r.remainingTokens << "\n";
                if (r.breakRequired)
                    std::cout << r.message << "\n";
            }
            else
                std::cout << r.message << "\n";
        }
        else if (line == "status")
            std::cout << (app.session.active() ? "active" : "inactive") << " | tokens remaining: " << app.session.remainingTokens() << " | videos left in feed: " << app.feed.remaining() << "\n";
        else if (line == "end")
        {
            app.session.end();
            std::cout << "Session ended.\n";
        }
        else if (!line.empty())
            std::cout << "Unknown command. Type help.\n";
    }
    return 0;
}
