// AiMemory.cpp - stores helpful answers and recalls similar examples.
#include "AiMemory.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <utility>

#include "AiAssistant.h"

using namespace std;

namespace tams {

namespace {

// Words that carry no meaning for matching questions.
const set<string> STOP_WORDS = {"a", "an", "the", "of", "to", "in", "for", "and", "or", "is", "be",
                                "i", "me", "my", "with", "from", "at", "on", "want", "need", "please"};

// Splits text into lower-case words. Non-ASCII bytes (such as Bangla) count as word characters.
set<string> tokens(const string& text) {
    set<string> out;
    string word;
    auto flush = [&] {
        if (!word.empty() && !STOP_WORDS.count(word)) out.insert(word);
        word.clear();
    };
    for (unsigned char c : text) {
        if (isalnum(c) || c >= 0x80) word += static_cast<char>(tolower(c));
        else flush();
    }
    flush();
    return out;
}

// Jaccard similarity: shared words divided by all distinct words.
double similarity(const set<string>& a, const set<string>& b) {
    if (a.empty() || b.empty()) return 0;
    size_t shared = 0;
    for (const auto& w : a)
        if (b.count(w)) ++shared;
    return double(shared) / double(a.size() + b.size() - shared);
}

}  // namespace

void AiMemory::learn(const string& question, const string& answer) {
    examples_.push_back({question, answer});
}

vector<MemoryExample> AiMemory::recall(const string& question, size_t limit, double minScore) const {
    const set<string> wanted = tokens(question);

    // Pair each example with its score. Later entries win ties, because they are more recent.
    vector<pair<double, size_t>> scored;
    for (size_t i = 0; i < examples_.size(); ++i) {
        const double score = similarity(wanted, tokens(examples_[i].question));
        if (score > 0 && score >= minScore) scored.push_back({score, i});
    }
    sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first) return a.first > b.first;
        return a.second > b.second;
    });

    vector<MemoryExample> out;
    for (size_t i = 0; i < scored.size() && out.size() < limit; ++i) out.push_back(examples_[scored[i].second]);
    return out;
}

}  // namespace tams
