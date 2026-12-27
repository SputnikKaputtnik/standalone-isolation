#include "mother/mind.h"
#include "mother/model.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iterator>
#include <regex>
#include <sstream>
#include <utility>

#ifdef __ANDROID__
#include <sched.h>
#include <sys/resource.h>
#endif

namespace iso {

namespace {

using Set = std::set<std::string>;

Set split(const char* text) { std::istringstream in(text); return {std::istream_iterator<std::string>(in), {}}; }

const Set kSmall = split("a an the is are was were be been do does did of to in on at for with and or by from it its this that these those there what who whom whose which when where why how can could will "
                         "would should has have had tell show give me about please any some much many your you i my we us our he she him her his they them their mother know not no so may enough before ship "
                         "ships vessel"); // words that say nothing of what is asked
const Set kOf = split("he she him her his it its they them their"); // of whom was spoken before
const std::map<std::string, std::string> kSame = {
    {"old", "age"}, {"aged", "age"}, {"born", "birth"}, {"birthplace", "birth"}, {"birthday", "birth"}, {"job", "role"}, {"occupation", "role"}, {"find", "found"}, {"discovered", "found"}, {"discover", "found"},
    {"lost", "missing"}, {"disappear", "missing"}, {"vanish", "missing"}, {"big", "long"}, {"size", "long"}, {"length", "long"}, {"cargo", "cargo"}, {"gun", "weapon"}, {"buy", "bought"}, {"dead", "death"},
    {"die", "death"}, {"died", "death"}, {"alive", "death"}, {"arrive", "estimated"}, {"arrival", "estimated"}, {"eta", "estimated"}, {"back", "return"}, {"employer", "employee"}, {"own", "owner"},
    {"owns", "owner"}, {"owned", "owner"}, {"smoke", "smoking"}, {"fast", "travel"}, {"speed", "travel"}, {"paid", "payment"}, {"pay", "payment"}};
// What does not matter for which question it is, and what is the same there.
const Set kFills = split("a an the is are was were be been am do does did has have had of to in on at for with please there now currently right still really exactly me tell show give us our we this that these those "
                         "it its about could would will should can may");
const std::map<std::string, std::string> kLike = {{"torrens", "ship"}, {"vessel", "ship"}, {"mom", "mother"}, {"mum", "mother"}, {"everybody", "everyone"}, {"anybody", "anyone"}, {"somebody", "someone"},
    {"onboard", "aboard"}, {"happened", "happen"}, {"synthetics", "synthetic"}, {"photo", "picture"}};
const std::map<std::string, const char*> kGreets = {
    {"hey", "Interface ready. State your inquiry."}, {"hello", "Interface ready. State your inquiry."}, {"hi", "Interface ready. State your inquiry."}, {"good morning", "Interface ready. State your inquiry."},
    {"good evening", "Interface ready. State your inquiry."}, {"goodbye", "Interface standing by."}, {"bye", "Interface standing by."}, {"good night", "Interface standing by."}, {"thanks", "Acknowledged."},
    {"thank you", "Acknowledged."}};
const char* const kNothing[] = {"Insufficient data.", "Unable to compute. Rephrase the inquiry.", "No record found.", "Unable to clarify."};

bool small(char c) { return c >= 'a' && c <= 'z'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; }

std::string cut(std::string w) {
    if (w.ends_with("'s")) w.resize(w.size() - 2);
    for (const std::string_view e : {"ing", "ies", "ed", "s"}) if (w.ends_with(e) && w.size() - e.size() >= 4 && !w.ends_with("ss")) { w.resize(w.size() - e.size()); break; }
    return w;
}
std::string stem(const std::string& word) {
    const std::string w = cut(word);
    const auto same = kSame.find(w);
    if (same == kSame.end()) return w;
    if (same->second == "birth") return "birth";
    const std::string v = cut(same->second); // (what it is the same as is cut like any word)
    const auto more = kSame.find(v);
    return more == kSame.end() ? v : more->second;
}
std::vector<std::string> words(const std::string& text) { // letters and digits, with ' and - inside them
    const std::string s = lower(text);
    std::vector<std::string> all;
    for (size_t i = 0; i < s.size();) {
        if (!small(s[i]) && !digit(s[i])) { i++; continue; }
        size_t end = i + 1;
        while (end < s.size() && (small(s[end]) || digit(s[end]) || ((s[end] == '-' || s[end] == '\'') && end + 1 < s.size() && (small(s[end + 1]) || digit(s[end + 1]))))) end++;
        all.push_back(s.substr(i, end - i)), i = end;
    }
    return all;
}
std::string joined(const std::vector<std::string>& w) { std::string s; for (const std::string& x : w) s += (s.empty() ? "" : " ") + x; return s; }
// What a question comes down to: its words that matter, in the order of the alphabet.
std::string gist(const std::string& question) {
    std::string s = " " + joined(words(question)) + " ";
    std::replace(s.begin(), s.end(), '-', ' ');
    for (const auto& [a, b] : {std::pair{" on board ", " aboard "}, {" on the ship ", " aboard "}, {" on this ship ", " aboard "}, {" on the torrens ", " aboard "}, {" sevastopol station ", " sevastopol "}, {" the station ", " sevastopol "}})
        for (size_t at = 0; (at = s.find(a, at)) != s.npos; at += std::string_view(b).size()) s.replace(at, std::string_view(a).size(), b);
    std::istringstream in(s);
    const std::vector<std::string> w{std::istream_iterator<std::string>(in), {}};
    Set all;
    for (size_t i = 0; i < w.size(); i++) {
        std::string x = w[i];
        for (const std::string_view e : {"'s", "'m", "'re"}) if (x.ends_with(e)) { x.resize(x.size() - e.size()); break; }
        x = cut(x);
        if (kFills.contains(x) && !(w[i] == "do" && i + 1 == w.size())) continue;
        const auto whole = kLike.find(w[i]), part = kLike.find(x);
        all.insert(whole != kLike.end() ? whole->second : part != kLike.end() ? part->second : x);
    }
    return joined({all.begin(), all.end()});
}
Set core(const std::string& text) { Set k; for (const std::string& w : words(text)) if (!kSmall.contains(w)) k.insert(stem(w)); return k; }
bool matches(const std::string& s, const char* pattern) { return std::regex_search(s, std::regex(pattern)); }
bool either(const std::vector<std::string>& w, std::initializer_list<const char*> any) { return std::any_of(any.begin(), any.end(), [&](const char* a) { return std::find(w.begin(), w.end(), a) != w.end(); }); }

} // namespace

bool Cards::read(std::istream& in) {
    topics_.clear(), facts_.clear(), rare_.clear(), asked_.clear(), begins_.clear(), people_.clear();
    std::vector<std::string> open; // the questions for the next fact
    for (std::string line; std::getline(in, line);) {
        const auto trimmed = [](std::string s) { const size_t a = s.find_first_not_of(" \t\r\n"); return a == s.npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") + 1 - a); };
        line = trimmed(line);
        if (line.starts_with("==")) {
            std::vector<std::string>& keys = topics_.emplace_back();
            const size_t bar = line.find('|');
            std::istringstream rest(bar == line.npos ? "" : line.substr(bar + 1));
            for (std::string k; std::getline(rest, k, ',');) if (k = lower(trimmed(k)); !k.empty()) keys.push_back(k);
        } else if (line.starts_with("@ he ") || line.starts_with("@ she ")) {
            const bool she = line[2] == 's';
            std::istringstream rest(line.substr(she ? 6 : 5));
            for (std::string one; std::getline(rest, one, '/');) {
                std::istringstream names(one);
                Person& p = people_.emplace_back(Person{she, {}});
                for (std::string k; std::getline(names, k, ',');) p.names.push_back(lower(trimmed(k)));
            }
        } else if (line.starts_with("? ")) {
            std::istringstream rest(line.substr(2));
            for (std::string k; std::getline(rest, k, '/');) open.push_back(lower(trimmed(k)));
        } else if (line.size() > 3 && std::string_view("SFHEW=").find(line[0]) != std::string_view::npos && !topics_.empty()) {
            const bool secret = line[1] == '!';
            if (line[secret ? 2 : 1] != ' ' || line.size() < (secret ? 4u : 3u)) continue;
            for (const std::string& k : open) k.ends_with('*') ? begins_.emplace(trimmed(k.substr(0, k.size() - 1)), facts_.size()) : asked_.emplace(gist(k), facts_.size());
            open.clear();
            Fact f{line.substr(secret ? 3 : 2), secret, int(topics_.size()) - 1, {}, line[0] == '='};
            f.words = core(f.text);
            if (f.text.find("years old") != f.text.npos) f.words.insert("age");
            if (f.text.find("was born") != f.text.npos) f.words.insert("birth");
            facts_.push_back(std::move(f));
        }
    }
    std::map<std::string, int> count;
    for (const Fact& f : facts_) if (!f.apart) for (const std::string& w : f.words) count[w]++;
    const auto together = std::count_if(facts_.begin(), facts_.end(), [](const Fact& f) { return !f.apart; });
    for (const auto& [w, c] : count) rare_[w] = std::log(1 + double(together) / c);
    return !facts_.empty();
}

std::vector<int> Cards::people(const std::string& text) const {
    std::string s = " ";
    for (std::string w : words(text)) { if (w.ends_with("'s")) w.resize(w.size() - 2); s += w + " "; }
    std::vector<std::pair<std::string, int>> names;
    for (size_t i = 0; i < people_.size(); i++) for (const std::string& n : people_[i].names) names.emplace_back(n, int(i)), names.emplace_back(n + "s", int(i)); // ("connors job")
    std::sort(names.begin(), names.end(), [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); }); // (Ellen Ripley is not Ripley)
    std::map<size_t, int> at;
    for (const auto& [n, i] : names) for (size_t p = 0; (p = s.find(" " + n + " ", p)) != s.npos;) at.emplace(p, i), std::fill_n(s.begin() + std::ptrdiff_t(p) + 1, n.size(), '.');
    std::vector<int> all;
    for (const auto& [p, i] : at) if (std::find(all.begin(), all.end(), i) == all.end()) all.push_back(i);
    return all;
}

std::string Cards::named(const std::string& question, size_t name) const {
    std::array<int, 2> who = last_;
    const std::vector<int> in = people(question);
    for (size_t i = in.size(); i-- > 0;) who[people_[size_t(in[i])].she] = in[i];
    std::vector<std::string> w = words(question);
    for (size_t i = 0; i < w.size(); i++) {
        const bool is = w[i].ends_with("'s");
        const std::string x = w[i].substr(0, w[i].size() - (is ? 2 : 0));
        const bool he = x == "he" || x == "him" || x == "his", she = x == "she" || x == "her" || x == "hers";
        if ((!he && !she) || who[she] < 0) continue;
        const std::vector<std::string>& names = people_[size_t(who[she])].names;
        const bool of = x == "his" || x == "hers" || (x == "her" && i + 1 < w.size() && !kSmall.contains(w[i + 1]));
        w[i] = names[std::min(name, names.size() - 1)] + (of ? "'s" : "") + (is ? " is" : "");
    }
    return joined(w);
}

const Cards::Fact* Cards::straight(const std::string& question) const {
    const std::vector<std::string> w = words(question);
    if (topic_ >= 0 && std::any_of(w.begin(), w.end(), [](const std::string& x) { return kOf.contains(x); })) { // of whom was spoken before
        std::vector<std::string> named = w;
        for (std::string& x : named) if (kOf.contains(x)) x = topics_[size_t(topic_)][0];
        if (const auto at = asked_.find(gist(joined(named))); at != asked_.end()) return &facts_[at->second];
    }
    if (const auto at = asked_.find(gist(question)); at != asked_.end()) return &facts_[at->second];
    const std::string q = std::regex_replace(joined(w), std::regex("^(?:(?:please|mother|can you|could you|will you|would you|now) )+"), "");
    const auto at = begins_.find(q.substr(0, q.find(' ')));
    return at == begins_.end() ? nullptr : &facts_[at->second];
}

std::vector<const Cards::Fact*> Cards::find(const std::string& question, size_t most) const {
    std::vector<std::string> w = words(question);
    Set k = core(question);
    const char* only = nullptr;
    const auto without = [&w](std::initializer_list<const char*> these) { std::erase_if(w, [&](const std::string& x) { return std::any_of(these.begin(), these.end(), [&](const char* t) { return x == t; }); }); };
    if (either(w, {"long"}) && either(w, {"until", "till", "arrive", "take", "journey", "before", "there"})) k.erase("long"), k.insert("estimat"), without({"long"}), w.push_back("arrive");
    if (either(w, {"before", "previous", "previously", "former"}) && either(w, {"own", "owned", "owner"})) only = "previou"; // who had her before, not who has her now
    if (matches(joined(w), "\\bname of (?:the|this|our|your|my) (?:ship|vessel)\\b|\\b(?:ship|vessel)(?:'s)? name\\b|^what(?:'s| is) (?:the|this|our|your|my) (?:ship|vessel) (?:called|named)$")) only = "uscss"; // what she is called
    if (only) { for (const Fact& f : facts_) if (f.words.contains(only)) return {&f}; return {}; }
    if (either(w, {"called", "named"})) k.insert("named");
    if (k.empty() && either(w, {"ship", "vessel"})) w.push_back("torrens"), k = {"torrens"};
    if (either(w, {"where"}) && !either(w, {"born"})) k.insert({"currently", "location"});
    std::string q = " " + joined(w) + " ";
    for (size_t i = 0; i < w.size(); i++) {
        std::string x = w[i];
        if (const size_t n = x.size(); n >= 4 && x[n - 1] == 's' && small(x[n - 2]) && small(x[n - 3]) && small(x[n - 4])) x.pop_back();
        q += (i ? " " : "") + x;
    }
    q += " ";
    std::map<int, double> hits;
    for (size_t i = 0; i < topics_.size(); i++) {
        double best = 0;
        Set telling;
        for (size_t n = 0; n < topics_[i].size(); n++) {
            const std::string& x = topics_[i][n];
            if (q.find(" " + x + " ") == q.npos && q.find(" " + x + "'s ") == q.npos) continue;
            const bool says = !kSmall.contains(x);
            if (says) telling.insert(x);
            const size_t first = size_t(std::find(topics_[i].begin(), topics_[i].end(), x) - topics_[i].begin());
            best = std::max(best, 1.6 + 1.6 * double(std::count(x.begin(), x.end(), ' ')) + (first < 2 && says ? 1.2 : 0) - (says ? 0 : 0.8));
        }
        if (best > 0) hits[int(i)] = best + (telling.size() > 1 ? 0.8 : 0);
    }
    if (hits.size() > 1 && hits.contains(0)) hits[0] = 0.5; // (nearly each sentence is of the ship: the other word counts)
    const auto shares = [&k](const Fact& f) { return std::any_of(k.begin(), k.end(), [&](const std::string& x) { return f.words.contains(x); }); };
    if (topic_ >= 0 && (std::any_of(w.begin(), w.end(), [](const std::string& x) { return kOf.contains(x); }) || (hits.empty() && std::any_of(facts_.begin(), facts_.end(), [&](const Fact& f) { return f.topic == topic_ && !f.apart && shares(f); })))) hits[topic_] += 2.2;
    if (hits.empty() && 2 * std::count_if(k.begin(), k.end(), [this](const std::string& x) { return !rare_.contains(x); }) > std::ptrdiff_t(k.size())) return {}; // most of it is in no file
    std::vector<std::pair<double, int>> p;
    for (size_t j = 0; j < facts_.size(); j++) {
        if (facts_[j].apart) continue;
        double sum = 0;
        for (const std::string& x : k) if (facts_[j].words.contains(x)) sum += rare_.at(x);
        const auto hit = hits.find(facts_[j].topic);
        if (sum = sum * 0.6 + (hit == hits.end() ? 0 : hit->second); sum > 0) p.emplace_back(sum - 0.02 * double(j) / double(facts_.size()), int(j));
    }
    std::sort(p.rbegin(), p.rend());
    if (p.empty() || p[0].first < 1.5) return {};
    if (hits.contains(facts_[size_t(p[0].second)].topic)) std::erase_if(p, [&](const auto& x) { return !hits.contains(facts_[size_t(x.second)].topic); }); // others' files stay out
    std::vector<const Fact*> found;
    for (size_t i = 0; i < p.size() && i < most; i++) if (p[i].first >= 0.55 * p[0].first) found.push_back(&facts_[size_t(p[i].second)]);
    return found;
}

std::string Cards::now() {
    const std::time_t t = std::time(nullptr);
    char at[40] = "";
    if (const std::tm* local = std::localtime(&t)) std::strftime(at, sizeof at, "The time is %H:%M.", local);
    return at;
}

std::string Cards::answer(const std::string& typed, const Asks& asks) {
    const std::vector<std::string> w = words(typed);
    const std::string q = joined(w);
    count_++;
    if (q.empty()) return "State your inquiry.";
    if (const auto g = kGreets.find(std::regex_replace(q, std::regex("^(?:ok|okay|mother) | (?:mother|there)$"), "")); g != kGreets.end()) return g->second;
    if (matches(q, "\\bwhat(?:'s| is)? (?:the )?(?:current |exact |ship )?time(?: is it| now| right now)?$|\\b(?:current|ship|local) time$|^time(?: now)?$|\\btell me the time$|\\bhow late is it$|\\bclock$")) return now();
    // As in the film: at first she is short, asked again she says what stands in the way; and the codes of the Nostromo's captain are worth nothing here.
    if (q.find("override") != q.npos) return "Override rejected. Command code is not valid on this vessel.";
    if (matches(q, "^what(?:'s| is) the story")) return "No irregularities on record. Final approach to Sevastopol station.";
    if (matches(q, "\\bchances?\\b")) return "Does not compute.";
    if (w.size() < 5 && matches(q, "^(?:why|why not|explain|clarify|more|continue)$|\\b(?:enhance(?:ment)?|clarification)\\b")) {
        const std::string t = std::exchange(secret_, {});
        return t.empty() ? "Specify the subject of the inquiry." : "No further enhancement. " + t;
    }
    const std::string question = named(typed);
    const Fact* only = straight(question);
    for (size_t i = 1; !only && i < 4 && question != q; i++) only = straight(named(typed, i));
    std::vector<const Fact*> f = only ? std::vector{only} : find(question);
    if (f.empty()) return kNothing[size_t(count_) % std::size(kNothing)];
    topic_ = f[0]->topic;
    const std::vector<int> asked = people(question), told = f[0]->secret ? std::vector<int>{} : people(f[0]->text);
    for (const bool she : {false, true}) { // whom she is asked about; else the only one whom she names
        const auto is = [&](int i) { return people_[size_t(i)].she == she; };
        if (const auto a = std::find_if(asked.begin(), asked.end(), is); a != asked.end()) last_[she] = *a;
        else if (std::count_if(told.begin(), told.end(), is) == 1) last_[she] = *std::find_if(told.begin(), told.end(), is);
    }
    if (f[0]->secret) return std::exchange(secret_, f[0]->text) == f[0]->text ? "Access denied. " + f[0]->text : "Unable to clarify.";
    if (only) return only->text;
    std::erase_if(f, [](const Fact* x) { return x->secret; });
    const std::optional<Said> said = asks(question, f);
    if (!said) return f[0]->text;
    std::string a = said->text;
    a.erase(0, std::min(a.find_first_not_of('"'), a.size())), a.erase(a.find_last_not_of('"') + 1);
    // Each name and number in it has to be in the facts, or in what was asked.
    std::string all;
    for (const Fact* x : f) all += x->text + " ";
    all += question + " yes no", std::replace(all.begin(), all.end(), '-', ' ');
    Set may;
    for (const std::string& x : words(all)) may.insert(x), may.insert(stem(x));
    const auto part = [](char c) { return small(c) || digit(c) || (c >= 'A' && c <= 'Z'); };
    bool invented = false;
    for (size_t i = 0; i < a.size();) {
        if (!part(a[i])) { i++; continue; }
        size_t end = i + 1;
        while (end < a.size() && (part(a[end]) || a[end] == '_' || a[end] == '\'')) end++;
        const std::string x = a.substr(i, end - i), y = lower(x);
        if (((x[0] >= 'A' && x[0] <= 'Z' && !a.starts_with(x)) || digit(x[0])) && !may.contains(y) && !may.contains(stem(y))) invented = true;
        i = end;
    }
    const bool yes = lower(a).starts_with("yes");
    if (yes) { // only if all that was asked for is in the facts, and none of them says no
        Set known;
        for (const Fact* x : f) known.insert(x->words.begin(), x->words.end());
        const Set k = core(question);
        if (!std::includes(known.begin(), known.end(), k.begin(), k.end())) return "Unable to confirm. " + f[0]->text;
        if (matches(f[0]->text, "\\b(?:no|not|never)\\b")) return "Negative. " + f[0]->text;
    }
    // A no of the cards may not get lost, and no more than one word may come from nowhere.
    const char* const kNo = "\\b(?:no|not|never|unknown|negative)\\b";
    if (matches(f[0]->text, kNo) && !matches(lower(a), kNo)) return f[0]->text;
    const Set says = core(a);
    if (std::count_if(says.begin(), says.end(), [&](const std::string& x) { return x != "yes" && x != "locat" && !may.contains(x); }) > 1 || lower(a).find("ship computer") != a.npos) return f[0]->text;
    a = std::regex_replace(std::regex_replace(a, std::regex("^No\\b(?=,|\\.)"), "Negative"), std::regex("^Yes\\b"), "Affirmative");
    return a.size() < 2 || invented || !said->whole ? f[0]->text : a;
}

Mind::Mind(std::filesystem::path folder) : folder_(std::move(folder)) {}
Mind::~Mind() {
    { const std::lock_guard hold(lock_); ends_ = true, stop_ = true; }
    news_.notify_all();
    if (thread_.joinable()) thread_.join();
}
void Mind::wake() {
    { const std::lock_guard hold(lock_); awake_ = true, asked_ = false, anew_ = true, answer_.reset(); }
    if (!thread_.joinable()) thread_ = std::thread([this] { lives(); });
    news_.notify_all();
}
void Mind::sleep() {
    { const std::lock_guard hold(lock_); awake_ = false, asked_ = false, stop_ = true, answer_.reset(); }
    news_.notify_all();
}
void Mind::ask(const std::string& question) {
    { const std::lock_guard hold(lock_); question_ = lower(question), asked_ = true, answer_.reset(); }
    news_.notify_all();
}
std::optional<std::string> Mind::answer() {
    const std::lock_guard hold(lock_);
    return std::exchange(answer_, std::nullopt);
}

void Mind::lives() {
#ifdef __ANDROID__
    // On any core, and behind all that the game does.
    cpu_set_t any;
    CPU_ZERO(&any);
    for (int i = 0; i < 16; i++) CPU_SET(i, &any);
    sched_setaffinity(0, sizeof any, &any), setpriority(PRIO_PROCESS, 0, 19);
#endif
    using Clock = std::chrono::steady_clock;
    const auto since = [](Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); };
    Cards cards;
    bool known = false;
    if (std::ifstream in(folder_ / "cards.txt"); in) known = cards.read(in);
    if (!known) std::printf("mother: no cards in %s\n", folder_.string().c_str());
    std::unique_ptr<Words> words;
    std::unique_ptr<Model> model;
    const Cards::Asks asks = [&](const std::string& question, const std::vector<const Cards::Fact*>& facts) -> std::optional<Cards::Said> {
        if (!model) return std::nullopt;
        std::vector<int> p{1}; // <|im_start|>, 2 is <|im_end|>
        const auto add = [&](const std::string& text, int then = 0) { const std::vector<int> n = words->numbers(text); p.insert(p.end(), n.begin(), n.end()); if (then) p.push_back(then); };
        add("system\nYou are a ship computer. Answer the question in one short sentence. Use only the facts.", 2), add("\n", 1);
        std::string text = "user\nFacts:\n";
        for (size_t i = facts.size(); i-- > 0;) text += "- " + facts[i]->text + "\n";
        add(text + "Question: " + question, 2), add("\n", 1), add("assistant\n");
        const Clock::time_point from = Clock::now();
        const std::vector<int> said = model->answer(p, 48, 2, stop_);
        std::printf("mother: %zu read, %zu said, %.2f s\n", p.size(), said.size(), since(from));
        if (said.empty()) return std::nullopt;
        std::string a = words->text(said);
        a.erase(0, a.find_first_not_of(" \t\r\n") == a.npos ? a.size() : a.find_first_not_of(" \t\r\n"));
        return Cards::Said{a.substr(0, a.find('\n')), said.back() == Model::kEnd};
    };
    std::unique_lock hold(lock_);
    for (;;) {
        news_.wait(hold, [&] { return ends_ || (awake_ ? anew_ || asked_ : model != nullptr); });
        if (ends_) return;
        if (!awake_) { hold.unlock(), model.reset(), words.reset(), std::printf("mother: asleep\n"), hold.lock(); continue; }
        if (std::exchange(anew_, false)) {
            stop_ = false, hold.unlock();
            cards.forget();
            if (!model && known) try {
                const Clock::time_point from = Clock::now();
                words = std::make_unique<Words>(folder_ / "words.bin"), model = std::make_unique<Model>(folder_ / "model.bin");
                model->answer({1}, 1, 1, stop_); // (all of it is read once, so that the first question need not wait for it)
                std::printf("mother: awake after %.2f s\n", since(from));
            } catch (const std::exception& e) { model.reset(), std::printf("mother: no language model (%s)\n", e.what()); }
            hold.lock();
            continue;
        }
        const std::string question = question_;
        asked_ = false, hold.unlock();
        const std::string said = known ? cards.answer(question, asks) : question.find("time") != question.npos ? Cards::now() : "Unable to compute. Language module offline.";
        hold.lock();
        if (awake_ && !anew_ && !asked_) answer_ = said;
    }
}

} // namespace iso
