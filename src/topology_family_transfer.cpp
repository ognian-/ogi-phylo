#include "topology_family_transfer.hpp"

#include "topology_certify_conflict.hpp"
#include "topology_family_premise.hpp"
#include "topology_family_transfer_projection.hpp"

namespace matsen::family {
namespace {

using ogi::string_view;
using larch3::family_commands::premise::number;
constexpr uint64_t receipt_scale = 100'000'000;

bool less(price_origin x, price_origin y) noexcept {
  if (x.first != y.first) return x.first < y.first;
  if (x.second != y.second) return x.second < y.second;
  return x.third < y.third;
}

size_t locate(const buffer<price_origin>& keys, price_origin x) noexcept {
  size_t lo{}, hi = keys.size();
  while (lo < hi) {
    auto mid = lo + (hi - lo) / 2;
    if (less(keys[mid], x)) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

bool parse_key(string_view text, price_origin& key) noexcept {
  uint64_t a{}, b{}, c{};
  const bool triangle = text.starts_with("g");
  if (triangle) text = text.substr(1);
  const auto sep = text.find('+');
  if (!number(text.substr(0, sep), a)) return false;
  if (sep != string_view::npos) {
    text = text.substr(sep + 1);
    const auto end = text.find('+');
    if (!a || !number(text.substr(0, end), b) || !b || triangle != (end != string_view::npos) ||
        (triangle && (!number(text.substr(end + 1), c) || !c))) return false;
  } else if (triangle) return false;
  if (a > SIZE_MAX || b > SIZE_MAX || c > SIZE_MAX) return false;
  key = {size_t(a), size_t(b), 0, size_t(c)};
  return true;
}

template<class Visit>
bool terms(string_view text, Visit visit) noexcept {
  while (true) {
    const auto comma = text.find(',');
    const auto item = text.substr(0, comma);
    const auto eq = item.find('=');
    uint64_t v{};
    if (!eq || eq == string_view::npos || !number(item.substr(eq + 1), v) || !v ||
        !visit(item.substr(0, eq), v)) return false;
    if (comma == string_view::npos) return true;
    text = text.substr(comma + 1);
  }
}

struct active_row {
  size_t index{};
  uint64_t gap{}, value{};
};

struct coordinate {
  uint64_t copies{}, value{}, charge{};
};

bool add_product(uint64_t& sum, uint64_t x, uint64_t y) noexcept {
  uint64_t product{};
  return checked_mul(x, y, product) && checked_add(sum, product, sum);
}

}  // namespace

size_t transfer_index(const buffer<price_origin>& bank, price_origin key) noexcept {
  if (key.bound) return SIZE_MAX;
  const auto i = locate(bank, key);
  return i == bank.size() || less(key, bank[i]) ? SIZE_MAX : i;
}

// Both kinds of witness use the same reduced rows. Every variable is
// indexed by the first original site of an equal partition, including
// the reference. One unit of excess therefore costs its multiplicity.
bool check_transfer(transfer_receipt& claim, const slack_rows& rows,
                    const buffer<price_origin>& keys, const buffer<uint64_t>& floors,
                    const topology_certify_detail::conflict_basis& groups, uint64_t ceiling,
                    memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  buffer<active_row> active{memory, true};
  buffer<coordinate> site{memory, true};
  const auto& bank = claim.bank;
  if (!work.take(bank.size()) || !work.take(floors.size()) || !active.resize(bank.size(), err) ||
      !site.resize(floors.size(), err)) return false;
  const auto invalid = [&](size_t i, const char* text) noexcept {
    return fail(err, errc::invalid_graph, i, text);
  };
  const auto slot = [&](size_t i) noexcept {
    const auto g = groups.site_group[i];
    return g < groups.groups.size() ? size_t(groups.groups[g].site - 1) : i;
  };
  const auto lookup_cost = 1u + 64u - unsigned(__builtin_clzll(bank.size() | 1));
  size_t used{};
  for (size_t j = 0; j < keys.size(); ++j) {
    if (!work.take(lookup_cost)) return false;
    // Local two-character hierarchy rows have a different provenance.
    const auto i = transfer_index(bank, keys[j]);
    if (i == SIZE_MAX) continue;
    const auto& row = rows.rows[j];
    if (!work.take(row.count)) return false;
    uint64_t paid{};
    for (size_t k = 0; k < row.count; ++k) {
      const auto t = rows.terms[row.first + k];
      if (!add_product(paid, t.coefficient, floors[t.site]))
        return invalid(i, "transfer floor overflow");
    }
    if (paid >= row.rhs) continue;
    if (active[i].gap) return invalid(i, "duplicate transfer constraint");
    active[i] = {j, row.rhs - paid};
    ++used;
    if (!work.take(row.count)) return false;
    for (size_t k = 0; k < row.count; ++k) {
      const auto t = rows.terms[row.first + k].site;
      const auto g = groups.site_group[t];
      site[slot(t)].copies = g < groups.groups.size() ? groups.capacities[g] : 1;
    }
  }
  if (claim.proposal) claim.active = used;
  if (used != claim.active) return invalid(used, "wrong active transfer row count");
  using wide = __uint128_t;
  const bool strict = claim.direct > wide(ceiling) * claim.direct_den;
  if (claim.kind == "direct")
    return (strict && claim.numerator == claim.direct && claim.denominator == claim.direct_den &&
            claim.certificate == "-") || invalid(used, "invalid direct transfer price");
  const bool dual = claim.kind != "primal";
  const auto scale = claim.denominator;
  if (claim.proposal) {
    if (!scale || strict || (claim.kind != "dual" && claim.kind != "open") ||
        !work.take(claim.proposal->size())) return invalid(used, "invalid transfer proposal");
    for (auto item : *claim.proposal) {
      if (item.row >= active.size() || !item.mass || !active[item.row].gap || active[item.row].value)
        return invalid(item.row, "foreign or duplicated proposed row");
      active[item.row].value = item.mass;
    }
  } else {
    if ((dual ? claim.kind != "dual" : strict) || scale != receipt_scale)
      return invalid(used, "invalid transfer witness kind or scale");
    if (!work.take(claim.certificate.size())) return false;
    if (claim.certificate != "-" && !terms(claim.certificate, [&](string_view key, uint64_t v) noexcept {
          if (dual) {
            price_origin id{};
            if (!parse_key(key, id) || !work.take(lookup_cost)) return false;
            const auto i = locate(bank, id);
            if (i == bank.size() || less(id, bank[i]) || !active[i].gap || active[i].value) return false;
            active[i].value = v;
          } else {
            uint64_t s{};
            if (!number(key, s) || !s || s > site.size() || !site[s - 1].copies || site[s - 1].value)
              return false;
            site[s - 1].value = v;
          }
          return true;
        })) return invalid(used, "invalid or duplicated transfer weight");
  }
  uint64_t objective{};
  if (!checked_mul(claim.base, scale, objective))
    return invalid(used, "transfer base overflow");
  if (!work.take(active.size())) return false;
  for (const auto& a : active) {
    if (!a.gap) continue;
    const auto& row = rows.rows[a.index];
    if (!work.take(row.count)) return false;
    uint64_t credit{};
    for (size_t k = 0; k < row.count; ++k) {
      const auto& t = rows.terms[row.first + k];
      auto& x = site[slot(t.site)];
      if (!add_product(dual ? x.charge : credit, t.coefficient, dual ? a.value : x.value))
        return invalid(a.index, "transfer arithmetic overflow");
    }
    if (dual ? !add_product(objective, a.gap, a.value) : credit < wide(a.gap) * scale)
      return invalid(a.index, "transfer objective overflow or infeasible primal");
  }
  if (!work.take(site.size())) return false;
  for (const auto& x : site) {
    if (dual ? x.charge > wide(scale) * x.copies : !add_product(objective, x.copies, x.value))
      return invalid(used, "transfer capacity exceeded or primal overflow");
  }
  return (objective == claim.numerator && (objective > wide(ceiling) * scale) == (claim.kind == "dual")) ||
         invalid(used, "wrong transfer objective or direction");
}

}  // namespace matsen::family

namespace matsen::larch3::family_commands {
namespace {

constexpr string_view receipt_header =
    "box\tabsent\tactive_rows\tkind\tnumerator\tdenominator\tcertificate\n";
constexpr string_view donor_header =
    "record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n\tpacked_d\trejected\twork\tpacking\n";
constexpr string_view matched_header = "box\tgrow\tbundle\tomissions\tcombine\tpriority\n";
constexpr string_view supplied_header = "box\tomissions\tcombine\treserve\n";
constexpr string_view adaptive_header = "box\tgrow\tbundle\tomissions\tcombine\trefine\tpriority\n";
constexpr string_view queue_header = "box\tpiece\trequired\tforbidden\tmass\tmax_cells\tranking\tpolicy\n";
constexpr string_view projection_header = "box\tpiece\trequired\tforbidden\tmass\tmax_cells\tranking\tprojection\n";
constexpr unsigned capacity = 32;
constexpr const char* labels[] = {"input", "prefix", "singles", "pairs", "triples", "joint"};

struct stage {
  natural mass{}, cells{};
  size_t pieces{}, probes{};
  uint64_t pricing{}, counting{};
};

struct question {
  string_view name;
  const uint64_t* mask;
};

struct study {
  priced_extension& s;
  run& job{s.job};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math& math{s.totals};
  memory_budget& memory{job.memory};
  premise::tables reader{job, s.input.leaves, s.width, {}, {}, {}, {}, true};
  buffer<price_origin> bank{memory, true};
  buffer<uint64_t> masks{memory, true};
  question priority[capacity]{};
  unsigned n{};
  byte_sink prices{}, clauses{}, counts{}, pieces{};
  size_t tested{}, strict{}, selected{}, custom{}, hits[4]{};
  stage all[6]{};
  byte_sink screen{}, joint{};
  unsigned end{4};
  size_t scanned{}, enlarged{}, joint_tests{}, joint_strict{};
  uint64_t screen_work{}, joint_work{};
  bool growing{}, bundles{}, matched{}, supplied{}, adaptive{};
  size_t refined{}, rare_hits{};
  size_t omission_tests{}, products{}, product_strict{}, combined{};
  uint64_t menu_work{}, bank_work{}, transfer_work{};
  hash_text best_pin{}, absent_pin{}, receipt_pin{};
  bool automatic{}, queued{}, projected{};
  byte_sink projection{};

  bool invalid(size_t id, const char* message) noexcept {
    return err.code != errc::none ? false : s.invalid(id, message);
  }

  bool digest(string_view text, hash_text& pin) noexcept {
    ogi::sha256_digest hash{};
    if (text.size() > UINT64_MAX / 8 || !work.take(text.size()) ||
        !ogi::sha256({reinterpret_cast<const uint8_t*>(text.data()), text.size()}, hash))
      return false;
    format_hash(hash, pin);
    return true;
  }

  // Read only row names. A foreign donor weight, bound or rejection
  // has no authority in any of the receiving propositions.
  bool donors(const char* name, hash_text& pin) noexcept {
    buffer<uint8_t> bytes{memory, true};
    string_view table;
    if (!job.premise(name, bytes, table) || !digest(table, pin) ||
        !reader.header(table, donor_header)) return false;
    while (!table.empty()) {
      string_view f[12];
      if (!reader.row(table, f)) return false;
      if (f[11].empty() || f[11] == "-" || f[11].starts_with("!")) continue;
      if (!terms(f[11], [&](string_view key, uint64_t) noexcept {
            if (key.starts_with("h")) return true;
            price_origin id{};
            if (!parse_key(key, id) || !work.take(65)) return false;
            const auto i = locate(bank, id);
            if (i < bank.size() && !less(id, bank[i])) return true;
            if (!work.take(bank.size() - i) || !reader.push(bank, id)) return false;
            for (size_t j = bank.size() - 1; j > i; --j) bank[j] = bank[j - 1];
            bank[i] = id;
            return true;
          })) return invalid(bank.size(), "invalid transfer row name");
    }
    return true;
  }

  bool preferences(string_view list) noexcept {
    const auto start = work.used;
    n = 0;
    masks.clear();
    if (!work.take(list.size()) || s.width > SIZE_MAX / capacity ||
        !work.take(capacity * s.width) || !masks.resize(capacity * s.width, err)) return false;
    while (true) {
      auto comma = list.find(',');
      auto item = list.substr(0, comma);
      auto slash = item.find('/');
      uint64_t site{}, states{};
      if (n == capacity || slash == string_view::npos ||
          !premise::number(item.substr(0, slash), site) || !site || site > s.input.sites ||
          !premise::number(item.substr(slash + 1), states) || !states || states > 14)
        return invalid(n, "expected up to 32 transfer priorities site/states");
      const auto& col = s.input.columns[site - 1];
      if (!work.take(col.size)) return false;
      auto* key = masks.data() + n * s.width;
      unsigned found{};
      size_t size{};
      for (size_t j = 0; j < col.size; ++j) {
        const auto [tip, bits] = col.deviations[j];
        if (bits & states) {
          key[tip / 64] |= uint64_t{1} << (tip % 64);
          ++size;
          found |= bits;
        }
      }
      if (states != found || size < 2 || size >= s.input.leaves)
        return invalid(n, "expected a proper observed transfer clade");
      for (unsigned j = 0; j < n; ++j) {
        if (!work.take(s.width)) return false;
        if (!__builtin_memcmp(key, priority[j].mask, s.width * sizeof(uint64_t)))
          return invalid(n, "duplicate transfer clade");
      }
      priority[n++] = {item, key};
      if (comma == string_view::npos) break;
      list = list.substr(comma + 1);
    }
    menu_work += work.used - start;
    return true;
  }

  bool max(natural value, natural& top) noexcept {
    int order{};
    if (!math.compare(value, top, order)) return false;
    if (order > 0) top = value;
    return true;
  }

  bool count(unsigned mode, stage& result, size_t box) noexcept {
    family_math local{memory, work, job.opts.max_limbs, 0, err};
    symbolic_result tree{memory};
    profile_report p{memory};
    const auto need = s.need();
    if (!symbolic(s.input.leaves, &need, 1, {}, local, memory, work, tree, err)) return false;
    if (!tree.total.count) return true;
    if (!profile_hierarchy(s.input, tree, s.avoid(), local, memory, work, p, err)) return false;
    if (!p.residual.count) return true;
    natural mass{}, cells{};
    if (!math.import_count(local, p.residual, mass) ||
        !math.import_count(local, p.max_cells, cells) || !math.add(result.mass, mass, result.mass) ||
        !max(cells, result.cells)) return false;
    ++result.pieces;
    return mode != end || (write_uint(pieces, box) && s.number(pieces, result.pieces) &&
                         s.list(need) && s.list(s.avoid()) && s.digits(pieces, mass) &&
                         s.digits(pieces, cells) && pieces.write("\n"));
  }

  struct branch {
    study& panel;
    size_t box;
    priced_extension& s{panel.s};
    question available[capacity]{};
    unsigned length{}, crosses[capacity]{};
    buffer<unsigned> cuts{panel.memory, true};
    unsigned prefix{};
    stage results[6]{};
    unsigned grow{}, bundle{}, spare{}, omissions{}, fixed{};
    bool combine{}, bare{};
    size_t provisional{}, refine_limit{};
    question reserve[capacity]{};
    question_set pool{panel.memory};
    char tags[capacity][32]{};
    size_t pieces_seen{};

    bool offer(question q) noexcept {
      if (length == capacity) return panel.invalid(box, "transfer menu overflow");
      for (unsigned k = 0; k < length; ++k) {
        uint64_t hit{}, a{}, b{};
        if (!s.work.take(s.width)) return false;
        for (size_t w = 0; w < s.width; ++w) {
          const auto x = available[k].mask[w], y = q.mask[w];
          hit |= x & y;
          a |= x & ~y;
          b |= y & ~x;
        }
        if (hit && a && b) {
          crosses[k] |= 1u << length;
          crosses[length] |= 1u << k;
        }
      }
      available[length++] = q;
      return true;
    }

    bool prepare() noexcept {
      const auto start = s.work.used;
      for (unsigned j = 0; j < panel.n; ++j) {
        const auto& q = panel.priority[j];
        const auto original = s.required.size();
        natural yes{};
        int order{};
        if (!s.child(q.mask, true, [&]() noexcept { return s.intersect(original, yes); }) ||
            !s.totals.compare(yes, results[0].mass, order)) return false;
        if (order > 0) return panel.invalid(box, "transfer question exceeds input count");
        if (!yes.count || !order) continue;
        // Supplied reserves use only their support. They enter the
        // all-absent test after the original menu has been closed.
        if (fixed && j >= fixed) reserve[spare++] = q;
        else if (!offer(q)) return false;
      }
      panel.menu_work += s.work.used - start;
      return true;
    }

    bool names(byte_sink sink, unsigned group) noexcept {
      if (!group) return sink.write("-");
      for (unsigned bits = group; bits; bits &= bits - 1) {
        const auto text = available[__builtin_ctz(bits)].name;
        if (!s.work.take(text.size()) || (bits != group && !sink.write(",")) || !sink.write(text))
          return false;
      }
      return true;
    }

    bool certificate(const transfer_receipt& claim, byte_sink out) noexcept {
      if (!claim.proposal) return s.work.take(claim.certificate.size()) && out.write(claim.certificate);
      if (claim.proposal->empty()) return out.write("-");
      bool first = true;
      for (const auto& t : *claim.proposal) {
        const auto key = claim.bank[t.row];
        if (!s.work.take() || (!first && !out.write(",")) || (key.third && !out.write("g")) ||
            !write_uint(out, key.first) ||
            (key.second && (!out.write("+") || !write_uint(out, key.second))) ||
            (key.third && (!out.write("+") || !write_uint(out, key.third))) ||
            !out.write("=") || !write_uint(out, t.mass)) return false;
        first = false;
      }
      return true;
    }

    // Screen all two-sided supports before joint pricing. This is purely
    // a proposal order. The selected questions are always priced again.
    struct ranked {
      size_t row{};
      uint64_t num{}, den{};
    };

    bool precedes(ranked a, ranked b, bool& earlier) noexcept {
      const auto x = __uint128_t(a.num) * b.den, y = __uint128_t(b.num) * a.den;
      earlier = x > y;
      if (x != y) return true;
      const auto& c = pool.rows[a.row];
      const auto& d = pool.rows[b.row];
      int cmp{};
      if (!s.totals.compare(c.yes_cells, d.yes_cells, cmp) ||
          (!cmp && !s.totals.compare(c.yes_mass, d.yes_mass, cmp))) return false;
      earlier = cmp < 0;
      return true;
    }

    bool evidence(byte_sink out, transfer_receipt& claim, uint64_t delta) noexcept {
      return s.number(out, claim.active) && out.write("\t") && out.write(claim.kind) &&
             s.number(out, claim.numerator) && s.number(out, claim.denominator) &&
             s.number(out, claim.base) && s.number(out, claim.direct) &&
             s.number(out, claim.direct_den) && s.number(out, delta) && out.write("\t") &&
             certificate(claim, out) && out.write("\n");
    }

    question named(char (&text)[32], const clade_question& q) noexcept {
      size_t pos = sizeof(text);
      auto put = [&](size_t n) noexcept {
        do { text[--pos] = char('0' + n % 10); } while (n /= 10);
      };
      put(q.states);
      text[--pos] = '/';
      put(q.site);
      return {{text + pos, sizeof(text) - pos}, pool.masks.data() + q.begin};
    }

    bool expand() noexcept {
      const auto start = s.work.used;
      if (!questions(s.input, s.state, s.need(), s.avoid(), results[0].mass,
                     s.job.opts.max_limbs, s.totals, s.memory, s.work, pool, s.err)) return false;
      ranked best[capacity]{};
      unsigned size{};
      const auto free = capacity - length;
      const auto limit = grow + bundle < free ? grow + bundle : free;
      for (size_t j = 0; limit && j < pool.rows.size(); ++j) {
        const auto& item = pool.rows[j];
        const auto* key = pool.masks.data() + item.begin;
        if (!s.work.take(1 + length * s.width)) return false;
        bool old{};
        for (unsigned k = 0; k < length; ++k)
          old |= !__builtin_memcmp(key, available[k].mask, s.width * sizeof(uint64_t));
        if (old) continue;
        auto out = panel.screen;
        transfer_receipt claim{panel.bank};
        buffer<repack_term> proposal{s.memory, true};
        claim.proposal = &proposal;
        const auto before = s.work.used;
        if (!s.child(key, false, [&]() noexcept {
              return price_transfer(s.input, s.ceiling, s.plan, s.price, s.state, s.need(), s.avoid(),
                                    s.memory, s.work, claim, s.err);
            })) return false;
        const auto delta = s.work.used - before;
        ++panel.scanned;
        if (!write_uint(out, box) || !s.number(out, item.site) || !s.number(out, item.states) ||
            !s.digits(out, item.yes_mass) || !s.digits(out, item.yes_cells) ||
            !evidence(out, claim, delta)) return false;
        ranked trial{j, claim.numerator, claim.denominator};
        if (__uint128_t(claim.direct) * trial.den > __uint128_t(trial.num) * claim.direct_den)
          trial = {j, claim.direct, claim.direct_den};
        if (!s.work.take(size + 1)) return false;
        unsigned rank{};
        for (; rank < size; ++rank) {
          bool earlier{};
          if (!precedes(trial, best[rank], earlier)) return false;
          if (earlier) break;
        }
        if (rank == limit) continue;
        if (size < limit) ++size;
        for (unsigned k = size - 1; k > rank; --k) best[k] = best[k - 1];
        best[rank] = trial;
      }
      for (unsigned i = 0; i < size; ++i) {
        const auto& q = pool.rows[best[i].row];
        if (!s.work.take(sizeof(tags[i]))) return false;
        const auto item = named(tags[i], q);
        if (i >= grow) reserve[spare++] = item;
        else if (!offer(item)) return false;
      }
      panel.screen_work += s.work.used - start;
      panel.enlarged += size - spare;
      return true;
    }

    // Check an entire disjoint assignment again, with all positive and
    // negative choices present. Only strict prices remove a branch.
    bool signed_price(string_view name, string_view value, bool& strict,
                      ranked* score = nullptr) noexcept {
      const auto before = s.work.used;
      transfer_receipt claim{panel.bank};
      buffer<repack_term> proposal{s.memory, true};
      claim.proposal = &proposal;
      joint_state conditioned{s.memory};
      if (panel.projected) {
        const auto out = panel.projection;
        state_projection test{s};
        if (!write_uint(out, panel.joint_tests + 1) || !s.number(out, box) || !s.number(out, pieces_seen) ||
            !out.write("\t") || !(bare ? out.write("-\n") : test.condition(conditioned, out))) return false;
      }
      if (!price_transfer(s.input, s.ceiling, s.plan, s.price, panel.projected && !bare ? conditioned : s.state,
                          s.need(), s.avoid(), s.memory, s.work, claim, s.err)) return false;
      const auto delta = s.work.used - before;
      strict = claim.kind == "dual" || claim.kind == "direct";
      if (score) {
        *score = {0, claim.numerator, claim.denominator};
        if (__uint128_t(claim.direct) * score->den > __uint128_t(score->num) * claim.direct_den)
          *score = {0, claim.direct, claim.direct_den};
      }
      ++panel.joint_tests;
      panel.joint_strict += strict;
      panel.joint_work += delta;
      results[5].pricing += delta;
      ++results[5].probes;
      auto out = panel.joint;
      s.families = out;
      const bool ok = write_uint(out, box) && s.number(out, pieces_seen) &&
                      out.write("\t") && out.write(name) && out.write("\t") && out.write(value) &&
                      s.list(s.need()) && s.list(s.avoid()) && evidence(out, claim, delta);
      s.families = panel.pieces;
      return ok;
    }

    // When singleton probes stall, try one larger conjunction. Remove
    // expensive literals only after proving the smaller conjunction. If
    // a conjunction is inconclusive, leave the original piece untouched.
    bool bundle_test(const question* order, unsigned size, unsigned mask,
                     string_view drop, bool& closed, string_view label = "bundle") noexcept {
      ++panel.omission_tests;
      const auto bn = s.forbidden.size();
      for (unsigned j = 0; j < size; ++j)
        if ((mask & (1u << j)) && !s.append(s.forbidden, order[j].mask)) return false;
      return signed_price(drop, label, closed) && s.forbidden.resize(bn, s.err);
    }

    // Keep an identical set of omission opportunities in both directions.
    // Charge the full omission as the first probe. Stopping after at most
    // size-1 deletions avoids an order-dependent stop at a single literal.
    // The original request retains its unrestricted A15 pass.
    bool reduce(const question* order, unsigned size, bool reverse, string_view label,
                unsigned& mask) noexcept {
      const auto limit = omissions && omissions < size ? omissions : size;
      for (unsigned j = 0; j < size && (mask & (mask - 1)); ++j) {
        if (omissions && j + 1 == limit) break;
        const unsigned i = reverse ? size - 1 - j : j;
        const auto smaller = mask & ~(1u << i);
        bool closed{};
        if (!bundle_test(order, size, smaller, order[i].name, closed, label)) return false;
        if (closed) mask = smaller;
      }
      return true;
    }

    // Both partitions use the same first-presence order, independent of
    // deletion order. The all-absent branch of each has a strict receipt.
    // Record the live pivots for a product, or publish this partition now.
    bool split(const question* order, unsigned size, unsigned mask, string_view label,
               bool publish, unsigned& live, bool terminal = false) noexcept {
      const auto rn = s.required.size(), bn = s.forbidden.size();
      for (unsigned i = 0; i < size; ++i) {
        if (!(mask & (1u << i))) continue;
        const auto& q = order[i];
        if (!s.child(q.mask, true, [&]() noexcept {
              natural yes{};
              bool closed{};
              if (!s.intersect(rn, yes)) return false;
              if (!yes.count) return true;
              if (!signed_price(q.name, label, closed)) return false;
              if (closed) return true;
              live |= 1u << i;
              return !publish || (terminal ? panel.count(5, results[5], box) : finish());
            }) || !s.append(s.forbidden, q.mask)) return false;
      }
      return s.forbidden.resize(bn, s.err);
    }

    // Each remaining tree has one and only one live first pivot in
    // each partition. Their union of requirements and bans defines its
    // product cell. A price may improve with both conditions present.
    bool meet(const question* order, unsigned left, unsigned right,
              unsigned first, unsigned second) noexcept {
      const auto rn = s.required.size(), bn = s.forbidden.size();
      for (auto a = first; a; a &= a - 1) {
        const unsigned x = a & (0u - a);
        for (auto b = second; b; b &= b - 1) {
          if (!s.work.take()) return false;
          const unsigned y = b & (0u - b);
          const auto yes = x | y;
          const auto no = (left & (x - 1)) | (right & (y - 1));
          if (yes & no) continue;
          for (auto bits = yes; bits; bits &= bits - 1)
            if (!s.append(s.required, order[__builtin_ctz(bits)].mask)) return false;
          for (auto bits = no; bits; bits &= bits - 1)
            if (!s.append(s.forbidden, order[__builtin_ctz(bits)].mask)) return false;
          natural mass{};
          if (!s.intersect(rn, mass)) return false;
          if (mass.count) {
            bool closed{};
            if (!signed_price(order[__builtin_ctz(x)].name, "meet", closed)) return false;
            ++panel.products;
            panel.product_strict += closed;
            if (!closed && !finish()) return false;
          }
          if (!s.required.resize(rn, s.err) || !s.forbidden.resize(bn, s.err)) return false;
        }
      }
      return true;
    }

    // Every two-sided question on a descendant was two-sided at its
    // ancestor. Reuse that support pool, but recompute its exact local
    // marginal. Try the 32 cheapest binary supports by presence count.
    bool finish() noexcept {
      auto keep = [&]() noexcept { return panel.count(5, results[5], box); };
      if (!refine_limit || ++provisional > refine_limit) return keep();
      const auto rn = s.required.size();
      natural mass{}, weight[capacity]{};
      if (!s.intersect(rn, mass)) return false;
      if (!mass.count) return panel.invalid(box, "empty ranked descendant");
      unsigned size{};
      size_t rows[capacity]{};
      for (size_t j = 0; j < pool.rows.size(); ++j) {
        const auto& item = pool.rows[j];
        if (!s.work.take()) return false;
        if (!item.binary) continue;
        const auto* key = pool.masks.data() + item.begin;
        natural yes{};
        int cmp{};
        if (!s.child(key, true, [&]() noexcept { return s.intersect(rn, yes); }) ||
            !s.totals.compare(yes, mass, cmp)) return false;
        if (cmp > 0) return panel.invalid(box, "descendant question exceeds its premise");
        if (!yes.count || !cmp) continue;
        if (!s.work.take(size + 1)) return false;
        unsigned rank{};
        while (rank < size) {
          if (!s.totals.compare(yes, weight[rank], cmp)) return false;
          if (cmp < 0) break;
          ++rank;
        }
        if (rank == capacity) continue;
        if (size < capacity) ++size;
        for (auto k = size - 1; k > rank; --k) {
          weight[k] = weight[k - 1];
          rows[k] = rows[k - 1];
        }
        rows[rank] = j;
        weight[rank] = yes;
      }
      ++panel.refined;
      if (!size) return keep();
      question order[capacity]{};
      char text[capacity][32]{};
      for (unsigned j = 0; j < size; ++j) {
        const auto& item = pool.rows[rows[size - j - 1]];
        if (!s.work.take(sizeof(text[j]))) return false;
        order[j] = named(text[j], item);
      }
      unsigned mask = size == capacity ? ~0u : (1u << size) - 1;
      bool closed{};
      if (!bundle_test(order, size, mask, "-", closed, "rare")) return false;
      if (!closed) return keep();
      ++panel.rare_hits;
      unsigned live{};
      return reduce(order, size, false, "rare", mask) &&
             split(order, size, mask, "rare_first", true, live, true);
    }

    // Same omission and deletion budget for the three ordering arms.
    // Probe all singleton bans at this very piece. A high singleton
    // price and low yes mass both favor retaining that literal.
    bool ranked_deletions(const question* order, unsigned size, string_view policy,
                          unsigned& mask) noexcept {
      ranked scores[capacity]{};
      unsigned rank[capacity]{}, sequence[capacity]{};
      for (unsigned j = 0; j < size; ++j) {
        bool closed{};
        if (!s.child(order[j].mask, false, [&]() noexcept {
              return signed_price(order[j].name, "singleton", closed, &scores[j]);
            })) return false;
      }
      if (!s.work.take(size * size)) return false;
      for (unsigned j = 0; j < size; ++j) {
        unsigned price_rank{};
        for (unsigned i = 0; i < size; ++i) {
          const auto x = __uint128_t(scores[i].num) * scores[j].den;
          const auto y = __uint128_t(scores[j].num) * scores[i].den;
          price_rank += x < y || (x == y && i < j);
        }
        rank[j] = policy == "price" ? price_rank : policy == "blend" ? price_rank + j : j;
        auto at = j;
        while (at && rank[sequence[at - 1]] > rank[j]) {
          sequence[at] = sequence[at - 1];
          --at;
        }
        sequence[at] = j;
      }
      for (unsigned j = 0; j + 1 < size; ++j) {
        const auto i = sequence[j];
        const auto smaller = mask & ~(1u << i);
        bool closed{};
        if (!bundle_test(order, size, smaller, order[i].name, closed, "rare")) return false;
        if (closed) mask = smaller;
      }
      return true;
    }

    // Multistate projections need not fit the binary 32-literal menu.
    // Order all two-sided supports, including derived-state unions.
    bool projected_queue(string_view ranking, string_view policy, uint64_t before) noexcept {
      bare = policy == "bare";
      struct candidate { size_t row; bool dropped; };
      buffer<candidate> rows{s.memory, true};
      const auto n = pool.rows.size();
      if (!s.work.take(n) || !rows.resize(n, s.err)) return false;
      for (size_t j = 0; j < n; ++j) {
        const auto& item = pool.rows[j];
        size_t k = j;
        while (k) {
          if (!s.work.take()) return false;
          const auto& other = pool.rows[rows[k - 1].row];
          int cmp{};
          if ((ranking == "chart" && !s.totals.compare(item.yes_cells, other.yes_cells, cmp)) ||
              (!cmp && !s.totals.compare(item.yes_mass, other.yes_mass, cmp))) return false;
          if (cmp < 0) break;
          rows[k] = rows[k - 1];
          --k;
        }
        rows[k] = {j, false};
      }
      ++panel.refined;
      panel.menu_work += s.work.used - before;
      auto keep = [&]() noexcept { return panel.count(5, results[5], box); };
      if (!n) return keep();
      const auto rn = s.required.size(), bn = s.forbidden.size();
      bool closed{};
      auto test = [&](size_t head, size_t skip, string_view kind, size_t stop = 0) noexcept {
        ++panel.omission_tests;
        if (!s.work.take(n - head)) return false;
        for (size_t k = head; k < n; ++k)
          if (k != skip && (!stop || k < skip || k >= stop) && !rows[k].dropped &&
              !s.append(s.forbidden, pool.masks.data() + pool.rows[rows[k].row].begin)) return false;
        char tag[32]{};
        const auto label = skip == n ? string_view{"-"} : named(tag, pool.rows[rows[skip].row]).name;
        return signed_price(label, kind, closed) && s.forbidden.resize(bn, s.err);
      };
      if (!test(0, n, "rare")) return false;
      if (!closed) return keep();
      ++panel.rare_hits;
      size_t low{}, high = n;
      if (policy != "linear") {
        while (low + 1 < high) {
          const auto mid = low + (high - low) / 2;
          if (!test(mid, mid - 1, "jump")) return false;
          if (closed) low = mid;
          else high = mid;
        }
      }
      if (policy == "blocks") {
        // If a strict certificate survives a whole contiguous deletion,
        // skip its descendants. A failed test only splits the proposal.
        const auto drop = [&](auto& self, size_t begin, size_t end) noexcept -> bool {
          if (begin == end) return true;
          if (!test(low, begin, "block", end)) return false;
          if (closed) {
            if (!s.work.take(end - begin)) return false;
            for (auto k = begin; k < end; ++k) rows[k].dropped = true;
            return true;
          }
          if (begin + 1 == end) return true;
          const auto mid = begin + (end - begin) / 2;
          return self(self, begin, mid) && self(self, mid, end);
        };
        if (!drop(drop, low + 1, n)) return false;
      } else {
        const auto first = policy == "linear" ? 0 : low + 1;
        const auto limit = policy == "linear" ? n - 1 : n;
        for (size_t k = first; k < limit; ++k) {
          if (!test(low, k, "rare")) return false;
          rows[k].dropped = closed;
        }
      }
      for (size_t k = low; k < n; ++k) {
        if (!s.work.take()) return false;
        if (rows[k].dropped) continue;
        char tag[32]{};
        const auto q = named(tag, pool.rows[rows[k].row]);
        if (!s.child(q.mask, true, [&]() noexcept {
              natural yes{};
              if (!s.intersect(rn, yes)) return false;
              return !yes.count || (signed_price(q.name, "rare_first", closed) && (closed || keep()));
            }) || !s.append(s.forbidden, q.mask)) return false;
      }
      return s.forbidden.resize(bn, s.err);
    }

    // All questions are priced and counted at the current piece. The
    // yes counts in this pool already incorporate the inherited bans.
    bool queued(string_view ranking, string_view policy) noexcept {
      const auto before = s.work.used;
      if (!questions(s.input, s.state, s.need(), s.avoid(), results[0].mass,
                     s.job.opts.max_limbs, s.totals, s.memory, s.work, pool, s.err)) return false;
      if (panel.projected) return projected_queue(ranking, policy, before);
      unsigned size{};
      size_t rows[capacity]{};
      for (size_t j = 0; j < pool.rows.size(); ++j) {
        const auto& item = pool.rows[j];
        if (!s.work.take()) return false;
        if (!item.binary) continue;
        if (!s.work.take(size + 1)) return false;
        unsigned rank{};
        while (rank < size) {
          const auto& other = pool.rows[rows[rank]];
          int cmp{};
          if ((ranking == "chart" && !s.totals.compare(item.yes_cells, other.yes_cells, cmp)) ||
              (!cmp && !s.totals.compare(item.yes_mass, other.yes_mass, cmp))) return false;
          if (cmp < 0) break;
          ++rank;
        }
        if (rank == capacity) continue;
        if (size < capacity) ++size;
        for (auto k = size - 1; k > rank; --k) rows[k] = rows[k - 1];
        rows[rank] = j;
      }
      question order[capacity]{};
      for (unsigned j = 0; j < size; ++j) {
        if (!s.work.take(sizeof(tags[j]))) return false;
        order[j] = named(tags[j], pool.rows[rows[size - j - 1]]);
      }
      panel.menu_work += s.work.used - before;
      auto keep = [&]() noexcept { return panel.count(5, results[5], box); };
      ++panel.refined;
      if (!size) return keep();

      // Bisection only proposes deletions. The price need not be
      // monotone. Keep the last strictly proved suffix throughout.
      bool closed{};
      unsigned mask = size == capacity ? ~0u : (1u << size) - 1;
      if (!bundle_test(order, size, mask, "-", closed, "rare")) return false;
      if (!closed) return keep();
      ++panel.rare_hits;
      if (policy == "jump") {
        unsigned lo{}, hi = size;
        while (lo + 1 < hi) {
          const auto mid = (lo + hi) / 2;
          const auto suffix = mask & (~0u << mid);
          if (!bundle_test(order, size, suffix, order[mid].name, closed, "jump")) return false;
          if (closed) {
            lo = mid;
            mask = suffix;
          } else hi = mid;
        }
        // The first retained literal has either failed its deletion
        // or is already alone. Test later ones even if a jump failed.
        for (unsigned j = lo + 1; j < size; ++j) {
          const auto smaller = mask & ~(1u << j);
          if (!bundle_test(order, size, smaller, order[j].name, closed, "rare")) return false;
          if (closed) mask = smaller;
        }
      } else if (policy == "linear") {
        omissions = capacity;
        if (!reduce(order, size, false, "rare", mask)) return false;
      } else if (!ranked_deletions(order, size, policy, mask)) return false;
      unsigned live{};
      return split(order, size, mask, "rare_first", true, live, true);
    }

    bool partition(natural mass) noexcept {
      auto keep = [&]() noexcept { return finish(); };
      if (!bundle) return keep();
      question order[capacity]{};
      natural weight[capacity]{};
      unsigned size{};
      const auto rn = s.required.size();
      for (unsigned i = 0; i < length + spare; ++i) {
        const auto& q = i < length ? available[i] : reserve[i - length];
        natural yes{};
        int cmp{};
        if (!s.child(q.mask, true, [&]() noexcept { return s.intersect(rn, yes); }) ||
            !s.totals.compare(yes, mass, cmp)) return false;
        if (cmp > 0) return panel.invalid(box, "bundle question exceeds its premise");
        if (!yes.count || !cmp) continue;
        if (!s.work.take(size + 1)) return false;
        unsigned rank = size++;
        while (rank) {
          if (!s.totals.compare(weight[rank - 1], yes, cmp)) return false;
          if (cmp >= 0) break;
          order[rank] = order[rank - 1];
          weight[rank] = weight[rank - 1];
          --rank;
        }
        order[rank] = q;
        weight[rank] = yes;
      }
      if (!size) return keep();
      const auto full = size == capacity ? ~0u : (1u << size) - 1;
      bool closed{};
      if (!bundle_test(order, size, full, "-", closed)) return false;
      if (!closed) return keep();
      unsigned left = full, right = full, first{}, second{};
      const bool reverse = s.job.opts.reverse_delete;
      if (!reduce(order, size, reverse, "bundle", left) ||
          (combine && !reduce(order, size, !reverse, "opposite", right))) return false;
      const bool both = combine && left != right;
      if (!split(order, size, left, "first", !both, first)) return false;
      return !both || (split(order, size, right, "other", false, second) &&
                       meet(order, left, right, first, second));
    }

    bool refine() noexcept {
      const auto rn = s.required.size(), bn = s.forbidden.size();
      natural mass{};
      if (!s.intersect(rn, mass)) return false;
      if (!mass.count) return true;
      ++pieces_seen;
      bool closed{};
      if (!signed_price("-", "-", closed)) return false;
      // In an expanded menu try either sign on every two-sided question.
      // Carry a forced complement immediately into the next test. A failed
      // probe on both sides preserves the whole unresolved choice.
      for (unsigned i = 0; !closed && grow && i < length; ++i) {
        const auto& q = available[i];
        const auto before = s.required.size();
        natural yes{};
        int cmp{};
        if (!s.child(q.mask, true, [&]() noexcept { return s.intersect(before, yes); }) ||
            !s.totals.compare(yes, mass, cmp)) return false;
        if (cmp > 0) return panel.invalid(box, "transfer piece grew on refinement");
        if (!yes.count || !cmp) continue;
        bool no_loss{}, yes_loss{};
        if (!s.child(q.mask, false, [&]() noexcept { return signed_price(q.name, "0", no_loss); }) ||
            !s.child(q.mask, true, [&]() noexcept { return signed_price(q.name, "1", yes_loss); }))
          return false;
        closed = no_loss && yes_loss;
        if (!closed && no_loss) {
          if (!s.append(s.required, q.mask)) return false;
          mass = yes;
        }
        if (!closed && yes_loss && (!s.append(s.forbidden, q.mask) ||
                                    !s.totals.sub(mass, yes, mass))) return false;
      }
      return (closed || partition(mass)) &&
             s.required.resize(rn, s.err) && s.forbidden.resize(bn, s.err);
    }

    bool test(unsigned group, unsigned width, string_view& text) noexcept {
      if (!s.work.take(cuts.size())) return false;
      bool redundant{};
      for (auto clause : cuts) redundant |= (clause & group) == clause;
      if (redundant && !(width == 2 && group == 3)) return true;
      const auto start = s.work.used;
      const auto original = s.forbidden.size();
      string_view f[7];
      if (!panel.automatic && !panel.reader.row(text, f)) return false;
      auto list = f[1];
      for (unsigned bits = group; bits; bits &= bits - 1) {
        const auto& q = available[__builtin_ctz(bits)];
        if (!panel.automatic) {
          const auto comma = list.find(',');
          if (list.substr(0, comma) != q.name ||
              ((comma == string_view::npos) != !(bits & (bits - 1))))
            return panel.invalid(box, "wrong transfer question order");
          if (comma != string_view::npos) list = list.substr(comma + 1);
        }
        if (!s.append(s.forbidden, q.mask)) return false;
      }
      transfer_receipt claim{panel.bank};
      buffer<repack_term> proposal{s.memory, true};
      if (panel.automatic) claim.proposal = &proposal;
      claim.kind = f[3];
      claim.certificate = f[6];
      if (!panel.automatic && (!premise::equals(f[0], box) || (!width && list != "-") ||
          !premise::number(f[2], claim.active) || !premise::number(f[4], claim.numerator) ||
          !premise::number(f[5], claim.denominator)))
        return panel.invalid(box, "invalid transfer row");
      if (!price_transfer(s.input, s.ceiling, s.plan, s.price, s.state, s.need(), s.avoid(),
                          s.memory, s.work, claim, s.err) || !s.forbidden.resize(original, s.err))
        return false;
      const auto spent = s.work.used - start;
      const bool strict = claim.kind == "dual" || claim.kind == "direct";
      const auto id = ++panel.tested;
      const bool is_prefix = !prefix && width <= 2 && group == (1u << width) - 1;
      if (strict && !width) return panel.invalid(box, "expected a live transfer premise");
      if (strict && is_prefix) prefix = group;
      panel.strict += strict;
      for (unsigned mode = 1; mode <= 4; ++mode) {
        if (mode == 1 ? !is_prefix : width >= mode) continue;
        ++results[mode].probes;
        results[mode].pricing += spent;
      }
      auto prices = panel.prices;
      if (!write_uint(prices, id) || !s.number(prices, box) || !prices.write("\t") ||
          !names(prices, group) || !s.number(prices, claim.active) || !prices.write("\t") ||
          !prices.write(claim.kind) || !s.number(prices, claim.numerator) ||
          !s.number(prices, claim.denominator) || !s.number(prices, claim.base) ||
          !s.number(prices, claim.direct) || !s.number(prices, claim.direct_den) ||
          !s.number(prices, spent) || !s.number(prices, strict) || !s.number(prices, redundant) ||
          !prices.write("\t") || !certificate(claim, prices) || !prices.write("\n")) return false;
      if (!strict || redundant) return true;
      ++panel.hits[width];
      auto clauses = panel.clauses;
      if (!panel.reader.push(cuts, group) || !write_uint(clauses, box) ||
          !s.number(clauses, id) || !s.number(clauses, width) || !clauses.write("\t") ||
          !names(clauses, group)) return false;
      for (unsigned bits = group; bits; bits &= bits - 1) {
        if (!s.work.take(s.width) || !clauses.write(bits == group ? "\t" : ",") ||
            !write_mask(clauses, available[__builtin_ctz(bits)].mask, s.width)) return false;
      }
      return clauses.write("\n");
    }

    bool combinations(unsigned width, unsigned start, unsigned remaining, unsigned mask,
                      string_view& text) noexcept {
      if (!remaining) return test(mask, width, text);
      if (!s.work.take(length)) return false;
      for (unsigned j = start; j + remaining <= length; ++j)
        if (!combinations(width, j + 1, remaining - 1, mask | (1u << j), text)) return false;
      return true;
    }

    bool smaller(unsigned a, unsigned b) noexcept {
      for (size_t w = s.width; w--;) {
        const auto x = available[a].mask[w], y = available[b].mask[w];
        if (x != y) return x < y;
      }
      return false;
    }

    // Simplify, apply unit clauses, then split on the most frequent
    // remaining literal. The two children are disjoint. A clade crossing
    // a chosen literal is implicitly absent, without an extra ban.
    bool visit(unsigned mode, unsigned yes, unsigned no) noexcept {
      if (yes & no) return true;
      unsigned degree[capacity]{}, forced{};
      buffer<unsigned> reduced{panel.memory, true};
      const auto n = mode == 1 ? size_t(bool(prefix)) : cuts.size();
      for (size_t i = 0; i < n; ++i) {
        if (!s.work.take()) return false;
        const auto raw = mode == 1 ? prefix : cuts[i];
        if ((raw & yes) || (mode != 1 && unsigned(__builtin_popcount(raw)) >= mode)) continue;
        const auto left = raw & ~no;
        if (!left) return true;
        if (!(left & (left - 1))) {
          forced |= left;
          continue;
        }
        bool known{};
        if (!s.work.take(reduced.size())) return false;
        for (auto mask : reduced) known |= mask == left;
        if (known) continue;
        if (!panel.reader.push(reduced, left)) return false;
        for (auto bits = left; bits; bits &= bits - 1) ++degree[__builtin_ctz(bits)];
      }
      if (!forced && reduced.empty()) {
        if (mode == 5) return refine();
        return panel.count(mode, results[mode], box);
      }
      if (!s.work.take(length * s.width)) return false;
      unsigned pivot{};
      if (forced) pivot = unsigned(__builtin_ctz(forced));
      else {
        for (unsigned j = 1; j < length; ++j)
          if (degree[j] > degree[pivot] ||
              (degree[j] == degree[pivot] && smaller(j, pivot))) pivot = j;
      }
      const auto bit = 1u << pivot;
      const auto* key = available[pivot].mask;
      return s.child(key, true, [&]() noexcept { return visit(mode, yes | bit, no | crosses[pivot]); }) &&
             (forced || s.child(key, false, [&]() noexcept { return visit(mode, yes, no | bit); }));
    }

    bool solve(string_view* text) noexcept {
      const auto start = s.work.used;
      if (!panel.count(0, results[0], box)) return false;
      results[0].counting = s.work.used - start;
      if (!results[0].mass.count) return panel.invalid(box, "empty transfer input");
      if (text) {
        if (!prepare() || (!fixed && (grow || bundle) && !expand())) return false;
        for (unsigned width = 0; width <= 3; ++width)
          if (!combinations(width, 0, width, 0, *text)) return false;
      }
      for (unsigned i = 1; i <= panel.end; ++i) {
        const auto before = s.work.used;
        if (!text) {
          if (i == panel.end && (!write_uint(panel.pieces, box) || !s.number(panel.pieces, 1) ||
                         !s.list(s.need()) || !s.list(s.avoid()) ||
                         !s.digits(panel.pieces, results[0].mass) ||
                         !s.digits(panel.pieces, results[0].cells) || !panel.pieces.write("\n"))) return false;
          results[i] = results[0];
        } else if (!visit(i, 0, 0)) return false;
        results[i].counting = s.work.used - before;
        if (i == 5) {
          results[i].counting -= results[i].pricing;
          results[i].probes += results[4].probes;
          results[i].pricing += results[4].pricing;
        }
        int order{};
        if (!s.totals.compare(results[i].mass, results[i < 3 ? 0 : i - 1].mass, order))
          return false;
        if (order > 0) return panel.invalid(box, "transfer count increased");
      }
      int order{};
      if (!s.totals.compare(results[3].mass, results[1].mass, order)) return false;
      if (order > 0) return panel.invalid(box, "transfer pair closure exceeds prefix count");
      for (unsigned i = 0; i <= panel.end; ++i) {
        auto& dst = panel.all[i];
        const auto& src = results[i];
        if (!s.totals.add(dst.mass, src.mass, dst.mass) || !panel.max(src.cells, dst.cells) ||
            !panel.emit(box, i, src)) return false;
        dst.pieces += src.pieces;
        dst.probes += src.probes;
        dst.pricing += src.pricing;
        dst.counting += src.counting;
      }
      return true;
    }
  };

  bool emit(size_t box, unsigned i, const stage& x) noexcept {
    return (box ? write_uint(counts, box) : counts.write("panel")) &&
           counts.write("\t") && counts.write(labels[i]) && s.number(counts, x.pieces) &&
           s.digits(counts, x.mass) && s.digits(counts, x.cells) &&
           s.number(counts, x.probes) && s.number(counts, x.pricing) && s.number(counts, x.counting) &&
           counts.write("\n");
  }

  bool solve() noexcept {
    if (!job.opts.if_better || !job.opts.transfer || !job.opts.priority || !job.opts.continue_boxes)
      return invalid(0, "missing transfer continuation");
    if (!prices.write("proof\tbox\tabsent\tactive_rows\tkind\tnumerator\tdenominator\tbase"
                      "\tdirect_n\tdirect_d\twork\tstrict\tredundant\tcertificate\n") ||
        !clauses.write("box\tproof\twidth\tquestions\tmasks\n") ||
        !pieces.write("box\tpiece\trequired\tforbidden\tmass\tmax_cells\n") ||
        !counts.write("box\tpolicy\tpieces\tmass\tmax_cells\tprobes\tpricing_work\tcount_work\n"))
      return false;
    const auto start = work.used;
    if (!donors("/best.tsv", best_pin) || !donors("/absence-best.tsv", absent_pin)) return false;
    if (bank.empty()) return invalid(0, "empty transfer row bank");
    bank_work = work.used - start;
    if (!preferences(job.opts.priority)) return false;
    buffer<uint8_t> data{memory, true}, seen{memory, true};
    if (!topology_receipt_detail::load_bytes(job.opts.transfer, data, work, err) ||
        !work.take(s.seeds.roots.size()) || !seen.resize(s.seeds.roots.size(), err)) return false;
    string_view text{reinterpret_cast<const char*>(data.data()), data.size()};
    // Replay charges the read-back of each saved artifact. Exclude that
    // I/O from the deterministic ledger, while keeping it on the job meter.
    transfer_work = work.used - start;
    projected = text.starts_with(projection_header);
    queued = projected || text.starts_with(queue_header);
    supplied = text.starts_with(supplied_header);
    adaptive = text.starts_with(adaptive_header);
    matched = adaptive || supplied || text.starts_with(matched_header);
    bundles = matched || text.starts_with("box\tgrow\tbundle\tpriority\n");
    if (job.opts.reverse_delete && !bundles)
      return invalid(0, "reverse deletion needs a bundle request");
    if (!queued && !bundles && !text.starts_with("box\tgrow\tpriority\n")) return run_boxes(text, seen);
    growing = true;
    end = 5;
    return job.artifact("/transfer-screen.tsv", [&](byte_sink a) noexcept {
      screen = a;
      return job.artifact("/transfer-joint.tsv", [&](byte_sink b) noexcept {
        joint = b;
        return screen.write("box\tsite\tstates\tyes_mass\tyes_cells\tactive_rows\tkind\tnumerator\t"
                            "denominator\tbase\tdirect_n\tdirect_d\twork\tcertificate\n") &&
               joint.write("box\tpiece\tquestion\tanswer\trequired\tforbidden\tactive_rows\tkind\t"
                           "numerator\tdenominator\tbase\tdirect_n\tdirect_d\twork\tcertificate\n") &&
               (queued ? job.artifact("/transfer-queue.tsv", [&](byte_sink c) noexcept {
                 automatic = true;
                 if (!projected) return queue(text, c);
                 return job.artifact("/transfer-projection.tsv", [&](byte_sink d) noexcept {
                   projection = d;
                   return d.write("proof\tbox\tpiece\tpositive\n") && queue(text, c) && d.flush();
                 });
               }) : run_boxes(text, seen));
      });
    });
  }

  // Queue totals refer only to these disjoint subdomains. A predecessor
  // ledger is necessary to identify the pieces and retain their exterior.
  bool queue(string_view text, byte_sink out) noexcept {
    const auto start = work.used;
    if (!digest(text, receipt_pin) || !reader.header(text, projected ? projection_header : queue_header) ||
        !out.write("box\tpiece\tranking\tpolicy\tpieces\tmass\tmax_cells\tprobes\tpricing_work\twork\n"))
      return false;
    s.families = pieces;
    struct address { size_t box, piece, begin, middle, end; };
    buffer<address> seen{memory, true};
    buffer<uint64_t> keys{memory, true};
    auto extend = [&](string_view field, buffer<uint64_t>& masks) noexcept {
      if (!reader.list(field) || !work.take(masks.size())) return false;
      if (reader.scratch.size() < masks.size() ||
          (masks.size() && __builtin_memcmp(reader.scratch.data(), masks.data(),
                                            masks.size() * sizeof(uint64_t))))
        return invalid(selected, "queue piece outside its inherited box");
      for (size_t i = masks.size(); i < reader.scratch.size(); i += s.width)
        if (!s.append(masks, reader.scratch.data() + i) ||
            !s.append(keys, reader.scratch.data() + i)) return false;
      return true;
    };
    auto match = [&](natural count, string_view value) noexcept {
      buffer<char> digits{memory, true};
      return math.decimal(count, digits) && string_view{digits.data(), digits.size()} == value;
    };
    while (!text.empty()) {
      const auto before = work.used;
      string_view f[8];
      uint64_t box{}, id{};
      if (!reader.row(text, f) || !premise::number(f[0], box) || !box || box > SIZE_MAX ||
          !premise::number(f[1], id) || !id || id > SIZE_MAX ||
          (f[6] != "mass" && f[6] != "chart") ||
          (f[7] != "linear" && f[7] != "jump" &&
           (projected ? f[7] != "blocks" && f[7] != "bare" : f[7] != "price" && f[7] != "rank" && f[7] != "blend")) ||
          !work.take(s.seeds.roots.size())) return invalid(selected, "invalid queue entry");
      size_t i{};
      while (i < s.seeds.roots.size() && s.seeds.roots[i].leaf != box) ++i;
      if (i == s.seeds.roots.size()) return invalid(box, "unknown queue box");
      const auto begin = keys.size();
      if (!s.load(s.seeds.roots[i]) || !extend(f[2], s.required)) return false;
      const auto mid = keys.size();
      if (!extend(f[3], s.forbidden)) return false;
      // Distinct IDs are insufficient. Demand an explicit incompatible
      // literal or a crossing pair of requirements within this box.
      for (const auto& a : seen) {
        if (!work.take()) return false;
        if (a.box != box) continue;
        if (a.piece == id) return invalid(box, "duplicate queue address");
        bool apart{};
        for (auto l = a.begin; !apart && l < a.end; l += s.width)
          for (auto r = begin; !apart && r < (l < a.middle ? keys.size() : mid); r += s.width) {
            if (!work.take(s.width)) return false;
            uint64_t common{}, left{}, right{};
            for (size_t k = 0; k < s.width; ++k) {
              const auto x = keys[l + k], y = keys[r + k];
              common |= x & y;
              left |= x & ~y;
              right |= y & ~x;
            }
            apart = l < a.middle && r < mid ? common && left && right : !left && !right;
          }
        if (!apart) return invalid(box, "queue subdomains not demonstrably disjoint");
      }
      if (!reader.push(seen, address{size_t(box), size_t(id), begin, mid, keys.size()})) return false;
      ++selected;
      branch b{*this, size_t(box)};
      b.pieces_seen = size_t(id);
      auto& input = b.results[0];
      auto& result = b.results[5];
      if (!count(0, input, box)) return false;
      if (!input.pieces || !match(input.mass, f[4]) || !match(input.cells, f[5]))
        return invalid(box, "incorrect queue input count or chart");
      input.counting = work.used - before;
      if (!b.queued(f[6], f[7])) return false;
      result.counting = work.used - before - input.counting - result.pricing;
      int cmp{};
      if (!math.compare(result.mass, input.mass, cmp)) return false;
      if (cmp > 0) return invalid(box, "queue count increased");
      for (unsigned k = 0; k <= 5; k += 5) {
        const auto& src = b.results[k];
        auto& dst = all[k];
        if (!math.add(dst.mass, src.mass, dst.mass) || !max(src.cells, dst.cells)) return false;
        dst.pieces += src.pieces;
        dst.probes += src.probes;
        dst.pricing += src.pricing;
        dst.counting += src.counting;
      }
      const auto spent = work.used - before;
      if (!write_uint(out, box) || !s.number(out, id) || !out.write("\t") || !out.write(f[6]) ||
          !out.write("\t") || !out.write(f[7]) || !s.number(out, result.pieces) ||
          !s.digits(out, result.mass) || !s.digits(out, result.cells) ||
          !s.number(out, result.probes) || !s.number(out, result.pricing) ||
          !s.number(out, spent) || !out.write("\n")) return false;
    }
    if (!selected) return invalid(0, "empty transfer queue");
    if (!emit(0, 0, all[0]) || !emit(0, 5, all[5])) return false;
    transfer_work += work.used - start;
    return out.flush() && screen.flush() && joint.flush() && prices.flush() &&
           clauses.flush() && counts.flush() && pieces.flush();
  }

  bool run_boxes(string_view text, buffer<uint8_t>& seen) noexcept {
    const auto start = work.used;
    const bool local = growing || text.starts_with("box\tpriority\n");
    automatic = local || text.starts_with("box\n");
    const auto header = adaptive ? adaptive_header : supplied ? supplied_header : matched ? matched_header :
                        bundles ? string_view{"box\tgrow\tbundle\tpriority\n"} :
                        growing ? string_view{"box\tgrow\tpriority\n"} :
                        local ? string_view{"box\tpriority\n"} : automatic ? string_view{"box\n"} : receipt_header;
    if (!digest(text, receipt_pin) || !reader.header(text, header)) return false;
    bool reset{};
    const auto defaults = n;
    buffer<char> joined{memory, true};
    s.families = pieces;
    while (!text.empty()) {
      uint64_t box{};
      const auto tab = text.find(automatic && !local ? '\n' : '\t');
      if (tab == string_view::npos || !premise::number(text.substr(0, tab), box) || !box ||
          !work.take(seen.size())) return invalid(selected, "invalid transfer box");
      size_t i{};
      while (i < seen.size() && s.seeds.roots[i].leaf != box) ++i;
      if (i == seen.size() || seen[i]) return invalid(box, "unknown or repeated transfer box");
      seen[i] = 1;
      uint64_t grow{}, bundle{}, omissions{}, refine_limit{};
      bool combine{};
      if (local) {
        // A per-box override changes only the questions. This box still
        // starts from the original authenticated continuation, so prior
        // exclusions must be proved again if their effect is desired.
        string_view list;
        if (supplied) {
          string_view fields[4];
          if (!reader.row(text, fields) || !premise::number(fields[1], omissions) ||
              !omissions || omissions > capacity || !premise::flag(fields[2]) || fields[3].empty())
            return invalid(box, "expected omission limit, combination flag and reserve");
          const string_view base{job.opts.priority};
          if (fields[3].size() >= SIZE_MAX - base.size()) return invalid(box, "reserve too long");
          const auto extent = base.size() + 1 + fields[3].size();
          if (!work.take(extent) || !joined.resize(extent, err)) return false;
          __builtin_memcpy(joined.data(), base.data(), base.size());
          joined[base.size()] = ',';
          __builtin_memcpy(joined.data() + base.size() + 1, fields[3].data(), fields[3].size());
          list = {joined.data(), extent};
          combine = fields[2] == "1";
          combined += combine;
        } else if (adaptive) {
          string_view fields[7];
          if (!reader.row(text, fields) || !premise::number(fields[1], grow) || grow > capacity ||
              !premise::number(fields[2], bundle) || !bundle || bundle > capacity ||
              !premise::number(fields[3], omissions) || !omissions || omissions > capacity ||
              !premise::flag(fields[4]) || !premise::number(fields[5], refine_limit) || !refine_limit ||
              refine_limit > SIZE_MAX)
            return invalid(box, "expected a positive descendant refinement limit");
          combine = fields[4] == "1";
          combined += combine;
          list = fields[6];
        } else if (matched) {
          string_view fields[6];
          if (!reader.row(text, fields) || !premise::number(fields[1], grow) || grow > capacity ||
              !premise::number(fields[2], bundle) || !bundle || bundle > capacity ||
              !premise::number(fields[3], omissions) || !omissions || omissions > capacity ||
              !premise::flag(fields[4]))
            return invalid(box, "expected bundle and omission limits 1-32 and a combination flag");
          combine = fields[4] == "1";
          combined += combine;
          list = fields[5];
        } else if (bundles) {
          string_view fields[4];
          if (!reader.row(text, fields) || !premise::number(fields[1], grow) || grow > capacity ||
              !premise::number(fields[2], bundle) || !bundle || bundle > capacity)
            return invalid(box, "expected growth and nonzero bundle limits up to 32");
          list = fields[3];
        } else if (growing) {
          string_view fields[3];
          if (!reader.row(text, fields) || !premise::number(fields[1], grow) || grow > capacity)
            return invalid(box, "expected a growth limit up to 32");
          list = fields[2];
        } else {
          string_view fields[2];
          if (!reader.row(text, fields)) return false;
          list = fields[1];
        }
        if (list != "-") {
          if (!preferences(list)) return false;
          ++custom;
          reset = true;
        } else if (reset) {
          if (!preferences(job.opts.priority)) return false;
          reset = false;
        }
      } else if (automatic) text = text.substr(tab + 1);
      ++selected;
      branch b{*this, box};
      b.grow = unsigned(grow);
      b.fixed = supplied ? defaults : 0;
      b.bundle = supplied ? n - defaults : unsigned(bundle);
      b.omissions = unsigned(omissions);
      b.refine_limit = size_t(refine_limit);
      b.combine = combine;
      if (!s.load(s.seeds.roots[i]) || !b.solve(&text)) return false;
    }
    if (!selected) return invalid(0, "empty transfer receipt set");
    for (size_t i = 0; i < seen.size(); ++i) {
      if (seen[i]) continue;
      branch b{*this, s.seeds.roots[i].leaf};
      if (!s.load(s.seeds.roots[i]) || !b.solve(nullptr)) return false;
    }
    for (unsigned i = 0; i <= end; ++i)
      if (!emit(0, i, all[i])) return false;
    int order{};
    if (!math.compare(all[0].mass, s.base, order)) return false;
    if (order > 0) return invalid(0, "transfer input exceeds the original family");
    transfer_work += work.used - start;
    return (!growing || (screen.flush() && joint.flush())) &&
           prices.flush() && clauses.flush() && counts.flush() && pieces.flush();
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> mass{memory, true}, cells{memory, true};
    if (!math.decimal(all[end].mass, mass) || !math.decimal(all[end].cells, cells)) return false;
    json_writer j{sink};
    j.object().field("schema", queued ? "larch3.transfer.v4" : matched ? "larch3.transfer.v3" :
                               growing ? "larch3.transfer.v2" : "larch3.transfer.v1")
        .field("source_sha256", job.pin).field("ceiling", s.ceiling).field("conditional", true)
        .field("premise_sha256", job.opts.extend).field("priority", job.opts.priority)
        .field("best_sha256", best_pin).field("absence_best_sha256", absent_pin)
        .field("request_sha256", receipt_pin).field("automatic", automatic).field("bank", bank.size())
        .field("boxes", s.seeds.roots.size()).field("selected", selected)
        .field("tests", tested).field("strict", strict)
        .field("singles", hits[1]).field("pairs", hits[2]).field("triples", hits[3])
        .field("pieces", all[end].pieces).field("residual", string_view{mass.data(), mass.size()})
        .field("max_cells", string_view{cells.data(), cells.size()})
        .field("bank_work", bank_work).field("menu_work", menu_work)
        .field("pricing_work", all[end].pricing).field("transfer_work", transfer_work);
    if (custom) j.field("overrides", custom);
    if (supplied) j.field("supplied", true);
    if (projected) j.field("projection", true);
    if (queued) j.field("scope", "queue").field("omission_tests", omission_tests);
    if (adaptive || queued) j.field("refined", refined).field("rare_hits", rare_hits);
    if (matched || job.opts.reverse_delete) j.field("reverse_delete", job.opts.reverse_delete);
    if (matched)
      j.field("combined", combined).field("omission_tests", omission_tests)
       .field("products", products).field("product_strict", product_strict);
    if (growing)
      j.field("screen_tests", scanned).field("screen_work", screen_work).field("added", enlarged)
       .field("joint_tests", joint_tests).field("joint_strict", joint_strict).field("joint_work", joint_work);
    return j.end().finish_line();
  }
};

}  // namespace

bool transfer(priced_extension& search) noexcept {
  study p{search};
  return search.job.artifact("/transfer-prices.tsv", [&](byte_sink a) noexcept {
    p.prices = a;
    return search.job.artifact("/transfer-clauses.tsv", [&](byte_sink b) noexcept {
      p.clauses = b;
      return search.job.artifact("/transfer-counts.tsv", [&](byte_sink c) noexcept {
        p.counts = c;
        return search.job.artifact("/transfer-pieces.tsv", [&](byte_sink d) noexcept {
          p.pieces = d;
          return p.solve();
        });
      });
    });
  }) && search.job.artifact("/transfer.json", [&](byte_sink sink) noexcept { return p.report(sink); });
}

}  // namespace matsen::larch3::family_commands
