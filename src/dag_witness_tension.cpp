#include <ogi_phylo/dag_witness_tension.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct costs {uint64_t value[4]{};};
struct frame {uint64_t node{},next{};};
struct meter {
  dag_witness_tension_metrics& m;const dag_witness_tension_limits& limits;error& err;ogi::stop_token stop;
  bool check(uint64_t amount) noexcept {
    if(stop.stop_requested()){m.cancelled=true;m.stop=dag_witness_tension_stop::cancelled;
      return fail(err,errc::unsupported,m.work,"witness tension cancelled");}
    if(amount>limits.max_work-m.work){m.stop=dag_witness_tension_stop::work_limit;
      return fail(err,errc::resource_limit,m.work,"witness tension WORK exhausted");}
    return true;
  }
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    if(!check(amount))return false;m.work+=amount;phase+=amount;return true;
  }
  template<class T> bool initialize(buffer<T>& out,size_t count,uint64_t cells,uint64_t& phase) noexcept {
    if(!check(cells)||!out.resize(count,err))return false;m.work+=cells;phase+=cells;return true;
  }
};
bool sum(uint64_t& target,uint64_t amount,error& err) noexcept {
  return checked_add(target,amount,target)||fail(err,errc::overflow,amount,"witness tension sum overflows");
}
bool finite(uint64_t n) noexcept {return n&&n!=none;}
int nucleotide(uint8_t c) noexcept {
  switch(c){case 'A':case 'a':return 0;case 'C':case 'c':return 1;case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}
}
bool text_valid(const graph& g,text_ref x) noexcept {return x.offset<=g.strings.size()&&x.size<=g.strings.size()-x.offset;}
text_ref name(const graph& g,const node& n) noexcept {return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;}
bool compare_text(const graph& a,text_ref x,const graph& b,text_ref y,int& cmp,meter& work) noexcept {
  if(!text_valid(a,x)||!text_valid(b,y))return fail(work.err,errc::invalid_graph,0,"witness tension invalid text range");
  const auto count=x.size<y.size?x.size:y.size;
  for(uint64_t i=0;i<count;++i){if(!work.take(1,work.m.preparation_work))return false;
    const auto p=a.strings[x.offset+i],q=b.strings[y.offset+i];if(p!=q){cmp=p<q?-1:1;return true;}}
  cmp=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
struct leaf_order {const graph& graph_;meter& work;};
bool compare_leaf(void* raw,uint64_t a,uint64_t b,int& cmp) noexcept {
  auto& o=*static_cast<leaf_order*>(raw);return compare_text(o.graph_,name(o.graph_,o.graph_.nodes[a]),o.graph_,name(o.graph_,o.graph_.nodes[b]),cmp,o.work);
}
bool profile(const graph& g,buffer<uint64_t>& leaves,meter& work) noexcept {
  const auto& ua=g.nodes[g.root];
  if(ua.kind!=node_kind::ua||ua.genome.id||ua.genome.count||!ua.outgoing_count)
    return fail(work.err,errc::unsupported,g.root,"witness tension requires ordinary reference UA");
  for(uint64_t at=0;at<ua.outgoing_count;++at){if(!work.take(1,work.m.preparation_work))return false;
    if(g.edges[g.outgoing[ua.outgoing_begin+at]].clade)
      return fail(work.err,errc::unsupported,g.root,"witness tension UA requires one child group");}
  if(!text_valid(g,g.reference_sequence)||!text_valid(g,g.reference_id)||g.reference_sequence.size>uint64_t(__INT32_MAX__))
    return fail(work.err,errc::unsupported,0,"witness tension reference extent unsupported");
  for(uint64_t site=0;site<g.reference_sequence.size;++site){if(!work.take(1,work.m.preparation_work))return false;
    if(nucleotide(g.strings[g.reference_sequence.offset+site])<0)
      return fail(work.err,errc::unsupported,site,"witness tension requires concrete reference");}
  for(uint64_t i=0;i<g.mutations.size();++i){if(!work.take(1,work.m.preparation_work))return false;const auto& v=g.mutations[i];
    if(v.allele_count!=1||v.alleles_begin>=g.alleles.size()||g.alleles[v.alleles_begin]<0||g.alleles[v.alleles_begin]>3)
      return fail(work.err,errc::unsupported,i,"witness tension requires singleton records");}
  for(uint64_t i=0;i<g.nodes.size();++i){if(!work.take(1,work.m.preparation_work))return false;const auto& n=g.nodes[i];
    if((n.kind==node_kind::ua&&i!=g.root)||(n.kind!=node_kind::ua&&n.kind!=node_kind::inner&&n.kind!=node_kind::leaf))
      return fail(work.err,errc::unsupported,i,"witness tension unexpected node kind");
    if(n.kind==node_kind::inner&&!n.outgoing_count)
      return fail(work.err,errc::invalid_graph,i,"witness tension inner node has no children");
    if(n.kind!=node_kind::leaf)continue;
    if(n.sample_count>1||(!n.sample_count&&!n.compat_sample_present)||
       (n.sample_count&&(n.samples_begin>=g.samples.size()||!g.samples[n.samples_begin].size||!text_valid(g,g.samples[n.samples_begin])))||
       (n.compat_sample_present&&(!n.compat_sample.size||!text_valid(g,n.compat_sample))))
      return fail(work.err,errc::unsupported,i,"witness tension requires unique singly named leaves");
    int cmp{};if(n.sample_count&&n.compat_sample_present){if(!compare_text(g,name(g,n),g,n.compat_sample,cmp,work))return false;
      if(cmp)return fail(work.err,errc::unsupported,i,"witness tension leaf aliases differ");}
    if(!leaves.push(i,work.err))return false;
  }
  leaf_order order{g,work};if(!ogi::fallible_sort_u64(leaves.data(),leaves.size(),compare_leaf,&order))return false;
  for(size_t i=1;i<leaves.size();++i){int cmp{};
    if(!compare_text(g,name(g,g.nodes[leaves[i-1]]),g,name(g,g.nodes[leaves[i]]),cmp,work))return false;
    if(!cmp)return fail(work.err,errc::unsupported,i,"witness tension duplicate leaf name");}
  return !leaves.empty()||fail(work.err,errc::unsupported,0,"witness tension requires leaves");
}
bool same_leaf(const graph& a,uint64_t ai,const graph& b,uint64_t bi,meter& work) noexcept {
  int cmp{};if(!compare_text(a,name(a,a.nodes[ai]),b,name(b,b.nodes[bi]),cmp,work))return false;
  if(cmp)return fail(work.err,errc::invalid_graph,ai,"witness tension leaf identity differs");
  auto x=a.genome_storage.begin(a.nodes[ai].genome),y=b.genome_storage.begin(b.nodes[bi].genome);
  for(;;){if(!work.take(2,work.m.preparation_work))return false;genome_entry p{},q{};
    const bool px=a.genome_storage.next(x,p),qy=b.genome_storage.next(y,q);
    if(px!=qy||(px&&(p.position!=q.position||p.base!=q.base)))
      return fail(work.err,errc::invalid_graph,ai,"witness tension leaf observations differ");
    if(!px)break;
    if(p.position<=0||uint64_t(p.position)>a.reference_sequence.size||p.base<0||p.base>3)
      return fail(work.err,errc::unsupported,ai,"witness tension leaf state invalid");
  }
  return true;
}
bool same_reference(const graph& a,const graph& b,meter& work) noexcept {
  int cmp{};if(!compare_text(a,a.reference_id,b,b.reference_id,cmp,work))return false;
  if(cmp)return fail(work.err,errc::invalid_graph,0,"witness tension reference identities differ");
  if(!compare_text(a,a.reference_sequence,b,b.reference_sequence,cmp,work))return false;
  return !cmp||fail(work.err,errc::invalid_graph,0,"witness tension references differ");
}
// Transform one child's inside row through one ordinary unit edge. Root
// closure is the same transition, evaluated at the fixed reference UA state.
bool message(const costs& child,costs& out,meter& work,uint64_t& phase) noexcept {
  if(!work.take(8,phase))return false;uint64_t minimum=none;
  for(unsigned s=0;s<4;++s)if(child.value[s]<minimum)minimum=child.value[s];
  if(minimum==none)return fail(work.err,errc::invalid_graph,0,"witness tension child has no finite state");
  uint64_t changed=minimum;if(!sum(changed,1,work.err))return false;
  for(unsigned s=0;s<4;++s)out.value[s]=child.value[s]<changed?child.value[s]:changed;
  return true;
}
bool relaxed_node(const graph& source,uint64_t id,buffer<costs>& plane,meter& work) noexcept {
  const auto& n=source.nodes[id];costs total{};
  for(uint64_t at=0;at<n.outgoing_count;){const auto group=source.edges[source.outgoing[n.outgoing_begin+at]].clade;
    costs best{{none,none,none,none}};
    do{if(!work.take(1,work.m.initial_dp_work))return false;
      const auto child=source.edges[source.outgoing[n.outgoing_begin+at++]].child;costs edge{};
      if(!message(plane[child],edge,work,work.m.initial_dp_work))return false;
      for(unsigned s=0;s<4;++s)if(edge.value[s]<best.value[s])best.value[s]=edge.value[s];
    }while(at<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+at]].clade==group);
    if(!work.take(4,work.m.initial_dp_work))return false;
    for(unsigned s=0;s<4;++s)if(!sum(total.value[s],best.value[s],work.err))return false;
  }
  plane[id]=total;return true;
}
bool fixed_node(const graph& witness,uint64_t id,const uint64_t* map,buffer<costs>& plane,meter& work) noexcept {
  costs total{};const auto& n=witness.nodes[id];
  for(uint64_t at=0;at<n.outgoing_count;++at){if(!work.take(1,work.m.clamp_work))return false;
    const auto child=witness.edges[witness.outgoing[n.outgoing_begin+at]].child;costs edge{};
    if(!message(plane[map[child]],edge,work,work.m.clamp_work)||!work.take(4,work.m.clamp_work))return false;
    for(unsigned s=0;s<4;++s)if(!sum(total.value[s],edge.value[s],work.err))return false;
  }
  plane[map[id]]=total;return true;
}
}

bool compute_dag_witness_tension(const dag_fitch_chart& pattern_basis,
    const graph& source,const graph& observations,const graph& witness,
    const uint64_t* map,size_t map_count,uint64_t checked_total,
    memory_budget& query,dag_witness_tension_limits limits,
    buffer<dag_witness_tension_row>& rows,dag_witness_tension_metrics& m,error& err,ogi::stop_token stop) noexcept {
  const auto sn=source.nodes.size(),se=source.edges.size(),wn=witness.nodes.size(),we=witness.edges.size();
  uint64_t map_bytes{},cells{};dag_fitch_chart_metrics basis{};
  if(!finite(limits.max_work)||!finite(limits.max_source_nodes)||!finite(limits.max_source_edges)||
     !finite(limits.max_witness_nodes)||!finite(limits.max_patterns)||!finite(limits.max_rows)||checked_total==none||
     !source.finalized||!source.memory||!observations.finalized||!observations.memory||!witness.finalized||!witness.memory||
     !sn||source.root>=sn||!wn||witness.root>=wn||map_count!=wn||!map||
     reinterpret_cast<uintptr_t>(map)%alignof(uint64_t)||!checked_mul(map_count,sizeof(uint64_t),map_bytes)||
     map_bytes>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(map)||
     &query==source.memory||&query==observations.memory||&query==witness.memory||!checked_mul(sn,4,cells)||cells>__SIZE_MAX__)
    return fail(err,errc::invalid_graph,0,"witness tension needs finite caps, explicit map and distinct QUERY");
  if(sn>limits.max_source_nodes||se>limits.max_source_edges||observations.nodes.size()>limits.max_source_nodes||
     observations.edges.size()>limits.max_source_edges||wn>limits.max_witness_nodes||wn>limits.max_rows)
    return fail(err,errc::resource_limit,0,"witness tension input exceeds caps");
  if(!pattern_basis.inspect(basis,err))return false;
  if(!basis.pattern_descriptors_ready||!pattern_basis.is_pattern_basis_for(source,observations)||basis.nodes!=sn||basis.edges!=se||basis.sites!=observations.reference_sequence.size)
    return fail(err,errc::invalid_graph,0,"witness tension requires complete original descriptors for these captured graphs");
  if(basis.patterns>limits.max_patterns)return fail(err,errc::resource_limit,0,"witness tension pattern cap exhausted");
  rows.clear();m={};err={};m.attempted=true;m.source_nodes=sn;m.source_edges=se;m.witness_nodes=wn;m.witness_edges=we;
  m.checked_witness_total=checked_total;m.sites=basis.sites;m.patterns=basis.patterns;const auto began=clock_ns();
  const auto copied_before=query.tracked_copy_bytes();
  meter work{m,limits,err,stop};
  const bool completed=[&]() noexcept {
    if(!work.check(0))return false;
    load_options validation{.memory=&query,.max_nodes=limits.max_source_nodes,.max_edges=limits.max_source_edges};
    const auto validation_began=clock_ns();validation_metrics tree{};
    const bool valid=validate_semantics(source,validation,err)&&validate_semantics(observations,validation,err)&&
      validate_semantics(witness,validation,err,&tree);m.validation_ns+=clock_ns()-validation_began;
    if(!valid)return false;
    if(!tree.tree_fast_path||we!=wn-1||witness.nodes[witness.root].outgoing_count!=1)
      return fail(err,errc::invalid_graph,0,"witness tension requires ordinary complete TREE");
    buffer<uint64_t> source_leaves{query,true},observation_leaves{query,true},witness_leaves{query,true};
    buffer<uint64_t> reverse{query,true},position{query,true},parents{query,true};buffer<uint8_t> selected{query,true};
    buffer<frame> stack{query,true};buffer<costs> plane{query,true};buffer<dag_fitch_chart_pattern_descriptor> patterns{query,true};
    struct payload_observer {
      dag_witness_tension_metrics& m;const buffer<uint64_t>& a;const buffer<uint64_t>& b;const buffer<uint64_t>& c;
      const buffer<uint64_t>& d;const buffer<uint64_t>& e;const buffer<uint64_t>& f;const buffer<uint8_t>& g;
      const buffer<frame>& h;const buffer<costs>& i;const buffer<dag_fitch_chart_pattern_descriptor>& j;
      ~payload_observer(){m.scratch_payload_bytes=(a.capacity()+b.capacity()+c.capacity()+d.capacity()+e.capacity()+f.capacity())*sizeof(uint64_t)+
        g.capacity()+h.capacity()*sizeof(frame)+i.capacity()*sizeof(costs)+j.capacity()*sizeof(dag_fitch_chart_pattern_descriptor);}
    } payload{m,source_leaves,observation_leaves,witness_leaves,reverse,position,parents,selected,stack,plane,patterns};
    if(!profile(source,source_leaves,work)||!profile(observations,observation_leaves,work)||!profile(witness,witness_leaves,work)||
       !same_reference(source,observations,work)||!same_reference(source,witness,work))return false;
    if(source_leaves.size()!=observation_leaves.size()||source_leaves.size()!=witness_leaves.size()||source_leaves.size()!=basis.leaves)
      return fail(err,errc::invalid_graph,0,"witness tension leaf universes differ");
    m.leaves=source_leaves.size();
    for(size_t i=0;i<source_leaves.size();++i)
      if(!same_leaf(source,source_leaves[i],observations,observation_leaves[i],work)||
         !same_leaf(source,source_leaves[i],witness,witness_leaves[i],work))return false;
    if(!work.initialize(reverse,sn,sn,m.preparation_work)||!work.initialize(position,wn,wn,m.preparation_work)||
       !work.initialize(parents,wn,wn,m.preparation_work)||!work.initialize(selected,se,se,m.preparation_work))return false;
    for(auto& id:reverse)id=none;for(auto& id:position)id=none;for(auto& id:parents)id=none;
    for(uint64_t id=0;id<wn;++id){if(!work.take(1,m.preparation_work))return false;
      if(map[id]>=sn||reverse[map[id]]!=none||source.nodes[map[id]].kind!=witness.nodes[id].kind)
        return fail(err,errc::invalid_graph,id,"witness tension map is not unique/kind-preserving");
      reverse[map[id]]=id;
      if(witness.nodes[id].kind==node_kind::leaf&&!same_leaf(source,map[id],witness,id,work))return false;
    }
    if(map[witness.root]!=source.root)return fail(err,errc::invalid_graph,0,"witness tension UA mapping differs");
    for(uint64_t id=0;id<we;++id){if(!work.take(1,m.preparation_work))return false;const auto& edge=witness.edges[id];
      if(edge.child==witness.root||parents[edge.child]!=none)return fail(err,errc::invalid_graph,id,"witness tension TREE repeats a parent");
      parents[edge.child]=edge.parent;const auto& parent=source.nodes[map[edge.parent]];uint64_t found=none;
      for(uint64_t at=0;at<parent.outgoing_count;++at){if(!work.take(1,m.preparation_work))return false;
        const auto sid=source.outgoing[parent.outgoing_begin+at];if(source.edges[sid].child==map[edge.child]){found=sid;break;}}
      if(found==none)return fail(err,errc::invalid_graph,id,"witness tension TREE edge is outside grammar");
      selected[found]=1;
    }
    for(uint64_t id=0;id<wn;++id){if(!work.take(1,m.preparation_work))return false;const auto& n=source.nodes[map[id]];uint64_t groups{};
      for(uint64_t at=0;at<n.outgoing_count;){const auto group=source.edges[source.outgoing[n.outgoing_begin+at]].clade;uint64_t count{};
        do{if(!work.take(1,m.preparation_work))return false;count+=selected[source.outgoing[n.outgoing_begin+at++]];
        }while(at<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+at]].clade==group);
        if(count!=1)return fail(err,errc::invalid_graph,id,"witness tension production does not select each group exactly once");++groups;
      }
      if(groups!=witness.nodes[id].outgoing_count)return fail(err,errc::invalid_graph,id,"witness tension selected degree differs");
    }
    if(!work.check(wn)||!rows.reserve(wn,err)||!stack.reserve(wn,err))return false;
    const auto enter=[&](uint64_t id) noexcept {
      if(!work.take(1,m.output_work))return false;
      if(position[id]!=none)return fail(err,errc::invalid_graph,id,"witness tension preorder repeats node");
      position[id]=rows.size();const auto& n=witness.nodes[id];const bool ua=id==witness.root;
      const bool root=!ua&&parents[id]==witness.root;const bool leaf=n.kind==node_kind::leaf;
      if(!rows.push({uint64_t(rows.size()),id,map[id],parents[id],1,uint64_t(leaf),0,ua,leaf,root,!ua&&!root&&!leaf,false},err)||
         !stack.push({id,0},err))return false;
      if(!leaf)++m.clamps;return true;
    };
    if(!enter(witness.root))return false;
    while(!stack.empty()){if(!work.take(1,m.preparation_work))return false;auto& f=stack[stack.size()-1];const auto& n=witness.nodes[f.node];
      if(f.next<n.outgoing_count){const auto child=witness.edges[witness.outgoing[n.outgoing_begin+f.next++]].child;if(!enter(child))return false;}
      else{const auto id=f.node;stack.pop();const auto parent=parents[id];if(parent!=none){auto& p=rows[position[parent]];const auto& c=rows[position[id]];
          if(!sum(p.subtree_nodes,c.subtree_nodes,err)||!sum(p.subtree_leaves,c.subtree_leaves,err))return false;}}
    }
    if(rows.size()!=wn)return fail(err,errc::invalid_graph,0,"witness tension preorder misses nodes");m.rows=rows.size();
    if(!work.initialize(patterns,size_t(m.patterns),m.patterns,m.preparation_work))return false;
    size_t copied{};if(!pattern_basis.copy_patterns(0,patterns.data(),patterns.size(),copied,err))return false;
    if(copied!=patterns.size())return fail(err,errc::invalid_graph,0,"witness tension pattern descriptors incomplete");
    uint64_t weight_sum{},previous_site{};
    for(size_t i=0;i<patterns.size();++i){if(!work.take(1,m.preparation_work))return false;const auto& p=patterns[i];
      if(p.pattern!=i||!p.weight||p.reference>3||p.representative_site<=previous_site||p.representative_site>m.sites||
         nucleotide(observations.strings[observations.reference_sequence.offset+p.representative_site-1])!=p.reference)
        return fail(err,errc::invalid_graph,i,"witness tension pattern descriptor invalid");
      previous_site=p.representative_site;if(!sum(weight_sum,p.weight,err))return false;
    }
    if(weight_sum!=m.sites)return fail(err,errc::invalid_graph,0,"witness tension pattern weights do not cover reference");
    if(!work.initialize(plane,sn,cells,m.preparation_work))return false;m.initialized=true;
    for(size_t pi=0;pi<patterns.size();++pi){const auto& p=patterns[pi];
      for(size_t ti=source.topological.size();ti;--ti){if(!work.take(1,m.initial_dp_work))return false;const auto id=source.topological[ti-1];
        if(source.nodes[id].kind==node_kind::leaf){bool present{};int32_t state{};genome_work read{};
          if(!source.genome_storage.lookup(source.nodes[id].genome,int32_t(p.representative_site),present,state,err,&read))return false;
          uint64_t reads=read.branch_visits;if(!sum(reads,read.leaf_visits,err)||!work.take(reads,m.initial_dp_work)||!work.take(4,m.initial_dp_work))return false;
          if(!present)state=p.reference;if(state<0||state>3)return fail(err,errc::unsupported,id,"witness tension observed state invalid");
          for(unsigned s=0;s<4;++s)plane[id].value[s]=s==unsigned(state)?0:none;
        }else if(!relaxed_node(source,id,plane,work))return false;
      }
      auto root=plane[source.root].value[p.reference];uint64_t weighted{};
      if(!checked_mul(root,p.weight,weighted)||!sum(m.initial_lower_bound,weighted,err))
        return err.code!=errc::none?false:fail(err,errc::overflow,pi,"witness tension weighted initial bound overflows");
      for(auto& row:rows){if(row.is_leaf)continue;
        if(!work.take(1,m.clamp_work)||!fixed_node(witness,row.witness_node,map,plane,work))return false;++m.pattern_clamps;
        for(auto parent=parents[row.witness_node];parent!=none;parent=parents[parent]){
          if(!work.take(1,m.clamp_work)||!fixed_node(witness,parent,map,plane,work))return false;++m.ancestor_updates;
        }
        const auto next=plane[source.root].value[p.reference];
        if(next<root)return fail(err,errc::invalid_graph,row.witness_node,"witness clamp decreased relaxed root bound");
        if(!checked_mul(next-root,p.weight,weighted)||!sum(row.tau,weighted,err))
          return err.code!=errc::none?false:fail(err,errc::overflow,pi,"witness tension weighted marginal overflows");
        root=next;
      }
      if(!checked_mul(root,p.weight,weighted)||!sum(m.final_clamped_total,weighted,err))
        return err.code!=errc::none?false:fail(err,errc::overflow,pi,"witness tension weighted final total overflows");
      ++m.patterns_completed;
    }
    if((basis.relaxation_complete&&m.initial_lower_bound!=basis.relaxed_lower_bound)||m.final_clamped_total!=checked_total||m.initial_lower_bound>checked_total)
      return fail(err,errc::invalid_graph,0,"witness tension relaxed/final bound disagrees with checked witness or available relaxation");
    for(const auto& row:rows)if(!work.take(1,m.output_work)||!sum(m.tau_sum,row.tau,err))return false;
    if(m.tau_sum!=checked_total-m.initial_lower_bound)return fail(err,errc::invalid_graph,0,"witness tension does not telescope");
    if(!work.take(wn,m.output_work))return false;
    for(auto& row:rows)row.complete=true;
    m.pattern_basis_relaxation_checked=basis.relaxation_complete;
    m.witness_total_verified=m.telescoping_verified=m.completed=true;return true;
  }();
  m.total_ns=clock_ns()-began;m.rows=rows.size();m.copy_bytes=query.tracked_copy_bytes()-copied_before;
  if(!completed&&m.stop==dag_witness_tension_stop::none){
    m.stop=err.code==errc::resource_limit?dag_witness_tension_stop::memory_limit:
      err.code==errc::unsupported?dag_witness_tension_stop::unsupported:dag_witness_tension_stop::invalid;
  }
  return completed;
}
} // namespace ogi_phylo
