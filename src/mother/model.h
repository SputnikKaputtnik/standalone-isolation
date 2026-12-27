#pragma once

// A small language model of the Llama kind (SmolLM2) on the processor, for MU-TH-UR's answers: weights of 8 bits, two threads, no library. Its files are made by
// tools/mother/pack_model.py. One caller at a time; `stop` may be set by another thread, and ends what is being done within some milliseconds.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace iso {

// Text to the numbers that the model reads, and back. (ASCII; what else is there goes byte by byte.)
class Words {
public:
    explicit Words(const std::filesystem::path& file);
    std::vector<int> numbers(std::string_view text) const;
    std::string text(const std::vector<int>& numbers) const; // (without those that are no text)

private:
    void piece(std::string_view bytes, std::vector<int>& to) const;
    std::vector<std::string> all_;
    std::unordered_map<uint64_t, std::pair<int, int>> pairs_; // two that stand side by side: how early they become one, and which
    int bytes_[256];
};

class Model {
public:
    static constexpr int kLongest = 512, kEnd = 2; // numbers in all; the one that ends what it says
    explicit Model(const std::filesystem::path& file);
    ~Model();
    // What it says after `prompt`, at most `most` of them, each time the likeliest. kEnd is the last unless it was cut off.
    std::vector<int> answer(const std::vector<int>& prompt, int most, int threads, const std::atomic<bool>& stop);
    // What some numbers mean, as a direction: two that point the same way are of the same matter.
    std::vector<float> meaning(const std::vector<int>& numbers) const;

private:
    struct Parts;
    std::unique_ptr<Parts> p_;
    mutable std::vector<float> middle_;
};

} // namespace iso
