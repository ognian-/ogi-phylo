#include "topology_certify_network_catalog.hpp"

namespace matsen {
namespace {

using namespace topology_network_detail;

bool valid_limits(topology_network_limits limits, error& err) noexcept {
  return (limits.components <= maximum_components && limits.unseen <= topology_network_arity &&
          limits.vertices < UINT32_MAX && limits.vertices <= SIZE_MAX / 4) ||
         fail(err, errc::invalid_graph, 0, "connector family limits exceed the packed domain");
}

bool valid_projection(const topology_counted_block& block, size_t width, uint64_t floor,
                      topology_bound_meter& work, error& err) noexcept {
  const size_t count = block.rows.size();
  if (!width || width > topology_block_sites_max || !count || block.names_to_row.empty() ||
      block.row_components.size() != count || !block.components || block.components > count ||
      floor < block.lower || floor < count - 1)
    return fail(err, errc::invalid_graph, 0, "invalid completed connector projection");
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if ((i && block.rows[i - 1] >= block.rows[i]) || block.row_components[i] >= block.components ||
        (width < topology_block_sites_max && block.rows[i] >> (2 * width)))
      return fail(err, errc::invalid_graph, i, "unordered or invalid connector projection");
  }
  for (const auto label : block.names_to_row) {
    if (!work.take()) return false;
    if (label >= count) return fail(err, errc::invalid_graph, label, "foreign projected named rank");
  }
  return true;
}

bool pin(const buffer<uint64_t>& input, ogi::sha256_digest& digest,
         topology_bound_meter& work, error& err) noexcept {
  uint64_t bytes{};
  if (!checked_mul(input.size(), sizeof(uint64_t), bytes) || bytes > SIZE_MAX)
    return fail(err, errc::overflow, input.size(), "connector proof pin extent overflows");
  if (!work.take(bytes)) return false;
  return ogi::sha256({reinterpret_cast<const uint8_t*>(input.data()), size_t(bytes)}, digest) ||
         fail(err, errc::invalid_graph, input.size(), "could not hash connector proof projection");
}

bool same_pin(const ogi::sha256_digest& a, const ogi::sha256_digest& b) noexcept {
  for (size_t i = 0; i < sizeof(a.bytes); ++i) if (a.bytes[i] != b.bytes[i]) return false;
  return true;
}

bool check_pin(const topology_counted_block& block, size_t width, const topology_network_family& family,
               topology_bound_meter& work, error& err) noexcept {
  if (width != family.width || family.names != block.names_to_row.size() ||
      family.mask_words != words_for(family.names))
    return fail(err, errc::invalid_graph, width, "connector family belongs to a different projection");
  ogi::sha256_digest rows{}, names{};
  if (!pin(block.rows, rows, work, err) || !pin(block.names_to_row, names, work, err)) return false;
  return (same_pin(rows, family.rows_pin) && same_pin(names, family.names_pin)) ||
         fail(err, errc::invalid_graph, width, "connector family has foreign named observations");
}

bool split_conflict(const uint64_t* a, const uint64_t* b, size_t words,
                    topology_bound_meter& work, bool& result) noexcept {
  bool both{}, one{}, two{};
  if (!work.take(words)) return false;
  for (size_t i = 0; i < words; ++i) {
    both |= bool(a[i] & b[i]);
    one |= bool(a[i] & ~b[i]);
    two |= bool(b[i] & ~a[i]);
  }
  // With the fixed reference outside both, the fourth intersection exists.
  result = both && one && two;
  return true;
}

bool same_split(const uint64_t* a, const uint64_t* b, size_t words,
                topology_bound_meter& work, bool& result) noexcept {
  if (!work.take(words)) return false;
  result = true;
  for (size_t i = 0; i < words; ++i) result &= a[i] == b[i];
  return true;
}

bool valid_scope(topology_network_scope scope, size_t names, topology_bound_meter& work,
                 error& err) noexcept {
  const size_t words = words_for(names);
  const auto validate = [&](const uint64_t* rows, size_t count) noexcept {
    if ((count && !rows) || count > SIZE_MAX / words)
      return fail(err, errc::invalid_graph, count, "named connector scopes overflow");
    for (size_t i = 0; i < count; ++i) {
      if (!work.take(words)) return false;
      const auto* side = rows + i * words;
      const auto keep = names % 64;
      size_t included{};
      for (size_t j = 0; j < words; ++j) included += size_t(__builtin_popcountll(side[j]));
      if (bit(side, names - 1) || (keep && side[words - 1] >> keep) || included < 2 || included >= names - 1)
        return fail(err, errc::invalid_graph, i, "connector cut is not an oriented nontrivial named split");
    }
    return true;
  };
  return validate(scope.required, scope.required_count) && validate(scope.forbidden, scope.forbidden_count);
}

struct dfs_state {
  size_t parent{absent}, entry{absent}, end{}, low{}, labels{};
};

struct dfs_frame { size_t vertex{}, neighbor{}; };
struct unit_edge { size_t first{}, second{}; };

enum class spanning_status : uint8_t { excluded, retained, capped };

class spanning_cuts {
 public:
  static constexpr size_t maximum_vertices = 16;

 private:
  static constexpr size_t maximum_edges = maximum_vertices * (maximum_vertices - 1) / 2;
  const topology_counted_block& block_;
  topology_bound_meter& work_;
  error& err_;
  buffer<uint64_t> labels_, covers_;
  buffer<size_t> forbidden_sizes_;
  size_t count_{}, named_words_{}, root_{};
  topology_network_scope scope_{};
  unit_edge edges_[maximum_edges]{};
  size_t edge_count_{}, visit_limit_{}, visited_{}, tested_{};
  size_t component_[maximum_vertices]{}, component_size_[maximum_vertices]{};
  uint64_t links_[maximum_vertices]{}, children_[maximum_vertices]{};
  spanning_status status_{};

  const uint64_t* cover(size_t rank) const noexcept { return covers_.data() + rank * named_words_; }

  size_t representative(size_t vertex) const noexcept {
    while (component_[vertex] != vertex) vertex = component_[vertex];
    return vertex;
  }

  bool forbidden(size_t vertex, bool& found) noexcept {
    found = false;
    const auto* side = cover(vertex);
    size_t names{};
    if (!work_.take(named_words_)) return false;
    for (size_t j = 0; j < named_words_; ++j) names += size_t(__builtin_popcountll(side[j]));
    // A trivial split cannot occur in the caller's validated scope.
    if (names < 2 || names >= block_.names_to_row.size() - 1) return true;
    for (size_t ban = 0; ban < scope_.forbidden_count; ++ban) {
      if (!work_.take()) return false;
      if (forbidden_sizes_[ban] != names) continue;
      if (!same_split(side, scope_.forbidden + ban * named_words_, named_words_, work_, found)) return false;
      if (found) return true;
    }
    return true;
  }

  bool required(const uint64_t* side, bool& found) noexcept {
    size_t vertex = root_;
    for (;;) {
      size_t child = absent;
      bool partial_port{};
      for (auto ports = children_[vertex]; ports; ports &= ports - 1) {
        const auto rank = size_t(__builtin_ctzll(ports));
        const auto* port = cover(rank);
        bool overlap{}, outside_side{}, outside_port{};
        if (!work_.take(named_words_)) return false;
        for (size_t j = 0; j < named_words_; ++j) {
          overlap |= bool(side[j] & port[j]);
          outside_side |= bool(port[j] & ~side[j]);
          outside_port |= bool(side[j] & ~port[j]);
        }
        if (!outside_port) {
          if (!outside_side) { found = true; return true; }  // Positive edge.
          child = rank;
          break;
        }
        partial_port |= overlap && outside_side;
      }
      if (child != absent) { vertex = child; continue; }
      // The lowest containing junction can realize unions of whole outgoing
      // ports and local singleton names at zero cost. The incoming port
      // carries all names outside this vertex, including the reference.
      found = !partial_port;
      return true;
    }
  }

  bool test_tree() noexcept {
    ++tested_;
    size_t order[maximum_vertices]{root_}, parent[maximum_vertices]{}, discovered = 1;
    uint64_t seen = uint64_t{1} << root_;
    if (!work_.take(count_ * named_words_ + count_)) return false;
    for (size_t i = 0; i < covers_.size(); ++i) covers_[i] = labels_[i];
    for (size_t i = 0; i < count_; ++i) children_[i] = 0;
    for (size_t i = 0; i < discovered; ++i) {
      const auto at = order[i];
      for (auto pending = links_[at] & ~seen; pending; pending &= pending - 1) {
        if (!work_.take()) return false;
        const auto next = size_t(__builtin_ctzll(pending));
        order[discovered++] = next;
        parent[next] = at;
        const auto bit = uint64_t{1} << next;
        seen |= bit;
        children_[at] |= bit;
      }
    }
    for (size_t i = discovered; i-- > 1;) {
      const auto vertex = order[i];
      auto* above = covers_.data() + parent[vertex] * named_words_;
      const auto* below = cover(vertex);
      if (!work_.take(named_words_)) return false;
      for (size_t j = 0; j < named_words_; ++j) above[j] |= below[j];
      bool forbidden_edge{};
      if (!forbidden(vertex, forbidden_edge)) return false;
      if (forbidden_edge) return true;
    }
    for (size_t cut = 0; cut < scope_.required_count; ++cut) {
      bool found{};
      if (!required(scope_.required + cut * named_words_, found)) return false;
      if (!found) return true;
    }
    status_ = spanning_status::retained;
    return true;
  }

  bool search(size_t edge, size_t pending) noexcept {
    if (visited_ == visit_limit_) { status_ = spanning_status::capped; return true; }
    ++visited_;
    if (!work_.take()) return false;
    if (!pending) return test_tree();
    if (edge_count_ - edge < pending) return true;
    const auto vertices = edges_[edge];
    auto first = representative(vertices.first), second = representative(vertices.second);
    if (first != second) {
      if (component_size_[first] < component_size_[second]) { const auto tmp = first; first = second; second = tmp; }
      component_[second] = first;
      component_size_[first] += component_size_[second];
      links_[vertices.first] |= uint64_t{1} << vertices.second;
      links_[vertices.second] |= uint64_t{1} << vertices.first;
      if (!search(edge + 1, pending - 1)) return false;
      if (status_ != spanning_status::excluded) return true;
      links_[vertices.first] &= ~(uint64_t{1} << vertices.second);
      links_[vertices.second] &= ~(uint64_t{1} << vertices.first);
      component_[second] = second;
      component_size_[first] -= component_size_[second];
    }
    return search(edge + 1, pending);
  }

 public:
  spanning_cuts(const topology_counted_block& block, memory_budget& memory,
                topology_bound_meter& work, error& err) noexcept
      : block_{block}, work_{work}, err_{err}, labels_{memory, true}, covers_{memory, true},
        forbidden_sizes_{memory, true} {}

  bool run(const uint64_t* adjacency, size_t count, topology_network_scope scope, size_t visits,
           spanning_status& status, size_t& tested) noexcept {
    tested = 0;
    status = spanning_status::capped;
    if (!count || count > maximum_vertices || !visits) return true;
    count_ = count;
    const auto names = block_.names_to_row.size();
    root_ = size_t(block_.names_to_row[names - 1]);
    named_words_ = words_for(names);
    scope_ = scope;
    visited_ = tested_ = edge_count_ = 0;
    visit_limit_ = visits;
    status_ = spanning_status::excluded;
    if (named_words_ > SIZE_MAX / count_)
      return fail(err_, errc::overflow, names, "spanning cut mask extent overflows");
    const auto extent = named_words_ * count_;
    labels_.clear();
    if (!work_.take(extent) || !labels_.resize(extent, err_) ||
        !work_.take(extent) || !covers_.resize(extent, err_) ||
        !work_.take(scope_.forbidden_count) || !forbidden_sizes_.resize(scope_.forbidden_count, err_)) return false;
    if (!work_.take(names)) return false;
    for (size_t name = 0; name + 1 < names; ++name)
      set(labels_.data() + block_.names_to_row[name] * named_words_, name);
    for (size_t ban = 0; ban < scope_.forbidden_count; ++ban) {
      size_t included{};
      if (!work_.take(named_words_)) return false;
      const auto* cut = scope_.forbidden + ban * named_words_;
      for (size_t j = 0; j < named_words_; ++j) included += size_t(__builtin_popcountll(cut[j]));
      forbidden_sizes_[ban] = included;
    }
    for (size_t rank = 0; rank < count_; ++rank) {
      if (!work_.take()) return false;
      component_[rank] = rank;
      component_size_[rank] = 1;
      links_[rank] = 0;
      for (auto peers = adjacency[rank] >> (rank + 1); peers; peers &= peers - 1) {
        if (!work_.take()) return false;
        edges_[edge_count_++] = {rank, rank + 1 + size_t(__builtin_ctzll(peers))};
      }
    }
    if (!search(0, count_ - 1)) return false;
    status = status_;
    tested = tested_;
    return true;
  }
};

class physical_graph {
  const topology_counted_block& block_;
  topology_bound_meter& work_;
  error& err_;
  size_t words_{}, count_{}, named_, repeat_{absent};
  buffer<uint64_t> rows_, adjacency_;
  buffer<unit_edge> observed_edges_;
  buffer<dfs_state> visits_;
  buffer<dfs_frame> stack_;
  buffer<uint8_t> region_, seen_;
  buffer<size_t> queue_;
  size_t unknown_[topology_network_arity + 1]{}, unknown_count_{};
  bool observed_ready_{};

  const uint64_t* links(size_t rank) const noexcept { return adjacency_.data() + rank * words_; }
  size_t twin() const noexcept { return count_ - 1; }

  void connect(size_t a, size_t b) noexcept {
    set(adjacency_.data() + a * words_, b);
    set(adjacency_.data() + b * words_, a);
  }

  bool next_neighbor(dfs_frame& frame, size_t& next) noexcept {
    next = absent;
    if (frame.neighbor == count_) return true;
    const auto* row = links(frame.vertex);
    auto word = frame.neighbor / 64;
    if (!work_.take()) return false;
    auto left = row[word] & (~uint64_t{0} << (frame.neighbor % 64));
    while (!left && ++word < words_) {
      if (!work_.take()) return false;
      left = row[word];
    }
    if (!left) {
      frame.neighbor = count_;
      return true;
    }
    next = 64 * word + size_t(__builtin_ctzll(left));
    frame.neighbor = next + 1;
    return true;
  }

  bool in_subtree(size_t child, size_t vertex) const noexcept {
    return visits_[child].entry <= visits_[vertex].entry && visits_[vertex].entry < visits_[child].end;
  }

  bool save_bridge(size_t child, buffer<uint64_t>& masks) noexcept {
    const auto inside = visits_[child].labels;
    if (inside < 2 || named_ - inside < 2) return true;
    // The identical label can be attached at either occurrence. A bridge
    // separating those copies doesn't define a mandatory named split.
    if (repeat_ != absent && in_subtree(child, repeat_) != in_subtree(child, twin())) return true;
    const auto words = words_for(named_);
    const auto offset = masks.size();
    if (words > SIZE_MAX - offset)
      return fail(err_, errc::overflow, offset, "projected bridge mask storage overflows");
    const auto next = offset + words;
    if (next > masks.capacity()) {
      auto capacity = masks.capacity();
      capacity = capacity <= SIZE_MAX / 2 && 2 * capacity > next ? 2 * capacity : next;
      if (!work_.take(offset) || !masks.reserve(capacity, err_)) return false;
    }
    if (!work_.take(words + named_) || !masks.resize(next, err_)) return false;
    auto* out = masks.data() + offset;
    const auto reference_inside = in_subtree(child, size_t(block_.names_to_row[named_ - 1]));
    for (size_t rank = 0; rank + 1 < named_; ++rank)
      if (in_subtree(child, size_t(block_.names_to_row[rank])) != reference_inside) set(out, rank);
    return true;
  }

  bool connected(uint8_t region, bool& result) noexcept {
    result = false;
    if (!work_.take(count_)) return false;
    size_t available{}, first = absent;
    for (size_t i = 0; i < count_; ++i) {
      seen_[i] = 0;
      if (!(region_[i] & region)) continue;
      if (first == absent) first = i;
      ++available;
    }
    if (!available) return true;
    queue_.clear();
    if (!queue_.push(first, err_)) return false;
    seen_[first] = 1;
    for (size_t head = 0; head < queue_.size(); ++head) {
      if (!work_.take(words_)) return false;
      const auto* row = links(queue_[head]);
      for (size_t word = 0; word < words_; ++word) {
        for (auto mask = row[word]; mask; mask &= mask - 1) {
          if (!work_.take()) return false;
          const auto v = word * 64 + size_t(__builtin_ctzll(mask));
          if (seen_[v] || !(region_[v] & region)) continue;
          seen_[v] = 1;
          if (!queue_.push(v, err_)) return false;
        }
      }
    }
    result = queue_.size() == available;
    return true;
  }

  bool cross_edge(bool& result) noexcept {
    result = false;
    for (size_t i = 0; i < count_; ++i) {
      if (!work_.take()) return false;
      if (region_[i] != 1) continue;
      if (!work_.take(words_)) return false;
      const auto* row = links(i);
      for (size_t word = 0; word < words_; ++word) {
        for (auto mask = row[word]; mask; mask &= mask - 1) {
          if (!work_.take()) return false;
          const auto j = word * 64 + size_t(__builtin_ctzll(mask));
          if (region_[j] == 2) { result = true; return true; }
        }
      }
    }
    return true;
  }

  bool assignments(size_t junction, bool& possible) noexcept {
    const auto before = junction == absent ? uint8_t{0} : region_[junction];
    const auto states = size_t{1} << unknown_count_;
    for (size_t assign = 0; assign < states; ++assign) {
      if (!work_.take(unknown_count_ + 1)) return false;
      for (size_t i = 0; i < unknown_count_; ++i) {
        const auto vertex = unknown_[i];
        if (vertex != junction) region_[vertex] = (assign & (size_t{1} << i)) ? 1 : 2;
      }
      if (junction != absent) region_[junction] = 3;
      bool left{}, right{}, shared{};
      if (!connected(1, left) || (left && !connected(2, right))) return false;
      if (!left || !right) continue;
      if (junction != absent) shared = true;
      else if (!cross_edge(shared)) return false;
      if (shared) {
        if (junction != absent) region_[junction] = before;
        possible = true;
        return true;
      }
    }
    if (junction != absent) region_[junction] = before;
    return true;
  }

  bool one_cut(const uint64_t* side, size_t left_attachment, size_t right_attachment, bool& possible) noexcept {
    if (!work_.take(count_ + named_)) return false;
    for (auto& vertex : region_) vertex = 0;
    for (size_t name = 0; name < named_; ++name) {
      const auto left = bit(side, name);
      auto row = size_t(block_.names_to_row[name]);
      if (row == repeat_) row = left ? left_attachment : right_attachment;
      region_[row] |= left ? uint8_t{1} : uint8_t{2};
    }
    size_t junction = absent;
    unknown_count_ = 0;
    for (size_t row = 0; row < count_; ++row) {
      if (region_[row] == 3) {
        if (junction != absent) return true;
        junction = row;
      } else if (!region_[row]) {
        if (unknown_count_ == topology_network_arity + 1)
          return fail(err_, errc::invalid_graph, row, "named connector graph lost its attachments");
        unknown_[unknown_count_++] = row;
      }
    }
    if (junction != absent) return assignments(junction, possible);
    if (!assignments(absent, possible)) return false;
    // A zero-cost cut can share a vertex whose names fall on one side,
    // both sides or neither. Try every possible junction.
    for (size_t i = 0; i < count_ && !possible; ++i)
      if (!assignments(i, possible)) return false;
    return true;
  }

 public:
  physical_graph(const topology_counted_block& block, memory_budget& memory,
                 topology_bound_meter& work, error& err) noexcept
      : block_{block}, work_{work}, err_{err}, named_{block.names_to_row.size()}, rows_{memory, true},
        adjacency_{memory, true}, observed_edges_{memory, true}, visits_{memory, true},
        stack_{memory, true}, region_{memory, true}, seen_{memory, true}, queue_{memory, true} {}

  bool build(const topology_network_case& row, size_t repeat = absent) noexcept {
    repeat_ = repeat;
    if (row.count > topology_network_arity || block_.rows.size() > SIZE_MAX - row.count - 1)
      return fail(err_, errc::invalid_graph, row.count, "invalid connector graph size");
    const auto distinct = block_.rows.size() + row.count;
    if (repeat != absent && repeat >= distinct)
      return fail(err_, errc::invalid_graph, repeat, "foreign repeated genotype");
    count_ = distinct + (repeat != absent ? 1 : 0);
    words_ = words_for(count_);
    if (count_ > SIZE_MAX / words_)
      return fail(err_, errc::overflow, count_, "connector graph matrix overflows");
    const auto entries = count_ * words_;
    adjacency_.clear();
    if (!work_.take(count_) || !rows_.resize(count_, err_) || !work_.take(entries) ||
        !adjacency_.resize(entries, err_)) return false;
    for (size_t i = 0; i < block_.rows.size(); ++i) rows_[i] = block_.rows[i];
    for (size_t i = 0; i < row.count; ++i) rows_[block_.rows.size() + i] = row.genomes[i];
    if (repeat != absent) rows_[twin()] = rows_[repeat];
    if (!observed_ready_) {
      observed_edges_.clear();
      for (size_t i = 0; i < block_.rows.size(); ++i) {
        if (!work_.take(i + 1)) return false;
        for (size_t j = 0; j < i; ++j)
          if (hamming(rows_[i], rows_[j]) == 1 && !push(observed_edges_, {i, j}, work_, err_)) return false;
      }
      observed_ready_ = true;
    }
    if (!work_.take(observed_edges_.size())) return false;
    for (const auto& edge : observed_edges_) connect(edge.first, edge.second);
    for (size_t i = block_.rows.size(); i < count_; ++i) {
      if (!work_.take(i + 1)) return false;
      for (size_t j = 0; j < i; ++j)
        if (hamming(rows_[i], rows_[j]) == 1) connect(i, j);
    }
    return true;
  }

  bool bridge_masks(buffer<uint64_t>& masks, bool& connected) noexcept {
    connected = false;
    visits_.clear();
    stack_.clear();
    if (!work_.take(count_ + named_) || !visits_.resize(count_, err_) || !stack_.reserve(count_, err_)) return false;
    for (const auto label : block_.names_to_row) ++visits_[label].labels;
    visits_[0].entry = 0;
    size_t entered = 1;
    if (!stack_.push({0, 0}, err_)) return false;
    while (!stack_.empty()) {
      if (!work_.take()) return false;
      auto& frame = stack_[stack_.size() - 1];
      auto& state = visits_[frame.vertex];
      size_t peer{};
      if (!next_neighbor(frame, peer)) return false;
      if (peer == absent) {
        state.end = entered;
        if (state.parent != absent) {
          auto& parent = visits_[state.parent];
          if (state.low < parent.low) parent.low = state.low;
          parent.labels += state.labels;
        }
        stack_.pop();
        continue;
      }
      if (peer == state.parent) continue;
      auto& next = visits_[peer];
      if (next.entry == absent) {
        next.parent = frame.vertex;
        next.entry = next.low = entered++;
        if (!stack_.push({peer, 0}, err_)) return false;
      } else if (next.entry < state.low) {
        state.low = next.entry;
      }
    }
    if (entered != count_) return true;
    for (size_t child = 1; child < count_; ++child) {
      if (!work_.take()) return false;
      const auto& node = visits_[child];
      if (node.low > visits_[node.parent].entry && !save_bridge(child, masks)) return false;
    }
    connected = true;
    return true;
  }

  bool admits(const uint64_t* side, bool& possible) noexcept {
    possible = false;
    if (!work_.take(count_) || !region_.resize(count_, err_) || !seen_.resize(count_, err_) ||
        !queue_.reserve(count_, err_)) return false;
    if (repeat_ == absent || repeat_ >= block_.rows.size())
      return one_cut(side, repeat_, repeat_, possible);
    // Opposite sides may move their identically labelled observations
    // independently to either occurrence in a repeated-genotype graph.
    const size_t choices[]{repeat_, twin()};
    for (const auto left : choices)
      for (const auto right : choices) {
        if (!one_cut(side, left, right, possible)) return false;
        if (possible) return true;
      }
    return true;
  }

  bool coherent(spanning_cuts& checker, topology_network_scope scope, size_t visits,
                spanning_status& status, size_t& tested) noexcept {
    return checker.run(adjacency_.data(), count_, scope, visits, status, tested);
  }
};

bool reject_graph(physical_graph& graph, const uint64_t* masks, size_t bridges,
                  size_t words, topology_network_scope scope, topology_bound_meter& work,
                  bool& rejected) noexcept {
  rejected = false;
  for (size_t i = 0; i < bridges; ++i) {
    const auto* cut = masks + i * words;
    for (size_t j = 0; j < scope.forbidden_count; ++j) {
      if (!same_split(cut, scope.forbidden + j * words, words, work, rejected)) return false;
      if (rejected) return true;
    }
    for (size_t j = 0; j < scope.required_count; ++j) {
      if (!split_conflict(cut, scope.required + j * words, words, work, rejected)) return false;
      if (rejected) return true;
    }
  }
  for (size_t i = 0; i < scope.required_count; ++i) {
    bool possible{};
    if (!graph.admits(scope.required + i * words, possible)) return false;
    if (!possible) { rejected = true; return true; }
  }
  return true;
}

bool valid_case(const topology_network_family& family, const topology_network_case& row, error& err) noexcept {
  return (family.mask_words && row.count <= topology_network_arity && row.split_offset <= family.split_masks.size() &&
          row.split_count <= (family.split_masks.size() - row.split_offset) / family.mask_words) ||
         fail(err, errc::invalid_graph, row.split_offset, "connector family split span is invalid");
}

const uint64_t* case_masks(const topology_network_family& family, const topology_network_case& row) noexcept {
  return row.split_count ? family.split_masks.data() + row.split_offset : nullptr;
}

} // namespace

bool decide_topology_network_floor(const topology_counted_block& block, size_t width, uint64_t checked_floor,
                                    memory_budget& memory, topology_bound_meter& work,
                                    topology_network_decision& out, error& err, topology_network_limits limits) noexcept {
  out = {};
  if (!valid_limits(limits, err) || !valid_projection(block, width, checked_floor, work, err)) return false;
  const auto unseen = checked_floor - (block.rows.size() - 1);
  if (unseen > limits.unseen) {
    out.cap = topology_network_cap::unseen;
    return true;
  }
  catalog_summary summary{};
  bool found{};
  const bool finished = decide_catalog(block, width, size_t(unseen), limits, memory, work, summary, found, err);
  out.catalog_vertices = summary.vertices;
  out.cap = summary.cap;
  out.complete = finished && out.cap == topology_network_cap::none;
  out.excluded = out.complete && !found;
  return finished;
}

bool enumerate_topology_networks(const topology_counted_block& block, size_t width, uint64_t checked_floor,
                                 memory_budget& memory, topology_bound_meter& work,
                                 topology_network_family& out, error& err, topology_network_limits limits) noexcept {
  out.complete = false;
  out.floor = block.lower;
  out.cases.clear();
  out.split_masks.clear();
  out.cap = {};
  out.catalog_vertices = out.prefixes = 0;
  if (!valid_limits(limits, err) || !valid_projection(block, width, checked_floor, work, err)) return false;
  out.floor = checked_floor;
  out.width = width;
  out.names = block.names_to_row.size();
  out.mask_words = words_for(out.names);
  const auto unseen = checked_floor - (block.rows.size() - 1);
  if (unseen > limits.unseen) {
    out.cap = topology_network_cap::unseen;
    return true;
  }
  if (!pin(block.rows, out.rows_pin, work, err) || !pin(block.names_to_row, out.names_pin, work, err)) return false;
  physical_graph graph{block, memory, work, err};
  struct state {
    physical_graph& graph;
    topology_network_family& out;
    topology_bound_meter& work;
    error& err;
    size_t maximum;
  } context{graph, out, work, err, limits.cases};
  const auto collect = [](void* raw, const topology_network_case& choice, bool& stop) noexcept {
    auto& active = *static_cast<state*>(raw);
    auto& out = active.out;
    if (out.cases.size() >= active.maximum) {
      out.cap = topology_network_cap::cases;
      stop = true;
      return true;
    }
    auto row = choice;
    row.split_offset = out.split_masks.size();
    bool connected{};
    if (!active.graph.build(row) || !active.graph.bridge_masks(out.split_masks, connected)) return false;
    if (!connected)
      return fail(active.err, errc::invalid_graph, row.count, "contracted connector set failed physical graph reconstruction");
    row.split_count = (out.split_masks.size() - row.split_offset) / out.mask_words;
    return push(out.cases, row, active.work, active.err);
  };
  catalog_summary summary{};
  bool retained{};
  const bool finished = visit_catalog(block, width, size_t(unseen), limits, nullptr,
                                      memory, work, summary, collect, &context, retained, err);
  out.catalog_vertices = summary.vertices;
  out.prefixes = summary.prefixes;
  if (out.cap == topology_network_cap::none) out.cap = summary.cap;
  out.complete = finished && out.cap == topology_network_cap::none;
  return finished;
}

bool check_topology_network_scope(const topology_counted_block& block, size_t width,
                                  const topology_network_family& family, topology_network_scope scope,
                                  bool next_floor, memory_budget& memory, topology_bound_meter& work,
                                  topology_network_scope_report& out, error& err,
                                  topology_network_limits limits, topology_network_scope_check check) noexcept {
  out = {};
  out.lower = block.lower;
  out.cap = family.cap;
  if (!family.complete) return true;
  if (!valid_limits(limits, err) || !valid_projection(block, width, family.floor, work, err) ||
      !check_pin(block, width, family, work, err) ||
      !valid_scope(scope, block.names_to_row.size(), work, err)) return false;
  out.lower = family.floor;
  physical_graph graph{block, memory, work, err};
  spanning_cuts spanning{block, memory, work, err};
  const bool coherent = check == topology_network_scope_check::coherent &&
                        (scope.required_count > 1 || scope.forbidden_count);
  bool needed_spanning{};
  for (const auto& row : family.cases) {
    bool rejected{};
    if (!valid_case(family, row, err) || !graph.build(row) ||
        !reject_graph(graph, case_masks(family, row), row.split_count, family.mask_words, scope, work, rejected))
      return false;
    ++out.exact_tested;
    if (rejected) continue;
    if (coherent) {
      spanning_status status{};
      size_t tested{};
      if (!graph.coherent(spanning, scope, limits.spanning_visits, status, tested)) return false;
      if (tested > SIZE_MAX - out.spanning_tested)
        return fail(err, errc::overflow, tested, "spanning cut report overflows");
      out.spanning_tested += tested;
      if (status == spanning_status::excluded) { needed_spanning = true; continue; }
      if (status == spanning_status::capped) { ++out.spanning_capped; return true; }
      ++out.spanning_retained;
    }
    out.exact_complete = true;
    return true;
  }
  if (!checked_add(out.lower, 1, out.lower))
    return fail(err, errc::overflow, family.floor, "connector family exclusion overflows");
  out.exact_excluded = out.exact_complete = true;
  out.spanning_excluded = needed_spanning;
  if (!next_floor || needed_spanning) return true;

  // If a score at floor+1 repeats a genotype, identifying that pair saves
  // at least one unit. The resulting connected row set must already be in
  // the exact-floor family. Test all placements of the repeated occurrence.
  buffer<uint64_t> masks{memory, true};
  for (const auto& row : family.cases) {
    for (size_t repeated = 0; repeated < block.rows.size() + row.count; ++repeated) {
      bool connected{}, rejected{};
      masks.clear();
      if (!graph.build(row, repeated) || !graph.bridge_masks(masks, connected)) return false;
      if (!connected) continue;
      if (!reject_graph(graph, masks.data(), masks.size() / family.mask_words,
                        family.mask_words, scope, work, rejected)) return false;
      ++out.repeat_tested;
      if (!rejected) {
        out.next_complete = true;
        return true;
      }
    }
  }

  // Distinct row sets at the next score need a complete enlarged catalogue.
  struct state {
    physical_graph& graph;
    buffer<uint64_t>& masks;
    size_t words{};
    topology_network_scope scope;
    topology_bound_meter& work;
    topology_network_scope_report& out;
    size_t maximum;
    error& err;
  } context{graph, masks, family.mask_words, scope, work, out, limits.cases, err};
  const auto compare = [](void* raw, const topology_network_case& choice, bool& retained) noexcept {
    auto& c = *static_cast<state*>(raw);
    if (c.out.distinct_tested == c.maximum) {
      c.out.cap = topology_network_cap::cases;
      retained = true;
      return true;
    }
    c.masks.clear();
    bool connected{}, rejected{};
    if (!c.graph.build(choice) || !c.graph.bridge_masks(c.masks, connected)) return false;
    if (!connected)
      return fail(c.err, errc::invalid_graph, choice.count, "enlarged connector set failed reconstruction");
    if (!reject_graph(c.graph, c.masks.data(), c.masks.size() / c.words, c.words, c.scope, c.work, rejected))
      return false;
    ++c.out.distinct_tested;
    retained = !rejected;
    return true;
  };
  const auto unseen = out.lower - (block.rows.size() - 1);
  if (unseen > limits.unseen) {
    out.cap = topology_network_cap::unseen;
    return true;
  }
  catalog_summary summary{};
  bool retained{};
  if (!visit_catalog(block, width, size_t(unseen), limits, &family,
                      memory, work, summary, compare, &context, retained, err)) return false;
  if (out.cap == topology_network_cap::none) out.cap = summary.cap;
  if (out.cap != topology_network_cap::none) return true;
  out.next_complete = true;
  if (retained) return true;
  if (!checked_add(out.lower, 1, out.lower))
    return fail(err, errc::overflow, family.floor, "next connector family exclusion overflows");
  out.next_excluded = true;
  return true;
}

bool prove_topology_network_repeat_obligation(const topology_network_family& family,
                                              const uint64_t* other_labels, size_t other_names,
                                              size_t other_distinct, memory_budget& memory,
                                              topology_bound_meter& work, uint64_t& debit, error& err,
                                              const uint64_t* other_bridges, size_t other_bridge_count) noexcept {
  debit = 0;
  if (!family.complete || family.cases.empty()) return true;
  if (!other_labels || other_names != family.names || !other_distinct || other_distinct > other_names ||
      !family.mask_words || (other_bridge_count && !other_bridges) ||
      other_bridge_count > SIZE_MAX / family.mask_words)
    return fail(err, errc::invalid_graph, other_names, "foreign named ranks for a connector obligation");
  buffer<uint8_t> region{memory, true};
  if (!work.take(other_distinct) || !region.resize(other_distinct, err)) return false;
  uint64_t lowest = UINT64_MAX;
  for (const auto& row : family.cases) {
    if (!valid_case(family, row, err)) return false;
    uint64_t strongest{};
    const auto* cuts = case_masks(family, row);
    for (size_t split = 0; split < row.split_count; ++split) {
      if (!work.take(other_distinct + other_names)) return false;
      for (auto& marker : region) marker = 0;
      const auto* cut = cuts + split * family.mask_words;
      for (size_t name = 0; name < other_names; ++name) {
        const auto label = other_labels[name];
        if (label >= other_distinct) return fail(err, errc::invalid_graph, name, "foreign repeat genotype");
        region[label] |= bit(cut, name) ? uint8_t{1} : uint8_t{2};
      }
      uint64_t both{};
      for (const auto marker : region) both += marker == 3;
      // At most one connected genotype can carry a zero-cost named cut.
      auto required = both ? both - 1 : 0;
      for (size_t other = 0; !required && other < other_bridge_count; ++other) {
        bool incompatible{};
        if (!split_conflict(cut, other_bridges + other * family.mask_words,
                            family.mask_words, work, incompatible)) return false;
        required = incompatible ? 1 : 0;
      }
      if (required > strongest) strongest = required;
      if (strongest >= lowest) break;
    }
    if (!strongest) return true;
    if (strongest < lowest) lowest = strongest;
  }
  debit = lowest;
  return true;
}

bool compare_topology_network_families(const topology_counted_block& left, size_t left_width,
                                       const topology_network_family& a,
                                       const topology_counted_block& right, size_t right_width,
                                       const topology_network_family& b, memory_budget& memory,
                                       topology_bound_meter& work, bool& excluded, error& err) noexcept {
  excluded = false;
  if (!a.complete || !b.complete || a.cases.empty() || b.cases.empty()) return true;
  if (left.names_to_row.size() != right.names_to_row.size() ||
      !valid_projection(left, left_width, a.floor, work, err) ||
      !valid_projection(right, right_width, b.floor, work, err) ||
      !check_pin(left, left_width, a, work, err) || !check_pin(right, right_width, b, work, err))
    return err.code != errc::none || work.stop != topology_bound_stop::none ? false :
        fail(err, errc::invalid_graph, 0, "connector families differ on the named domain");
  physical_graph first{left, memory, work, err}, second{right, memory, work, err};
  const auto words = a.mask_words;
  for (const auto& x : a.cases) {
    if (!valid_case(a, x, err)) return false;
    const auto* first_masks = case_masks(a, x);
    bool first_built{};
    for (const auto& y : b.cases) {
      if (!work.take() || !valid_case(b, y, err)) return false;
      const auto* second_masks = case_masks(b, y);
      if (!x.split_count && !y.split_count) return true;
      bool separate{};
      for (size_t i = 0; i < x.split_count && !separate; ++i)
        for (size_t j = 0; j < y.split_count && !separate; ++j)
          if (!split_conflict(first_masks + i * words, second_masks + j * words, words, work, separate)) return false;
      if (separate) continue;

      bool admitted = true;
      if (x.split_count && !second.build(y)) return false;
      for (size_t i = 0; i < x.split_count && admitted; ++i)
        if (!second.admits(first_masks + i * words, admitted)) return false;
      if (!admitted) continue;
      if (y.split_count && !first_built) {
        if (!first.build(x)) return false;
        first_built = true;
      }
      for (size_t j = 0; j < y.split_count && admitted; ++j)
        if (!first.admits(second_masks + j * words, admitted)) return false;
      if (admitted) return true;
    }
  }
  excluded = true;
  return true;
}

} // namespace matsen
