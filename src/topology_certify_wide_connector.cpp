#include "topology_certify_wide_connector.hpp"

#include "topology_certify_network_catalog.hpp"

#include <ogi/hash.hpp>

namespace matsen::topology_certify_detail {

unsigned topology_wide_hamming(topology_wide_genome a, topology_wide_genome b) noexcept {
  return topology_network_detail::hamming(a.low, b.low) + topology_network_detail::hamming(a.high, b.high);
}

namespace {

using topology_network_detail::absent;
using topology_network_detail::bit;
using topology_network_detail::clear;
using topology_network_detail::maximum_components;
using topology_network_detail::push;
using topology_network_detail::set;
using topology_network_detail::words_for;
using genome = topology_wide_genome;

constexpr size_t maximum_observed = 256;
constexpr size_t maximum_leaves = 512;

bool concrete(uint8_t mask) noexcept { return mask && mask <= 8 && !(mask & (mask - 1)); }
unsigned base(uint8_t mask) noexcept { return unsigned(__builtin_ctz(unsigned(mask))); }

bool locate_observed(const buffer<genome>& rows, genome row, size_t& rank,
                     topology_bound_meter& work) noexcept {
  size_t lo{}, hi = rows.size();
  while (lo < hi) {
    if (!work.take()) return false;
    const auto middle = lo + (hi - lo) / 2;
    if (rows[middle] < row) lo = middle + 1;
    else hi = middle;
  }
  rank = lo < rows.size() && rows[lo] == row ? lo : absent;
  return true;
}

bool project(topology_bound_input input, const uint64_t* sites, size_t width,
             memory_budget& memory, topology_bound_meter& work, topology_wide_catalogue& out,
             uint8_t* alleles, error& err) noexcept {
  genome reference{};
  for (size_t column = 0; column < width; ++column) {
    if (!work.take(column + 1)) return false;
    const auto site = sites[column];
    if (!site || site > input.sites)
      return fail(err, errc::invalid_graph, site, "wide connector coordinate outside reference");
    for (size_t i = 0; i < column; ++i)
      if (sites[i] == site) return fail(err, errc::invalid_graph, site, "wide connector coordinate repeated");
    const auto& data = input.columns[site - 1];
    if (!concrete(data.reference_mask) || (data.size && !data.deviations) || data.size > input.leaves)
      return fail(err, errc::invalid_graph, site, "invalid wide connector column");
    reference = reference.with(column, base(data.reference_mask));
    alleles[column] = data.reference_mask;
  }
  const auto names = size_t(input.leaves) + 1;
  buffer<genome> packed{memory, true};
  if (!work.take(names) || !packed.resize(names, err)) return false;
  for (auto& row : packed) row = reference;
  for (size_t column = 0; column < width; ++column) {
    const auto& data = input.columns[sites[column] - 1];
    size_t previous{};
    for (size_t i = 0; i < data.size; ++i) {
      if (!work.take()) return false;
      const auto& change = data.deviations[i];
      if (change.leaf >= input.leaves || (i && change.leaf <= previous) ||
          !concrete(change.mask) || change.mask == data.reference_mask)
        return fail(err, errc::invalid_graph, sites[column], "invalid wide connector deviation");
      auto& row = packed[change.leaf];
      row = row.with(column, base(change.mask));
      alleles[column] |= change.mask;
      previous = change.leaf;
    }
  }
  // The number of distinct observed vertices is bounded independently of
  // the latent catalogue. Keep original names in a separate rank map.
  for (const auto row : packed) {
    size_t at{};
    while (at < out.observed.size()) {
      if (!work.take()) return false;
      if (!(out.observed[at] < row)) break;
      ++at;
    }
    if (at < out.observed.size() && out.observed[at] == row) continue;
    if (out.observed.size() == maximum_observed) {
      out.cap = topology_network_cap::vertices;
      return true;
    }
    if (!push(out.observed, row, work, err) || !work.take(out.observed.size() - at)) return false;
    for (size_t i = out.observed.size() - 1; i > at; --i) out.observed[i] = out.observed[i - 1];
    out.observed[at] = row;
  }
  if (!work.take(names) || !out.names_to_row.resize(names, err)) return false;
  for (size_t i = 0; i < names; ++i)
    if (!locate_observed(out.observed, packed[i], out.names_to_row[i], work)) return false;
  return true;
}

struct vertex {
  genome row{};
  size_t contacts{}, first{}, count{};
};

class catalogue_search {
  topology_wide_catalogue& out_;
  const uint8_t* alleles_;
  topology_network_limits limits_;
  memory_budget& memory_;
  topology_bound_meter& work_;
  error& err_;
  buffer<size_t> components_, table_;
  buffer<vertex> vertices_;
  buffer<uint32_t> neighbors_;
  buffer<uint64_t> ports_, frontier_, omitted_;
  buffer<uint8_t> contact_bound_;
  size_t all_{}, words_{}, selected_[topology_network_arity]{};

  bool locate_latent(genome row, size_t& position) noexcept {
    const auto mask = table_.size() - 1;
    const auto low = ogi::hash<uint64_t>{}(row.low);
    const auto high = ogi::hash<uint64_t>{}(row.high);
    position = size_t(low ^ (high + 0x9e3779b97f4a7c15ULL + (low << 6) + (low >> 2))) & mask;
    while (true) {
      if (!work_.take()) return false;
      const auto at = table_[position];
      if (at == absent || vertices_[at].row == row) return true;
      position = (position + 1) & mask;
    }
  }

  bool rebuild_index(size_t slots) noexcept {
    table_ = buffer<size_t>{memory_, true};
    if (!work_.take(slots) || !table_.resize(slots, err_)) return false;
    for (auto& entry : table_) entry = absent;
    for (size_t i = 0; i < vertices_.size(); ++i) {
      size_t position{};
      if (!locate_latent(vertices_[i].row, position)) return false;
      table_[position] = i;
    }
    return true;
  }

  bool add(genome row) noexcept {
    size_t observed{}, position{};
    if (!locate_observed(out_.observed, row, observed, work_)) return false;
    if (observed != absent) return true;
    if (!locate_latent(row, position)) return false;
    if (table_[position] != absent) return true;
    if (vertices_.size() == limits_.vertices) {
      out_.cap = topology_network_cap::vertices;
      return true;
    }
    if (vertices_.size() == table_.size() / 2 &&
        (!rebuild_index(table_.size() * 2) || !locate_latent(row, position))) return false;
    const auto rank = vertices_.size();
    if (!push(vertices_, {row, 0, 0, 0}, work_, err_)) return false;
    table_[position] = rank;
    out_.vertices = vertices_.size();
    return true;
  }

  struct axis { size_t column{}; uint8_t allele[4]{}, cost[4]{}, count{}; };

  bool expand_pair(const axis* axes, size_t count, size_t level, genome row, unsigned spare) noexcept {
    if (!work_.take()) return false;
    if (level == count) return add(row);
    const auto& edit = axes[level];
    for (size_t i = 0; i < edit.count && out_.cap == topology_network_cap::none; ++i)
      if (edit.cost[i] <= spare && !expand_pair(axes, count, level + 1,
                                               row.with(edit.column, edit.allele[i]), spare - edit.cost[i]))
        return false;
    return true;
  }

  bool add_pair(genome a, genome b, unsigned spare) noexcept {
    axis axes[topology_wide_sites]{};
    size_t count{};
    for (size_t i = 0; i < out_.width; ++i) {
      if (!work_.take()) return false;
      const auto first = a.allele(i), second = b.allele(i);
      if (first == second && spare < 2) continue;
      auto& axis = axes[count++];
      axis.column = i;
      for (unsigned base = 0; base < 4; ++base) {
        if (!(alleles_[i] & (1U << base))) continue;
        const auto cost = first == second ? (base == first ? 0U : 2U) :
                          (base == first || base == second ? 0U : 1U);
        if (cost > spare) continue;
        axis.allele[axis.count] = uint8_t(base);
        axis.cost[axis.count++] = uint8_t(cost);
      }
    }
    return expand_pair(axes, count, 0, a, spare);
  }

  bool collect_components() noexcept {
    const auto observed = out_.observed.size();
    buffer<size_t> todo{memory_, true};
    if (!work_.take(observed) || !components_.resize(observed, err_) || !todo.reserve(observed, err_)) return false;
    for (auto& entry : components_) entry = absent;
    for (size_t seed = 0; seed < observed; ++seed) {
      if (components_[seed] != absent) continue;
      if (out_.components == limits_.components || out_.components == maximum_components) {
        out_.cap = topology_network_cap::components;
        return true;
      }
      todo.clear();
      components_[seed] = out_.components;
      if (!push(todo, seed, work_, err_)) return false;
      for (size_t at = 0; at < todo.size(); ++at) {
        if (!work_.take(observed)) return false;
        const auto row = out_.observed[todo[at]];
        for (size_t i = 0; i < observed; ++i) {
          if (components_[i] != absent || topology_wide_hamming(row, out_.observed[i]) != 1) continue;
          components_[i] = out_.components;
          if (!push(todo, i, work_, err_)) return false;
        }
      }
      ++out_.components;
    }
    return true;
  }

  bool collect_vertices() noexcept {
    if (!rebuild_index(16)) return false;
    // Recoloring an allele that appears in no observation adds no
    // changes when the same replacement is used everywhere at that site.
    // An optimum on each named topology can therefore use these alphabets.
    // Exchanging in the observed unit forest at the intrinsic floor
    // preserves all unseen vertices. Each one lies between distinct
    // observed components on a path of length at most unseen + 1.
    const auto count = out_.observed.size();
    for (size_t i = 0; i < count && out_.cap == topology_network_cap::none; ++i) {
      for (size_t j = i + 1; j < count && out_.cap == topology_network_cap::none; ++j) {
        if (!work_.take()) return false;
        if (components_[i] == components_[j]) continue;
        const auto a = out_.observed[i], b = out_.observed[j];
        const auto distance = topology_wide_hamming(a, b);
        if (distance <= out_.unseen + 1 && !add_pair(a, b, unsigned(out_.unseen + 1 - distance))) return false;
      }
    }
    return true;
  }

  bool build_graph() noexcept {
    words_ = words_for(vertices_.size());
    const auto ports = out_.components * words_;
    if (!work_.take(ports) || !ports_.resize(ports, err_)) return false;
    for (size_t i = 0; i < vertices_.size(); ++i) {
      if (!work_.take(out_.width)) return false;
      auto& source = vertices_[i];
      source.first = neighbors_.size();
      for (size_t column = 0; column < out_.width; ++column) {
        auto choices = unsigned(alleles_[column]) & ~(1U << source.row.allele(column));
        for (; choices; choices &= choices - 1) {
          const auto row = source.row.with(column, unsigned(__builtin_ctz(choices)));
          size_t index{};
          if (!locate_observed(out_.observed, row, index, work_)) return false;
          if (index != absent) {
            source.contacts |= size_t{1} << components_[index];
          } else {
            if (!locate_latent(row, index)) return false;
            const auto target = table_[index];
            if (target != absent && !push(neighbors_, uint32_t(target), work_, err_)) return false;
          }
        }
      }
      source.count = neighbors_.size() - source.first;
      for (auto mask = source.contacts; mask; mask &= mask - 1) {
        if (!work_.take()) return false;
        set(ports_.data() + size_t(__builtin_ctzll(mask)) * words_, i);
      }
    }
    return true;
  }

  bool bound_contacts() noexcept {
    bool found[1U << maximum_components]{};
    buffer<uint16_t> contacts{memory_, true};
    for (const auto& data : vertices_) {
      if (!work_.take()) return false;
      if (data.contacts && !found[data.contacts]) {
        found[data.contacts] = true;
        if (!push(contacts, uint16_t(data.contacts), work_, err_)) return false;
      }
    }
    if (!work_.take(all_ + 1) || !contact_bound_.resize(all_ + 1, err_)) return false;
    for (size_t missing = 1; missing <= all_; ++missing) {
      if (!work_.take(contacts.size() + 1)) return false;
      const auto first = missing & (size_t{0} - missing);
      auto best = uint8_t(out_.components + 1);
      for (const auto contact : contacts) {
        if (!(first & contact)) continue;
        const auto lower = uint8_t(1 + contact_bound_[missing & ~size_t(contact)]);
        if (lower < best) best = lower;
      }
      contact_bound_[missing] = best;
    }
    return true;
  }

  bool emit(size_t depth) noexcept {
    if (depth != out_.unseen)
      return fail(err_, errc::invalid_graph, depth, "wide connector attains below the checked floor");
    if (out_.supports.size() == limits_.cases) {
      out_.cap = topology_network_cap::cases;
      return true;
    }
    topology_wide_support support{};
    if (!work_.take(depth)) return false;
    for (size_t i = 0; i < depth; ++i) support.latent[i] = vertices_[selected_[i]].row;
    return push(out_.supports, support, work_, err_);
  }

  bool enumerate(size_t depth, size_t reached) noexcept {
    if (!work_.take(words_ + 1)) return false;
    if (out_.prefixes == limits_.prefixes) {
      out_.cap = topology_network_cap::prefixes;
      return true;
    }
    ++out_.prefixes;
    const auto left = out_.unseen - depth;
    const auto missing = all_ ^ reached;
    if (!missing) return emit(depth);
    if (!left || contact_bound_[missing] > left) return true;
    auto* frontier = frontier_.data() + depth * words_;
    auto* omitted = omitted_.data() + depth * words_;
    auto* next_frontier = frontier + words_;
    auto* next_omitted = omitted + words_;
    for (size_t word = 0; word < words_ && out_.cap == topology_network_cap::none; ++word) {
      while (frontier[word] && out_.cap == topology_network_cap::none) {
        if (!work_.take()) return false;
        const auto index = word * 64 + size_t(__builtin_ctzll(frontier[word]));
        clear(frontier, index);
        const auto& data = vertices_[index];
        const auto joined = reached | data.contacts;
        if (contact_bound_[all_ ^ joined] >= left) continue;
        if (!work_.take(words_ + data.count)) return false;
        for (size_t i = 0; i < words_; ++i) {
          next_frontier[i] = frontier[i];
          next_omitted[i] = omitted[i];
        }
        for (size_t i = data.first; i < data.first + data.count; ++i) set(next_frontier, neighbors_[i]);
        for (auto mask = data.contacts & missing; mask; mask &= mask - 1) {
          if (!work_.take(words_)) return false;
          const auto* port = ports_.data() + size_t(__builtin_ctzll(mask)) * words_;
          for (size_t i = 0; i < words_; ++i) next_frontier[i] |= port[i];
        }
        selected_[depth] = index;
        for (size_t i = 0; i <= depth; ++i) clear(next_frontier, selected_[i]);
        for (size_t i = 0; i < words_; ++i) next_frontier[i] &= ~next_omitted[i];
        if (!enumerate(depth + 1, joined)) return false;
        // A connected support has a unique first available vertex at
        // each prefix, including when its induced graph has a cycle.
        set(omitted, index);
      }
    }
    return true;
  }

 public:
  catalogue_search(topology_wide_catalogue& out, const uint8_t* alleles, topology_network_limits limits,
                   memory_budget& memory, topology_bound_meter& work, error& err) noexcept
      : out_{out}, alleles_{alleles}, limits_{limits}, memory_{memory}, work_{work}, err_{err},
        components_{memory, true}, table_{memory, true}, vertices_{memory, true}, neighbors_{memory, true},
        ports_{memory, true}, frontier_{memory, true}, omitted_{memory, true}, contact_bound_{memory, true} {}

  bool run() noexcept {
    if (!collect_components()) return false;
    if (out_.cap != topology_network_cap::none) return true;
    if (out_.components == 1) return emit(0);
    if (!out_.unseen) return true;
    if (!collect_vertices()) return false;
    if (out_.cap != topology_network_cap::none || vertices_.empty()) return true;
    all_ = (size_t{1} << out_.components) - 1;
    if (!build_graph() || !bound_contacts()) return false;
    const auto storage = words_ * (out_.unseen + 1);
    if (!work_.take(storage) || !frontier_.resize(storage, err_) || !omitted_.resize(storage, err_)) return false;
    size_t root{}, least = absent;
    for (size_t i = 0; i < out_.components; ++i) {
      if (!work_.take(words_)) return false;
      size_t count{};
      for (size_t j = 0; j < words_; ++j) count += size_t(__builtin_popcountll(ports_[i * words_ + j]));
      if (count < least) { root = i; least = count; }
    }
    if (!least) return true;
    for (size_t i = 0; i < words_; ++i) frontier_[i] = ports_[root * words_ + i];
    return enumerate(0, size_t{1} << root);
  }
};

bool compare(const uint64_t* a, const uint64_t* b, size_t words, topology_bound_meter& work,
             bool& equal, bool& crosses) noexcept {
  if (!work.take(words)) return false;
  bool common{}, a_only{}, b_only{};
  for (size_t i = 0; i < words; ++i) {
    common |= (a[i] & b[i]) != 0;
    a_only |= (a[i] & ~b[i]) != 0;
    b_only |= (b[i] & ~a[i]) != 0;
  }
  equal = !a_only && !b_only;
  crosses = common && a_only && b_only;
  return true;
}

bool validate_cuts(const uint64_t* cuts, size_t count, size_t leaves, topology_bound_meter& work,
                   error& err) noexcept {
  const auto words = words_for(leaves + 1);
  if ((count && !cuts) || count > SIZE_MAX / words)
    return fail(err, errc::invalid_graph, count, "invalid wide bridge cut inventory");
  const auto tail = (uint64_t{1} << (leaves % 64)) - 1;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take(words)) return false;
    const auto* cut = cuts + i * words;
    size_t names{};
    for (size_t j = 0; j < words; ++j) names += size_t(__builtin_popcountll(cut[j]));
    if (names < 2 || names >= leaves || (cut[words - 1] & ~tail))
      return fail(err, errc::invalid_graph, i, "wide bridge cut is trivial or includes foreign ranks");
  }
  return true;
}

bool earlier_cut(const uint64_t* first, const uint64_t* second, size_t words) noexcept {
  while (words) {
    --words;
    if (first[words] != second[words]) return first[words] < second[words];
  }
  return false;
}

class bridge_graph {
  const topology_wide_catalogue& out_;
  topology_reprice_scope scope_;
  topology_bound_meter& work_;
  error& err_;
  buffer<genome> rows_;
  buffer<uint64_t> cuts_, edges_;
  buffer<size_t> first_;
  size_t words_, edge_words_{}, visited_{};
  bool veto_{};

  bool visit(size_t node, size_t previous, size_t& low) noexcept {
    first_[node] = low = visited_++;
    auto* cover = cuts_.data() + node * words_;
    const auto* edge = edges_.data() + node * edge_words_;
    for (size_t word = 0; word < edge_words_ && !veto_; ++word) {
      for (auto peers = edge[word]; peers && !veto_; peers &= peers - 1) {
        if (!work_.take()) return false;
        const auto next = word * 64 + size_t(__builtin_ctzll(peers));
        if (next == previous) continue;
        if (first_[next] != absent) {
          if (first_[next] < low) low = first_[next];
          continue;
        }
        size_t child_low{};
        if (!visit(next, node, child_low)) return false;
        if (veto_) break;
        if (child_low < low) low = child_low;
        const auto* child_cover = cuts_.data() + next * words_;
        if (!work_.take(words_)) return false;
        for (size_t i = 0; i < words_; ++i) cover[i] |= child_cover[i];
        if (child_low <= first_[node]) continue;
        for (size_t i = 0; i < scope_.forbidden_count && !veto_; ++i) {
          bool same{}, crosses{};
          if (!compare(child_cover, scope_.forbidden + i * words_, words_, work_, same, crosses)) return false;
          veto_ = same;
        }
        for (size_t i = 0; i < scope_.required_count && !veto_; ++i) {
          bool same{}, crosses{};
          if (!compare(child_cover, scope_.required + i * words_, words_, work_, same, crosses)) return false;
          veto_ = crosses;
        }
      }
    }
    return true;
  }

 public:
  bridge_graph(const topology_wide_catalogue& out, topology_reprice_scope scope, memory_budget& memory,
               topology_bound_meter& work, error& err) noexcept
      : out_{out}, scope_{scope}, work_{work}, err_{err}, rows_{memory, true}, cuts_{memory, true},
        edges_{memory, true}, first_{memory, true}, words_{words_for(out.names_to_row.size())} {}

  bool blocks(const topology_wide_support& support, size_t repeated, const uint64_t* pivot,
              bool& blocked) noexcept {
    const auto observed = out_.observed.size();
    const auto distinct = observed + out_.unseen;
    const auto count = distinct + size_t(repeated != absent);
    edge_words_ = words_for(count);
    visited_ = 0;
    veto_ = false;
    if (!work_.take(count + count * (words_ + edge_words_)) || !rows_.resize(count, err_) ||
        !cuts_.resize(count * words_, err_) || !edges_.resize(count * edge_words_, err_) ||
        !first_.resize(count, err_)) return false;
    for (auto& word : cuts_) word = 0;
    for (auto& word : edges_) word = 0;
    for (auto& value : first_) value = absent;
    for (size_t i = 0; i < observed; ++i) rows_[i] = out_.observed[i];
    for (size_t i = 0; i < out_.unseen; ++i) rows_[observed + i] = support.latent[i];
    if (repeated != absent) rows_[distinct] = rows_[repeated];
    for (size_t i = 0; i < count; ++i) {
      if (!work_.take(i + 1)) return false;
      for (size_t j = 0; j < i; ++j)
        if (topology_wide_hamming(rows_[i], rows_[j]) == 1) {
          set(edges_.data() + i * edge_words_, j);
          set(edges_.data() + j * edge_words_, i);
        }
    }
    size_t root{};
    for (size_t name = 0; name < out_.names_to_row.size(); ++name) {
      if (!work_.take()) return false;
      auto row = out_.names_to_row[name];
      if (row == repeated && !bit(pivot, name)) row = distinct;
      set(cuts_.data() + row * words_, name);
      root = row;
    }
    size_t low{};
    if (!visit(root, absent, low)) return false;
    blocked = veto_ || visited_ != count;
    return true;
  }
};

} // namespace

bool collect_topology_wide_catalogue(topology_bound_input input, const uint64_t* sites, size_t count,
                                    uint64_t floor, topology_network_limits limits, memory_budget& memory,
                                    topology_bound_meter& work, topology_wide_catalogue& out, error& err) noexcept {
  if (!input.leaves || !input.columns || !sites || !count || count > topology_wide_sites ||
      !out.observed.empty() || !out.supports.empty() || out.complete || limits.vertices > UINT32_MAX / 2 ||
      limits.vertices > SIZE_MAX / 8)
    return fail(err, errc::invalid_graph, count, "invalid wide connector catalogue input");
  out.floor = floor;
  out.width = count;
  if (input.leaves > maximum_leaves) {
    out.cap = topology_network_cap::vertices;
    return true;
  }
  uint8_t alleles[topology_wide_sites]{};
  if (!project(input, sites, count, memory, work, out, alleles, err)) return false;
  if (out.cap != topology_network_cap::none) return true;
  if (floor < out.observed.size() - 1) {
    out.complete = true;
    return true;
  }
  const auto unseen = floor - (out.observed.size() - 1);
  if (unseen > limits.unseen || unseen > topology_network_arity) {
    out.cap = topology_network_cap::unseen;
    return true;
  }
  out.unseen = size_t(unseen);
  catalogue_search search{out, alleles, limits, memory, work, err};
  if (!search.run()) return false;
  out.complete = out.cap == topology_network_cap::none;
  return true;
}

bool check_topology_wide_bridges(const topology_wide_catalogue& out, topology_reprice_scope scope,
                                 uint64_t score, memory_budget& memory, topology_bound_meter& work,
                                 topology_wide_bridge_result& result, error& err) noexcept {
  result = {};
  if (!out.complete || score < out.floor || score - out.floor > 1) return true;
  if (out.names_to_row.empty())
    return fail(err, errc::invalid_graph, 0, "invalid wide bridge scope");
  const auto leaves = out.names_to_row.size() - 1;
  if (!validate_cuts(scope.required, scope.required_count, leaves, work, err) ||
      !validate_cuts(scope.forbidden, scope.forbidden_count, leaves, work, err)) return false;
  const auto words = words_for(out.names_to_row.size());
  const bool repeat = score != out.floor;
  const uint64_t* pivot = nullptr;
  size_t choices[2]{absent, absent};
  uint8_t sides[maximum_observed]{};
  for (size_t i = 0; i < scope.required_count; ++i) {
    if (!work.take(out.names_to_row.size() + out.observed.size())) return false;
    const auto* cut = scope.required + i * words;
    for (size_t j = 0; j < out.observed.size(); ++j) sides[j] = 0;
    for (size_t name = 0; name < out.names_to_row.size(); ++name)
      sides[out.names_to_row[name]] |= uint8_t(bit(cut, name) ? 1 : 2);
    size_t crossed{}, shared[2]{};
    for (size_t j = 0; j < out.observed.size(); ++j)
      if (sides[j] == 3) {
        if (crossed < 2) shared[crossed] = j;
        ++crossed;
      }
    // One zero component may straddle a required edge. A single extra
    // occurrence can split at most one other straddling genotype.
    if (crossed > size_t(repeat) + 1) {
      result.excluded = true;
      return true;
    }
    if (repeat && crossed == 2) {
      if (!pivot) {
        pivot = cut;
        choices[0] = shared[0];
        choices[1] = shared[1];
      } else {
        for (auto& choice : choices)
          if (choice != shared[0] && choice != shared[1]) choice = absent;
        if (earlier_cut(cut, pivot, words)) pivot = cut;
      }
    }
  }
  // Without a forced repeat, the distinct near-floor class remains open.
  if (repeat && !pivot) return true;
  bridge_graph graph{out, scope, memory, work, err};
  for (const auto& support : out.supports) {
    bool blocked{};
    if (!repeat) {
      ++result.exact_graphs;
      if (!graph.blocks(support, absent, nullptr, blocked)) return false;
      if (!blocked) return true;
    } else {
      for (const auto cloned : choices) {
        if (cloned == absent) continue;
        ++result.repeated_graphs;
        if (!graph.blocks(support, cloned, pivot, blocked)) return false;
        if (!blocked) return true;
      }
    }
  }
  result.excluded = true;
  return true;
}

} // namespace matsen::topology_certify_detail
