#include "topology_certify_one_spend.hpp"

#include "topology_certify_network_catalog.hpp"
#include "topology_certify_weighted.hpp"
#include "topology_certify_wide_connector.hpp"

namespace matsen::topology_certify_detail {
namespace {

using topology_network_detail::absent;
using topology_network_detail::push;
using topology_network_detail::set;
using topology_network_detail::words_for;

bool unit(topology_weight_fraction value) noexcept {
  return value.denominator && value.numerator == value.denominator;
}

} // namespace

bool collect_topology_unit_owners(const topology_reprice_input& in, memory_budget& memory,
                                  topology_bound_meter& work, topology_unit_owners& out, error& err) noexcept {
  if (!out.owners.empty() || !out.sites.empty() || out.available)
    return fail(err, errc::invalid_graph, 0, "unit owners already own a ledger");
  if (!in.bank || !in.selection_count) return true;
  const auto& bank = *in.bank;
  if (!in.selection || !bank.initialized || bank.basis.columns != in.original.columns ||
      bank.basis.sites != in.original.sites || bank.basis.leaves != in.original.leaves ||
      bank.singleton.size() != in.original.sites)
    return fail(err, errc::invalid_graph, 0, "foreign unit owner ledger");
  buffer<uint8_t> paid{memory, true};
  if (!work.take(in.original.sites) || !paid.resize(in.original.sites, err)) return false;
  auto assemble = [&](uint64_t total, size_t row, size_t first, size_t count) noexcept {
    if (!checked_add(out.floor, total, out.floor))
      return fail(err, errc::overflow, row, "unit owner ledger overflows");
    return push(out.owners, {row, first, count, total}, work, err);
  };
  for (size_t i = 0; i < in.selection_count; ++i) {
    if (!work.take()) return false;
    const auto& selected = in.selection[i];
    if (selected.row >= bank.rows.size() || !selected.weight.denominator)
      return fail(err, errc::invalid_graph, i, "invalid selected unit owner");
    if (!selected.weight.numerator) continue;
    if (!unit(selected.weight)) return true;
    const auto& row = bank.rows[selected.row];
    if (!row.count || row.first > bank.coordinates.size() || row.count > bank.coordinates.size() - row.first ||
        !row.excess.denominator)
      return fail(err, errc::invalid_graph, selected.row, "invalid unit owner support");
    if (row.excess.numerator % row.excess.denominator) return true;
    auto total = row.excess.numerator / row.excess.denominator;
    const auto offset = out.sites.size();
    for (size_t j = 0; j < row.count; ++j) {
      if (!work.take()) return false;
      const auto& term = bank.coordinates[row.first + j];
      if (!term.site || term.site > paid.size())
        return fail(err, errc::invalid_graph, term.site, "unit owner coordinate outside source");
      auto& already = paid[term.site - 1];
      if (already || !unit(term.factor)) return true;
      already = 1;
      if (!checked_add(total, bank.singleton[term.site - 1], total))
        return fail(err, errc::overflow, term.site, "unit owner charge overflows");
      if (!push(out.sites, term.site, work, err)) return false;
    }
    if (!assemble(total, selected.row, offset, row.count)) return false;
  }
  for (size_t i = 0; i < paid.size(); ++i) {
    if (!work.take()) return false;
    if (paid[i] || !bank.singleton[i]) continue;
    const auto offset = out.sites.size();
    if (!push(out.sites, uint64_t(i + 1), work, err) || !assemble(bank.singleton[i], absent, offset, 1))
      return false;
  }
  out.available = true;
  return true;
}

namespace {

struct owner_observations { uint64_t maximum{}; bool proper_binary{}; };

bool concrete(uint8_t mask) noexcept { return mask && mask <= 8 && !(mask & (mask - 1)); }

bool count_alleles(topology_bound_input input, uint64_t site, uint64_t* counts,
                   topology_bound_meter& work, error& err) noexcept {
  const auto& column = input.columns[site - 1];
  if (!concrete(column.reference_mask) || (column.size && !column.deviations) || column.size > input.leaves)
    return fail(err, errc::invalid_graph, site, "invalid original unit owner column");
  if (!work.take(1 + column.size)) return false;
  const auto reference = unsigned(__builtin_ctz(unsigned(column.reference_mask)));
  counts[reference] = input.leaves + 1 - column.size;
  uint64_t previous{};
  for (size_t i = 0; i < column.size; ++i) {
    const auto& row = column.deviations[i];
    if (row.leaf >= input.leaves || (i && row.leaf <= previous) ||
        !concrete(row.mask) || row.mask == column.reference_mask)
      return fail(err, errc::invalid_graph, site, "invalid named unit owner deviation");
    previous = row.leaf;
    ++counts[unsigned(__builtin_ctz(unsigned(row.mask)))];
  }
  return true;
}

bool prepare_observations(topology_bound_input input, const topology_unit_owners& ledger,
                          buffer<owner_observations>& info, buffer<uint64_t>& masks,
                          topology_bound_meter& work, error& err) noexcept {
  const auto words = words_for(input.leaves + 1);
  const auto count = ledger.owners.size();
  if (!work.take(count * (words + 1)) || !info.resize(count, err) || !masks.resize(count * words, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    const auto& owner = ledger.owners[i];
    for (size_t j = 0; j < owner.site_count; ++j) {
      const auto site = ledger.sites[owner.site_offset + j];
      uint64_t alleles[4]{};
      if (!count_alleles(input, site, alleles, work, err)) return false;
      uint64_t maximum{}, states{};
      for (const auto size : alleles) {
        if (size > maximum) maximum = size;
        states += uint64_t(size != 0);
      }
      if (!checked_add(info[i].maximum, input.leaves + 1 - maximum, info[i].maximum))
        return fail(err, errc::overflow, site, "unit owner constant-interior bound overflows");
      if (owner.site_count != 1 || states != 2) continue;
      const auto& column = input.columns[site - 1];
      if (column.size <= 1 || column.size == input.leaves) continue;
      info[i].proper_binary = true;
      if (!work.take(column.size)) return false;
      for (size_t i_name = 0; i_name < column.size; ++i_name)
        set(masks.data() + i * words, column.deviations[i_name].leaf);
    }
    if (info[i].maximum < owner.floor)
      return fail(err, errc::invalid_graph, i, "unit owner floor exceeds its constant-interior bound");
  }
  return true;
}

bool relate(const uint64_t* a, const uint64_t* b, size_t words, topology_bound_meter& work,
            bool& equal, bool& crossing) noexcept {
  if (!work.take(words)) return false;
  bool common{}, a_only{}, b_only{};
  for (size_t i = 0; i < words; ++i) {
    common |= (a[i] & b[i]) != 0;
    a_only |= (a[i] & ~b[i]) != 0;
    b_only |= (b[i] & ~a[i]) != 0;
  }
  equal = !a_only && !b_only;
  crossing = common && a_only && b_only;
  return true;
}

class payer_scope {
  topology_reprice_scope parent_;
  const topology_unit_owners& ledger_;
  const buffer<owner_observations>& info_;
  const buffer<uint64_t>& masks_;
  size_t words_;
  buffer<uint64_t> required_, forbidden_;
  topology_bound_meter& work_;
  error& err_;

  bool copy(buffer<uint64_t>& into, const uint64_t* words, size_t count) noexcept {
    const auto offset = into.size();
    if (count > SIZE_MAX - offset)
      return fail(err_, errc::overflow, count, "one-spend cut storage overflows");
    const auto extent = offset + count;
    const auto growth = extent > into.capacity() ? into.capacity() : 0;
    if (!work_.take(count) || !work_.take(growth)) return false;
    if (extent > into.capacity()) {
      const auto doubled = into.capacity() <= SIZE_MAX / 2 ? into.capacity() * 2 : extent;
      if (!into.reserve(doubled > extent ? doubled : extent, err_)) return false;
    }
    if (!into.resize(extent, err_)) return false;
    for (size_t i = 0; i < count; ++i) into[offset + i] = words[i];
    return true;
  }

  bool apply(const uint64_t* cut, bool present, bool& conflict) noexcept {
    bool everywhere{};
    for (size_t at = 0; at < required_.size(); at += words_) {
      bool same{}, crosses{};
      if (!relate(cut, required_.data() + at, words_, work_, same, crosses)) return false;
      if ((present && crosses) || (!present && same)) {
        conflict = true;
        return true;
      }
      everywhere |= same;
    }
    for (size_t at = 0; at < forbidden_.size(); at += words_) {
      bool same{}, crosses{};
      if (!relate(cut, forbidden_.data() + at, words_, work_, same, crosses)) return false;
      if (!same) continue;
      if (present) conflict = true;
      return true;
    }
    return everywhere || copy(present ? required_ : forbidden_, cut, words_);
  }

 public:
  payer_scope(topology_reprice_scope parent, const topology_unit_owners& ledger,
              const buffer<owner_observations>& info, const buffer<uint64_t>& masks, size_t names,
              memory_budget& memory, topology_bound_meter& work, error& err) noexcept
      : parent_{parent}, ledger_{ledger}, info_{info}, masks_{masks}, words_{words_for(names)},
        required_{memory, true}, forbidden_{memory, true}, work_{work}, err_{err} {}

  bool prepare(size_t payer, bool& conflict) noexcept {
    conflict = false;
    required_.clear();
    forbidden_.clear();
    if (!copy(required_, parent_.required, parent_.required_count * words_) ||
        !copy(forbidden_, parent_.forbidden, parent_.forbidden_count * words_)) return false;
    for (size_t i = 0; i < info_.size(); ++i) {
      if (!work_.take()) return false;
      if (!info_[i].proper_binary) continue;
      const auto score = ledger_.owners[i].floor + size_t(i == payer);
      if (!apply(masks_.data() + i * words_, score == 1, conflict)) return false;
      if (conflict) return true;
    }
    return true;
  }

  topology_reprice_scope view() const noexcept {
    return {required_.data(), required_.size() / words_, forbidden_.data(), forbidden_.size() / words_};
  }
};

} // namespace

bool prove_topology_one_spend(const topology_reprice_input& in, topology_reprice_scope parent,
                              uint64_t checked_lower, memory_budget& memory, topology_bound_meter& work,
                              topology_one_spend_result& out, error& err, topology_one_spend_limits limits) noexcept {
  out = {};
  out.cutoff = in.cutoff;
  out.lower = checked_lower;
  if (!in.cutoff || in.cutoff == UINT64_MAX || checked_lower != in.cutoff || in.original.leaves > 512 ||
      !in.selection_count || in.selection_count > limits.owners) return true;
  const auto words = words_for(in.original.leaves + 1);
  if (!words || (parent.required_count && !parent.required) || (parent.forbidden_count && !parent.forbidden) ||
      parent.required_count > SIZE_MAX / words || parent.forbidden_count > SIZE_MAX / words)
    return fail(err, errc::invalid_graph, 0, "invalid one-spend parent scope");
  topology_unit_owners ledger{memory};
  if (!collect_topology_unit_owners(in, memory, work, ledger, err)) return false;
  if (!ledger.available) return true;
  out.ledger = ledger.floor;
  out.owners = ledger.owners.size();
  if (out.owners > limits.owners || ledger.floor != in.cutoff - 1) return true;
  out.available = true;

  buffer<owner_observations> info{memory, true};
  buffer<uint64_t> masks{memory, true};
  buffer<uint8_t> open{memory, true}, tried{memory, true};
  if (out.owners > SIZE_MAX / (words + 1))
    return fail(err, errc::overflow, out.owners, "one-spend owner mask extent overflows");
  if (!prepare_observations(in.original, ledger, info, masks, work, err) || !work.take(out.owners) ||
      !open.resize(out.owners, err) || !tried.resize(out.owners, err)) return false;
  payer_scope scopes{parent, ledger, info, masks, size_t(in.original.leaves) + 1, memory, work, err};
  for (size_t i = 0; i < out.owners; ++i) {
    if (!work.take()) return false;
    const auto& payer = ledger.owners[i];
    if (info[i].maximum == payer.floor) {
      ++out.direct_excluded;
    } else {
      bool conflict{};
      if (!scopes.prepare(i, conflict)) return false;
      if (conflict) {
        ++out.direct_excluded;
      } else {
        const topology_reprice_equality paid{ledger.sites.data() + payer.site_offset,
                                             payer.site_count, payer.floor + 1};
        uint64_t price{};
        if (!price_topology_cutoff_scope(in, scopes.view(), &paid, 1, memory, work, price, err)) return false;
        if (price > in.cutoff) {
          ++out.priced_excluded;
        } else {
          open[i] = 1;
          ++out.open;
        }
      }
    }
    ++out.tested;
  }

  // First try a wide owner whose own spending arm survived pricing. A
  // complete intrinsic catalogue may also close other arms at its floor.
  while (out.open && out.projections < limits.projections) {
    size_t chosen = absent;
    for (size_t i = 0; i < out.owners; ++i) {
      if (!work.take()) return false;
      const auto width = ledger.owners[i].site_count;
      if (tried[i] || width <= topology_block_sites_max || width > topology_wide_sites) continue;
      if (chosen == absent || (open[i] && !open[chosen]) ||
          (open[i] == open[chosen] && ledger.owners[i].floor < ledger.owners[chosen].floor)) chosen = i;
    }
    if (chosen == absent) break;
    tried[chosen] = 1;
    ++out.projections;
    const auto& owner = ledger.owners[chosen];
    topology_network_limits graph_limits;
    graph_limits.vertices = limits.vertices;
    graph_limits.prefixes = limits.prefixes;
    graph_limits.cases = limits.supports;
    topology_wide_catalogue catalogue{memory};
    if (!collect_topology_wide_catalogue(in.original, ledger.sites.data() + owner.site_offset,
                                        owner.site_count, owner.floor, graph_limits, memory, work,
                                        catalogue, err)) return false;
    out.vertices += catalogue.vertices;
    out.supports += catalogue.supports.size();
    if (!catalogue.complete) continue;
    for (size_t i = 0; i < out.owners; ++i) {
      if (!work.take()) return false;
      if (!open[i]) continue;
      bool conflict{};
      if (!scopes.prepare(i, conflict)) return false;
      if (conflict) return fail(err, errc::invalid_graph, i, "one-spend branch changed its named scope");
      topology_wide_bridge_result result;
      if (!check_topology_wide_bridges(catalogue, scopes.view(), owner.floor + size_t(chosen == i),
                                       memory, work, result, err)) return false;
      out.exact_graphs += result.exact_graphs;
      out.repeated_graphs += result.repeated_graphs;
      if (result.excluded) {
        open[i] = 0;
        --out.open;
        ++out.bridge_excluded;
      }
    }
  }
  out.complete = !out.open;
  out.excluded = out.complete;
  if (out.excluded) out.lower = in.cutoff + 1;
  return true;
}

} // namespace matsen::topology_certify_detail
