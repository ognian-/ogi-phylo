#include "topology_certify_structure.hpp"

#include "topology_certify_block_count.hpp"
#include "topology_certify_block_splits.hpp"
#include "topology_certify_network.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace {

using namespace topology_structure_detail;

bool charge_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

bool sort_keys(buffer<uint64_t>& keys, topology_bound_meter& work) noexcept {
  const auto compare = [](void* context, uint64_t a, uint64_t b, int& cmp) noexcept {
    if (!static_cast<topology_bound_meter*>(context)->take()) return false;
    cmp = a < b ? -1 : int(a != b);
    return true;
  };
  return ogi::controlled_fallible_sort_u64(keys.data(), keys.size(), compare, &work, {&work, charge_swap});
}

template<class T>
bool append_rows(buffer<T>& out, const T* first, size_t count,
                 topology_bound_meter& work, error& err) noexcept {
  const auto old = out.size();
  if (count > SIZE_MAX - old)
    return fail(err, errc::overflow, count, "structural proof storage extent overflows");
  if (!work.take(count)) return false;
  const auto extent = old + count;
  const auto space = out.capacity();
  if (extent > space) {
    const auto reserve = space < SIZE_MAX / 2 && space * 2 > extent ? space * 2 : extent;
    if (!work.take(old) || !out.reserve(reserve, err)) return false;
  }
  if (!out.resize(extent, err)) return false;
  for (size_t i = 0; i < count; ++i) out[old + i] = first[i];
  return true;
}

bool equal_cut(const uint64_t* a, const uint64_t* b, size_t words,
                topology_bound_meter& work, bool& equal) noexcept {
  equal = false;
  for (size_t i = 0; i < words; ++i) {
    if (!work.take()) return false;
    if (a[i] != b[i]) return true;
  }
  equal = true;
  return true;
}

size_t find_root(buffer<uint64_t>& parent, size_t id, topology_bound_meter& work) noexcept {
  while (parent[id] != id) {
    if (!work.take()) return SIZE_MAX;
    id = parent[id] = parent[parent[id]];
  }
  return id;
}

struct projection_slot {
  size_t rows{}, names{}, first_bridge{}, bridge_count{};
  bool rank_candidate{};
};

struct checked_case {
  size_t block{}, cut{};
  uint64_t lower{};
  bool present{};
};

struct connector_slot {
  topology_counted_block counted;
  topology_network_family family;
  size_t index{SIZE_MAX};
  bool requested{};
  explicit connector_slot(memory_budget& memory) noexcept : counted{memory}, family{memory} {}
};

struct structural_run {
  topology_bound_input input;
  const topology_structure_proposals& proposals;
  memory_budget& memory;
  topology_bound_meter& work;
  topology_structure_bank& bank;
  error& err;
  buffer<projection_slot> slots{memory, true};
  buffer<uint64_t> rows{memory, true}, labels{memory, true};
  buffer<checked_case> prices{memory, true};
  topology_block_split_index bridges{memory};
  connector_slot left_network{memory}, right_network{memory};
  const size_t names = size_t(input.leaves) + 1;
  const size_t words = size_t(input.leaves) / 64 + 1;
  uint64_t automatic_floor_checks{};
  bool keep_projections{};
  bool limited{};
  bool network_limited{};

  static bool concrete(unsigned mask) noexcept {
    return mask && mask <= 8 && !(mask & (mask - 1));
  }

  template<class Operation>
  bool slice(uint64_t allowance, bool& complete, Operation operation) noexcept {
    const auto previous = work.limit;
    const auto remaining = previous - work.used;
    const bool sliced = allowance < remaining;
    if (sliced) work.limit = work.used + allowance;
    complete = operation();
    work.limit = previous;
    if (complete) return true;
    if ((sliced && work.stop == topology_bound_stop::work_limit && err.code == errc::none) ||
        (work.stop == topology_bound_stop::none && err.code == errc::resource_limit)) {
      work.stop = topology_bound_stop::none;
      err = {};
      limited = true;
      return true;
    }
    return false;
  }

  bool strengthen(topology_counted_block& counted, size_t width, uint64_t goal,
                  topology_structure_block& result) noexcept {
    uint64_t measured{};
    bool complete{};
    const auto metric_allowance = goal > result.lower ? 2'000'000 : 250'000;
    if (!slice(metric_allowance, complete, [&]() noexcept {
          return metric_floor(counted, width, memory, work, measured, err);
        })) return false;
    if (complete) result.metric_floor = measured;
    if (result.metric_floor > result.lower) result.lower = result.metric_floor;
    const bool automatic = goal == 0 && proposals.automatic &&
        automatic_floor_checks < proposals.network_limit && counted.components >= 4 &&
        counted.components <= 8 && result.lower - (counted.rows.size() - 1) <= 4;
    if (automatic) ++automatic_floor_checks;
    const auto attempts = automatic ? 1u : 8u;
    for (unsigned attempt = 0; (automatic || goal > result.lower) && attempt < attempts; ++attempt) {
      const auto unseen = result.lower - (counted.rows.size() - 1);
      if (unseen > topology_network_arity) break;
      bool excluded{};
      if (counted.cover_exact && counted.components > 1 && counted.components <= 64 &&
          unseen == counted.connectors) {
        namespace detail = topology_certify_detail;
        if (!slice(2'000'000, complete, [&]() noexcept {
              buffer<detail::topology_connector_candidate> contacts{memory, true};
              if (!collect_topology_block_contacts(counted, width, memory, work, contacts, err)) return false;
              detail::topology_connector_chart_report checked{};
              const auto groups = counted.components == 64 ? UINT64_MAX
                : (uint64_t{1} << counted.components) - 1;
              if (!detail::prove_topology_connector_chart(contacts.data(), contacts.size(), groups,
                                                          unseen, memory, work, checked, err)) return false;
              excluded = checked.complete && checked.excluded;
              return true;
            })) return false;
      }
      if (!excluded) {
        topology_network_decision decision{};
        topology_network_limits limits{};
        limits.unseen = topology_network_arity;
        limits.vertices = 30000;
        if (!slice(automatic ? 2'000'000 : 80'000'000, complete, [&]() noexcept {
              return decide_topology_network_floor(counted, width, result.lower, memory, work, decision, err, limits);
            })) return false;
        excluded = complete && decision.complete && decision.excluded;
      }
      if (!excluded) break;
      if (!checked_add(result.lower, 1, result.lower))
        return fail(err, errc::overflow, result.lower, "exact projected floor overflows");
      ++result.network_exclusions;
    }
    return true;
  }

  bool singleton_projection(uint64_t coordinate, topology_counted_block& out) noexcept {
    const auto& column = input.columns[coordinate - 1];
    auto states = unsigned(column.reference_mask);
    if (!work.take(column.size)) return false;
    for (size_t j = 0; j < column.size; ++j) states |= column.deviations[j].mask;
    uint64_t index[4]{};
    for (unsigned at = 0; at < 4; ++at) {
      if (!(states & (1u << at))) continue;
      index[at] = out.rows.size();
      if (!out.rows.push(at, err)) return false;
    }
    out.lower = out.rows.size() - 1;
    out.components = 1;
    if (!work.take(names) || !out.names_to_row.resize(names, err)) return false;
    const auto reference = index[__builtin_ctz(unsigned(column.reference_mask))];
    for (auto& name : out.names_to_row) name = reference;
    if (!work.take(column.size)) return false;
    for (size_t j = 0; j < column.size; ++j) {
      const auto& deviation = column.deviations[j];
      out.names_to_row[deviation.leaf] = index[__builtin_ctz(unsigned(deviation.mask))];
    }
    return true;
  }

  bool fill(const topology_projected_block& block, uint64_t singleton) noexcept {
    const auto index = bank.blocks.size();
    const auto goal = index < proposals.floor_count ? proposals.floor_goals[index] : 0;
    if (goal && goal < singleton)
      return fail(err, errc::invalid_graph, index, "requested block floor is below its singleton sum");
    topology_counted_block counted{memory};
    topology_structure_block result{block, singleton, singleton + 1, 1, singleton, 0, 0};
    if (block.count > 1) {
      if (!count_topology_block(input, block.sites, block.count, memory, work, counted, err)) return false;
      result.distinct = counted.rows.size();
      result.components = counted.components;
      result.count_floor = counted.lower;
      if (counted.lower > result.lower) result.lower = counted.lower;
      if (!strengthen(counted, block.count, goal, result)) return false;
    } else if (keep_projections && !singleton_projection(block.sites[0], counted)) {
      return false;
    }
    if (goal > result.lower) limited = true;
    if (keep_projections) {
      projection_slot slot{rows.size(), labels.size(), bridges.splits.size(), 0, false};
      if (!append_rows(rows, counted.rows.data(), counted.rows.size(), work, err) ||
          !append_rows(labels, counted.names_to_row.data(), counted.names_to_row.size(), work, err)) return false;
      buffer<uint8_t> repeat{memory, true};
      if (!work.take(counted.rows.size()) || !repeat.resize(counted.rows.size(), err)) return false;
      size_t multiply = 0;
      for (const auto label : counted.names_to_row) {
        if (!work.take()) return false;
        if (repeat[label] < 2 && ++repeat[label] == 2) ++multiply;
      }
      slot.rank_candidate = multiply >= 2;
      if (counted.components == 1 && result.lower == counted.rows.size() - 1 &&
          !append_topology_block_splits(index, block.count, counted, size_t(input.leaves),
                                        bridges, memory, work, err)) return false;
      slot.bridge_count = bridges.splits.size() - slot.first_bridge;
      if (!slots.push(slot, err)) return false;
    }
    uint64_t total{};
    if (!checked_add(bank.intrinsic, result.lower, total))
      return fail(err, errc::overflow, index, "structural partition floor overflows");
    if (!work.take() || !bank.blocks.push(result, err)) return false;
    bank.intrinsic = total;
    return true;
  }

  bool partition() noexcept {
    buffer<uint8_t> singleton{memory, true}, taken{memory, true};
    if (!work.take(input.sites) || !singleton.resize(input.sites, err) ||
        !taken.resize(input.sites, err)) return false;
    for (size_t site = 0; site < input.sites; ++site) {
      const auto& column = input.columns[site];
      if (!concrete(column.reference_mask) || (column.size && !column.deviations) ||
          column.size > input.leaves)
        return fail(err, errc::invalid_graph, site + 1, "invalid named allele row");
      if (!work.take(column.size + 1)) return false;
      unsigned states = column.reference_mask;
      uint64_t previous{};
      for (size_t j = 0; j < column.size; ++j) {
        const auto& deviation = column.deviations[j];
        if (deviation.leaf >= input.leaves || (j && deviation.leaf <= previous) ||
            !concrete(deviation.mask) || deviation.mask == column.reference_mask)
          return fail(err, errc::invalid_graph, site + 1, "invalid named allele deviation");
        states |= deviation.mask;
        previous = deviation.leaf;
      }
      singleton[site] = uint8_t(__builtin_popcount(states) - 1);
    }
    for (size_t index = 0; index < proposals.block_count; ++index) {
      const auto& block = proposals.blocks[index];
      if (!block.count || block.count > block.capacity)
        return fail(err, errc::invalid_graph, index, "invalid structural block width");
      for (size_t i = 0; i < block.count; ++i) {
        if (!work.take()) return false;
        const auto site = block.sites[i];
        if (!site || site > input.sites || taken[site - 1])
          return fail(err, errc::invalid_graph, site, "overlapping or foreign structural coordinate");
        taken[site - 1] = 1;
      }
    }
    size_t block_count = proposals.block_count;
    if (!work.take(input.sites)) return false;
    for (size_t site = 0; site < input.sites; ++site)
      block_count += !taken[site] && singleton[site];
    if (proposals.floor_count > block_count)
      return fail(err, errc::invalid_graph, proposals.floor_count, "foreign structural floor hint");
    uint64_t labels_worst{}, bytes{};
    keep_projections = checked_mul(block_count, names, labels_worst) &&
      checked_mul(labels_worst, 4 * sizeof(uint64_t), bytes) &&
      bytes <= (memory.limit() - memory.current()) / 2;
    if (!work.take(block_count) || !bank.blocks.reserve(block_count, err) ||
        (keep_projections && !slots.reserve(block_count, err))) return false;
    for (size_t index = 0; index < proposals.block_count; ++index) {
      const auto& block = proposals.blocks[index];
      uint64_t base = 0;
      for (size_t i = 0; i < block.count; ++i) base += singleton[block.sites[i] - 1];
      if (!fill(block, base)) return false;
    }
    for (size_t site = 0; site < input.sites; ++site) {
      if (!work.take()) return false;
      if (taken[site] || !singleton[site]) continue;
      const topology_projected_block block{{site + 1}, 1};
      if (!fill(block, singleton[site])) return false;
    }
    bank.available = true;
    return true;
  }

  topology_projected_observations projection(size_t index) const noexcept {
    return {rows.data() + slots[index].rows, labels.data() + slots[index].names,
            size_t(bank.blocks[index].distinct), names};
  }

  bool valid_pair(size_t left, size_t right) noexcept {
    return (left < bank.blocks.size() && right < bank.blocks.size() && left != right) ||
           fail(err, errc::invalid_graph, left, "foreign or repeated structural block pair");
  }

  bool rank(size_t left, size_t right) noexcept {
    if (!valid_pair(left, right)) return false;
    if (left > right) { const auto tmp = left; left = right; right = tmp; }
    const auto a = projection(left), b = projection(right);
    uint64_t value{};
    if (!topology_incidence_rank(a.names_to_row, a.distinct, b.names_to_row, b.distinct,
                                 names, memory, work, value, err)) return false;
    ++bank.pairs_examined;
    if (!value) return true;
    const topology_structure_rank row{left, right, value};
    return append_rows(bank.ranks, &row, 1, work, err);
  }

  const uint64_t* bridge(const projection_slot& slot, size_t at) const noexcept {
    return bridges.masks.data() + bridges.splits[slot.first_bridge + at].side_offset;
  }

  bool check_bridge(size_t block, const uint64_t* cut, bool present, bool& loses) noexcept {
    const auto& slot = slots[block];
    loses = false;
    for (size_t i = 0; i < slot.bridge_count; ++i) {
      const auto* side = bridge(slot, i);
      if (present ? !cuts_cross(side, cut, words, work, loses) : !equal_cut(side, cut, words, work, loses))
        return false;
      if (loses) break;
    }
    return true;
  }

  bool save(topology_structure_clause row, const uint64_t* first = nullptr,
            const uint64_t* second = nullptr) noexcept {
    const auto start = bank.cuts.size();
    if (first) {
      row.left_cut = bank.cuts.size() / words;
      if (!append_rows(bank.cuts, first, words, work, err)) return false;
    }
    if (second) {
      row.right_cut = bank.cuts.size() / words;
      if (!append_rows(bank.cuts, second, words, work, err)) {
        bank.cuts.resize(start, err);
        return false;
      }
    }
    if (!append_rows(bank.clauses, &row, 1, work, err)) {
      bank.cuts.resize(start, err);
      return false;
    }
    return true;
  }

  bool bridge_clause(size_t left, size_t right, const uint64_t* a = nullptr,
                     const uint64_t* b = nullptr) noexcept {
    if (!valid_pair(left, right)) return false;
    if (bool(a) != bool(b))
      return fail(err, errc::invalid_graph, left, "bridge disjunction requires both named cuts");
    const topology_structure_clause row{topology_structure_rule::bridge_crossing, left, right, 1, 1};
    if (a && b) {
      bool a_mandatory{}, b_mandatory{}, crossing{};
      if (!check_bridge(left, a, false, a_mandatory) || !check_bridge(right, b, false, b_mandatory) ||
          !cuts_cross(a, b, words, work, crossing)) return false;
      return !a_mandatory || !b_mandatory || !crossing || save(row, a, b);
    }
    const auto& first = slots[left];
    const auto& second = slots[right];
    for (size_t i = 0; i < first.bridge_count; ++i) {
      for (size_t j = 0; j < second.bridge_count; ++j) {
        const auto* x = bridge(first, i);
        const auto* y = bridge(second, j);
        bool crossing{};
        if (!cuts_cross(x, y, words, work, crossing)) return false;
        if (crossing) return save(row, x, y);
      }
    }
    return true;
  }

  bool price(size_t block, const uint64_t* cut, size_t cut_id, bool present, uint64_t& lower) noexcept {
    if (cut_id != SIZE_MAX) {
      for (const auto& entry : prices) {
        if (!work.take()) return false;
        if (entry.block == block && entry.present == present && entry.cut == cut_id) {
          lower = entry.lower;
          return true;
        }
      }
    }
    const auto& basis = bank.blocks[block];
    lower = basis.lower;
    bool complete{};
    uint64_t measured{};
    const auto allowance = cut_id == SIZE_MAX ? 450'000 : 3'000'000;
    if (!slice(allowance, complete, [&]() noexcept {
          bool excludes{};
          if (!check_bridge(block, cut, present, excludes)) return false;
          return project_cut(input, basis, projection(block), cut, present, excludes,
                             memory, work, measured, err);
        })) return false;
    ++bank.split_cases_examined;
    if (measured > lower) lower = measured;
    if (!complete) return true;
    const checked_case row{block, cut_id, lower, present};
    return cut_id == SIZE_MAX || prices.size() >= 8192 || append_rows(prices, &row, 1, work, err);
  }

  bool numeric_clause(const topology_structure_clause& requested, const uint64_t* a, const uint64_t* b) noexcept {
    if (!valid_pair(requested.left, requested.right)) return false;
    size_t ignored{};
    if (!valid_cut(a, size_t(input.leaves), work, ignored, err) ||
        !valid_cut(b, size_t(input.leaves), work, ignored, err)) return false;
    const bool present = requested.rule == topology_structure_rule::split_opposite;
    bool compatible{};
    if (present ? !equal_cut(a, b, words, work, compatible) : !cuts_cross(a, b, words, work, compatible))
      return false;
    if (!compatible)
      return fail(err, errc::invalid_graph, requested.left, "split hints do not form the claimed disjunction");
    uint64_t x{}, y{};
    if (!price(requested.left, a, requested.left_cut, false, x) ||
        !price(requested.right, b, requested.right_cut, present, y)) return false;
    x -= bank.blocks[requested.left].lower;
    y -= bank.blocks[requested.right].lower;
    if (!x || !y) return true;
    const topology_structure_clause row{requested.rule, requested.left, requested.right,
       requested.left_debit && requested.left_debit < x ? requested.left_debit : x,
       requested.right_debit && requested.right_debit < y ? requested.right_debit : y};
    return save(row, a, b);
  }

  bool catalogue(size_t index, connector_slot& slot, bool requested) noexcept {
    if (index == slot.index && (slot.family.complete || !requested || slot.requested)) return true;
    slot.index = index;
    slot.requested = requested;
    slot.counted = topology_counted_block{memory};
    slot.family = topology_network_family{memory};
    const auto& block = bank.blocks[index];
    topology_network_limits limits{};
    if (requested) {
      limits.vertices = 30000;
      limits.prefixes = 250000;
      limits.cases = 20000;
      limits.unseen = topology_network_arity;
    }
    bool complete{};
    const bool okay = slice(requested ? 60'000'000 : 6'000'000, complete, [&]() noexcept {
      if (!count_topology_block(input, block.block.sites, block.block.count, memory, work, slot.counted, err))
        return false;
      ++bank.catalogues_examined;
      return enumerate_topology_networks(slot.counted, block.block.count, block.lower, memory,
                                          work, slot.family, err, limits);
    });
    if (!complete || !slot.family.complete) {
      limited = true;
      network_limited = true;
      slot.family.complete = false;
    }
    return okay;
  }

  bool network_clause(const topology_structure_clause& requested, bool replay = true) noexcept {
    if (!valid_pair(requested.left, requested.right) || !catalogue(requested.left, left_network, replay))
      return false;
    if (!left_network.family.complete || left_network.family.cases.empty()) return true;
    uint64_t right_debit{};
    bool complete{};
    if (requested.rule == topology_structure_rule::network_repeat) {
      const auto rhs = projection(requested.right);
      const auto& slot = slots[requested.right];
      const auto* mandatory = slot.bridge_count ? bridge(slot, 0) : nullptr;
      if (!slice(replay ? 12'000'000 : 600'000, complete, [&]() noexcept {
            return prove_topology_network_repeat_obligation(left_network.family, rhs.names_to_row,
                       rhs.names, rhs.distinct, memory, work, right_debit, err, mandatory, slot.bridge_count);
          })) return false;
    } else {
      if (!catalogue(requested.right, right_network, replay)) return false;
      if (!right_network.family.complete || right_network.family.cases.empty()) return true;
      bool excluded{};
      if (!slice(replay ? 12'000'000 : 600'000, complete, [&]() noexcept {
            return compare_topology_network_families(left_network.counted, bank.blocks[requested.left].block.count,
                       left_network.family, right_network.counted, bank.blocks[requested.right].block.count,
                       right_network.family, memory, work, excluded, err);
          })) return false;
      right_debit = complete && excluded ? 1 : 0;
    }
    if (!complete) network_limited = true;
    if (!complete || !right_debit) return true;
    if (requested.right_debit && requested.right_debit < right_debit) right_debit = requested.right_debit;
    return save({requested.rule, requested.left, requested.right, 1, right_debit});
  }

  bool requested() noexcept {
    for (size_t i = 0; i < proposals.rank_count; ++i)
      if (!rank(proposals.ranks[i].left, proposals.ranks[i].right)) return false;
    for (size_t i = 0; i < proposals.clause_count; ++i) {
      const auto& row = proposals.clauses[i];
      if (row.left_cut != SIZE_MAX && row.left_cut >= proposals.cut_count)
        return fail(err, errc::invalid_graph, i, "foreign left split hint");
      if (row.right_cut != SIZE_MAX && row.right_cut >= proposals.cut_count)
        return fail(err, errc::invalid_graph, i, "foreign right split hint");
      const auto* a = row.left_cut == SIZE_MAX ? nullptr : proposals.cut_words + row.left_cut * words;
      const auto* b = row.right_cut == SIZE_MAX ? nullptr : proposals.cut_words + row.right_cut * words;
      switch (row.rule) {
        case topology_structure_rule::bridge_crossing:
          if (!bridge_clause(row.left, row.right, a, b)) return false;
          break;
        case topology_structure_rule::split_opposite:
        case topology_structure_rule::split_crossing:
          if (!numeric_clause(row, a, b)) return false;
          break;
        case topology_structure_rule::network_repeat:
        case topology_structure_rule::network_pair:
          if (!network_clause(row)) return false;
          break;
        default:
          return fail(err, errc::invalid_graph, i, "unknown structural clause rule");
      }
    }
    return true;
  }

  bool propose_ranks() noexcept {
    uint64_t screened = 0;
    for (size_t i = 0; i < slots.size(); ++i) {
      if (!work.take()) return false;
      if (!slots[i].rank_candidate) continue;
      for (size_t j = i + 1; j < slots.size(); ++j) {
        if (!work.take()) return false;
        if (!slots[j].rank_candidate) continue;
        if (screened == proposals.pair_limit) return true;
        ++screened;
        if (!rank(i, j)) return false;
      }
    }
    bank.rank_screen_complete = true;
    return true;
  }

  bool propose_splits() noexcept {
    struct omission { size_t block{}, cut{}; uint64_t debit{}; };
    buffer<uint64_t> cut{memory, true};
    buffer<uint64_t> absent{memory, true}, present{memory, true};
    buffer<uint64_t> retained_cuts{memory, true};
    buffer<omission> omissions{memory, true};
    if (!work.take(words) || !cut.resize(words, err) ||
        !work.take(bank.blocks.size()) || !absent.resize(bank.blocks.size(), err) ||
        !present.resize(bank.blocks.size(), err)) return false;
    size_t examined = 0;
    for (size_t site = 0; site < input.sites; ++site) {
      if (!work.take()) return false;
      const auto& column = input.columns[site];
      if (column.size < 2 || column.size >= input.leaves) continue;
      if (!work.take(column.size + words)) return false;
      bool binary = true;
      for (size_t j = 1; j < column.size; ++j)
        binary &= column.deviations[0].mask == column.deviations[j].mask;
      if (!binary) continue;
      if (examined == proposals.split_limit) return true;
      ++examined;
      for (auto& word : cut) word = 0;
      for (size_t j = 0; j < column.size; ++j) {
        const auto leaf = column.deviations[j].leaf;
        cut[leaf / 64] |= uint64_t{1} << (leaf % 64);
      }
      bool owned = false;
      for (size_t i = 0; i < bank.blocks.size(); ++i) {
        if (!price(i, cut.data(), SIZE_MAX, false, absent[i])) return false;
        absent[i] -= bank.blocks[i].lower;
        owned |= absent[i] != 0;
      }
      if (!owned) continue;
      const auto cut_id = retained_cuts.size() / words;
      for (size_t i = 0; i < bank.blocks.size(); ++i) {
        if (!price(i, cut.data(), SIZE_MAX, true, present[i])) return false;
        present[i] -= bank.blocks[i].lower;
      }
      for (size_t i = 0; i < bank.blocks.size(); ++i) {
        if (!work.take()) return false;
        if (!absent[i]) continue;
        for (size_t j = 0; j < bank.blocks.size(); ++j) {
          if (!work.take()) return false;
          if (i == j || !present[j]) continue;
          if (!save({topology_structure_rule::split_opposite, i, j, absent[i], present[j]},
                    cut.data(), cut.data())) return false;
        }
        for (const auto& older : omissions) {
          if (!work.take()) return false;
          if (older.block == i || older.cut == cut_id) continue;
          const auto* previous = retained_cuts.data() + older.cut * words;
          bool crossing{};
          if (!cuts_cross(previous, cut.data(), words, work, crossing)) return false;
          if (crossing && !save({topology_structure_rule::split_crossing,
                                 older.block, i, older.debit, absent[i]}, previous, cut.data())) return false;
        }
        const omission row{i, cut_id, absent[i]};
        if (!append_rows(omissions, &row, 1, work, err)) return false;
      }
      if (!append_rows(retained_cuts, cut.data(), words, work, err)) return false;
    }
    bank.split_screen_complete = true;
    return true;
  }

  bool propose_networks() noexcept {
    if (!proposals.network_limit) return true;
    buffer<size_t> previous{memory, true};
    size_t tried = 0;
    for (size_t i = 0; i < bank.blocks.size(); ++i) {
      if (!work.take()) return false;
      const auto& block = bank.blocks[i];
      if (block.block.count <= 1 || block.components <= 1 || block.components > 12 ||
          block.lower - (block.distinct - 1) > 6) continue;
      if (tried == proposals.network_limit) return true;
      ++tried;
      if (!catalogue(i, left_network, false)) return false;
      if (!left_network.family.complete || left_network.family.cases.empty()) continue;
      for (size_t j = 0; j < bank.blocks.size(); ++j) {
        if (!work.take()) return false;
        if (i != j && slots[j].rank_candidate &&
            !network_clause({topology_structure_rule::network_repeat, i, j, 1, 0}, false)) return false;
      }
      // Reuse the current family and test a bounded number of earlier
      // completed partners. The rest remain candidates for a later plan.
      size_t pairs = 0;
      for (size_t j = previous.size(); j && pairs < 2; --j, ++pairs) {
        if (!network_clause({topology_structure_rule::network_pair, i, previous[j - 1], 1, 1}, false))
          return false;
      }
      if (!append_rows(previous, &i, 1, work, err)) return false;
    }
    bank.network_screen_complete = !network_limited;
    return true;
  }

  bool run() noexcept {
    if (!partition()) return false;
    if (!keep_projections) return true;
    if (!requested()) return false;
    if (proposals.automatic && !propose_ranks()) return false;
    for (size_t i = 0; i < slots.size(); ++i) {
      if (!work.take()) return false;
      if (!slots[i].bridge_count) continue;
      for (size_t j = i + 1; j < slots.size(); ++j) {
        if (!work.take()) return false;
        if (slots[j].bridge_count && !bridge_clause(i, j)) return false;
      }
    }
    if (proposals.automatic && (!propose_networks() || !propose_splits())) return false;
    if (!proposals.automatic) {
      bank.rank_screen_complete = bank.split_screen_complete = true;
      bank.network_screen_complete = !network_limited;
    }
    bank.complete = !limited && bank.rank_screen_complete && bank.split_screen_complete && bank.network_screen_complete;
    return true;
  }
};

} // namespace

bool topology_incidence_rank(const uint64_t* left, size_t left_distinct,
                             const uint64_t* right, size_t right_distinct, size_t names,
                             memory_budget& memory, topology_bound_meter& work,
                             uint64_t& rank, error& err) noexcept {
  rank = 0;
  uint64_t vertices{};
  if (!left || !right || !left_distinct || !right_distinct ||
      left_distinct > UINT32_MAX || right_distinct > UINT32_MAX ||
      !checked_add(left_distinct, right_distinct, vertices) || vertices > SIZE_MAX)
    return fail(err, errc::invalid_graph, names, "invalid projected incidence dimensions");
  buffer<uint64_t> edges{memory, true}, parents{memory, true};
  buffer<uint8_t> heights{memory, true};
  if (!work.take(names) || !edges.resize(names, err) ||
      !work.take(vertices) || !parents.resize(size_t(vertices), err) ||
      !heights.resize(size_t(vertices), err)) return false;
  for (size_t i = 0; i < names; ++i) {
    if (!work.take()) return false;
    if (left[i] >= left_distinct || right[i] >= right_distinct)
      return fail(err, errc::invalid_graph, i, "foreign projected incidence label");
    edges[i] = (left[i] << 32) | right[i];
  }
  if (!sort_keys(edges, work)) return false;
  for (size_t i = 0; i < vertices; ++i) parents[i] = i;
  uint64_t cycles = 0;
  for (size_t i = 0; i < edges.size(); ++i) {
    if (!work.take()) return false;
    if (i && edges[i] == edges[i - 1]) continue;
    auto a = find_root(parents, size_t(edges[i] >> 32), work);
    auto b = find_root(parents, left_distinct + uint32_t(edges[i]), work);
    if (a == SIZE_MAX || b == SIZE_MAX) return false;
    if (a == b) {
      ++cycles;
    } else {
      if (heights[a] < heights[b]) { const auto tmp = a; a = b; b = tmp; }
      parents[b] = a;
      if (heights[a] == heights[b]) ++heights[a];
    }
  }
  rank = cycles;
  return true;
}

bool build_topology_structure(topology_bound_input input, const topology_structure_proposals& proposals,
                              memory_budget& memory, topology_bound_meter& work,
                              topology_structure_bank& bank, error& err) noexcept {
  if (!input.leaves || input.leaves >= SIZE_MAX || (input.sites && !input.columns) ||
      (proposals.block_count && !proposals.blocks) ||
      (proposals.rank_count && !proposals.ranks) || (proposals.clause_count && !proposals.clauses) ||
      (proposals.floor_count && !proposals.floor_goals) ||
      (proposals.cut_count && !proposals.cut_words) ||
      proposals.cut_count > SIZE_MAX / (size_t(input.leaves) / 64 + 1))
    return fail(err, errc::invalid_graph, input.leaves, "invalid structural proof input extent");
  bank = topology_structure_bank{memory};
  structural_run run{input, proposals, memory, work, bank, err};
  return run.run();
}

} // namespace matsen
