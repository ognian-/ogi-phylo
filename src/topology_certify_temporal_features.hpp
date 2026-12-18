#pragma once

#include "topology_certify_repack.hpp"
#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Advisory counters only. They never influence solver allowances or replay.
// A point's age counts completed observations at which it was still live.
struct temporal_memory {
  uint64_t prior_repair_work{}, prior_repairs{}, point_age{}, prior_point_age{}, point_live{};
};

struct temporal_sample : temporal_memory {
  uint64_t paid{}, prior_paid{}, paid_added{}, paid_removed{};
  uint64_t binding{}, prior_binding{}, binding_added{}, binding_removed{}, columns{};
  // Exact packing including the base, before any modular bonus. A zero
  // denominator denotes a missing fit. Changes require two available fits.
  uint64_t charge_n{}, charge_d{}, prior_charge_n{}, prior_charge_d{};
};

// Within a search primitive and cut ordinals are independently append-only.
// An inserted primitive shifts a cut's flat index without changing its ID.
// Keep separate bitsets and count distinct payments, including on an
// unsorted slate. Binding columns are tight in the checked packing, not
// necessarily simplex basics. Slack prices for paid rows are excluded.
class temporal_features {
  struct mask {
    buffer<uint64_t> bits;
    explicit mask(memory_budget& m) noexcept : bits{m, true} {}
    bool prepare(size_t n, topology_bound_meter& work, error& err) noexcept {
      const auto words = n / 64 + (n % 64 != 0);
      return work.take(words) && bits.resize(words, err);
    }
    bool contains(size_t i) const noexcept {
      return i / 64 < bits.size() && (bits[i / 64] & (uint64_t{1} << (i % 64)));
    }
    bool insert(size_t i) noexcept {
      if (contains(i)) return false;
      bits[i / 64] |= uint64_t{1} << (i % 64);
      return true;
    }
  };
  struct fit {
    mask primitives, cuts, tight;
    uint64_t n{}, d{}, paid{}, binding{};
    explicit fit(memory_budget& m) noexcept : primitives{m}, cuts{m}, tight{m} {}
  };
  memory_budget& budget;
  fit last;
  temporal_memory past{};

  bool collect(const wide_recipe& rows, const hybrid_bank& bank, const hybrid_packing* pack,
               temporal_sample& out, topology_bound_meter& work, error& err) noexcept {
    temporal_sample sample{};
    static_cast<temporal_memory&>(sample) = past;
    sample.columns = bank.columns;
    sample.prior_paid = last.paid;
    sample.prior_binding = last.binding;
    sample.prior_charge_n = last.n;
    sample.prior_charge_d = last.d;
    fit current{budget};
    if (pack) {
      const auto n = rows.primitives.size(), count = bank.rows.size();
      if (!pack->denominator || n > count || count - n != rows.cuts.size() ||
          pack->prices.size() < bank.columns || pack->prices.size() - bank.columns != rows.selection.size())
        return fail(err, errc::invalid_graph, count, "inconsistent temporal fit");
      if (!current.primitives.prepare(n, work, err) || !current.cuts.prepare(count - n, work, err) ||
          !current.tight.prepare(bank.columns, work, err) ||
          !work.take(rows.selection.size()) || !work.take(bank.columns)) return false;
      sample.charge_n = current.n = pack->numerator;
      sample.charge_d = current.d = pack->denominator;
      for (const auto& pick : rows.selection) {
        if (pick.row >= count || !pick.weight.numerator)
          return fail(err, errc::invalid_graph, pick.row, "invalid temporal payment");
        const auto cut = pick.row >= n;
        const auto id = cut ? pick.row - n : pick.row;
        if (!(cut ? current.cuts : current.primitives).insert(id)) continue;
        ++current.paid;
        if (last.d && !(cut ? last.cuts : last.primitives).contains(id)) ++sample.paid_added;
      }
      for (size_t j = 0; j < bank.columns; ++j) {
        if (pack->prices[j]) continue;
        current.tight.insert(j);
        ++current.binding;
        if (last.d && !last.tight.contains(j)) ++sample.binding_added;
      }
      sample.paid = current.paid;
      sample.binding = current.binding;
      if (last.d) {
        sample.paid_removed = last.paid - (current.paid - sample.paid_added);
        sample.binding_removed = last.binding - (current.binding - sample.binding_added);
      }
    }
    // No failed or partially scanned observation can become the next prior.
    if (!work.take(0)) return false;
    last = static_cast<fit&&>(current);
    out = sample;
    return true;
  }

  static void accumulate(uint64_t& x, uint64_t delta) noexcept {
    x = delta > UINT64_MAX - x ? UINT64_MAX : x + delta;
  }

 public:
  explicit temporal_features(memory_budget& m) noexcept : budget{m}, last{m} {}
  temporal_memory memory() const noexcept { return past; }
  void resume(temporal_memory value) noexcept { past = value; }
  void repair(uint64_t work, uint64_t repairs) noexcept {
    accumulate(past.prior_repair_work, work);
    accumulate(past.prior_repairs, repairs);
  }
  void point(bool live, bool replacement = false) noexcept {
    if (past.point_live && (!live || replacement)) {
      past.prior_point_age = past.point_age;
      past.point_age = 0;
    }
    past.point_live = live;
  }
  // A reconstructed checkpoint supplies a comparison fit without aging
  // its points. Never take a claimed objective from discovery_progress.
  bool seed(const wide_recipe& rows, const hybrid_bank& bank, const hybrid_packing& pack,
            topology_bound_meter& work, error& err) noexcept {
    temporal_sample initial{};
    return collect(rows, bank, pack.denominator ? &pack : nullptr, initial, work, err);
  }
  bool observe(const wide_recipe& rows, const hybrid_bank& bank, const hybrid_repack& opt,
               temporal_sample& out, topology_bound_meter& work, error& err) noexcept {
    if (!collect(rows, bank, opt.available ? &opt.packing : nullptr, out, work, err)) return false;
    if (past.point_live) accumulate(past.point_age, 1);
    return true;
  }
};

} // namespace matsen::larch3::topology_receipt_detail
