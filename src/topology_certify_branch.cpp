#include "topology_certify_branch.hpp"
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

  size_t mapped(size_t j) const noexcept { return j + (j >= bank.sites); }

  bool prepare() noexcept {
    const auto n = bank.rows.size(), c = bank.columns, m = bank.coefficients.size();
    if (!bank.sites || bank.sites > c || c > (SIZE_MAX - 1) / 4 || n > SIZE_MAX - 2 * c - 1 ||
        m > SIZE_MAX - 3 * c - 1)
      return fail(err, errc::malformed, c, "invalid split matrix size");
    if (!work.take(3 * c) || !box.resize(c, err) || !shadow.resize(c, err) || !point.resize(c, err) ||
        !work.take(n) || !work.take(m) || !lp.rows.reserve(n + 2 * c + 1, err) ||
        !lp.coefficients.reserve(m + 3 * c + 1, err))
      return false;
    lp.sites = bank.sites + 1;
    lp.columns = bank.columns + 1;
    for (auto& r : box) r.high = budget;
    for (auto r : bank.rows)
      if (!lp.rows.push(r, err)) return false;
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
    ++report.leaves;
    closed = true;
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

  bool run() noexcept {
    if (!prepare()) return false;
    for (;;) {
      if (report.nodes >= report.nodes_limit || report.pivots >= report.pivot_limit) {
        report.limited = true;
        return true;
      }
      ++report.nodes;
      if (path.size() > report.depth) report.depth = path.size();
      hybrid_repack fit{memory};
      const auto pivots = report.pivot_limit - report.pivots;
      if (!repack_hybrid(lp, memory, work, fit, err, report.nodes == 1 ? warm : topology_weight_slate_view{},
                         size_t(pivots), &masses, true, nullptr, &carry, bank.rows.size(), true))
        return false;
      report.pivots += fit.pivots;
      report.restored = carry.restores;
      bool closed{};
      if (!leaf(closed)) return false;
      if (!closed) {
        size_t j = SIZE_MAX;
        uint64_t cut{};
        if (!branch(fit, j, cut)) return false;
        if (report.survived) return true;
        // Even a single split adds at least two obligations.
        if (j == SIZE_MAX || report.nodes_limit - report.nodes < 2) {
          report.limited = true;
          return true;
        }
        if (!path.push({j, cut, box[j], false}, err) || !plan.nodes.push({j, cut}, err) ||
            !bounds(j, {box[j].low, cut}))
          return false;
        continue;
      }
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
                  error& err) noexcept {
  const auto nodes = report.nodes_limit, pivots = report.pivot_limit, cap = report.work_limit;
  report = branch_report{memory};
  report.nodes_limit = nodes;
  report.pivot_limit = pivots;
  report.work_limit = cap;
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
  const auto ok = boxes{bank, warm, target - bank.base, memory, local, plan, report, reason}.run();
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
                    report, err))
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
