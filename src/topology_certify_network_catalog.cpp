#include "topology_certify_network_catalog.hpp"

#include <ogi/hash.hpp>

namespace matsen::topology_network_detail {
namespace {

bool locate(const buffer<uint64_t>& rows, uint64_t genome, size_t& index,
            topology_bound_meter& work) noexcept {
  size_t lo{}, hi = rows.size();
  while (lo < hi) {
    if (!work.take()) return false;
    const auto mid = lo + (hi - lo) / 2;
    if (rows[mid] < genome) lo = mid + 1;
    else hi = mid;
  }
  index = lo < rows.size() && rows[lo] == genome ? lo : absent;
  return true;
}

struct catalog_slot {
  uint64_t genome{};
  size_t index{absent};
};

class vertex_catalog {
  const topology_counted_block& block_;
  topology_bound_meter& work_;
  error& err_;
  topology_network_limits limits_;
  size_t width_, unseen_, components_, all_{}, words_{};
  uint8_t states_[topology_block_sites_max]{};
  buffer<catalog_slot> table_;
  buffer<catalog_vertex> vertices_;
  buffer<uint32_t> neighbors_;
  buffer<uint64_t> ports_, frontier_, omitted_;
  buffer<uint8_t> contact_bound_;
  catalog_summary& report_;
  visit_catalog_case visit_;
  void* context_;
  topology_network_case choice_{};
  size_t selected_[topology_network_arity]{};
  bool retained_{};

  bool locate_latent(uint64_t row, size_t& position) noexcept {
    const auto mask = table_.size() - 1;
    position = size_t(ogi::hash<uint64_t>{}(row)) & mask;
    while (true) {
      if (!work_.take()) return false;
      const auto& slot = table_[position];
      if (slot.index == absent || slot.genome == row) return true;
      position = (position + 1) & mask;
    }
  }

  bool rebuild_index(size_t slots) noexcept {
    // The catalog owns the input rows independently of the lookup table.
    // Retire the old index before growing and recover its entries in order.
    table_ = buffer<catalog_slot>{memory_, true};
    if (!work_.take(slots) || !table_.resize(slots, err_)) return false;
    for (size_t i = 0; i < vertices_.size(); ++i) {
      const auto row = vertices_[i].genome;
      size_t entry{};
      if (!locate_latent(row, entry)) return false;
      table_[entry] = {row, i};
    }
    return true;
  }

  bool insert(uint64_t row) noexcept {
    size_t index{}, slot{};
    if (!locate(block_.rows, row, index, work_)) return false;
    if (index != absent) return true;
    if (!locate_latent(row, slot)) return false;
    if (table_[slot].index != absent) return true;
    if (vertices_.size() == limits_.vertices) {
      report_.cap = topology_network_cap::vertices;
      return true;
    }
    if (vertices_.size() == table_.size() / 2 &&
        (!rebuild_index(table_.size() * 2) || !locate_latent(row, slot))) return false;
    const auto rank = vertices_.size();
    if (!push(vertices_, {row, 0, 0, 0}, work_, err_)) return false;
    table_[slot] = {row, rank};
    report_.vertices = vertices_.size();
    return true;
  }

  struct edit_axis {
    uint64_t delta[4]{};
    uint8_t cost[4]{}, count{};
  };

  bool expand_pair(const edit_axis* changes, size_t count, size_t at,
                   uint64_t row, unsigned spare) noexcept {
    if (!work_.take()) return false;
    if (at == count) return insert(row);
    const auto& axis = changes[at];
    for (size_t i = 0; i < axis.count && report_.cap == topology_network_cap::none; ++i)
      if (axis.cost[i] <= spare &&
          !expand_pair(changes, count, at + 1, row ^ axis.delta[i], spare - axis.cost[i])) return false;
    return true;
  }

  bool add_pair(uint64_t a, uint64_t b, unsigned spare) noexcept {
    edit_axis changes[topology_block_sites_max]{};
    size_t count{};
    for (size_t i = 0; i < width_; ++i) {
      if (!work_.take()) return false;
      const auto shift = 2 * i;
      const auto first = unsigned((a >> shift) & 3), second = unsigned((b >> shift) & 3);
      if (first == second && spare < 2) continue;
      auto& axis = changes[count++];
      for (unsigned base = 0; base < 4; ++base) {
        if (!(states_[i] & (1 << base))) continue;
        const unsigned cost = first == second ? (base == first ? 0 : 2) :
                              (base == first || base == second ? 0 : 1);
        if (cost > spare) continue;
        axis.delta[axis.count] = uint64_t(first ^ base) << shift;
        axis.cost[axis.count++] = uint8_t(cost);
      }
    }
    return expand_pair(changes, count, 0, a, spare);
  }

  template<class Operation>
  bool each_neighbor(uint64_t row, Operation operation) noexcept {
    for (size_t i = 0; i < width_ && report_.cap == topology_network_cap::none; ++i) {
      const auto shift = 2 * i;
      const auto original = unsigned((row >> shift) & 3);
      auto possible = unsigned(states_[i]) & ~(1U << original);
      while (possible && report_.cap == topology_network_cap::none) {
        if (!work_.take()) return false;
        const auto base = unsigned(__builtin_ctz(possible));
        possible &= possible - 1;
        if (!operation(row ^ (uint64_t(base ^ original) << shift))) return false;
      }
    }
    return true;
  }

  bool collect(const topology_network_family* halo) noexcept {
    if (!rebuild_index(16)) return false;
    for (const auto row : block_.rows) {
      if (!work_.take(width_)) return false;
      for (size_t i = 0; i < width_; ++i) states_[i] |= uint8_t(1 << ((row >> (2 * i)) & 3));
    }

    // At the intrinsic floor an optimal unit tree admits a spanning forest
    // of the observed one-step graph. After contraction every unseen row is
    // on a path between distinct observed components of length <= unseen+1.
    const auto total = block_.rows.size();
    if (components_ > 1) {
      for (size_t i = 0; i < total && report_.cap == topology_network_cap::none; ++i) {
        for (size_t j = i + 1; j < total && report_.cap == topology_network_cap::none; ++j) {
          if (!work_.take()) return false;
          if (block_.row_components[i] == block_.row_components[j]) continue;
          const auto a = block_.rows[i], b = block_.rows[j];
          const auto distance = hamming(a, b);
          if (distance <= unseen_ + 1 &&
              !add_pair(a, b, unsigned(unseen_ + 1 - distance))) return false;
        }
      }
    }
    if (!halo) return true;
    // At plus one, equal-cost insertion of the observed forest can make
    // a single latent vertex a leaf. It can be restored by adjoining a
    // unit neighbor to an intrinsic-floor attaining set.
    const auto add = [&](uint64_t row) noexcept { return insert(row); };
    for (const auto row : block_.rows) {
      if (report_.cap != topology_network_cap::none) break;
      if (!each_neighbor(row, add)) return false;
    }
    for (const auto& initial : halo->cases) {
      if (report_.cap != topology_network_cap::none) break;
      for (size_t i = 0; i < initial.count; ++i)
        if (!each_neighbor(initial.genomes[i], add)) return false;
    }
    return true;
  }

  bool build_graph() noexcept {
    words_ = words_for(vertices_.size());
    if (!work_.take(components_ * words_) || !ports_.resize(components_ * words_, err_)) return false;
    for (size_t i = 0; i < vertices_.size(); ++i) {
      if (!work_.take()) return false;
      auto& vertex = vertices_[i];
      vertex.first = neighbors_.size();
      if (!each_neighbor(vertex.genome, [&](uint64_t row) noexcept {
            size_t index{};
            if (!locate(block_.rows, row, index, work_)) return false;
            if (index != absent) {
              vertex.contacts |= uint64_t{1} << block_.row_components[index];
              return true;
            }
            if (!locate_latent(row, index)) return false;
            const auto target = table_[index].index;
            return target == absent || push(neighbors_, uint32_t(target), work_, err_);
          })) return false;
      vertex.count = neighbors_.size() - vertex.first;
      for (auto mask = vertex.contacts; mask; mask &= mask - 1) {
        if (!work_.take()) return false;
        set(ports_.data() + size_t(__builtin_ctzll(mask)) * words_, i);
      }
    }
    return true;
  }

  bool contact_cover() noexcept {
    bool found[1U << maximum_components]{};
    buffer<uint16_t> contacts{memory_, true};
    for (const auto& vertex : vertices_) {
      if (!work_.take()) return false;
      if (vertex.contacts && !found[vertex.contacts]) {
        found[vertex.contacts] = true;
        if (!push(contacts, uint16_t(vertex.contacts), work_, err_)) return false;
      }
    }
    if (!work_.take(all_ + 1) || !contact_bound_.resize(all_ + 1, err_)) return false;
    const auto infinity = uint8_t(components_ + 1);
    for (size_t missing = 1; missing <= all_; ++missing) {
      if (!work_.take(contacts.size() + 1)) return false;
      const auto first = missing & (size_t{0} - missing);
      auto best = infinity;
      for (const auto contact : contacts) {
        if (!(first & contact)) continue;
        const auto lower = uint8_t(1 + contact_bound_[missing & ~size_t(contact)]);
        if (lower < best) best = lower;
      }
      contact_bound_[missing] = best;
    }
    return true;
  }

  bool emit() noexcept {
    if (choice_.count != unseen_)
      return fail(err_, errc::invalid_graph, choice_.count, "connector graph attains below the checked floor");
    for (size_t i = 0; i < choice_.count; ++i) choice_.genomes[i] = vertices_[selected_[i]].genome;
    for (size_t i = 1; i < choice_.count; ++i) {
      auto j = i;
      const auto genome = choice_.genomes[j];
      while (j && genome < choice_.genomes[j - 1]) {
        choice_.genomes[j] = choice_.genomes[j - 1];
        --j;
      }
      choice_.genomes[j] = genome;
    }
    return visit_(context_, choice_, retained_);
  }

  bool enumerate(size_t depth, uint64_t reached, bool allow_larger) noexcept {
    if (!work_.take(words_ + 1)) return false;
    if (report_.prefixes == limits_.prefixes) {
      report_.cap = topology_network_cap::prefixes;
      return true;
    }
    ++report_.prefixes;
    const auto remaining = unseen_ - depth;
    const auto missing = all_ ^ reached;
    if (!missing && (!allow_larger || !remaining)) {
      choice_.count = depth;
      return emit();
    }
    if (!remaining || contact_bound_[missing] > remaining) return true;
    auto* frontier = frontier_.data() + depth * words_;
    auto* omitted = omitted_.data() + depth * words_;
    auto* next_frontier = frontier + words_;
    auto* next_omitted = omitted + words_;
    for (size_t word = 0; word < words_ && report_.cap == topology_network_cap::none && !retained_; ++word) {
      while (frontier[word] && report_.cap == topology_network_cap::none && !retained_) {
        if (!work_.take()) return false;
        const auto vertex = word * 64 + size_t(__builtin_ctzll(frontier[word]));
        clear(frontier, vertex);
        const auto& data = vertices_[vertex];
        const auto reached_next = reached | data.contacts;
        if (contact_bound_[all_ ^ reached_next] >= remaining) continue;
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
        selected_[depth] = vertex;
        for (size_t i = 0; i <= depth; ++i) clear(next_frontier, selected_[i]);
        for (size_t i = 0; i < words_; ++i) next_frontier[i] &= ~next_omitted[i];
        if (!enumerate(depth + 1, reached_next, allow_larger)) return false;
        // A connected set has a unique first available vertex at each
        // prefix. Later siblings cannot reintroduce an earlier choice.
        set(omitted, vertex);
      }
    }
    return true;
  }

  memory_budget& memory_;

 public:
  vertex_catalog(const topology_counted_block& block, size_t width, size_t unseen,
                 topology_network_limits limits, memory_budget& memory, topology_bound_meter& work,
                 catalog_summary& report, visit_catalog_case visit, void* context, error& err) noexcept
      : block_{block}, work_{work}, err_{err}, limits_{limits}, width_{width}, unseen_{unseen},
        components_{size_t(block.components)}, table_{memory, true}, vertices_{memory, true},
        neighbors_{memory, true}, ports_{memory, true}, frontier_{memory, true},
        omitted_{memory, true}, contact_bound_{memory, true}, report_{report},
        visit_{visit}, context_{context}, memory_{memory} {}

  bool capped() noexcept {
    if (unseen_ > limits_.unseen || unseen_ > topology_network_arity) {
      report_.cap = topology_network_cap::unseen;
      return true;
    }
    if (components_ > limits_.components) {
      report_.cap = topology_network_cap::components;
      return true;
    }
    return false;
  }

  bool decide(bool& found) noexcept {
    found = false;
    if (capped()) return true;
    if (components_ > maximum_decision_components) {
      report_.cap = topology_network_cap::components;
      return true;
    }
    if (components_ == 1) {
      if (unseen_) return fail(err_, errc::invalid_graph, unseen_, "connected projection attains below its floor");
      found = true;
      return true;
    }
    if (!collect(nullptr)) return false;
    if (report_.cap != topology_network_cap::none || vertices_.empty()) return true;
    if (!build_graph()) return false;
    return decide_connector_graph(vertices_.data(), vertices_.size(), neighbors_.data(),
                                  components_, unseen_, memory_, work_, found, err_);
  }

  bool run(const topology_network_family* halo = nullptr) noexcept {
    if (capped()) return true;
    if (components_ == 1 && !halo) {
      if (unseen_) return fail(err_, errc::invalid_graph, unseen_, "connected projection attains below its floor");
      return emit();
    }
    if (!collect(halo)) return false;
    if (report_.cap != topology_network_cap::none || vertices_.empty()) return true;
    all_ = (size_t{1} << components_) - 1;
    if (!build_graph() || !contact_cover()) return false;
    if (words_ > SIZE_MAX / (unseen_ + 1))
      return fail(err_, errc::overflow, words_, "connector prefix storage overflows");
    const auto storage = words_ * (unseen_ + 1);
    if (!work_.take(storage) || !frontier_.resize(storage, err_) || !omitted_.resize(storage, err_)) return false;
    size_t root{}, least = absent;
    for (size_t i = 0; i < components_; ++i) {
      if (!work_.take(words_)) return false;
      size_t count{};
      for (size_t j = 0; j < words_; ++j) count += size_t(__builtin_popcountll(ports_[i * words_ + j]));
      if (count < least) { root = i; least = count; }
    }
    if (!least) return true;
    for (size_t i = 0; i < words_; ++i) frontier_[i] = ports_[root * words_ + i];
    return enumerate(0, uint64_t{1} << root, halo != nullptr);
  }
  bool retained() const noexcept { return retained_; }
};

} // namespace

bool visit_catalog(const topology_counted_block& block, size_t width, size_t unseen,
                   topology_network_limits limits, const topology_network_family* halo,
                   memory_budget& memory, topology_bound_meter& work, catalog_summary& summary,
                   visit_catalog_case visit, void* context, bool& retained, error& err) noexcept {
  vertex_catalog catalog{block, width, unseen, limits, memory, work, summary, visit, context, err};
  const auto okay = catalog.run(halo);
  retained = catalog.retained();
  return okay;
}

bool decide_catalog(const topology_counted_block& block, size_t width, size_t unseen,
                    topology_network_limits limits, memory_budget& memory, topology_bound_meter& work,
                    catalog_summary& summary, bool& found, error& err) noexcept {
  vertex_catalog catalog{block, width, unseen, limits, memory, work, summary, nullptr, nullptr, err};
  return catalog.decide(found);
}

} // namespace matsen::topology_network_detail
