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
  string_view mass{};
  bool rejected{};
};

struct question {
  uint64_t site, states;
  string_view key;
};

struct sweep {
  uint64_t parent, questions, count, cost;
  string_view mode;
  bool stopped, excluded{};
  string_view yes{}, no{};
};

struct terminal_reader : tables {
  string_view boxes, trials, visits;
  buffer<size_t> origins{job.memory};
  buffer<cell> inherited{job.memory, true};
  buffer<question> menu{job.memory, true};
  buffer<uint64_t> trial_mask{job.memory, true};
  tally initial{*this}, prior{*this}, residual{*this};
  uint64_t seed{}, clauses{}, tests{}, budget{};
  size_t id{};
  bool controls{};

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
    const auto* p = scratch.data();
    const symbolic_masks need{b.start == b.middle ? nullptr : p + b.start, (b.middle - b.start) / width};
    const symbolic_masks ban{b.middle == b.end ? nullptr : p + b.middle, (b.end - b.middle) / width};
    return live.save(b.id, width, need, ban, {}, work, err) && push(origins, size_t(seed)) &&
           kept.add(b.mass);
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

  // A10 visits every singleton or every pair in successive prefixes of
  // its ranked menu. The work allowance is checked before each trial.
  bool probe(sweep& s, string_view mass) noexcept {
    const bool paired = s.mode == "pair", split = s.mode == "split";
    const auto limit = paired || s.mode == "limited" ? budget : 0;
    uint64_t spent{};
    size_t i{}, j = paired ? 1 : 0;
    menu.clear();
    tally cells{*this};
    for (uint64_t t = 0; t < s.count; ++t) {
      string_view f[18];
      if (!row(trials, f)) return false;
      uint64_t flags{}, cost{};
      if (j >= s.questions || (limit && spent >= limit) || (split && t) ||
          !equals(f[0], s.parent) || !equals(f[1], t + 1) || !number(f[16], flags) || flags > 15 ||
          !number(f[17], cost) || !cost || cost > UINT64_MAX - spent)
        return invalid("invalid disjoint trial");
      spent += cost;
      if (!query(f + 2, paired ? i : j)) return false;
      if (paired) {
        if (!query(f + 5, j)) return false;
        if (f[4] == f[7]) return invalid("repeated disjoint pair mask");
      } else if (f[5] != "0" || f[6] != "0" || f[7] != "-" || f[9] != "0" || f[11] != "0") {
        return invalid("invalid disjoint singleton");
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
      s.excluded |= flags != 0;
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
    const bool pending = j < s.questions && !(split && s.count);
    return (spent == s.cost && pending == s.stopped && (!pending || (limit && spent >= limit))) ||
           invalid("inconsistent disjoint stopping point");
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
        !number(v[2], cuts) || cuts > UINT64_MAX - clauses || !number(v[3], count) ||
        !decimal(v[4], true) || smaller(v[1], v[4]) || (!cuts && (count != 1 || v[1] != v[4])) ||
        !number(v[5], s.parent) || !number(v[7], s.questions) || !number(v[8], s.count) ||
        !number(v[9], s.cost) || !flag(v[10]) || !number(v[11], fresh) || !decimal(v[13], true) ||
        (s.mode != "carry" && s.mode != "single" && s.mode != "split" &&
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
    if (!probe(s, chosen.mass)) return false;

    // A nonempty rejection set replaces its parent even if the remaining
    // conjunction is impossible and produced no children. A split always
    // replaces the tested parent with both complementary answers.
    const bool split = s.mode == "split" && s.count;
    const bool replaced = split || s.excluded;
    if ((!replaced && fresh) || (split && fresh != 2)) return invalid("incorrect disjoint replacement");
    for (const auto& b : inherited) {
      if (!work.take()) return false;
      if (!(replaced && b.id == chosen.id) && !retain(b, kept)) return false;
    }
    for (uint64_t i = 0; i < fresh; ++i) {
      cell b{};
      if (!box(s.parent, b) || !child(b, chosen, s, !i) || !children.add(b.mass) || !retain(b, kept))
        return false;
    }
    if (replaced && (split ? children.compare(chosen.mass) != 0 : children.compare(chosen.mass) >= 0))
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
    if (report.size() > UINT64_MAX / 24 || !work.take(24 * report.size())) return false;
    constexpr string_view prefix = "{\"schema\":\"larch3.disjoint.v1\",\"source_sha256\":\"";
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
        !header(common, "site\tstates\tbinary\tmask\trequired\tforbidden\n")) return false;
    while (!visits.empty())
      if (!visit()) return false;
    if (!boxes.empty() || !trials.empty()) return invalid("surplus disjoint records");
    if (!common_proof()) return false;
    if (!best.empty() || !variants.empty() || !equals(field("\"roots\":"), round) ||
        !equals(field("\"clauses\":"), clauses) || !equals(field("\"boxes\":"), id) ||
        !equals(field("\"open\":"), live.roots.size()) || !equals(field("\"tests\":"), tests) ||
        !equals(field("\"proofs\":"), proofs) || !total("\"initial\":", initial) ||
        !total("\"inherited\":", prior) || !total("\"residual\":", residual))
      return invalid("inconsistent disjoint totals");
    return separated() && work.take(0);
  }
};

}  // namespace

bool read_terminals(run& job, string_view result_json, size_t tips, uint64_t ceiling,
                    adaptive_inputs& seeds, buffer<size_t>& origins) noexcept {
  if (!job.opts.extend || !job.opts.reuse || result_json.empty() || tips < 2 || tips > SIZE_MAX / 2)
    return fail(job.err, errc::invalid_graph, 0, "invalid disjoint inputs");
  buffer<uint8_t> raw[7];
  string_view data[8]{result_json};
  if (!pinned(job, true, data, raw)) return false;
  terminal_reader r{{job, tips, (tips - 1) / 64 + 1, data[1], data[5], data[6], data[7], true},
                    data[2], data[3], data[4]};
  r.ceiling = ceiling;
  if (!r.parse()) return false;
  seeds = static_cast<adaptive_inputs&&>(r.live);
  origins = static_cast<buffer<size_t>&&>(r.origins);
  return true;
}

}  // namespace matsen::larch3::family_commands
