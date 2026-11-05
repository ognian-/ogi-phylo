#include "native_clade_repair.hpp"
#include <ogi_phylo/leaf_set.hpp>
#include <ogi/sort.hpp>

namespace ogi_phylo::native_detail {
namespace {
struct repair_meter {
  const load_options& options;
  uint64_t& work;
  error& err;
  bool take(uint64_t count, uint64_t at) noexcept {
    if (options.native_clade_cancellation.stop_requested())
      return fail(err,errc::resource_limit,at,"native clade repair cancelled");
    if (work > options.max_native_clade_work || count > options.max_native_clade_work-work)
      return fail(err,errc::resource_limit,at,"native clade repair work limit exceeded");
    work += count; return true;
  }
  // Heapsort performs at most 2*n*(ceil(log2(n))+1) comparisons. A text
  // comparison examines at most max_name bytes. Precharging this envelope
  // avoids a fallible comparator or unchecked work inside sorting.
  bool sort(size_t count, uint64_t comparison_cost, uint64_t at) noexcept {
    if (count > uint64_t(__PTRDIFF_MAX__))
      return fail(err,errc::overflow,at,"native clade repair sort dimensions overflow");
    if (count < 2) return take(0,at);
    uint64_t levels{}, remaining=uint64_t(count-1), bound{};
    while (remaining) { ++levels; remaining >>= 1; }
    if (!checked_add(levels,1,levels) || !checked_mul(uint64_t(count),levels,bound) ||
        !checked_mul(bound,2,bound) || !checked_mul(bound,comparison_cost,bound))
      return fail(err,errc::overflow,at,"native clade repair sort work overflows");
    return take(bound,at);
  }
};
struct local_node {
  uint64_t outgoing_begin{}, outgoing_count{}, incoming_count{}, cursor{};
  leaf_set_handle leaves{};
  bool changed{};
};
struct named_leaf { text_ref text{}; uint64_t node{}; };
struct group_member { leaf_set_handle leaves{}; uint64_t edge{}; };
struct leaf_class { leaf_set_handle leaves{}; uint64_t begin{}, end{}, first_edge{}; };
bool valid_text(const graph& g,text_ref text) noexcept {
  return text.size && text.offset<=g.strings.size() && text.size<=g.strings.size()-text.offset;
}
int compare_text(const graph& g,text_ref a,text_ref b) noexcept {
  const auto count=a.size<b.size ? a.size : b.size;
  for (uint64_t i=0;i<count;++i) {
    const auto x=g.strings[a.offset+i], y=g.strings[b.offset+i];
    if (x!=y) return x<y ? -1 : 1;
  }
  return a.size==b.size ? 0 : a.size<b.size ? -1 : 1;
}
bool same_text(const graph& g,text_ref a,text_ref b,repair_meter& meter,bool& same) noexcept {
  if (!meter.take(1,0)) return false;
  if (a.size!=b.size) { same=false; return true; }
  for (uint64_t i=0;i<a.size;++i) {
    if (!meter.take(1,i)) return false;
    if (g.strings[a.offset+i]!=g.strings[b.offset+i]) { same=false; return true; }
  }
  same=true; return true;
}
}

bool repair_imported_clades(graph& g,const load_options& options,error& err) noexcept {
  if (g.format!=source_format::native || g.finalized || !options.memory || !g.memory)
    return fail(err,errc::invalid_graph,0,"native clade repair needs decoded native input");
  auto& work=g.metrics.native_clade_repair_work;
  work=0; g.metrics.native_clade_groups_repaired=0; g.metrics.native_clade_edges_reassigned=0;
  repair_meter meter{options,work,err};
  if (!meter.take(0,0)) return false;
  if (g.nodes.size()>__SIZE_MAX__ || g.edges.size()>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"native clade repair dimensions overflow");
  auto& memory=*options.memory;
  buffer<uint64_t> order{memory,true};
  if (!order.resize(size_t(g.edges.size()),err)) return false;
  for (uint64_t e=0;e<g.edges.size();++e) {
    if (!meter.take(1,e)) return false;
    // Structural diagnostics remain at the established finalization boundary.
    if (g.edges[e].parent>=g.nodes.size() || g.edges[e].child>=g.nodes.size()) return true;
    order[size_t(e)]=e;
  }
  const auto raw_less=[&](uint64_t a,uint64_t b) noexcept {
    const auto& x=g.edges[a]; const auto& y=g.edges[b];
    return x.parent!=y.parent ? x.parent<y.parent : x.clade!=y.clade ? x.clade<y.clade : a<b;
  };
  if (!meter.sort(order.size(),1,0)) return false;
  if (order.size()>1) ogi::heap_sort_in_place(order.begin(),order.end(),raw_less);
  bool repeated{};
  for (size_t i=1;i<order.size();++i) {
    if (!meter.take(1,order[i])) return false;
    const auto& a=g.edges[order[i-1]]; const auto& b=g.edges[order[i]];
    repeated=repeated || (a.parent==b.parent && a.clade==b.clade);
  }
  if (!repeated) return true;

  buffer<local_node> nodes{memory,true}; buffer<uint64_t> topological{memory,true};
  if (!nodes.resize(size_t(g.nodes.size()),err) || !topological.resize(size_t(g.nodes.size()),err)) return false;
  for (size_t i=0;i<order.size();++i) {
    if (!meter.take(1,order[i])) return false;
    const auto& edge=g.edges[order[i]];
    auto& parent=nodes[size_t(edge.parent)];
    if (!parent.outgoing_count) parent.outgoing_begin=i;
    ++parent.outgoing_count; ++nodes[size_t(edge.child)].incoming_count;
  }
  uint64_t head{},tail{},roots{};
  for (uint64_t i=0;i<g.nodes.size();++i) {
    if (!meter.take(1,i)) return false;
    nodes[size_t(i)].cursor=nodes[size_t(i)].incoming_count;
    if (!nodes[size_t(i)].incoming_count) { topological[size_t(tail++)]=i; ++roots; }
  }
  // Do not turn an old load-success/finalize-failure into an import rejection.
  if (roots!=1) return true;
  while (head<tail) {
    const auto id=topological[size_t(head++)]; const auto& n=nodes[size_t(id)];
    if (!meter.take(1,id)) return false;
    for (uint64_t k=0;k<n.outgoing_count;++k) {
      if (!meter.take(1,id)) return false;
      const auto child=g.edges[order[size_t(n.outgoing_begin+k)]].child;
      if (!--nodes[size_t(child)].cursor) topological[size_t(tail++)]=child;
    }
  }
  if (tail!=g.nodes.size()) return true;

  buffer<named_leaf> names{memory,true}; uint64_t max_name{};
  for (uint64_t i=0;i<g.nodes.size();++i) {
    if (!meter.take(1,i)) return false;
    if (nodes[size_t(i)].outgoing_count) continue;
    const auto& node=g.nodes[i];
    if (node.samples_begin>g.samples.size() || node.sample_count>g.samples.size()-node.samples_begin) return true;
    if (!node.sample_count) {
      if (!node.compat_sample_present || !valid_text(g,node.compat_sample)) return true;
      if (!names.push({node.compat_sample,i},err)) return false;
      if (node.compat_sample.size>max_name) max_name=node.compat_sample.size;
    } else for (uint64_t k=0;k<node.sample_count;++k) {
      if (!meter.take(1,i)) return false;
      const auto text=g.samples[node.samples_begin+k];
      if (!valid_text(g,text)) return true;
      if (!names.push({text,i},err)) return false;
      if (text.size>max_name) max_name=text.size;
    }
  }
  uint64_t comparison_cost{};
  if (!checked_add(max_name,1,comparison_cost)) return fail(err,errc::overflow,0,"native clade name length overflows");
  if (!meter.sort(names.size(),comparison_cost,0)) return false;
  const auto name_less=[&](const named_leaf& a,const named_leaf& b) noexcept {
    const auto compared=compare_text(g,a.text,b.text);
    return compared ? compared<0 : a.node<b.node;
  };
  if (names.size()>1) ogi::heap_sort_in_place(names.begin(),names.end(),name_less);

  storage_pool pool; leaf_set_store sets;
  if (!pool.initialize(memory,storage_backend::chain,err) ||
      !sets.initialize(memory,pool,err,options.force_hash_collisions)) return false;
  uint64_t rank{};
  for (size_t i=0;i<names.size();++i) {
    if (!meter.take(1,names[i].node)) return false;
    bool same=false;
    if (i && !same_text(g,names[i-1].text,names[i].text,meter,same)) return false;
    if (i && !same) {
      if (rank==uint64_t(__INT64_MAX__)) return fail(err,errc::overflow,0,"native clade leaf rank overflows");
      ++rank;
    }
    leaf_set_handle singleton{},merged{}; bool overlap{};
    if (!meter.take(1,names[i].node) || !sets.singleton(rank,singleton,err) ||
        !meter.take(1,names[i].node) || !sets.unite(nodes[size_t(names[i].node)].leaves,singleton,merged,overlap,err)) return false;
    nodes[size_t(names[i].node)].leaves=merged;
  }
  // Persistent exact sets preserve shared descendant structure and all full
  // condensed aliases. Union/probe work units count admitted operands; radix
  // branches and growth overlap are separately charged to the memory owner.
  for (uint64_t position=tail;position;--position) {
    const auto id=topological[size_t(position-1)]; auto& n=nodes[size_t(id)];
    if (!meter.take(1,id)) return false;
    for (uint64_t k=0;k<n.outgoing_count;++k) {
      leaf_set_handle merged{}; bool overlap{};
      const auto child=g.edges[order[size_t(n.outgoing_begin+k)]].child;
      if (!meter.take(1,id) || !sets.unite(n.leaves,nodes[size_t(child)].leaves,merged,overlap,err)) return false;
      n.leaves=merged;
    }
  }

  buffer<uint64_t> proposed{memory,true};
  if (!proposed.resize(size_t(g.edges.size()),err)) return false;
  for (uint64_t e=0;e<g.edges.size();++e) {
    if (!meter.take(1,e)) return false;
    proposed[size_t(e)]=g.edges[e].clade;
  }
  uint64_t repaired_groups{};
  buffer<group_member> members{memory,true}; buffer<leaf_class> classes{memory,true};
  for (uint64_t id=0;id<g.nodes.size();++id) {
    auto& n=nodes[size_t(id)]; if (!n.outgoing_count) continue;
    // One allocator per PARENT spans every bad group, never one per group.
    uint64_t next=g.edges[order[size_t(n.outgoing_begin+n.outgoing_count-1)]].clade;
    for (uint64_t first=0;first<n.outgoing_count;) {
      const auto begin=n.outgoing_begin+first;
      const auto clade=g.edges[order[size_t(begin)]].clade; uint64_t end=first+1;
      while (end<n.outgoing_count && g.edges[order[size_t(n.outgoing_begin+end)]].clade==clade) {
        if (!meter.take(1,id)) return false;
        ++end;
      }
      if (end-first>1) {
        if (!members.resize(size_t(end-first),err)) return false;
        classes.clear(); bool disjoint=true;
        for (uint64_t k=first;k<end;++k) {
          if (!meter.take(1,id)) return false;
          const auto edge=order[size_t(n.outgoing_begin+k)]; const auto child=g.edges[edge].child;
          const auto leaves=nodes[size_t(child)].leaves;
          if (!leaves.count) { disjoint=false; break; }
          members[size_t(k-first)]={leaves,edge};
        }
        if (disjoint) {
          if (!meter.sort(members.size(),1,id)) return false;
          const auto member_less=[](group_member a,group_member b) noexcept {
            return a.leaves.id!=b.leaves.id ? a.leaves.id<b.leaves.id : a.edge<b.edge;
          };
          ogi::heap_sort_in_place(members.begin(),members.end(),member_less);
          leaf_set_handle combined{};
          for (size_t k=0;k<members.size();) {
            if (!meter.take(1,id)) return false;
            size_t next_member=k+1;
            while (next_member<members.size() && members[next_member].leaves.id==members[k].leaves.id) {
              if (!meter.take(1,id)) return false;
              ++next_member;
            }
            leaf_set_handle merged{}; bool overlap{};
            if (!sets.unite(combined,members[k].leaves,merged,overlap,err)) return false;
            if (overlap) { disjoint=false; break; }
            combined=merged;
            if (!classes.push({members[k].leaves,uint64_t(k),uint64_t(next_member),members[k].edge},err)) return false;
            k=next_member;
          }
        }
        if (disjoint && classes.size()>1) {
          if (!meter.sort(classes.size(),1,id)) return false;
          const auto class_less=[](leaf_class a,leaf_class b) noexcept { return a.first_edge<b.first_edge; };
          ogi::heap_sort_in_place(classes.begin(),classes.end(),class_less);
          if (!checked_add(repaired_groups,1,repaired_groups)) return fail(err,errc::overflow,id,"native repaired group count overflows");
          n.changed=true;
          // Exact equal-set alternatives stay together. Only distinct,
          // disjoint classes receive new IDs, in first-wire-edge order.
          for (size_t c=0;c<classes.size();++c) {
            if (!meter.take(1,id)) return false;
            if (c && !checked_add(next,1,next)) return fail(err,errc::overflow,id,"native parent clade IDs exhausted");
            const auto value=c ? next : clade;
            for (uint64_t k=classes[c].begin;k<classes[c].end;++k) {
              if (!meter.take(1,id)) return false;
              proposed[size_t(members[size_t(k)].edge)]=value;
            }
          }
        }
      }
      first=end;
    }
  }
  if (!repaired_groups) return true;
  if (!meter.sort(order.size(),1,0)) return false;
  const auto repaired_less=[&](uint64_t a,uint64_t b) noexcept {
    const auto pa=g.edges[a].parent,pb=g.edges[b].parent;
    return pa!=pb ? pa<pb : proposed[size_t(a)]!=proposed[size_t(b)]
      ? proposed[size_t(a)]<proposed[size_t(b)] : a<b;
  };
  if (order.size()>1) ogi::heap_sort_in_place(order.begin(),order.end(),repaired_less);
  uint64_t changed_edges{};
  for (uint64_t id=0;id<g.nodes.size();++id) {
    const auto& n=nodes[size_t(id)]; if (!n.changed) continue;
    uint64_t dense{},previous{};
    for (uint64_t k=0;k<n.outgoing_count;++k) {
      const auto edge=order[size_t(n.outgoing_begin+k)]; const auto raw=proposed[size_t(edge)];
      if (!meter.take(1,edge)) return false;
      if (k && raw!=previous && !checked_add(dense,1,dense)) return fail(err,errc::overflow,id,"native dense clade IDs overflow");
      previous=raw; proposed[size_t(edge)]=dense;
      if (dense!=g.edges[edge].clade && !checked_add(changed_edges,1,changed_edges))
        return fail(err,errc::overflow,edge,"native changed clade count overflows");
    }
  }
  // Publish only after every shape, set, arithmetic and cancellation/work
  // check. No borrowed temporary handle or staged prefix escapes this call.
  if (!meter.take(g.edges.size(),0)) return false;
  for (uint64_t e=0;e<g.edges.size();++e) g.edges[e].clade=proposed[size_t(e)];
  g.metrics.native_clade_groups_repaired=repaired_groups;
  g.metrics.native_clade_edges_reassigned=changed_edges;
  return true;
}
}
