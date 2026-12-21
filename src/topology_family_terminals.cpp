#include "topology_family_terminals.hpp"
#include "topology_family_premise.hpp"

namespace matsen::larch3::family_commands {
namespace {
using namespace premise;

// The lineage counts can be hundreds of digits. Check their accounting
// without importing them into the continuation's arithmetic pool.
bool smaller(string_view a, string_view b) noexcept {
  return a.size() == b.size() ? a < b : a.size() < b.size();
}

struct tally {
  tables& input;
  buffer<uint8_t> digits{input.job.memory, true};

  bool add(string_view term) noexcept {
    size_t i{}, j = term.size();
    unsigned carry{};
    while (j || carry) {
      if (!input.work.take()) return false;
      if (j) carry += unsigned(term[--j] - '0');
      if (i == digits.size() && !input.push(digits, uint8_t{})) return false;
      carry += digits[i];
      digits[i++] = uint8_t(carry % 10);
      carry /= 10;
    }
    return true;
  }

  int compare(string_view term) const noexcept {
    if (digits.empty()) return term == "0" ? 0 : -1;
    auto i = digits.size();
    if (i != term.size()) return i < term.size() ? -1 : 1;
    for (char c : term) {
      const auto d = int(digits[--i]) - (c - '0');
      if (d) return d;
    }
    return 0;
  }
};

struct cell {
  size_t id{}, start{}, middle{}, end{};
  string_view mass{}, cells{};
  bool rejected{};
};

struct question {
  uint64_t site, states;
  string_view key;
};

struct sweep {
  uint64_t parent, questions, count, cost;
  string_view mode;
  bool stopped, excluded{}, closed{}, expected_closed{};
  uint64_t allowance{}, setup{}, first{}, prefix_cost{};
  string_view yes{}, no{};
};

struct requested_pair {
  size_t first, second;
};

struct responses {
  uint64_t source{}, variable{}, count{};
  string_view rows{}, fixed[12]{};
  size_t offset{};
};

struct terminal_reader : tables {
  string_view boxes, trials, visits;
  bool resumed{};
  bool v2{};
  size_t local_arity_limit{11};
  string_view passes{}, conditional{}, inside{};
  uint64_t reserve{}, pending_boxes{}, absence_prefix{};
  string_view largest{"0"};
  buffer<responses> charts{job.memory, true};
  buffer<uint64_t> regions{job.memory, true};
  buffer<string_view> sorted{job.memory, true};
  string_view schedule{}, local{}, targets[5]{};
  buffer<question> priority{job.memory, true};
  buffer<requested_pair> pairs{job.memory, true};
  buffer<size_t> origins{job.memory};
  buffer<cell> inherited{job.memory, true};
  buffer<question> menu{job.memory, true};
  buffer<uint64_t> trial_mask{job.memory, true};
  tally initial{*this}, prior{*this}, residual{*this};
  uint64_t seed{}, origin{}, clauses{}, tests{}, budget{}, carry{}, debt{};
  size_t id{};
  bool controls{}, early{}, recycle{};
  paired_history* history{};

  bool box(uint64_t parent, cell& out) noexcept {
    string_view f[13];
    if (!row(boxes, f)) return false;
    uint64_t arity{}, types{}, score{};
    if (!equals(f[0], ++id) || !equals(f[1], seed) || !equals(f[2], parent) ||
        !decimal(f[5]) || !number(f[6], arity) || arity < 2 || arity > tips ||
        !number(f[7], types) || !types || types > arity || !decimal(f[8]) || !flag(f[10]))
      return invalid("invalid disjoint box");
    out.id = id;
    out.mass = f[5];
    out.cells = f[8];
    out.rejected = f[10] == "1";
    if (!controls) {
      if (f[11] != "-" || f[12] != "-") return invalid("unexpected disjoint control");
    } else if (f[11] == "-") {
      if (f[12] != "0") return invalid("invalid disjoint control count");
    } else if (out.rejected || !number(f[11], score) || score > ceiling || !decimal(f[12])) {
      return invalid("invalid disjoint control score");
    }

    // Offsets keep all masks valid across scratch reallocations.
    out.start = scratch.size();
    if (!list(f[3], false)) return false;
    out.middle = scratch.size();
    if (!list(f[4], false)) return false;
    out.end = scratch.size();
    return proof(f[9], out.rejected);
  }

  bool retain(const cell& b, tally& kept) noexcept {
    if (b.rejected) return true;
    if (v2 && smaller(largest, b.cells)) largest = b.cells;
    const auto* p = scratch.data();
    const symbolic_masks need{b.start == b.middle ? nullptr : p + b.start, (b.middle - b.start) / width};
    const symbolic_masks ban{b.middle == b.end ? nullptr : p + b.middle, (b.end - b.middle) / width};
    return live.save(b.id, width, need, ban, {}, work, err) && push(origins, size_t(origin)) &&
           kept.add(b.mass);
  }

  // The canonical report stores the focus and priority lists as quoted
  // CSV. Commas inside these fields are part of the list.
  bool csv(string_view label, string_view& text) noexcept {
    const auto start = report.find(label);
    if (start == string_view::npos) return invalid("missing continuation list");
    const auto rest = report.substr(start + label.size());
    const auto end = rest.find('"');
    if (end == string_view::npos || (end && rest[end - 1] == ','))
      return invalid("invalid continuation list");
    text = rest.substr(0, end);
    return true;
  }

  // The protected tests ran before the first visit. Collect their
  // measured costs and derive the number of pending boxes. The main
  // pass checks the measurements against every trial and closure.
  bool prepare_passes() noexcept {
    if (!header(passes, "box\tmenu\torder\tfirst\tfirst_work\tavailable\tdeficit\tshare\textra\textra_work\n") ||
        !header(conditional, "box\tmask\tsource\tvariable\tresponses\tinside\tinside_trees\treference"
                             "\treference_trees\toutside\tlower\tlower_trees\tjoins\twork\toutside_states\n") ||
        !header(inside, "source\tprofile\tscore\ttrees\tstates\n")) return false;
    const auto chart = field("\"chart_split\":");
    const auto response = field("\"responses\":");
    if (!response.empty()) {
      if (response != "true" || targets[4].empty() || job.opts.if_better)
        return invalid("invalid continuation response policy");
      local_arity_limit = 12;
    }
    const auto length = field("\"absence_prefix\":");
    if (!length.empty() &&
        (!number(length, absence_prefix) || !absence_prefix || !response.empty() || !targets[1].empty() ||
         (targets[2].empty() ? targets[0].empty() && targets[3].empty() :
          !targets[0].empty() || !targets[3].empty() || chart == "true" || absence_prefix > 32)))
      return invalid("invalid continuation absence prefix");
    if ((chart != "true" && chart != "false") || (chart == "true" && targets[2].empty()) ||
        !number(field("\"reserve_tests\":"), reserve)) return invalid("invalid continuation passes");
    if (!reserve) return true;
    if (!early || recycle || !budget || targets[3].empty() ||
        !targets[0].empty() || !targets[1].empty() || !targets[2].empty())
      return invalid("invalid protected continuation policy");

    auto logs = passes, plans = schedule, order = visits;
    uint64_t credit{}, spent{};
    while (!order.empty()) {
      string_view p[10], f[11], v[14];
      if (!row(logs, p) || !row(plans, f) || !row(order, v)) return false;
      if (f[2] != "limited") continue;
      uint64_t setup{}, prefix{}, first{}, questions{};
      if (!number(f[4], setup) || !number(p[4], prefix) || !number(p[3], first) ||
          !number(v[7], questions) || !checked_add(credit, budget, credit) ||
          !checked_add(spent, setup, spent) || !checked_add(spent, prefix, spent))
        return invalid("invalid protected balance");
      if (first < questions && (f[10] == "0" || p[8] != "0")) ++pending_boxes;
    }
    if (credit >= spent) carry = credit - spent;
    else debt = spent - credit;
    return true;
  }

  bool policy() noexcept {
    const auto stop = field("\"early_stop\":"), transfer = field("\"recycle\":");
    early = stop == "true";
    recycle = transfer == "true";
    if ((!early && stop != "false") || (!recycle && transfer != "false") || (recycle && (!early || !budget)))
      return invalid("invalid continuation policy");
    const char* labels[]{"\"focus\":\"", "\"pair_focus\":\"", "\"split_focus\":\"",
                         "\"limited_focus\":\"", "\"local_focus\":\""};
    for (size_t i = 0; i < 5; ++i)
      if (!csv(labels[i], targets[i])) return false;
    if (budget && targets[1].empty() && targets[3].empty()) return invalid("unused continuation budget");
    string_view ids{};
    if (!csv("\"priority\":\"", ids)) return false;
    while (!ids.empty()) {
      const auto end = ids.find(',');
      const auto token = ids.substr(0, end);
      const auto slash = token.find('/');
      question q{};
      if (slash == string_view::npos || !number(token.substr(0, slash), q.site) ||
          !q.site || q.site > job.source.reference_sequence.size ||
          !number(token.substr(slash + 1), q.states) || !q.states || q.states >= 15)
        return invalid("invalid continuation priority");
      if (!work.take(priority.size())) return false;
      for (const auto& old : priority)
        if (q.site == old.site && q.states == old.states) return invalid("duplicate continuation priority");
      if (!push(priority, q)) return false;
      if (end == string_view::npos) break;
      ids = ids.substr(end + 1);
    }
    return header(schedule, "box\tseed\tmode\tallowance\tsetup\ttrials\tfinish\tspent\tcarry\tdebt\tclosed\n") &&
           header(local, "box\tmask\ttips\tarity\trequired\tforbidden\tactive\tscore\ttrees\trefinements"
                         "\tcells\tprofiles\tjoins\twork\n") && (!v2 || prepare_passes());
  }

  // Only strict descendants constrain a local chart. Cache hits can
  // differ outside this region, but must use the same local decisions.
  bool region_key(const responses& c, const cell& b, bool first) noexcept {
    size_t index = c.offset;
    for (size_t j = b.start; j < b.end; j += width) {
      if (!work.take(width)) return false;
      uint64_t outside{}, missing{};
      for (size_t k = 0; k < width; ++k) {
        outside |= scratch[j+k] & ~trial_mask[k];
        missing |= trial_mask[k] & ~scratch[j+k];
      }
      if (outside || !missing) continue;
      if (first) {
        for (size_t k = 0; k < width; ++k)
          if (!push(regions, scratch[j+k])) return false;
      } else {
        // Match unordered restrictions within the required or banned
        // group. Prior boxes are disjoint with no duplicate masks.
        uint64_t n{}, m{};
        if (!number(c.fixed[3], n) || !number(c.fixed[4], m)) return invalid("invalid local key");
        const auto start = c.offset + (j < b.middle ? 0 : n * width);
        const auto stop = start + (j < b.middle ? n : m) * width;
        bool found{};
        for (size_t k = start; k < stop; k += width) {
          if (!work.take(width)) return false;
          if (!__builtin_memcmp(regions.data() + k, scratch.data() + j, width * sizeof(uint64_t))) {
            found = true;
            break;
          }
        }
        if (!found) return invalid("local key differs from cache source");
      }
      index += width;
    }
    return index <= regions.size() || invalid("invalid local key extent");
  }

  bool unique(string_view states) noexcept {
    size_t lo{}, hi = sorted.size();
    while (lo < hi) {
      const auto mid = lo + (hi - lo) / 2;
      if (!work.take(states.size())) return false;
      const auto cmp = __builtin_memcmp(sorted[mid].data(), states.data(), states.size());
      if (!cmp) return invalid("repeated inside response");
      if (cmp < 0) lo = mid + 1;
      else hi = mid;
    }
    if (!work.take(sorted.size() - lo) || !push(sorted, states)) return false;
    for (size_t j = sorted.size() - 1; j > lo; --j) sorted[j] = sorted[j-1];
    sorted[lo] = states;
    return true;
  }

  // Reconstruct each stem comparison from the authenticated joint
  // responses. These counts describe the local diagnostic only.
  bool profiles(const cell& b, const string_view* f, uint64_t cost) noexcept {
    string_view p[15];
    if (!row(conditional, p)) return false;
    uint64_t total{}, joins{}, outside{};
    if (p[0] != f[0] || p[1] != f[1] || !number(p[13], total) || total < cost)
      return invalid("mislinked conditional chart");
    if (f[1] == "-") {
      for (size_t i = 2; i < 15; ++i)
        if (p[i] != (i == 13 ? f[13] : string_view{"-"})) return invalid("invalid empty conditional chart");
      return true;
    }
    const auto sites = job.source.reference_sequence.size;
    responses c{};
    if (!number(p[2], c.source) || !c.source || c.source > seed || !number(p[3], c.variable) ||
        c.variable > sites || !number(p[4], c.count) || !c.count || !number(p[9], outside) ||
        !number(p[12], joins) || p[7] != f[7] || p[8] != f[8] || p[14].size() != sites)
      return invalid("invalid conditional chart");
    const bool first = c.source == seed;
    if (first) {
      c.offset = regions.size();
      c.rows = inside;
      for (size_t i = 0; i < 12; ++i) c.fixed[i] = f[i+1];
      if (!push(charts, c)) return false;
    } else {
      if (!work.take(charts.size())) return false;
      const responses* cached{};
      for (const auto& a : charts)
        if (a.source == c.source) cached = &a;
      if (!cached || joins || cached->variable != c.variable || cached->count != c.count)
        return invalid("invalid conditional source");
      c = *cached;
      for (size_t i = 0; i < 12; ++i)
        if (c.fixed[i] != f[i+1]) return invalid("inconsistent cached chart");
    }
    if (!region_key(c, b, first)) return false;
    auto decode = [](char ch) noexcept {
      return ch >= '1' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : 0;
    };
    tally open{*this}, reference{*this}, relaxed{*this}, all{*this};
    tally* totals[]{&open, &reference, &relaxed};
    uint64_t best_cost[]{UINT64_MAX, UINT64_MAX, UINT64_MAX};
    sorted.clear();
    for (uint64_t i = 0; i < c.count; ++i) {
      string_view x[5];
      if (!row(c.rows, x)) return false;
      uint64_t score{};
      if (!equals(x[0], c.source) || !equals(x[1], i + 1) || !number(x[2], score) ||
          !decimal(x[3]) || x[4].size() != sites || score > UINT64_MAX - sites ||
          outside > UINT64_MAX - score - sites)
        return invalid("invalid inside response");
      if ((first && !unique(x[4])) || !all.add(x[3]) || !work.take(sites)) return false;
      uint64_t values[]{score, score, score + outside};
      const auto& g = job.source;
      for (size_t j = 0; j < sites; ++j) {
        const auto state = decode(x[4][j]), other = decode(p[14][j]);
        if (!state || !other) return invalid("invalid response state mask");
        const auto ch = g.strings[g.reference_sequence.offset + j] | 32;
        const auto ref = ch == 'a' ? 1 : ch == 'c' ? 2 : ch == 'g' ? 4 : 8;
        values[1] += !(state & ref);
        values[2] += !(state & other);
      }
      for (size_t k = 0; k < 3; ++k) {
        if (values[k] > best_cost[k]) continue;
        if (values[k] < best_cost[k]) totals[k]->digits.clear();
        best_cost[k] = values[k];
        if (!totals[k]->add(x[3])) return false;
      }
    }
    if (first) inside = c.rows;
    return (equals(p[5], best_cost[0]) && !open.compare(p[6]) &&
            equals(p[7], best_cost[1]) && !reference.compare(p[8]) &&
            equals(p[10], best_cost[2]) && !relaxed.compare(p[11]) && all.compare(f[9]) <= 0) ||
           invalid("inconsistent conditional optima");
  }

  // Local scores are diagnostics. Bind the row to a required subtree
  // and count its strict internal constraints without repricing it.
  bool diagnostic(const cell& b) noexcept {
    string_view f[14];
    if (!row(local, f)) return false;
    uint64_t cost{};
    if (!equals(f[0], seed) || !number(f[13], cost) || !cost) return invalid("mislinked local chart");
    if (f[1] == "-") {
      for (size_t k = 2; k < 13; ++k)
        if (f[k] != "-") return invalid("invalid empty local chart");
      return !v2 || profiles(b, f, cost);
    }
    trial_mask.clear();
    if (!mask(f[1], trial_mask) || !work.take(width)) return false;
    size_t size{}, required{}, forbidden{};
    for (auto word : trial_mask) size += __builtin_popcountll(word);
    bool found{};
    for (size_t i = b.start; i < b.end; i += width) {
      if (!work.take(width)) return false;
      uint64_t outside{}, missing{};
      for (size_t w = 0; w < width; ++w) {
        outside |= scratch[i + w] & ~trial_mask[w];
        missing |= trial_mask[w] & ~scratch[i + w];
      }
      if (outside) continue;
      if (!missing) found |= i < b.middle;
      else if (i < b.middle) ++required;
      else ++forbidden;
    }
    uint64_t arity{}, active{}, value{};
    if (!found || size > 20 || !equals(f[2], size) || !number(f[3], arity) ||
        arity < 2 || arity > local_arity_limit || arity > size ||
        !equals(f[4], required) || !equals(f[5], forbidden) ||
        !number(f[6], active) || active > job.source.reference_sequence.size || !number(f[7], value) ||
        !decimal(f[8]) || !decimal(f[9]) || smaller(f[9], f[8]) || !number(f[10], value) ||
        !number(f[11], value) || !number(f[12], value)) return invalid("invalid local chart");
    return !v2 || profiles(b, f, cost);
  }

  bool focused(const sweep& s) noexcept {
    const char* modes[]{"single", "pair", absence_prefix ? "chain" : "split", "limited"};
    if (!work.take(5 * 21)) return false;
    for (size_t i = 0; i < 5; ++i) {
      auto& ids = targets[i];
      bool selected{};
      if (!ids.empty()) {
        const auto token = ids.substr(0, 21);
        const auto end = token.find(',');
        uint64_t next{};
        if (!number(token.substr(0, end), next) || next < seed) return invalid("invalid continuation focus");
        selected = next == seed;
        if (selected) ids = end == string_view::npos ? string_view{} : ids.substr(end + 1);
      }
      if (i < 4) {
        if (selected != (s.mode == modes[i])) return invalid("incorrect continuation focus");
      } else if (selected && !diagnostic(inherited[0])) return false;
    }
    return true;
  }

  bool passes_account(sweep& s, uint64_t finish) noexcept {
    string_view p[10];
    if (!row(passes, p)) return false;
    uint64_t build{}, order{}, setup{}, share{};
    if (!equals(p[0], seed) || !number(p[1], build) || !number(p[2], order) ||
        !checked_add(build, order, setup) || setup != s.setup || (s.questions && (!build || !order)) ||
        !number(p[3], s.first) || s.first > s.count || !number(p[4], s.prefix_cost) ||
        bool(s.first) != bool(s.prefix_cost) || s.prefix_cost > s.cost ||
        !equals(p[8], s.count - s.first) || !equals(p[9], s.cost - s.prefix_cost) ||
        !equals(p[5], reserve ? carry : 0) || !equals(p[6], reserve ? debt : 0))
      return invalid("invalid continuation pass costs");
    if (reserve && s.mode == "limited") {
      const auto limit = s.questions < reserve ? s.questions : reserve;
      const bool closed = s.expected_closed && s.first == s.count;
      if (!s.parent || s.first > limit || (s.first < limit && !closed))
        return invalid("invalid protected trial count");
      if (!closed && s.first < s.questions) {
        if (!pending_boxes) return invalid("surplus protected visit");
        share = carry / pending_boxes--;
      }
      if (!checked_add(s.setup, s.prefix_cost, s.allowance) || !checked_add(s.allowance, share, s.allowance))
        return invalid("protected allowance overflow");
      const auto extra = s.cost - s.prefix_cost + finish;  // already checked by account
      if (carry >= extra) carry -= extra;
      else {
        if (!checked_add(debt, extra - carry, debt)) return invalid("protected debt overflow");
        carry = 0;
      }
    } else if (s.first || s.prefix_cost) return invalid("unexpected protected tests");
    return equals(p[7], share) || invalid("incorrect protected share");
  }

  // A budgeted visit may begin in debt. Apply its credit before setup,
  // preserving any residual debt, then charge the complete visit once.
  bool account(sweep& s) noexcept {
    string_view f[11];
    if (!row(schedule, f)) return false;
    const auto previous = origin;
    uint64_t finish{}, spent{};
    if (!equals(f[0], seed) || !number(f[1], origin) || !origin || origin > SIZE_MAX || origin < previous ||
        f[2] != s.mode || !number(f[4], s.setup) || !equals(f[5], s.cost) || !number(f[6], finish) ||
        bool(s.setup) != bool(s.parent) || bool(finish) != bool(s.parent) ||
        !checked_add(s.setup, s.cost, spent) || !checked_add(spent, finish, spent) ||
        !equals(f[7], spent) || !flag(f[10])) return invalid("invalid continuation schedule");
    s.expected_closed = f[10] == "1";
    if (v2 && !passes_account(s, finish)) return false;
    if (!reserve && budget && (s.mode == "pair" || s.mode == "limited")) {
      uint64_t credit{};
      if (!checked_add(budget, carry, credit)) return invalid("continuation credit overflow");
      if (credit >= debt) {
        s.allowance = credit - debt;
        debt = 0;
      } else debt -= credit;
      carry = 0;
      if (recycle) {
        if (s.allowance >= spent) carry = s.allowance - spent;
        else if (!checked_add(debt, spent - s.allowance, debt)) return invalid("continuation debt overflow");
      }
    }
    return (equals(f[3], s.allowance) && equals(f[8], carry) && equals(f[9], debt)) ||
           invalid("incorrect continuation balance");
  }

  bool query(const string_view* f, size_t rank) noexcept {
    question q{0, 0, f[2]};
    if (!number(f[0], q.site) || !q.site || q.site > job.source.reference_sequence.size ||
        !number(f[1], q.states) || !q.states || q.states >= 15 || rank > menu.size())
      return invalid("invalid disjoint question");
    if (rank == menu.size()) {
      trial_mask.clear();
      return mask(q.key, trial_mask) && push(menu, q);
    }
    const auto& old = menu[rank];
    return (old.site == q.site && old.states == q.states && old.key == q.key) ||
           invalid("inconsistent disjoint question rank");
  }

  // Promoted pairs are no longer a simple prefix of the balanced order.
  // Intern observed questions by site and state bits. Their clade masks
  // must be consistent across both tiers.
  bool promoted(const string_view* f, size_t& index, size_t& order) noexcept {
    uint64_t site{}, states{};
    if (!number(f[0], site) || !number(f[1], states)) return invalid("invalid promoted question");
    if (!work.take(menu.size()) || !work.take(priority.size())) return false;
    for (index = 0; index < menu.size(); ++index)
      if (menu[index].site == site && menu[index].states == states) break;
    for (order = 0; order < priority.size(); ++order)
      if (priority[order].site == site && priority[order].states == states) break;
    return query(f, index);
  }

  bool tier(const string_view* f, const sweep& s, uint64_t trial, size_t& previous) noexcept {
    size_t i{}, j{}, a{}, b{};
    if (!promoted(f, i, a)) return false;
    if (s.mode != "pair") {
      if (i != trial || a < previous) return invalid("repeated or misordered promoted trial");
      previous = a;
      return true;
    }
    if (!promoted(f + 3, j, b)) return false;
    const size_t pass = a == priority.size() && b == priority.size();
    if (pass < previous || menu.size() > s.questions || i == j || f[2] == f[5])
      return invalid("invalid promoted pair tier");
    previous = pass;
    const requested_pair next{i < j ? i : j, i < j ? j : i};
    if (!work.take(pairs.size())) return false;
    for (const auto& pair : pairs)
      if (pair.first == next.first && pair.second == next.second) return invalid("repeated promoted pair");
    return push(pairs, next);
  }

  // Without promotion the pair order is j then i < j. Even when the
  // order changes, these indices still count the remaining trials.
  bool probe(sweep& s, string_view mass) noexcept {
    if (s.mode == "chain")
      return (!s.count && !s.cost && !s.stopped && !s.expected_closed) ||
             invalid("unexpected trial in absence chain");
    const bool paired = s.mode == "pair", split = s.mode == "split";
    const bool limited = budget && (paired || s.mode == "limited");
    const auto exhausted = [&](uint64_t used) noexcept {
      return limited && (s.setup >= s.allowance || used >= s.allowance - s.setup);
    };
    uint64_t spent{};
    size_t i{}, j = paired ? 1 : 0, order{};
    menu.clear();
    pairs.clear();
    tally cells{*this};
    for (uint64_t t = 0; t < s.count; ++t) {
      string_view f[18];
      if (!row(trials, f)) return false;
      uint64_t flags{}, cost{};
      if (j >= s.questions || exhausted(spent) || (early && s.closed) || (split && t) ||
          !equals(f[0], s.parent) || !equals(f[1], t + 1) || !number(f[16], flags) || flags > 15 ||
          !number(f[17], cost) || !cost || cost > UINT64_MAX - spent)
        return invalid("invalid disjoint trial");
      spent += cost;
      if (t + 1 == s.first && spent != s.prefix_cost) return invalid("incorrect protected prefix work");
      if (!paired && (f[5] != "0" || f[6] != "0" || f[7] != "-" || f[9] != "0" || f[11] != "0"))
        return invalid("invalid disjoint singleton");
      if (!split && !priority.empty()) {
        if (!tier(f + 2, s, t, order)) return false;
      } else {
        if (!query(f + 2, paired ? i : j) || (paired && !query(f + 5, j))) return false;
        if (paired && f[4] == f[7]) return invalid("repeated disjoint pair mask");
      }

      cells.digits.clear();
      unsigned occupied{};
      for (unsigned k = 0; k < 4; ++k) {
        const auto count = f[8 + k];
        const bool rejected = flags & (1u << k);
        if (count == "0") {
          if (f[12 + k] != "0" || rejected) return invalid("priced an empty trial answer");
          continue;
        }
        occupied |= 1u << k;
        if (!decimal(count)) return invalid("invalid trial mass");
        if (!cells.add(count) || !proof(f[12 + k], rejected)) return false;
      }
      if (!(occupied & 3) || !(occupied & 12) || (paired && (!(occupied & 5) || !(occupied & 10))) ||
          cells.compare(mass)) return invalid("inconsistent disjoint trial counts");
      if (paired && history) {
        const auto start = work.used, offset = history->masks.size();
        if (!mask(f[4], history->masks) || !mask(f[7], history->masks) ||
            !push(history->rows, paired_history::observation{origin, offset, occupied, unsigned(flags)}))
          return false;
        history->capture += work.used - start;
      }
      s.excluded |= flags != 0;
      s.closed |= occupied == flags;
      if (split) {
        s.yes = f[8];
        s.no = f[10];
      }
      if (!paired || ++i == j) {
        ++j;
        i = 0;
      }
      ++tests;
    }
    const bool pending = j < s.questions && !(split && s.count) && !(early && s.closed);
    return (spent == s.cost && pending == s.stopped && (!pending || exhausted(spent)) &&
            (!resumed || s.closed == s.expected_closed)) || invalid("inconsistent disjoint stopping point");
  }

  bool child(const cell& b, const cell& parent, const sweep& s, bool yes) noexcept {
    const auto n = parent.middle - parent.start, m = parent.end - parent.middle;
    const auto dn = b.middle - b.start, dm = b.end - b.middle;
    if (!work.take(n + m)) return false;
    const auto* p = scratch.data();
    if (dn < n || dm < m || (dn == n && dm == m) ||
        (n && __builtin_memcmp(p + b.start, p + parent.start, n * sizeof(uint64_t))) ||
        (m && __builtin_memcmp(p + b.middle, p + parent.middle, m * sizeof(uint64_t))))
      return invalid("disjoint child did not refine its parent");
    if (s.mode != "split") return true;
    if (!work.take(width)) return false;
    // The split trial uses exactly one question, still in trial_mask.
    return (dn - n == (yes ? width : 0) && dm - m == (yes ? 0 : width) &&
            b.mass == (yes ? s.yes : s.no) &&
            !__builtin_memcmp(p + (yes ? b.start + n : b.middle + m), trial_mask.data(),
                              width * sizeof(uint64_t))) || invalid("invalid complementary child");
  }

  // Chain children partition by the first present clade. The first
  // positive branch is nonempty. Subsequent branches may skip impossible
  // hits, but every later child must exclude each earlier hit in order.
  // Any nonempty all-absent tail is last, with its own rejecting price.
  bool chain_child(const cell& b, const cell& parent, const cell& previous,
                   uint64_t limit, bool last) noexcept {
    const auto n = parent.middle - parent.start, m = parent.end - parent.middle;
    const auto added = b.middle - b.start - n, bans = b.end - b.middle - m;
    const auto depth = bans / width;
    const bool tail = !added;
    if (tail ? (!last || !b.rejected || !depth || depth > limit ||
                (depth != limit && (depth & (depth - 1)))) :
               (added != width || depth >= limit))
      return invalid("invalid absence chain branch");
    if (!previous.id) return !bans || invalid("missing first absence chain branch");
    const auto prefix = previous.end - previous.middle - m;
    if (!work.take(prefix + width)) return false;
    const auto* p = scratch.data();
    return (bans > prefix &&
            (!prefix || !__builtin_memcmp(p + b.middle + m, p + previous.middle + m,
                                          prefix * sizeof(uint64_t))) &&
            !__builtin_memcmp(p + b.middle + m + prefix, p + previous.start + n,
                              width * sizeof(uint64_t))) || invalid("misordered absence chain");
  }

  bool visit() noexcept {
    string_view v[14];
    ++round;
    if (!row(visits, v)) return false;
    const auto previous = seed, before = live.roots.size();
    uint64_t cuts{}, count{}, fresh{};
    sweep s{};
    s.mode = v[6];
    s.stopped = v[10] == "1";
    if (!number(v[0], seed) || seed <= previous || seed > SIZE_MAX || !decimal(v[1]) ||
        !number(v[2], cuts) || cuts > UINT64_MAX - clauses || (resumed && cuts) || !number(v[3], count) ||
        !decimal(v[4], true) || smaller(v[1], v[4]) || (!cuts && (count != 1 || v[1] != v[4])) ||
        !number(v[5], s.parent) || !number(v[7], s.questions) || !number(v[8], s.count) ||
        !number(v[9], s.cost) || !flag(v[10]) || !number(v[11], fresh) || !decimal(v[13], true) ||
        (s.mode != "carry" && s.mode != "single" && s.mode != "split" &&
         !(absence_prefix && s.mode == "chain") &&
         s.mode != "pair" && s.mode != "limited") || (s.mode == "limited" && !budget))
      return invalid("invalid disjoint visit");
    clauses += cuts;
    inherited.clear();
    scratch.clear();
    tally subtotal{*this}, kept{*this}, children{*this};
    cell chosen{};
    for (uint64_t i = 0; i < count; ++i) {
      cell b{};
      if (!box(0, b) || !subtotal.add(b.mass) || !push(inherited, b)) return false;
      if (s.mode != "carry" && !b.rejected && smaller(chosen.mass, b.mass)) chosen = b;
    }
    if (subtotal.compare(v[4]) || s.parent != chosen.id || (!s.parent && s.questions))
      return invalid("incorrect inherited mass or selected parent");
    if (resumed) {
      if (!focused(s) || !account(s)) return false;
    } else {
      origin = seed;
      s.allowance = budget;
    }
    if (!probe(s, chosen.mass)) return false;

    // A nonempty rejection set replaces its parent even if the remaining
    // conjunction is impossible and produced no children. A split always
    // replaces the tested parent with both complementary answers.
    const bool split = s.mode == "split" && s.count;
    const bool chain = s.mode == "chain" && fresh;
    const auto limit = s.questions < absence_prefix ? s.questions : absence_prefix;
    const bool replaced = split || chain || s.excluded;
    if ((!replaced && fresh) || (split && fresh != 2) ||
        (chain && (fresh < 2 || fresh - 1 > limit))) return invalid("incorrect disjoint replacement");
    if (resumed && s.closed && (v[12] != "0" || (!split && fresh)))
      return invalid("continuation retained a directly excluded family");
    for (const auto& b : inherited) {
      if (!work.take()) return false;
      if (!(replaced && b.id == chosen.id) && !retain(b, kept)) return false;
    }
    cell prior_child{};
    for (uint64_t i = 0; i < fresh; ++i) {
      cell b{};
      if (!box(s.parent, b) || !child(b, chosen, s, !i) ||
          (chain && !chain_child(b, chosen, prior_child, limit, i + 1 == fresh)) ||
          !children.add(b.mass) || !retain(b, kept))
        return false;
      prior_child = b;
    }
    if (replaced && (split || chain ? children.compare(chosen.mass) != 0 : children.compare(chosen.mass) >= 0))
      return invalid("incorrect disjoint replacement mass");
    if (!equals(v[12], live.roots.size() - before) || kept.compare(v[13]) || smaller(v[4], v[13]))
      return invalid("incorrect disjoint terminal counts");
    return initial.add(v[1]) && prior.add(v[4]) && residual.add(v[13]);
  }

  bool total(string_view label, const tally& sum) const noexcept {
    const auto value = field(label);
    if (value.size() < 3 || !value.starts_with("\"") || !value.ends_with("\"")) return false;
    const auto n = value.substr(1, value.size() - 2);
    return decimal(n, true) && !sum.compare(n);
  }

  // A fork creates opposite decisions on one explicit mask. Every
  // descendant retains that decision, including across earlier sweeps.
  // Require a separator for each pair of terminals, indexing at most
  // 64 earlier families at a time to keep scratch storage linear.
  bool separated() noexcept {
    struct label {
      size_t offset;
      uint64_t need{}, ban{};
    };
    buffer<label> index{job.memory, true};
    const auto* masks = live.masks.data();
    for (size_t start = 0; start < live.roots.size(); start += 64) {
      index.clear();
      uint64_t earlier{};
      for (size_t i = start; i < live.roots.size(); ++i) {
        if (!work.take()) return false;
        const auto& r = live.roots[i];
        const auto bit = i - start < 64 ? uint64_t{1} << (i - start) : 0;
        uint64_t apart{};
        for (size_t j = 0; j < r.required + r.forbidden; ++j) {
          if (!work.take()) return false;
          const auto offset = r.begin + j * width;
          size_t k{};
          for (; k < index.size(); ++k) {
            if (!work.take(width)) return false;
            if (!__builtin_memcmp(masks + offset, masks + index[k].offset, width * sizeof(uint64_t))) break;
          }
          if (k == index.size()) {
            if (!bit) continue;
            if (!push(index, label{offset})) return false;
          }
          auto& key = index[k];
          if ((key.need | key.ban) & bit) return invalid("duplicate decision in disjoint terminal");
          apart |= j < r.required ? key.ban : key.need;
          (j < r.required ? key.need : key.ban) |= bit;
        }
        if (apart != earlier) return invalid("disjoint terminals lack a separating decision");
        earlier |= bit;
      }
    }
    return true;
  }

  bool parse() noexcept {
    const uint64_t scans = v2 ? 40 : resumed ? 36 : 24;
    if (report.size() > UINT64_MAX / scans || !work.take(scans * report.size())) return false;
    const string_view prefix = v2 ? continuation_v2 :
                               resumed ? "{\"schema\":\"larch3.continuation.v1\",\"source_sha256\":\""
                                       : "{\"schema\":\"larch3.disjoint.v1\",\"source_sha256\":\"";
    const auto partitioned = field("\"partitioned\":");
    controls = partitioned == "true";
    if (report.size() < prefix.size() + 64 || !report.starts_with(prefix) ||
        report.substr(prefix.size(), 64) != string_view{job.pin} ||
        !report.substr(prefix.size() + 64).starts_with("\",") || !report.ends_with("}\n") ||
        !equals(field("\"ceiling\":"), ceiling) || (!controls && partitioned != "false") ||
        field("\"conditional\":") != (job.opts.if_better ? "true" : "false") ||
        !number(field("\"probe_work\":"), budget)) return invalid("incompatible disjoint report");
    if (!header(boxes, "id\tseed\tparent\trequired\tforbidden\tmass\tarity\ttypes\tmax_cells\tproof"
                       "\trejected\tscore\ttrees\n") ||
        !header(trials, "parent\ttest\tfirst_site\tfirst_states\tfirst_mask\tsecond_site\tsecond_states"
                        "\tsecond_mask\tyy_mass\tyn_mass\tny_mass\tnn_mass\tyy_proof\tyn_proof\tny_proof"
                        "\tnn_proof\trejected\twork\n") ||
        !header(visits, "seed\tinitial\tclauses\tboxes\tinherited\tparent\tmode\tquestions\ttests\twork"
                        "\tstopped\tfinal\topen\tresidual\n") ||
        !header(best, "record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n\tpacked_d"
                      "\trejected\twork\tpacking\n") ||
        !header(variants, "proof\twinner\tn0\td0\tn1\td1\tn2\td2\tn3\td3\twork\n") ||
        !header(common, "site\tstates\tbinary\tmask\trequired\tforbidden\n") ||
        (resumed && !policy())) return false;
    while (!visits.empty())
      if (!visit()) return false;
    if (!boxes.empty() || !trials.empty() || !schedule.empty() || !local.empty() || !passes.empty() ||
        !conditional.empty() || !inside.empty() || pending_boxes)
      return invalid("surplus disjoint records");
    for (auto list : targets)
      if (!list.empty()) return invalid("unknown continuation focus");
    if (!common_proof()) return false;
    if (v2) {
      const auto cells = field("\"max_cells\":");
      if (cells.size() != largest.size() + 2 || !cells.starts_with("\"") || !cells.ends_with("\"") ||
          cells.substr(1, largest.size()) != largest || !equals(field("\"pricing_work\":"), price_work))
        return invalid("inconsistent continuation price or cell maximum");
    }
    if (!best.empty() || !variants.empty() || !equals(field("\"roots\":"), round) ||
        !equals(field("\"clauses\":"), clauses) || !equals(field("\"boxes\":"), id) ||
        !equals(field("\"open\":"), live.roots.size()) || !equals(field("\"tests\":"), tests) ||
        !equals(field("\"proofs\":"), proofs) || !total("\"initial\":", initial) ||
        !total("\"inherited\":", prior) || !total("\"residual\":", residual))
      return invalid("inconsistent disjoint totals");
    return separated() && work.take(0);
  }
};

template<size_t N>
bool read(run& job, string_view result_json, size_t tips, uint64_t ceiling,
          adaptive_inputs& seeds, buffer<size_t>& origins, paired_history* history = nullptr) noexcept {
  if (!job.opts.extend || !job.opts.reuse || result_json.empty() || tips < 2 || tips > SIZE_MAX / 2)
    return fail(job.err, errc::invalid_graph, 0, "invalid disjoint inputs");
  buffer<uint8_t> raw[N];
  string_view data[N + 1]{result_json};
  if (!pinned(job, true, data, raw)) return false;
  terminal_reader r{{job, tips, (tips - 1) / 64 + 1, data[1], data[5], data[6], data[7], true},
                    data[2], data[3], data[4]};
  if constexpr (N == 12) {
    r.history = history;
    r.resumed = true;
    r.schedule = data[8];
    r.local = data[9];
    r.v2 = data[1].starts_with(continuation_v2);
    r.check_modes = r.v2;
    r.passes = data[10];
    r.conditional = data[11];
    r.inside = data[12];
  }
  r.ceiling = ceiling;
  if (!r.parse()) return false;
  seeds = static_cast<adaptive_inputs&&>(r.live);
  origins = static_cast<buffer<size_t>&&>(r.origins);
  return true;
}

}  // namespace

bool read_terminals(run& job, string_view result_json, size_t tips, uint64_t ceiling,
                    adaptive_inputs& seeds, buffer<size_t>& origins) noexcept {
  return read<7>(job, result_json, tips, ceiling, seeds, origins);
}

bool read_continuation(run& job, string_view result_json, size_t tips, uint64_t ceiling,
                       adaptive_inputs& seeds, buffer<size_t>& origins, paired_history* history) noexcept {
  return read<12>(job, result_json, tips, ceiling, seeds, origins, history);
}

}  // namespace matsen::larch3::family_commands
