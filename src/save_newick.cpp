#include <ogi_phylo/save_newick.hpp>
#include <ogi/io/prepared_output.hpp>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

namespace ogi_phylo {
namespace {
struct frame { uint64_t node{}, next_child{}; };

bool primary_name(const graph& g, uint64_t id, text_ref& name, error& err) noexcept {
  const auto& n = g.nodes[id];
  if (n.samples_begin > g.samples.size() || n.sample_count > g.samples.size() - n.samples_begin)
    return fail(err, errc::invalid_graph, id, "invalid Newick leaf sample range");
  name = n.compat_sample_present ? n.compat_sample :
    n.sample_count ? g.samples[n.samples_begin] : text_ref{};
  if (!name.size || name.offset > g.strings.size() || name.size > g.strings.size() - name.offset)
    return fail(err, errc::invalid_graph, id, "Newick output requires a nonempty primary leaf name");
  for (uint64_t i = 0; i < name.size; ++i) {
    const auto ch = g.strings[name.offset + i];
    if (ch < 0x20 || ch == 0x7f)
      return fail(err, errc::invalid_graph, id, "Newick primary leaf name contains a control byte");
  }
  return true;
}

bool preflight(const graph& g, const char* path, buffer<frame>& stack,
               memory_budget& memory, uint64_t initial_charge,
               newick_save_metrics& metrics, uint64_t& real_root, error& err) noexcept {
  if (!g.finalized || !path || !*path || g.nodes.size() < 2 || g.root >= g.nodes.size())
    return fail(err, errc::invalid_graph, 0, "Newick output requires a finalized TREE and a file path");
  const auto& ua = g.nodes[g.root];
  if (ua.kind != node_kind::ua || ua.incoming_count)
    return fail(err, errc::invalid_graph, g.root, "invalid Newick universal ancestor");
  if (ua.outgoing_count != 1 || g.edges.size() != g.nodes.size() - 1)
    return fail(err, errc::unsupported, g.root, "Newick output requires an explicit TREE, not a DAG");
  if (g.outgoing.size() != g.edges.size() || g.incoming.size() != g.edges.size())
    return fail(err, errc::invalid_graph, 0, "invalid Newick adjacency size");
  uint64_t outgoing{}, incoming{};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    if (n.outgoing_begin != outgoing || n.incoming_begin != incoming ||
        n.outgoing_count > g.edges.size() - outgoing || n.incoming_count > g.edges.size() - incoming)
      return fail(err, errc::invalid_graph, i, "invalid Newick adjacency range");
    outgoing += n.outgoing_count; incoming += n.incoming_count;
    if (i == g.root) continue;
    if (n.incoming_count != 1)
      return fail(err, errc::unsupported, i, "Newick output requires single-parent TREE nodes");
    if (n.kind != (n.outgoing_count ? node_kind::inner : node_kind::leaf))
      return fail(err, errc::invalid_graph, i, "Newick node kind disagrees with topology");
    if (!n.outgoing_count) {
      text_ref name{}; if (!primary_name(g, i, name, err)) return false;
    }
  }
  if (outgoing != g.edges.size() || incoming != g.edges.size())
    return fail(err, errc::invalid_graph, 0, "incomplete Newick adjacency coverage");
  // Contiguous ranges and one edge per ordered clade make outgoing edge IDs
  // unique without an O(N) bitmap. Each child's sole incoming entry must invert
  // that edge. The traversal below then proves reachability, including against
  // disconnected cycles in manually corrupted finalized metadata.
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      const auto id = g.outgoing[n.outgoing_begin + j];
      if (id >= g.edges.size()) return fail(err, errc::invalid_graph, i, "invalid Newick outgoing edge");
      const auto& e = g.edges[id];
      if (e.parent != i || e.child >= g.nodes.size() || e.child == i || e.child == g.root)
        return fail(err, errc::invalid_graph, id, "invalid Newick edge endpoints");
      if (e.clade != j)
        return fail(err, errc::unsupported, i, "Newick output requires one ordered TREE edge per clade");
      const auto& child = g.nodes[e.child];
      if (child.incoming_count != 1 || g.incoming[child.incoming_begin] != id)
        return fail(err, errc::invalid_graph, id, "Newick incoming adjacency does not invert edge");
    }
  }
  real_root = g.edges[g.outgoing[ua.outgoing_begin]].child;
  auto enter = [&](uint64_t id) noexcept {
    if (metrics.nodes == g.nodes.size() - 1)
      return fail(err, errc::invalid_graph, id, "Newick topology repeats a node or contains a cycle");
    if (!stack.push({id,0}, err)) return false;
    ++metrics.nodes;
    if (!g.nodes[id].outgoing_count) ++metrics.leaves;
    if (stack.size() > metrics.max_depth) metrics.max_depth = stack.size();
    metrics.stack_bytes = stack.capacity() * sizeof(frame);
    metrics.scratch_charge_bytes = memory.current() - initial_charge;
    return true;
  };
  if (!enter(real_root)) return false;
  while (!stack.empty()) {
    auto& top = stack[stack.size() - 1];
    const auto& n = g.nodes[top.node];
    if (top.next_child == n.outgoing_count) { stack.pop(); continue; }
    const auto child = g.edges[g.outgoing[n.outgoing_begin + top.next_child++]].child;
    if (!enter(child)) return false;
  }
  if (metrics.nodes != g.nodes.size() - 1)
    return fail(err, errc::invalid_graph, 0, "Newick TREE contains unreachable nodes");
  metrics.edges = metrics.nodes - 1;
  return true;
}

class writer {
  buffer<uint8_t> data_;
  ogi::io::prepared_output sink_{};
  error& err_;
  newick_save_metrics& metrics_;
  void synchronize() noexcept {
    const auto& actual=sink_.metrics();metrics_.encoded_bytes=actual.accepted_bytes;
    metrics_.bytes_written=actual.bytes_written;metrics_.write_calls=actual.write_calls;
  }
 public:
  writer(memory_budget& memory, error& err, newick_save_metrics& metrics) noexcept
    : data_{memory,true}, err_{err}, metrics_{metrics} {}
  ~writer() { if(sink_.owns_descriptor())(void)sink_.cancel();synchronize(); }
  bool open(const char* path, memory_budget& memory, uint64_t initial_charge) noexcept {
    if (!data_.resize(65536, err_)) return false;
    metrics_.buffer_bytes = data_.size();
    metrics_.scratch_charge_bytes = memory.current() - initial_charge;
    if(sink_.open_exclusive(path))return fail(err_, errc::io, 0, "cannot exclusively create Newick output");
    return !sink_.bind_buffer({data_.data(),data_.size()})||
      fail(err_,errc::invalid_graph,0,"Newick output buffer could not bind");
  }
  bool flush() noexcept {
    const auto problem=sink_.flush();synchronize();
    return !problem||fail(err_,errc::io,0,"Newick output write failed");
  }
  bool byte(uint8_t value) noexcept {
    return !sink_.byte(value)||fail(err_,errc::io,0,"Newick output write failed");
  }
  bool label(const graph& g, text_ref name) noexcept {
    if (!byte('\'')) return false;
    for (uint64_t i = 0; i < name.size; ++i) {
      const auto ch = g.strings[name.offset + i];
      if (!byte(ch) || (ch == '\'' && !byte(ch))) return false;
    }
    return byte('\'');
  }
  bool finish() noexcept {
    const auto problem=sink_.finish();synchronize();
    return !problem||fail(err_,errc::io,0,
      sink_.error_operation()==ogi::io::prepared_output_operation::close?
        "Newick output close failed":"Newick output write failed");
  }
};

bool save_tree(const graph& g, const char* path, memory_budget& memory,
               error& err, newick_save_metrics& metrics) noexcept {
  const auto initial_charge = memory.current();
  buffer<frame> stack{memory,true}; uint64_t real_root{};
  if (!preflight(g, path, stack, memory, initial_charge, metrics, real_root, err)) return false;
  writer out{memory,err,metrics};
  if (!out.open(path, memory, initial_charge) || !stack.push({real_root,0}, err)) return false;
  while (!stack.empty()) {
    auto& top = stack[stack.size() - 1];
    const auto& n = g.nodes[top.node];
    if (!n.outgoing_count) {
      text_ref name{};
      if (!primary_name(g, top.node, name, err) || !out.label(g, name)) return false;
      stack.pop(); continue;
    }
    if (!top.next_child && !out.byte('(')) return false;
    if (top.next_child == n.outgoing_count) {
      if (!out.byte(')')) return false;
      stack.pop(); continue;
    }
    if (top.next_child && !out.byte(',')) return false;
    const auto child = g.edges[g.outgoing[n.outgoing_begin + top.next_child++]].child;
    // The identical preflight traversal has already acquired this capacity.
    if (!stack.push({child,0}, err)) return false;
  }
  return out.byte(';') && out.byte('\n') && out.finish();
}
}  // namespace

bool save_newick(const graph& g, const char* path, memory_budget& memory,
                 error& err, newick_save_metrics& metrics) noexcept {
  metrics = {};
  const auto start = clock_ns(), allocations = memory.allocation_count(), copies = memory.tracked_copy_bytes();
  const auto saved = save_tree(g, path, memory, err, metrics);
  metrics.allocations = memory.allocation_count() - allocations;
  metrics.tracked_copy_bytes = memory.tracked_copy_bytes() - copies;
  metrics.total_ns = clock_ns() - start;
  return saved;
}
bool save_newick(const graph& g, const char* path, memory_budget& memory, error& err) noexcept {
  newick_save_metrics metrics{}; return save_newick(g, path, memory, err, metrics);
}

}  // namespace ogi_phylo
