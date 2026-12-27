#pragma once

// What MU-TH-UR knows, and how she answers: a question finds the sentences of her cards (cards.txt) that fit it, and her language model (mother/model.h) makes an answer of
// them. What she must not say, does not know, or the model has invented, is settled here.

#include <array>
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
    using Set = std::set<std::string>;
    struct Fact { std::string text; bool secret; int topic; Set words; bool apart = false; std::vector<std::string> asked = {}; }; // apart: only for the questions that stand over it
    // Which of the facts the model has picked for the question (-1: none of them), and whether it is a yes or a no. Nothing: there is no model, or no time.
    struct Pick { int which = -1; enum { kOpen, kYes, kNo } is = kOpen; };
    using Picks = std::function<std::optional<Pick>(const std::string& question, const std::vector<const Fact*>& facts)>;
    using Meaning = std::function<std::vector<float>(const std::string& word)>;

    bool read(std::istream& in); // false: nothing in it
    std::vector<const Fact*> find(const std::string& question, size_t most = 3) const;
    const Fact* straight(const std::string& question) const; // the one that the cards have for just this question; null: none
    // Those that may fit, the likeliest first: by their words, by the questions that are known for them, and by what the words mean.
    std::vector<const Fact*> near(const std::string& question, size_t most = 10) const;
    void learns(const Meaning& meaning); // (needed once, for `near`)
    // Answers a question, in small letters. `picks` has the model choose from what is near.
    std::string answer(const std::string& question, const Picks& picks);
    void forget() { topic_ = -1, count_ = 0, secret_.clear(), last_ = {-1, -1}, latest_ = -1; } // someone else sits there
    static std::string now(); // the time as she says it

private:
    struct Person { bool she; std::vector<std::string> names; }; // (the first of the names is the one she is asked with)
    std::vector<int> people(const std::string& text) const; // who is in it, in their order there
    std::string named(const std::string& question, size_t name = 0) const; // "how old is she": "how old is verlaine"
    std::vector<Person> people_;
    std::array<int, 2> last_{-1, -1}; // the man and the woman who were spoken of last
    int latest_ = -1; // whom the last answer was about, if it was about someone
    std::vector<std::vector<std::string>> topics_;
    std::vector<Fact> facts_;
    std::map<std::string, double> rare_;
    // For `near`: the words of each sentence, of each question and of each topic, how rare each is, and what those of a sentence or question mean.
    struct Line { size_t fact; Set words; std::vector<std::pair<size_t, float>> all; };
    std::vector<Set> texts_, keys_;
    std::vector<Line> lines_;
    std::map<std::string, float> weight_;
    Meaning meaning_;
    std::vector<std::vector<float>> means_;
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
