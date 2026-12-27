#include "mother/model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <thread>

#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#ifndef _WIN32
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace iso {

namespace {

inline void rest() {
#if defined(__aarch64__)
    __asm__ volatile("yield");
#elif defined(__x86_64__)
    __asm__ volatile("pause");
#endif
}

// A file as memory. On the headset it is the file itself: what is not read for long, and is needed elsewhere, costs no memory.
struct Mapped {
    const char* at = nullptr;
    size_t size = 0;
    std::vector<char> own;
    explicit Mapped(const std::filesystem::path& file) {
#ifdef _WIN32
        std::ifstream in(file, std::ios::binary | std::ios::ate);
        if (!in) throw std::runtime_error("no " + file.string());
        own.resize(size_t(in.tellg())), in.seekg(0), in.read(own.data(), std::streamsize(own.size()));
        at = own.data(), size = own.size();
#else
        const int f = open(file.c_str(), O_RDONLY | O_CLOEXEC);
        struct stat s;
        if (f < 0 || fstat(f, &s) != 0) { if (f >= 0) close(f); throw std::runtime_error("no " + file.string()); }
        size = size_t(s.st_size);
        void* const m = mmap(nullptr, size, PROT_READ, MAP_SHARED, f, 0);
        close(f);
        if (m == MAP_FAILED) throw std::runtime_error("no room for " + file.string());
        at = static_cast<const char*>(m), madvise(m, size, MADV_WILLNEED);
#endif
    }
    ~Mapped() {
#ifndef _WIN32
        munmap(const_cast<char*>(at), size);
#endif
    }
    Mapped(const Mapped&) = delete;
    Mapped& operator=(const Mapped&) = delete;
};

constexpr int kBlock = 32, kBatch = 32; // weights with one scale; numbers read at once
struct Matrix { int rows = 0, columns = 0; const float* scales = nullptr; const int8_t* weights = nullptr; };
struct Layer { const float *norm1, *norm2; Matrix q, k, v, o, gate, up, down; };

float dot(const int8_t* a, const float* sa, const int8_t* b, const float* sb, int blocks) {
#ifdef __ARM_FEATURE_DOTPROD
    float32x4_t x = vdupq_n_f32(0), y = x;
    int i = 0;
    for (; i + 1 < blocks; i += 2, a += 64, b += 64) {
        int32x4_t p = vdotq_s32(vdupq_n_s32(0), vld1q_s8(a), vld1q_s8(b)), q = vdotq_s32(vdupq_n_s32(0), vld1q_s8(a + 32), vld1q_s8(b + 32));
        p = vdotq_s32(p, vld1q_s8(a + 16), vld1q_s8(b + 16)), q = vdotq_s32(q, vld1q_s8(a + 48), vld1q_s8(b + 48));
        x = vfmaq_n_f32(x, vcvtq_f32_s32(p), sa[i] * sb[i]), y = vfmaq_n_f32(y, vcvtq_f32_s32(q), sa[i + 1] * sb[i + 1]);
    }
    if (i < blocks) {
        int32x4_t p = vdotq_s32(vdupq_n_s32(0), vld1q_s8(a), vld1q_s8(b));
        p = vdotq_s32(p, vld1q_s8(a + 16), vld1q_s8(b + 16)), x = vfmaq_n_f32(x, vcvtq_f32_s32(p), sa[i] * sb[i]);
    }
    return vaddvq_f32(vaddq_f32(x, y));
#else
    float x = 0;
    for (int i = 0; i < blocks; i++, a += kBlock, b += kBlock) {
        int p = 0;
        for (int j = 0; j < kBlock; j++) p += a[j] * b[j];
        x += float(p) * (sa[i] * sb[i]);
    }
    return x;
#endif
}

inline float power(float x) { // e to the x
    x = std::clamp(x, -80.0f, 80.0f);
    float t = x * 1.44269504f;
    const float f = std::floor(t);
    t -= f;
    const int32_t bits = (int32_t(f) + 127) << 23;
    float two;
    std::memcpy(&two, &bits, 4);
    return two * (1 + t * (0.69314718f + t * (0.24022650f + t * (0.05550411f + t * (0.00961813f + t * 0.00133336f)))));
}

} // namespace

struct Model::Parts {
    Mapped file;
    int wide = 0, inner = 0, layers = 0, heads = 0, pairs = 0, words = 0, head = 0; // (pairs: heads of keys and values, each for several of the questions')
    Matrix embed;
    std::vector<Layer> layer;
    const float* norm = nullptr;
    std::vector<float> keys, values, cosines, sines, h, n, q, k, v, a, g, u, scales, likely;
    std::vector<int8_t> small;
    std::vector<int> had; // what the keys and values are of, from the start

    // The work of all threads: so many pieces of `work`, taken a few at a time.
    void (*work)(Parts&, const void*, int, int) = nullptr;
    const void* given = nullptr;
    int pieces = 0, some = 1, threads = 1;
    std::atomic<int> round{0}, next{0}, done{0};
    std::atomic<bool> over{false};

    explicit Parts(const std::filesystem::path& path) : file(path) {
        const char* z = file.at;
        int32_t head_[8];
        if (file.size < sizeof head_) throw std::runtime_error("the model is not whole");
        std::memcpy(head_, z, sizeof head_);
        if (head_[0] != 0x3148544d) throw std::runtime_error("not a model");
        wide = head_[1], inner = head_[2], layers = head_[3], heads = head_[4], pairs = head_[5], words = head_[6], head = wide / heads;
        const auto matrix = [](size_t rows, size_t columns) { return rows * columns / kBlock * 4 + rows * columns; };
        const size_t w = size_t(wide), few = size_t(pairs * head), in = size_t(inner);
        if (file.size != sizeof head_ + matrix(size_t(words), w) + size_t(layers) * (w * 8 + 2 * matrix(w, w) + 2 * matrix(few, w) + 3 * matrix(in, w)) + w * 4) throw std::runtime_error("the model is not whole");
        z += sizeof head_;
        const auto floats = [&](size_t count) { const float* const p = reinterpret_cast<const float*>(z); z += count * 4; return p; };
        const auto takes = [&](int rows, int columns) {
            Matrix m{rows, columns, floats(size_t(rows) * size_t(columns) / kBlock), nullptr};
            m.weights = reinterpret_cast<const int8_t*>(z), z += size_t(rows) * size_t(columns);
            return m;
        };
        embed = takes(words, wide), layer.resize(size_t(layers));
        for (Layer& l : layer) {
            l.norm1 = floats(w), l.q = takes(wide, wide), l.k = takes(int(few), wide), l.v = takes(int(few), wide), l.o = takes(wide, wide);
            l.norm2 = floats(w), l.gate = takes(inner, wide), l.up = takes(inner, wide), l.down = takes(wide, inner);
        }
        norm = floats(w);
        keys.resize(size_t(layers) * kLongest * few), values.resize(keys.size()), cosines.resize(size_t(kLongest * head / 2)), sines.resize(cosines.size());
        for (int p = 0; p < kLongest; p++) for (int i = 0; i < head / 2; i++) {
            const double x = p / std::pow(100000, 2.0 * i / head);
            cosines[size_t(p * head / 2 + i)] = float(std::cos(x)), sines[size_t(p * head / 2 + i)] = float(std::sin(x));
        }
        for (std::vector<float>* x : {&h, &n, &q, &k, &v, &a}) x->resize(kBatch * w);
        g.resize(kBatch * in), u.resize(kBatch * in), scales.resize(kBatch * in / kBlock), small.resize(kBatch * in), likely.resize(size_t(words));
    }

    void take() { for (int i; (i = next.fetch_add(some)) < pieces;) work(*this, given, i, std::min(i + some, pieces)); }
    void helps() {
        for (int seen = 0;;) {
            for (int tries = 0; round.load(std::memory_order_acquire) == seen; rest()) { if (over) return; if (++tries > 4000) std::this_thread::yield(); }
            seen++, take(), done.fetch_add(1);
        }
    }
    void together(void (*what)(Parts&, const void*, int, int), const void* with, int count) {
        if (threads == 1) { what(*this, with, 0, count); return; }
        work = what, given = with, pieces = count, some = std::max(count / (threads * 6), 1);
        next = 0, done = 0, round.fetch_add(1, std::memory_order_release), take();
        while (done.load() < threads - 1) rest();
    }

    struct Times { const Matrix* m; float* to; int batch; };
    void times(const Matrix& m, const std::vector<float>& x, std::vector<float>& to, int batch) {
        const int blocks = m.columns / kBlock;
        for (int i = 0; i < batch * blocks; i++) {
            const float* const p = &x[size_t(i * kBlock)];
            float most = 0;
            for (int j = 0; j < kBlock; j++) most = std::max(most, std::abs(p[j]));
            const float s = most / 127, by = s > 0 ? 1 / s : 0;
            scales[size_t(i)] = s;
            for (int j = 0; j < kBlock; j++) small[size_t(i * kBlock + j)] = int8_t(std::lrintf(p[j] * by));
        }
        const Times t{&m, to.data(), batch};
        together([](Parts& s, const void* with, int from, int till) {
            const Times& t = *static_cast<const Times*>(with);
            const int c = t.m->columns, blocks = c / kBlock;
            for (int i = from; i < till; i++) for (int b = 0; b < t.batch; b++)
                t.to[b * t.m->rows + i] = dot(t.m->weights + size_t(i) * size_t(c), t.m->scales + size_t(i) * size_t(blocks), &s.small[size_t(b * c)], &s.scales[size_t(b * blocks)], blocks);
        }, &t, m.rows);
    }
    void normal(float* to, const float* x, const float* by, int batch) const {
        for (int b = 0; b < batch; b++, x += wide, to += wide) {
            float s = 0;
            for (int i = 0; i < wide; i++) s += x[i] * x[i];
            s = 1 / std::sqrt(s / float(wide) + 1e-5f);
            for (int i = 0; i < wide; i++) to[i] = x[i] * s * by[i];
        }
    }
    void turn(float* x, int place) const {
        const float *c = &cosines[size_t(place * head / 2)], *s = &sines[size_t(place * head / 2)];
        for (int i = 0; i < head / 2; i++) { const float one = x[i], two = x[i + head / 2]; x[i] = one * c[i] - two * s[i], x[i + head / 2] = two * c[i] + one * s[i]; }
    }
    struct Looks { size_t layer; int place; };
    static void looks(Parts& s, const void* with, int from, int till) {
        const Looks& l = *static_cast<const Looks*>(with);
        const int few = s.pairs * s.head;
        for (int j = from; j < till; j++) {
            const int b = j / s.heads, one = j % s.heads, place = l.place + b;
            const float* const q = &s.q[size_t(b * s.wide + one * s.head)];
            const size_t at = l.layer * kLongest * size_t(few) + size_t(one / (s.heads / s.pairs) * s.head);
            float much[kLongest], most = -1e30f, sum = 0;
            for (int i = 0; i <= place; i++) {
                const float* const k = &s.keys[at + size_t(i * few)];
                float d = 0;
                for (int e = 0; e < s.head; e++) d += q[e] * k[e];
                much[i] = d / std::sqrt(float(s.head)), most = std::max(most, much[i]);
            }
            for (int i = 0; i <= place; i++) sum += much[i] = power(much[i] - most);
            float* const to = &s.a[size_t(b * s.wide + one * s.head)];
            std::fill_n(to, s.head, 0.0f);
            for (int i = 0; i <= place; i++) {
                const float f = much[i] / sum, *const v = &s.values[at + size_t(i * few)];
                for (int e = 0; e < s.head; e++) to[e] += f * v[e];
            }
        }
    }
    // Reads `batch` numbers from `place` on; `says`: what comes next is wanted. False: stopped, and nothing of it holds.
    bool read(const int* numbers, int batch, int place, bool says, const std::atomic<bool>& stop) {
        const size_t few = size_t(pairs * head), all = size_t(batch * wide);
        for (int b = 0; b < batch; b++) for (int i = 0; i < wide; i++) {
            const size_t row = size_t(numbers[b]);
            h[size_t(b * wide + i)] = float(embed.weights[row * size_t(wide) + size_t(i)]) * embed.scales[row * size_t(wide / kBlock) + size_t(i / kBlock)];
        }
        for (size_t l = 0; l < layer.size(); l++) {
            if (stop) return false;
            const Layer& y = layer[l];
            normal(n.data(), h.data(), y.norm1, batch), times(y.q, n, q, batch), times(y.k, n, k, batch), times(y.v, n, v, batch);
            for (int b = 0; b < batch; b++) {
                for (int i = 0; i < heads; i++) turn(&q[size_t(b * wide + i * head)], place + b);
                for (int i = 0; i < pairs; i++) turn(&k[size_t(b) * few + size_t(i * head)], place + b);
            }
            std::copy_n(k.begin(), size_t(batch) * few, keys.begin() + ptrdiff_t((l * kLongest + size_t(place)) * few));
            std::copy_n(v.begin(), size_t(batch) * few, values.begin() + ptrdiff_t((l * kLongest + size_t(place)) * few));
            const Looks with{l, place};
            together(looks, &with, batch * heads), times(y.o, a, n, batch);
            for (size_t i = 0; i < all; i++) h[i] += n[i];
            normal(n.data(), h.data(), y.norm2, batch), times(y.gate, n, g, batch), times(y.up, n, u, batch);
            together([](Parts& s, const void*, int from, int till) { for (size_t i = size_t(from) * 64; i < size_t(till) * 64; i++) s.g[i] = s.g[i] / (1 + power(-s.g[i])) * s.u[i]; }, nullptr, batch * inner / 64);
            times(y.down, g, n, batch);
            for (size_t i = 0; i < all; i++) h[i] += n[i];
        }
        if (says) normal(n.data(), &h[size_t((batch - 1) * wide)], norm, 1), times(embed, n, likely, 1);
        return true;
    }
};

Model::Model(const std::filesystem::path& file) : p_(std::make_unique<Parts>(file)) {}
Model::~Model() = default;

std::vector<int> Model::answer(const std::vector<int>& prompt, int most, int threads, const std::atomic<bool>& stop) {
    Parts& p = *p_;
    std::vector<int> said;
    const int count = int(prompt.size());
    if (count == 0 || count + most > kLongest) return said;
    p.threads = std::max(threads, 1), p.round = 0, p.over = false;
    std::vector<std::thread> others;
    for (int i = 1; i < p.threads; i++) others.emplace_back([&p] { p.helps(); });
    // (What it read last time from the same start is not read again.)
    int at = int(std::mismatch(p.had.begin(), p.had.begin() + ptrdiff_t(std::min(p.had.size(), prompt.size() - 1)), prompt.begin()).first - p.had.begin());
    p.had.assign(prompt.begin(), prompt.begin() + at);
    bool good = true;
    for (int batch; good && at < count; at += batch) {
        batch = std::min(count - at, kBatch), good = p.read(&prompt[size_t(at)], batch, at, at + batch == count, stop);
        if (good) p.had.insert(p.had.end(), prompt.begin() + at, prompt.begin() + at + batch);
    }
    while (good && int(said.size()) < most) {
        said.push_back(int(std::max_element(p.likely.begin(), p.likely.end()) - p.likely.begin()));
        if (said.back() == kEnd || int(said.size()) == most) break;
        if ((good = p.read(&said.back(), 1, at++, true, stop))) p.had.push_back(said.back());
    }
    p.over = true;
    for (std::thread& t : others) t.join();
    if (!good) said.clear();
    return said;
}

std::vector<float> Model::meaning(const std::vector<int>& numbers) const {
    const Matrix& e = p_->embed;
    const auto add = [&](int row, std::vector<float>& to, float times) {
        const float* const by = e.scales + size_t(row) * size_t(e.columns) / kBlock;
        const int8_t* const w = e.weights + size_t(row) * size_t(e.columns);
        for (int i = 0; i < e.columns; i++) to[size_t(i)] += times * by[i / kBlock] * float(w[i]);
    };
    if (middle_.empty()) { // (all words lie to one side: what they have in common says nothing)
        middle_.resize(size_t(e.columns));
        for (int r = 0; r < e.rows; r++) add(r, middle_, 1 / float(e.rows));
    }
    std::vector<float> is(size_t(e.columns));
    for (const int n : numbers) add(n, is, 1 / float(numbers.size()));
    float sum = 0;
    for (size_t i = 0; i < is.size(); i++) is[i] -= middle_[i], sum += is[i] * is[i];
    for (float& x : is) x /= std::sqrt(std::max(sum, 1e-12f));
    return is;
}

Words::Words(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    const auto number = [&in] { uint32_t x = 0; in.read(reinterpret_cast<char*>(&x), 4); return x; };
    if (!in || number() != 0x31575448) throw std::runtime_error("no words in " + file.string());
    const uint32_t words = number(), pairs = number();
    if (words > 1u << 20 || pairs > 1u << 20) throw std::runtime_error("no words in " + file.string());
    all_.resize(words), pairs_.reserve(pairs), std::fill(std::begin(bytes_), std::end(bytes_), -1);
    for (size_t i = 0; i < words; i++) {
        uint8_t long_ = 0;
        in.read(reinterpret_cast<char*>(&long_), 1), all_[i].resize(long_), in.read(all_[i].data(), long_);
        if (long_ == 1) bytes_[uint8_t(all_[i][0])] = int(i);
    }
    for (uint32_t i = 0; i < pairs; i++) { const uint64_t a = number(), b = number(); const int is = int(number()); pairs_.emplace(a << 32 | b, std::pair(int(i), is)); }
    if (!in) throw std::runtime_error("the words are not whole");
}

void Words::piece(std::string_view bytes, std::vector<int>& to) const {
    std::vector<int> x;
    for (const char c : bytes) if (bytes_[uint8_t(c)] >= 0) x.push_back(bytes_[uint8_t(c)]);
    for (;;) { // the pair that comes first in the list becomes one, everywhere
        std::pair<int, int> first{1 << 30, 0};
        uint64_t which = 0;
        for (size_t i = 0; i + 1 < x.size(); i++) if (const auto f = pairs_.find(uint64_t(x[i]) << 32 | uint64_t(x[i + 1])); f != pairs_.end() && f->second.first < first.first) first = f->second, which = f->first;
        if (first.first == 1 << 30) break;
        std::vector<int> y;
        for (size_t i = 0; i < x.size(); i++) if (i + 1 < x.size() && (uint64_t(x[i]) << 32 | uint64_t(x[i + 1])) == which) y.push_back(first.second), i++; else y.push_back(x[i]);
        x = std::move(y);
    }
    to.insert(to.end(), x.begin(), x.end());
}

std::vector<int> Words::numbers(std::string_view t) const {
    const auto kind = [&](size_t i) { const auto c = uint8_t(t[i]); return c == ' ' || (c >= 9 && c <= 13) ? 0 : (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 128 ? 1 : c >= '0' && c <= '9' ? 2 : 3; };
    std::vector<int> to;
    for (size_t i = 0; i < t.size();) {
        size_t end = i + 1;
        const size_t from = t[i] == ' ' && i + 1 < t.size() ? i + 1 : i; // a space goes with the word after it
        if (kind(i) == 2) {}                                                 // each digit is one of its own, without its space
        else if (t[i] == '\'') {
            for (const std::string_view s : {"'s", "'t", "'re", "'ve", "'m", "'ll", "'d"}) if (t.substr(i, s.size()) == s) { end = i + s.size(); break; }
            if (end == i + 1) while (end < t.size() && kind(end) == 3) end++;
        } else if (const int k = kind(from); k == 1 || k == 3) for (end = from + 1; end < t.size() && kind(end) == k; end++) {}
        else {
            while (end < t.size() && kind(end) == 0) end++;
            if (end < t.size() && end > i + 1) end--;
        }
        piece(t.substr(i, end - i), to), i = end;
    }
    return to;
}

std::string Words::text(const std::vector<int>& numbers) const {
    std::string out;
    for (const int n : numbers) if (n > 16 && size_t(n) < all_.size()) out += all_[size_t(n)]; // (the first of them mark what is whose, and are no text)
    return out;
}

} // namespace iso
