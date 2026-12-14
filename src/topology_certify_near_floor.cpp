#include "topology_certify_near_floor.hpp"
#include "topology_certify_near_floor_basis.hpp"

#include "topology_certify_network_catalog.hpp"

namespace matsen {
namespace {

using namespace topology_network_detail;

// This is an admission ceiling for the occurrence graph, distinct from the
// size of the latent vertex pool used to generate its numeric support.
constexpr size_t maximum_vertices = 1024;

struct edge { size_t first{}, second{}; };
struct arc { size_t neighbor{}, edge_id{}, next{absent}; };
struct factor { size_t rows{}, count{}, tree_edges{}; };
struct dfs_row {
  size_t entered{}, low{}, parent_edge{absent}, next{absent};
};

class shape_visitor {
  const topology_counted_block& block_;
  memory_budget& memory_;
  const cut_basis_request* cuts_;
  topology_bound_meter& work_;
  topology_near_floor_report& report_;
  topology_near_floor_limits limits_;
  topology_near_floor_visit visit_;
  void* context_;
  error& err_;
  size_t size_{}, names_, words_, root_{}, first_clone_{absent}, second_clone_{absent};
  buffer<uint64_t> genomes_, groups_, sides_, free_;
  buffer<size_t> heads_, edge_stack_, bridge_component_, marks_;
  buffer<size_t> stack_, order_, parents_, picked_, forest_, cascade_, rows_;
  buffer<dfs_row> dfs_;
  buffer<edge> edges_;
  buffer<arc> arcs_;
  buffer<factor> factors_;
  buffer<uint8_t> selected_, tags_;

  bool add_edge(size_t first, size_t second) noexcept {
    const auto id = edges_.size(), next = arcs_.size();
    if (!push(edges_, {first, second}, work_, err_) ||
        !push(arcs_, {second, id, heads_[first]}, work_, err_) ||
        !push(arcs_, {first, id, heads_[second]}, work_, err_)) return false;
    heads_[first] = next;
    heads_[second] = next + 1;
    return true;
  }

  bool project_graph(const topology_network_case& row, size_t duplicate) noexcept {
    const auto observed = block_.rows.size(), distinct = observed + row.count;
    size_ = distinct + (duplicate != absent);
    if (!work_.take(4 * size_ + names_ + (size_ + 1) * words_) ||
        !genomes_.resize(size_, err_) || !heads_.resize(size_, err_) ||
        !groups_.resize(size_ * words_, err_) || !free_.resize(words_, err_)) return false;
    for (size_t i = 0; i < observed; ++i) genomes_[i] = block_.rows[i];
    for (size_t i = 0; i < row.count; ++i) genomes_[observed + i] = row.genomes[i];
    for (auto& mask : groups_) mask = 0;
    for (auto& mask : free_) mask = 0;
    first_clone_ = duplicate;
    second_clone_ = duplicate == absent ? absent : distinct;
    root_ = size_t(block_.names_to_row[names_ - 1]);
    size_t anchor = duplicate == root_ ? names_ - 1 : absent;
    for (size_t i = 0; i < names_; ++i) {
      const auto rank = size_t(block_.names_to_row[i]);
      if (rank == duplicate) {
        if (anchor == absent) anchor = i;
        if (i != anchor) { set(free_.data(), i); continue; }
      }
      set(groups_.data() + rank * words_, i);
    }
    if (duplicate != absent) genomes_[second_clone_] = genomes_[first_clone_];
    edges_.clear();
    arcs_.clear();
    for (auto& head : heads_) head = absent;
    for (size_t i = 0; i < size_; ++i) {
      if (!work_.take(i + 1)) return false;
      for (size_t j = 0; j < i; ++j)
        if (hamming(genomes_[i], genomes_[j]) == 1 && !add_edge(j, i)) return false;
    }
    return true;
  }

  size_t representative(size_t vertex) noexcept {
    while (forest_[vertex] != vertex) {
      if (!work_.take()) return absent;
      vertex = forest_[vertex];
    }
    return vertex;
  }

  bool record_factor() noexcept {
    if (bridge_component_.size() == 1) {
      if (report_.edge_sets == limits_.edge_sets) {
        report_.cap = topology_near_floor_cap::edge_sets;
        return true;
      }
      if (!limits_.factor_rows) {
        report_.cap = topology_near_floor_cap::factor_rows;
        return true;
      }
      ++report_.edge_sets;
      return push(factors_, {rows_.size(), 1, 1}, work_, err_) &&
             push(rows_, bridge_component_[0], work_, err_);
    }

    if (!work_.take(size_) || !marks_.resize(size_, err_) || !forest_.resize(size_, err_)) return false;
    for (auto& mark : marks_) mark = 0;
    size_t members{};
    for (const auto id : bridge_component_) {
      if (!work_.take()) return false;
      const auto [first, second] = edges_[id];
      if (!marks_[first]) { marks_[first] = 1; ++members; }
      if (!marks_[second]) { marks_[second] = 1; ++members; }
    }
    const auto k = members - 1, n = bridge_component_.size();
    if (!work_.take(k) || !picked_.resize(k, err_)) return false;
    for (size_t i = 0; i < k; ++i) picked_[i] = i;
    factor result{rows_.size(), 0, k};
    for (;;) {
      if (report_.edge_sets == limits_.edge_sets) {
        report_.cap = topology_near_floor_cap::edge_sets;
        return true;
      }
      ++report_.edge_sets;
      if (!work_.take(size_ + k)) return false;
      for (size_t i = 0; i < size_; ++i) forest_[i] = i;
      bool tree = true;
      for (const auto position : picked_) {
        const auto [first, second] = edges_[bridge_component_[position]];
        const auto a = representative(first), b = representative(second);
        if (a == absent || b == absent) return false;
        if (a == b) { tree = false; break; }
        forest_[a] = b;
      }
      if (tree) {
        if (result.count == limits_.factor_rows) {
          report_.cap = topology_near_floor_cap::factor_rows;
          return true;
        }
        ++result.count;
        for (const auto position : picked_)
          if (!push(rows_, bridge_component_[position], work_, err_)) return false;
      }
      auto i = k;
      while (i && picked_[i - 1] == n - k + i - 1) --i;
      if (!i) break;
      ++picked_[i - 1];
      while (i < k) { picked_[i] = picked_[i - 1] + 1; ++i; }
    }
    if (!result.count)
      return fail(err_, errc::invalid_graph, n, "connector factor has no spanning tree");
    return push(factors_, result, work_, err_);
  }

  bool partition_factors() noexcept {
    if (!work_.take(size_) || !dfs_.resize(size_, err_)) return false;
    for (auto& row : dfs_) row = {};
    factors_.clear();
    rows_.clear();
    stack_.clear();
    edge_stack_.clear();
    dfs_[root_] = {1, 1, absent, heads_[root_]};
    size_t entered = 1;
    if (!push(stack_, root_, work_, err_)) return false;
    while (!stack_.empty()) {
      if (!work_.take()) return false;
      const auto vertex = stack_[stack_.size() - 1];
      auto& current = dfs_[vertex];
      if (current.next != absent) {
        const auto [neighbor, edge_id, next] = arcs_[current.next];
        current.next = next;
        if (edge_id == current.parent_edge) continue;
        auto& pending = dfs_[neighbor];
        if (!pending.entered) {
          if (!push(edge_stack_, edge_id, work_, err_) || !push(stack_, neighbor, work_, err_)) return false;
          ++entered;
          pending = {entered, entered, edge_id, heads_[neighbor]};
        } else if (pending.entered < current.entered) {
          if (pending.entered < current.low) current.low = pending.entered;
          if (!push(edge_stack_, edge_id, work_, err_)) return false;
        }
        continue;
      }

      stack_.pop();
      if (stack_.empty()) break;
      auto& parent = dfs_[stack_[stack_.size() - 1]];
      if (current.low < parent.low) parent.low = current.low;
      if (current.low < parent.entered) continue;
      bridge_component_.clear();
      bool closed = false;
      while (!edge_stack_.empty()) {
        const auto edge_id = edge_stack_[edge_stack_.size() - 1];
        edge_stack_.pop();
        if (!push(bridge_component_, edge_id, work_, err_)) return false;
        if (edge_id == current.parent_edge) { closed = true; break; }
      }
      if (!closed)
        return fail(err_, errc::invalid_graph, vertex, "connector factor has no closing edge");
      if (!record_factor()) return false;
      if (report_.cap != topology_near_floor_cap::none) return true;
    }
    return (entered == size_ && edge_stack_.empty()) ||
           fail(err_, errc::invalid_graph, entered, "connector support is disconnected");
  }

  bool emit(uint64_t score) noexcept {
    if (report_.shapes == limits_.shapes) {
      report_.cap = topology_near_floor_cap::shapes;
      return true;
    }
    ++report_.shapes;
    if (!work_.take(4 * size_ + edges_.size() + arcs_.size() + 2 * size_ * words_) ||
        !parents_.resize(size_, err_) || !order_.resize(size_, err_) ||
        !sides_.resize(groups_.size(), err_) || !tags_.resize(size_, err_) ||
        !selected_.resize(edges_.size(), err_)) return false;
    for (auto& used : selected_) used = 0;
    size_t picked_edges{};
    for (size_t i = 0; i < factors_.size(); ++i) {
      const auto& factor = factors_[i];
      const auto row = factor.rows + cascade_[i] * factor.tree_edges;
      for (size_t j = 0; j < factor.tree_edges; ++j) selected_[rows_[row + j]] = 1;
      picked_edges += factor.tree_edges;
    }
    if (picked_edges != size_ - 1)
      return fail(err_, errc::invalid_graph, picked_edges, "connector factor product does not have tree size");
    for (auto& parent : parents_) parent = absent;
    for (auto& tag : tags_) tag = 0;
    for (size_t i = 0; i < groups_.size(); ++i) sides_[i] = groups_[i];
    if (first_clone_ != absent) {
      tags_[first_clone_] = 1;
      tags_[second_clone_] = 2;
    }
    size_t reached = 1;
    order_[0] = root_;
    for (size_t i = 0; i < reached; ++i) {
      const auto vertex = order_[i];
      for (auto at = heads_[vertex]; at != absent; at = arcs_[at].next) {
        const auto& neighbor = arcs_[at];
        if (!selected_[neighbor.edge_id] || neighbor.neighbor == parents_[vertex]) continue;
        if (neighbor.neighbor == root_ || parents_[neighbor.neighbor] != absent || reached == size_)
          return fail(err_, errc::invalid_graph, vertex, "connector factor product contains a cycle");
        parents_[neighbor.neighbor] = vertex;
        order_[reached++] = neighbor.neighbor;
      }
    }
    if (reached != size_)
      return fail(err_, errc::invalid_graph, reached, "connector factor product does not span");
    for (size_t i = size_; i > 1; --i) {
      const auto child = order_[i - 1], parent = parents_[child];
      for (size_t j = 0; j < words_; ++j) sides_[parent * words_ + j] |= sides_[child * words_ + j];
      tags_[parent] |= tags_[child];
    }
    const topology_near_floor_shape shape{
      score, size_, names_, words_, root_, first_clone_, second_clone_,
      genomes_.data(), parents_.data(), order_.data(), groups_.data(), sides_.data(), free_.data(), tags_.data(),
    };
    return visit_(context_, shape, report_.retained, err_);
  }

 public:
  shape_visitor(const topology_counted_block& block, memory_budget& memory, topology_bound_meter& work,
                topology_near_floor_report& report, topology_near_floor_limits limits,
                topology_near_floor_visit visit, void* context, error& err, const cut_basis_request* cuts) noexcept
      : block_{block}, memory_{memory}, cuts_{cuts}, work_{work}, report_{report}, limits_{limits},
        visit_{visit}, context_{context}, err_{err},
        names_{block.names_to_row.size()}, words_{words_for(names_)}, genomes_{memory, true},
        groups_{memory, true}, sides_{memory, true}, free_{memory, true}, heads_{memory, true},
        edge_stack_{memory, true}, bridge_component_{memory, true}, marks_{memory, true}, stack_{memory, true},
        order_{memory, true}, parents_{memory, true}, picked_{memory, true}, forest_{memory, true},
        cascade_{memory, true}, rows_{memory, true}, dfs_{memory, true}, edges_{memory, true},
        arcs_{memory, true}, factors_{memory, true}, selected_{memory, true}, tags_{memory, true} {}

  bool graph(const topology_network_case& row, uint64_t score, size_t duplicate = absent) noexcept {
    if (report_.families == limits_.families) {
      report_.cap = topology_near_floor_cap::families;
      return true;
    }
    ++report_.families;
    report_.repeated_families += duplicate != absent;
    if (!project_graph(row, duplicate)) return false;
    if (cuts_) {
      const occurrence_view view{genomes_.data(), groups_.data(), free_.data(), size_, words_,
                                 first_clone_, second_clone_};
      bool veto{};
      if (!veto_cut_basis(*cuts_, view, memory_, work_, report_, veto, err_)) return false;
      if (veto) return true;
    }
    if (!partition_factors()) return false;
    if (report_.cap != topology_near_floor_cap::none) return true;
    if (!work_.take(factors_.size()) || !cascade_.resize(factors_.size(), err_)) return false;
    for (auto& picked : cascade_) picked = 0;
    for (;;) {
      if (!emit(score)) return false;
      if (report_.cap != topology_near_floor_cap::none || report_.retained) return true;
      size_t i = 0;
      while (i < factors_.size() && ++cascade_[i] == factors_[i].count) cascade_[i++] = 0;
      if (i == factors_.size()) return true;
    }
  }
};

bool validate_projection(const topology_counted_block& block, size_t width, uint64_t floor,
                         topology_near_floor_limits limits, topology_bound_meter& work, error& err) noexcept {
  const auto count = block.rows.size();
  if (!width || width > topology_block_sites_max || !count || block.names_to_row.empty() ||
      block.row_components.size() != count || !block.components || block.components > count ||
      floor < block.lower || floor < count - 1 || limits.catalogue.components > maximum_components ||
      limits.catalogue.unseen > topology_network_arity || limits.catalogue.vertices >= UINT32_MAX ||
      limits.catalogue.vertices > SIZE_MAX / 4)
    return fail(err, errc::invalid_graph, width, "invalid completed near-floor connector projection or limits");
  if (!work.take(count + block.names_to_row.size())) return false;
  for (size_t i = 0; i < count; ++i)
    if ((i && block.rows[i - 1] >= block.rows[i]) || block.row_components[i] >= block.components ||
        (width < topology_block_sites_max && block.rows[i] >> (2 * width)))
      return fail(err, errc::invalid_graph, i, "unordered or invalid near-floor connector projection");
  for (const auto rank : block.names_to_row)
    if (rank >= count) return fail(err, errc::invalid_graph, rank, "foreign near-floor named rank");
  return true;
}

} // namespace

bool visit_topology_near_floor(const topology_counted_block& block, size_t width, uint64_t checked_floor,
                               uint64_t score, memory_budget& memory, topology_bound_meter& work,
                               topology_near_floor_report& report, topology_near_floor_visit visit,
                               void* context, error& err, topology_near_floor_limits limits) noexcept {
  return topology_network_detail::visit_filtered_near_floor(block, width, checked_floor, score, memory,
                                                            work, report, visit, context, err, limits, nullptr);
}

bool topology_network_detail::visit_filtered_near_floor(
    const topology_counted_block& block, size_t width, uint64_t checked_floor, uint64_t score,
    memory_budget& memory, topology_bound_meter& work, topology_near_floor_report& report,
    topology_near_floor_visit visit, void* context, error& err, topology_near_floor_limits limits,
    const cut_basis_request* cuts) noexcept {
  report = {};
  if (!visit || score < checked_floor)
    return fail(err, errc::invalid_graph, score, "invalid near-floor score or visitor");
  if (!validate_projection(block, width, checked_floor, limits, work, err)) return false;
  if (score - checked_floor > 1) { report.cap = topology_near_floor_cap::score_range; return true; }
  if (score >= limits.vertices || score >= maximum_vertices) {
    report.cap = topology_near_floor_cap::vertices;
    return true;
  }
  const auto unseen = size_t(checked_floor - (block.rows.size() - 1));
  if (unseen + (score != checked_floor) > limits.catalogue.unseen) {
    report.cap = topology_near_floor_cap::catalogue;
    report.catalogue_cap = topology_network_cap::unseen;
    return true;
  }

  const auto mask_words = words_for(block.names_to_row.size());
  if (mask_words > SIZE_MAX / (4 * (size_t(score) + 2)))
    return fail(err, errc::overflow, mask_words, "near-floor named masks overflow");
  topology_network_family archive{memory};
  struct collection {
    topology_network_family& archive;
    topology_bound_meter& work;
    size_t limit;
    error& err;
  } collect{archive, work, limits.catalogue.cases, err};
  const auto keep = [](void* raw, const topology_network_case& row, bool& retained) noexcept {
    auto& c = *static_cast<collection*>(raw);
    if (c.archive.cases.size() == c.limit) {
      c.archive.cap = topology_network_cap::cases;
      retained = true;
      return true;
    }
    return push(c.archive.cases, row, c.work, c.err);
  };
  catalog_summary summary{};
  bool stopped{};
  if (!visit_catalog(block, width, unseen, limits.catalogue, nullptr, memory, work,
                     summary, keep, &collect, stopped, err)) return false;
  report.catalogue_vertices = summary.vertices;
  report.prefixes = summary.prefixes;
  report.catalogue_cap = stopped ? archive.cap : summary.cap;
  if (report.catalogue_cap != topology_network_cap::none) {
    report.cap = topology_near_floor_cap::catalogue;
    return true;
  }

  shape_visitor shapes{block, memory, work, report, limits, visit, context, err, cuts};
  if (score == checked_floor) {
    report.catalogue_complete = true;
    for (const auto& row : archive.cases) {
      if (!shapes.graph(row, score)) return false;
      if (report.retained || report.cap != topology_near_floor_cap::none) return true;
    }
  } else {
    struct extension {
      shape_visitor& shapes;
      topology_near_floor_report& report;
      uint64_t score;
    } extra{shapes, report, score};
    const auto enlarged = [](void* raw, const topology_network_case& row, bool& retained) noexcept {
      auto& e = *static_cast<extension*>(raw);
      if (!e.shapes.graph(row, e.score)) return false;
      retained = e.report.retained || e.report.cap != topology_near_floor_cap::none;
      return true;
    };
    auto remaining = limits.catalogue;
    remaining.prefixes -= report.prefixes;
    summary = {};
    if (!visit_catalog(block, width, unseen + 1, remaining, &archive, memory, work, summary,
                       enlarged, &extra, stopped, err)) return false;
    if (summary.vertices > report.catalogue_vertices) report.catalogue_vertices = summary.vertices;
    report.prefixes += summary.prefixes;
    report.catalogue_cap = summary.cap;
    if (report.catalogue_cap != topology_network_cap::none) {
      report.cap = topology_near_floor_cap::catalogue;
      return true;
    }
    if (stopped) return true;
    report.catalogue_complete = true;
    for (const auto& row : archive.cases) {
      const auto distinct = block.rows.size() + row.count;
      if (distinct == 1) continue;  // A clone of the only genome has no unit edge.
      for (size_t duplicate = 0; duplicate < distinct; ++duplicate) {
        if (!shapes.graph(row, score, duplicate)) return false;
        if (report.retained || report.cap != topology_near_floor_cap::none) return true;
      }
    }
  }
  report.complete = true;
  return true;
}

} // namespace matsen
