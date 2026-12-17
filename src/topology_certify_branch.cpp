#include "topology_certify_branch.hpp"
#include "topology_certify_bank_pin.hpp"
#include "topology_certify_repack.hpp"
#include "topology_certify_verify_internal.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

struct decision {
  size_t column;
  uint64_t cut;
  hybrid_range previous;
  bool right;
};

// A private checkpoint is just a prefix of the preorder traversal. A
// missing record denotes the next open box. Reconstruct the path from
// the root, never from saved ranges, simplex state or claimed endpoints.
// The bank may have grown by appending rows after the previous run.
struct history {
  const hybrid_bank& bank;
  topology_bound_meter& work;
  branch_report& report;
  static constexpr size_t limit = 8 * 1024 * 1024;
  // Private L3BOX001 little-endian format. Each record has two words.
  // Positive first word means (column+1, cut). Zero means (0, count)
  // followed by count (row, multiplier) pairs at the fixed 1e9 scale.
  static constexpr uint64_t magic = 0x313030584f42334cULL;
  static constexpr size_t header_size = 7 * 8 + 32, pair_size = 16;
  size_t primitives;
  uint64_t budget;
  bank_prefix previous{};
  ogi::sha256_digest current{};
  bool saving{};
  size_t offset{};

  bool discard() noexcept {
    report.ignored_history = 1;
    offset = 0;
    return true;
  }

  static void put(uint8_t*& p, uint64_t value) noexcept {
    for (unsigned j = 0; j < 8; ++j) *p++ = uint8_t(value >> (8 * j));
  }

  uint64_t read() noexcept {
    uint64_t value = 0;
    for (unsigned j = 0; j < 8; ++j) value |= uint64_t(report.prior[offset++]) << (8 * j);
    return value;
  }

  bool identify(ogi::sha256_digest& hash, const bank_prefix* view = nullptr) noexcept {
    // Advice is optional. Do not spend the entire search hashing a bank.
    auto local = work;
    local.limit = local.used + (local.limit - local.used) / 4;
    error ignored{};
    const auto ok = bank_pin(bank, hash, local, ignored, view);
    work.used = local.used;
    work.next_clock_check = local.next_clock_check;
    if (local.stop != topology_bound_stop::work_limit) work.stop = local.stop;
    return ok;
  }

  bool start() noexcept {
    if (!report.save_checkpoint && !report.prior_size) return true;
    saving = report.save_checkpoint && identify(current);
    if (work.stop != topology_bound_stop::none) return false;
    if (!report.prior_size) return true;
    if (!report.prior || report.prior_size > limit || report.prior_size <= header_size ||
        (report.prior_size - header_size) % pair_size)
      return discard();
    if (!work.take(header_size)) return false;
    if (read() != magic || read() != bank.base || read() != budget || read() != bank.sites) return discard();
    const auto cols = read(), rows = read(), old = read();
    // A changed bank can still suggest legal splits. Its leaf terms
    // are ineligible unless the original row prefix matches exactly.
    bool match = cols >= bank.sites && cols <= bank.columns && rows && old <= rows && old <= primitives &&
                 rows - old <= bank.rows.size() - primitives;
    const bank_prefix view{size_t(rows), size_t(cols), size_t(old), match ? primitives - size_t(old) : 0};
    auto digest = current;
    if (match) {
      // Avoid paying twice for the same over-budget identity.
      if (report.save_checkpoint && rows == bank.rows.size() && cols == bank.columns)
        match = saving;
      else
        match = identify(digest, &view);
    }
    if (match && !__builtin_memcmp(report.prior + offset, digest.bytes, sizeof(digest.bytes)))
      previous = view;
    else
      report.ignored_history = 1;
    offset = header_size;
    return work.stop == topology_bound_stop::none;
  }

  // Charge serialization while work is still available. Keep only a
  // contiguous prefix of complete records on local exhaustion.
  bool remember(const split_plan& plan) noexcept {
    if (!saving) return true;
    auto& out = report.checkpoint;
    const auto& node = plan.nodes[plan.nodes.size() - 1];
    const auto first = out.empty() ? header_size : out.size();
    if (node.count >= (limit - first) / pair_size) {
      saving = false;
      return true;
    }
    const auto end = first + (1 + node.count) * pair_size;
    const auto grow = end > out.capacity();
    const auto cost = end - out.size() + (grow ? out.size() : 0);
    if (cost > work.limit - work.used) {
      saving = false;
      return true;
    }
    if (!work.take(cost)) return false;
    const auto capacity = out.capacity() > limit / 2 ? limit : out.capacity() * 2;
    error local{};
    if ((grow && !out.reserve(capacity > end ? capacity : end, local)) || !out.resize(end, local)) {
      saving = false;
      return true;
    }
    auto* dst = out.data() + first;
    if (first == header_size) {
      auto* p = out.data();
      put(p, magic);
      put(p, bank.base);
      put(p, budget);
      put(p, bank.sites);
      put(p, bank.columns);
      put(p, bank.rows.size());
      put(p, primitives);
      __builtin_memcpy(p, current.bytes, sizeof(current.bytes));
    }
    put(dst, node.count ? 0 : node.column + 1);
    put(dst, node.count ? node.count : node.cut);
    for (size_t i = 0; i < node.count; ++i) {
      const auto& term = plan.terms[node.first + i];
      put(dst, term.row);
      put(dst, term.multiplier);
    }
    return true;
  }
};

// Minimize sum(site excesses) in a box by reusing the sparse packing
// simplex. A single artificial site t pays for upper-bound violations.
// t >= M*B and t - M*x_j >= M*(B-u_j) give a penalty of M times the
// largest violation. Lower bounds use x_j >= l_j. A finite penalty may
// leave an infeasible advisory point. No auxiliary column, row or mass
// is carried over to a certificate, even at a converged optimum.
struct boxes {
  const hybrid_bank& bank;
  topology_weight_slate_view warm;
  uint64_t budget;
  memory_budget& memory;
  topology_bound_meter& work;
  split_plan& plan;
  branch_report& report;
  error& err;
  size_t primitives;

  static constexpr uint64_t penalty = 128;
  static constexpr uint64_t denominator = 1000000000;
  hybrid_bank lp{memory};
  hybrid_carry carry{memory};
  buffer<hybrid_range> box{memory, true};
  buffer<size_t> shadow{memory, true};
  buffer<decision> path{memory, true};
  buffer<double> masses{memory, true};
  buffer<hybrid_multiplier> terms{memory, true};
  buffer<uint32_t> point{memory, true};
  history saved{bank, work, report, primitives, budget};

  size_t mapped(size_t j) const noexcept { return j + (j >= bank.sites); }

  bool prepare() noexcept {
    const auto n = bank.rows.size(), c = bank.columns, m = bank.coefficients.size();
    if (primitives > n || !bank.sites || bank.sites > c || c > (SIZE_MAX - 1) / 4 ||
        n > SIZE_MAX - 2 * c - 1 || m > SIZE_MAX - 3 * c - 1)
      return fail(err, errc::malformed, c, "invalid split matrix size");
    if (!work.take(3 * c) || !box.resize(c, err) || !shadow.resize(c, err) || !point.resize(c, err) ||
        !work.take(n) || !work.take(m) || !lp.rows.reserve(n + 2 * c + 1, err) ||
        !lp.coefficients.reserve(m + 3 * c + 1, err))
      return false;
    lp.sites = bank.sites + 1;
    lp.columns = bank.columns + 1;
    for (auto& r : box) r.high = budget;
    for (auto r : bank.rows) {
      if (r.first > m || r.count > m - r.first)
        return fail(err, errc::malformed, r.first, "split row out of range");
      if (!lp.rows.push(r, err)) return false;
    }
    for (const auto& a : bank.coefficients) {
      if (a.column >= c) return fail(err, errc::malformed, a.column, "split column out of range");
      if (!lp.coefficients.push({mapped(a.column), a.value}, err)) return false;
    }
    return lp.rows.push({m, 1, penalty * budget}, err) && lp.coefficients.push({bank.sites, 1}, err);
  }

  // Once a variable is split, its two bound rows stay in the model.
  // Updating only RHSs permits an append-only basis across either child.
  bool bounds(size_t j, hybrid_range range) noexcept {
    if (!work.take(8)) return false;
    if (!shadow[j]) {
      shadow[j] = lp.rows.size();
      const auto m = lp.coefficients.size();
      if (!lp.rows.push({m, 1}, err) || !lp.rows.push({m + 1, 2}, err) ||
          !lp.coefficients.push({mapped(j), 1}, err) || !lp.coefficients.push({bank.sites, 1}, err) ||
          !lp.coefficients.push({mapped(j), -int64_t(penalty)}, err))
        return false;
    }
    box[j] = range;
    lp.rows[shadow[j]].rhs = range.low;
    lp.rows[shadow[j] + 1].rhs = penalty * (budget - range.high);
    return true;
  }

  bool leaf(bool& closed) noexcept {
    terms.clear();
    if (!work.take(bank.rows.size())) return false;
    for (size_t j = 0; j < bank.rows.size(); ++j) {
      // Raw masses multiply integer coefficients before any conversion
      // to recipe units. In particular do not apply the divisor twice.
      if (!(masses[j] > 0 && masses[j] <= 1e9)) continue;
      const auto units = uint64_t(masses[j] * double(denominator) + 0.5);
      if (units && !terms.push({j, units}, err)) return false;
    }
    if (terms.empty()) return true;
    if (!exclude(closed)) return false;
    if (closed) ++report.leaves;
    return true;
  }

  bool exclude(bool& closed) noexcept {
    error local{};
    if (!exclude_hybrid_box(bank, terms.data(), terms.size(), denominator, box, budget, memory, work,
                            local)) {
      if (work.stop != topology_bound_stop::none) return false;
      // Rounded advice can fail a strict inequality. Never admit such a leaf.
      if (local.code == errc::malformed || local.code == errc::overflow) return true;
      err = local;
      return false;
    }
    if (!work.take(terms.size()) ||
        !plan.nodes.push({0, 0, plan.terms.size(), terms.size(), denominator}, err))
      return false;
    for (const auto& term : terms)
      if (!plan.terms.push(term, err)) return false;
    closed = true;
    return true;
  }

  bool replay(bool& closed, size_t& column, uint64_t& cut) noexcept {
    if (!saved.offset || saved.offset == report.prior_size) return true;
    if (!work.take(history::pair_size)) return false;
    const auto index = saved.read(), value = saved.read();
    if (index) {
      if (index > box.size()) return saved.discard();
      const auto j = size_t(index - 1);
      if (value < box[j].low || value >= box[j].high) return saved.discard();
      column = j;
      cut = value;
      ++report.reused_splits;
      return true;
    }
    const auto count = value;
    if (!count || count > saved.previous.rows ||
        count > (report.prior_size - saved.offset) / history::pair_size)
      return saved.discard();
    if (!work.take(count * history::pair_size)) return false;
    terms.clear();
    for (size_t i = 0; i < count; ++i) {
      const auto old = saved.read(), mass = saved.read();
      if (old >= saved.previous.rows || !mass) return saved.discard();
      const auto row = saved.previous.ordinal(size_t(old));
      if (i && row <= terms[i - 1].row) return saved.discard();
      if (!terms.push({row, mass}, err)) return false;
    }
    // Identity is just a filter. A resumed leaf must independently pay
    // for the very same integer exclusion as freshly rounded masses.
    if (!exclude(closed)) return false;
    if (!closed) return saved.discard();
    ++report.reused_leaves;
    return true;
  }

  bool branch(const hybrid_repack& fit, size_t& column, uint64_t& cut) noexcept {
    if (!work.take(bank.columns)) return false;
    double best = 1e-8;
    uint64_t remaining = budget;
    bool possible = true;
    for (size_t j = 0; j < bank.columns; ++j) {
      const auto r = box[j];
      double value = fit.dual[mapped(j)];
      if (!(value >= double(r.low))) value = double(r.low);
      if (value > double(r.high)) value = double(r.high);
      point[j] = uint32_t(value + 0.5);
      if (j < bank.sites) {
        if (point[j] > remaining)
          possible = false;
        else
          remaining -= point[j];
      }
      const auto part = value - double(uint64_t(value));
      const auto score = (part < 0.5 ? part : 1 - part) * (j < bank.sites ? 2 : 1);
      if (score > best) {
        column = j;
        cut = uint64_t(value);
        best = score;
      }
    }
    if (!possible) return true;
    // Rounding sometimes already gives an integer challenger, even with
    // many fractional coordinates. Recheck all unprojected inequalities.
    for (const auto& row : bank.rows) {
      if (!work.take(row.count) || !work.take()) return false;
      __int128_t sum{};
      for (size_t i = 0; i < row.count; ++i) {
        const auto& a = bank.coefficients[row.first + i];
        if (__builtin_add_overflow(sum, __int128_t(point[a.column]) * a.value, &sum)) return true;
      }
      if (sum < row.rhs) return true;
    }
    report.survived = true;
    report.survivor = static_cast<buffer<uint32_t>&&>(point);
    return true;
  }

  bool solve(bool& closed, size_t& j, uint64_t& cut) noexcept {
    if (report.nodes >= report.nodes_limit || report.pivots >= report.pivot_limit) {
      report.limited = true;
      return true;
    }
    ++report.nodes;
    hybrid_repack fit{memory};
    const auto pivots = report.pivot_limit - report.pivots;
    if (!repack_hybrid(lp, memory, work, fit, err, report.nodes == 1 ? warm : topology_weight_slate_view{},
                       size_t(pivots), &masses, true, nullptr, &carry, bank.rows.size(), true))
      return false;
    report.pivots += fit.pivots;
    report.restored = carry.restores;
    if (!leaf(closed)) return false;
    if (!closed) {
      if (!branch(fit, j, cut)) return false;
      if (report.survived) return true;
      // A saved split may defer both children to a later call.
      if (j == SIZE_MAX || (!saved.saving && report.nodes_limit - report.nodes < 2)) report.limited = true;
    }
    return true;
  }

  bool run() noexcept {
    if (!prepare() || !saved.start()) return false;
    for (;;) {
      if (path.size() > report.depth) report.depth = path.size();
      bool closed{};
      size_t j = SIZE_MAX;
      uint64_t cut{};
      if (!replay(closed, j, cut)) return false;
      if (!closed && j == SIZE_MAX && !solve(closed, j, cut)) return false;
      if (report.survived || report.limited) return true;
      if (!closed) {
        if (!path.push({j, cut, box[j], false}, err) || !plan.nodes.push({j, cut}, err) ||
            !saved.remember(plan) || !bounds(j, {box[j].low, cut}))
          return false;
        continue;
      }
      if (!saved.remember(plan)) return false;
      while (!path.empty()) {
        auto& step = path[path.size() - 1];
        if (!step.right) {
          step.right = true;
          if (!bounds(step.column, {step.cut + 1, step.previous.high})) return false;
          break;
        }
        if (!bounds(step.column, step.previous)) return false;
        path.pop();
      }
      if (path.empty()) {
        if (saved.offset && saved.offset != report.prior_size) saved.discard();
        report.proved = true;
        report.lower = bank.base + budget + 1;
        return work.take(0);
      }
    }
  }
};

struct output {
  buffer<uint8_t>& bytes;
  topology_bound_meter& work;
  error& err;
  static bool append(void* context, string_view value) noexcept {
    auto& self = *static_cast<output*>(context);
    auto& dst = self.bytes;
    if (value.size() > SIZE_MAX - dst.size())
      return fail(self.err, errc::overflow, 0, "split receipt size overflows");
    const auto offset = dst.size(), end = offset + value.size();
    if (end > dst.capacity()) {
      const auto next = dst.capacity() <= SIZE_MAX / 2 ? dst.capacity() * 2 : end;
      if (!self.work.take(offset) || !dst.reserve(next > end ? next : end, self.err)) return false;
    }
    if (!dst.resize(end, self.err)) return false;
    __builtin_memcpy(dst.data() + offset, value.data(), value.size());
    return true;
  }
};

} // namespace

bool branch_boxes(const hybrid_bank& bank, topology_weight_slate_view warm, uint64_t target,
                  memory_budget& memory, topology_bound_meter& work, split_plan& plan, branch_report& report,
                  error& err, size_t primitives) noexcept {
  const auto nodes = report.nodes_limit, pivots = report.pivot_limit, cap = report.work_limit;
  // Support resuming directly from this report's preceding checkpoint.
  branch_report fresh{memory};
  fresh.nodes_limit = nodes;
  fresh.pivot_limit = pivots;
  fresh.work_limit = cap;
  fresh.save_checkpoint = report.save_checkpoint;
  buffer<uint8_t> previous{memory, true};
  const auto* prior = report.prior;
  const auto prior_size = report.prior_size;
  if (prior) {
    // Keep even an interior view alive through validation.
    if (prior == report.checkpoint.data() && prior_size > report.checkpoint.size()) fresh.ignored_history = 1;
    previous = static_cast<buffer<uint8_t>&&>(report.checkpoint);
  }
  report = static_cast<branch_report&&>(fresh);
  plan = split_plan{memory};
  if (!work.take(0)) return false;
  if (!nodes || !pivots || !cap || bank.rows.empty() || target < bank.base || target == UINT64_MAX ||
      target - bank.base > 10000000 || pivots > SIZE_MAX) {
    report.limited = true;
    return true;
  }
  auto local = work;
  if (cap < local.limit - local.used) local.limit = local.used + cap;
  error reason{};
  report.prior = prior;
  report.prior_size = report.ignored_history ? 0 : prior_size;
  if (primitives == SIZE_MAX) primitives = bank.rows.size();
  const auto ok =
      boxes{bank, warm, target - bank.base, memory, local, plan, report, reason, primitives}.run();
  report.prior = nullptr;
  report.prior_size = 0;
  report.work = local.used - work.used;
  work.used = local.used;
  work.next_clock_check = local.next_clock_check;
  if (!ok) {
    plan = split_plan{memory};
    report.proved = false;
    report.lower = 0;
    if (local.stop != topology_bound_stop::none) {
      if (local.stop != topology_bound_stop::work_limit || local.limit == work.limit) {
        work.stop = local.stop;
        return false;
      }
    } else if (reason.code != errc::resource_limit && reason.code != errc::overflow) {
      err = reason;
      return false;
    }
    report.limited = true;
  }
  if (!report.proved) plan = split_plan{memory};
  return true;
}

bool branch_hybrid(const frame& proof, const claim& old, const wide_recipe& recipe, const hybrid_bank& bank,
                   uint64_t target, memory_budget& memory, topology_bound_meter& work, branch_report& report,
                   error& err) noexcept {
  split_plan plan{memory};
  if (!branch_boxes(bank, {recipe.selection.data(), recipe.selection.size()}, target, memory, work, plan,
                    report, err, recipe.primitives.size()))
    return false;
  if (!report.proved) return true;
  hybrid_packing endpoint{memory};
  endpoint.numerator = report.lower;
  endpoint.denominator = 1;
  // Compaction, dependency remapping, and emission share the branch
  // allowance. If they cannot finish, the earlier packing stays usable.
  auto local = work;
  const auto left = report.work_limit - report.work;
  if (left < local.limit - local.used) local.limit = local.used + left;
  error reason{};
  output dst{report.candidate, local, reason};
  const auto ok =
      write_widened({&dst, output::append}, proof, old, recipe, endpoint, 0, 0, memory, local, reason, &plan);
  if (ok) report.checkpoint = buffer<uint8_t>{memory, true};
  report.work += local.used - work.used;
  work.used = local.used;
  work.next_clock_check = local.next_clock_check;
  if (!ok) {
    report.proved = false;
    report.lower = 0;
    report.candidate = buffer<uint8_t>{memory, true};
    if ((local.stop == topology_bound_stop::work_limit && local.limit < work.limit) ||
        (local.stop == topology_bound_stop::none && reason.code == errc::resource_limit)) {
      report.limited = true;
      return true;
    }
    work.stop = local.stop;
    err = reason;
  }
  return ok;
}
} // namespace matsen::larch3::topology_receipt_detail
