#include "topology_certify_near_floor.hpp"
#include "topology_certify_near_floor_basis.hpp"

#include "topology_certify_network_catalog.hpp"

namespace matsen {
namespace {

using namespace topology_network_detail;

bool equal(const uint64_t* a, const uint64_t* b, size_t words) noexcept {
  for (size_t i = 0; i < words; ++i)
    if (a[i] != b[i]) return false;
  return true;
}

bool crossing(const uint64_t* a, const uint64_t* b, size_t words) noexcept {
  bool both{}, one{}, two{};
  for (size_t i = 0; i < words; ++i) {
    both |= bool(a[i] & b[i]);
    one |= bool(a[i] & ~b[i]);
    two |= bool(b[i] & ~a[i]);
  }
  return both && one && two;  // The reference is outside both.
}

bool validate_scope(topology_network_scope scope, size_t names, size_t words,
                    topology_bound_meter& work, bool& inconsistent, error& err) noexcept {
  const auto validate = [&](const uint64_t* sides, size_t count) noexcept {
    if ((count && !sides) || count > SIZE_MAX / words)
      return fail(err, errc::invalid_graph, count, "near-floor cut extent is invalid");
    for (size_t i = 0; i < count; ++i) {
      if (!work.take(words)) return false;
      const auto* side = sides + i * words;
      size_t population{};
      for (size_t j = 0; j < words; ++j) population += size_t(__builtin_popcountll(side[j]));
      if (bit(side, names - 1) || (names % 64 && side[words - 1] >> (names % 64)) ||
          population < 2 || population >= names - 1)
        return fail(err, errc::invalid_graph, i, "near-floor cut is not a proper reference-oriented clade");
    }
    return true;
  };
  if (!validate(scope.required, scope.required_count) || !validate(scope.forbidden, scope.forbidden_count))
    return false;
  for (size_t i = 0; i < scope.required_count && !inconsistent; ++i) {
    const auto* side = scope.required + i * words;
    for (size_t j = 0; j < i && !inconsistent; ++j) {
      if (!work.take(words)) return false;
      inconsistent = crossing(side, scope.required + j * words, words);
    }
    for (size_t j = 0; j < scope.forbidden_count && !inconsistent; ++j) {
      if (!work.take(words)) return false;
      inconsistent = equal(side, scope.forbidden + j * words, words);
    }
  }
  return true;
}

// One cube fixes all bits in this cut's variable part (or its complement)
// to a common Boolean value. Alternatives are disjoint/subset/superset
// relations of the side to a required clade.
struct cube { const uint64_t* cut{}; bool complement{}, yes{}; };
struct clause { cube choices[3]{}; size_t count{}; };

struct branch_state {
  const clause* branch{};
  uint8_t eligible{};
  bool impossible{}, forced{};
};

class symbolic_search {
  const topology_network_scope* scopes_;
  topology_near_floor_outcome* outcomes_;
  size_t scope_count_, words_, open_{}, state_limit_;
  topology_bound_meter& work_;
  topology_near_floor_report& report_;
  error& err_;
  buffer<uint64_t> shared_required_, shared_forbidden_, blocked_, scratch_, stack_;
  buffer<clause> clauses_;
  const uint64_t* variable_{};

  uint64_t bits(const cube& choice, size_t i) const noexcept {
    return (choice.complement ? ~choice.cut[i] : choice.cut[i]) & variable_[i];
  }

  bool required(const uint64_t* cut, const uint64_t* fixed, uint8_t tag,
                bool& possible) noexcept {
    if (!work_.take(words_)) return false;
    bool intersects{}, fixed_uncovered{}, cut_uncovered{}, in_variable{}, out_variable{};
    for (size_t i = 0; i < words_; ++i) {
      intersects |= bool(cut[i] & fixed[i]);
      fixed_uncovered |= bool(fixed[i] & ~cut[i]);
      cut_uncovered |= bool(cut[i] & ~(fixed[i] | variable_[i]));
      in_variable |= bool(cut[i] & variable_[i]);
      out_variable |= bool(~cut[i] & variable_[i]);
    }

    clause proposed{};
    if (!intersects) {
      if (!in_variable) { possible = true; return true; }
      proposed.choices[proposed.count++] = {cut, false, tag == 2};
    }
    if (!fixed_uncovered) {
      if (!out_variable) { possible = true; return true; }
      proposed.choices[proposed.count++] = {cut, true, tag == 2};
    }
    if (!cut_uncovered) {
      if (!in_variable) { possible = true; return true; }
      proposed.choices[proposed.count++] = {cut, false, tag == 1};
    }
    possible = bool(proposed.count);
    return !possible || push(clauses_, proposed, work_, err_);
  }

  bool block_point(const uint64_t* cut, const uint64_t* fixed, uint8_t tag) noexcept {
    if (!work_.take(words_)) return false;
    for (size_t i = 0; i < words_; ++i)
      if ((cut[i] & ~variable_[i]) != fixed[i]) return true;
    const auto get = [&](size_t i) noexcept { return (tag == 1 ? cut[i] : ~cut[i]) & variable_[i]; };
    for (size_t row = 0; row < blocked_.size(); row += words_) {
      if (!work_.take(words_)) return false;
      bool same = true;
      for (size_t i = 0; i < words_; ++i) same &= get(i) == blocked_[row + i];
      if (same) return true;
    }
    for (size_t i = 0; i < words_; ++i)
      if (!push(blocked_, get(i), work_, err_)) return false;
    return true;
  }

  bool refine(uint64_t* yes, uint64_t* no, uint64_t* force_yes, uint64_t* force_no,
              branch_state& branch) noexcept {
    branch = {};
    if (!work_.take(words_)) return false;
    for (size_t i = 0; i < words_; ++i) { force_yes[i] = 0; force_no[i] = 0; }
    size_t smallest = 4;
    for (const auto& condition : clauses_) {
      if (!work_.take(words_ * (condition.count + 1))) return false;
      uint8_t eligible{};
      bool satisfied{}, may_yes{}, may_no{};
      for (size_t c = 0; c < condition.count; ++c) {
        const auto& choice = condition.choices[c];
        const auto* accepted = choice.yes ? yes : no;
        const auto* rejected = choice.yes ? no : yes;
        bool conflicts{}, needs{};
        for (size_t i = 0; i < words_; ++i) {
          const auto mask = bits(choice, i);
          conflicts |= bool(mask & rejected[i]);
          needs |= bool(mask & ~accepted[i]);
        }
        if (conflicts) continue;
        if (!needs) { satisfied = true; break; }
        eligible |= uint8_t(1U << c);
        may_yes |= choice.yes;
        may_no |= !choice.yes;
      }
      if (satisfied) continue;
      if (!eligible) { branch.impossible = true; return true; }

      if (!(may_yes && may_no)) {
        auto* forced = may_yes ? force_yes : force_no;
        for (size_t i = 0; i < words_; ++i) {
          uint64_t common = variable_[i];
          for (size_t c = 0; c < condition.count; ++c)
            if (eligible & (1U << c)) common &= bits(condition.choices[c], i);
          forced[i] |= common;
        }
      }
      const auto count = size_t(__builtin_popcount(unsigned(eligible)));
      if (count < smallest) {
        smallest = count;
        branch.branch = &condition;
        branch.eligible = eligible;
      }
    }
    for (size_t i = 0; i < words_; ++i) {
      const auto next_yes = yes[i] | force_yes[i], next_no = no[i] | force_no[i];
      if (next_yes & next_no) { branch.impossible = true; return true; }
      branch.forced |= (next_yes != yes[i]) || (next_no != no[i]);
      yes[i] = next_yes;
      no[i] = next_no;
    }
    return true;
  }

  bool has_unblocked(const uint64_t* yes, const uint64_t* no, bool& found) noexcept {
    if (!work_.take(words_ + blocked_.size())) return false;
    size_t free{}, vetoed{};
    for (size_t i = 0; i < words_; ++i)
      free += size_t(__builtin_popcountll(variable_[i] & ~(yes[i] | no[i])));
    for (size_t row = 0; row < blocked_.size(); row += words_) {
      bool consistent = true;
      for (size_t i = 0; i < words_; ++i)
        consistent &= (blocked_[row + i] & yes[i]) == yes[i] && !(blocked_[row + i] & no[i]);
      vetoed += consistent;
    }
    // Count only up to the number of explicit vetoes, with no large shifts.
    found = free >= 8 * sizeof(size_t) || (size_t{1} << free) > vetoed;
    return true;
  }

  bool assignment(bool& found) noexcept {
    found = false;
    if (clauses_.empty() && blocked_.empty()) { found = true; return true; }
    if (!work_.take(4 * words_) || !scratch_.resize(4 * words_, err_)) return false;
    stack_.clear();
    if (state_limit_ == 0) { report_.cap = topology_near_floor_cap::dpll; return true; }
    if (!work_.take(2 * words_) || !stack_.resize(2 * words_, err_)) return false;
    auto* yes = scratch_.data();
    auto* no = yes + words_;
    auto* force_yes = no + words_;
    auto* force_no = force_yes + words_;
    size_t discharged{};
    while (!stack_.empty()) {
      if (!work_.take(2 * words_)) return false;
      const auto tail = stack_.size() - 2 * words_;
      for (size_t i = 0; i < words_; ++i) {
        yes[i] = stack_[tail + i];
        no[i] = stack_[tail + words_ + i];
      }
      if (!stack_.resize(tail, err_)) return false;
      branch_state branch{};
      do {
        if (discharged == state_limit_) { report_.cap = topology_near_floor_cap::dpll; return true; }
        ++discharged;
        ++report_.symbolic_states;
        if (!refine(yes, no, force_yes, force_no, branch)) return false;
      } while (branch.forced && !branch.impossible);
      if (branch.impossible) continue;
      if (!branch.branch) {
        if (!has_unblocked(yes, no, found)) return false;
        if (found) return true;
        continue;
      }
      const auto& choices = *branch.branch;
      const auto pending = stack_.size() / (2 * words_);
      if (size_t(__builtin_popcount(unsigned(branch.eligible))) > state_limit_ - pending) {
        report_.cap = topology_near_floor_cap::dpll;
        return true;
      }
      for (size_t index = 0; index < choices.count; ++index) {
        if (!(branch.eligible & (1U << index))) continue;
        const auto& choice = choices.choices[index];
        for (size_t i = 0; i < words_; ++i)
          if (!push(stack_, yes[i] | (choice.yes ? bits(choice, i) : 0), work_, err_)) return false;
        for (size_t i = 0; i < words_; ++i)
          if (!push(stack_, no[i] | (!choice.yes ? bits(choice, i) : 0), work_, err_)) return false;
      }
    }
    return true;
  }

  bool survives(const topology_near_floor_shape& shape, topology_network_scope scope,
                bool& found) noexcept {
    found = false;
    variable_ = shape.free_names;
    clauses_.clear();
    blocked_.clear();
    if (!scope.required_count && !scope.forbidden_count) { found = true; return true; }
    // Fixed positive cuts are cheap vetoes, even in a repeated family.
    for (size_t i = 0; i < shape.vertices; ++i) {
      if (i == shape.root || shape.tags[i] == 1 || shape.tags[i] == 2) continue;
      const auto* fixed = shape.sides + i * words_;
      const auto get = [&](size_t w) noexcept { return fixed[w] | (shape.tags[i] == 3 ? variable_[w] : 0); };
      for (size_t j = 0; j < scope.required_count; ++j) {
        const auto* target = scope.required + j * words_;
        if (!work_.take(words_)) return false;
        bool hit{}, one{}, two{};
        for (size_t w = 0; w < words_; ++w) {
          const auto side = get(w);
          hit |= bool(target[w] & side);
          one |= bool(target[w] & ~side);
          two |= bool(~target[w] & side);
        }
        if (hit && one && two) return true;
      }
      for (size_t j = 0; j < scope.forbidden_count; ++j) {
        const auto* target = scope.forbidden + j * words_;
        if (!work_.take(words_)) return false;
        bool same = true;
        for (size_t w = 0; w < words_; ++w) same &= target[w] == get(w);
        if (same) return true;
      }
    }
    for (size_t i = 0; i < shape.vertices; ++i) {
      const auto tag = shape.tags[i];
      if (i == shape.root || (tag != 1 && tag != 2)) continue;
      const auto* fixed = shape.sides + i * words_;
      for (size_t j = 0; j < scope.required_count; ++j) {
        bool possible{};
        if (!required(scope.required + j * words_, fixed, tag, possible)) return false;
        if (!possible) return true;
      }
      for (size_t j = 0; j < scope.forbidden_count; ++j)
        if (!block_point(scope.forbidden + j * words_, fixed, tag)) return false;
    }
    return assignment(found);
  }

  bool has(const uint64_t* cut, const uint64_t* rows, size_t count, bool& found) noexcept {
    found = false;
    for (size_t j = 0; j < count; ++j) {
      if (!work_.take(words_)) return false;
      if (equal(cut, rows + j * words_, words_)) { found = true; break; }
    }
    return true;
  }

  bool common(bool required, size_t first, buffer<uint64_t>& out) noexcept {
    const auto& scope = scopes_[first];
    const auto* source = required ? scope.required : scope.forbidden;
    const auto count = required ? scope.required_count : scope.forbidden_count;
    for (size_t i = 0; i < count; ++i) {
      if (!work_.take()) return false;
      const auto* cut = source + i * words_;
      bool shared = true;
      for (size_t j = first + 1; j < scope_count_ && shared; ++j) {
        if (outcomes_[j] != topology_near_floor_outcome::open) continue;
        const auto& next = scopes_[j];
        if (!has(cut, required ? next.required : next.forbidden,
                 required ? next.required_count : next.forbidden_count, shared)) return false;
      }
      if (shared)
        for (size_t w = 0; w < words_; ++w)
          if (!push(out, cut[w], work_, err_)) return false;
    }
    return true;
  }

 public:
  symbolic_search(const topology_network_scope* scopes, topology_near_floor_outcome* outcomes,
                  size_t count, size_t words, topology_near_floor_limits limits, memory_budget& memory,
                  topology_bound_meter& work, topology_near_floor_report& report, error& err) noexcept
      : scopes_{scopes}, outcomes_{outcomes}, scope_count_{count}, words_{words},
        state_limit_{limits.dpll_states}, work_{work}, report_{report}, err_{err},
        shared_required_{memory, true}, shared_forbidden_{memory, true}, blocked_{memory, true},
        scratch_{memory, true}, stack_{memory, true}, clauses_{memory, true} {}

  bool prepare(size_t names) noexcept {
    size_t first = absent;
    for (size_t i = 0; i < scope_count_; ++i) {
      bool inconsistent{};
      if (!validate_scope(scopes_[i], names, words_, work_, inconsistent, err_)) return false;
      if (inconsistent) outcomes_[i] = topology_near_floor_outcome::excluded;
      else {
        if (first == absent) first = i;
        ++open_;
      }
    }
    return open_ < 2 || (common(true, first, shared_required_) && common(false, first, shared_forbidden_));
  }

  bool inspect(const topology_near_floor_shape& shape, bool& retained) noexcept {
    const topology_network_scope shared{
      shared_required_.data(), shared_forbidden_.data(), shared_required_.size() / words_,
      shared_forbidden_.size() / words_,
    };
    if (open_ > 1 && (shared.required_count || shared.forbidden_count)) {
      bool found{};
      if (!survives(shape, shared, found)) return false;
      if (report_.cap != topology_near_floor_cap::none) { retained = true; return true; }
      if (!found) { ++report_.shared_vetoes; return true; }
    }
    for (size_t i = 0; i < scope_count_; ++i) {
      if (!work_.take()) return false;
      if (outcomes_[i] != topology_near_floor_outcome::open) continue;
      bool found{};
      ++report_.scoped_checks;
      if (!survives(shape, scopes_[i], found)) return false;
      if (report_.cap != topology_near_floor_cap::none) { retained = true; return true; }
      if (found) {
        outcomes_[i] = topology_near_floor_outcome::relaxed_survivor;
        report_.retained = true;
        --open_;
      }
    }
    retained = !open_;
    return true;
  }

  bool open() const noexcept { return open_ != 0; }

  cut_basis_request cuts() const noexcept {
    return {scopes_, outcomes_, scope_count_,
            {shared_required_.data(), nullptr, shared_required_.size() / words_, 0}};
  }
};

} // namespace

bool check_topology_near_floor(const topology_counted_block& block, size_t width, uint64_t checked_floor,
                                uint64_t minimum, uint64_t maximum, const topology_network_scope* scopes,
                                size_t scope_count, memory_budget& memory, topology_bound_meter& work,
                                topology_near_floor_report& report, topology_near_floor_outcome* outcomes,
                                error& err, topology_near_floor_limits limits) noexcept {
  report = {};
  if (!scopes || !outcomes || !scope_count || block.names_to_row.empty() || minimum < checked_floor)
    return fail(err, errc::invalid_graph, scope_count, "invalid symbolic near-floor request");
  for (size_t i = 0; i < scope_count; ++i) outcomes[i] = topology_near_floor_outcome::open;
  if (scope_count > limits.scopes) { report.cap = topology_near_floor_cap::scopes; return true; }
  if (minimum <= maximum && maximum - checked_floor > 1) {
    report.cap = topology_near_floor_cap::score_range;
    return true;
  }
  const auto words = words_for(block.names_to_row.size());
  if (words > SIZE_MAX / 4 || limits.dpll_states > SIZE_MAX / (2 * words))
    return fail(err, errc::overflow, words, "near-floor symbolic stack extent overflows");
  symbolic_search search{scopes, outcomes, scope_count, words, limits, memory, work, report, err};
  if (!search.prepare(block.names_to_row.size())) return false;
  report.catalogue_complete = true;
  for (auto score = minimum; search.open() && score <= maximum;) {
    topology_near_floor_report shapes{};
    const auto visit = [](void* raw, const topology_near_floor_shape& shape, bool& retained, error&) noexcept {
      return static_cast<symbolic_search*>(raw)->inspect(shape, retained);
    };
    // These are budgets for the whole interval, not fresh per score.
    auto slice = limits;
    slice.catalogue.prefixes -= report.prefixes;
    slice.families -= report.families;
    slice.edge_sets -= report.edge_sets;
    slice.shapes -= report.shapes;
    const auto cuts = search.cuts();
    const bool success = visit_filtered_near_floor(block, width, checked_floor, score, memory, work, shapes,
                                                  visit, &search, err, slice, limits.cut_basis ? &cuts : nullptr);
    report.catalogue_complete &= shapes.catalogue_complete;
    if (report.catalogue_vertices < shapes.catalogue_vertices) report.catalogue_vertices = shapes.catalogue_vertices;
    report.prefixes += shapes.prefixes;
    report.families += shapes.families;
    report.repeated_families += shapes.repeated_families;
    report.edge_sets += shapes.edge_sets;
    report.shapes += shapes.shapes;
    report.basis_families += shapes.basis_families;
    if (report.basis_max_unpinned < shapes.basis_max_unpinned)
      report.basis_max_unpinned = shapes.basis_max_unpinned;
    report.basis_assignments += shapes.basis_assignments;
    report.basis_ranks += shapes.basis_ranks;
    report.basis_vetoes += shapes.basis_vetoes;
    report.basis_singles += shapes.basis_singles;
    report.basis_pairs += shapes.basis_pairs;
    report.catalogue_cap = shapes.catalogue_cap;
    if (report.cap == topology_near_floor_cap::none) report.cap = shapes.cap;
    if (!success) return false;
    if (report.cap != topology_near_floor_cap::none) return true;
    if (score == maximum) break;
    ++score;
  }
  for (size_t i = 0; i < scope_count; ++i)
    if (outcomes[i] == topology_near_floor_outcome::open) outcomes[i] = topology_near_floor_outcome::excluded;
  report.complete = true;
  return true;
}

} // namespace matsen
