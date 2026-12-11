#include "topology_certify_network_catalog.hpp"

namespace matsen::topology_network_detail {
namespace {

constexpr auto no_vertex = UINT32_MAX;
constexpr size_t component_limit = 8;

struct bucket_link { uint32_t next{no_vertex}, previous{no_vertex}; };

// Each tentative minimum lives in exactly one bucket. The only possible
// edge costs are zero for an observed component and one for a latent row.
struct distance_queue {
  uint32_t heads[topology_network_arity + 1]{};
  bucket_link* links{};
  uint8_t* costs{};
  unsigned outside{};

  distance_queue(bucket_link* storage, uint8_t* labels, unsigned sentinel) noexcept
    : links{storage}, costs{labels}, outside{sentinel} {
    for (auto& head : heads) head = no_vertex;
  }

  void insert(uint32_t vertex, unsigned score) noexcept {
    auto& head = heads[score];
    links[vertex] = {head, no_vertex};
    if (head != no_vertex) links[head].previous = vertex;
    head = vertex;
  }

  void erase(uint32_t vertex, unsigned score) noexcept {
    const auto link = links[vertex];
    if (link.previous == no_vertex) heads[score] = link.next;
    else links[link.previous].next = link.next;
    if (link.next != no_vertex) links[link.next].previous = link.previous;
  }

  void decrease(uint32_t vertex, unsigned score) noexcept {
    const unsigned original = costs[vertex];
    if (score >= original) return;
    if (original != outside) erase(vertex, original);
    costs[vertex] = uint8_t(score);
    insert(vertex, score);
  }
};

struct terminal_edges {
  size_t offsets[component_limit + 1]{};
  buffer<uint32_t> neighbors;
  explicit terminal_edges(memory_budget& m) noexcept : neighbors{m, true} {}

  bool prepare(const catalog_vertex* vertices, size_t count, size_t components,
               topology_bound_meter& work, error& err) noexcept {
    const auto mask = (uint64_t{1} << components) - 1;
    for (size_t i = 0; i < count; ++i) {
      const auto contacts = vertices[i].contacts;
      if (!work.take(1 + unsigned(__builtin_popcountll(contacts)))) return false;
      if (contacts & ~mask)
        return fail(err, errc::invalid_graph, i, "connector graph has a foreign observed component");
      for (auto bits = contacts; bits; bits &= bits - 1)
        ++offsets[unsigned(__builtin_ctzll(bits)) + 1];
    }
    size_t positions[component_limit]{};
    for (size_t j = 0; j < components; ++j) {
      positions[j] = offsets[j];
      if (offsets[j + 1] > SIZE_MAX - offsets[j])
        return fail(err, errc::resource_limit, j, "terminal connector adjacency exceeds capacity");
      offsets[j + 1] += offsets[j];
    }
    if (!work.take(offsets[components]) || !neighbors.resize(offsets[components], err)) return false;
    for (size_t i = 0; i < count; ++i) {
      const auto contacts = vertices[i].contacts;
      if (!work.take(1 + unsigned(__builtin_popcountll(contacts)))) return false;
      for (auto bits = contacts; bits; bits &= bits - 1) {
        const auto group = unsigned(__builtin_ctzll(bits));
        neighbors[positions[group]++] = uint32_t(i + components);
      }
    }
    return true;
  }
};

bool close_distances(const catalog_vertex* vertices, size_t count, const uint32_t* adjacency,
                     const terminal_edges& terminals, size_t components, unsigned unseen,
                     uint8_t* costs, bucket_link* links, topology_bound_meter& work, error& err) noexcept {
  const auto outside = unseen + 1;
  const auto size = count + components;
  distance_queue queue{links, costs, outside};
  if (!work.take(size)) return false;
  for (size_t i = 0; i < size; ++i)
    if (costs[i] != outside) queue.insert(uint32_t(i), costs[i]);
  for (unsigned score = 0; score <= unseen; ++score) {
    if (!work.take()) return false;
    while (queue.heads[score] != no_vertex) {
      const auto at = queue.heads[score];
      queue.erase(at, score);
      if (at < components) {
        if (score == unseen) continue;
        const auto first = terminals.offsets[at], last = terminals.offsets[at + 1];
        if (!work.take(1 + (last - first))) return false;
        for (auto i = first; i < last; ++i) queue.decrease(terminals.neighbors[i], score + 1);
        continue;
      }
      const auto& vertex = vertices[at - components];
      if (!work.take(1 + unsigned(__builtin_popcountll(vertex.contacts)))) return false;
      for (auto mask = vertex.contacts; mask; mask &= mask - 1)
        queue.decrease(uint32_t(__builtin_ctzll(mask)), score);
      if (score == unseen) continue;
      if ((vertex.count && !adjacency) || vertex.first > SIZE_MAX - vertex.count)
        return fail(err, errc::invalid_graph, at, "invalid latent connector adjacency");
      if (!work.take(vertex.count)) return false;
      for (size_t i = 0; i < vertex.count; ++i) {
        const auto latent = size_t(adjacency[vertex.first + i]);
        if (latent >= count)
          return fail(err, errc::invalid_graph, latent, "foreign latent connector neighbor");
        queue.decrease(uint32_t(components + latent), score + 1);
      }
    }
  }
  return true;
}

} // namespace

bool decide_connector_graph(const catalog_vertex* vertices, size_t count, const uint32_t* neighbors,
                            size_t components, size_t unseen, memory_budget& memory,
                            topology_bound_meter& work, bool& found, error& err) noexcept {
  found = false;
  if ((!vertices && count) || !components || unseen > topology_network_arity)
    return fail(err, errc::malformed, components, "invalid connector decision graph");
  if (components > component_limit || count > UINT32_MAX - components)
    return fail(err, errc::resource_limit, components, "connector decision exceeds its dimensions");
  if (!work.take()) return false;
  if (components == 1) {
    found = true;
    return true;
  }
  if (!count || !unseen) return true;
  const auto size = count + components;
  const auto states = size_t{1} << components;
  uint64_t extent{};
  if (!checked_mul(size, states, extent) || extent > SIZE_MAX)
    return fail(err, errc::resource_limit, size, "connector decision profiles exceed capacity");
  terminal_edges terminals{memory};
  buffer<uint8_t> profiles{memory, true};
  buffer<bucket_link> links{memory, true};
  if (!work.take(extent) || !profiles.resize(size_t(extent), err) ||
      !work.take(size) || !links.resize(size, err) ||
      !terminals.prepare(vertices, count, components, work, err))
    return false;
  const auto outside = unsigned(unseen + 1);
  for (size_t mask = 1; mask < states; ++mask) {
    auto* row = profiles.data() + mask * size;
    if (!work.take(size)) return false;
    for (size_t at = 0; at < size; ++at) row[at] = uint8_t(outside);
    const auto first = mask & (~mask + 1);
    if (first == mask) {
      row[unsigned(__builtin_ctzll(mask))] = 0;
    } else {
      for (auto left = (mask - 1) & mask; left; left = (left - 1) & mask) {
        if (!(left & first)) continue;
        if (!work.take(size)) return false;
        const auto* a = profiles.data() + left * size;
        const auto* b = profiles.data() + (mask ^ left) * size;
        for (size_t at = 0; at < size; ++at) {
          if (a[at] == outside || b[at] == outside) continue;
          // Both partial trees include the meeting vertex. Joining them
          // pays that vertex only once.
          const auto value = unsigned(a[at]) + unsigned(b[at]) - unsigned(at >= components);
          if (value < row[at]) row[at] = uint8_t(value);
        }
      }
    }
    if (!close_distances(vertices, count, neighbors, terminals, components, unsigned(unseen), row,
                         links.data(), work, err))
      return false;
  }
  found = profiles[(states - 1) * size] != outside;
  return true;
}

} // namespace matsen::topology_network_detail
