#include "topology_certify_repack.hpp"

namespace matsen {
namespace {

// Maximize rhs*x subject to A*x <= (1 on sites, 0 on occurrences), x>=0.
// A contains the stored INTEGER coefficients, one decision per bank row.
// The final weight on row j is x[j]*divisor[j].
struct column {
  size_t first{}, count{}, stamp{}, group{SIZE_MAX}, next{SIZE_MAX};
  uint64_t hash{};
  bool positive{}, pinned{};
};
struct constraint {
  size_t representative{}, copies{}, basic{}, position{SIZE_MAX};
  double value{}, direction{}, price{};
  bool slack_basic{true}, binding{};
};
struct decision {
  size_t first{}, count{}, basic{SIZE_MAX};
  double scale{1}, cost{}, mass{};
  uint64_t units{};
  bool warm{}, negative{}, demand{}, excluded{};
};
struct cell {
  size_t index{};
  double value{};
};

// Only used for hash buckets and to perturb ties in advisory LP pricing.
uint64_t mix(uint64_t x) noexcept {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

struct simplex {
  const hybrid_bank& bank;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<column> columns{memory, true};
  buffer<decision> rows{memory, true};
  buffer<hybrid_coefficient> transpose{memory, true};
  buffer<constraint> constraints{memory, true};
  buffer<cell> cells{memory, true};
  buffer<size_t> active{memory, true};
  // Only allocate rows that have been activated. Page growth avoids
  // transient double storage and copying a large dense prefix.
  static constexpr size_t max_active = hybrid_carry::max_active, page_rows = hybrid_carry::page_rows;
  buffer<double> inverse[max_active / page_rows]{};
  size_t stride{};
  uint64_t tail{};
  bool allocation_failed{};
  bool ratio_failed{};
  double goal{};
  bool complete_pricing{};
  bool fast{};
  buffer<double> estimates{memory, true};
  unsigned age{};
  double last_gain{};

  bool index() noexcept {
    if (!bank.sites || bank.sites > bank.columns)
      return fail(err, errc::malformed, 0, "invalid hybrid column domain");
    if (!work.take(bank.columns) || !columns.resize(bank.columns, err) || !work.take(bank.rows.size()) ||
        !rows.resize(bank.rows.size(), err))
      return false;
    size_t entries{};
    for (size_t j = 0; j < rows.size(); ++j) {
      auto& row = rows[j];
      const auto& r = bank.rows[j];
      if (!r.divisor || !r.count || r.first > bank.coefficients.size() ||
          r.count > bank.coefficients.size() - r.first || r.count > SIZE_MAX - entries)
        return fail(err, errc::malformed, j, "invalid hybrid inequality");
      entries += r.count;
      if (!work.take(r.count)) return false;
      for (size_t k = 0; k < r.count; ++k) {
        const auto& c = bank.coefficients[r.first + k];
        if (!c.value || c.column >= bank.columns || columns[c.column].stamp == j + 1)
          return fail(err, errc::malformed, c.column, "invalid or repeated hybrid column");
        auto& col = columns[c.column];
        col.stamp = j + 1;
        ++col.count;
        col.hash = mix(col.hash ^ mix(j + 1) ^ uint64_t(c.value));
        if (c.value > 0) col.positive = true;
        if (c.value < 0) row.negative = true;
        if (c.column >= bank.sites && c.value > 0) row.demand = true;
        const double magnitude = __builtin_fabs(double(c.value));
        if (magnitude > row.scale) row.scale = magnitude;
      }
      row.cost = double(r.rhs) / row.scale;
    }
    if (!work.take(entries) || !transpose.resize(entries, err) || !work.take(bank.columns)) return false;
    size_t offset{};
    for (auto& c : columns) {
      c.first = offset;
      offset += c.count;
      c.count = 0;
    }
    for (size_t j = 0; j < rows.size(); ++j) {
      const auto& r = bank.rows[j];
      if (!work.take(r.count)) return false;
      for (size_t k = 0; k < r.count; ++k) {
        const auto& term = bank.coefficients[r.first + k];
        auto& c = columns[term.column];
        transpose[c.first + c.count++] = {j, term.value};
      }
    }
    return true;
  }

  // Identical constraints share a slack. Only the exact ordered signature
  // authorizes a merge. All-nonpositive columns cannot bind x >= 0.
  bool compress(const buffer<hybrid_basis_index>* pins) noexcept {
    // Removing decisions can make an old capacity representative
    // redundant or identical to another one. Keep each basis slot
    // distinct, including reentered slacks. Other copies still merge.
    if (pins) {
      if (!work.take(pins->size())) return false;
      for (const auto& k : *pins)
        if (k.column < columns.size()) columns[k.column].pinned = true;
    }
    buffer<size_t> heads{memory, true};
    if (!work.take(bank.columns) || !heads.resize(bank.columns, err) || !work.take(bank.columns) ||
        !constraints.reserve(bank.columns, err))
      return false;
    for (size_t i = 0; i < columns.size(); ++i) {
      auto& c = columns[i];
      if (!c.positive && !c.pinned) continue;
      auto& head = heads[c.hash % columns.size()];
      for (size_t h = head; h; h = columns[h - 1].next) {
        if (!work.take()) return false;
        auto& other = columns[h - 1];
        if (c.pinned && other.pinned) continue;
        if ((i < bank.sites) != (h - 1 < bank.sites) || c.hash != other.hash || c.count != other.count)
          continue;
        if (!work.take(c.count)) return false;
        bool equal = true;
        for (size_t k = 0; k < c.count; ++k) {
          const auto& a = transpose[c.first + k];
          const auto& b = transpose[other.first + k];
          if (a.column != b.column || a.value != b.value) {
            equal = false;
            break;
          }
        }
        if (equal) {
          other.pinned |= c.pinned;
          c.group = other.group;
          ++constraints[c.group].copies;
          break;
        }
      }
      if (c.group != SIZE_MAX) continue;
      c.group = constraints.size();
      c.next = head;
      head = i + 1;
      // Break ties at zero occurrence budgets. Unperturbed primal values
      // are reconstructed from the inverse before any integer conversion.
      const double perturb = 1e-8 * (1 + double(mix(i + 1) & 0xfffff) / 1048576);
      if (!constraints.push({i, 1, rows.size() + c.group, SIZE_MAX, double(i < bank.sites) + perturb}, err))
        return false;
    }
    if (!cells.reserve(transpose.size(), err)) return false;
    for (size_t j = 0; j < rows.size(); ++j) {
      auto& row = rows[j];
      row.first = cells.size();
      const auto& r = bank.rows[j];
      if (!work.take(r.count)) return false;
      for (size_t k = 0; k < r.count; ++k) {
        const auto& c = bank.coefficients[r.first + k];
        const size_t g = columns[c.column].group;
        if (g != SIZE_MAX && constraints[g].representative == c.column &&
            !cells.push({g, double(c.value) / row.scale}, err))
          return false;
      }
      row.count = cells.size() - row.first;
    }
    return true;
  }

  // Reserve enough work for an unperturbed readback and exact replay.
  // A soft stop before a pivot leaves the last complete basis intact.
  bool step(uint64_t n) noexcept {
    return n <= work.limit - work.used && tail <= work.limit - work.used - n && work.take(n);
  }

  double* line(size_t i) noexcept { return inverse[i / page_rows].data() + (i % page_rows) * stride; }

  bool add_line(size_t i) noexcept {
    auto& page = inverse[i / page_rows];
    if (i % page_rows == 0) {
      page = buffer<double>{memory, true};
      const auto count = stride - i < page_rows ? stride - i : page_rows;
      if (!page.reserve(count * stride, err)) return false;
    }
    return page.resize(page.size() + stride, err);
  }

  // Devex treats the variables nonbasic at reset as a reference set.
  // Square the normalized reduced cost for ranking. Neither the reduced
  // cost used in the pivot nor the pricing stop tolerance changes.
  struct approximation {
    double squared{1};
    bool reference{};
  };
  buffer<approximation> devex{memory, true};
  buffer<double> projected{memory, true}, adjoint{memory, true};

  bool reset_devex() noexcept {
    const auto n = rows.size() + constraints.size();
    if (!step(n)) return false;
    for (size_t j = 0; j < rows.size(); ++j) devex[j] = {1, rows[j].basic == SIZE_MAX};
    for (size_t i = 0; i < constraints.size(); ++i)
      devex[rows.size() + i] = {1, !constraints[i].slack_basic};
    return true;
  }

  // The initial all-slack basis is the identity. Track 1 + ||B^-1 A_j||^2
  // for every nonbasic decision, including through named installation.
  // An unsuccessful install must discard the partial norms too.
  bool start_edges() noexcept {
    const auto n = constraints.size();
    if (!work.take(rows.size() + 3 * n) || !devex.resize(rows.size() + n, err) ||
        !projected.resize(n, err) || !adjoint.resize(n, err) ||
        !work.take(rows.size() + cells.size() + 2 * n)) return false;
    for (size_t j = 0; j < rows.size(); ++j) {
      const auto& row = rows[j];
      double squared = 1;
      for (size_t k = 0; k < row.count; ++k) {
        const auto v = cells[row.first + k].value;
        squared += v * v;
      }
      devex[j].squared = squared;
    }
    for (size_t i = 0; i < n; ++i) {
      devex[rows.size() + i].squared = 1;
      projected[i] = 0;
    }
    return true;
  }

  // For entering direction u, compute w=B^-T u before modifying the
  // inverse. With P the active slots and I the remaining slacks,
  // w_I=u_I and w_P=Z^T (u_P - B_IP^T u_I). Accumulate in slot order.
  bool prepare_edges(double& norm) noexcept {
    const auto p = active.size();
    if (!step(constraints.size() + 3 * p) ||
        !step(rows.size() + 2 * cells.size() + 2 * (p + 1))) return false;
    norm = 1;
    for (size_t i = 0; i < constraints.size(); ++i) {
      const auto& c = constraints[i];
      norm += c.direction * c.direction;
      adjoint[i] = c.position == SIZE_MAX ? c.direction : 0;
    }
    for (size_t t = 0; t < p; ++t) projected[t] = 0;
    for (size_t r = 0; r < p; ++r) {
      const auto& c = constraints[active[r]];
      double w = c.direction;
      if (c.basic < rows.size()) {
        const auto& row = rows[c.basic];
        if (!step(row.count)) return false;
        for (size_t k = 0; k < row.count; ++k) {
          const auto& a = cells[row.first + k];
          if (constraints[a.index].position == SIZE_MAX)
            w -= a.value * constraints[a.index].direction;
        }
      }
      if (!w) continue;
      if (!step(p)) return false;
      const auto* z = line(r);
      for (size_t t = 0; t < p; ++t) projected[t] += w * z[t];
    }
    for (size_t t = 0; t < p; ++t) {
      adjoint[active[t]] = projected[t];
      projected[t] = 0;
    }
    return __builtin_isfinite(norm);
  }

  // For normalized pivot row z and a nonbasic column a, the change in
  // squared edge length is (z a)^2 (1+u^T u) - 2 (z a) (w^T a).
  void update_edges(double norm, const constraint& out, const double* z) noexcept {
    for (auto i : active) projected[i] = z[constraints[i].position];
    const auto adjust = [&](size_t j, double delta, double dot) noexcept {
      auto& squared = devex[j].squared;
      const auto next = squared + delta * (norm * delta - 2 * dot);
      squared = next > 1 ? next : 1;
    };
    for (size_t j = 0; j < rows.size(); ++j) {
      const auto& row = rows[j];
      if (row.basic != SIZE_MAX) continue;
      double delta{}, dot{};
      for (size_t k = 0; k < row.count; ++k) {
        const auto& a = cells[row.first + k];
        delta += projected[a.index] * a.value;
        dot += adjoint[a.index] * a.value;
      }
      if (age) estimates[j] -= last_gain * delta;
      adjust(j, delta, dot);
    }
    for (auto i : active)
      if (!constraints[i].slack_basic) adjust(rows.size() + i, projected[i], adjoint[i]);
    devex[out.basic].squared = norm / (out.direction * out.direction);
  }

  // Reserve the entire sparse update before any inverse mutation. Once
  // pivoting begins, a soft work stop must leave the *next* basis whole.
  bool prepare_devex(size_t enter, double& norm) noexcept {
    if (!projected.empty()) return prepare_edges(norm);
    if (!step(constraints.size() + rows.size() + cells.size() + active.size() + 1)) return false;
    norm = devex[enter].reference;
    for (const auto& c : constraints) {
      if (devex[c.basic].reference) norm += c.direction * c.direction;
    }
    const auto factor = norm / devex[enter].squared;
    if (!(factor >= 0.001 && factor <= 1000 && __builtin_isfinite(norm))) {
      if (!reset_devex()) return false;
      norm = 1;
    }
    return true;
  }

  // With u the normalized leaving row, approximate the transformed
  // reference norm by max(previous, entering norm * (u A_j)^2).
  void update_devex(double norm, const constraint& out, const double* z) noexcept {
    if (!projected.empty()) return update_edges(norm, out, z);
    for (size_t j = 0; j < rows.size(); ++j) {
      const auto& row = rows[j];
      if (row.basic != SIZE_MAX) continue;
      double delta{};
      for (size_t k = 0; k < row.count; ++k) {
        const auto& a = cells[row.first + k];
        const auto pos = constraints[a.index].position;
        if (pos != SIZE_MAX) delta += z[pos] * a.value;
      }
      const auto v = norm * delta * delta;
      if (age) estimates[j] -= last_gain * delta;
      if (v > devex[j].squared) devex[j].squared = v;
    }
    for (auto i : active) {
      const auto& c = constraints[i];
      if (c.slack_basic) continue;
      const auto v = norm * z[c.position] * z[c.position];
      auto& slot = devex[rows.size() + i];
      if (v > slot.squared) slot.squared = v;
    }
    devex[out.basic].squared = norm / (out.direction * out.direction);
  }

  double rank(size_t j, double gain) const noexcept {
    if (devex.empty()) return gain;
    const auto q = devex[j].squared;
    return __builtin_isfinite(q) && q > 0 ? gain * gain / q : gain * gain;
  }

  // Cached reduced costs screen candidates between exhaustive scans.
  // Re-evaluate the exact sparse dot product for every potential winner.
  // Neither a stale estimate nor a warm-only scan can end full pricing.
  bool price(bool warm, size_t& enter, double& gain, hybrid_repack& result) noexcept {
    if (age >= 32) age = 0;
    const bool screen = age != 0;
    if (!step(rows.size() + active.size() + (screen ? 0 : cells.size()))) return false;
    gain = 1e-8;
    double best{};
    enter = SIZE_MAX;
    uint64_t priced{};
    for (size_t j = 0; j < rows.size(); ++j) {
      const auto& row = rows[j];
      if (row.basic != SIZE_MAX || row.excluded || (warm && !row.warm)) continue;
      if (screen) {
        const auto candidate = estimates[j] + 1e-7;
        if (candidate <= 1e-8 || rank(j, candidate) <= best) continue;
        if (!step(row.count)) {
          result.priced_rows += priced;
          return false;
        }
      }
      ++priced;
      double delta = row.cost;
      for (size_t k = 0; k < row.count; ++k) {
        const auto& a = cells[row.first + k];
        delta -= constraints[a.index].price * a.value;
      }
      if (fast && !warm) estimates[j] = delta;
      if (delta <= 1e-8) continue;
      const auto score = rank(j, delta);
      if (score > best) {
        best = score;
        gain = delta;
        enter = j;
      }
    }
    for (auto i : active) {
      if (constraints[i].slack_basic) continue;
      const double delta = -constraints[i].price;
      if (delta <= 1e-8) continue;
      const auto score = rank(rows.size() + i, delta);
      if (score > best) {
        best = score;
        gain = delta;
        enter = rows.size() + i;
      }
    }
    result.priced_rows += priced;
    if (warm || screen) ++result.partial_scans;
    else ++result.full_scans;
    if (fast && !warm) ++age;
    return true;
  }

  // P are the rows which have ever left their original slack basis.
  // In P-first order B=[Bpp 0; Bip I]. Only Z=inverse(Bpp) is retained.
  // Compute d_p=Z*a_p and then d_i=a_i-Bip*d_p, using sparse columns.
  bool direction(size_t enter) noexcept {
    if (!step(constraints.size() + active.size())) return false;
    for (auto& c : constraints) c.direction = 0;
    const size_t p = active.size();
    const bool slack = enter >= rows.size();
    const size_t count = slack ? 1 : rows[enter].count;
    if (!step(count)) return false;
    for (size_t k = 0; k < count; ++k) {
      const auto a = slack ? cell{enter - rows.size(), 1} : cells[rows[enter].first + k];
      auto& c = constraints[a.index];
      if (c.position == SIZE_MAX)
        c.direction = a.value;
      else {
        if (!step(p)) return false;
        for (size_t r = 0; r < p; ++r) constraints[active[r]].direction += a.value * line(r)[c.position];
      }
    }
    for (auto i : active) {
      const auto& c = constraints[i];
      if (c.basic >= rows.size() || c.direction == 0) continue;
      const auto& row = rows[c.basic];
      if (!step(row.count)) return false;
      for (size_t k = 0; k < row.count; ++k) {
        const auto& a = cells[row.first + k];
        auto& out = constraints[a.index];
        if (out.position == SIZE_MAX) out.direction -= a.value * c.direction;
      }
    }
    return true;
  }

  bool pivot(size_t enter, double gain, bool installing = false) noexcept {
    if (!direction(enter) || !step(constraints.size())) return false;
    const bool stabilize = complete_pricing && !installing;
    const double threshold = stabilize ? 1e-9 : 1e-8;
    size_t leave = SIZE_MAX;
    double theta{};
    for (size_t i = 0; i < constraints.size(); ++i) {
      const auto& c = constraints[i];
      if (installing) {
        if (c.binding && c.slack_basic && __builtin_fabs(c.direction) > 1e-10 &&
            (leave == SIZE_MAX || __builtin_fabs(c.direction) > __builtin_fabs(constraints[leave].direction)))
          leave = i;
        continue;
      }
      if (c.direction <= threshold) continue;
      const double ratio = stabilize ? (c.value + 1e-11) / c.direction : c.value / c.direction;
      if (leave == SIZE_MAX || ratio < theta) {
        theta = ratio;
        leave = i;
      }
    }
    if (leave == SIZE_MAX || !__builtin_isfinite(theta)) {
      if (complete_pricing && !installing) ratio_failed = true;
      return false;
    }
    if (stabilize) {
      // Harris' two-pass ratio test. On a near tie, prefer a larger
      // pivot within the relaxed step, then take its actual step.
      // Long runs on zero-budget occurrences can otherwise amplify
      // roundoff in the inverse. Skip updates from numerical zeros.
      if (!step(constraints.size())) return false;
      double largest{};
      for (size_t i = 0; i < constraints.size(); ++i) {
        auto& c = constraints[i];
        if (__builtin_fabs(c.direction) < 1e-12) c.direction = 0;
        if (c.direction > largest && c.direction > threshold && c.value <= theta * c.direction) {
          largest = c.direction;
          leave = i;
        }
      }
      theta = constraints[leave].value / constraints[leave].direction;
    }
    auto& out = constraints[leave];
    const auto p = active.size();
    const bool grow = out.position == SIZE_MAX;
    if (grow && p == stride) return false;
    const auto& col = columns[out.representative];
    if (!step(p + (grow ? col.count : 0))) return false;
    size_t updates{};
    for (auto i : active)
      if (i != leave && constraints[i].direction != 0) ++updates;
    if (grow) {
      for (size_t k = 0; k < col.count; ++k)
        if (rows[transpose[col.first + k].column].basic != SIZE_MAX) ++updates;
    }
    const size_t width = p + grow;
    if (!step(constraints.size() + width * (updates + 3) + (grow ? stride + col.count : 0))) return false;
    double norm{};
    if (age && !step(rows.size() + 1)) return false;
    if (!devex.empty() && !prepare_devex(enter, norm)) return false;
    if (grow) {
      if (!add_line(p) || !active.push(leave, err)) {
        allocation_failed = true;
        return false;
      }
      out.position = p;
      // This row of the previous inverse was [-Bip*Z, 1].
      auto* z = line(p);
      z[p] = 1;
      for (size_t k = 0; k < col.count; ++k) {
        const auto& a = transpose[col.first + k];
        const auto& r = rows[a.column];
        if (r.basic == SIZE_MAX) continue;
        const double scale = double(a.value) / r.scale;
        const auto* v = line(constraints[r.basic].position);
        for (size_t t = 0; t < p; ++t) z[t] -= scale * v[t];
      }
    }
    auto* l = line(out.position);
    for (size_t t = 0; t < width; ++t) {
      l[t] /= out.direction;
      constraints[active[t]].price += gain * l[t];
    }
    last_gain = gain;
    if (!devex.empty()) update_devex(norm, out, l);
    if (age && out.basic < rows.size()) estimates[out.basic] = -gain / out.direction;
    for (auto i : active) {
      const auto& c = constraints[i];
      if (i == leave || c.direction == 0) continue;
      auto* z = line(c.position);
      for (size_t t = 0; t < width; ++t) z[t] -= c.direction * l[t];
    }
    for (auto& c : constraints) {
      c.value -= theta * c.direction;
      if (c.value < 0) c.value = 0;
    }
    if (out.basic < rows.size())
      rows[out.basic].basic = SIZE_MAX;
    else
      constraints[out.basic - rows.size()].slack_basic = false;
    if (enter < rows.size())
      rows[enter].basic = leave;
    else
      constraints[enter - rows.size()].slack_basic = true;
    out.basic = enter;
    out.value = theta;
    return true;
  }

  // Install independent named rows and tight constraints into B without
  // solving an auxiliary LP. The largest remaining named pivot may have
  // either sign. During installation only the inverse and prices matter.
  // Set all primal values from the checked rational packing at the end.
  bool install(hybrid_repack& out, const buffer<hybrid_basis_index>& keys) noexcept {
    if (!step(keys.size())) return false;
    for (const auto& key : keys) {
      if (key.row >= rows.size() || key.column >= columns.size()) return false;
      const auto i = columns[key.column].group;
      if (i == SIZE_MAX || constraints[i].binding || (!fast && out.packing.prices[key.column])) return false;
      constraints[i].binding = true;
    }
    for (const auto& key : keys) {
      const auto& row = rows[key.row];
      if (row.basic != SIZE_MAX || !step(row.count + 1)) return false;
      double gain = row.cost;
      for (size_t k = 0; k < row.count; ++k) {
        const auto& a = cells[row.first + k];
        gain -= constraints[a.index].price * a.value;
      }
      if (!__builtin_isfinite(gain) || !pivot(key.row, gain, true)) return false;
      ++out.pivots;
    }
    if (fast) {
      // The exact payment grid need not make all named capacities tight.
      // Solve from the original RHS, independently of those payments.
      if (!recover(nullptr)) return false;
      out.restarted = true;
      return true;
    }
    if (!step(constraints.size() + keys.size())) return false;
    for (auto& c : constraints) {
      if (!__builtin_isfinite(c.price)) return false;
      c.value = double(out.packing.prices[c.representative]) / double(out.packing.denominator);
    }
    for (const auto& pick : out.selected) {
      const auto& row = rows[pick.row];
      if (row.basic == SIZE_MAX) return false;
      constraints[row.basic].value = row.scale * double(pick.weight.numerator) /
                                     (double(pick.weight.denominator) * double(bank.rows[pick.row].divisor));
    }
    out.restarted = true;
    return true;
  }

  bool reset_basis() noexcept {
    if (allocation_failed || !work.take(constraints.size() + rows.size() + active.size())) return false;
    active.clear();
    for (auto& page : inverse) page = buffer<double>{memory, true};
    for (auto& r : rows) r.basic = SIZE_MAX;
    for (size_t j = 0; j < constraints.size(); ++j) {
      auto& c = constraints[j];
      const auto i = c.representative;
      const double perturb = 1e-8 * (1 + double(mix(i + 1) & 0xfffff) / 1048576);
      c = {i, c.copies, rows.size() + j, SIZE_MAX, double(i < bank.sites) + perturb};
    }
    return true;
  }

  // The LP has gained *decisions*, not capacity constraints. Old columns
  // compressed together can now split, however. Assign the old basis to
  // the group containing its original representative. Each other new
  // group starts on its own slack. Reindex cuts after inserted primitives.
  bool remap(hybrid_carry& state, size_t primitives) noexcept {
    const size_t p = state.active.size();
    if (state.owner != &bank || state.sites != bank.sites || state.columns != bank.columns ||
        primitives < state.primitives || primitives > rows.size() || state.primitives > state.rows ||
        state.rows - state.primitives > rows.size() - primitives || !p || p > state.stride ||
        state.stride > max_active || state.stride > active.capacity() || !work.take(2 * p)) return false;
    for (const auto& k : state.active) {
      if (k.column >= columns.size()) return false;
      const auto i = columns[k.column].group;
      if (i == SIZE_MAX || constraints[i].position != SIZE_MAX) return false;
      constraints[i].position = active.size();
      constraints[i].slack_basic = false;
      if (!active.push(i, err)) return false;
    }
    for (size_t t = 0; t < p; ++t) {
      const auto k = state.active[t].row;
      auto& c = constraints[active[t]];
      if (k < state.rows) {
        const auto j = k < state.primitives ? k : k + (primitives - state.primitives);
        if (rows[j].basic != SIZE_MAX) return false;
        rows[j].basic = active[t];
        c.basic = j;
      } else {
        if (k - state.rows >= columns.size()) return false;
        const auto j = columns[k - state.rows].group;
        if (j == SIZE_MAX || constraints[j].slack_basic) return false;
        constraints[j].slack_basic = true;
        // The transpose construction stamp is no longer needed.
        columns[constraints[j].representative].stamp = t;
        c.basic = rows.size() + j;
      }
    }
    stride = state.stride;
    for (size_t j = 0; j < p; j += page_rows) {
      const auto count = p - j < page_rows ? p - j : page_rows;
      auto& page = state.inverse[j / page_rows];
      if (page.size() != count * stride) return false;
      inverse[j / page_rows] = static_cast<buffer<double>&&>(page);
    }
    return true;
  }

  // Recheck Z = Bpp^-1 against the *current* sparse matrix. For each
  // constraint accumulate one row of Bpp Z, including any reentered
  // slack (which may occupy a different basic slot). No factorization
  // or numerical pivot is needed, even for zero-valued basic variables.
  bool consistent() noexcept {
    const auto p = active.size();
    buffer<double> residual{memory, true};
    if (!work.take(p) || !residual.resize(p, err)) {
      allocation_failed = true;
      return false;
    }
    for (size_t t = 0; t < p; ++t) {
      const auto& c = constraints[active[t]];
      const auto& col = columns[c.representative];
      if (!work.take(col.count + 3 * p)) return false;
      for (auto& x : residual) x = 0;
      residual[t] = -1;
      for (size_t k = 0; k < col.count; ++k) {
        const auto& a = transpose[col.first + k];
        const auto& r = rows[a.column];
        if (r.basic == SIZE_MAX) continue;
        if (!work.take(p)) return false;
        const auto* z = line(constraints[r.basic].position);
        const auto scale = double(a.value) / r.scale;
        for (size_t i = 0; i < p; ++i) residual[i] += scale * z[i];
      }
      if (c.slack_basic) {
        const auto* z = line(col.stamp);
        for (size_t i = 0; i < p; ++i) residual[i] += z[i];
      }
      for (auto x : residual)
        if (!(__builtin_fabs(x) <= 1e-6)) return false;
    }
    return true;
  }

  bool restore(hybrid_carry& state, size_t primitives) noexcept {
    return remap(state, primitives) && recover(&state);
  }

  bool recover(hybrid_carry* state) noexcept {
    const auto p = active.size();
    if (!work.take(p + 2 * p * p + 2 * constraints.size())) return false;
    if (!consistent()) return false;
    for (auto& c : constraints) {
      c.direction = double(c.representative < bank.sites);
      c.price = 0;
    }
    uint64_t basic{}, zero{};
    for (auto i : active) {
      auto& c = constraints[i];
      const auto* z = line(c.position);
      double x{};
      const double cost = c.basic < rows.size() ? rows[c.basic].cost : 0;
      for (size_t t = 0; t < p; ++t) {
        auto& a = constraints[active[t]];
        if (a.representative < bank.sites) x += z[t];
        a.price += cost * z[t];
      }
      if (!__builtin_isfinite(x) || x < -1e-5) return false;
      c.value = x > 0 ? x : 0;
      if (c.basic >= rows.size()) continue;
      ++basic;
      zero += c.value <= 1e-9;
      const auto& row = rows[c.basic];
      if (!work.take(row.count)) return false;
      for (size_t k = 0; k < row.count; ++k) {
        const auto& a = cells[row.first + k];
        auto& out = constraints[a.index];
        if (out.position == SIZE_MAX) out.direction -= x * a.value;
      }
    }
    for (auto& c : constraints) {
      if (!__builtin_isfinite(c.price)) return false;
      if (c.position == SIZE_MAX) {
        if (!__builtin_isfinite(c.direction) || c.direction < -1e-5) return false;
        c.value = c.direction > 0 ? c.direction : 0;
      }
      // Break ties at the restored point. The proof readback always
      // starts from the original, unperturbed right-hand side.
      if (state && !complete_pricing)
        c.value += 1e-10 * (1 + double(mix(c.representative + 1) & 0xfffff) / 1048576);
    }
    if (state) {
      state->basics += basic;
      state->zero += zero;
    }
    return true;
  }

  bool save(hybrid_carry& state, size_t primitives) noexcept {
    const auto cost = 2 * active.size();
    if (!work.take(cost)) return false;
    // The meter has already charged this copy even if allocation fails.
    state.work += cost;
    if (!state.active.resize(active.size(), err)) return false;
    for (auto i : active) {
      const auto& c = constraints[i];
      const auto k = c.basic < rows.size() ? c.basic :
                     rows.size() + constraints[c.basic - rows.size()].representative;
      state.active[c.position] = {k, c.representative};
    }
    state.owner = &bank;
    state.sites = bank.sites;
    state.columns = bank.columns;
    state.rows = rows.size();
    state.primitives = primitives;
    state.stride = stride;
    for (size_t j = 0; j < max_active / page_rows; ++j)
      state.inverse[j] = static_cast<buffer<double>&&>(inverse[j]);
    return true;
  }

  bool solve(hybrid_repack& result, size_t warm, size_t pivot_limit, bool converge_warm,
             bool room_for_target = false, const buffer<hybrid_basis_index>* binding = nullptr,
             hybrid_carry* carry = nullptr, size_t primitives = 0, bool use_devex = false) noexcept {
    if (!stride) {
      stride = carry ? bank.columns : constraints.size() + room_for_target;
      if (stride > max_active) stride = max_active;
      if (carry && carry->owner && carry->stride && carry->stride <= max_active)
        stride = carry->stride;
      else
        while (stride && stride * stride * sizeof(double) > (memory.limit() - memory.current()) / 2) stride /= 2;
      if (!active.reserve(stride, err)) return false;
    }
    bool carried{};
    if (carry && carry->owner) {
      const auto start = work.used;
      bool ready = true;
      carried = (complete_pricing || !binding) && restore(*carry, primitives);
      if (carried) {
        ++carry->restores;
        if (complete_pricing) result.restarted = true;
      } else {
        ++carry->fallbacks;
        for (auto& page : carry->inverse) page = buffer<double>{memory, true};
        ready = reset_basis();
      }
      // Include inverse checks even when the remaining allowance cannot
      // cover the reset after a rejected or interrupted restore.
      carry->work += work.used - start;
      if (!ready) return false;
    }
    if (fast && (!work.take(rows.size()) || !estimates.resize(rows.size(), err))) return false;
    if (complete_pricing && !fast && !carried && !start_edges()) return false;
    if (!carried && binding && warm && binding->size() >= warm &&
        binding->size() <= stride && binding->size() <= pivot_limit && !install(result, *binding)) {
      if (!reset_basis() || (complete_pricing && !fast && !start_edges())) return false;
    }
    if (fast && !result.restarted && !start_edges()) return false;
    if (complete_pricing && result.restarted) {
      // Hundreds of installed zero basics can otherwise cycle for many
      // thousands of pivots. Perturb *basic* values, keeping this starting
      // dictionary feasible. readback() still uses the original budgets.
      if (!work.take(constraints.size())) return false;
      for (size_t i = 0; i < constraints.size(); ++i)
        constraints[i].value += 1e-8 * (1 + double(mix(i + 1) & 0xfffff) / 1048576);
    }
    // At a restored basis we can start a fresh Devex reference cheaply,
    // avoiding a sweep of every edge norm for each installation pivot.
    if ((use_devex && !complete_pricing) || (complete_pricing && carried) || (fast && result.restarted)) {
      if (!work.take(rows.size() + constraints.size()) || !devex.resize(rows.size() + constraints.size(), err))
        return false;
      if (!reset_devex()) {
        if (work.stop != topology_bound_stop::none) return false;
        devex.clear();
      }
    }
    bool initial = warm && !result.restarted && !carried;
    for (;;) {
      const uint64_t p = active.size() + 1;
      tail = p * p + 384 * p + 12 * (bank.columns + rows.size()) + 6 * transpose.size();
      size_t enter{};
      double gain{};
      if (!price(initial, enter, gain, result)) break;
      ++result.iterations;
      // A warm support can take more pivots than it has rows. Opening
      // the full problem too soon can strand the solve below the incumbent.
      if (initial && (enter == SIZE_MAX || (!converge_warm && result.pivots >= warm))) {
        initial = false;
        continue;
      }
      if (enter == SIZE_MAX) {
        if (age > 1) {
          age = 0;
          continue;
        }
        result.converged = true;
        break;
      }
      if (result.pivots >= pivot_limit || !pivot(enter, gain)) break;
      ++result.pivots;
    }
    // Let the complete driver retry the ordinary solve after a failed
    // ratio test. Budget/stride stops keep their usual partial readback.
    if (carried && ratio_failed) ++carry->fallbacks;
    return work.stop == topology_bound_stop::none && !allocation_failed;
  }

  // Recover a small common denominator when possible. This is only a
  // proposal, even when every reconstructed value looks integral.
  static constexpr uint64_t grid = 100000000;

  bool extend(double value, uint64_t& d) noexcept {
    const double scaled = value * double(d);
    double x = scaled;
    uint64_t q = 1, previous = 0;
    for (;;) {
      if (!work.take()) return false;
      const double u = scaled * double(q);
      if (__builtin_fabs(u - double(uint64_t(u + 0.5))) < 1e-6) {
        d *= q;
        return true;
      }
      const double part = x - double(uint64_t(x));
      if (part <= 0 || 1 / part > double(grid)) break;
      x = 1 / part;
      const auto next = uint64_t(x) * q + previous;
      if (next > grid / d) break;
      previous = q;
      q = next;
    }
    d = grid;
    return true;
  }

  bool readback(hybrid_repack& result, uint64_t& denominator) noexcept {
    if (!work.take(bank.columns) || !result.dual.resize(bank.columns, err) || !work.take(bank.columns) ||
        !work.take(active.size() * active.size()))
      return false;
    for (size_t i = 0; i < bank.columns; ++i) {
      if (columns[i].group == SIZE_MAX) continue;
      const auto& c = constraints[columns[i].group];
      if (c.price > 0 && __builtin_isfinite(c.price)) result.dual[i] = c.price / double(c.copies);
    }
    denominator = 1;
    for (auto i : active) {
      const auto& c = constraints[i];
      if (c.basic >= rows.size()) continue;
      double x{};
      const auto* z = line(c.position);
      for (size_t t = 0; t < active.size(); ++t) {
        const auto col = constraints[active[t]].representative;
        if (col < bank.sites) x += z[t];
        if (col == bank.columns) x -= goal * z[t];
      }
      auto& row = rows[c.basic];
      x /= row.scale;
      // Guard the advisory floating-to-integer conversions, including on
      // poorly conditioned bases. An omitted mass may need capacity repair.
      if (!(x > 1e-10 && x <= 1e9)) continue;
      row.mass = x;
      if (denominator < grid && !extend(x, denominator)) return false;
    }
    return true;
  }

  // Check all capacities simultaneously first. If rounding has broken
  // feasibility, admit suppliers before their consumers and cap each row
  // using the then-current integer residuals. Signed cycles may lose value.
  bool quantize(uint64_t d) noexcept {
    buffer<__int128_t> residual{memory, true};
    if (!work.take(bank.columns) || !residual.resize(bank.columns, err)) return false;
    for (unsigned pass = 0; pass <= 3; ++pass) {
      if (pass <= 1) {
        if (!work.take(bank.columns)) return false;
        for (size_t i = 0; i < bank.columns; ++i) residual[i] = i < bank.sites ? d : 0;
      }
      if (!work.take(rows.size())) return false;
      for (size_t j = 0; j < rows.size(); ++j) {
        auto& row = rows[j];
        if (!row.mass) continue;
        const unsigned phase = !row.negative ? 3 : row.demand ? 2 : 1;
        if (pass && pass != phase) continue;
        const auto& r = bank.rows[j];
        auto units = uint64_t(row.mass * double(d) + 0.5);
        if (units > UINT64_MAX / r.divisor) units = UINT64_MAX / r.divisor;
        if (pass) {
          if (!work.take(r.count)) return false;
          for (size_t k = 0; k < r.count; ++k) {
            const auto& c = bank.coefficients[r.first + k];
            if (c.value > 0 && __int128_t(units) * c.value > residual[c.column])
              units = uint64_t(residual[c.column] / c.value);
          }
        }
        row.units = units;
        if (!work.take(r.count)) return false;
        for (size_t k = 0; k < r.count; ++k) {
          const auto& c = bank.coefficients[r.first + k];
          auto& v = residual[c.column];
          if (__builtin_sub_overflow(v, __int128_t(units) * c.value, &v))
            return fail(err, errc::overflow, j, "hybrid proposal capacity overflow");
        }
      }
      if (!pass) {
        if (!work.take(bank.columns)) return false;
        bool feasible = true;
        for (auto v : residual)
          if (v < 0) feasible = false;
        if (feasible) break;
      }
    }
    return true;
  }

  bool finish(hybrid_repack& out) noexcept {
    uint64_t d{};
    if (!readback(out, d) || !quantize(d)) return false;
    buffer<topology_weight_selection> selected{memory, true};
    if (!work.take(rows.size()) || !selected.reserve(active.size(), err)) return false;
    for (size_t j = 0; j < rows.size(); ++j)
      if (rows[j].units && !selected.push({j, {rows[j].units * bank.rows[j].divisor, d}}, err)) return false;
    if (selected.empty()) return true;
    hybrid_packing checked{memory};
    if (!check_hybrid_packing(bank, {selected.data(), selected.size()}, memory, work, checked, err))
      return false;
    if (out.available && __uint128_t(out.packing.numerator) * checked.denominator >=
                             __uint128_t(checked.numerator) * out.packing.denominator)
      return true;
    out.selected = static_cast<buffer<topology_weight_selection>&&>(selected);
    out.packing = static_cast<hybrid_packing&&>(checked);
    out.available = true;
    return true;
  }

  // Add -rhs * x <= -goal as an initially basic slack. The original
  // feasible basis and its inverse are unchanged. This extra constraint
  // lives only in the solver and never reaches the proof bank.
  bool constrain(const hybrid_target& t, bool& ready) noexcept {
    goal = double(t.numerator) / double(t.denominator) - double(bank.base);
    if (!work.take(active.size() + rows.size())) return false;
    double slack = -goal;
    for (auto i : active) {
      const auto& c = constraints[i];
      if (c.basic < rows.size()) slack += rows[c.basic].cost * c.value;
    }
    if (!__builtin_isfinite(slack) || slack < -1e-6) return true;
    for (const auto& r : bank.rows)
      if (r.rhs > INT64_MAX) return true;
    column col{};
    col.first = transpose.size();
    col.group = constraints.size();
    buffer<cell> augmented{memory, true};
    if (!work.take(2 * rows.size() + cells.size() + transpose.size() + constraints.size() +
                   columns.size()) ||
        !augmented.reserve(cells.size() + rows.size(), err) ||
        !transpose.reserve(transpose.size() + rows.size(), err)) return false;
    for (size_t i = 0; i < rows.size(); ++i) {
      auto& row = rows[i];
      const auto old = row.first;
      row.first = augmented.size();
      for (size_t j = 0; j < row.count; ++j)
        if (!augmented.push(cells[old + j], err)) return false;
      if (!bank.rows[i].rhs) continue;
      if (!augmented.push({col.group, -row.cost}, err) ||
          !transpose.push({i, -int64_t(bank.rows[i].rhs)}, err)) return false;
      ++row.count;
      ++col.count;
    }
    cells = static_cast<buffer<cell>&&>(augmented);
    if (!columns.push(col, err) ||
        !constraints.push({bank.columns, 1, rows.size() + col.group, SIZE_MAX,
                           (slack < 0 ? 0 : slack) + 1e-8}, err)) return false;
    ready = true;
    return true;
  }

  // Maximize negative added mass, first at unit penalty and then with
  // reciprocal weights from the previous unscaled solution. Recompute
  // the prices from B^-T before pivoting on the same feasible face.
  bool penalize(const hybrid_target& t, bool weighted) noexcept {
    if (!work.take(rows.size() + constraints.size() + active.size() * (active.size() + 1)))
      return false;
    for (size_t i = 0; i < rows.size(); ++i) {
      auto& row = rows[i];
      row.cost = 0;
      if (i >= t.first && i < t.end)
        row.cost = -1 / (row.scale * (weighted ? row.mass + 0.005 : 1));
      row.mass = 0;
      row.units = 0;
    }
    for (auto& c : constraints) c.price = 0;
    for (auto i : active) {
      const auto& c = constraints[i];
      if (c.basic >= rows.size() || !rows[c.basic].cost) continue;
      const auto* z = line(c.position);
      for (size_t j = 0; j < active.size(); ++j)
        constraints[active[j]].price += rows[c.basic].cost * z[j];
    }
    return true;
  }
};

bool initial(simplex& lp, hybrid_repack& out, topology_weight_slate_view warm, size_t limit,
             bool converge, bool reserve_goal, const hybrid_target* exclude = nullptr,
             const buffer<hybrid_basis_index>* binding = nullptr,
             hybrid_carry* carry = nullptr, size_t primitives = 0, bool use_devex = false,
             const buffer<hybrid_basis_index>* pins = nullptr) noexcept {
  if (!lp.index() || !lp.compress(pins)) return false;
  if (exclude) {
    if (!lp.work.take(exclude->end - exclude->first)) return false;
    for (size_t j = exclude->first; j < exclude->end; ++j) lp.rows[j].excluded = true;
  }
  if (warm.size) {
    if (!check_hybrid_packing(lp.bank, warm, lp.memory, lp.work, out.packing, lp.err) ||
        !lp.work.take(warm.size) || !out.selected.reserve(warm.size, lp.err)) return false;
    for (size_t i = 0; i < warm.size; ++i) {
      lp.rows[warm.data[i].row].warm = true;
      if (!out.selected.push(warm.data[i], lp.err)) return false;
    }
    out.available = true;
  }
  return lp.solve(out, warm.size, limit, converge, reserve_goal, binding, carry, primitives, use_devex) &&
         lp.finish(out) && (!carry || lp.save(*carry, primitives)) && lp.work.take(0);
}
} // namespace

bool price_hybrid_target(const hybrid_bank& bank, memory_budget& memory, topology_bound_meter& work,
                         hybrid_target& target, error& err, topology_weight_slate_view warm,
                         size_t pivot_limit, bool converge_warm) noexcept {
  if (target.first > target.end || target.end > bank.rows.size() || !target.denominator)
    return fail(err, errc::malformed, 0, "invalid target window");
  simplex lp{bank, memory, work, err};
  auto& full = target.full;
  if (!initial(lp, full, warm, pivot_limit, converge_warm, target.numerator != 0)) return false;
  if (!target.numerator || target.first == target.end || !full.converged || !full.available ||
      __uint128_t(full.packing.numerator) * target.denominator <
          __uint128_t(target.numerator) * full.packing.denominator) return true;
  bool ready{};
  if (!lp.constrain(target, ready)) return false;
  if (!ready) return true;
  if (!lp.penalize(target, false) || !lp.solve(target.first_pass, 0, pivot_limit, false) ||
      !lp.finish(target.first_pass) || !work.take(0)) return false;
  if (!target.first_pass.converged) return true;
  if (!lp.penalize(target, true) || !lp.solve(target.second_pass, 0, pivot_limit, false) ||
      !lp.finish(target.second_pass) || !work.take(0)) return false;
  // A sparse optimum exactly at the requested boundary can round down
  // during capacity repair. If it nominated the original bank alone,
  // try to recover the margin there by maximizing charge independently.
  // Exclude the candidate slice even from the first pricing phase.
  bool retry{};
  const hybrid_repack* attempts[]{&full, &target.first_pass, &target.second_pass};
  for (const auto* p : attempts) {
    if (!p->available || !p->converged) continue;
    if (!work.take(p->selected.size())) return false;
    bool added{};
    for (const auto& pick : p->selected)
      if (pick.row >= target.first && pick.row < target.end) added = true;
    if (added) continue;
    if (__uint128_t(p->packing.numerator) * target.denominator >=
        __uint128_t(target.numerator) * p->packing.denominator) return true;
    retry = true;
  }
  if (!retry) return true;
  simplex reduced{bank, memory, work, err};
  return initial(reduced, target.prefix, warm, pivot_limit, converge_warm, false, &target);
}

bool repack_hybrid(const hybrid_bank& bank, memory_budget& memory, topology_bound_meter& work,
                   hybrid_repack& result, error& err, topology_weight_slate_view warm, size_t pivot_limit,
                   buffer<double>* raw, bool converge_warm, const buffer<hybrid_basis_index>* binding,
                   hybrid_carry* carry, size_t primitives, bool use_devex,
                   const buffer<hybrid_basis_index>* pins, bool complete_pricing, bool fast) noexcept {
  if (raw) raw->clear();
  // The caller may warm-start in place. Keep that storage alive while
  // clearing publication on every failure, even a failed warm replay.
  auto prior = static_cast<hybrid_repack&&>(result);
  result = hybrid_repack{memory};
  if (complete_pricing && carry && carry->owner) pins = &carry->active;
  hybrid_repack out{memory};
  simplex lp{bank, memory, work, err};
  lp.complete_pricing = complete_pricing;
  lp.fast = fast && complete_pricing;
  if (!initial(lp, out, warm, pivot_limit, converge_warm, false, nullptr, binding, carry, primitives,
               use_devex, pins)) {
    // Completed pivots still consume the branch allowance on a hard
    // stop. Preserve diagnostics only, never a partial solution.
    result.pivots = out.pivots;
    return false;
  }
  if (raw) {
    if (!work.take(lp.rows.size()) || !raw->resize(lp.rows.size(), err)) {
      result.pivots = out.pivots;
      return false;
    }
    for (size_t j = 0; j < lp.rows.size(); ++j) (*raw)[j] = lp.rows[j].mass;
  }
  result = static_cast<hybrid_repack&&>(out);
  return true;
}

} // namespace matsen
