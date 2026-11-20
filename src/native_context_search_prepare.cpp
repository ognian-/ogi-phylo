#include "native_context_search_internal.hpp"
#include <ogi/ranges.hpp>

namespace ogi_phylo::native_context_detail {
namespace {
text_ref name(const graph& g,const node& n) noexcept {return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;}
uint64_t minimum4(const uint64_t* p) noexcept {auto x=p[0];for(unsigned s=1;s<4;++s)if(p[s]<x)x=p[s];return x;}
uint64_t message(const uint64_t* p,unsigned s) noexcept {const auto m=minimum4(p);return p[s]<m+1?p[s]:m+1;}
}
state::state(const graph& w,uint64_t t,memory_budget& o,memory_budget& s,native_context_limits l,
    native_context_report& r,error& e,ogi::stop_token stop) noexcept:
  witness{w},target{t},owner{o},scratch{s},limits{l},report{r},err{e},cancellation{stop},
  witness_logical{o,true},witness_local{o,true},local_witness{o,true},leaf_ids{o,true},leaf_ordinal{o,true},path{o,true},
  member{o,true},raw_masks{o,true},raw_outside{o,true},boundary_masks{o,true},raw_weights{o,true},active_rows{o,true},patterns{o,true},words{o,true},
  leaf_planes{o,true},outside_planes{o,true},column_weights{o,true},identity{o,true},nodes{o,true},best_nodes{o,true},
  masks{o,true},trial_masks{o,true},costs{o,true},trial_costs{o,true},dirty{o,true},done{o,true},dirty_list{o,true},
  remaining{o,true},queue{o,true},pool{o,true},key{o,true},keys{o,true},key_offsets{o,true},key_counts{o,true},minimum{o,true},sort_children{o,true},outcomes{l.outcomes},began{clock_ns()}{}
bool state::arithmetic(uint64_t& a,uint64_t b) noexcept {return checked_add(a,b,a)||fail(err,errc::overflow,a,"native context sum overflows");}
bool state::take(uint64_t n) noexcept {
  if(halted)return false;
  if(cancellation.stop_requested()){halted=true;report.cancelled=true;report.stop=native_context_stop::cancelled;return fail(err,errc::unsupported,report.work,"native context cancelled");}
  if(n>limits.max_work-report.work){halted=true;report.stop=native_context_stop::work_limit;return fail(err,errc::resource_limit,report.work,"native context WORK exhausted");}
  report.work+=n;(preparing?report.preparation_work:report.search_work)+=n;return true;
}
bool state::boundary() noexcept {
  if(!take(0))return false;
  if(!preparing&&report.accepted>=limits.max_accepts){halted=true;report.stop=native_context_stop::accept_limit;return fail(err,errc::resource_limit,report.accepted,"native context accept allowance exhausted");}
  if(limits.max_scan_ns&&clock_ns()-began>=limits.max_scan_ns){halted=true;report.stop=native_context_stop::time_limit;return fail(err,errc::resource_limit,report.work,"native context soft time allowance exhausted");}return true;
}
uint64_t state::draw(uint64_t bound) noexcept {
  const auto threshold=uint64_t(-bound)%bound;
  for(;;){rng+=0x9e3779b97f4a7c15ULL;auto z=rng;z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;z^=z>>31;if(z>=threshold)return z%bound;}
}
bool state::prepare(bool boundary_only) noexcept {
  if(!take(0))return false;
  const auto& w=witness;const auto wn=w.nodes.size();
  load_options intake{.memory=&owner,.max_nodes=limits.max_nodes,.max_edges=w.edges.size()};validation_metrics valid{};
  if(wn>limits.max_nodes)return fail(err,errc::resource_limit,wn,"native context input node cap exceeded");
  if(!validate_semantics(w,intake,err,&valid)||!valid.tree_fast_path)return err.code!=errc::none?false:fail(err,errc::unsupported,0,"native context requires an ordinary TREE");
  if(w.root>=wn||w.nodes[w.root].kind!=node_kind::ua||w.nodes[w.root].outgoing_count!=1)return fail(err,errc::unsupported,0,"native context requires one ordinary UA attachment");
  const auto real=w.edges[w.outgoing[w.nodes[w.root].outgoing_begin]].child;
  if(target>=wn||target==w.root||target==real||w.nodes[target].kind!=node_kind::inner)return fail(err,errc::invalid_graph,target,"native context target must be a proper inner clade");
  if(!witness_logical.resize(wn,err)||!witness_local.resize(wn,err)||!leaf_ordinal.resize(wn,err)||!member.resize(wn,err))return false;
  for(size_t n=0;n<wn;++n){if(!take())return false;witness_logical[n]=witness_local[n]=leaf_ordinal[n]=none;}
  if(!queue.push(target,err))return false;
  for(size_t at=0;at<queue.size();++at){
    if(!take())return false;const auto id=queue[at];if(member[size_t(id)])return fail(err,errc::invalid_graph,id,"native context target repeats a member");
    member[size_t(id)]=1;witness_local[size_t(id)]=local_witness.size();if(!local_witness.push(id,err))return false;const auto& n=w.nodes[id];
    if(n.kind==node_kind::leaf){leaf_ordinal[size_t(id)]=leaf_ids.size();if(!leaf_ids.push(id,err))return false;}
    else if(!n.outgoing_count)return fail(err,errc::invalid_graph,id,"native context inner node is empty");
    for(uint64_t j=0;j<n.outgoing_count;++j){if(!take()||!queue.push(w.edges[w.outgoing[n.outgoing_begin+j]].child,err))return false;}
  }
  queue.clear();report.target=target;report.target_nodes=local_witness.size();report.target_leaves=leaf_ids.size();
  if(leaf_ids.size()<2||leaf_ids.size()>limits.max_target_leaves)return fail(err,errc::unsupported,leaf_ids.size(),"native context target leaf count outside declared scope");
  uint64_t twice{};if(!checked_mul(leaf_ids.size(),2,twice)||!checked_add(local_witness.size(),twice,slots)||slots>__SIZE_MAX__)return fail(err,errc::overflow,0,"native context local extent overflows");
  uint64_t maximum_nodes{},maximum_score{};if(!checked_add(wn,twice,maximum_nodes)||!checked_mul(maximum_nodes,w.reference_sequence.size,maximum_score)||maximum_score>=infinity)return fail(err,errc::overflow,0,"native context score extent exceeds finite arithmetic");
  if(!boundary_only){
  if(!identity.resize(size_t(slots),err)||!nodes.resize(size_t(slots),err)||!best_nodes.resize(size_t(slots),err))return false;
  for(size_t n=0;n<local_witness.size();++n){const auto id=local_witness[n];const auto& original=w.nodes[id];auto& out=identity[n];out.active=true;if(original.kind==node_kind::leaf)out.witness_leaf=id;
    for(uint64_t j=0;j<original.outgoing_count;++j){const auto child=witness_local[size_t(w.edges[w.outgoing[original.outgoing_begin+j]].child)];auto& c=identity[size_t(child)];c.parent=n;c.previous=out.last;if(out.last!=none)identity[size_t(out.last)].next=child;else out.first=child;out.last=child;++out.children;}}
  identity_root=witness_local[size_t(target)];root=identity_root;
  }
  rs_score_metrics observed{};const bool observed_ok=observations.initialize(w,intake,{limits.max_work-report.work},observed,err);
  if(observed.work>limits.max_work-report.work)return fail(err,errc::invalid_graph,observed.work,"native context observation WORK exceeds its allowance");
  report.work+=observed.work;report.preparation_work+=observed.work;
  if(!observed_ok){if(cancellation.stop_requested()){report.cancelled=true;report.stop=native_context_stop::cancelled;}return false;}
  report.classes=observations.class_count();if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"native context class cap exceeded");
  buffer<uint64_t> all_leaves{scratch,true};
  for(uint64_t n=0;n<wn;++n)if(w.nodes[n].kind==node_kind::leaf){const auto& leaf=w.nodes[n];if(leaf.sample_count>1||(!leaf.sample_count&&(!leaf.compat_sample_present||!leaf.compat_sample.size)))return fail(err,errc::unsupported,n,"native context requires unique singly named uncondensed terminals");if(!all_leaves.push(n,err))return false;}
  if(all_leaves.size()!=observations.leaf_count())return fail(err,errc::unsupported,0,"native context condensed observation count differs");
  for(uint64_t l=0;l<observations.leaf_count();++l){const auto wanted=observations.name(l);uint64_t found=none;for(const auto n:all_leaves){if(!take(wanted.size+1))return false;if(w.text_equal(name(w,w.nodes[n]),wanted)){if(found!=none)return fail(err,errc::unsupported,n,"native context repeated terminal name");found=n;}}if(found==none)return fail(err,errc::invalid_graph,l,"native context original terminal not found");witness_logical[size_t(found)]=l;}
  for(auto id=target;id!=w.root;){if(!take()||!path.push(id,err))return false;const auto& n=w.nodes[id];if(n.incoming_count!=1)return fail(err,errc::invalid_graph,id,"native context target ancestry is not a TREE");id=w.edges[w.incoming[n.incoming_begin]].parent;}
  uint64_t raw_cells{};if(!checked_mul(report.classes,leaf_ids.size(),raw_cells)||raw_cells>__SIZE_MAX__)return fail(err,errc::overflow,0,"native context pattern extent overflows");
  if(!raw_outside.resize(size_t(report.classes),err)||(!boundary_only&&(!raw_masks.resize(size_t(raw_cells),err)||!raw_weights.resize(size_t(report.classes),err))))return false;
  buffer<uint64_t> dp{scratch,true};uint64_t dp_cells{};if(!checked_mul(wn,4,dp_cells)||dp_cells>__SIZE_MAX__||!dp.resize(size_t(dp_cells),err))return false;
  uint64_t whole_identity{};
  for(uint64_t cl=0;cl<report.classes;++cl){
    if(!boundary())return false;const auto* info=observations.class_info(cl);if(!info||!info->weight)return fail(err,errc::invalid_graph,cl,"native context observation class is absent");if(!boundary_only)raw_weights[size_t(cl)]=info->weight;
    for(size_t at=w.topological.size();at-- >0;){const auto id=w.topological[at];const auto& n=w.nodes[id];auto* value=dp.data()+4*id;
      if(n.kind==node_kind::leaf){uint8_t mask{};if(!observations.mask(witness_logical[size_t(id)],info->representative_site,mask,err))return false;if(!mask||(mask&(mask-1)))return fail(err,errc::unsupported,id,"native context currently requires concrete singleton leaf observations");for(unsigned s=0;s<4;++s)value[s]=(mask&(1u<<s))?0:infinity;if(!boundary_only&&member[size_t(id)])raw_masks[size_t(cl*leaf_ids.size()+leaf_ordinal[size_t(id)])]=mask;if(!take(4))return false;}
      else for(unsigned s=0;s<4;++s){value[s]=0;for(uint64_t j=0;j<n.outgoing_count;++j){if(!take(4))return false;const auto child=w.edges[w.outgoing[n.outgoing_begin+j]].child;value[s]+=message(dp.data()+4*child,s);}}
    }
    uint64_t identity_contribution{};if(!checked_mul(dp[size_t(w.root*4+info->reference)],info->weight,identity_contribution)||!arithmetic(whole_identity,identity_contribution))return false;
    uint64_t outside[4]{};for(unsigned s=0;s<4;++s)outside[s]=s==info->reference?0:infinity;auto parent=w.root;
    for(size_t step=path.size();step-- >0;){const auto child=path[step];const auto& p=w.nodes[parent];uint64_t joined[4]{};for(unsigned s=0;s<4;++s){joined[s]=outside[s];for(uint64_t j=0;j<p.outgoing_count;++j){const auto sibling=w.edges[w.outgoing[p.outgoing_begin+j]].child;if(sibling==child)continue;if(!take(4))return false;joined[s]+=message(dp.data()+4*sibling,s);}}for(unsigned s=0;s<4;++s)outside[s]=message(joined,s);parent=child;}
    const auto constant=minimum4(outside);uint8_t outside_mask{};for(unsigned s=0;s<4;++s)if(outside[s]==constant)outside_mask|=uint8_t(1u<<s);raw_outside[size_t(cl)]=outside_mask;uint64_t weighted_constant{};
    // Keep raw exterior minima separate from the search-only invariant folding.
    if(!checked_mul(constant,info->weight,weighted_constant)||!arithmetic(outside_constant,weighted_constant)||!arithmetic(report.baseline_constant,weighted_constant))return false;
    if(boundary_only){
      const auto* inside=dp.data()+4*target;const auto local_min=minimum4(inside);uint8_t local_mask{};
      for(unsigned s=0;s<4;++s)if(inside[s]==local_min)local_mask|=uint8_t(1u<<s);
      if(constant+local_min+uint64_t(!(local_mask&outside_mask))!=dp[size_t(w.root*4+info->reference)])
        return fail(err,errc::invalid_graph,cl,"native context boundary disagrees with whole-tree DP");
      continue;
    }
    const auto first=raw_masks[size_t(cl*leaf_ids.size())];bool invariant=true;for(size_t l=1;l<leaf_ids.size();++l){if(!take())return false;if(raw_masks[size_t(cl*leaf_ids.size()+l)]!=first)invariant=false;}
    if(invariant){if(!(first&outside_mask)&&!arithmetic(report.baseline_constant,info->weight))return false;}else if(!active_rows.push(cl,err))return false;
  }
  if(boundary_only){
    if(!boundary_masks.resize(size_t(w.reference_sequence.size),err))return false;
    for(uint64_t site=1;site<=w.reference_sequence.size;++site){
      if(!take())return false;const auto cl=observations.site_class(site);
      if(cl>=raw_outside.size()||!raw_outside[size_t(cl)]||raw_outside[size_t(cl)]>15)
        return fail(err,errc::invalid_graph,site,"native context original column has no exact outside response");
      boundary_masks[size_t(site-1)]=raw_outside[size_t(cl)];
    }
    report.initial_score=report.score=whole_identity;report.prepared=true;preparing=false;return true;
  }
  ogi::heap_sort_in_place(active_rows.begin(),active_rows.end(),[&](uint64_t a,uint64_t b){if(!take())return false;for(size_t l=0;l<leaf_ids.size();++l){if(!take())return false;const auto x=raw_masks[size_t(a*leaf_ids.size()+l)],y=raw_masks[size_t(b*leaf_ids.size()+l)];if(x!=y)return x<y;}return raw_outside[size_t(a)]<raw_outside[size_t(b)];});if(halted)return false;
  for(const auto cl:active_rows){if(!take())return false;bool equal=!patterns.empty();if(equal){const auto old=patterns[patterns.size()-1].row;equal=raw_outside[size_t(old)]==raw_outside[size_t(cl)];for(size_t l=0;equal&&l<leaf_ids.size();++l){if(!take())return false;equal=raw_masks[size_t(old*leaf_ids.size()+l)]==raw_masks[size_t(cl*leaf_ids.size()+l)];}}if(equal){if(!arithmetic(patterns[patterns.size()-1].weight,raw_weights[size_t(cl)]))return false;}else if(!patterns.push({cl,raw_weights[size_t(cl)]},err))return false;}
  ogi::heap_sort_in_place(patterns.begin(),patterns.end(),[&](const pattern& a,const pattern& b){if(!take())return false;return a.weight!=b.weight?a.weight>b.weight:a.row<b.row;});if(halted)return false;
  report.active_patterns=patterns.size();word_count=(patterns.size()+63)/64;report.pattern_words=word_count;uint64_t leaf_cells{},node_cells{};
  if(!checked_mul(leaf_ids.size(),4*word_count,leaf_cells)||!checked_mul(slots,4*word_count,node_cells)||leaf_cells>__SIZE_MAX__||node_cells>__SIZE_MAX__)return fail(err,errc::overflow,0,"native context mask plane overflows");
  if(!words.resize(size_t(word_count),err)||!column_weights.resize(patterns.size(),err)||!leaf_planes.resize(size_t(leaf_cells),err)||!outside_planes.resize(size_t(4*word_count),err)||!masks.resize(size_t(node_cells),err)||!trial_masks.resize(size_t(node_cells),err))return false;
  for(size_t c=0;c<patterns.size();++c){const auto p=patterns[c];const auto widx=c/64;const auto bit=uint64_t{1}<<(c%64);auto& meta=words[widx];if(!meta.valid)meta.uniform=p.weight;else if(meta.uniform!=p.weight)meta.uniform=0;meta.valid|=bit;column_weights[c]=p.weight;
    for(unsigned s=0;s<4;++s){if(raw_outside[size_t(p.row)]&(1u<<s))outside_planes[size_t(s*word_count+widx)]|=bit;for(size_t l=0;l<leaf_ids.size();++l){if(!take())return false;if(raw_masks[size_t(p.row*leaf_ids.size()+l)]&(1u<<s))leaf_planes[size_t((l*4+s)*word_count+widx)]|=bit;}}}
  if(!costs.resize(size_t(slots),err)||!trial_costs.resize(size_t(slots),err)||!dirty.resize(size_t(slots),err)||!done.resize(size_t(slots),err)||!remaining.resize(size_t(slots),err)||!minimum.resize(size_t(slots),err)||!dirty_list.reserve(size_t(slots),err)||!queue.reserve(size_t(slots),err)||!pool.reserve(size_t(slots),err)||!key.reserve(size_t(slots*2),err)||!sort_children.reserve(size_t(slots),err))return false;
  report.engine=limits.engine==native_context_engine::automatic?(leaf_ids.size()<=50?native_context_engine::full:native_context_engine::incremental):limits.engine;
  limits.starts=limits.starts?limits.starts:(report.engine==native_context_engine::full?8:5);limits.rounds=limits.rounds?limits.rounds:(report.engine==native_context_engine::full?20:12);if(limits.starts>native_context_max_starts)return fail(err,errc::invalid_graph,limits.starts,"native context starts exceed fixed report capacity");report.requested_starts=limits.starts;
  ogi::copy(identity,nodes.begin());owner.note_copy(slots*sizeof(local_node));if(!arithmetic(report.copy_bytes,slots*sizeof(local_node)))return false;if(!initialize_cache())return false;
  if(current_score!=whole_identity)return fail(err,errc::invalid_graph,current_score,"native context factorization disagrees with original whole-tree DP");best_score=current_score;best_root=root;
  ogi::copy(nodes,best_nodes.begin());owner.note_copy(slots*sizeof(local_node));if(!arithmetic(report.copy_bytes,slots*sizeof(local_node)))return false;report.initial_score=report.score=best_score;report.prepared=true;preparing=false;return true;
}
}
