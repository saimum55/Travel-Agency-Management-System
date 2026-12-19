// AiMemory.h - a learning store for the AI assistant.
//
// The model's weights are not changed by this program. Instead, each answer the
// user marks as helpful is kept in memory with its question. For a new question,
// the most similar saved examples are given to the model as examples of good
// answers. Nothing is written to disk; the examples last for the current session.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace tams {

struct MemoryExample {
    std::string question;
    std::string answer;
};

class AiMemory {
public:
    AiMemory() = default;

    // Saves a question and its helpful answer in memory.
    void learn(const std::string& question, const std::string& answer);

    // Returns up to `limit` saved examples, most similar to the question first.
    // Only examples with similarity of at least minScore (0 to 1) are returned, so a
    // loosely related answer is not copied into a new one.
    std::vector<MemoryExample> recall(const std::string& question, std::size_t limit,
                                      double minScore = 0.0) const;

    std::size_t size() const { return examples_.size(); }

private:
    std::vector<MemoryExample> examples_;

};

}  // namespace tams
