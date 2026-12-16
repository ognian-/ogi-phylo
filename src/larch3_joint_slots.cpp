#include "larch3_joint_slots.hpp"

#include "larch3_joint_profile.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3 {
namespace {

// Children of a TREE vertex partition its named leaves. Store a block by
// the rank of its first leaf, leaving all other indices zero. The same
// indexing works over all grandchildren because they too are disjoint.
struct literal {
  graph input;
  buffer<uint64_t> names;
  uint64_t partition[64]{}, options[64]{};
  uint64_t top{};

  explicit literal(memory_budget& m) noexcept : names{m, true} {}

  uint64_t child(const node& n, uint64_t i) const noexcept {
    return input.edges[input.outgoing[n.outgoing_begin + i]].child;
  }

  bool read(const char* path, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
    if (!path || !*path) return fail(err, errc::invalid_graph, 0, "missing joint slot literal");
    if (!load_joint_graph(path, input, memory, work, err) ||
        !topology_intake::collect_leaves(input, true, names, work, err)) return false;
    if (names.size() > 64)
      return fail(err, errc::unsupported, names.size(), "joint slots support at most 64 named tips");
    if (!topology_intake::check_routes(input, memory, work, nullptr, nullptr, err)) return false;
    top = child(input.nodes[input.root], 0);
    const auto& parent = input.nodes[top];
    if (!parent.outgoing_count)
      return fail(err, errc::unsupported, top, "joint slots require an internal top parent");

    buffer<uint64_t> covers{memory, true};
    if (!work.take(input.nodes.size()) || !covers.resize(input.nodes.size(), err)) return false;
    for (size_t i = 0; i < names.size(); ++i) covers[names[i]] = uint64_t{1} << i;
    for (size_t i = input.topological.size(); i; --i) {
      const auto id = input.topological[i - 1];
      const auto& n = input.nodes[id];
      if (!work.take(1 + n.outgoing_count)) return false;
      if (!n.outgoing_count) continue;
      uint64_t mask{};
      for (uint64_t j = 0; j < n.outgoing_count; ++j) mask |= covers[child(n, j)];
      covers[id] = mask;
    }
    for (uint64_t i = 0; i < parent.outgoing_count; ++i) {
      const auto id = child(parent, i);
      const auto& n = input.nodes[id];
      if (!work.take(1 + n.outgoing_count)) return false;
      partition[__builtin_ctzll(covers[id])] = covers[id];
      for (uint64_t j = 0; j < n.outgoing_count; ++j) {
        const auto mask = covers[child(n, j)];
        options[__builtin_ctzll(mask)] = mask;
      }
    }
    return true;
  }
};

bool subtract(const literal& donor, const literal& prior, topology_bound_meter& work,
              uint64_t& changed) noexcept {
  if (!work.take(donor.names.size())) return false;
  for (size_t i = 0; i < donor.names.size(); ++i)
    if (donor.partition[i] != prior.partition[i]) return true;

  // Physical parent equality includes the complete internal genome. The
  // two handles belong to different stores. Compare their sparse entries.
  const auto left = donor.input.nodes[donor.top].genome;
  const auto right = prior.input.nodes[prior.top].genome;
  if (left.count != right.count) return true;
  if (!work.take(64)) return false;
  auto a = donor.input.genome_storage.begin(left);
  auto b = prior.input.genome_storage.begin(right);
  for (uint64_t i = 0; i < left.count; ++i) {
    if (!work.take(64)) return false;
    genome_entry x{}, y{};
    if (!donor.input.genome_storage.next(a, x) || !prior.input.genome_storage.next(b, y) ||
        x.position != y.position || x.base != y.base) return true;
  }

  // Rights are structural. A matching child partition under any matching
  // parent suffices, even if different slots came from different literals.
  if (!work.take(2 * donor.names.size())) return false;
  for (auto bits = changed; bits; bits &= bits - 1) {
    const auto i = __builtin_ctzll(bits);
    auto mask = donor.partition[i];
    for (; mask; mask &= mask - 1) {
      const auto j = __builtin_ctzll(mask);
      if (donor.options[j] != prior.options[j]) break;
    }
    if (!mask) changed &= ~(uint64_t{1} << i);
  }
  return true;
}

bool observe(const char* source, const char* const* donors, size_t count, memory_budget& memory,
             topology_bound_meter& work, uint64_t& signal, error& err) noexcept {
  if (!count || !donors)
    return fail(err, errc::invalid_graph, 0, "joint slots require a new donor");
  literal donor{memory};
  if (!donor.read(donors[count - 1], memory, work, err)) return false;
  if (!work.take(donor.names.size() + 3)) return false;
  uint64_t changed{}, hash{14695981039346656037ULL};
  const auto mix = [&](uint64_t value) { hash = (hash ^ value) * 1099511628211ULL; };
  mix(donor.names.size());
  mix(donor.input.nodes[donor.top].outgoing_count);
  for (size_t i = 0; i < donor.names.size(); ++i) {
    const auto mask = donor.partition[i];
    if (!mask) continue;
    mix(mask);
    // Single tips and anchor pairs have no alternate proper splits.
    if (__builtin_popcountll(mask) >= 3) changed |= uint64_t{1} << i;
  }
  for (size_t i = 0; i < count; ++i) {
    literal prior{memory};
    if (!prior.read(i ? donors[i - 1] : source, memory, work, err) ||
        !topology_intake::same_observations(donor.input, donor.names, prior.input, prior.names, work, err) ||
        !subtract(donor, prior, work, changed)) return false;
  }
  if (!work.take(0)) return false;
  mix(changed);
  signal = hash;
  return true;
}
} // namespace

bool joint_slots(const char* source, const char* const* donors, size_t count, memory_budget& memory,
                 topology_bound_meter& work, uint64_t& signal, error& err) noexcept {
  err = {};
  signal = 0;
  if (observe(source, donors, count, memory, work, signal, err)) return true;
  if (err.code == errc::resource_limit && work.take(0))
    work.stop = topology_bound_stop::memory_limit;
  if (work.stop != topology_bound_stop::none && err.code == errc::none)
    return fail(err, errc::resource_limit, work.used, "joint slot meter stopped");
  return false;
}

} // namespace matsen::larch3
