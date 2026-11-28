#include "Config.h"
#include "Json.h"
#include <cmath>
#include <fstream>
#include <iterator>
namespace mfe{
    namespace {
        bool getString(const JsonValue& r, const char* k, std::string& out, std::string& e) {
            const JsonValue* v = r.get(k);
            if (!v)
                return true;
            if (!v->isString()) {
                e = std::string("\"") + k + "\" must be a string.";
                return false;
            }
            out = v->text;
            return true;
        }
        bool getBool(const JsonValue& r, const char* k, bool& out, std::string& e) {
            const JsonValue* v = r.get(k);
            if (!v)
                return true;
            if (v->type != JsonValue::Type::Bool) {
                e = std::string("\"") + k + "\" must be true or false.";
                return false;
            }
            out = v->boolean;
            return true;
        }
        bool getNumber(const JsonValue& r, const char* k, double& out, std::string& e) {
            const JsonValue* v = r.get(k);
            if (!v)
                return true;
            if (!v->isNumber() || !std::isfinite(v->number)) {
                e = std::string("\"") + k + "\" must be a number.";
                return false;
            }
            out = v->number; return true;
        }
        bool getMap(const JsonValue& r, const char* k, std::map<std::string,double>& out, std::string& e) {
            const JsonValue* v = r.get(k);
                if (!v) return true;
            if (!v->isObject()) {
                e = std::string("\"") + k + "\" must be an object of category -> number (0-100).";
                return false;
            }
            for (std::size_t i = 0; i < v->keys.size(); ++i) {
                const JsonValue& x = v->items[i];
                if (!x.isNumber() || !std::isfinite(x.number) || x.number < 0 || x.number > 100) {
                    e = std::string("\"") + k + "\"[\"" + v->keys[i] + "\"] must be a number between 0 and 100.";
                    return false;
                }
                out[v->keys[i]] = x.number;
            }
            return true;
        }
    }
    bool loadConfig(const std::string& p, AppConfig& c, std::string& e) {
        std::ifstream f(p, std::ios::binary);
        if (!f) {
            e = "Cannot open config file: " + p;
            return false;
        }
        std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        JsonValue r; std::string perr;
        if (!parseJson(text, r, perr)) {
            e = "Invalid JSON in " + p + ": " + perr;
            return false;
        }
        if (!r.isObject()) {
            e = "Config root must be a JSON object.";
            return false;
        }
        auto& w = c.analyzer.weights;
        double tokens = static_cast<double>(c.sessionTokens);
        double minWords = c.analyzer.brainrotMinWords;
        if (!getString(r,"library_directory",c.libraryDirectory,e) || !getString(r,"caption_directory",c.captionDirectory,e) ||
        !getString(r,"filter_terms_file",c.filterTermsFile,e) || !getString(r,"brainrot_terms_file",c.brainrotTermsFile,e) ||
        !getNumber(r,"brainrot_penalty_strength",c.analyzer.brainrotStrength,e) || !getNumber(r,"brainrot_min_words",minWords,e) || !getString(r,"break_message",c.breakMessage,e) ||
        !getString(r,"log_level",c.logLevel,e) || !getBool(r,"reject_any_match",c.rejectAnyMatch,e) ||
        !getBool(r,"allow_repeat",c.allowRepeat,e) || !getNumber(r,"session_tokens",tokens,e) ||
        !getNumber(r,"informational",w.informational,e) || !getNumber(r,"metadata",w.metadata,e) || !getNumber(r,"captions",w.captions,e) ||
        !getNumber(r,"freshness",w.freshness,e) || !getNumber(r,"relevance",w.relevance,e) || !getNumber(r,"quality",w.quality,e) ||
        !getNumber(r,"nutrition_weight",c.ranking.nutritionWeight,e) || !getNumber(r,"category_weight",c.ranking.categoryWeight,e) ||
        !getMap(r,"category_value",c.analyzer.categoryValue,e) || !getMap(r,"category_relevance",c.analyzer.categoryRelevance,e) ||
        !getMap(r,"category_preference",c.ranking.preferences,e))
            return false;
        if (tokens < 0 || tokens > 1000000 || tokens != std::floor(tokens)) {
            e = "session_tokens must be a whole number between 0 and 1000000.";
            return false;
        }
        c.sessionTokens = static_cast<std::size_t>(tokens);
        if (c.analyzer.brainrotStrength < 0 || c.analyzer.brainrotStrength > 1000) {
            e = "brainrot_penalty_strength must be between 0 and 1000.";
            return false;
        }
        if (minWords < 1 || minWords > 100000 || minWords != std::floor(minWords)) {
            e = "brainrot_min_words must be a whole number between 1 and 100000.";
            return false;
        }
        c.analyzer.brainrotMinWords = static_cast<int>(minWords);
        if (c.libraryDirectory.empty()) {
            e = "library_directory cannot be empty.";
            return false;
        }
        if (c.filterTermsFile.empty()) {
            e = "filter_terms_file cannot be empty.";
            return false;
        }
        if (c.logLevel != "error" && c.logLevel != "warn" && c.logLevel != "info" && c.logLevel != "debug") {
            e = "log_level must be error, warn, info or debug.";
            return false;
        }
        const double ws[] = {w.informational, w.metadata, w.captions, w.freshness, w.relevance, w.quality};
        double sum = 0;
        for (double x : ws) {
            if (x < 0) {
                e = "Analyzer weights must be non-negative.";
                return false;
            }
            sum += x;
        }
        if (sum <= 0) {
            e = "Analyzer weights must have a positive sum.";
            return false;
        }
        if (c.ranking.nutritionWeight < 0 || c.ranking.categoryWeight < 0 || c.ranking.nutritionWeight + c.ranking.categoryWeight <= 0) {
            e = "nutrition_weight and category_weight must be non-negative with a positive sum.";
            return false;
        }
        c.analyzer.rejectAnyMatch = c.rejectAnyMatch;
        return true;
    }
    bool loadFilterTerms(const std::string& path, Trie& trie, std::size_t& added, std::string& error) {
        std::ifstream f(path, std::ios::binary);
        if (!f) {
            error = "Cannot open filter term file: " + path;
            return false;
        }
        std::string line; added = 0; bool first = true;
        while (std::getline(f, line)) {
            if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
            first = false;
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
                line.pop_back();
            std::size_t a = line.find_first_not_of(" \t");
            if (a == std::string::npos || line[a] == '#')
                continue;
            if (trie.insert(line))
                ++added;
        }
        return true;
    }
}
