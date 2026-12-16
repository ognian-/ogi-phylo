#include "topology_certify_repack.hpp"

namespace matsen {
namespace {

// Maximize rhs*x subject to A*x <= (1 on sites, 0 on occurrences), x>=0.
// A contains the stored INTEGER coefficients, one decision per bank row.
// The final weight on row j is x[j]*divisor[j].
struct column {
  size_t first{}, count{}, stamp{}, group{SIZE_MAX}, next{SIZE_MAX};
  uint64_t hash{};
  bool positive{};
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
  static constexpr size_t max_active = 3072, page_rows = 128;
  buffer<double> inverse[max_active / page_rows]{};
  size_t stride{};
  uint64_t tail{};
  bool allocation_failed{};
  double goal{};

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
  bool compress() noexcept {
    buffer<size_t> heads{memory, true};
    if (!work.take(bank.columns) || !heads.resize(bank.columns, err) || !work.take(bank.columns) ||
        !constraints.reserve(bank.columns, err))
      return false;
    for (size_t i = 0; i < columns.size(); ++i) {
      auto& c = columns[i];
      if (!c.positive) continue;
      auto& head = heads[c.hash % columns.size()];
      for (size_t h = head; h; h = columns[h - 1].next) {
        if (!work.take()) return false;
        const auto& other = columns[h - 1];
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

  bool price(bool warm, size_t& enter, double& gain) noexcept {
    if (!step(rows.size() + cells.size() + active.size())) return false;
    gain = 1e-8;
    enter = SIZE_MAX;
    for (size_t j = 0; j < rows.size(); ++j) {
      const auto& row = rows[j];
      if (row.basic != SIZE_MAX || row.excluded || (warm && !row.warm)) continue;
      double delta = row.cost;
      for (size_t k = 0; k < row.count; ++k) {
        const auto& a = cells[row.first + k];
        delta -= constraints[a.index].price * a.value;
      }
      if (delta > gain) {
        gain = delta;
        enter = j;
      }
    }
    for (auto i : active) {
      if (constraints[i].slack_basic) continue;
      const double delta = -constraints[i].price;
      if (delta > gain) {
        gain = delta;
        enter = rows.size() + i;
      }
    }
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
      if (c.direction <= 1e-8) continue;
      const double ratio = c.value / c.direction;
      if (leave == SIZE_MAX || ratio < theta) {
        theta = ratio;
        leave = i;
      }
    }
    if (leave == SIZE_MAX || !__builtin_isfinite(theta)) return false;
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
      if (i == SIZE_MAX || constraints[i].binding || out.packing.prices[key.column]) return false;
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

  bool solve(hybrid_repack& result, size_t warm, size_t pivot_limit, bool converge_warm,
             bool room_for_target = false, const buffer<hybrid_basis_index>* binding = nullptr) noexcept {
    if (!stride) {
      stride = constraints.size() + room_for_target;
      if (stride > max_active) stride = max_active;
      while (stride && stride * stride * sizeof(double) > (memory.limit() - memory.current()) / 2) stride /= 2;
      if (!active.reserve(stride, err)) return false;
    }
    if (binding && warm && binding->size() >= warm &&
        binding->size() <= stride && binding->size() <= pivot_limit &&
        !install(result, *binding) && !reset_basis()) return false;
    bool initial = warm && !result.restarted;
    for (;;) {
      const uint64_t p = active.size() + 1;
      tail = p * p + 384 * p + 12 * (bank.columns + rows.size()) + 6 * transpose.size();
      size_t enter{};
      double gain{};
      if (!price(initial, enter, gain)) break;
      ++result.iterations;
      // A warm support can take more pivots than it has rows. Opening
      // the full problem too soon can strand the solve below the incumbent.
      if (initial && (enter == SIZE_MAX || (!converge_warm && result.pivots >= warm))) {
        initial = false;
        continue;
      }
      if (enter == SIZE_MAX) {
        result.converged = true;
        break;
      }
      if (result.pivots >= pivot_limit || !pivot(enter, gain)) break;
      ++result.pivots;
    }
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
             const buffer<hybrid_basis_index>* binding = nullptr) noexcept {
  if (!lp.index() || !lp.compress()) return false;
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
  return lp.solve(out, warm.size, limit, converge, reserve_goal, binding) && lp.finish(out) && lp.work.take(0);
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
                   buffer<double>* raw, bool converge_warm, const buffer<hybrid_basis_index>* binding) noexcept {
  if (raw) raw->clear();
  // The caller may warm-start in place. Keep that storage alive while
  // clearing publication on every failure, even a failed warm replay.
  auto prior = static_cast<hybrid_repack&&>(result);
  result = hybrid_repack{memory};
  hybrid_repack out{memory};
  simplex lp{bank, memory, work, err};
  if (!initial(lp, out, warm, pivot_limit, converge_warm, false, nullptr, binding)) return false;
  if (raw) {
    if (!work.take(lp.rows.size()) || !raw->resize(lp.rows.size(), err)) return false;
    for (size_t j = 0; j < lp.rows.size(); ++j) (*raw)[j] = lp.rows[j].mass;
  }
  result = static_cast<hybrid_repack&&>(out);
  return true;
}

} // namespace matsen
