#include "topology_certify_projection.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/hash_map.hpp>

namespace matsen {
namespace {

// A fixed hash table needs only one contiguous reservation. This small page
// adapter lets it share the proof's owned-memory budget and allocation header.
struct projection_pages {
  using page_t = size_t;
  static constexpr size_t bits = sizeof(size_t) * 8;
  static constexpr size_t page_shift = 4;
  static constexpr size_t page_size = size_t{1} << page_shift;
  static constexpr page_t nil_page = SIZE_MAX;

  memory_budget& memory;
  error& problem;
  ogi::byte* storage{};
  size_t bytes{};

  ogi::byte* base() const noexcept { return storage; }

  page_t allocate(page_t pages) noexcept {
    if (storage || !pages || pages > SIZE_MAX / page_size) return nil_page;
    const auto extent = pages * page_size;
    storage = static_cast<ogi::byte*>(memory.allocate(extent, problem, true));
    if (!storage) return nil_page;
    bytes = extent;
    return 0;
  }

  void deallocate(void* pointer, size_t count) noexcept {
    if (storage && pointer == storage && count == bytes) {
      memory.deallocate(storage);
      storage = nullptr;
      bytes = 0;
    }
  }

  void deallocate(page_t start, page_t count) noexcept {
    if (!start && count == bytes / page_size) deallocate(storage, bytes);
  }

  template<class T> struct span { T* data{}; size_t count{}; };

  template<class T> span<T> alloc_typed(size_t count) noexcept {
    static_assert(sizeof(T) == 1);
    const auto pages = count / page_size + size_t(count % page_size != 0);
    if (allocate(pages) == nil_page) return {};
    return {reinterpret_cast<T*>(storage), bytes};
  }
};

using fingerprint_set = ogi::hash_set<uint64_t, projection_pages>;

enum class complement_extent { bounded, maximal };

uint64_t token_hash(size_t site, uint8_t mask) noexcept {
  return ogi::hash<uint64_t>{}((uint64_t(site) << 4) | mask);
}

bool singleton(uint8_t mask) noexcept {
  return mask && mask <= 8 && !(mask & (mask - 1));
}

bool record(fingerprint_set& seen, uint64_t value, topology_bound_meter& work,
            bool& unique, error& err) noexcept {
  if (!work.take()) return false;
  const auto inserted = seen.try_insert_no_grow(value);
  if (!inserted) return fail(err, errc::resource_limit, 0, "projection hash capacity exhausted");
  unique = inserted->second;
  return true;
}

bool propose(topology_bound_input input, bool reverse, complement_extent extent, memory_budget& memory,
             topology_bound_meter& work, buffer<uint8_t>& complement, bool& usable,
             error& err) noexcept {
  if (!input.leaves || input.leaves >= SIZE_MAX / 2 || input.sites > UINT64_MAX / 16 ||
      (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, 0, "invalid projection observation extent");
  if (input.sites < 2) return true;

  const auto terminals = size_t(input.leaves) + 1; // Last rank is reference UA.
  buffer<uint64_t> fingerprints{memory, true}, proposed{memory, true}, ordered{memory, true};
  if (!work.take(terminals) || !fingerprints.resize(terminals, err)) return false;
  size_t active = 0;
  for (size_t site = 0; site < input.sites; ++site) {
    if (!work.take()) return false;
    const auto& column = input.columns[site];
    if (!singleton(column.reference_mask) || (column.size && !column.deviations) || column.size > input.leaves)
      return fail(err, errc::invalid_graph, site + 1, "invalid projection observation column");
    uint64_t previous = 0;
    for (size_t i = 0; i < column.size; ++i) {
      if (!work.take()) return false;
      const auto& deviation = column.deviations[i];
      if (deviation.leaf >= input.leaves || (i && deviation.leaf <= previous) ||
          !singleton(deviation.mask) || deviation.mask == column.reference_mask)
        return fail(err, errc::invalid_graph, site + 1, "invalid projection observation deviation");
      fingerprints[size_t(deviation.leaf)] ^= token_hash(site, deviation.mask);
      previous = deviation.leaf;
    }
    active += column.size != 0;
  }
  if (active < 2) return true;

  const auto threshold = terminals * 2;
  projection_pages backing{memory, err};
  const auto requirement = fingerprint_set::requirements_for_entries(threshold);
  if (!requirement)
    return fail(err, errc::overflow, 0, "projection hash table extent overflows");
  if (!work.take(requirement->object_count)) return false;
  auto owned = fingerprint_set::try_fixed(backing, threshold);
  if (!owned)
    return err.code == errc::none
      ? fail(err, errc::resource_limit, 0, "projection hash table does not fit") : false;
  auto& seen = *owned;
  for (const auto value : fingerprints) {
    bool unique{};
    if (!record(seen, value, work, unique, err)) return false;
    // This proposer preserves distinct rows only. Duplicate keys, including
    // a duplicate reference, leave the caller's cheaper proposal available.
    if (!unique) return true;
  }
  if (!work.take(input.sites) || !complement.resize(input.sites, err)) return false;

  const auto quick_target = active < 3 ? size_t{1} : (active / 5) * 2 + (active % 5) * 2 / 5;
  const auto target = extent == complement_extent::maximal ? active : quick_target;
  size_t picked = 0;
  for (size_t order = 0; order < input.sites && picked < target; ++order) {
    if (!work.take()) return false;
    const auto site = reverse ? input.sites - order - 1 : order;
    const auto& column = input.columns[site];
    if (!column.size) continue;
    if (!work.take(column.size) || !proposed.resize(column.size, err) ||
        !ordered.resize(column.size, err)) return false;
    bool distinct = true;
    for (size_t i = 0; i < column.size; ++i) {
      if (!work.take()) return false;
      const auto& deviation = column.deviations[i];
      const auto projected = fingerprints[size_t(deviation.leaf)] ^ token_hash(site, deviation.mask);
      if (seen.contains(projected)) {
        distinct = false;
        break;
      }
      ordered[i] = proposed[i] = projected;
    }
    if (!distinct) continue;

    const auto compare = [](void* context, uint64_t a, uint64_t b, int& cmp) noexcept {
      if (!static_cast<topology_bound_meter*>(context)->take()) return false;
      cmp = a < b ? -1 : (a > b ? 1 : 0);
      return true;
    };
    const auto before_swap = [](void* context, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(context)->take();
    };
    if (!ogi::controlled_fallible_sort_u64(ordered.data(), ordered.size(), compare, &work,
                                         {&work, before_swap})) return false;
    for (size_t i = 1; i < ordered.size(); ++i) {
      if (!work.take()) return false;
      if (ordered[i - 1] == ordered[i]) {
        distinct = false;
        break;
      }
    }
    if (!distinct) continue;

    // Keep retired fingerprints until the next rebuild. A stale key can
    // conservatively suppress a proposal. It cannot authorize a collision.
    // Avoid delete-heavy hash maintenance during the sweep.
    if (seen.size() > threshold - column.size) {
      if (!work.take(seen.capacity())) return false;
      seen.clear();
      for (const auto value : fingerprints) {
        bool unique{};
        if (!record(seen, value, work, unique, err)) return false;
        if (!unique) return fail(err, errc::invalid_graph, site + 1, "projection fingerprint rebuild changed uniqueness");
      }
    }
    for (size_t i = 0; i < column.size; ++i) {
      bool unique{};
      if (!record(seen, proposed[i], work, unique, err)) return false;
      if (!unique) return fail(err, errc::invalid_graph, site + 1, "projection commit changed fingerprint uniqueness");
      fingerprints[size_t(column.deviations[i].leaf)] = proposed[i];
    }
    complement[site] = 1;
    ++picked;
    if (extent == complement_extent::maximal) usable = true;
  }
  usable = picked != 0;
  return true;
}

bool bounded_proposal(topology_bound_input input, bool reverse, complement_extent extent,
                      memory_budget& memory, topology_bound_meter& work,
                      buffer<uint8_t>& complement, bool& usable, error& err) noexcept {
  usable = false;
  complement.clear();
  if (!work.take(0)) return false;
  const auto saved_limit = work.limit;
  const auto share = (saved_limit - work.used) / 8;
  if (!share) return true;
  work.limit = work.used + share;
  const bool completed = propose(input, reverse, extent, memory, work, complement, usable, err);
  work.limit = saved_limit;
  if (!usable) complement.clear();
  if (err.code == errc::resource_limit && work.stop == topology_bound_stop::none) {
    err = {};
    return true;
  }
  if (work.stop == topology_bound_stop::work_limit && err.code == errc::none) {
    work.stop = topology_bound_stop::none;
    return work.take(0);
  }
  return completed;
}

} // namespace

bool propose_topology_complement(topology_bound_input input, bool reverse, memory_budget& memory,
                                 topology_bound_meter& work, buffer<uint8_t>& complement,
                                 bool& usable, error& err) noexcept {
  return bounded_proposal(input, reverse, complement_extent::bounded, memory, work,
                          complement, usable, err);
}

bool propose_topology_complement_full(topology_bound_input input, bool reverse, memory_budget& memory,
                                      topology_bound_meter& work, buffer<uint8_t>& complement,
                                      bool& usable, error& err) noexcept {
  return bounded_proposal(input, reverse, complement_extent::maximal, memory, work,
                          complement, usable, err);
}

} // namespace matsen
