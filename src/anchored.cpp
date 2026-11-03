#include <ogi_phylo/anchored.hpp>
#include <ogi/ranges.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none = __UINT64_MAX__;
struct timer {
  uint64_t& elapsed; uint64_t start{clock_ns()};
  ~timer() { elapsed += clock_ns() - start; }
};
bool sum(uint64_t& value, uint64_t amount, error& err) noexcept {
  return checked_add(value, amount, value) || fail(err, errc::overflow, 0, "anchored payload overflow");
}
text_ref primary(const graph& g, const node& n) noexcept {
  return n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
}
template<class Less> void sort_ids(uint64_t* values, size_t count, Less less) noexcept {
  auto sift = [&](size_t root, size_t end) {
    while (root < end / 2) {
      size_t child = root * 2 + 1;
      if (child + 1 < end && less(values[child], values[child+1])) ++child;
      if (!less(values[root], values[child])) break;
      const auto saved = values[root]; values[root] = values[child]; values[child] = saved;
      root = child;
    }
  };
  for (size_t i = count / 2; i-- > 0;) sift(i, count);
  for (size_t end = count; end > 1; --end) {
    const auto saved = values[0]; values[0] = values[end-1]; values[end-1] = saved;
    sift(0, end-1);
  }
}
int text_compare(const graph& g, text_ref a, text_ref b) noexcept {
  const auto count = a.size < b.size ? a.size : b.size;
  for (uint64_t i = 0; i < count; ++i) {
    const auto x = g.strings[a.offset + i], y = g.strings[b.offset + i];
    if (x != y) return x < y ? -1 : 1;
  }
  return a.size < b.size ? -1 : a.size > b.size ? 1 : 0;
}
bool same_text(const graph& a, text_ref x, const graph& b, text_ref y) noexcept {
  if (x.size != y.size) return false;
  for (uint64_t i = 0; i < x.size; ++i)
    if (a.strings[x.offset + i] != b.strings[y.offset + i]) return false;
  return true;
}
bool weight_equal(float a, float b) noexcept {
  uint32_t x{}, y{}; memcpy(&x, &a, sizeof(x)); memcpy(&y, &b, sizeof(y)); return x == y;
}
bool extraction_span(const void* p, uint64_t bytes, size_t alignment) noexcept {
  return p && reinterpret_cast<uintptr_t>(p)%alignment == 0 &&
    bytes <= __UINTPTR_MAX__-reinterpret_cast<uintptr_t>(p);
}
bool extraction_overlap(const void* a,uint64_t n,const void* b,uint64_t m) noexcept {
  const auto x = reinterpret_cast<uintptr_t>(a), y = reinterpret_cast<uintptr_t>(b);
  return n && m && (x <= y ? y-x < n : x-y < m);
}
bool copy_text(const graph& source, text_ref text, graph& output, uint64_t& at,
               text_ref& result, error& err) noexcept {
  if (at > output.strings.size() || text.size > output.strings.size() - at)
    return fail(err, errc::invalid_graph, at, "anchored text emission exceeds plan");
  result = {at, text.size};
  if (text.size) {
    const auto input = ogi::range{source.strings.iter_at(text.offset),
                                 source.strings.iter_at(text.offset + text.size)};
    ogi::copy(input, output.strings.iter_at(at));
    at += text.size;
  }
  return true;
}
bool plan_text(uint64_t& total, text_ref text, error& err) noexcept { return sum(total, text.size, err); }
bool payload_bytes(const graph_plan& p, uint64_t& total, error& err) noexcept {
  uint64_t amount{};
  const uint64_t counts[]{p.nodes,p.edges,p.mutations,p.alleles,p.strings,p.samples,p.annotations};
  const uint64_t widths[]{sizeof(node),sizeof(edge),sizeof(mutation),sizeof(int32_t),1,sizeof(text_ref),sizeof(text_ref)};
  for (size_t i = 0; i < 7; ++i)
    if (!checked_mul(counts[i], widths[i], amount) || !sum(total, amount, err)) return false;
  return true;
}
}  // namespace

struct anchored_source_impl {
  const graph& graph_source;
  uint64_t source_generation;
  buffer<uint64_t> preorder, ranks, sizes, leaves;
  anchored_source_metrics statistics{};
  bool okay{};
  anchored_source_impl(const graph& g, uint64_t generation, memory_budget& memory) noexcept
    : graph_source{g}, source_generation{generation}, preorder{memory}, ranks{memory}, sizes{memory}, leaves{memory} {}
};

anchored_source::~anchored_source() {
  if (impl_) { impl_->~anchored_source_impl(); memory_->deallocate(impl_); }
}
const graph* anchored_source::source() const noexcept { return impl_ && impl_->okay ? &impl_->graph_source : nullptr; }
uint64_t anchored_source::generation() const noexcept { return impl_ ? impl_->source_generation : 0; }
const anchored_source_metrics& anchored_source::metrics() const noexcept {
  static const anchored_source_metrics empty{}; return impl_ ? impl_->statistics : empty;
}
uint64_t anchored_source::preorder_node(uint64_t rank) const noexcept {
  return source() && rank < impl_->preorder.size() ? impl_->preorder[size_t(rank)] : none;
}
uint64_t anchored_source::preorder_rank(uint64_t id) const noexcept {
  return source() && id < impl_->ranks.size() ? impl_->ranks[size_t(id)] : none;
}
uint64_t anchored_source::subtree_nodes(uint64_t id) const noexcept {
  return source() && id < impl_->sizes.size() ? impl_->sizes[size_t(id)] : 0;
}
uint64_t anchored_source::subtree_leaves(uint64_t id) const noexcept {
  return source() && id < impl_->leaves.size() ? impl_->leaves[size_t(id)] : 0;
}

bool anchored_source::initialize(const graph& g, uint64_t generation, const load_options& options, error& err) noexcept {
  if (impl_ || !options.memory || !g.finalized || !g.memory || options.root_boundary.storage ||
      options.root_boundary.genome.id || options.root_boundary.genome.count ||
      !options.workers || options.workers > 256 || g.nodes.size() > options.max_nodes ||
      g.edges.size() > options.max_edges ||
      !g.nodes.size() || g.nodes.size() > __SIZE_MAX__ / sizeof(uint64_t) ||
      g.nodes.size() > uint64_t(__INT64_MAX__) || g.root >= g.nodes.size())
    return fail(err, errc::invalid_graph, 0, "anchored atlas needs an ordinary immutable source and fresh owner");
  const auto started = clock_ns();
  const auto validation_start = clock_ns();
  if (!validate_semantics(g, options, err)) return false;
  if (g.nodes[g.root].outgoing_count != 1 || g.edges.size() != g.nodes.size() - 1)
    return fail(err, errc::unsupported, g.root, "anchored atlas requires a single-root tree");
  buffer<uint64_t> leaf_ids{*options.memory, true};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    if (i != g.root && (n.incoming_count != 1 || (n.outgoing_count && n.outgoing_count < 2)))
      return fail(err, errc::unsupported, i, "anchored atlas requires no unary inner nodes");
    if (n.kind == node_kind::leaf) {
      if (!primary(g, n).size) return fail(err, errc::unsupported, i, "anchored leaves require explicit names");
      if (!leaf_ids.push(i, err)) return false;
    }
  }
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    uint32_t bits{}; memcpy(&bits, &g.edges[i].weight, sizeof(bits));
    if ((bits & 0x7f800000U) == 0x7f800000U)
      return fail(err, errc::invalid_graph, i, "anchored edges require finite weights");
  }
  sort_ids(leaf_ids.data(), leaf_ids.size(), [&](uint64_t a, uint64_t b) {
    return text_compare(g, primary(g, g.nodes[a]), primary(g, g.nodes[b])) < 0;
  });
  for (size_t i = 1; i < leaf_ids.size(); ++i)
    if (!text_compare(g, primary(g, g.nodes[leaf_ids[i-1]]), primary(g, g.nodes[leaf_ids[i]])))
      return fail(err, errc::unsupported, leaf_ids[i], "anchored source repeats a sample name");
  const auto validation_ns = clock_ns() - validation_start;
  const auto leaf_count = leaf_ids.size();
  leaf_ids = buffer<uint64_t>{*options.memory, true};
  memory_ = options.memory;
  void* allocation = memory_->allocate(sizeof(anchored_source_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) anchored_source_impl{g, generation, *memory_};
  auto& m = *impl_;
  {
    timer planning{m.statistics.plan_ns};
    const auto count = size_t(g.nodes.size());
    buffer<uint64_t> stack{*memory_, true};
    if (!m.preorder.reserve(count, err) || !m.ranks.resize(count, err) ||
        !m.sizes.resize(count, err) || !m.leaves.resize(count, err) || !stack.reserve(count, err)) return false;
    for (auto& rank : m.ranks) rank = none;
    if (!stack.push(g.root, err)) return false;
    while (stack.size()) {
      const auto id = stack[stack.size()-1]; stack.pop();
      if (id >= g.nodes.size() || m.ranks[size_t(id)] != none)
        return fail(err, errc::invalid_graph, id, "anchored preorder repeats an invalid node");
      m.ranks[size_t(id)] = m.preorder.size();
      if (!m.preorder.push(id, err)) return false;
      const auto& n = g.nodes[id];
      for (uint64_t k = n.outgoing_count; k-- > 0;)
        if (!stack.push(g.edges[g.outgoing[n.outgoing_begin+k]].child, err)) return false;
    }
    if (m.preorder.size() != count) return fail(err, errc::invalid_graph, 0, "anchored tree is disconnected");
    for (size_t order = count; order-- > 0;) {
      const auto id = m.preorder[order]; const auto& n = g.nodes[id];
      uint64_t nodes = 1, leaves = n.kind == node_kind::leaf ? 1 : 0;
      for (uint64_t k = 0; k < n.outgoing_count; ++k) {
        const auto child = g.edges[g.outgoing[n.outgoing_begin+k]].child;
        if (!sum(nodes, m.sizes[size_t(child)], err) || !sum(leaves, m.leaves[size_t(child)], err)) return false;
      }
      m.sizes[size_t(id)] = nodes; m.leaves[size_t(id)] = leaves;
    }
    m.statistics.nodes = g.nodes.size(); m.statistics.edges = g.edges.size(); m.statistics.leaves = leaf_count;
    if (!checked_mul(uint64_t(count), 4 * sizeof(uint64_t), m.statistics.index_bytes))
      return fail(err, errc::overflow, 0, "anchored atlas index size overflow");
    m.statistics.validation_ns = validation_ns;
  } // Retire scratch and finish its planning timer before the enclosing total.
  m.statistics.total_ns = clock_ns() - started;
  m.okay = true;
  return true;
}

bool anchored_source::prepare_anchor(uint64_t id, anchor_handle& result, error& err) const noexcept {
  const auto* g = source();
  if (!g || !g->finalized || id >= g->nodes.size() || id == g->root || g->nodes[id].incoming_count != 1)
    return fail(err, errc::invalid_graph, id, "invalid complete-clade anchor");
  const auto edge_id = g->incoming[g->nodes[id].incoming_begin]; const auto& e = g->edges[edge_id];
  anchor_handle value{};
  value.source_ = this; value.generation_ = generation(); value.source_node_ = id;
  value.source_parent_ = e.parent; value.source_edge_ = edge_id;
  value.preorder_begin_ = preorder_rank(id);
  if (!checked_add(value.preorder_begin_, subtree_nodes(id), value.preorder_end_))
    return fail(err, errc::overflow, id, "anchor interval overflow");
  result = value; return true;
}
bool anchored_source::select_clade(uint64_t seed, uint64_t logical_id, uint64_t min_leaves,
    uint64_t max_leaves, anchor_handle& result, anchored_clade_selection_report& report,
    error& err) const noexcept {
  report = {}; report.attempted = true;
  struct observed {
    anchored_clade_selection_report& report; error& problem; uint64_t started{clock_ns()}; bool okay{};
    ~observed() {
      report.total_ns = clock_ns() - started;
      if (!okay) { report.problem = problem.code; report.problem_offset = problem.offset; }
    }
  } observation{report, err};
  const auto* g = source();
  if (!g) return fail(err, errc::invalid_graph, 0, "clade selection requires a prepared anchored atlas");
  if (!min_leaves || max_leaves < min_leaves)
    return fail(err, errc::resource_limit, 0, "invalid automatic clade leaf bounds");
  report.initial_rng_state = report.final_rng_state = scored_spr_seed(seed, logical_id);
  const auto eligible = [&](uint64_t id) noexcept {
    return id != g->root && g->nodes[id].kind == node_kind::inner &&
      subtree_leaves(id) >= min_leaves && subtree_leaves(id) <= max_leaves;
  };
  const auto weight = [&](uint64_t id, uint64_t& mutations, uint64_t& value) noexcept {
    const auto edge = g->incoming[g->nodes[id].incoming_begin]; mutations = g->edges[edge].mutation_count;
    return (checked_mul(mutations, mutations, value) && checked_add(value, 1, value)) ||
      fail(err, errc::overflow, id, "automatic clade mutation weight overflows");
  };
  for (uint64_t id = 0; id < g->nodes.size(); ++id) if (eligible(id)) {
    ++report.eligible; uint64_t mutations{}, value{};
    if (!weight(id, mutations, value)) return false;
    if (!checked_add(report.total_weight, value, report.total_weight))
      return fail(err, errc::overflow, id, "automatic clade weight sum overflows");
  }
  if (!report.eligible) { report.no_eligible = true; observation.okay = true; return true; }
  if (report.eligible > 1) {
    const auto threshold = (uint64_t{0} - report.total_weight) % report.total_weight;
    uint64_t value{};
    do {
      report.final_rng_state += 0x9e3779b97f4a7c15ULL; value = report.final_rng_state; ++report.rng_draws;
      value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
      value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL; value ^= value >> 31;
    } while (value < threshold);
    report.ticket = value % report.total_weight;
  }
  auto ticket = report.ticket;
  for (uint64_t id = 0; id < g->nodes.size(); ++id) if (eligible(id)) {
    uint64_t mutations{}, value{}; if (!weight(id, mutations, value)) return false;
    if (ticket >= value) { ticket -= value; continue; }
    anchor_handle anchor{}; if (!prepare_anchor(id, anchor, err)) return false;
    report.selected = true; report.full_tree = subtree_leaves(id) == metrics().leaves;
    report.selected_node = id; report.selected_parent = anchor.source_parent(); report.selected_edge = anchor.source_edge();
    report.selected_leaves = subtree_leaves(id); report.selected_weight = value; report.selected_mutations = mutations;
    result = anchor; observation.okay = true; return true;
  }
  return fail(err, errc::invalid_graph, 0, "automatic clade CDF has no selected node");
}
bool anchored_source::validate_anchor(const anchor_handle& a, error& err) const noexcept {
  anchor_handle expected{};
  if (a.source_ != this || a.generation_ != generation() || !prepare_anchor(a.source_node_, expected, err))
    return fail(err, errc::invalid_graph, a.source_node_, "foreign or stale anchor");
  if (a.source_parent_ != expected.source_parent_ || a.source_edge_ != expected.source_edge_ ||
      a.preorder_begin_ != expected.preorder_begin_ || a.preorder_end_ != expected.preorder_end_)
    return fail(err, errc::invalid_graph, a.source_node_, "anchor attachment or interval differs");
  return true;
}
root_genome_boundary anchored_source::boundary(const anchor_handle& a) const noexcept {
  const auto* g = source();
  return g && a.source_ == this && a.source_parent_ < g->nodes.size()
    ? root_genome_boundary{&g->genome_storage, g->nodes[a.source_parent_].genome} : root_genome_boundary{};
}

bool anchored_source::extract(const anchor_handle& a, graph& output, const load_options& requested,
                              anchored_extraction_metrics& metrics, error& err) const noexcept {
  metrics = {}; timer total{metrics.total_ns};
  if (!validate_anchor(a, err)) return false;
  const auto& g = *source();
  if (!requested.memory || requested.memory == g.memory || requested.memory == memory_ ||
      &output == &g || output.memory || output.finalized || output.nodes.size() || output.edges.size())
    return fail(err, errc::invalid_graph, 0, "anchored extraction needs a fresh private output");
  auto options = requested; options.root_boundary = boundary(a);
  graph_plan plan{}; uint64_t bytes{};
  {
    timer planned{metrics.plan_ns};
    const auto count = a.preorder_end_ - a.preorder_begin_;
    if (!checked_add(count, 1, plan.nodes)) return fail(err, errc::overflow, 0, "fragment size overflow");
    plan.edges = count;
    if (!plan_text(plan.strings, g.reference_id, err) || !plan_text(plan.strings, g.reference_sequence, err)) return false;
    for (uint64_t rank = a.preorder_begin_; rank < a.preorder_end_; ++rank) {
      const auto id = preorder_node(rank); const auto& n = g.nodes[id];
      if (!plan_text(plan.strings,n.label,err) || !plan_text(plan.strings,n.compat_sample,err) ||
          !sum(plan.samples,n.sample_count,err) || !sum(plan.annotations,n.annotation_count,err)) return false;
      for (uint64_t k=0;k<n.sample_count;++k) if (!plan_text(plan.strings,g.samples[n.samples_begin+k],err)) return false;
      for (uint64_t k=0;k<n.annotation_count;++k) if (!plan_text(plan.strings,g.annotations[n.annotations_begin+k],err)) return false;
      const auto& e = g.edges[g.incoming[n.incoming_begin]];
      if (!sum(plan.mutations,e.mutation_count,err)) return false;
      for (uint64_t k=0;k<e.mutation_count;++k) {
        const auto& m=g.mutations[e.mutation_begin+k];
        if (!sum(plan.alleles,m.allele_count,err) || !plan_text(plan.strings,m.chromosome,err)) return false;
      }
    }
    if (!payload_bytes(plan, bytes, err)) return false;
  }
  {
    timer emitted{metrics.emit_ns};
    if (!output.initialize(plan, options, err)) return false;
    output.format = g.format;
    uint64_t text_at{}, sample_at{}, annotation_at{}, mutation_at{}, allele_at{};
    if (!copy_text(g,g.reference_id,output,text_at,output.reference_id,err) ||
        !copy_text(g,g.reference_sequence,output,text_at,output.reference_sequence,err)) return false;
    output.nodes[0] = {}; output.nodes[0].kind = node_kind::ua; output.nodes[0].source_id = -1;
    for (uint64_t rank=a.preorder_begin_;rank<a.preorder_end_;++rank) {
      const auto id=preorder_node(rank), local=rank-a.preorder_begin_+1; const auto& old=g.nodes[id];
      auto& n=output.nodes[local]; n=old; n.genome={};
      n.incoming_begin=n.incoming_count=n.outgoing_begin=n.outgoing_count=0;
      if (!copy_text(g,old.label,output,text_at,n.label,err) || !copy_text(g,old.compat_sample,output,text_at,n.compat_sample,err)) return false;
      n.samples_begin=sample_at; n.annotations_begin=annotation_at;
      for(uint64_t k=0;k<old.sample_count;++k)
        if(!copy_text(g,g.samples[old.samples_begin+k],output,text_at,output.samples[sample_at++],err))return false;
      for(uint64_t k=0;k<old.annotation_count;++k)
        if(!copy_text(g,g.annotations[old.annotations_begin+k],output,text_at,output.annotations[annotation_at++],err))return false;
      const auto& old_edge=g.edges[g.incoming[old.incoming_begin]]; auto& e=output.edges[local-1]; e=old_edge;
      e.parent=local==1?0:preorder_rank(old_edge.parent)-a.preorder_begin_+1; e.child=local;
      if(local==1)e.clade=0;
      e.mutation_begin=mutation_at;
      for(uint64_t k=0;k<old_edge.mutation_count;++k) {
        const auto& original=g.mutations[old_edge.mutation_begin+k]; auto& m=output.mutations[mutation_at++];
        m=original; m.alleles_begin=allele_at;
        if(!copy_text(g,original.chromosome,output,text_at,m.chromosome,err))return false;
        for(uint64_t j=0;j<original.allele_count;++j)output.alleles[allele_at++]=g.alleles[original.alleles_begin+j];
      }
    }
    if(text_at!=plan.strings || sample_at!=plan.samples || annotation_at!=plan.annotations ||
       mutation_at!=plan.mutations || allele_at!=plan.alleles)
      return fail(err,errc::invalid_graph,0,"fragment emission differs from plan");
    metrics.nodes=plan.nodes;metrics.edges=plan.edges;metrics.leaves=subtree_leaves(a.source_node_);
    metrics.payload_copied_bytes=bytes;output.metrics.copied_bytes=bytes;options.memory->note_copy(bytes);
  }
  timer finalized{metrics.finalize_ns};
  return finalize_graph(output, options, err);
}

bool anchored_source::verify(const anchor_handle& a,const graph& candidate,const load_options& requested,error& err) const noexcept {
  if(!validate_anchor(a,err))return false;
  const auto& g=*source();auto options=requested;options.root_boundary=boundary(a);
  if(!options.memory || options.memory==g.memory || options.memory==memory_ || &candidate==&g ||
     !validate_semantics(candidate,options,err))return false;
  if(candidate.root!=0 || candidate.nodes.size()!=subtree_nodes(a.source_node_)+1 ||
     candidate.edges.size()!=subtree_nodes(a.source_node_) || candidate.format!=g.format || candidate.newick.size ||
     !same_text(g,g.reference_id,candidate,candidate.reference_id) || !same_text(g,g.reference_sequence,candidate,candidate.reference_sequence))
    return fail(err,errc::invalid_graph,0,"fragment reference, size or boundary differs");
  const auto& ua=candidate.nodes[0];
  if(ua.source_id!=-1 || ua.kind!=node_kind::ua || ua.label.size || ua.compat_sample.size ||
     ua.compat_sample_present || ua.sample_count || ua.annotation_count)
    return fail(err,errc::invalid_graph,0,"fragment synthetic boundary payload differs");
  for(uint64_t rank=a.preorder_begin_;rank<a.preorder_end_;++rank) {
    const auto id=preorder_node(rank),local=rank-a.preorder_begin_+1;const auto& x=g.nodes[id];const auto& y=candidate.nodes[local];
    if(x.source_id!=y.source_id || x.kind!=y.kind || x.compat_sample_present!=y.compat_sample_present ||
       x.sample_count!=y.sample_count || x.annotation_count!=y.annotation_count ||
       !same_text(g,x.label,candidate,y.label) || !same_text(g,x.compat_sample,candidate,y.compat_sample))
      return fail(err,errc::invalid_graph,id,"fragment changes source node payload");
    for(uint64_t k=0;k<x.sample_count;++k)if(!same_text(g,g.samples[x.samples_begin+k],candidate,candidate.samples[y.samples_begin+k]))
      return fail(err,errc::invalid_graph,id,"fragment changes sample payload");
    for(uint64_t k=0;k<x.annotation_count;++k)if(!same_text(g,g.annotations[x.annotations_begin+k],candidate,candidate.annotations[y.annotations_begin+k]))
      return fail(err,errc::invalid_graph,id,"fragment changes annotation payload");
    int compared{};
    if(!g.genome_storage.compare(x.genome,candidate.genome_storage,y.genome,compared,err))return false;
    if(compared)return fail(err,errc::invalid_graph,id,"fragment changes original genome");
    const auto& old=g.edges[g.incoming[x.incoming_begin]];const auto& actual=candidate.edges[local-1];
    const auto expected_parent=local==1?0:preorder_rank(old.parent)-a.preorder_begin_+1;
    if(actual.source_id!=old.source_id || actual.parent!=expected_parent || actual.child!=local ||
       actual.clade!=(local==1?0:old.clade) || !weight_equal(actual.weight,old.weight) || actual.mutation_count!=old.mutation_count)
      return fail(err,errc::invalid_graph,id,"fragment edge differs from source attachment");
    for(uint64_t k=0;k<old.mutation_count;++k){const auto& u=g.mutations[old.mutation_begin+k];const auto& v=candidate.mutations[actual.mutation_begin+k];
      if(u.position!=v.position || u.parent!=v.parent || u.reference!=v.reference || u.has_reference!=v.has_reference ||
         u.allele_count!=v.allele_count || !same_text(g,u.chromosome,candidate,v.chromosome))
        return fail(err,errc::invalid_graph,id,"fragment mutation payload differs");
      for(uint64_t j=0;j<u.allele_count;++j)if(g.alleles[u.alleles_begin+j]!=candidate.alleles[v.alleles_begin+j])
        return fail(err,errc::invalid_graph,id,"fragment allele payload differs");
    }
  }
  return true;
}
bool anchored_extraction_detail::check_jobs(const anchored_extraction_job* jobs, size_t count,
    memory_budget* controller, uint64_t aggregate, uint64_t& admission, error& err) noexcept {
  uint64_t bytes{};
  if (!count || !checked_mul(count,sizeof(anchored_extraction_job),bytes) || bytes > __SIZE_MAX__ ||
      !extraction_span(jobs,bytes,alignof(anchored_extraction_job)) ||
      (controller && !extraction_span(controller,sizeof(memory_budget),alignof(memory_budget))))
    return fail(err,errc::invalid_graph,0,"invalid extraction records/controller span");
  if (controller && extraction_overlap(jobs,bytes,controller,sizeof(memory_budget)))
    return fail(err,errc::invalid_graph,0,"extraction records overlap controller");
  // Raw spans first: no anchor, graph or budget has been interpreted yet.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto& options = job.options;
    if (!extraction_span(job.anchor,sizeof(anchor_handle),alignof(anchor_handle)) ||
        !extraction_span(job.output,sizeof(graph),alignof(graph)) ||
        !extraction_span(options.memory,sizeof(memory_budget),alignof(memory_budget)) ||
        !options.workers || options.workers > 256 || !options.max_nodes || !options.max_edges ||
        (options.storage != storage_backend::chain && options.storage != storage_backend::cdra) ||
        (options.genomes != genome_mode::shared && options.genomes != genome_mode::copied) ||
        options.root_boundary.storage || options.root_boundary.genome.id || options.root_boundary.genome.count ||
        job.status != anchored_job_status::pending)
      return fail(err,errc::invalid_graph,i,"extraction needs pending jobs, anchors and fresh private output plans");
    if (extraction_overlap(job.anchor,sizeof(anchor_handle),jobs,bytes) ||
        (controller && extraction_overlap(job.anchor,sizeof(anchor_handle),controller,sizeof(memory_budget))))
      return fail(err,errc::invalid_graph,i,"extraction anchor overlaps records/controller");
    for (size_t k = 0; k < i; ++k)
      if (job.anchor != jobs[k].anchor && extraction_overlap(job.anchor,sizeof(anchor_handle),jobs[k].anchor,sizeof(anchor_handle)))
        return fail(err,errc::invalid_graph,i,"extraction anchor spans partially overlap");
    const void* writable[]{job.output,options.memory};
    const uint64_t sizes[]{sizeof(graph),sizeof(memory_budget)};
    for (size_t a = 0; a < 2; ++a) {
      if (extraction_overlap(writable[a],sizes[a],jobs,bytes) ||
          (controller && extraction_overlap(writable[a],sizes[a],controller,sizeof(memory_budget))))
        return fail(err,errc::invalid_graph,i,"extraction output overlaps records/controller");
      for (size_t k = 0; k < count; ++k) {
        if (extraction_overlap(writable[a],sizes[a],jobs[k].anchor,sizeof(anchor_handle)) ||
            ((i != k || a != 0) && extraction_overlap(writable[a],sizes[a],jobs[k].output,sizeof(graph))) ||
            ((i != k || a != 1) && extraction_overlap(writable[a],sizes[a],jobs[k].options.memory,sizeof(memory_budget))))
          return fail(err,errc::invalid_graph,i,"extraction private owners/anchors overlap");
      }
    }
  }
  // Validate every atlas span before following any atlas to its source.
  for (size_t i = 0; i < count; ++i) {
    const auto* atlas = jobs[i].anchor->source();
    if (!extraction_span(atlas,sizeof(anchored_source),alignof(anchored_source)) ||
        extraction_overlap(atlas,sizeof(anchored_source),jobs,bytes) ||
        (controller && extraction_overlap(atlas,sizeof(anchored_source),controller,sizeof(memory_budget))))
      return fail(err,errc::invalid_graph,i,"extraction atlas overlaps records/controller or is absent");
    for (size_t k = 0; k < count; ++k)
      if (extraction_overlap(atlas,sizeof(anchored_source),jobs[k].anchor,sizeof(anchor_handle)) ||
          extraction_overlap(atlas,sizeof(anchored_source),jobs[k].output,sizeof(graph)) ||
          extraction_overlap(atlas,sizeof(anchored_source),jobs[k].options.memory,sizeof(memory_budget)))
        return fail(err,errc::invalid_graph,i,"extraction atlas overlaps anchor/private owners");
    for (size_t k = 0; k < i; ++k) {
      const auto* previous = jobs[k].anchor->source();
      if (atlas != previous && extraction_overlap(atlas,sizeof(anchored_source),previous,sizeof(anchored_source)))
        return fail(err,errc::invalid_graph,i,"extraction atlas spans partially overlap");
    }
  }
  // Source graphs next; budget fields are read only after ALL source spans pass.
  for (size_t i = 0; i < count; ++i) {
    const auto* source = jobs[i].anchor->source()->source();
    if (!extraction_span(source,sizeof(graph),alignof(graph)) || extraction_overlap(source,sizeof(graph),jobs,bytes) ||
        (controller && extraction_overlap(source,sizeof(graph),controller,sizeof(memory_budget))))
      return fail(err,errc::invalid_graph,i,"extraction source overlaps records/controller or is absent");
    for (size_t k = 0; k < count; ++k)
      if (extraction_overlap(source,sizeof(graph),jobs[k].anchor,sizeof(anchor_handle)) ||
          extraction_overlap(source,sizeof(graph),jobs[k].anchor->source(),sizeof(anchored_source)) ||
          extraction_overlap(source,sizeof(graph),jobs[k].output,sizeof(graph)) ||
          extraction_overlap(source,sizeof(graph),jobs[k].options.memory,sizeof(memory_budget)))
        return fail(err,errc::invalid_graph,i,"extraction source overlaps anchor/atlas/private owners");
    for (size_t k = 0; k < i; ++k) {
      const auto* previous = jobs[k].anchor->source()->source();
      if (source != previous && extraction_overlap(source,sizeof(graph),previous,sizeof(graph)))
        return fail(err,errc::invalid_graph,i,"extraction source spans partially overlap");
    }
  }
  // Shared budgets may equal each other or the controller, never partially
  // overlap it, a source object, or any private writable span. Check before current().
  for (size_t i = 0; i < count; ++i) {
    const auto* atlas = jobs[i].anchor->source();
    memory_budget* shared[]{atlas->memory(),atlas->source()->memory};
    for (const auto* memory : shared) {
      if (!extraction_span(memory,sizeof(memory_budget),alignof(memory_budget)) ||
          extraction_overlap(memory,sizeof(memory_budget),jobs,bytes) ||
          (controller && memory != controller && extraction_overlap(memory,sizeof(memory_budget),controller,sizeof(memory_budget))))
        return fail(err,errc::invalid_graph,i,"extraction borrowed budget is absent or overlaps records/controller");
      for (size_t k = 0; k < count; ++k) {
        const auto* other = jobs[k].anchor->source();
        if (extraction_overlap(memory,sizeof(memory_budget),jobs[k].anchor,sizeof(anchor_handle)) ||
            extraction_overlap(memory,sizeof(memory_budget),other,sizeof(anchored_source)) ||
            extraction_overlap(memory,sizeof(memory_budget),other->source(),sizeof(graph)) ||
            extraction_overlap(memory,sizeof(memory_budget),jobs[k].output,sizeof(graph)) ||
            extraction_overlap(memory,sizeof(memory_budget),jobs[k].options.memory,sizeof(memory_budget)))
          return fail(err,errc::invalid_graph,i,"extraction borrowed budget overlaps source/private objects");
        const memory_budget* budgets[]{other->memory(),other->source()->memory};
        for (const auto* budget : budgets)
          if (memory != budget && extraction_overlap(memory,sizeof(memory_budget),budget,sizeof(memory_budget)))
            return fail(err,errc::invalid_graph,i,"extraction borrowed budgets partially overlap");
      }
    }
  }
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto* atlas = job.anchor->source();
    if (!atlas->validate_anchor(*job.anchor,err)) return false;
    if (job.output->memory || job.output->finalized || job.output->nodes.size() || job.output->edges.size())
      return fail(err,errc::invalid_graph,i,"extraction output is not fresh");
    const auto extent = job.anchor->preorder_end()-job.anchor->preorder_begin(); uint64_t nodes{};
    if (!checked_add(extent,1,nodes)) return fail(err,errc::overflow,i,"extraction size overflows");
    if (nodes > job.options.max_nodes || extent > job.options.max_edges)
      return fail(err,errc::resource_limit,i,"extraction topology exceeds output bounds");
  }
  admission = controller ? controller->current() : 0;
  for (size_t i = 0; i < count; ++i) {
    const auto* atlas = jobs[i].anchor->source(); memory_budget* shared[]{atlas->memory(),atlas->source()->memory};
    for (size_t a = 0; a < 2; ++a) {
      bool first = shared[a] != controller && (!a || shared[a] != shared[0]);
      for (size_t k = 0; k < i; ++k) {
        const auto* previous = jobs[k].anchor->source();
        if (shared[a] == previous->memory() || shared[a] == previous->source()->memory) first = false;
      }
      if (first && !checked_add(admission,shared[a]->current(),admission))
        return fail(err,errc::overflow,i,"extraction shared CURRENT admission overflows");
    }
    if (!checked_add(admission,jobs[i].options.memory->limit(),admission))
      return fail(err,errc::overflow,i,"extraction private LIMIT admission overflows");
  }
  return admission <= aggregate || fail(err,errc::resource_limit,0,"extraction aggregate reservation exceeded");
}

bool run_anchored_extraction(anchored_extraction_job& job, ogi::stop_token stop) noexcept {
  const auto began = clock_ns(); error problem{}; uint64_t admission{};
  if (!anchored_extraction_detail::check_jobs(&job,1,nullptr,__UINT64_MAX__,admission,problem)) {
    job.problem = problem; job.status = anchored_job_status::failed; job.total_ns = clock_ns()-began; return false;
  }
  job.status = anchored_job_status::running; job.problem = {}; job.attempted = true;
  job.extracted = job.verified = false; job.extraction = {};
  job.extract_ns = job.verification_ns = 0;
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    job.status = anchored_job_status::cancelled;
    fail(job.problem,errc::unsupported,job.id,"extraction cancelled between synchronous phases"); return true;
  };
  const bool succeeded = [&]() noexcept {
    if (cancelled()) return false;
    const auto& atlas = *job.anchor->source(); auto started = clock_ns();
    job.extracted = atlas.extract(*job.anchor,*job.output,job.options,job.extraction,job.problem);
    job.extract_ns = clock_ns()-started;
    if (!job.extracted || cancelled()) return false;
    started = clock_ns(); job.verified = atlas.verify(*job.anchor,*job.output,job.options,job.problem);
    job.verification_ns = clock_ns()-started;
    return job.verified && !cancelled();
  }();
  if (succeeded) job.status = anchored_job_status::succeeded;
  else if (job.status != anchored_job_status::cancelled) job.status = anchored_job_status::failed;
  job.total_ns = clock_ns()-began; return succeeded;
}
}  // namespace ogi_phylo
