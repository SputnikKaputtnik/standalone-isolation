#pragma once

// What MU-TH-UR knows, and how she answers: a question finds the sentences of her cards (cards.txt) that fit it, and her language model (mother/model.h) makes an answer of
// them. What she must not say, does not know, or the model has invented, is settled here.

#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace iso {

// The cards, without the model: which sentences fit, what is fixed, and whether an answer holds.
class Cards {
public:
    struct Fact { std::string text; bool secret; int topic; std::set<std::string> words; bool apart = false; }; // apart: only for the questions that stand over it
    // What the model said, and whether to the end. Nothing: there is no model, or no time.
    struct Said { std::string text; bool whole = true; };
    using Asks = std::function<std::optional<Said>(const std::string& question, const std::vector<const Fact*>& facts)>;

    bool read(std::istream& in); // false: nothing in it
    std::vector<const Fact*> find(const std::string& question, size_t most = 3) const;
    const Fact* straight(const std::string& question) const; // the one that the cards have for just this question; null: none
    // Answers a question, in small letters. `asks` has the model say something about the facts.
    std::string answer(const std::string& question, const Asks& asks);
    void forget() { topic_ = -1, count_ = 0, secret_.clear(); } // someone else sits there
    static std::string now(); // the time as she says it

private:
    std::vector<std::vector<std::string>> topics_;
    std::vector<Fact> facts_;
    std::map<std::string, double> rare_;
    std::map<std::string, size_t> asked_, begins_; // questions, and what they may begin with: which fact
    std::string secret_; // what was asked for last and must not be told
    int topic_ = -1, count_ = 0;
};

// All of her, in a thread of her own. The model is in memory from `wake` to `sleep` alone. Nothing here waits.
class Mind {
public:
    explicit Mind(std::filesystem::path folder = {}); // model.bin, words.bin, cards.txt
    ~Mind();
    void wake();
    void sleep(); // (what she was asked is forgotten)
    void ask(const std::string& question);
    std::optional<std::string> answer(); // once, when it is there

private:
    void lives();
    const std::filesystem::path folder_;
    std::mutex lock_;
    std::condition_variable news_;
    bool awake_ = false, ends_ = false, asked_ = false, anew_ = false;
    std::atomic<bool> stop_{false};
    std::string question_;
    std::optional<std::string> answer_;
    std::thread thread_;
};

} // namespace iso
