#include <ogi_phylo/rs_local_spr_search.hpp>
#include "rs_locus_trajectory_internal.hpp"
#include "rs_context_internal.hpp"
#include "rs_context_owner.hpp"
#include "rs_fold_internal.hpp"
#include "rs_spr_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_local_spr_execution_internal.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include "rs_local_endpoint_decode_internal.hpp"
#include "rs_local_spr_search_internal.hpp"
#include "rs_local_contributor_search.hpp"
#include "rs_local_refinement_search_internal.hpp"
#include "rs_local_nni_response_internal.hpp"
#include "rs_local_start_internal.hpp"
#include "rs_local_experiment_internal.hpp"
#include <ogi/fallible_sort_u64.hpp>
#include <ogi/intrusive_ref_count.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::cost_row;
using rs_context_detail::meter;
using rs_context_detail::sum_cost;
using rs_local_spr_execution_detail::close_context;
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,amount,next))return fail(err,errc::overflow,0,"RS local SPR counter overflows");
  value=next;return true;
}
rs_status failure(const error& err) noexcept {
  return err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
}
// These nonoverlapping phase buckets partition one already bounded WORK
// counter, so every bucket and its increment are bounded by that total.
struct phase_charge {
  uint64_t& total;uint64_t& bucket;uint64_t before;
  phase_charge(uint64_t& value,uint64_t& phase) noexcept:total{value},bucket{phase},before{value}{}
  ~phase_charge(){bucket+=total-before;}
};
// Only complete cuts publish this process-local cursor. No numerical plane,
// invocation-local plan or target span escapes a scan call.
struct spr_cut_cursor {
  memory_budget* memory{};
  uint64_t next{},cuts{},moves{};
  bool yielded{};
};
}

struct rs_local_spr::state {
  memory_budget* owner{};memory_budget* scratch{};
  rs_context context{};
  rs_context_detail::fixed_tree tree;
  buffer<uint64_t> order,enter,leave,subtree,path;
  buffer<uint8_t> patched;
  buffer<rs_context_detail::message> compact;
  buffer<cost_row> raw,frozen,prune;
  buffer<uint64_t> targets,totals;
  buffer<uint64_t> active_patterns;
  buffer<rs_local_spr_invariant_pattern> invariant_patterns;
  const state* borrowed_patterns{};
  uint64_t numeric_stride{};
  bool factor_policy{},nni_mode{};
  // The immutable complete member descriptor scopes every per-call key bank.
  // Dynamic node sets/nearest ancestry belong only to the current local tree.
  buffer<uint64_t> bound_cuts,bound_offsets,bound_members,protected_sets,protected_order;
  buffer<uint64_t> node_sets,protected_ancestor,eligible_counts;
  buffer<uint8_t> protection_marks;
  uint64_t protection_words{};
  rs_local_spr_protection_metrics protection{};
  rs_local_spr_preparation_metrics metrics{};
  bool ready{};
  explicit state(memory_budget& owned,memory_budget& work) noexcept
    :owner{&owned},scratch{&work},tree{owned},order{owned},enter{owned},leave{owned},subtree{owned},path{work,true},
     patched{work,true},compact{work,true},raw{work,true},frozen{work,true},prune{work,true},
     targets{work,true},totals{work,true},active_patterns{owned},invariant_patterns{owned},
     bound_cuts{owned},bound_offsets{owned},bound_members{owned},
     protected_sets{owned},protected_order{owned},node_sets{work,true},protected_ancestor{work,true},
     eligible_counts{work,true},protection_marks{work,true}{}
  const state& pattern_owner() const noexcept {return borrowed_patterns?*borrowed_patterns:*this;}
  uint64_t pattern_count() const noexcept {return metrics.patterns.active_classes;}
  uint64_t pattern_class(uint64_t ordinal) const noexcept {
    return metrics.patterns.enabled?pattern_owner().active_patterns[size_t(ordinal)]:ordinal;
  }
  ogi::span<const uint64_t> pattern_map() const noexcept {
    const auto& selected=pattern_owner().active_patterns;
    return metrics.patterns.enabled?ogi::span<const uint64_t>{selected.data(),selected.size()}:
      ogi::span<const uint64_t>{};
  }
  rs_local_spr_pattern_metrics pattern_observation() const noexcept {
    auto out=metrics.patterns;out.classification_work=out.mask_reads=out.copy_bytes=0;
    out.reused=out.prepared;return out;
  }
  bool prepare_patterns(const rs_fold& source,uint64_t classes,meter& work,
      rs_local_spr_pattern_metrics& out) noexcept {
    out={};out.enabled=true;out.classes=classes;
    const auto begin=work.work;buffer<uint8_t> intersections{*owner,true};
    const auto copied=[&](uint64_t bytes) noexcept {
      if(!add(out.copy_bytes,bytes,work.err))return false;
      owner->note_copy(bytes);return true;
    };
    const bool complete=[&]() noexcept {
      if(classes>__SIZE_MAX__)return fail(work.err,errc::overflow,classes,"RS local pattern extent overflows");
      if(!work.take()||!intersections.reserve(size_t(classes),work.err))return false;
      for(uint64_t c=0;c<classes;++c){
        if(!work.take())return false;
        const auto* cls=source.observations().class_info(c);const auto* outside=context.row(c);
        if(!cls||!outside||outside->class_id!=c||outside->representative_site!=cls->representative_site||
           outside->weight!=cls->weight||outside->reference!=cls->reference)
          return fail(work.err,errc::invalid_graph,c,"RS local pattern context identity differs");
        uint8_t intersection=15;
        for(const auto leaf:tree.members){
          uint8_t allowed{};
          if(!work.take()||!source.mask(leaf,cls->representative_site,allowed,work.err))return false;
          if(!allowed||allowed>15)return fail(work.err,errc::invalid_graph,leaf,"RS local pattern mask is invalid");
          if(!add(out.mask_reads,1,work.err))return false;
          intersection=uint8_t(intersection&allowed);
        }
        if(!work.take()||!intersections.push(intersection,work.err)||!copied(sizeof(uint8_t)))return false;
        if(!add(intersection?out.invariant_classes:out.active_classes,1,work.err))return false;
      }
      if(out.active_classes&&(!work.take()||!active_patterns.reserve(size_t(out.active_classes),work.err)))return false;
      if(out.invariant_classes&&(!work.take()||!invariant_patterns.reserve(size_t(out.invariant_classes),work.err)))return false;
      for(uint64_t c=0;c<classes;++c){
        if(!work.take())return false;
        const auto intersection=intersections[size_t(c)];
        if(!intersection){
          if(!work.take()||!active_patterns.push(c,work.err)||!copied(sizeof(uint64_t)))return false;
          continue;
        }
        rs_local_spr_invariant_pattern row{};row.class_id=c;cost_row response{};
        for(unsigned a=0;a<4;++a){
          if(!work.take())return false;
          row.attached[a]=response.cost[a]=uint64_t(!(intersection&(1u<<a)));
        }
        const auto* outside=context.row(c);
        if(!outside)return fail(work.err,errc::invalid_graph,c,"RS local invariant outside response is unavailable");
        if(!close_context(response,*outside,row.weighted_contribution,work))return false;
        uint64_t next{};
        if(!checked_add(out.constant_total,row.weighted_contribution,next))
          return fail(work.err,errc::overflow,c,"RS local invariant weighted total overflows");
        if(!work.take()||!invariant_patterns.push(row,work.err)||!copied(sizeof(row)))return false;
        out.constant_total=next;
      }
      return work.take(0);
    }();
    out.classification_work=work.work-begin;out.cancelled=work.cancelled;
    uint64_t active_bytes{},invariant_bytes{};
    if(!checked_mul(active_patterns.capacity(),sizeof(uint64_t),active_bytes)||
       !checked_mul(invariant_patterns.capacity(),sizeof(rs_local_spr_invariant_pattern),invariant_bytes)||
       (active_bytes&&!checked_add(active_bytes,16,active_bytes))||
       (invariant_bytes&&!checked_add(invariant_bytes,16,invariant_bytes))||
       !checked_add(active_bytes,invariant_bytes,out.capacity_bytes))
      return fail(work.err,errc::overflow,classes,"RS local profile capacity overflows");
    out.prepared=complete;return complete;
  }
  rs_local_spr_protection_metrics protection_observation() const noexcept {
    auto result=protection;result.work=result.binding_work+result.index_work+result.count_work;return result;
  }
  struct protection_scope {
    const state& source;rs_local_spr_protection_metrics& output;rs_local_spr_protection_metrics before{};
    protection_scope(const state& s,rs_local_spr_protection_metrics& out,bool include_preparation=false) noexcept
      :source{s},output{out},before{include_preparation?rs_local_spr_protection_metrics{}:s.protection_observation()}{}
    ~protection_scope(){
      output=source.protection_observation();
      output.work-=before.work;output.binding_work-=before.binding_work;output.index_work-=before.index_work;
      output.count_work-=before.count_work;output.rebuilds-=before.rebuilds;output.pair_tests-=before.pair_tests;
      output.excluded_pairs-=before.excluded_pairs;output.copy_bytes-=before.copy_bytes;
    }
  };
  uint64_t eligible_moves() const noexcept {
    return protection.enabled?protection.current_eligible_moves:metrics.moves;
  }
  uint64_t cut_moves(uint64_t cut) const noexcept {
    return protection.relevant?eligible_counts[size_t(cut)]:tree.nodes.size()-subtree[size_t(cut)]-2;
  }
  bool preserves(uint64_t cut,uint64_t target) const noexcept {
    return !protection.relevant||rs_spr_detail::preserves_clades(protected_ancestor[size_t(cut)],
      protected_ancestor[size_t(target)],cut,target,enter.data(),leave.data());
  }
  bool admitted(uint64_t cut,uint64_t target,meter& work,bool& allowed) noexcept {
    allowed=true;if(!protection.relevant)return true;
    phase_charge phase{work.work,protection.count_work};
    if(!work.take()){protection.cancelled|=work.cancelled;return false;}
    ++protection.pair_tests;allowed=preserves(cut,target);if(!allowed)++protection.excluded_pairs;return true;
  }
  bool protection_capacity(error& err) noexcept {
    uint64_t words{};
    const uint64_t capacities[]{bound_cuts.capacity(),bound_offsets.capacity(),bound_members.capacity(),
      protected_sets.capacity(),protected_order.capacity(),node_sets.capacity(),protected_ancestor.capacity(),eligible_counts.capacity()};
    for(const auto capacity:capacities)if(!add(words,capacity,err))return false;
    return (checked_mul(words,sizeof(uint64_t),protection.capacity_bytes)&&
      checked_add(protection.capacity_bytes,protection_marks.capacity(),protection.capacity_bytes))||
      fail(err,errc::overflow,0,"RS local protection capacity overflows");
  }
  bool rebuild_protection(meter& work) noexcept {
    if(!protection.enabled)return true;
    protection.counts_complete=protection.raw_empty=protection.no_eligible=false;
    protection.current_raw_moves=protection.current_eligible_moves=0;
    const auto completed=[&]() noexcept {
      if(!protection.relevant){
        if(!work.take(0))return false;
        protection.current_raw_moves=protection.current_eligible_moves=metrics.moves;
        protection.counts_complete=true;protection.raw_empty=protection.no_eligible=!metrics.moves;
        ++protection.rebuilds;return true;
      }
      {
        phase_charge phase{work.work,protection.index_work};
        for(auto& word:node_sets){if(!work.take())return false;word=0;}
        for(auto& marked:protection_marks){if(!work.take())return false;marked=0;}
        for(size_t id=tree.nodes.size();id-- >0;){
          if(!work.take())return false;
          const auto& node=tree.nodes[id];const auto first=id*size_t(protection_words);
          if(node.logical_leaf!=none){
            size_t lo{},hi=tree.members.size();
            while(lo<hi){if(!work.take())return false;const auto mid=lo+(hi-lo)/2;
              if(tree.members[mid]<node.logical_leaf)lo=mid+1;else hi=mid;}
            if(lo==tree.members.size()||tree.members[lo]!=node.logical_leaf)
              return fail(work.err,errc::invalid_graph,node.logical_leaf,"RS local protection leaf identity differs");
            node_sets[first+lo/64]=uint64_t{1}<<(lo%64);
          }else for(uint64_t side=0;side<node.child_count;++side){
            const auto child=tree.children[size_t(node.children_begin+side)];
            for(uint64_t word=0;word<protection_words;++word){
              if(!work.take())return false;
              const auto value=node_sets[size_t(child*protection_words+word)];
              if(node_sets[first+size_t(word)]&value)return fail(work.err,errc::invalid_graph,id,"RS local protection child sets overlap");
              node_sets[first+size_t(word)]|=value;
            }
          }
        }
        uint64_t found{};
        for(size_t id=0;id<tree.nodes.size();++id){
          size_t lo{},hi=protected_order.size();
          while(lo<hi){
            const auto mid=lo+(hi-lo)/2,set=protected_order[mid];int comparison{};
            for(uint64_t word=0;word<protection_words;++word){
              if(!work.take())return false;
              const auto a=node_sets[id*size_t(protection_words)+size_t(word)],b=protected_sets[size_t(set*protection_words+word)];
              if(a!=b){comparison=a<b?-1:1;break;}
            }
            if(!comparison){protection_marks[id]=1;++found;break;}
            if(comparison<0)hi=mid;else lo=mid+1;
          }
          if(!work.take())return false;
          protected_ancestor[id]=id?(protection_marks[size_t(tree.nodes[id].parent)]?
            tree.nodes[id].parent:protected_ancestor[size_t(tree.nodes[id].parent)]):none;
        }
        if(found!=protection.relevant)return fail(work.err,errc::invalid_graph,found,"RS local move lost an exact protected clade");
      }
      // NNI changes only its central clade. Exact marks above suffice;
      // quadratic SPR pair counts are deferred until an actual SPR escape.
      if(nni_mode){++protection.rebuilds;return work.take(0);}
      uint64_t eligible{},raw_total{};
      {
        phase_charge phase{work.work,protection.count_work};
        for(auto& count:eligible_counts)count=0;
        for(auto cut:order){
          if(!work.take())return false;
          if(!cut)continue;
          uint64_t raw_count{};
          for(auto target:order){
            if(!work.take())return false;
            if(!legal(cut,target))continue;
            ++raw_count;if(!add(raw_total,1,work.err))return false;
            ++protection.pair_tests;
            if(preserves(cut,target)){++eligible_counts[size_t(cut)];if(!add(eligible,1,work.err))return false;}
            else ++protection.excluded_pairs;
          }
          if(raw_count!=tree.nodes.size()-subtree[size_t(cut)]-2)
            return fail(work.err,errc::invalid_graph,cut,"RS protected raw cut geometry disagrees");
        }
        if(raw_total!=metrics.moves)return fail(work.err,errc::invalid_graph,raw_total,"RS protected raw neighborhood count differs");
        if(!work.take(0))return false;
      }
      protection.current_raw_moves=metrics.moves;protection.current_eligible_moves=eligible;
      protection.counts_complete=true;protection.raw_empty=!metrics.moves;protection.no_eligible=!eligible;
      ++protection.rebuilds;return true;
    }();
    protection.cancelled|=work.cancelled;return completed;
  }
  bool prepare_protection_storage(meter& work) noexcept {
    if(!protection.relevant)return rebuild_protection(work);
    uint64_t cells{};
    if(!checked_mul(tree.nodes.size(),protection_words,cells)||cells>__SIZE_MAX__)
      return fail(work.err,errc::overflow,0,"RS local protection plane extent overflows");
    if(!node_sets.resize(size_t(cells),work.err)||!protected_ancestor.resize(tree.nodes.size(),work.err)||
       !eligible_counts.resize(tree.nodes.size(),work.err)||!protection_marks.resize(tree.nodes.size(),work.err))return false;
    return protection_capacity(work.err)&&rebuild_protection(work);
  }
  bool bind_protection(const uint64_t* cuts,size_t count,meter& work) noexcept {
    protection.enabled=true;protection.requested=count;
    const auto owner_copies=owner->tracked_copy_bytes(),scratch_copies=scratch->tracked_copy_bytes();
    const auto bound=[&]() noexcept {
      {
        phase_charge phase{work.work,protection.binding_work};
        if(count&&!cuts)return fail(work.err,errc::invalid_graph,0,"RS local protection cut span is absent");
        if(!checked_add(tree.members.size(),63,protection_words))return fail(work.err,errc::overflow,0,"RS local protection word count overflows");
        protection_words/=64;
        if(!bound_cuts.reserve(count,work.err)||!bound_offsets.push(0,work.err))return false;
        for(size_t i=0;i<count;++i){if(!work.take()||!bound_cuts.push(cuts[i],work.err))return false;owner->note_copy(sizeof(uint64_t));}
        const auto compare=[](void* opaque,uint64_t a,uint64_t b,int& order) noexcept {
          auto& meter=*static_cast<rs_context_detail::meter*>(opaque);if(!meter.take())return false;order=a<b?-1:a>b?1:0;return true;};
        if(!ogi::fallible_sort_u64(bound_cuts.data(),bound_cuts.size(),compare,&work))return false;
        const auto* source=context.carrier_view(work.err);if(!source)return false;
        buffer<uint64_t> words{*scratch,true};if(!words.resize(size_t(protection_words),work.err))return false;
        size_t kept{};uint64_t last=none;
        for(size_t i=0;i<bound_cuts.size();++i){
          const auto cut=bound_cuts[i];if(i&&cut==last)continue;last=cut;
          if(!work.take())return false;
          const auto* node=source->node(cut);if(!node)return fail(work.err,errc::invalid_graph,cut,"RS local protection cut is not current");
          for(auto& word:words){if(!work.take())return false;word=0;}
          const auto members_begin=bound_members.size();
          uint64_t overlap{},members{};auto cursor=source->begin_clade(cut);uint64_t rank{};
          while(source->next_clade(cursor,rank)){
            if(!work.take()||!bound_members.push(rank,work.err))return false;
            owner->note_copy(sizeof(uint64_t));++members;size_t lo{},hi=tree.members.size();
            while(lo<hi){if(!work.take())return false;const auto mid=lo+(hi-lo)/2;
              if(tree.members[mid]<rank)lo=mid+1;else hi=mid;}
            if(lo<tree.members.size()&&tree.members[lo]==rank){++overlap;words[lo/64]|=uint64_t{1}<<(lo%64);}
          }
          if(members!=node->clade.count||!members)return fail(work.err,errc::invalid_graph,cut,"RS local protection clade members differ");
          // Distinct carrier cuts can have identical logical clades (for
          // example along an outside unary chain). Bind full sets once,
          // retaining the first sorted-cut representative without hash
          // authority or a borrowed source-member span.
          bool duplicate{};
          for(size_t previous=0;previous<kept&&!duplicate;++previous){
            if(!work.take())return false;
            const auto begin=bound_offsets[previous],end=bound_offsets[previous+1];
            if(end-begin!=members)continue;
            duplicate=true;
            for(uint64_t member=0;member<members;++member){
              if(!work.take())return false;
              if(bound_members[size_t(begin+member)]!=bound_members[members_begin+size_t(member)]){
                duplicate=false;break;
              }
            }
          }
          if(duplicate){if(!bound_members.resize(members_begin,work.err))return false;continue;}
          bound_cuts[kept++]=cut;
          if(!bound_offsets.push(bound_members.size(),work.err))return false;
          owner->note_copy(sizeof(uint64_t));++protection.unique;
          if(overlap&&overlap<tree.members.size()&&overlap!=members)
            return fail(work.err,errc::invalid_graph,cut,"RS local protection intersects part nonlaminarly");
          if(overlap>1&&overlap==members&&overlap<tree.members.size()){
            for(const auto word:words){if(!work.take()||!protected_sets.push(word,work.err))return false;owner->note_copy(sizeof(uint64_t));}
            if(!protected_order.push(protection.relevant++,work.err))return false;
          }else ++protection.trivial;
        }
        if(!bound_cuts.resize(kept,work.err))return false;
        struct set_ordering {state& s;meter& w;} ordering{*this,work};
        const auto compare_sets=[](void* opaque,uint64_t a,uint64_t b,int& result) noexcept {
          auto& input=*static_cast<set_ordering*>(opaque);result=0;
          for(uint64_t word=0;word<input.s.protection_words;++word){
            if(!input.w.take())return false;
            const auto x=input.s.protected_sets[size_t(a*input.s.protection_words+word)],y=input.s.protected_sets[size_t(b*input.s.protection_words+word)];
            if(x!=y){result=x<y?-1:1;break;}
          }return true;};
        if(!ogi::fallible_sort_u64(protected_order.data(),protected_order.size(),compare_sets,&ordering))return false;
        protection.bound=true;
      }
      if(!prepare_protection_storage(work)||!protection_capacity(work.err))return false;
      protection.initial_raw_moves=protection.current_raw_moves;protection.initial_eligible_moves=protection.current_eligible_moves;
      return true;
    }();
    protection.cancelled|=work.cancelled;
    uint64_t copies{};
    if(!checked_add(owner->tracked_copy_bytes()-owner_copies,scratch->tracked_copy_bytes()-scratch_copies,copies)||
       !add(protection.copy_bytes,copies,work.err))return false;
    return bound;
  }
  uint64_t lookup(uint64_t source) const noexcept {
    size_t lo{},hi=order.size();
    while(lo<hi){const auto mid=lo+(hi-lo)/2;
      if(tree.nodes[size_t(order[mid])].source<source)lo=mid+1;else hi=mid;
    }
    return lo<order.size()&&tree.nodes[size_t(order[lo])].source==source?order[lo]:none;
  }
  uint64_t sibling(uint64_t cut) const noexcept {
    const auto parent=tree.nodes[size_t(cut)].parent;
    const auto& p=tree.nodes[size_t(parent)];
    const auto left=tree.children[size_t(p.children_begin)],right=tree.children[size_t(p.children_begin+1)];
    return left==cut?right:left;
  }
  bool legal(uint64_t cut,uint64_t target) const noexcept {
    return cut&&cut<tree.nodes.size()&&target<tree.nodes.size()&&
      target!=tree.nodes[size_t(cut)].parent&&target!=sibling(cut)&&
      !(enter[size_t(cut)]<=enter[size_t(target)]&&enter[size_t(target)]<leave[size_t(cut)]);
  }
  bool sort_order(meter& work) noexcept {
    const auto greater=[&](size_t a,size_t b) noexcept {return tree.nodes[size_t(order[a])].source>tree.nodes[size_t(order[b])].source;};
    const auto sift=[&](size_t root,size_t end) noexcept {
      while(root<end/2){
        auto child=2*root+1;
        if(child+1<end){if(!work.take())return false;if(greater(child+1,child))++child;}
        if(!work.take())return false;
        if(!greater(child,root))break;
        const auto saved=order[root];order[root]=order[child];order[child]=saved;root=child;
        owner->note_copy(2*sizeof(uint64_t));
      }
      return true;
    };
    for(size_t i=order.size()/2;i-- >0;)if(!sift(i,order.size()))return false;
    for(size_t end=order.size();end>1;--end){
      if(!work.take())return false;
      const auto saved=order[0];order[0]=order[end-1];order[end-1]=saved;
      owner->note_copy(2*sizeof(uint64_t));
      if(!sift(0,end-1))return false;
    }
    return true;
  }
  bool select_cut(uint64_t cut,meter& work) noexcept {
    path.clear();
    for(auto& flag:patched){if(!work.take())return false;flag=0;}
    auto ancestor=tree.nodes[size_t(tree.nodes[size_t(cut)].parent)].parent;
    while(ancestor!=none){
      if(!work.take())return false;
      if(ancestor>=tree.nodes.size()||path.size()>=tree.nodes.size())
        return fail(work.err,errc::invalid_graph,cut,"RS local SPR ancestor path is invalid");
      if(!path.push(ancestor,work.err))return false;
      scratch->note_copy(sizeof(uint64_t));
      patched[size_t(ancestor)]=1;ancestor=tree.nodes[size_t(ancestor)].parent;
    }
    return true;
  }
  rs_local_spr_execution_detail::numeric_buffers numeric_rows() noexcept {
    return {compact,raw,frozen,prune,numeric_stride,0};
  }
  bool freeze(uint64_t first,uint64_t columns,meter& work,rs_local_spr_score_metrics& report) noexcept {
    const auto* source=context.carrier_view(work.err);if(!source)return false;
    const rs_local_spr_execution_detail::cut_plan plan{*source,context,tree,
      {path.data(),path.size()},{patched.data(),patched.size()},{},0,first,columns,pattern_map(),metrics.patterns.enabled};
    return rs_local_spr_execution_detail::freeze(plan,0,columns,numeric_rows(),work,report);
  }
  bool tile(uint64_t cut,uint64_t first,uint64_t columns,meter& work,rs_local_spr_score_metrics& report) noexcept {
    const auto* source=context.carrier_view(work.err);if(!source)return false;
    const rs_local_spr_execution_detail::cut_plan plan{*source,context,tree,
      {path.data(),path.size()},{patched.data(),patched.size()},{},cut,first,columns,pattern_map(),metrics.patterns.enabled};
    return rs_local_spr_execution_detail::tile(plan,0,columns,numeric_rows(),work,report);
  }
  bool target_cost(uint64_t cut,uint64_t target,uint64_t first,uint64_t col,uint64_t& weighted,meter& work,rs_local_spr_score_metrics& report) noexcept {
    const auto* source=context.carrier_view(work.err);if(!source)return false;
    const rs_local_spr_execution_detail::cut_plan plan{*source,context,tree,
      {path.data(),path.size()},{patched.data(),patched.size()},{},cut,first,numeric_stride,pattern_map(),metrics.patterns.enabled};
    return rs_local_spr_execution_detail::target_cost(plan,target,col,numeric_rows(),weighted,work,report);
  }
  bool scan(rs_local_spr_limits limits,uint64_t& best,uint64_t& chosen_cut,uint64_t& chosen_target,
      rs_local_spr_metrics& report,error& err,bool* trial_limited=nullptr,
      rs_local_spr_execution_detail::context* execution=nullptr,uint64_t* completed_trials=nullptr,
      rs_local_prepared_spr_policy selection=rs_local_prepared_spr_policy::best_complete,
      rs_local_refinement_detail::spr_scan_result* scope=nullptr,
      rs_local_spr_execution_detail::batch_scratch* outside=nullptr,
      spr_cut_cursor* cursor=nullptr,uint64_t cut_quota=none) noexcept {
    using decision=rs_local_refinement_detail::spr_scan_result;
    if(scope)*scope=decision::interrupted;
    if(selection!=rs_local_prepared_spr_policy::best_complete&&
       (selection!=rs_local_prepared_spr_policy::first_improving_cut||limits.cut_batch!=1||!outside)){
      if(scope)*scope=decision::invalid;
      return fail(err,errc::invalid_graph,0,"RS first-improving-cut scan needs serial complete cuts");}
    if(limits.cut_batch>1)return scan_batched(limits,best,chosen_cut,chosen_target,report,err,trial_limited,execution,completed_trials,cursor,cut_quota);
    auto& s=*this;meter work{limits.kernel,report.work,report.cancelled,err};
    if(cursor){
      if(!work.take())return false;
      cursor->yielded=false;cursor->memory->note_copy(sizeof(bool));
    }
    const auto yield=[&]() noexcept {
      if(!work.take())return false;
      cursor->yielded=true;cursor->memory->note_copy(sizeof(bool));return work.take(0);
    };
    const auto old_cuts=cursor?cursor->cuts:0,old_moves=cursor?cursor->moves:0;
    const auto publish=[&](uint64_t next) noexcept {
      if(!cursor)return true;
      if(!work.take(3))return false;
      cursor->next=next;cursor->cuts=old_cuts+report.cuts_completed;cursor->moves=old_moves+report.moves_scored;
      cursor->memory->note_copy(3*sizeof(uint64_t));return true;
    };
    return [&]() noexcept {
      for(size_t ordinal=cursor?size_t(cursor->next):0;ordinal<s.order.size();++ordinal){
        if(!work.take())return false;
        const auto cut=s.order[ordinal];
        if(!cut)continue;
        const auto count=s.cut_moves(cut);
        if(!count){
          if(!add(report.cuts_completed,1,err)||!publish(ordinal+1))return false;
          if(cursor&&report.cuts_completed>=cut_quota&&ordinal+1<s.order.size()){
            return yield();}
          continue;
        }
        if(report.moves_scored>=limits.max_trials){
          if(trial_limited)*trial_limited=true;
          return fail(err,errc::resource_limit,report.moves_scored,"RS local SPR trial limit reached");
        }
        const auto remaining=limits.max_trials-report.moves_scored;
        const auto admitted=count<remaining?count:remaining;
        uint64_t used{};
        for(auto target:s.order){
          if(!work.take())return false;
          if(s.legal(cut,target)&&used<admitted){
            bool allowed{};if(!s.admitted(cut,target,work,allowed))return false;
            if(allowed){s.targets[size_t(used)]=target;s.totals[size_t(used++)]=s.metrics.patterns.constant_total;s.scratch->note_copy(sizeof(uint64_t));
              if(completed_trials&&!s.pattern_count()&&!add(*completed_trials,1,err))return false;}
          }
        }
        if(used!=admitted)return fail(err,errc::invalid_graph,cut,"RS local SPR target count disagrees");
        if(!s.select_cut(cut,work))return false;
        rs_local_spr_score_metrics phase{};meter phase_work{limits.kernel,report.work,report.cancelled,err};
        const bool scored=[&]() noexcept {
          // FIRST borrows the existing single-cut banks only until scalar
          // execution returns. Admission and stable reduction stay below.
          if(selection==rs_local_prepared_spr_policy::first_improving_cut&&outside&&s.pattern_count()){
            using rs_local_spr_execution_detail::batch_cut;
            using rs_local_spr_execution_detail::batch_plan;
            if(!phase_work.take())return false;
            const batch_cut row{cut,0,{s.path.data(),s.path.size()},
              {s.targets.data(),size_t(used)},{s.patched.data(),s.patched.size()}};
            phase.batch.requested=phase.batch.max_cuts_used=phase.batch.batches_started=1;
            phase.batch.metadata_capacity_bytes=sizeof(row);
            if(!add(phase.batch.copy_bytes,sizeof(row),err))return false;
            s.scratch->note_copy(sizeof(row));
            for(uint64_t first=0;first<s.pattern_count();){
              const auto left=s.pattern_count()-first,columns=left<limits.kernel.tile_classes?left:limits.kernel.tile_classes;
              const auto* source=s.context.carrier_view(err);if(!source)return false;
              if(!phase_work.take())return false;
              const batch_plan plan{*source,s.context,s.tree,{&row,1},first,columns,used,
                s.pattern_map(),s.metrics.patterns.enabled,{s.enter.data(),s.enter.size()},
                {s.leave.data(),s.leave.size()},{}};
              phase.batch.metadata_capacity_bytes=sizeof(row)+sizeof(plan);
              if(!add(phase.batch.copy_bytes,sizeof(plan),err))return false;
              s.scratch->note_copy(sizeof(plan));
              if(!rs_local_spr_execution_detail::execute_batch(nullptr,plan,s.numeric_rows(),s.totals,*outside,phase_work,phase,
                  first+columns==s.pattern_count()?completed_trials:nullptr))return false;
              first+=columns;
            }
            if(!phase_work.take(0))return false;
            phase.batch.batches_completed=1;return true;
          }
          for(uint64_t first=0;first<s.pattern_count();){
            const auto left=s.pattern_count()-first,columns=left<limits.kernel.tile_classes?left:limits.kernel.tile_classes;
            const auto* source=s.context.carrier_view(err);if(!source)return false;
            const rs_local_spr_execution_detail::cut_plan plan{*source,s.context,s.tree,
              {s.path.data(),s.path.size()},{s.patched.data(),s.patched.size()},
              {s.targets.data(),size_t(used)},cut,first,columns,s.pattern_map(),s.metrics.patterns.enabled};
            if(!rs_local_spr_execution_detail::execute_tile(execution,plan,s.numeric_rows(),s.totals,phase_work,phase,
                first+columns==s.pattern_count()?completed_trials:nullptr))return false;
            first+=columns;
          }
          return phase_work.take(0);
        }();
        const bool batch_observed=!outside||rs_local_spr_execution_detail::observe_batch(report.batch,phase.batch,err);
        if(!add(report.tiles,phase.tiles,err)||!add(report.frozen_cells,phase.frozen_cells,err)||
           !add(report.patched_cells,phase.patched_cells,err)||!add(report.reused_rows,phase.reused_rows,err)||!batch_observed||!scored)return false;
        if(!add(report.moves_scored,used,err))return false;
        for(uint64_t target=0;target<used;++target){
          if(!work.take())return false;
          if(s.totals[size_t(target)]<best){best=s.totals[size_t(target)];chosen_cut=s.tree.nodes[size_t(cut)].source;
            chosen_target=s.tree.nodes[size_t(s.targets[size_t(target)])].source;}
        }
        if(used<count){
          if(trial_limited)*trial_limited=true;
          return fail(err,errc::resource_limit,report.moves_scored,"RS local SPR trial limit reached within a cut");
        }
        if(!add(report.cuts_completed,1,err))return false;
        if(!publish(ordinal+1))return false;
        if(selection==rs_local_prepared_spr_policy::first_improving_cut&&chosen_cut!=none){
          if(scope)*scope=decision::improving_cut;
          return work.take(0);
        }
        if(cursor&&report.cuts_completed>=cut_quota&&ordinal+1<s.order.size()){
          return yield();}
      }
      if(old_moves+report.moves_scored!=s.eligible_moves()||old_cuts+report.cuts_completed!=s.metrics.cuts)
        return fail(err,errc::invalid_graph,0,"RS local SPR complete neighborhood coverage disagrees");
      if(!publish(s.order.size()))return false;
      if(scope)*scope=decision::exhausted;
      return work.take(0);
    }();
  }
  rs_local_refinement_detail::spr_scan_result scan_first_cut(rs_local_spr_limits limits,
      uint64_t& best,uint64_t& chosen_cut,uint64_t& chosen_target,rs_local_spr_metrics& report,
      error& err,bool* trial_limited,uint64_t* completed_trials,
      spr_cut_cursor* cursor=nullptr,uint64_t cut_quota=none) noexcept {
    using decision=rs_local_refinement_detail::spr_scan_result;
    decision scope=decision::interrupted;limits.cut_batch=1;
    report.batch.requested=1;
    // Reserve the noncancellable release/store tail, charging it only if this
    // scan actually acquired H. Capacity is reused across its cuts and tiles.
    if(pattern_count())limits.kernel.work.max_work=limits.kernel.work.max_work>=2?limits.kernel.work.max_work-2:0;
    rs_local_spr_execution_detail::batch_scratch outside{*scratch};
    const bool scanned=scan(limits,best,chosen_cut,chosen_target,report,err,trial_limited,nullptr,completed_trials,
      rs_local_prepared_spr_policy::first_improving_cut,&scope,&outside,cursor,cut_quota);
    if(outside.serial.capacity()){
      report.work+=2;outside.serial=buffer<cost_row>{*scratch,true};scratch->note_copy(sizeof(buffer<cost_row>));
      if(!add(report.batch.copy_bytes,sizeof(buffer<cost_row>),err))return decision::invalid;
    }
    if(scanned)return cursor&&cursor->yielded?decision::yielded:scope;
    return err.code==errc::resource_limit?decision::interrupted:decision::invalid;
  }
  bool scan_batched(rs_local_spr_limits limits,uint64_t& best,uint64_t& chosen_cut,uint64_t& chosen_target,
      rs_local_spr_metrics& report,error& err,bool* trial_limited,
      rs_local_spr_execution_detail::context* execution,uint64_t* completed_trials,
      spr_cut_cursor* cursor=nullptr,uint64_t cut_quota=none) noexcept {
    using rs_local_spr_execution_detail::batch_cut;
    meter work{limits.kernel,report.work,report.cancelled,err};
    if(limits.cut_batch<2||limits.cut_batch>8)return fail(err,errc::invalid_graph,limits.cut_batch,"RS local cut batch must be1..8");
    if(cursor){
      if(!work.take())return false;
      cursor->yielded=false;cursor->memory->note_copy(sizeof(bool));
    }
    const auto yield=[&]() noexcept {
      if(!work.take())return false;
      cursor->yielded=true;cursor->memory->note_copy(sizeof(bool));return work.take(0);
    };
    report.batch.requested=limits.cut_batch;
    const auto n=tree.nodes.size();uint64_t cells{},metadata{},subtotals{},bytes{};
    if(!checked_mul(n,limits.cut_batch,cells)||cells>__SIZE_MAX__||
       !checked_mul(cells,2*sizeof(uint64_t)+sizeof(uint8_t),metadata)||
       !checked_mul(limits.cut_batch,sizeof(batch_cut),bytes)||!checked_add(metadata,bytes,metadata)||
       !checked_mul(cells,sizeof(uint64_t),subtotals))
      return fail(err,errc::overflow,n,"RS local batch metadata extent overflows");
    buffer<uint64_t> paths{*scratch,true},selected_targets{*scratch,true},sums{*scratch,true};
    buffer<uint8_t> maps{*scratch,true};buffer<batch_cut> cuts{*scratch,true};
    rs_local_spr_execution_detail::batch_scratch outside{*scratch};
    struct capacity_observation {
      buffer<uint64_t>& paths;buffer<uint64_t>& targets;buffer<uint64_t>& sums;
      buffer<uint8_t>& maps;buffer<batch_cut>& cuts;
      rs_local_spr_execution_detail::batch_scratch& outside;
      rs_local_spr_batch_metrics& out;error& err;
      ~capacity_observation(){
        uint64_t metadata{},subtotals{};
        const auto add_capacity=[&](uint64_t count,uint64_t width,uint64_t& total) noexcept {
          uint64_t bytes{};return checked_mul(count,width,bytes)&&checked_add(total,bytes,total);
        };
        // These diagnostics describe payload capacities, matching lane banks.
        // Provider current/peak additionally includes allocation headers.
        if(!add_capacity(paths.capacity(),sizeof(uint64_t),metadata)||
           !add_capacity(targets.capacity(),sizeof(uint64_t),metadata)||
           !add_capacity(maps.capacity(),sizeof(uint8_t),metadata)||
           !add_capacity(cuts.capacity(),sizeof(batch_cut),metadata)||
           !checked_add(metadata,outside.metadata_capacity_bytes,metadata)||
           !add_capacity(sums.capacity(),sizeof(uint64_t),subtotals)){
          if(err.code==errc::none)fail(err,errc::overflow,0,"RS local batch capacity overflows");
          return;
        }
        if(metadata>out.metadata_capacity_bytes)out.metadata_capacity_bytes=metadata;
        if(subtotals>out.subtotal_capacity_bytes)out.subtotal_capacity_bytes=subtotals;
      }
    } capacity{paths,selected_targets,sums,maps,cuts,outside,report.batch,err};
    if(!work.take()||!paths.reserve(size_t(cells),err)||!selected_targets.reserve(size_t(cells),err)||
       !maps.reserve(size_t(cells),err)||!cuts.reserve(limits.cut_batch,err)||!sums.reserve(size_t(cells),err))return false;
    const auto copied=[&](uint64_t amount) noexcept {
      if(!add(report.batch.copy_bytes,amount,err))return false;
      scratch->note_copy(amount);return true;
    };
    const auto old_cuts=cursor?cursor->cuts:0,old_moves=cursor?cursor->moves:0;
    const auto publish=[&](size_t next) noexcept {
      if(!cursor)return true;
      if(!work.take(3))return false;
      cursor->next=next;cursor->cuts=old_cuts+report.cuts_completed;cursor->moves=old_moves+report.moves_scored;
      cursor->memory->note_copy(3*sizeof(uint64_t));return true;
    };
    size_t next=cursor?size_t(cursor->next):0;
    while(next<order.size()){
      cuts.clear();paths.clear();maps.clear();selected_targets.clear();sums.clear();bool limited{};
      while(next<order.size()&&cuts.size()<limits.cut_batch&&report.cuts_completed+cuts.size()<cut_quota){
        if(!work.take())return false;
        const auto cut=order[next++];if(!cut)continue;
        const auto count=cut_moves(cut);
        if(!count){if(!add(report.cuts_completed,1,err))return false;continue;}
        uint64_t pending{};
        if(!checked_add(report.moves_scored,selected_targets.size(),pending))return fail(err,errc::overflow,cut,"RS local batch trial count overflows");
        if(pending>=limits.max_trials){limited=true;break;}
        const auto left=limits.max_trials-pending,admitted=count<left?count:left;
        const auto first=selected_targets.size();
        for(const auto target:order){
          if(!work.take())return false;
          if(legal(cut,target)&&selected_targets.size()-first<admitted){
            bool allowed{};if(!this->admitted(cut,target,work,allowed))return false;
            if(allowed){
              if(!work.take()||!selected_targets.push(target,err)||!copied(sizeof(uint64_t)))return false;
              if(!work.take()||!sums.push(metrics.patterns.constant_total,err))return false;
              if(completed_trials&&!pattern_count()&&!add(*completed_trials,1,err))return false;
              if(!copied(sizeof(uint64_t)))return false;
            }
          }
        }
        if(selected_targets.size()-first!=admitted)return fail(err,errc::invalid_graph,cut,"RS local batch target count differs");
        const auto path_first=paths.size(),map_first=maps.size();
        for(size_t i=0;i<n;++i){if(!work.take()||!maps.push(uint8_t{0},err)||!copied(sizeof(uint8_t)))return false;}
        auto ancestor=tree.nodes[size_t(tree.nodes[size_t(cut)].parent)].parent;
        while(ancestor!=none){
          if(!work.take())return false;
          if(ancestor>=n||paths.size()-path_first>=n)return fail(err,errc::invalid_graph,cut,"RS local batch ancestor path is invalid");
          if(!paths.push(ancestor,err)||!copied(sizeof(uint64_t)))return false;
          if(!work.take())return false;
          maps[map_first+size_t(ancestor)]=1;if(!copied(sizeof(uint8_t)))return false;
          ancestor=tree.nodes[size_t(ancestor)].parent;
        }
        const batch_cut row{cut,first,{paths.data()+path_first,paths.size()-path_first},
          {selected_targets.data()+first,size_t(admitted)},{maps.data()+map_first,n}};
        if(!work.take()||!cuts.push(row,err)||!copied(sizeof(batch_cut)))return false;
        if(admitted<count){limited=true;break;}
      }
      if(cuts.size()){
        if(cuts.size()>report.batch.max_cuts_used)report.batch.max_cuts_used=cuts.size();
        if(!add(report.batch.batches_started,1,err))return false;
        rs_local_spr_score_metrics phase{};
        const bool scored=[&]() noexcept {
          const auto* source=context.carrier_view(err);if(!source)return false;
          for(uint64_t first=0;first<pattern_count();){
            const auto remaining=pattern_count()-first,columns=remaining<limits.kernel.tile_classes?remaining:limits.kernel.tile_classes;
            const rs_local_spr_execution_detail::batch_plan plan{*source,context,tree,{cuts.data(),cuts.size()},
              first,columns,selected_targets.size(),pattern_map(),metrics.patterns.enabled,
              {enter.data(),enter.size()},{leave.data(),leave.size()},{}};
            if(!rs_local_spr_execution_detail::execute_batch(execution,plan,numeric_rows(),sums,outside,work,phase,
                first+columns==pattern_count()?completed_trials:nullptr))return false;
            first+=columns;
          }
          return work.take(0);
        }();
        if(!add(report.tiles,phase.tiles,err)||!add(report.frozen_cells,phase.frozen_cells,err)||
           !add(report.patched_cells,phase.patched_cells,err)||!add(report.reused_rows,phase.reused_rows,err)||
           !rs_local_spr_execution_detail::observe_batch(report.batch,phase.batch,err)||!scored)return false;
        if(!add(report.batch.batches_completed,1,err)||!add(report.moves_scored,selected_targets.size(),err))return false;
        // Only full active coverage authorizes comparison; strict ties retain
        // original cut then target order, with invariant contribution once.
        for(const auto& row:cuts){
          for(size_t i=0;i<row.targets.size();++i){
            if(!work.take())return false;
            const auto total=sums[size_t(row.target_first)+i];
            if(total<best){best=total;chosen_cut=tree.nodes[size_t(row.cut)].source;chosen_target=tree.nodes[size_t(row.targets[i])].source;}
          }
          if(row.targets.size()==cut_moves(row.cut)&&!add(report.cuts_completed,1,err))return false;
        }
      }
      if(limited){if(trial_limited)*trial_limited=true;return fail(err,errc::resource_limit,report.moves_scored,"RS local batch trial limit reached");}
      if(!publish(next))return false;
      if(cursor&&report.cuts_completed>=cut_quota&&next<order.size()){
        return yield();}
    }
    if(old_moves+report.moves_scored!=eligible_moves()||old_cuts+report.cuts_completed!=metrics.cuts)
      return fail(err,errc::invalid_graph,0,"RS local batch neighborhood coverage differs");
    return work.take(0);
  }
  bool adopt(const rs_materialize_detail::tree& candidate,rs_local_spr_limits limits,meter& work) noexcept {
    const auto n=tree.nodes.size(),leaves=tree.members.size();
    if(protection.enabled){
      protection.counts_complete=protection.raw_empty=protection.no_eligible=false;
      protection.current_raw_moves=protection.current_eligible_moves=0;
    }
    if(candidate.nodes.size()!=n||candidate.children.size()+1!=n)
      return fail(work.err,errc::invalid_graph,0,"RS local descent changed the local extent");
    for(size_t id=0;id<n;++id){
      if(!work.take())return false;
      const auto& input=candidate.nodes[id];
      if(input.children_begin>candidate.children.size()||input.child_count>candidate.children.size()-input.children_begin||
         (input.logical_leaf==none?input.child_count!=2:input.child_count!=0))
        return fail(work.err,errc::invalid_graph,id,"RS local descent typed topology is not fixed binary");
      tree.nodes[id]={id,none,input.logical_leaf,input.children_begin,input.child_count,true};
      enter[id]=leave[id]=0;patched[id]=0;
    }
    for(size_t at=0;at<candidate.children.size();++at){
      if(!work.take())return false;
      tree.children[at]=candidate.children[at];
    }
    for(size_t id=0;id<n;++id){
      const auto& node=tree.nodes[id];
      for(uint64_t c=0;c<node.child_count;++c){
        if(!work.take())return false;
        const auto child=tree.children[size_t(node.children_begin+c)];
        if(child<=id||child>=n||tree.nodes[size_t(child)].parent!=none)
          return fail(work.err,errc::invalid_graph,id,"RS local descent typed child is repeated or unordered");
        tree.nodes[size_t(child)].parent=id;
      }
      if(id&&node.parent==none)return fail(work.err,errc::invalid_graph,id,"RS local descent typed node is orphaned");
      if(node.logical_leaf!=none){
        size_t lo{},hi=leaves;
        while(lo<hi){
          if(!work.take())return false;
          const auto middle=lo+(hi-lo)/2;
          if(tree.members[middle]<node.logical_leaf)lo=middle+1;else hi=middle;
        }
        if(lo==leaves||tree.members[lo]!=node.logical_leaf||patched[lo])
          return fail(work.err,errc::invalid_graph,node.logical_leaf,"RS local descent changed the exact leaf set");
        patched[lo]=1;tree.nodes[id].source=lo;
      }
    }
    path.clear();if(!path.push(0,work.err))return false;
    uint64_t inner=leaves;
    while(!path.empty()){
      if(!work.take())return false;
      const auto id=path[path.size()-1];auto& node=tree.nodes[size_t(id)];
      if(enter[size_t(id)]<node.child_count){
        const auto child=tree.children[size_t(node.children_begin+enter[size_t(id)]++)];
        if(!path.push(child,work.err))return false;
      }else{
        if(node.logical_leaf==none)node.source=inner++;
        path.pop();
      }
    }
    if(inner!=n)return fail(work.err,errc::invalid_graph,inner,"RS local descent canonical ID count differs");
    metrics.moves=0;metrics.cuts=n-1;tree.cut=0;
    for(size_t id=n;id-- >0;){
      if(!work.take())return false;
      const auto& node=tree.nodes[id];uint64_t count=1;
      for(uint64_t c=0;c<node.child_count;++c)
        if(!work.take()||!add(count,subtree[size_t(tree.children[size_t(node.children_begin+c)])],work.err))return false;
      subtree[id]=count;order[size_t(node.source)]=id;enter[id]=leave[id]=0;
      if(id&&(count>n||n-count<2||!add(metrics.moves,n-count-2,work.err)))
        return fail(work.err,errc::overflow,id,"RS local descent neighborhood count overflows");
    }
    if(n>limits.max_nodes||metrics.moves>limits.max_moves)
      return fail(work.err,errc::resource_limit,metrics.moves,"RS local descent current neighborhood exceeds its hard ceiling");
    path.clear();if(!path.push(0,work.err))return false;
    uint64_t tick{};enter[0]=tick++;
    while(!path.empty()){
      if(!work.take())return false;
      const auto id=path[path.size()-1];const auto& node=tree.nodes[size_t(id)];
      if(leave[size_t(id)]<node.child_count){
        const auto child=tree.children[size_t(node.children_begin+leave[size_t(id)]++)];
        enter[size_t(child)]=tick++;if(!path.push(child,work.err))return false;
      }else{leave[size_t(id)]=tick;path.pop();}
    }
    uint64_t copied{},edges{};
    if(!checked_mul(n,sizeof(rs_context_detail::fixed_node),copied)||
       !checked_mul(n-1,sizeof(uint64_t),edges)||!checked_add(copied,edges,copied))
      return fail(work.err,errc::overflow,0,"RS local descent topology copy count overflows");
    owner->note_copy(copied);return work.take(0)&&rebuild_protection(work);
  }
  bool key_into(buffer<uint64_t>& key,memory_budget& memory,meter& work,bool canonical=false) noexcept {
    if(canonical){
      buffer<uint64_t> minima{*scratch,true};if(!minima.resize(tree.nodes.size(),work.err))return false;
      for(size_t id=tree.nodes.size();id-- >0;){
        if(!work.take())return false;
        const auto& node=tree.nodes[id];auto least=node.logical_leaf;
        if(least==none){
          if(node.child_count!=2||node.children_begin>tree.children.size()||tree.children.size()-node.children_begin<2)
            return fail(work.err,errc::invalid_graph,id,"RS canonical key requires binary local geometry");
          const auto left=tree.children[size_t(node.children_begin)],right=tree.children[size_t(node.children_begin+1)];
          if(left<=id||right<=id||left>=tree.nodes.size()||right>=tree.nodes.size())
            return fail(work.err,errc::invalid_graph,id,"RS canonical key child order is invalid");
          least=minima[size_t(left)]<minima[size_t(right)]?minima[size_t(left)]:minima[size_t(right)];
        }
        minima[id]=least;scratch->note_copy(sizeof(uint64_t));
      }
      key.clear();path.clear();if(!path.push(0,work.err))return false;
      uint64_t visited{};
      while(!path.empty()){
        if(!work.take(3))return false;
        const auto id=path[path.size()-1];path.pop();
        if(id>=tree.nodes.size()||visited++>=tree.nodes.size())return fail(work.err,errc::invalid_graph,id,"RS canonical key traversal is invalid");
        const auto& node=tree.nodes[size_t(id)];
        if(!key.push(uint64_t(node.logical_leaf==none),work.err)||!key.push(node.logical_leaf==none?0:node.logical_leaf,work.err))return false;
        memory.note_copy(2*sizeof(uint64_t));
        if(node.child_count){auto left=tree.children[size_t(node.children_begin)],right=tree.children[size_t(node.children_begin+1)];
          if(minima[size_t(right)]<minima[size_t(left)]){const auto old=left;left=right;right=old;}
          if(!path.push(right,work.err)||!path.push(left,work.err))return false;
        }
      }
      return work.take(0);
    }
    key.clear();path.clear();if(!path.push(0,work.err))return false;
    uint64_t visited{};
    while(!path.empty()){
      if(!work.take(3))return false;
      const auto id=path[path.size()-1];path.pop();
      if(id>=tree.nodes.size()||visited++>=tree.nodes.size())return fail(work.err,errc::invalid_graph,id,"RS local descent key traversal is invalid");
      const auto& node=tree.nodes[size_t(id)];
      if(!key.push(uint64_t(node.logical_leaf==none),work.err)||!key.push(node.logical_leaf==none?0:node.logical_leaf,work.err))return false;
      memory.note_copy(2*sizeof(uint64_t));
      for(uint64_t c=node.child_count;c-- >0;)
        if(!path.push(tree.children[size_t(node.children_begin+c)],work.err))return false;
    }
    return work.take(0);
  }
  bool identity(rs_context_limits limits,rs_local_spr_score_metrics& report,error& err) noexcept {
    report={};report.patterns=pattern_observation();
    meter work{limits,report.work,report.cancelled,err};uint64_t total=metrics.patterns.constant_total;
    const bool completed=[&]() noexcept {
      const auto width=limits.tile_classes<pattern_count()?limits.tile_classes:pattern_count();
      if(!limits.tile_classes||limits.tile_classes>64||width>numeric_stride)
        return fail(err,errc::invalid_graph,limits.tile_classes,"RS local descent identity tile exceeds prepared capacity");
      report.classes_completed=metrics.patterns.invariant_classes;
      for(uint64_t first=0;first<pattern_count();){
        const auto remaining=pattern_count()-first,columns=remaining<limits.tile_classes?remaining:limits.tile_classes;
        if(!freeze(first,columns,work,report))return false;
        ++report.tiles;
        for(uint64_t c=0;c<columns;++c){
          if(metrics.patterns.enabled&&!work.take())return false;
          const auto class_id=pattern_class(first+c);
          const auto* row=context.row(class_id);uint64_t weighted{};
          if(!row)return fail(err,errc::invalid_graph,first+c,"RS local descent context row is unavailable");
          if(!close_context(frozen[size_t(c)],*row,weighted,work))return false;
          if(!add(total,weighted,err))return false;
        }
        first+=columns;report.active_classes_completed=first;
        report.classes_completed=metrics.patterns.invariant_classes+first;
      }
      if(!work.take(0))return false;
      report.contextual_total=total;return true;
    }();
    report.completed=completed;report.status=completed?rs_status::complete:failure(err);return completed;
  }
};

rs_local_spr::~rs_local_spr(){if(data_){data_->~state();memory_->deallocate(data_);}}
bool rs_local_spr::usable() const noexcept{return data_&&data_->ready;}
bool rs_local_spr::inspect(rs_local_spr_preparation_metrics& report,error& err) const noexcept {
  report={};err={};if(!usable())return fail(err,errc::invalid_graph,0,"RS local SPR problem is unavailable");
  report=data_->metrics;report.patterns=data_->pattern_observation();return true;
}
bool rs_local_spr::active_class_at(uint64_t ordinal,uint64_t& global_class,error& err) const noexcept {
  err={};
  if(!usable()||ordinal>=data_->pattern_count())
    return fail(err,errc::invalid_graph,ordinal,"RS local active class ordinal is unavailable");
  global_class=data_->pattern_class(ordinal);return true;
}
bool rs_local_spr::invariant_pattern_at(uint64_t ordinal,rs_local_spr_invariant_pattern& out,error& err) const noexcept {
  err={};
  if(!usable()||ordinal>=data_->metrics.patterns.invariant_classes)
    return fail(err,errc::invalid_graph,ordinal,"RS local invariant pattern ordinal is unavailable");
  out=data_->pattern_owner().invariant_patterns[size_t(ordinal)];return true;
}
bool rs_local_spr::initialize(const rs_context& context,memory_budget& owner,memory_budget& scratch,
    rs_local_spr_limits limits,rs_local_spr_preparation_metrics& report,error& err) noexcept {
  return initialize_selected(context,nullptr,0,false,owner,scratch,limits,report,err);
}
bool rs_local_spr::initialize_protected(const rs_context& context,const uint64_t* cuts,size_t count,
    memory_budget& owner,memory_budget& scratch,rs_local_spr_limits limits,
    rs_local_spr_preparation_metrics& report,error& err) noexcept {
  return initialize_selected(context,cuts,count,true,owner,scratch,limits,report,err);
}
bool rs_local_spr::initialize_selected(const rs_context& context,const uint64_t* cuts,size_t count,bool protected_mode,
    memory_budget& owner,memory_budget& scratch,rs_local_spr_limits limits,
    rs_local_spr_preparation_metrics& report,error& err,const state* reuse,bool nni,
    const rs_materialize_detail::tree* seed) noexcept {
  report={};err={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS local SPR initialized twice");}
  attempted_=true;meter work{limits.kernel,report.work,report.cancelled,err};
  const auto owned_copies=owner.tracked_copy_bytes(),scratch_copies=scratch.tracked_copy_bytes(),scratch_begin=scratch.current();
  const bool prepared=[&]() noexcept {
    if(!work.take())return false;
    if(!limits.workers||limits.workers>64||!limits.cut_batch||limits.cut_batch>8)
      return fail(err,errc::invalid_graph,limits.workers,"RS local workers must be1..64");
    if(!context.usable())return fail(err,errc::invalid_graph,0,"RS local SPR needs a ready context");
    const auto* source=context.carrier_view(err);if(!source)return false;
    if(&owner==&scratch||&owner==context.data_->memory||&scratch==context.data_->memory||
       &owner==source->storage_->memory_||&scratch==source->storage_->memory_||
       &owner==source->storage_->observation_owner_->memory_||&scratch==source->storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,0,"RS local SPR needs distinct owner/scratch/source/context budgets");
    if(!limits.kernel.tile_classes||limits.kernel.tile_classes>64)
      return fail(err,errc::invalid_graph,limits.kernel.tile_classes,"RS local SPR tile width must be 1..64");
    const auto& original=context.data_->metrics;
    report.anchor_cut=original.cut;report.classes=original.classes;report.sites=original.sites;report.leaves=original.part_leaves;
    if(report.classes>limits.kernel.max_classes)return fail(err,errc::resource_limit,report.classes,"RS local SPR class limit reached");
    uint64_t binary_nodes{};
    if(!report.leaves||!checked_mul(report.leaves,2,binary_nodes))
      return fail(err,errc::overflow,report.leaves,"RS local SPR binary local extent overflows");
    --binary_nodes;
    if(binary_nodes>limits.max_nodes)return fail(err,errc::resource_limit,binary_nodes,"RS local SPR local-node limit reached");
    auto* allocation=owner.allocate(sizeof(state),err);if(!allocation)return false;
    memory_=&owner;data_=::new(allocation) state{owner,scratch};
    if(!data_->context.share_ready_from(context,err)||
       !rs_context_detail::prepare_tree(*source,original.cut,original.cut,data_->tree,work))return false;
    data_->nni_mode=nni;
    if(seed){
      auto& tree=data_->tree;
      if(seed->nodes.size()!=binary_nodes||seed->children.size()!=binary_nodes-1)
        return fail(err,errc::invalid_graph,0,"RS refinement seed binary dimensions differ");
      tree.nodes.clear();tree.children.clear();
      for(size_t id=0;id<seed->nodes.size();++id){
        if(!work.take())return false;
        const auto& input=seed->nodes[id];
        rs_context_detail::fixed_node row{};row.source=id;row.logical_leaf=input.logical_leaf;
        row.children_begin=input.children_begin;row.child_count=input.child_count;row.selected=id==0;
        if(!tree.nodes.push(row,err))return false;
        owner.note_copy(sizeof(row));
      }
      for(const auto child:seed->children){if(!work.take()||!tree.children.push(child,err))return false;owner.note_copy(sizeof(uint64_t));}
      for(size_t id=0;id<tree.nodes.size();++id){const auto& row=tree.nodes[id];
        for(uint64_t c=0;c<row.child_count;++c){
          if(!work.take())return false;
          if(row.children_begin+c>=tree.children.size())return fail(err,errc::invalid_graph,id,"RS refinement seed child span is invalid");
          const auto child=tree.children[size_t(row.children_begin+c)];
          if(child<=id||child>=tree.nodes.size()||tree.nodes[size_t(child)].parent!=none)
            return fail(err,errc::invalid_graph,child,"RS refinement seed child binding differs");
          tree.nodes[size_t(child)].parent=id;owner.note_copy(sizeof(uint64_t));
        }
      }
    }
    auto& s=*data_;const auto n=s.tree.nodes.size();report.nodes=n;
    uint64_t node_copies{},index_copies{},member_copies{};
    if(!checked_mul(n,sizeof(rs_context_detail::fixed_node),node_copies)||
       !checked_mul(s.tree.children.size(),sizeof(uint64_t),index_copies)||
       !checked_mul(s.tree.members.size(),sizeof(uint64_t),member_copies)||
       !checked_add(node_copies,index_copies,node_copies)||!checked_add(node_copies,member_copies,node_copies))
      return fail(err,errc::overflow,0,"RS local SPR compiled snapshot size overflows");
    owner.note_copy(node_copies);
    if(n>limits.max_nodes)return fail(err,errc::resource_limit,n,"RS local SPR local-node limit reached");
    if(!n||!report.classes)return fail(err,errc::invalid_graph,0,"RS local SPR empty local problem");
    if(!s.order.resize(n,err)||!s.enter.resize(n,err)||!s.leave.resize(n,err)||!s.subtree.resize(n,err))return false;
    for(size_t id=n;id-- >0;){
      if(!work.take())return false;
      const auto& node=s.tree.nodes[id];
      if(node.logical_leaf==none&&node.child_count!=2)
        return fail(err,errc::unsupported,node.source,"RS local SPR requires fixed binary local topology");
      uint64_t count=1;s.order[id]=id;
      for(uint64_t c=0;c<node.child_count;++c){
        if(!work.take())return false;
        if(!checked_add(count,s.subtree[size_t(s.tree.children[size_t(node.children_begin+c)])],count))
          return fail(err,errc::overflow,id,"RS local SPR subtree size overflows");
      }
      s.subtree[id]=count;
      if(id){
        if(count>n||n-count<2)return fail(err,errc::invalid_graph,id,"RS local SPR cut geometry is invalid");
        if(!add(report.cuts,1,err)||!add(report.moves,n-count-2,err))return false;
      }
    }
    if(report.moves>limits.max_moves)return fail(err,errc::resource_limit,report.moves,"RS local SPR neighborhood admission limit reached");
    if(!s.sort_order(work))return false;
    struct frame {uint64_t node{},next{};};buffer<frame> stack{owner,true};
    if(!stack.reserve(n,err)||!stack.push({0,0},err))return false;
    uint64_t tick{};s.enter[0]=tick++;
    while(!stack.empty()){
      if(!work.take())return false;
      auto& top=stack[stack.size()-1];const auto& node=s.tree.nodes[size_t(top.node)];
      if(top.next<node.child_count){const auto child=s.tree.children[size_t(node.children_begin+top.next++)];
        s.enter[size_t(child)]=tick++;if(!stack.push({child,0},err))return false;
      }else{s.leave[size_t(top.node)]=tick;stack.pop();}
    }
    report.tile_classes=report.classes<limits.kernel.tile_classes?report.classes:limits.kernel.tile_classes;
    s.factor_policy=limits.factor_invariant_patterns;
    report.patterns.classes=report.patterns.active_classes=report.classes;report.patterns.prepared=true;
    // Whole-carrier contexts keep their established dense route. The exact
    // factoring contract here is only for a proper part's incoming unit edge.
    if(limits.factor_invariant_patterns&&original.cut!=source->root()&&original.parent!=none){
      if(reuse){
        if(!reuse->ready||reuse->context.data_.get()!=s.context.data_.get()||
           reuse->factor_policy!=limits.factor_invariant_patterns||!reuse->metrics.patterns.prepared||
           !reuse->metrics.patterns.enabled)
          return fail(err,errc::invalid_graph,original.cut,"RS local borrowed pattern context differs");
        if(!work.take())return false;
        s.borrowed_patterns=&reuse->pattern_owner();owner.note_copy(sizeof(const state*));
        report.patterns=reuse->pattern_observation();report.patterns.reused=true;
      }else if(!s.prepare_patterns(*source,report.classes,work,report.patterns))return false;
    }
    s.numeric_stride=report.patterns.active_classes<report.tile_classes?report.patterns.active_classes:report.tile_classes;
    report.patterns.numeric_tile_classes=s.numeric_stride;
    uint64_t cells{};
    if(!checked_mul(n,s.numeric_stride,cells)||cells>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS local SPR tile extent overflows");
    if(!s.path.reserve(n,err)||!s.patched.resize(n,err)||!s.targets.resize(n,err)||!s.totals.resize(n,err)||
       !s.compact.resize(size_t(cells),err)||!s.raw.resize(size_t(s.numeric_stride),err)||
       !s.frozen.resize(size_t(cells),err)||!s.prune.resize(size_t(cells),err))return false;
    uint64_t explicit_copies{};
    if(!checked_mul(n,4*sizeof(uint64_t),explicit_copies))return fail(err,errc::overflow,0,"RS local SPR copy count overflows");
    owner.note_copy(explicit_copies);s.metrics=report;
    if(protected_mode&&!s.bind_protection(cuts,count,work))return false;
    report.scratch_bytes=scratch.current()-scratch_begin;
    if(!work.take(0))return false;
    report.prepared=true;report.status=rs_status::ready;s.metrics=report;s.ready=true;return true;
  }();
  if(data_)report.protection=data_->protection_observation();
  if(!prepared&&data_){data_->~state();owner.deallocate(data_);data_=nullptr;}
  if(!checked_add(owner.tracked_copy_bytes()-owned_copies,scratch.tracked_copy_bytes()-scratch_copies,report.copy_bytes)){
    if(data_){data_->~state();owner.deallocate(data_);data_=nullptr;}
    report.prepared=false;report.status=rs_status::invalid;return fail(err,errc::overflow,0,"RS local SPR preparation copy count overflows");
  }
  report.prepared=prepared;report.status=prepared?rs_status::ready:failure(err);
  if(prepared)data_->metrics=report;
  return prepared;
}
bool rs_local_spr::pair_at(uint64_t ordinal,rs_local_spr_pair& out,error& err) const noexcept {
  err={};
  if(!usable()||ordinal>=data_->eligible_moves())return fail(err,errc::invalid_graph,ordinal,"RS local SPR pair ordinal is unavailable");
  const auto& s=*data_;
  for(auto cut:s.order){
    if(!cut)continue;
    const auto count=s.cut_moves(cut);
    if(ordinal>=count){ordinal-=count;continue;}
    for(auto target:s.order)if(s.legal(cut,target)&&s.preserves(cut,target)){
      if(!ordinal){out={s.tree.nodes[size_t(cut)].source,s.tree.nodes[size_t(target)].source};return true;}
      --ordinal;
    }
    break;
  }
  return fail(err,errc::invalid_graph,ordinal,"RS local SPR pair enumeration disagrees");
}
bool rs_local_spr::score_pair(rs_local_spr_pair pair,rs_context_limits limits,
    rs_local_spr_score_metrics& report,error& err) noexcept {
  report={};report.pair=pair;err={};
  if(!usable()){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS local SPR problem is unavailable");}
  auto& s=*data_;report.patterns=s.pattern_observation();meter work{limits,report.work,report.cancelled,err};
  const bool completed=[&]() noexcept {
    if(!work.take())return false;
    const auto width=limits.tile_classes<s.pattern_count()?limits.tile_classes:s.pattern_count();
    if(!limits.tile_classes||limits.tile_classes>64||width>s.numeric_stride)
      return fail(err,errc::invalid_graph,limits.tile_classes,"RS local SPR query exceeds prepared tile width");
    if(s.metrics.classes>limits.max_classes)return fail(err,errc::resource_limit,s.metrics.classes,"RS local SPR query class limit reached");
    const auto cut=s.lookup(pair.cut),target=s.lookup(pair.target);
    if(cut==none||target==none||!s.legal(cut,target))return fail(err,errc::invalid_graph,pair.cut,"RS local SPR pair is not legal in this local domain");
    bool allowed{};if(!s.admitted(cut,target,work,allowed))return false;
    if(!allowed)return fail(err,errc::invalid_graph,pair.cut,"RS local SPR pair removes a protected clade");
    if(!s.select_cut(cut,work))return false;
    uint64_t total=s.metrics.patterns.constant_total;report.classes_completed=s.metrics.patterns.invariant_classes;
    for(uint64_t first=0;first<s.pattern_count();){
      const auto remaining=s.pattern_count()-first,columns=remaining<limits.tile_classes?remaining:limits.tile_classes;
      if(!s.tile(cut,first,columns,work,report))return false;
      for(uint64_t col=0;col<columns;++col){uint64_t weighted{};
        if(!s.target_cost(cut,target,first,col,weighted,work,report))return false;
        if(!checked_add(total,weighted,total))return fail(err,errc::overflow,first+col,"RS local SPR accumulated weighted score overflows");
      }
      first+=columns;report.active_classes_completed=first;
      report.classes_completed=s.metrics.patterns.invariant_classes+first;
    }
    if(!work.take(0))return false;
    report.contextual_total=total;return true;
  }();
  report.completed=completed;report.status=completed?rs_status::complete:failure(err);return completed;
}

bool rs_local_spr::valid_output(const state& s,const load_options& output,error& err) noexcept {
  const auto* source=s.context.carrier_view(err);if(!source)return false;
  if(!output.memory||output.memory==s.owner||output.memory==s.scratch||output.memory==s.context.data_->memory||
     output.memory==source->storage_->memory_||output.memory==source->storage_->observation_owner_->memory_)
    return fail(err,errc::invalid_graph,0,"RS local SPR publication needs a distinct output budget");
  return true;
}

bool rs_local_spr::emit_state(const state& s,rs_local_spr_pair pair,rs_fold& selected,
    const load_options& output,rs_context_limits limits,uint64_t& work_count,bool& cancelled,
    rs_joint_metrics& emitted,error& err) noexcept {
  const auto* source=s.context.carrier_view(err);if(!source)return false;
  meter work{limits,work_count,cancelled,err};
    rs_materialize_detail::tree local{*s.scratch};
    rs_context_detail::fixed_tree whole{*s.scratch};
    if(!rs_spr_detail::snapshot(s.tree,pair.cut,pair.target,local,*s.scratch,work)||
       !rs_context_detail::prepare_tree(*source,source->root(),source->root(),whole,work))return false;
    return emit_local(s,whole,local,selected,output,limits,work_count,cancelled,emitted,err);
}
bool rs_local_spr::emit_local(const state& s,const rs_context_detail::fixed_tree& whole,
    const rs_materialize_detail::tree& local,rs_fold& selected,const load_options& output,
    rs_context_limits limits,uint64_t& work_count,bool& cancelled,rs_joint_metrics& emitted,error& err) noexcept {
  const auto* source=s.context.carrier_view(err);if(!source)return false;
  meter work{limits,work_count,cancelled,err};
    rs_materialize_detail::tree whole_selected{*s.scratch};
    struct queued {uint64_t id{};bool local{};};buffer<queued> queue{*s.scratch,true};
    return [&]() noexcept {
      if(whole.nodes.size()!=source->node_count()||local.nodes.empty())
        return fail(err,errc::invalid_graph,0,"RS local endpoint splice source geometry differs");
      if(!queue.push({0,false},err))return false;
      s.scratch->note_copy(sizeof(queued));
      uint64_t replacements{};
      for(size_t id=0;id<queue.size();++id){
        if(!work.take())return false;
        auto current=queue[id];
        if(!current.local&&whole.nodes[size_t(current.id)].source==s.metrics.anchor_cut){current={0,true};++replacements;}
        rs_materialize_detail::node node{};node.children_begin=whole_selected.children.size();
        node.logical_leaf=current.local?local.nodes[size_t(current.id)].logical_leaf:whole.nodes[size_t(current.id)].logical_leaf;
        const auto child_count=current.local?local.nodes[size_t(current.id)].child_count:whole.nodes[size_t(current.id)].child_count;
        const auto children_begin=current.local?local.nodes[size_t(current.id)].children_begin:whole.nodes[size_t(current.id)].children_begin;
        for(uint64_t c=0;c<child_count;++c){
          if(!work.take())return false;
          const auto child=current.local?local.children[size_t(children_begin+c)]:whole.children[size_t(children_begin+c)];
          if(queue.size()>=whole.nodes.size())return fail(err,errc::invalid_graph,id,"RS local SPR whole splice exceeds carrier");
          const auto next=queue.size();
          if(!queue.push({child,current.local},err)||!whole_selected.children.push(next,err))return false;
          s.scratch->note_copy(sizeof(queued)+sizeof(uint64_t));
        }
        node.child_count=child_count;if(!whole_selected.nodes.push(node,err))return false;
        s.scratch->note_copy(sizeof(node));
      }
      if(replacements!=1||whole_selected.nodes.size()!=whole.nodes.size())
        return fail(err,errc::invalid_graph,replacements,"RS local SPR whole splice did not replace exactly one local clade");
      rs_envelope_limits emission{.work=limits.work,.max_classes=limits.max_classes,
        .tile_classes=limits.tile_classes,.cancellation=limits.cancellation,.retain_rows=false};
      rs_envelope_detail::meter emit_work{emission,work_count,cancelled,err};
      return selected.emit_fixed_tree(*source,whole_selected,output,*s.scratch,emit_work,emitted,rs_normalization::explicit_binary,err);
    }();

}

bool rs_locus_trajectory_detail::access::materialize_structural(const rs_local_spr& prepared,
    const rs_local_contributor_detail::endpoint& endpoint,rs_fold& destination,const load_options& output,
    rs_context_limits limits,rs_joint_metrics& report,uint64_t& count,bool& cancelled,error& err) noexcept {
  report={};
  if(!prepared.usable()||destination.attempted_)
    return fail(err,errc::invalid_graph,0,"RS structural materialization needs a ready problem and fresh output");
  const auto& s=*prepared.data_;
  if(!rs_local_spr::valid_output(s,output,err))return false;
  const auto* source=s.context.carrier_view(err);if(!source)return false;
  meter work{limits,count,cancelled,err};
  if(!work.take(0)||endpoint.members.size()!=s.tree.members.size())
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"RS structural materialization member extent differs");
  for(size_t i=0;i<s.tree.members.size();++i){
    if(!work.take())return false;
    if(endpoint.members[i]!=s.tree.members[i])
      return fail(err,errc::invalid_graph,i,"RS structural materialization changes exact local members");
  }
  rs_materialize_detail::tree local{*s.scratch};
  if(!rs_local_endpoint_detail::decode_key({endpoint.words.data(),endpoint.words.size()},
      {endpoint.members.data(),endpoint.members.size()},local,*s.scratch,limits,count,cancelled,err))return false;
  if(s.protection.relevant){
    uint64_t cells{},protected_cells{};
    if(!s.protection_words||!checked_mul(local.nodes.size(),s.protection_words,cells)||cells>__SIZE_MAX__||
       !checked_mul(s.protection.relevant,s.protection_words,protected_cells)||protected_cells!=s.protected_sets.size())
      return fail(err,errc::overflow,0,"RS structural protected member geometry overflows");
    buffer<uint64_t> sets{*s.scratch,true};if(!sets.resize(size_t(cells),err))return false;
    for(size_t id=local.nodes.size();id-- >0;){
      if(!work.take())return false;
      const auto& node=local.nodes[id];const auto first=id*size_t(s.protection_words);
      if(node.logical_leaf!=none){
        size_t low{},high=s.tree.members.size();
        while(low<high){
          if(!work.take())return false;
          const auto middle=low+(high-low)/2;
          if(s.tree.members[middle]<node.logical_leaf)low=middle+1;else high=middle;
        }
        if(low==s.tree.members.size()||s.tree.members[low]!=node.logical_leaf)
          return fail(err,errc::invalid_graph,node.logical_leaf,"RS structural protected leaf identity differs");
        sets[first+low/64]=uint64_t{1}<<(low%64);s.scratch->note_copy(sizeof(uint64_t));
      }else for(unsigned side=0;side<2;++side){
        const auto child=local.children[size_t(node.children_begin+side)];
        for(uint64_t word=0;word<s.protection_words;++word){
          if(!work.take())return false;
          const auto value=sets[size_t(child*s.protection_words+word)];
          if(sets[first+size_t(word)]&value)
            return fail(err,errc::invalid_graph,id,"RS structural protected child members overlap");
          sets[first+size_t(word)]|=value;s.scratch->note_copy(sizeof(uint64_t));
        }
      }
    }
    for(uint64_t p=0;p<s.protection.relevant;++p){
      bool found=false;
      for(size_t id=0;id<local.nodes.size()&&!found;++id){
        bool same=true;
        for(uint64_t word=0;word<s.protection_words;++word){
          if(!work.take())return false;
          if(sets[id*size_t(s.protection_words)+size_t(word)]!=s.protected_sets[size_t(p*s.protection_words+word)]){same=false;break;}
        }
        found=same;
      }
      if(!found)return fail(err,errc::unsupported,p,"RS structural materialization removes a protected clade");
    }
  }
  rs_context_detail::fixed_tree whole{*s.scratch};
  if(!rs_context_detail::prepare_tree(*source,source->root(),source->root(),whole,work))return false;
  // One structural emission. Its caller independently scores this fresh whole
  // before treating the provisional local winner as an accepted witness.
  return rs_local_spr::emit_local(s,whole,local,destination,output,limits,count,cancelled,report,err)&&work.take(0);
}

rs_local_spr_outcome rs_local_spr::sweep(rs_fold& destination,const load_options& output,
    rs_local_spr_limits limits,rs_local_spr_metrics& report,error& err) noexcept {
  report={};err={};
  if(!usable()||destination.attempted_||!limits.workers||limits.workers>64||!limits.cut_batch||limits.cut_batch>8){
    fail(err,errc::invalid_graph,0,"RS local SPR sweep needs a ready problem and fresh output");return report.outcome;
  }
  auto& s=*data_;const auto* source=s.context.carrier_view(err);if(!source)return report.outcome;
  report.patterns=s.pattern_observation();
  if(limits.factor_invariant_patterns!=s.factor_policy){
    fail(err,errc::invalid_graph,0,"RS local sweep factor policy differs from preparation");return report.outcome;
  }
  if(!valid_output(s,output,err))return report.outcome;
  state::protection_scope protection_observation{s,report.protection};
  meter work{limits.kernel,report.work,report.cancelled,err};uint64_t best{};
  rs_local_spr_execution_detail::pool runtime{*s.owner};
  rs_local_spr_execution_detail::context execution{runtime,*s.scratch,report.execution};
  struct runtime_observation {
    rs_local_spr_metrics& value;uint64_t started;
    ~runtime_observation(){if(value.execution.attempted){
      value.execution.completed=value.completed;value.execution.cancelled=value.cancelled;
      value.execution.total_ns=clock_ns()-started;}}
  } runtime_observed{report,limits.workers>1?clock_ns():0};
  uint64_t chosen_cut=none,chosen_target=none;
  bool seed_verified{};
  const auto retain_seed=[&]() noexcept {
    if(!seed_verified||!destination.share_from(*source,err))return rs_local_spr_outcome::unavailable;
    report.selected={};report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;
    report.verification=report.seed_verification;
    report.retained=report.retained_is_seed=true;report.improved=false;
    report.outcome=rs_local_spr_outcome::retained_incomplete;return report.outcome;
  };
  const auto stopped=[&]() noexcept {
    if(err.code!=errc::resource_limit)return rs_local_spr_outcome::unavailable;
    report.stop_error=err;err={};return retain_seed();
  };
  const bool searched=[&]() noexcept {
    if(!work.take())return false;
    const auto width=limits.kernel.tile_classes<s.pattern_count()?limits.kernel.tile_classes:s.pattern_count();
    if(!limits.kernel.tile_classes||limits.kernel.tile_classes>64||width>s.numeric_stride)
      return fail(err,errc::invalid_graph,limits.kernel.tile_classes,"RS local SPR sweep exceeds prepared tile width");
    if(s.metrics.classes>limits.kernel.max_classes||s.metrics.nodes>limits.max_nodes||s.metrics.moves>limits.max_moves)
      return fail(err,errc::resource_limit,s.metrics.moves,"RS local SPR sweep admission limit reached");
    report.prepared=true;
    const bool seeded=source->score({limits.kernel.work.max_work-report.work},report.seed_verification,err,s.scratch);
    report.seed_work=report.seed_verification.work;
    if(!add(report.work,report.seed_work,err)||!seeded)return false;
    const auto& context=s.context.data_->metrics;
    if(report.seed_verification.score!=context.identity_total||report.seed_verification.ua_score!=context.baseline_ua)
      return fail(err,errc::invalid_graph,0,"RS local SPR seed differs from its frozen exact context");
    seed_verified=true;best=report.seed_verification.score;
    if(!work.take(0))return false;
    if(limits.workers>1){
      report.execution.attempted=true;report.execution.workers_requested=limits.workers;
      if(s.pattern_count()>1&&!runtime.ensure(limits.workers,s.metrics.classes,err))return false;
      report.execution.prepared=runtime.prepared;report.execution.serial_fallback=runtime.fallback;
      report.execution.runtime_control_bytes=runtime.owned_bytes;report.execution.runtime_stack_bytes=runtime.stack_bytes;
    }
    const auto search_begin=report.work;
    const bool complete=s.scan(limits,best,chosen_cut,chosen_target,report,err,nullptr,limits.workers>1?&execution:nullptr);
    report.search_work=report.work-search_begin;return complete;
  }();
  if(!searched)return stopped();
  report.selected={chosen_cut,chosen_target};report.no_eligible=!s.eligible_moves();
  if(chosen_cut==none){
    if(!destination.share_from(*source,err))return report.outcome;
    report.verification=report.seed_verification;report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;
    report.retained=report.retained_is_seed=report.completed=true;report.outcome=rs_local_spr_outcome::complete;return report.outcome;
  }
  // Inner trials retain no whole candidate. Construct one whole witness only
  // after the complete local sweep selects its strict terminal winner.
  const bool published=[&]() noexcept {
    rs_fold selected{};rs_joint_metrics emitted{};
    const auto emit_begin=report.work;
    const bool materialized=emit_state(s,{chosen_cut,chosen_target},selected,output,limits.kernel,
      report.work,report.cancelled,emitted,err);
    report.emit_work=report.work-emit_begin;report.materialized_nodes=emitted.materialized_nodes;report.topology_copy_bytes=emitted.topology_copy_bytes;
    if(!materialized||!work.take(0))return false;
    const bool verified=selected.score({limits.kernel.work.max_work-report.work},report.verification,err,s.scratch);
    report.verification_work=report.verification.work;
    if(!add(report.work,report.verification_work,err)||!verified||!work.take(0))return false;
    if(report.verification.score!=best)return fail(err,errc::invalid_graph,0,"RS local SPR terminal whole TOTAL differs from contextual score");
    if(!destination.share_from(selected,err))return false;
    report.score=report.verification.score;report.ua_score=report.verification.ua_score;
    report.retained=report.completed=report.improved=true;report.outcome=rs_local_spr_outcome::complete;return true;
  }();
  if(!published)return stopped();
  return report.outcome;
}

struct rs_local_spr_collection::state {
  rs_fold seed{},endpoint[16]{};
  uint64_t total[16]{},ua[16]{},count{},best{none};bool ready{};
};
namespace rs_local_spr_session_detail {
struct local_retention {
  rs_local_endpoint_detail::context_profile& profile;
  rs_locus_trajectory_detail::local_endpoint_selection& selected;
  rs_context_detail::fixed_tree whole;
  buffer<cost_row> free_rows;
  uint64_t retain{},constant_total{},constant_ua{},score_work{},decode_bound{},emission_bound{};
  uint64_t endpoint_keys[16]{};
  uint64_t* actual_trials{};
  bool structural_only{};
  local_retention(rs_local_endpoint_detail::context_profile& p,
      rs_locus_trajectory_detail::local_endpoint_selection& s,memory_budget& control,
      memory_budget& scratch,uint64_t keep) noexcept
    :profile{p},selected{s},whole{scratch},free_rows{control,true},retain{keep}{s={};}
};
}
struct rs_local_contributor_detail::endpoint_backing {
  memory_budget& memory;
  uint64_t references{1};
  endpoint payload;
  explicit endpoint_backing(memory_budget& m) noexcept:memory{m},payload{m}{}
};
bool rs_local_contributor_detail::endpoint_policy::try_retain(endpoint_backing* p) noexcept {
  return ogi::confined_ref_count_ops::try_retain(p->references);
}
void rs_local_contributor_detail::endpoint_policy::release(endpoint_backing* p) noexcept {
  if(!ogi::confined_ref_count_ops::release_last(p->references))return;
  auto& memory=p->memory;p->~endpoint_backing();memory.deallocate(p);
}
const rs_local_contributor_detail::endpoint* rs_local_contributor_detail::endpoint_payload(
    const endpoint_handle& value) noexcept {
  return value?&value->payload:nullptr;
}
bool rs_local_contributor_detail::restore_endpoint(endpoint_handle& out,endpoint& staged,
    rs_context_limits limits,uint64_t& cost,bool& cancelled,error& err) noexcept {
  if(out)return fail(err,errc::invalid_graph,0,"endpoint restore needs an empty owning handle");
  uint64_t nodes{},words{};
  if(staged.members.empty()||staged.words.empty()||staged.contextual_ua>staged.contextual_total||
     !checked_mul(staged.members.size(),2,nodes)||!nodes||!checked_mul(nodes-1,2,words)||words!=staged.words.size())
    return fail(err,errc::invalid_graph,0,"endpoint restore has invalid owned payload dimensions");
  if(limits.work.max_work<2)return fail(err,errc::resource_limit,cost,"endpoint restore has no control allowance");
  // A failed partial payload still needs its release and empty-handle store.
  auto bounded=limits;bounded.work.max_work-=2;meter work{bounded,cost,cancelled,err};
  endpoint_handle created;
  auto& memory=staged.memory;
  const bool done=[&]() noexcept {
    if(!work.take(2))return false;
    auto* allocation=memory.allocate(sizeof(endpoint_backing),err);if(!allocation)return false;
    created.reset_adopt(::new(allocation) endpoint_backing{memory});
    memory.note_copy(sizeof(memory_budget*)+sizeof(uint64_t)+sizeof(endpoint_handle));
    if(!work.take(6))return false;
    auto& payload=created->payload;
    payload.words=static_cast<buffer<uint64_t>&&>(staged.words);
    payload.members=static_cast<buffer<uint64_t>&&>(staged.members);
    payload.contextual_total=staged.contextual_total;payload.contextual_ua=staged.contextual_ua;
    out=static_cast<endpoint_handle&&>(created);
    memory.note_copy(4*sizeof(buffer<uint64_t>)+2*sizeof(uint64_t)+2*sizeof(endpoint_handle));return true;
  }();
  if(created){cost+=2;created.clear();memory.note_copy(sizeof(endpoint_handle));}
  return done;
}
void* rs_local_contributor_detail::collection::acquire(void* context,size_t bytes) noexcept {
  auto& owner=*static_cast<collection*>(context);
  return owner.memory_.allocate(bytes,owner.allocation_error_);
}
void rs_local_contributor_detail::collection::release(void* context,void* allocation) noexcept {
  static_cast<collection*>(context)->memory_.deallocate(allocation);
}
bool rs_local_contributor_detail::collection::prepare(uint64_t count,error& err) noexcept {
  if(count>16||entries_.size()||entries_.capacity()||shared_entries_.capacity())
    return fail(err,errc::invalid_graph,count,"RS structural collection needs a fresh bounded endpoint bank");
  allocation_error_={};
  const auto allocated=entries_.try_allocate(size_t(count),{this,acquire,release});
  if(!allocated){
    if(allocation_error_.code!=errc::none){err=allocation_error_;return false;}
    return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
      count,"RS structural endpoint bank cannot be prepared");
  }
  while(entries_.size()<count)
    if(!entries_.try_emplace_back(memory_))
      return fail(err,errc::invalid_graph,count,"RS structural endpoint bank prefix exceeds capacity");
  return true;
}
bool rs_local_contributor_detail::collection::prepare_shared(uint64_t count,meter& work,error& err) noexcept {
  if(count>16||entries_.capacity()||shared_entries_.capacity())
    return fail(err,errc::invalid_graph,count,"RS shared collection needs a fresh bounded endpoint bank");
  allocation_error_={};
  const auto allocated=shared_entries_.try_allocate(size_t(count),{this,acquire,release});
  if(!allocated){
    if(allocation_error_.code!=errc::none){err=allocation_error_;return false;}
    return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
      count,"RS shared endpoint bank cannot be prepared");
  }
  while(shared_entries_.size()<count){
    if(!work.take())return false;
    if(!shared_entries_.try_emplace_back())return fail(err,errc::invalid_graph,count,"RS shared endpoint bank prefix exceeds capacity");
    memory_.note_copy(sizeof(endpoint_handle));
  }
  return true;
}
const rs_local_contributor_detail::endpoint* rs_local_contributor_detail::collection::at(uint64_t index,error& err) const noexcept {
  err={};
  if(!ready_||index>=count()){
    fail(err,errc::invalid_graph,index,"RS structural endpoint is unavailable");return nullptr;
  }
  if(shared_entries_.size())return &shared_entries_[size_t(index)]->payload;
  return &entries_[size_t(index)];
}
rs_local_spr_collection::rs_local_spr_collection() noexcept=default;
rs_local_spr_collection::~rs_local_spr_collection(){if(data_){data_->~state();memory_->deallocate(data_);}}
bool rs_local_spr_collection::usable() const noexcept{return data_&&data_->ready;}
uint64_t rs_local_spr_collection::donor_count() const noexcept{return usable()?data_->count:0;}
const rs_fold* rs_local_spr_collection::donor_at(uint64_t index,error& err) const noexcept {
  err={};
  if(!usable()||index>=data_->count){fail(err,errc::invalid_graph,index,"RS local endpoint donor is unavailable");return nullptr;}
  return &data_->endpoint[size_t(index)];
}
const rs_fold* rs_local_spr_collection::best_view(error& err) const noexcept {
  err={};
  if(!usable()){fail(err,errc::invalid_graph,0,"RS local endpoint collection is unavailable");return nullptr;}
  return data_->best==none?&data_->seed:&data_->endpoint[size_t(data_->best)];
}

rs_local_spr_outcome rs_local_spr_multistart(rs_local_spr& prepared,uint64_t seed,
    memory_budget& control,const load_options& output,rs_local_spr_search_limits limits,
    rs_local_spr_collection& collection,rs_local_spr_search_metrics& report,error& err) noexcept {
  bool reused{};
  return rs_locus_trajectory_detail::access::multistart(prepared,seed,control,output,limits,collection,
    report,err,nullptr,reused);
}
rs_local_spr_outcome rs_locus_trajectory_detail::access::multistart(rs_local_spr& prepared,uint64_t seed,
    memory_budget& control,const load_options& output,rs_local_spr_search_limits limits,
    rs_local_spr_collection& collection,rs_local_spr_search_metrics& report,error& err,
    const seed_witness* witness,bool& seed_reused,rs_local_spr_execution_detail::pool* borrowed) noexcept {
  const auto started=limits.local.workers>1?clock_ns():0;
  rs_local_spr_session_detail::engine search{control};
  (void)search.begin(prepared,seed,output,limits,collection,err,witness,borrowed);
  if(search.ready)(void)search.advance(limits.starts,err,limits.local.kernel.cancellation);
  report=search.report;if(report.execution.attempted)report.execution.total_ns=clock_ns()-started;
  seed_reused=search.seed_reused;return report.outcome;
}
rs_local_spr_outcome rs_locus_trajectory_detail::access::multistart_local(rs_local_spr& prepared,uint64_t seed,
    memory_budget& control,const load_options& output,rs_local_spr_search_limits limits,
    rs_local_spr_collection& collection,rs_local_spr_search_metrics& report,error& err,
    const seed_witness* witness,bool& seed_reused,rs_local_endpoint_detail::context_profile& profile,
    uint64_t retain,local_endpoint_selection& selected,rs_local_spr_execution_detail::pool* borrowed) noexcept {
  report={};selected={};
  if(!prepared.usable()||!retain||retain>16){
    fail(err,errc::invalid_graph,retain,"RS local endpoint retention policy is invalid");return report.outcome;}
  const auto started=limits.local.workers>1?clock_ns():0;
  rs_local_spr_session_detail::local_retention local{profile,selected,control,*prepared.data_->scratch,retain};
  rs_local_spr_session_detail::engine search{control};
  (void)search.begin(prepared,seed,output,limits,collection,err,witness,borrowed,false,&local);
  if(search.ready)(void)search.advance(limits.starts,err,limits.local.kernel.cancellation);
  if(search.report.outcome!=rs_local_spr_outcome::unavailable){
    const bool finished=!search.report.cancelled&&search.finish_local(err);
    // Finalization adds actual decoder/control/scratch copies and remaps the
    // returned collection coordinates. Refresh these observations while all
    // owners are still live, before withdrawing any failed aggregate result.
    search.observe();
    if(!finished){
      if(search.report.cancelled&&err.code==errc::none)
        fail(err,errc::resource_limit,search.report.work,"RS local endpoint finalization cancelled");
      search.report.outcome=rs_local_spr_outcome::unavailable;
      search.report.retained=search.report.retained_is_seed=search.report.completed=search.report.improved=false;
      search.report.execution.completed=false;
      search.report.stop=search.report.cancelled?rs_local_spr_search_stop::cancelled:
        err.code==errc::resource_limit?rs_local_spr_search_stop::resource_limit:rs_local_spr_search_stop::invalid;
      search.report.stop_error=err;
      search.report.score=search.report.ua_score=0;
      for(auto& row:search.report.start)row.selected_donor=none;
      if(collection.data_)collection.data_->ready=false;
    }
  }
  report=search.report;if(report.execution.attempted)report.execution.total_ns=clock_ns()-started;
  seed_reused=search.seed_reused;return report.outcome;
}
rs_local_spr_outcome rs_locus_trajectory_detail::access::multistart_structural(rs_local_spr& prepared,uint64_t seed,
    memory_budget& control,rs_local_spr_search_limits limits,rs_local_contributor_detail::collection& result,
    rs_local_spr_search_metrics& report,error& err,const seed_witness* witness,bool& seed_reused,
    rs_local_endpoint_detail::context_profile& profile,uint64_t retain,rs_local_spr_execution_detail::pool* borrowed) noexcept {
  report={};seed_reused=false;
  if(result.attempted_||!prepared.usable()||!retain||retain>2){
    fail(err,errc::invalid_graph,retain,"RS structural multistart needs a fresh collection and bounded retention");return report.outcome;
  }
  result.attempted_=true;
  const auto started=limits.local.workers>1?clock_ns():0;
  const auto output_copies=result.memory_.tracked_copy_bytes();
  local_endpoint_selection selected{};
  rs_local_spr_session_detail::local_retention local{profile,selected,control,*prepared.data_->scratch,retain};
  local.structural_only=true;
  local.actual_trials=&result.actual_trials_;
  rs_local_spr_collection temporary{};
  rs_local_spr_session_detail::engine search{control};
  const load_options output{.memory=&result.memory_};
  (void)search.begin(prepared,seed,output,limits,temporary,err,witness,borrowed,false,&local);
  if(search.ready)(void)search.advance(limits.starts,err,limits.local.kernel.cancellation);
  bool finished=false;
  if(search.report.outcome!=rs_local_spr_outcome::unavailable&&!search.report.cancelled){
    const auto finalize=[&]() noexcept {
      auto& pool=*temporary.data_;const auto count=pool.count,best=pool.best;
      if(count>16)return fail(err,errc::invalid_graph,count,"RS structural temporary endpoint count exceeds its bound");
      auto allowed=limits.local.kernel;meter work{allowed,search.report.work,search.report.cancelled,err};
      const auto before=search.report.work;phase_charge phase{search.report.work,search.report.publication_work};
      struct finish_cost {rs_local_spr_search_metrics& report;uint64_t before;
        ~finish_cost(){report.finish_work+=report.work-before;}} cost{search.report,before};
      uint64_t ordered[16]{},totals[16]{},uas[16]{};
      for(uint64_t i=0;i<count;++i){
        if(!work.take())return false;
        ordered[i]=i;totals[i]=pool.total[size_t(i)];uas[i]=pool.ua[size_t(i)];
        for(uint64_t at=i;at;--at){
          if(!work.take())return false;
          if(totals[ordered[at-1]]<=totals[ordered[at]])break;
          const auto saved=ordered[at-1];ordered[at-1]=ordered[at];ordered[at]=saved;
        }
      }
      const auto keep=count<retain?count:retain;
      if(!work.take()||!result.prepare(keep,err))return false;
      const auto& members=prepared.data_->tree.members;uint64_t selected_best=none;
      for(uint64_t at=0;at<keep;++at){
        if(!work.take())return false;
        const auto ordinal=ordered[at],key_id=local.endpoint_keys[size_t(ordinal)];
        if(key_id>=search.records.size()||search.records[size_t(key_id)].first>search.words.size()||
           search.key_words>search.words.size()-search.records[size_t(key_id)].first)
          return fail(err,errc::invalid_graph,key_id,"RS structural selected key span is invalid");
        const auto first=search.records[size_t(key_id)].first;
        if(!result.entries_[size_t(at)].assign({search.words.data()+size_t(first),size_t(search.key_words)},
            {members.data(),members.size()},totals[ordinal],uas[ordinal],allowed,
            search.report.work,search.report.cancelled,err))return false;
        pool.total[size_t(at)]=totals[ordinal];pool.ua[size_t(at)]=uas[ordinal];
        if(ordinal==best)selected_best=at;
        for(uint64_t start=0;start<search.report.starts_finished;++start){
          if(!work.take())return false;
          auto& row=search.report.start[size_t(start)];
          if(row.donor==ordinal){row.selected_donor=at;row.verified=false;
            row.objective_status=rs_local_spr_objective_status::contextual_exact;}
        }
      }
      if(best!=none&&selected_best==none)
        return fail(err,errc::invalid_graph,best,"RS structural endpoint selection lost its strict best");
      if(search.report.work-before>search.report.finish_reserved_work)
        return fail(err,errc::invalid_graph,0,"RS structural endpoint copying exceeded its reserve");
      if(!work.take(0))return false;
      pool.count=keep;pool.best=selected_best;
      result.best_=selected_best;result.score_work_=local.score_work;result.ready_=true;
      search.report.local_endpoints=count;search.report.selected_endpoints=keep;
      search.finish_reserve_work=0;return true;
    };
    finished=finalize();
  }
  if(!finished){
    if(search.report.cancelled&&err.code==errc::none)
      fail(err,errc::resource_limit,search.report.work,"RS structural endpoint finalization cancelled");
    result.ready_=false;
    search.report.outcome=rs_local_spr_outcome::unavailable;
    search.report.retained=search.report.retained_is_seed=search.report.completed=search.report.improved=false;
    search.report.execution.completed=false;
    search.report.stop=search.report.cancelled?rs_local_spr_search_stop::cancelled:
      err.code==errc::resource_limit?rs_local_spr_search_stop::resource_limit:rs_local_spr_search_stop::invalid;
    search.report.stop_error=err;search.report.score=search.report.ua_score=0;
    for(auto& row:search.report.start)row.selected_donor=none;
    if(temporary.data_)temporary.data_->ready=false;
  }
  // Structural results may share the existing controller role. The engine's
  // observation already includes that provider once in this case.
  const auto output_delta=(&result.memory_==&control||&result.memory_==prepared.data_->scratch)?0:
    result.memory_.tracked_copy_bytes()-output_copies;
  if(!add(search.copied_history,output_delta,err)){
    result.ready_=false;search.report.outcome=rs_local_spr_outcome::unavailable;
    search.report.retained=search.report.completed=search.report.improved=false;
    search.report.stop=rs_local_spr_search_stop::invalid;search.report.stop_error=err;
  }
  if(temporary.data_){
    search.observe();
    if(!result.ready_){search.report.score=search.report.ua_score=0;search.report.retained_is_seed=search.report.improved=false;}
  }
  report=search.report;if(report.execution.attempted)report.execution.total_ns=clock_ns()-started;
  seed_reused=search.seed_reused;return report.outcome;
}
rs_local_spr_outcome rs_local_spr_session_detail::engine::begin(rs_local_spr& prepared,uint64_t seed,
    const load_options& output,rs_local_spr_search_limits limits,rs_local_spr_collection& collection,error& err,
    const rs_locus_trajectory_detail::seed_witness* witness,rs_local_spr_execution_detail::pool* borrowed,
    bool reserve_publication,local_retention* local) noexcept {
  this->prepared=&prepared;this->collection=&collection;this->output=output;this->limits=limits;
  this->local=local;
  this->output.native_clade_cancellation={};
  this->reserve_publication=reserve_publication;
  const auto started=limits.local.workers>1?clock_ns():0;
  seed_reused=false;
  report={};err={};report.initial_rng_state=report.attempted_rng_state=report.next_rng_state=seed;
  struct begin_time {rs_local_spr_search_metrics& report;uint64_t begin;~begin_time(){
    if(report.execution.attempted)report.execution.total_ns+=clock_ns()-begin;}} timed{report,started};
  if(collection.attempted_){fail(err,errc::invalid_graph,0,"RS local endpoint collection initialized twice");return report.outcome;}
  collection.attempted_=true;
  if(!prepared.usable()||!limits.starts||limits.starts>16||!limits.max_sweeps||limits.max_sweeps>64||
     limits.perturbations>64||limits.max_donors>16||!limits.local.workers||limits.local.workers>64||
     !limits.local.cut_batch||limits.local.cut_batch>8){
    fail(err,errc::invalid_graph,0,"RS local multistart limits or prepared problem are invalid");return report.outcome;
  }
  auto& original=*prepared.data_;
  report.patterns=original.pattern_observation();
  if(limits.local.factor_invariant_patterns!=original.factor_policy){
    fail(err,errc::invalid_graph,0,"RS local multistart factor policy differs from preparation");return report.outcome;
  }
  runtime=borrowed?borrowed:&owned_runtime;
  const auto width=limits.local.kernel.tile_classes<original.pattern_count()?
    limits.local.kernel.tile_classes:original.pattern_count();
  if(!limits.local.kernel.tile_classes||limits.local.kernel.tile_classes>64||width>original.numeric_stride||
     &control==original.owner||&control==original.scratch||
     (output.memory==&control&&(!local||!local->structural_only))||
     !rs_local_spr::valid_output(original,output,err)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"RS local multistart providers or tile capacity are invalid");
    return report.outcome;
  }
  if(original.metrics.nodes>limits.local.max_nodes||original.metrics.moves>limits.local.max_moves||
     original.metrics.classes>limits.local.kernel.max_classes){
    fail(err,errc::resource_limit,original.metrics.moves,"RS local multistart initial admission ceiling reached");return report.outcome;
  }
  const auto n=original.tree.nodes.size();uint64_t word_capacity{},word_bytes{},record_bytes{},key_bytes{},capacity_bytes{};
  if(!checked_mul(n,2,key_words)||key_words>__SIZE_MAX__||
     !checked_mul(key_words,limits.max_keys,word_capacity)||word_capacity>__SIZE_MAX__||
     !checked_mul(word_capacity,sizeof(uint64_t),word_bytes)||word_bytes>__SIZE_MAX__||
     !checked_mul(limits.max_keys,sizeof(key_record),record_bytes)||record_bytes>__SIZE_MAX__||
     !checked_mul(key_words,sizeof(uint64_t),key_bytes)||key_bytes>__SIZE_MAX__||
     !checked_add(word_bytes,record_bytes,capacity_bytes)||!checked_add(capacity_bytes,key_bytes,capacity_bytes)){
    fail(err,errc::overflow,0,"RS local multistart key capacity overflows");return report.outcome;
  }
  const auto* source=original.context.carrier_view(err);if(!source)return report.outcome;
  auto admitted=limits.local.kernel;meter work{admitted,report.work,report.cancelled,err};
  control_copies=control.tracked_copy_bytes();scratch_copies=original.scratch->tracked_copy_bytes();
  const auto consume=[&](uint64_t amount) noexcept {
    if(!add(report.work,amount,err)||report.work>limits.local.kernel.work.max_work)
      return fail(err,errc::overflow,0,"RS local multistart exceeded its WORK allowance");
    return true;
  };
  const auto remaining=[&]() noexcept {
    auto next=limits.local.kernel;next.work.max_work-=report.work;return next;
  };
  {
    phase_charge phase{report.work,report.start_work};auto initial=limits.local;initial.kernel=remaining();
    const bool built=working.initialize_selected(original.context,nullptr,0,false,control,*original.scratch,
      initial,working_preparation,err,&original);
    if(built)report.patterns=working.data_->pattern_observation();
    report.cancelled=report.cancelled||working_preparation.cancelled;
    if(!consume(working_preparation.work)||!built)return report.outcome;
  }
  auto& current=*working.data_;
  struct protection_observation {rs_local_spr::state& state;rs_local_spr_search_metrics& report;
    ~protection_observation(){report.protection=state.protection_observation();}}
    protection{current,report};
  if(original.protection.enabled){
    phase_charge phase{report.work,report.start_work};
    if(!current.bind_protection(original.bound_cuts.data(),original.bound_cuts.size(),work))return report.outcome;
    current.protection.requested=original.protection.requested;
  }
  if(!next.nodes.reserve(n,err)||!next.children.reserve(n-1,err))return report.outcome;
  auto* allocation=control.allocate(sizeof(rs_local_spr_collection::state),err);if(!allocation)return report.outcome;
  collection.memory_=&control;collection.data_=::new(allocation) rs_local_spr_collection::state{};
  auto& pool=*collection.data_;
  report.prepared=true;
  {
    phase_charge phase{report.work,report.seed_work};
    if(!work.take())return report.outcome;
    if(witness){
      if(!witness->source.shares_backing(*source)||!witness->verification.completed||
          witness->verification.status!=rs_status::complete||
          witness->verification.classes!=source->observations().class_count()||
          witness->verification.sites!=source->observations().site_count()||
          witness->verification.logical_leaves!=source->observations().leaf_count()){
        fail(err,errc::invalid_graph,0,"RS trajectory seed does not pin this verified whole");return report.outcome;
      }
      report.seed_verification=witness->verification;
      // This is a copied completed receipt, not another numerical score pass.
      report.seed_verification.work=0;control.note_copy(sizeof(rs_score_metrics));seed_reused=true;
    }else{
      const bool verified=source->score({limits.local.kernel.work.max_work-report.work},report.seed_verification,err,original.scratch);
      if(!consume(report.seed_verification.work)||!verified)return report.outcome;
    }
    rs_context_metrics context{};
    if(!original.context.inspect(context,err))return report.outcome;
    if(report.seed_verification.score!=context.identity_total||report.seed_verification.ua_score!=context.baseline_ua){
      fail(err,errc::invalid_graph,0,"RS local multistart seed differs from its fixed context");return report.outcome;
    }
    if((!local||!local->structural_only)&&!pool.seed.share_from(*source,err))return report.outcome;
    pool.ready=true;report.retained=report.retained_is_seed=true;
    report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;
  }
  if(local){
    phase_charge phase{report.work,report.publication_work};
    if(!prepare_local(err))return report.outcome;
  }
  rng=seed;draws=0;key_baseline=control.current();
  if(!reserve_finish(1,err))return stopped(err);
  admitted.work.max_work-=finish_reserve_work;
  if(limits.local.workers>1){
    report.execution.attempted=true;report.execution.workers_requested=limits.local.workers;
    const bool available=original.pattern_count()<2||runtime->ensure(limits.local.workers,original.metrics.classes,err);
    key_baseline=control.current();
    report.execution.prepared=runtime->prepared;report.execution.serial_fallback=runtime->fallback;
    report.execution.runtime_control_bytes=runtime->owned_bytes;report.execution.runtime_stack_bytes=runtime->stack_bytes;
    if(!available)return stopped(err);
  }
  if(!limits.max_keys){fail(err,errc::resource_limit,0,"RS local multistart key limit reached");
    return stopped(err,nullptr,0,rs_local_spr_search_stop::key_limit);}
  {
    phase_charge phase{report.work,report.key_work};
    if(!work.take()||!records.reserve(size_t(limits.max_keys),err)||!words.reserve(size_t(word_capacity),err)||
       !key.reserve(size_t(key_words),err))return stopped(err);
  }
  observe();uint64_t seed_key{};
  if(!intern(false,seed_key,work,err))return stopped(err);
  records[size_t(seed_key)].endpoint=true;records[size_t(seed_key)].total=report.score;records[size_t(seed_key)].ua=report.ua_score;
  ready=true;report.outcome=rs_local_spr_outcome::retained_incomplete;observe();return report.outcome;
}
void rs_local_spr_session_detail::engine::observe() noexcept {
    auto& original=*prepared->data_;auto& pool=*collection->data_;
    report.attempted_rng_state=rng;report.rng_draws=draws;report.keys=records.size();report.donors=pool.count;
    report.best_donor=pool.best;report.retained_is_seed=pool.best==none;
    if(pool.best==none){report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;}
    else{report.score=pool.total[size_t(pool.best)];report.ua_score=pool.ua[size_t(pool.best)];}
    report.improved=report.score<report.seed_verification.score;
    const auto key_charge=control.current()-key_baseline;
    report.key_bytes=key_charge;if(key_charge>report.key_peak_bytes)report.key_peak_bytes=key_charge;
    uint64_t copied{};
    if(checked_add(control.tracked_copy_bytes()-control_copies,original.scratch->tracked_copy_bytes()-scratch_copies,copied)&&
       checked_add(copied,copied_history,copied))report.copy_bytes=copied;
    if(working.usable()){
      report.protection=working.data_->protection_observation();
      using member=uint64_t rs_local_spr_protection_metrics::*;
      constexpr member cumulative[]{&rs_local_spr_protection_metrics::rebuilds,&rs_local_spr_protection_metrics::pair_tests,
        &rs_local_spr_protection_metrics::excluded_pairs,&rs_local_spr_protection_metrics::work,
        &rs_local_spr_protection_metrics::binding_work,&rs_local_spr_protection_metrics::index_work,
        &rs_local_spr_protection_metrics::count_work,&rs_local_spr_protection_metrics::copy_bytes};
      for(auto field:cumulative){uint64_t value{};
        const auto delta=report.protection.*field-protection_baseline.*field;
        report.protection.*field=checked_add(protection_history.*field,delta,value)?value:none;
      }
    }
    report.execution.completed=report.completed;report.execution.cancelled=report.cancelled;
}
rs_local_spr_outcome rs_local_spr_session_detail::engine::stopped(error& err,
    rs_local_spr_start_metrics* active,uint64_t active_draws,rs_local_spr_search_stop cause) noexcept {
    observe();
    terminal=true;
    auto& pool=*collection->data_;
    if(err.code!=errc::resource_limit){
      pool.ready=false;report.retained=false;report.score=report.ua_score=0;
      report.stop=rs_local_spr_search_stop::invalid;report.stop_error=err;
      report.outcome=rs_local_spr_outcome::unavailable;return report.outcome;
    }
    const auto stop=report.cancelled?rs_local_spr_search_stop::cancelled:
      cause==rs_local_spr_search_stop::none?rs_local_spr_search_stop::resource_limit:cause;
    if(active){active->attempted_rng_state=rng;active->rng_draws=draws-active_draws;active->stop=stop;}
    report.stop=stop;report.stop_error=err;err={};report.outcome=rs_local_spr_outcome::retained_incomplete;
    return report.outcome;
}
bool rs_local_spr_session_detail::engine::consume(uint64_t amount,error& err) noexcept {
  if(!add(report.work,amount,err)||report.work>limits.local.kernel.work.max_work-finish_reserve_work)
    return fail(err,errc::overflow,0,"RS local multistart exceeded its WORK allowance");
  return true;
}
bool rs_local_spr_session_detail::engine::reserve_finish(uint64_t points,error& err) noexcept {
  if(local)return true;
  if(!reserve_publication)return true;
  uint64_t needed{};
  if(!checked_mul(points,report.seed_verification.work,needed))
    return fail(err,errc::overflow,points,"RS local publication reserve overflows");
  if(report.work>limits.local.kernel.work.max_work||needed>limits.local.kernel.work.max_work-report.work)
    return fail(err,errc::resource_limit,report.work,"RS local search cannot reserve fresh publication gates");
  finish_reserve_work=needed;return true;
}
rs_context_limits rs_local_spr_session_detail::engine::remaining() const noexcept {
  auto result=limits.local.kernel;const auto available=result.work.max_work-finish_reserve_work;
  result.work.max_work=report.work<=available?available-report.work:0;return result;
}
namespace {
bool close_dual(const cost_row& attached,const rs_context_row& bound,const cost_row& free,
    uint64_t& total,uint64_t& ua,meter& work) noexcept {
  uint64_t fixed=none,inside=none;
  for(unsigned a=0;a<4;++a){uint64_t x{},y{};
    if(!work.take(2)||!rs_context_detail::sum_cost(attached.cost[a],bound.outside[a],x,work.err)||
       !rs_context_detail::sum_cost(attached.cost[a],free.cost[a],y,work.err))return false;
    if(x<fixed)fixed=x;
    if(y<inside)inside=y;
  }
  if(fixed==none||inside==none||inside>fixed||fixed-inside>1)
    return fail(work.err,errc::invalid_graph,bound.class_id,"RS local reference/free closures disagree");
  if(!checked_mul(fixed,bound.weight,total)||!checked_mul(fixed-inside,bound.weight,ua))
    return fail(work.err,errc::overflow,bound.class_id,"RS local dual objective weight overflows");
  return true;
}
}
bool rs_local_spr_session_detail::engine::prepare_local(error& err) noexcept {
  auto& original=*prepared->data_;auto& selected=*local;
  auto limits=this->limits.local.kernel;meter work{limits,report.work,report.cancelled,err};
  if(!selected.profile.matches(original.context))
    return fail(err,errc::invalid_graph,0,"RS local endpoint profile does not bind this exact context");
  const auto* source=original.context.carrier_view(err);if(!source)return false;
  if(!selected.structural_only&&
     !rs_context_detail::prepare_tree(*source,source->root(),source->root(),selected.whole,work))return false;
  const auto n=original.tree.nodes.size(),m=original.tree.members.size();
  if(!selected.free_rows.resize(size_t(original.pattern_count()),err))return false;
  for(uint64_t at=0;at<original.pattern_count();++at){
    if(!work.take())return false;
    const auto* row=selected.profile.row(original.pattern_class(at));
    if(!row)return fail(err,errc::invalid_graph,at,"RS local free boundary class is unavailable");
    selected.free_rows[size_t(at)]=*row;control.note_copy(sizeof(cost_row));
  }
  if(original.metrics.patterns.enabled)for(const auto& in:original.pattern_owner().invariant_patterns){
    if(!work.take())return false;
    const auto* bound=original.context.row(in.class_id);const auto* free=selected.profile.row(in.class_id);
    if(!bound||!free)return fail(err,errc::invalid_graph,in.class_id,"RS local invariant dual row is unavailable");
    cost_row attached{};for(unsigned a=0;a<4;++a)attached.cost[a]=in.attached[a];
    uint64_t total{},ua{};
    if(!close_dual(attached,*bound,*free,total,ua,work)||total!=in.weighted_contribution)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,in.class_id,"RS local invariant TOTAL changed");
    if(!add(selected.constant_total,total,err)||!add(selected.constant_ua,ua,err))return false;
  }
  if(selected.constant_total!=original.metrics.patterns.constant_total)
    return fail(err,errc::invalid_graph,0,"RS local invariant dual baseline differs");
  if(selected.structural_only){
    const auto N=source->node_count(),E=source->alternative_count(),L=source->observations().leaf_count();
    uint64_t edges{},per_class{},per_entry{},needed{};
    const auto count=selected.retain<this->limits.max_donors?selected.retain:this->limits.max_donors;
    if(!m||!N||!checked_mul(E,4,edges)||!checked_add(L,edges,per_class)||!checked_add(per_class,1,per_class)||
       !checked_mul(per_class,source->observations().class_count(),selected.score_work)||
       !checked_add(key_words,m,per_entry)||!checked_mul(count,per_entry,needed)||!checked_add(needed,1024,needed))
      return fail(err,errc::overflow,0,"RS structural endpoint finish bound overflows");
    if(report.work>limits.work.max_work||needed>limits.work.max_work-report.work)
      return fail(err,errc::resource_limit,report.work,"RS structural endpoint copy reserve is unavailable");
    // Only exact key/member copying and ordered finalization are reserved.
    // The whole DP cost remains a diagnostic for the outer fresh gates.
    finish_reserve_work=needed;report.finish_reserved_work=needed;report.round_verification_reserve=0;
    report.owned_local_endpoints=true;selected.profile.clear();return work.take(0);
  }
  uint64_t volume{};
  for(uint64_t id=0;id<source->slot_count();++id){
    if(!work.take())return false;
    const auto* slot=source->slot(id);
    if(!slot||!add(volume,slot->clade.count,err))return false;
  }
  const auto N=source->node_count(),E=source->alternative_count(),L=source->observations().leaf_count();
  if(selected.whole.nodes.size()!=N||selected.whole.children.size()!=E)
    return fail(err,errc::invalid_graph,0,"RS local endpoint source snapshot dimensions differ");
  uint64_t local_volume{},sum{},twice{},edges{},linear{},one{},per{},needed{},round_score{};
  if(!m||!N||!checked_add(m,1,sum)||!checked_mul(m,sum,local_volume)||!local_volume||
     !checked_add(volume,local_volume/2-1,volume)||
     !checked_mul(E,4,edges)||!checked_add(L,edges,sum)||!checked_add(sum,1,sum)||
     !checked_mul(sum,source->observations().class_count(),selected.score_work)||
     !rs_local_endpoint_detail::decode_work_bound(n,m,selected.decode_bound,err)||
     !checked_mul(N,4,linear)||!linear||!checked_mul(E,3,edges)||
     !checked_add(linear-1,edges,linear)||!checked_mul(L,2,twice)||
     !checked_add(linear,twice,linear)||!checked_add(linear,volume,selected.emission_bound)||
     !checked_add(N,E,one)||!checked_add(one,selected.emission_bound,selected.emission_bound)||
     !checked_add(selected.emission_bound,selected.decode_bound,one)||!checked_add(one,selected.score_work,per))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"RS local endpoint finish bound overflows");
  const auto count=selected.retain<this->limits.max_donors?selected.retain:this->limits.max_donors;
  round_score=selected.score_work;
  if(!checked_mul(count,per,needed)||!checked_add(needed,round_score,needed)||!checked_add(needed,1024,needed))
    return fail(err,errc::overflow,0,"RS local endpoint finish reserve overflows");
  if(report.work>limits.work.max_work||needed>limits.work.max_work-report.work)
    return fail(err,errc::resource_limit,report.work,"RS local endpoint finish reserve is unavailable");
  finish_reserve_work=needed;report.finish_reserved_work=needed;report.round_verification_reserve=round_score;
  report.owned_local_endpoints=true;
  selected.profile.clear();
  return work.take(0);
}
bool rs_local_spr_session_detail::engine::local_objective(uint64_t& total,uint64_t& ua,
    meter& work,error& err) noexcept {
  auto& current=*working.data_;auto& retained=*local;
  total=retained.constant_total;ua=retained.constant_ua;
  rs_local_spr_score_metrics scored{};
  for(uint64_t first=0;first<current.pattern_count();){
    const auto left=current.pattern_count()-first;
    const auto columns=left<limits.local.kernel.tile_classes?left:limits.local.kernel.tile_classes;
    if(!current.freeze(first,columns,work,scored))return false;
    ++scored.tiles;
    for(uint64_t c=0;c<columns;++c){
      if(!work.take())return false;
      const auto id=current.pattern_class(first+c);const auto* row=current.context.row(id);
      if(!row||first+c>=retained.free_rows.size())
        return fail(err,errc::invalid_graph,id,"RS local endpoint dual class is unavailable");
      uint64_t t{},u{};
      if(!close_dual(current.frozen[size_t(c)],*row,retained.free_rows[size_t(first+c)],t,u,work)||
         !add(total,t,err)||!add(ua,u,err))return false;
    }
    first+=columns;
  }
  return add(report.tiles,scored.tiles,err)&&add(report.frozen_cells,scored.frozen_cells,err)&&work.take(0);
}
bool rs_local_spr_session_detail::engine::decode_local(uint64_t key_id,rs_materialize_detail::tree& out,
    meter& work,error& err) noexcept {
  if(key_id>=records.size()||records[size_t(key_id)].first>words.size()||
     key_words>words.size()-records[size_t(key_id)].first)
    return fail(err,errc::invalid_graph,key_id,"RS selected local endpoint key span is invalid");
  const auto first=records[size_t(key_id)].first;const auto& members=prepared->data_->tree.members;
  const auto before=report.work;
  const bool decoded=rs_local_endpoint_detail::decode_key({words.data()+size_t(first),size_t(key_words)},
    {members.data(),members.size()},out,*prepared->data_->scratch,work.limits,report.work,report.cancelled,err);
  if(report.work-before>local->decode_bound)
    return fail(err,errc::invalid_graph,key_id,"RS local endpoint decode exceeded its reserve bound");
  return decoded;
}
bool rs_local_spr_session_detail::engine::finish_local(error& err) noexcept {
  if(!local||!collection->data_)return fail(err,errc::invalid_graph,0,"RS local endpoint finalization is unavailable");
  auto& retained=*local;auto& pool=*collection->data_;auto& current=*working.data_;
  const auto temporary_count=pool.count,temporary_best=pool.best;
  retained.selected.temporary_count=temporary_count;
  if(temporary_count>16)return fail(err,errc::invalid_graph,temporary_count,"RS local endpoint count exceeds bound");
  auto allowed=limits.local.kernel;
  if(retained.score_work>allowed.work.max_work)return fail(err,errc::resource_limit,0,"RS round score reserve is unavailable");
  allowed.work.max_work-=retained.score_work;
  meter work{allowed,report.work,report.cancelled,err};
  const auto before=report.work;phase_charge phase{report.work,report.publication_work};
  struct finish_cost {rs_local_spr_search_metrics& report;uint64_t before;
    ~finish_cost(){report.finish_work+=report.work-before;}} cost{report,before};
  uint64_t ordered[16]{},totals[16]{},uas[16]{};
  for(uint64_t id=0;id<temporary_count;++id){
    if(!work.take())return false;
    ordered[id]=id;totals[id]=pool.total[size_t(id)];uas[id]=pool.ua[size_t(id)];
    for(uint64_t at=id;at;--at){
      if(!work.take())return false;
      if(totals[ordered[at-1]]<=totals[ordered[at]])break;
      const auto saved=ordered[at-1];ordered[at-1]=ordered[at];ordered[at]=saved;
    }
  }
  const auto count=temporary_count<retained.retain?temporary_count:retained.retain;
  uint64_t selected_best=none;
  for(uint64_t at=0;at<count;++at){
    const auto temporary=ordered[at];rs_materialize_detail::tree decoded{*prepared->data_->scratch};
    if(!decode_local(retained.endpoint_keys[temporary],decoded,work,err))return false;
    const auto emission_begin=report.work;rs_joint_metrics emission{};
    if(!rs_local_spr::emit_local(current,retained.whole,decoded,pool.endpoint[size_t(at)],output,
        allowed,report.work,report.cancelled,emission,err))return false;
    if(report.work-emission_begin>retained.emission_bound)
      return fail(err,errc::invalid_graph,temporary,"RS local endpoint emission exceeded its reserve bound");
    ++report.endpoint_materializations;rs_score_metrics verification{};
    const bool verified=pool.endpoint[size_t(at)].score({allowed.work.max_work-report.work},verification,err,prepared->data_->scratch);
    if(!add(report.work,verification.work,err)||!verified||!work.take(0))return false;
    if(verification.work!=retained.score_work||verification.score!=totals[temporary]||verification.ua_score!=uas[temporary])
      return fail(err,errc::invalid_graph,temporary,"RS selected endpoint fresh whole TOTAL/UA differs");
    ++report.endpoint_verifications;pool.total[size_t(at)]=verification.score;pool.ua[size_t(at)]=verification.ua_score;
    retained.selected.temporary_ordinal[at]=temporary;
    control.note_copy(sizeof(uint64_t));
    if(temporary==temporary_best)selected_best=at;
    for(uint64_t start=0;start<report.starts_finished;++start){
      if(!work.take())return false;
      auto& row=report.start[size_t(start)];
      if(row.donor==temporary){
        row.verified=true;row.objective_status=rs_local_spr_objective_status::whole_verified;row.selected_donor=at;}
    }
  }
  if(temporary_best!=none&&selected_best==none)
    return fail(err,errc::invalid_graph,temporary_best,"RS selected endpoint set lost the strict best");
  pool.count=count;pool.best=selected_best;retained.selected.count=count;
  report.local_endpoints=temporary_count;report.selected_endpoints=count;report.donors=count;
  report.best_donor=selected_best;finish_reserve_work=retained.score_work;
  if(report.work-before>report.finish_reserved_work-retained.score_work)
    return fail(err,errc::invalid_graph,0,"RS endpoint finalization exceeded its reserve");
  return work.take(0);
}
bool rs_local_spr_session_detail::engine::intern(bool visited,uint64_t& index,meter& work,error& err) noexcept {
    auto& current=*working.data_;
    phase_charge phase{report.work,report.key_work};
    if(!current.key_into(key,control,work))return false;
    if(key.size()!=key_words)return fail(err,errc::invalid_graph,0,"RS local multistart exact key extent changed");
    for(size_t i=0;i<records.size();++i){
      bool same=true;
      for(uint64_t at=0;at<key_words;++at){
        if(!work.take())return false;
        if(words[size_t(records[i].first+at)]!=key[size_t(at)]){same=false;break;}
      }
      if(same){index=i;if(visited&&!add(report.visited_duplicates,1,err))return false;return work.take(0);}
    }
    if(records.size()>=limits.max_keys){report.stop=rs_local_spr_search_stop::key_limit;
      return fail(err,errc::resource_limit,records.size(),"RS local multistart key limit reached");}
    const auto first=words.size();
    for(const auto value:key){
      if(!work.take()||!words.push(value,err))return false;
      control.note_copy(sizeof(uint64_t));
    }
    if(!work.take()||!records.push({first},err))return false;
    control.note_copy(sizeof(key_record));index=records.size()-1;return work.take(0);
}
bool rs_local_spr_session_detail::engine::rebuild(bool reset,rs_local_spr_pair pair,meter& work,error& err) noexcept {
    auto& original=*prepared->data_;auto& current=*working.data_;const auto n=original.tree.nodes.size();
    phase_charge phase{report.work,report.start_work};const auto before=report.work;
    const bool built=[&]() noexcept {
      if(reset){
        if(!next.nodes.resize(n,err)||!next.children.resize(n-1,err))return false;
        for(size_t id=0;id<n;++id){
          if(!work.take())return false;
          const auto& input=original.tree.nodes[id];next.nodes[id]={};
          next.nodes[id].logical_leaf=input.logical_leaf;next.nodes[id].children_begin=input.children_begin;
          next.nodes[id].child_count=input.child_count;
        }
        for(size_t at=0;at<n-1;++at){if(!work.take())return false;next.children[at]=original.tree.children[at];}
      }else if(!rs_spr_detail::snapshot(current.tree,pair.cut,pair.target,next,current.path,work))return false;
      return current.adopt(next,limits.local,work);
    }();
    if(!add(report.topology_work,report.work-before,err))return false;
    if(built)++report.topology_rebuilds;
    return built;
}
rs_local_spr_outcome rs_local_spr_session_detail::engine::advance(uint64_t quota,error& err,ogi::stop_token cancellation) noexcept {
  if(!ready||terminal){fail(err,errc::invalid_graph,0,"RS local multistart controller is not resumable");return rs_local_spr_outcome::unavailable;}
  if(!quota||next_start==limits.starts)return report.outcome;
  const auto previous_token=limits.local.kernel.cancellation;
  ogi::stop_source stop{};const auto request=[&]() noexcept {(void)stop.request_stop();};
  ogi::stop_callback prior{previous_token,request},caller{cancellation,request};
  limits.local.kernel.cancellation=stop.get_token();
  struct clear_token {rs_context_limits& limits;ogi::stop_token previous;~clear_token(){limits.cancellation=previous;}}
    clear{limits.local.kernel,previous_token};
  auto& original=*prepared->data_;auto& current=*working.data_;auto& pool=*collection->data_;
  rs_local_spr_execution_detail::context execution{*runtime,*original.scratch,report.execution};
  auto admitted=limits.local.kernel;admitted.work.max_work-=finish_reserve_work;
  meter work{admitted,report.work,report.cancelled,err};
  rs_local_spr_start_metrics* active{};uint64_t active_draws{};
  rs_local_spr_search_stop cause{rs_local_spr_search_stop::none};
  const auto consume=[&](uint64_t amount) noexcept {return this->consume(amount,err);};
  const auto stopped=[&]() noexcept {return this->stopped(err,active,active_draws,
    cause==rs_local_spr_search_stop::none?report.stop:cause);};
  const auto rebuild=[&](bool reset,rs_local_spr_pair pair) noexcept {return this->rebuild(reset,pair,work,err);};
  const auto intern=[&](bool visited,uint64_t& index) noexcept {return this->intern(visited,index,work,err);};
  const auto left=limits.starts-next_start,end=next_start+(quota<left?quota:left);
  const auto started=limits.local.workers>1?clock_ns():0;
  struct runtime_observation {rs_local_spr_search_metrics& r;uint64_t begin;
    ~runtime_observation(){if(r.execution.attempted){r.execution.total_ns+=clock_ns()-begin;
      r.execution.completed=r.completed;r.execution.cancelled=r.cancelled;}}}
    time{report,started};
  for(uint64_t start=next_start;start<end;++start){
    auto& row=report.start[size_t(start)];active=&row;active_draws=draws;
    row.ordinal=start;row.initial_rng_state=row.attempted_rng_state=rng;row.next_rng_state=report.next_rng_state;
    row.attempted=true;++report.starts_attempted;
    if(!rebuild(true,{}))return stopped();
    if(start)for(uint64_t step=0;step<limits.perturbations;++step){
      if(!current.eligible_moves())break;
      rs_local_spr_pair selected{};
      {
        phase_charge phase{report.work,report.start_work};uint64_t ordinal{};
        if(!work.take()||!rs_spr_detail::draw_ordinal(rng,current.eligible_moves(),ordinal,draws,rng,work))return stopped();
        bool found{};
        for(auto cut:current.order){
          if(!work.take())return stopped();
          if(!cut)continue;
          const auto count=current.cut_moves(cut);
          if(ordinal>=count){ordinal-=count;continue;}
          for(auto target:current.order){
            if(!work.take())return stopped();
            if(current.legal(cut,target)){
              bool allowed{};if(!current.admitted(cut,target,work,allowed))return stopped();
              if(!allowed)continue;
              if(!ordinal){selected={current.tree.nodes[size_t(cut)].source,current.tree.nodes[size_t(target)].source};found=true;break;}
              --ordinal;
            }
          }
          break;
        }
        if(!found){fail(err,errc::invalid_graph,0,"RS local multistart perturbation ordinal disagrees");return stopped();}
      }
      if(!rebuild(false,selected))return stopped();
      ++row.perturbations;
    }
    uint64_t current_key{};
    if(!intern(false,current_key))return stopped();
    const auto prior=records[size_t(current_key)].first_start;
    if(prior!=none){
      phase_charge phase{report.work,report.publication_work};
      if(!work.take())return stopped();
      const auto& previous=report.start[size_t(prior)];
      if(!previous.verified&&(!local||previous.objective_status!=rs_local_spr_objective_status::contextual_exact)){
        fail(err,errc::invalid_graph,prior,"RS local multistart duplicate has no completed prior objective");return stopped();}
      row.duplicate_of=prior;row.start_duplicate=row.endpoint_duplicate=true;row.verified=previous.verified;
      row.objective_status=previous.verified?rs_local_spr_objective_status::whole_verified:previous.objective_status;
      row.selected_donor=previous.selected_donor;
      row.contextual_total=previous.contextual_total;row.score=previous.score;row.ua_score=previous.ua_score;row.donor=previous.donor;
      row.completed=previous.completed;row.plateau=previous.plateau;row.no_eligible=previous.no_eligible;row.stop=previous.stop;
      row.attempted_rng_state=row.next_rng_state=rng;row.rng_draws=draws-active_draws;
      ++report.start_duplicates;++report.endpoint_duplicates;++report.starts_finished;report.next_rng_state=rng;
      next_start=start+1;
      if(!row.completed)capped=true;
      active=nullptr;continue;
    }
    records[size_t(current_key)].first_start=start;
    uint64_t total{};
    {
      phase_charge phase{report.work,report.start_work};rs_local_spr_score_metrics identity{};
      const bool scored=current.identity(remaining(),identity,err);
      report.cancelled=report.cancelled||identity.cancelled;
      if(!consume(identity.work)||!add(report.tiles,identity.tiles,err)||!add(report.frozen_cells,identity.frozen_cells,err)||!scored)return stopped();
      total=identity.contextual_total;row.contextual_total=total;
    }
    for(uint64_t sweep=0;sweep<limits.max_sweeps;++sweep){
      rs_local_spr_metrics scan{};uint64_t best=total,cut=none,target=none;bool trial_limited{};
      {
        phase_charge phase{report.work,report.sweep_work};auto scan_limits=limits.local;scan_limits.kernel=remaining();
        scan_limits.max_trials=limits.local.max_trials-report.moves_scored;
        ++report.sweeps_attempted;
        const bool complete=current.scan(scan_limits,best,cut,target,scan,err,&trial_limited,
          limits.local.workers>1?&execution:nullptr,local?local->actual_trials:nullptr);
        report.cancelled=report.cancelled||scan.cancelled;
        const bool counted=consume(scan.work)&&add(report.moves_scored,scan.moves_scored,err)&&
          add(row.moves_scored,scan.moves_scored,err)&&add(report.tiles,scan.tiles,err)&&add(report.frozen_cells,scan.frozen_cells,err)&&
          add(report.patched_cells,scan.patched_cells,err)&&add(report.reused_rows,scan.reused_rows,err)&&
          rs_local_spr_execution_detail::observe_batch(report.batch,scan.batch,err);
        if(!counted||!complete){if(trial_limited)cause=rs_local_spr_search_stop::trial_limit;return stopped();}
        ++report.sweeps_completed;++row.sweeps;
      }
      if(cut==none){
        row.completed=true;row.no_eligible=!current.eligible_moves();
        // A completed empty protected domain has no eligible descent plateau.
        // Keep the older unrestricted report convention for existing callers.
        row.plateau=!current.protection.enabled||!row.no_eligible;break;
      }
      if(!rebuild(false,{cut,target}))return stopped();
      total=best;row.contextual_total=total;++report.strict_steps;++row.strict_steps;
      if(!intern(true,current_key))return stopped();
      if(sweep+1==limits.max_sweeps){row.stop=rs_local_spr_search_stop::sweep_limit;capped=true;}
    }
    {
      phase_charge phase{report.work,report.publication_work};auto& record=records[size_t(current_key)];
      if(record.endpoint){
        if(record.total!=total){fail(err,errc::invalid_graph,current_key,"RS local multistart duplicate endpoint TOTAL differs");return stopped();}
        if(!work.take())return stopped();
        row.endpoint_duplicate=true;row.donor=record.donor;row.score=record.total;row.ua_score=record.ua;
        ++report.endpoint_duplicates;
      }else{
        if(pool.count>=limits.max_donors){cause=rs_local_spr_search_stop::donor_limit;
          fail(err,errc::resource_limit,pool.count,"RS local multistart donor limit reached");return stopped();}
        if(!reserve_finish(pool.count+2,err))return stopped();
        admitted.work.max_work=limits.local.kernel.work.max_work-finish_reserve_work;
        const auto donor=pool.count;
        uint64_t endpoint_total{},endpoint_ua{};
        if(local){
          if(!local_objective(endpoint_total,endpoint_ua,work,err))return stopped();
          if(endpoint_total!=total){fail(err,errc::invalid_graph,current_key,"RS local endpoint dual TOTAL differs");return stopped();}
          if(!work.take())return stopped();
          local->endpoint_keys[donor]=current_key;control.note_copy(sizeof(uint64_t));
        }else{
          rs_fold endpoint{};rs_joint_metrics emission{};rs_score_metrics verification{};
          if(!rs_local_spr::emit_state(current,{},endpoint,output,admitted,report.work,report.cancelled,emission,err))return stopped();
          ++report.endpoint_materializations;
          const bool verified=endpoint.score({admitted.work.max_work-report.work},verification,err,original.scratch);
          if(!consume(verification.work)||!verified)return stopped();
          if(verification.score!=total){fail(err,errc::invalid_graph,current_key,"RS local multistart endpoint whole TOTAL differs");return stopped();}
          ++report.endpoint_verifications;
          if(!work.take())return stopped();
          if(!pool.endpoint[size_t(donor)].share_from(endpoint,err))return stopped();
          endpoint_total=verification.score;endpoint_ua=verification.ua_score;
        }
        pool.total[size_t(donor)]=endpoint_total;pool.ua[size_t(donor)]=endpoint_ua;++pool.count;
        record.endpoint=true;record.donor=donor;record.total=endpoint_total;record.ua=endpoint_ua;
        row.donor=donor;row.score=endpoint_total;row.ua_score=endpoint_ua;
        const auto previous=pool.best==none?report.seed_verification.score:pool.total[size_t(pool.best)];
        if(endpoint_total<previous)pool.best=donor;
      }
      row.verified=(!local||row.donor==none)&&(!local||!local->structural_only);
      row.objective_status=row.verified?rs_local_spr_objective_status::whole_verified:rs_local_spr_objective_status::contextual_exact;
      if(!local)row.selected_donor=row.donor;
      row.attempted_rng_state=row.next_rng_state=rng;row.rng_draws=draws-active_draws;
      ++report.starts_finished;report.next_rng_state=rng;
      next_start=start+1;
      if(row.plateau)++report.plateaus;
    }
    active=nullptr;
  }
  observe();report.no_eligible=!current.eligible_moves();
  if(next_start<limits.starts){report.completed=false;report.outcome=rs_local_spr_outcome::retained_incomplete;return report.outcome;}
  report.completed=!capped;report.stop=capped?rs_local_spr_search_stop::sweep_limit:rs_local_spr_search_stop::none;
  report.outcome=capped?rs_local_spr_outcome::retained_incomplete:rs_local_spr_outcome::complete;
  return report.outcome;
}
bool rs_local_spr_session_detail::access::topology(const rs_local_spr& prepared,
    rs_materialize_detail::tree& out,uint64_t& cut,buffer<uint64_t>& ids,buffer<uint64_t>& cuts,
    buffer<uint64_t>& members,memory_budget& scratch,rs_context_limits limits,uint64_t& count,bool& cancelled,error& err) noexcept {
  if(!prepared.usable())return fail(err,errc::invalid_graph,0,"RS local snapshot preparation is unavailable");
  const auto& s=*prepared.data_;const auto* source=s.context.carrier_view(err);if(!source)return false;
  meter work{limits,count,cancelled,err};rs_context_detail::fixed_tree whole{scratch};
  if(!rs_context_detail::prepare_tree(*source,source->root(),s.metrics.anchor_cut,whole,work))return false;
  if(whole.nodes.size()!=source->node_count())
    return fail(err,errc::unsupported,whole.nodes.size(),"RS owned local source needs a complete fixed carrier");
  if(!out.nodes.resize(whole.nodes.size(),err)||!out.children.resize(whole.children.size(),err)||
     !ids.resize(whole.nodes.size(),err))return false;
  for(size_t i=0;i<whole.nodes.size();++i){
    if(!work.take())return false;
    const auto& node=whole.nodes[i];
    out.nodes[i]={};out.nodes[i].logical_leaf=node.logical_leaf;
    out.nodes[i].children_begin=node.children_begin;out.nodes[i].child_count=node.child_count;ids[i]=node.source;
    scratch.note_copy(sizeof(rs_materialize_detail::node)+sizeof(uint64_t));
  }
  for(size_t i=0;i<whole.children.size();++i){if(!work.take())return false;out.children[i]=whole.children[i];scratch.note_copy(sizeof(uint64_t));}
  cuts.clear();members.clear();
  for(size_t i=0;i<s.bound_cuts.size();++i){
    if(!work.take()||!cuts.push(s.bound_cuts[i],err))return false;
    scratch.note_copy(sizeof(uint64_t));
    const auto first=s.bound_offsets[i],end=s.bound_offsets[i+1];
    if(!members.push(end-first,err))return false;
    scratch.note_copy(sizeof(uint64_t));
    for(uint64_t at=first;at<end;++at){if(!work.take()||!members.push(s.bound_members[size_t(at)],err))return false;
      scratch.note_copy(sizeof(uint64_t));}
  }
  cut=s.metrics.anchor_cut;return work.take(0);
}
bool rs_local_spr_session_detail::access::rebuild_owned(const rs_fold& basis,
    const rs_materialize_detail::tree& tree,ogi::span<const uint64_t> ids,uint64_t cut,
    ogi::span<const uint64_t> cuts,bool protected_mode,uint64_t requested,
    rs_fold& source,rs_context& context,rs_local_spr& prepared,rs_local_spr_session_budgets budgets,
    const load_options& output,rs_local_spr_search_limits limits,uint64_t& count,uint64_t& copies,error& err,
    rs_context_metrics* context_report,rs_local_spr_preparation_metrics* preparation_report) noexcept {
  bool cancelled{};meter work{limits.local.kernel,count,cancelled,err};
  const auto n=tree.nodes.size(),leaves=basis.observations().leaf_count();
  if(!basis.usable()||!n||ids.count!=n||leaves>n||cut>=n||(!protected_mode&&cuts.count))
    return fail(err,errc::invalid_graph,cut,"RS owned local source identity is invalid");
  memory_budget* roles[]{budgets.observations,budgets.context,budgets.owner,budgets.scratch,budgets.control,output.memory};
  for(size_t i=0;i<6;++i){
    if(!roles[i]||roles[i]==basis.storage_->memory_||roles[i]==basis.storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,i,"RS local detached providers must be separate from BASIS");
    for(size_t j=0;j<i;++j)if(roles[i]==roles[j])
      return fail(err,errc::invalid_graph,i,"RS local detached providers must be distinct");
  }
  buffer<uint8_t> seen{*budgets.scratch,true};buffer<uint64_t> canonical{*budgets.scratch,true},stack{*budgets.scratch,true};
  if(!seen.resize(n,err)||!canonical.resize(n,err))return false;
  for(size_t i=0;i<n;++i){
    if(!work.take())return false;
    const auto& node=tree.nodes[i];const auto id=ids[i];
    if(id>=n||seen[size_t(id)]||node.children_begin>tree.children.size()||
       node.child_count>tree.children.size()-node.children_begin||
       (node.logical_leaf==none?node.child_count!=2:node.child_count!=0||node.logical_leaf>=leaves||id!=node.logical_leaf))
      return fail(err,errc::invalid_graph,i,"RS owned local source IDs are not an exact permutation");
    seen[size_t(id)]=1;
    for(uint64_t c=0;c<node.child_count;++c){const auto child=tree.children[size_t(node.children_begin+c)];
      if(!work.take())return false;
      if(child<=i||child>=n||ids[size_t(child)]>=id)
        return fail(err,errc::invalid_graph,i,"RS owned local source order differs");}
  }
  auto owned=output;owned.memory=budgets.observations;
  if(!source.detach_fixed_from(basis,tree,owned,*budgets.scratch,limits.local.kernel,count,cancelled,copies,err))return false;
  uint64_t next=leaves;buffer<uint64_t> cursors{*budgets.scratch,true};
  if(!cursors.resize(n,err)||!stack.push(0,err))return false;
  while(!stack.empty()){
    if(!work.take())return false;
    const auto id=stack[stack.size()-1];const auto& node=tree.nodes[size_t(id)];
    if(cursors[size_t(id)]<node.child_count){const auto child=tree.children[size_t(node.children_begin+cursors[size_t(id)]++)];
      if(!stack.push(child,err))return false;}
    else{canonical[size_t(id)]=node.logical_leaf==none?next++:node.logical_leaf;stack.pop();}
  }
  if(next!=n)return fail(err,errc::invalid_graph,next,"RS owned local canonical extent differs");
  buffer<rs_fold_node> reordered{*budgets.scratch,true};buffer<uint64_t> remap{*budgets.scratch,true};
  if(!reordered.resize(n,err)||!remap.resize(n,err))return false;
  for(size_t i=0;i<n;++i){if(!work.take())return false;
    reordered[size_t(ids[i])]=source.storage_->nodes_[size_t(canonical[i])];remap[size_t(canonical[i])]=ids[i];}
  for(size_t i=0;i<n;++i){if(!work.take())return false;source.storage_->nodes_[i]=reordered[i];}
  for(auto& alternative:source.storage_->alternatives_){if(!work.take())return false;alternative=remap[size_t(alternative)];}
  source.storage_->root_=ids[0];uint64_t bytes{},edge_bytes{};
  if(!checked_mul(n,sizeof(rs_fold_node),bytes)||!checked_mul(source.storage_->alternatives_.size(),sizeof(uint64_t),edge_bytes)||
     !checked_add(bytes,edge_bytes,bytes)||!add(copies,bytes,err))return false;
  budgets.observations->note_copy(bytes);
  auto kernel=limits.local.kernel;kernel.work.max_work-=count;rs_context_metrics contextual{};
  const bool contextualized=context.initialize(source,cut,*budgets.context,*budgets.scratch,kernel,contextual,err);
  if(context_report)*context_report=contextual;
  if(!add(count,contextual.work,err)||!contextualized)return false;
  auto local=limits.local;local.kernel.work.max_work-=count;rs_local_spr_preparation_metrics preparation{};
  const bool built=protected_mode?prepared.initialize_protected(context,cuts.data,size_t(cuts.count),*budgets.owner,
      *budgets.scratch,local,preparation,err):prepared.initialize(context,*budgets.owner,*budgets.scratch,local,preparation,err);
  if(preparation_report)*preparation_report=preparation;
  if(!add(count,preparation.work,err)||!built)return false;
  if(protected_mode){prepared.data_->protection.requested=requested;
    prepared.data_->metrics.protection=prepared.data_->protection_observation();}
  return count<=limits.local.kernel.work.max_work||fail(err,errc::overflow,count,"RS local rebuild exceeded WORK");
}
bool rs_local_spr_session_detail::access::detach(const rs_local_spr& original,rs_fold& source,
    rs_context& context,rs_local_spr& prepared,rs_local_spr_session_budgets budgets,const load_options& output,
    rs_local_spr_search_limits limits,rs_local_spr_session_metrics& report,error& err) noexcept {
  if(!original.usable())return fail(err,errc::invalid_graph,0,"RS local owned input is unavailable");
  const auto& old=*original.data_;
  const auto width=limits.local.kernel.tile_classes<old.pattern_count()?limits.local.kernel.tile_classes:old.pattern_count();
  if(limits.local.factor_invariant_patterns!=old.factor_policy||width>old.numeric_stride)
    return fail(err,errc::invalid_graph,0,"RS local owned policy exceeds preparation");
  const auto* basis=old.context.carrier_view(err);if(!basis)return false;
  memory_budget* roles[]{budgets.observations,budgets.context,budgets.owner,budgets.scratch,budgets.control,output.memory};
  for(auto* role:roles)if(role==old.owner||role==old.scratch||role==old.context.data_->memory||
      role==basis->storage_->memory_||role==basis->storage_->observation_owner_->memory_)
    return fail(err,errc::invalid_graph,0,"RS local owned providers must detach original provider domains");
  uint64_t before[6]{};for(size_t i=0;i<6;++i)before[i]=roles[i]->tracked_copy_bytes();
  rs_materialize_detail::tree tree{*budgets.scratch};buffer<uint64_t> ids{*budgets.scratch,true},
    cuts{*budgets.scratch,true},members{*budgets.scratch,true};
  bool cancelled{};uint64_t cut{},count{},copies{},binding_work{};
  struct observation {rs_local_spr_session_metrics& report;uint64_t& count;uint64_t& binding;memory_budget** roles;uint64_t* before;
    ~observation(){report.setup_work=count;report.copy_bytes=0;for(size_t i=0;i<6;++i){uint64_t next{};
      const auto delta=roles[i]->tracked_copy_bytes()-before[i];
      report.copy_bytes=checked_add(report.copy_bytes,delta,next)?next:none;}
      uint64_t phases{};if(checked_add(binding,report.context.work,phases)&&
        checked_add(phases,report.preparation.work,phases)&&phases<=count)report.clone_work=count-phases;}}
    observed{report,count,binding_work,roles,before};
  const bool bound=topology(original,tree,cut,ids,cuts,members,*budgets.scratch,limits.local.kernel,count,cancelled,err);
  binding_work=count;if(!bound)return false;
  if(!rebuild_owned(*basis,tree,{ids.data(),ids.size()},cut,{cuts.data(),cuts.size()},old.protection.enabled,
      old.protection.requested,source,context,prepared,budgets,output,limits,count,copies,err,
      &report.context,&report.preparation))return false;
  if(!context.inspect(report.context,err))return false;
  report.preparation=prepared.data_->metrics;report.setup_work=count;
  report.clone_work=count-binding_work-report.context.work-report.preparation.work;return true;
}
bool rs_local_spr_session_detail::access::collection_transfer(rs_local_spr_collection& from,
    rs_local_spr_collection& to,error& err) noexcept {
  if(to.attempted_||!from.usable())return fail(err,errc::invalid_graph,0,"RS local finish needs a fresh collection");
  to.data_=from.data_;to.memory_=from.memory_;to.attempted_=true;from.data_=nullptr;from.memory_=nullptr;return true;
}
bool rs_local_spr_session_detail::access::working_topology(const engine& e,rs_materialize_detail::tree& out,
    rs_context_limits limits,uint64_t& count,bool& cancelled,error& err,memory_budget& provider) noexcept {
  if(!e.working.usable())return fail(err,errc::invalid_graph,0,"RS local working topology is unavailable");
  meter work{limits,count,cancelled,err};const auto& tree=e.working.data_->tree;
  if(!out.nodes.resize(tree.nodes.size(),err)||!out.children.resize(tree.children.size(),err))return false;
  for(size_t i=0;i<tree.nodes.size();++i){if(!work.take())return false;const auto& in=tree.nodes[i];
    out.nodes[i]={};out.nodes[i].logical_leaf=in.logical_leaf;out.nodes[i].children_begin=in.children_begin;out.nodes[i].child_count=in.child_count;
    provider.note_copy(sizeof(rs_materialize_detail::node));}
  for(size_t i=0;i<tree.children.size();++i){if(!work.take())return false;out.children[i]=tree.children[i];provider.note_copy(sizeof(uint64_t));}
  return work.take(0);
}
bool rs_local_spr_session_detail::access::restore_working(engine& e,const rs_materialize_detail::tree& tree,
    rs_context_limits limits,uint64_t& count,bool& cancelled,error& err) noexcept {
  meter work{limits,count,cancelled,err};return e.working.data_->adopt(tree,e.limits.local,work);
}
bool rs_local_spr_session_detail::access::verify_working(engine& e,rs_context_limits limits,
    uint64_t& count,bool& cancelled,rs_score_metrics& verified,error& err) noexcept {
  rs_fold point{};rs_joint_metrics emitted{};
  if(!rs_local_spr::emit_state(*e.working.data_,{},point,e.output,limits,count,cancelled,emitted,err))return false;
  const bool scored=point.score({limits.work.max_work-count},verified,err,e.working.data_->scratch);
  return add(count,verified.work,err)&&scored;
}
bool rs_local_spr_session_detail::access::restore_donor(engine& e,uint64_t ordinal,
    const rs_materialize_detail::tree& tree,uint64_t total,uint64_t ua,rs_context_limits limits,
    uint64_t& count,bool& cancelled,error& err) noexcept {
  auto& pool=*e.collection->data_;
  if(ordinal!=pool.count||ordinal>=16)return fail(err,errc::malformed,ordinal,"RS local restored donor order differs");
  if(!restore_working(e,tree,limits,count,cancelled,err))return false;
  rs_fold point{};rs_joint_metrics emitted{};rs_score_metrics verified{};
  if(!rs_local_spr::emit_state(*e.working.data_,{},point,e.output,limits,count,cancelled,emitted,err))return false;
  const bool scored=point.score({limits.work.max_work-count},verified,err,e.working.data_->scratch);
  if(!add(count,verified.work,err)||!scored)return false;
  if(verified.score!=total||verified.ua_score!=ua)return fail(err,errc::malformed,ordinal,"RS local restored donor whole score differs");
  if(!pool.endpoint[size_t(ordinal)].share_from(point,err))return false;
  pool.total[size_t(ordinal)]=total;pool.ua[size_t(ordinal)]=ua;++pool.count;
  const auto previous=pool.best==none?e.report.seed_verification.score:pool.total[size_t(pool.best)];
  if(total<previous)pool.best=ordinal;
  return true;
}
bool rs_local_spr_session_detail::access::donor_totals(const engine& e,uint64_t ordinal,
    uint64_t& total,uint64_t& ua,error& err) noexcept {
  if(!e.collection->usable()||ordinal>=e.collection->data_->count)
    return fail(err,errc::invalid_graph,ordinal,"RS local donor ordinal is unavailable");
  total=e.collection->data_->total[size_t(ordinal)];ua=e.collection->data_->ua[size_t(ordinal)];return true;
}
rs_resolution rs_local_spr_session_detail::access::source_policy(const rs_fold& source) noexcept {
  return source.storage_?source.storage_->policy_:rs_resolution::native_multiway;
}
bool rs_local_spr_session_detail::access::uses_provider(const rs_fold& source,const memory_budget* provider) noexcept {
  return source.storage_&&provider&&(provider==source.storage_->memory_||
    (source.storage_->observation_owner_&&provider==source.storage_->observation_owner_->memory_));
}
void rs_local_spr_session_detail::access::set_source_metadata(rs_fold& source,rs_resolution policy,
    rs_normalization normalization) noexcept {
  source.storage_->policy_=policy;source.storage_->metrics_.normalization=normalization;
}
void rs_local_spr_session_detail::access::seal_restored(engine& e) noexcept {
  for(auto& row:e.report.start)if(row.verified){
    row.objective_status=rs_local_spr_objective_status::whole_verified;row.selected_donor=row.donor;}
  e.copied_history=e.report.copy_bytes;e.control_copies=e.control.tracked_copy_bytes();
  e.scratch_copies=e.prepared->data_->scratch->tracked_copy_bytes();
  e.protection_history=e.report.protection;e.protection_baseline=e.working.data_->protection_observation();
}

bool rs_local_refinement_detail::access::initialize(rs_local_spr& out,const rs_context& context,
    const uint64_t* cuts,size_t count,const rs_local_contributor_detail::endpoint& seed,
    memory_budget& owner,memory_budget& scratch,rs_local_spr_limits limits,
    rs_local_spr_preparation_metrics& report,error& err) noexcept {
  rs_materialize_detail::tree decoded{scratch};uint64_t work{};bool cancelled{};
  rs_context_metrics current{};
  if(!context.inspect(current,err)||seed.members.size()!=current.part_leaves){report={};return fail(err,errc::invalid_graph,0,"RS refinement seed member dimensions differ");}
  const auto* carrier=context.carrier_view(err);if(!carrier){report={};return false;}
  auto cursor=carrier->begin_clade(current.cut);uint64_t member{};meter binding{limits.kernel,work,cancelled,err};
  for(const auto expected:seed.members){
    if(!binding.take()||!carrier->next_clade(cursor,member)||member!=expected){report={};report.work=work;report.cancelled=cancelled;
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"RS refinement seed changes exact context members");}}
  const bool valid=rs_local_endpoint_detail::decode_key({seed.words.data(),seed.words.size()},
    {seed.members.data(),seed.members.size()},decoded,scratch,limits.kernel,work,cancelled,err);
  report={};report.work=work;report.cancelled=cancelled;if(!valid)return false;
  auto remaining=limits;remaining.kernel.work.max_work=work<=limits.kernel.work.max_work?limits.kernel.work.max_work-work:0;
  rs_local_spr_preparation_metrics prepared{};
  const bool ready=out.initialize_selected(context,cuts,count,true,owner,scratch,remaining,prepared,err,nullptr,true,&decoded);
  report=prepared;report.cancelled|=cancelled;
  return add(report.work,work,err)&&ready;
}

bool rs_local_refinement_detail::access::generate(rs_local_spr& prepared,rs_local_refinement_seed request,
    const buffer<uint64_t>& basis_key,buffer<uint64_t>& generated_key,memory_budget& key_owner,rs_context_limits limits,
    rs_local_refinement_record& record,uint64_t& used,bool& cancelled,error& err) noexcept {
  used=0;cancelled=false;
  if(!prepared.usable())return fail(err,errc::invalid_graph,0,"generated start needs a prepared local problem");
  auto& s=*prepared.data_;rs_materialize_detail::tree next{*s.scratch};rs_local_start_detail::metrics made{};
  const auto marks=s.protection.relevant?ogi::span<const uint8_t>{s.protection_marks.data(),s.protection_marks.size()}:ogi::span<const uint8_t>{};
  const bool built=rs_local_start_detail::construct(s.tree,marks,request.kind,request.generator_seed,request.generator_depth,
    next,*s.scratch,limits,made,err);
  used=made.work;cancelled=made.cancelled;record.generator_next_rng=made.next_rng;record.generator_draws=made.draws;
  record.generator_edits=made.edits;record.required_groups=made.required_groups;
  if(!built)return false;
  // The meter uses the original cumulative ceiling with the already spent
  // constructor prefix, rather than granting the constructor a second budget.
  meter cumulative{limits,used,cancelled,err};
  if(!cumulative.take()||!generated_key.reserve(basis_key.size(),err)||
     !s.adopt(next,rs_local_spr_limits{.kernel=limits},cumulative)||!s.key_into(generated_key,key_owner,cumulative))return false;
  if(!cumulative.take())return false;
  record.constructions=1;record.duplicate_starts=made.duplicate_basis;return true;
}

// Both the compatible one-shot operation and the owned multi-start operation
// use this exact neighborhood engine. Mutable geometry and the next NNI/SPR
// phase survive only while the caller pins the same immutable context.
namespace rs_local_refinement_detail {
struct one_shot_endpoints {
  rs_local_contributor_detail::endpoint saved[2];
  uint64_t count{};
  explicit one_shot_endpoints(memory_budget& c) noexcept
    :saved{rs_local_contributor_detail::endpoint{c},rs_local_contributor_detail::endpoint{c}}{}
};
}
struct rs_local_refinement_detail::access::kernel {
  rs_local_spr& prepared;
  const rs_local_endpoint_detail::context_profile& profile;
  rs_local_refinement_limits limits;
  memory_budget& control;
  rs_local_refinement_record& record;
  rs_local_refinement_metrics report{};
  rs_local_prepared_spr_metrics spr{};
  prepared_search* arrivals{};
  rs_local_prepared_spr_policy spr_policy{rs_local_prepared_spr_policy::best_complete};
  one_shot_endpoints* legacy{};
  buffer<uint64_t> key;
  buffer<rs_local_nni_detail::edge> edges;
  rs_materialize_detail::tree next;
  rs_local_nni_detail::responses response;
  uint64_t certificates{},constant_ua{},current_total{},current_ua{},spent{},finish{},capture_reserve{},key_limit{128};
  spr_cut_cursor spr_cursor{};
  uint64_t spr_best{},spr_cut{none},spr_target{none},cut_limit{none};
  bool spr_pending{},spr_cursored{};
  bool initialized{},complete{},spr_next{},seed_objective_pending{},cancelled{},terminal{},canonical_keys{};
  kernel(rs_local_spr& p,const rs_local_endpoint_detail::context_profile& f,
      rs_local_refinement_limits l,memory_budget& c,rs_local_refinement_record& r,one_shot_endpoints* old=nullptr) noexcept
    :prepared{p},profile{f},limits{l},control{c},record{r},legacy{old},
     key{c,true},edges{*p.data_->scratch,true},next{*p.data_->scratch},response{*p.data_->scratch},
     seed_objective_pending{r.structural_retention}{}
  bool begin_call(rs_context_limits requested,error& err) noexcept {
    report={};spr={};spent=0;cancelled=false;limits.kernel=requested;
    if(arrivals){finish=capture_reserve;return finish<requested.work.max_work||fail(err,errc::resource_limit,0,"RS prepared numerical WORK is unavailable");}
    if(!legacy)return fail(err,errc::invalid_graph,0,"RS refinement endpoint owner is unavailable");
    uint64_t words{};const auto& s=*prepared.data_;
    return (checked_mul(s.tree.nodes.size(),2,words)&&checked_add(words,s.tree.members.size(),finish)&&
      checked_mul(finish,limits.retain,finish)&&checked_add(finish,1024,finish)&&finish<limits.kernel.work.max_work)||
      fail(err,errc::resource_limit,0,"RS refinement cannot reserve complete endpoint export");
  }
  bool retain_arrival(uint64_t,uint64_t,rs_context_limits,error&) noexcept;
  bool run(uint64_t quantum,error&) noexcept;
  bool export_to(rs_local_contributor_detail::collection&,error&) noexcept;
};

bool rs_local_refinement_detail::access::kernel::run(uint64_t quantum,error& err) noexcept {
  namespace local=rs_local_contributor_detail;namespace nni=rs_local_nni_detail;
  auto& s=*prepared.data_;const auto* source=s.context.carrier_view(err);if(!source)return false;
  const auto& members=s.tree.members;uint64_t key_words{};
  if(!checked_mul(s.tree.nodes.size(),2,key_words))return fail(err,errc::overflow,0,"RS refinement key extent overflows");
  auto numerical=limits.kernel;numerical.work.max_work-=finish;
  struct observed_prefix {uint64_t& work;bool& cancelled;rs_local_refinement_metrics& report;
    ~observed_prefix(){report.search_work=work;report.cancelled|=cancelled;}} observed{spent,cancelled,report};
  meter work{numerical,spent,cancelled,err};
  const auto remaining=[&]() noexcept {auto k=numerical;k.work.max_work=spent<=k.work.max_work?k.work.max_work-spent:0;return k;};
  const auto copy_endpoint=[&](local::endpoint& out,ogi::span<const uint64_t> words,uint64_t total,uint64_t ua) noexcept {
    return out.assign(words,{members.data(),members.size()},total,ua,numerical,spent,cancelled,err);
  };
  const auto exchange=[&](local::endpoint& a,local::endpoint& b) noexcept {
    auto words=static_cast<buffer<uint64_t>&&>(a.words);a.words=static_cast<buffer<uint64_t>&&>(b.words);b.words=static_cast<buffer<uint64_t>&&>(words);
    auto names=static_cast<buffer<uint64_t>&&>(a.members);a.members=static_cast<buffer<uint64_t>&&>(b.members);b.members=static_cast<buffer<uint64_t>&&>(names);
    const auto t=a.contextual_total,u=a.contextual_ua;a.contextual_total=b.contextual_total;a.contextual_ua=b.contextual_ua;b.contextual_total=t;b.contextual_ua=u;
  };
  const auto retain=[&](uint64_t total,uint64_t ua) noexcept {
    if(++certificates>key_limit)return fail(err,errc::resource_limit,certificates,"RS refinement exact key limit reached");
    // The prepared working subset sees each complete structural arrival,
    // before the compatible two-endpoint filter can discard it.
    if(arrivals)return retain_arrival(total,ua,numerical,err);
    auto& saved=legacy->saved;auto& count=legacy->count;
    for(uint64_t i=0;i<count;++i){bool same=saved[i].words.size()==key.size();
      for(size_t j=0;same&&j<key.size();++j){if(!work.take())return false;same=saved[i].words[j]==key[j];}
      if(same)return (saved[i].contextual_total==total&&saved[i].contextual_ua==ua)||
        fail(err,errc::invalid_graph,i,"RS refinement duplicate key has contradictory objectives");
    }
    if(record.structural_retention){
      // Keep the strict-first best and the first complete distinct structure,
      // irrespective of that representative's score. No score-only eviction.
      if(count&&total<saved[0].contextual_total){
        local::endpoint replacement{control};
        if(!copy_endpoint(replacement,{key.data(),key.size()},total,ua))return false;
        if(count==1&&limits.retain==2){
          if(!copy_endpoint(saved[1],{saved[0].words.data(),saved[0].words.size()},
              saved[0].contextual_total,saved[0].contextual_ua))return false;
          ++count;
        }
        exchange(saved[0],replacement);return true;
      }
      if(count==limits.retain)return true;
    }else if(count==limits.retain&&total>=saved[count-1].contextual_total)return true;
    local::endpoint replacement{control};if(!copy_endpoint(replacement,{key.data(),key.size()},total,ua))return false;
    const auto at=count<limits.retain?count++:count-1;exchange(saved[at],replacement);
    if(count==2&&saved[1].contextual_total<saved[0].contextual_total)exchange(saved[0],saved[1]);
    return true;
  };
  const auto evaluate=[&](ogi::span<const nni::edge> selected) noexcept {
    const nni::patterns patterns{s.pattern_map(),s.metrics.patterns.enabled,s.metrics.classes,s.metrics.patterns.constant_total,constant_ua};
    nni::metrics scored{};const bool done=response.evaluate(*source,s.context,profile,s.tree,patterns,selected,remaining(),scored,err);
    cancelled|=scored.cancelled;
    // Actual complete objective prefixes survive a later terminal/key stop.
    if(seed_objective_pending){
      seed_objective_pending=false;
      if(scored.classes_completed==s.metrics.classes)++record.seed_evaluations;
    }
    return add(spent,scored.work,err)&&add(report.node_class_cells,scored.node_class_cells,err)&&
      add(report.edge_class_cells,scored.edge_class_cells,err)&&add(report.tiles,scored.tiles,err)&&
      add(record.candidates_scored,scored.candidates_completed,err)&&done;
  };
  uint64_t call_neighborhoods{},call_cuts{};
  const bool done=[&]() noexcept {
    if(!initialized){
    if(!profile.matches(s.context))return fail(err,errc::invalid_graph,0,"RS refinement free boundary differs");
    if(!work.take()||!key.reserve(size_t(key_words),err)||!edges.reserve(s.tree.nodes.size(),err))return false;
    if(s.metrics.patterns.enabled)for(const auto& row:s.pattern_owner().invariant_patterns){
      if(!work.take())return false;
      const auto* fixed=s.context.row(row.class_id);const auto* free=profile.row(row.class_id);
      if(!fixed||!free)return fail(err,errc::invalid_graph,row.class_id,"RS refinement invariant dual row is absent");
      cost_row attached{};for(unsigned a=0;a<4;++a)attached.cost[a]=row.attached[a];uint64_t t{},u{};
      if(!close_dual(attached,*fixed,*free,t,u,work)||t!=row.weighted_contribution||!add(constant_ua,u,err))return false;
    }
    if(record.structural_retention&&!limits.max_trials)return fail(err,errc::resource_limit,0,"generated seed trial admission exhausted");
    if(!evaluate({})||!s.key_into(key,control,work,canonical_keys))return false;
    current_total=response.identity_total();current_ua=response.identity_ua();
    if(!retain(current_total,current_ua))return false;
    initialized=true;record.seed_ready=true;record.seed_total=current_total;record.seed_ua=current_ua;record.prefix_ready=true;
    }
    while(call_neighborhoods<quantum&&(spr_pending||record.nni_attempted+record.spr_attempted<limits.max_neighborhoods)){
      if(spr_next&&call_cuts==cut_limit)break;
      ++call_neighborhoods;
      if(!spr_pending&&record.candidates_scored+record.seed_evaluations>=limits.max_trials){record.stop=rs_local_refinement_stop::trial_limit;break;}
      uint64_t chosen_cut=none,chosen_target=none,best=current_total,best_ua=current_ua;
      bool strict{};
      if(!spr_next){
        ++record.nni_attempted;edges.clear();
        for(const auto id:s.order){
          if(!work.take())return false;
          if(!id||s.tree.nodes[size_t(id)].logical_leaf!=none||(s.protection.relevant&&s.protection_marks[size_t(id)]))continue;
          if(!work.take()||!edges.push({id},err))return false;
          s.scratch->note_copy(sizeof(nni::edge));
        }
        uint64_t candidates{};if(!checked_mul(edges.size(),2,candidates))return fail(err,errc::overflow,0,"RS NNI candidate extent overflows");
        if(candidates>limits.max_trials-record.candidates_scored-record.seed_evaluations){record.stop=rs_local_refinement_stop::trial_limit;break;}
        if(!evaluate({edges.data(),edges.size()}))return false;
        if(response.identity_total()!=current_total||response.identity_ua()!=current_ua)
          return fail(err,errc::invalid_graph,0,"RS NNI identity dual objective changed");
        ++record.nni_completed;record.prefix_completed=true;
        uint64_t nearest=none,swap{};uint64_t near_total=none,near_ua{};
        for(size_t e=0;e<edges.size();++e)for(uint64_t side=0;side<2;++side){
          if(!work.take())return false;
          const auto t=response.candidate_total(e,side),u=response.candidate_ua(e,side);
          if(t<near_total){nearest=e;swap=side;near_total=t;near_ua=u;}
        }
        if(nearest==none){record.stop=rs_local_refinement_stop::no_eligible;complete=true;break;}
        const auto x=edges[size_t(nearest)].child,p=s.tree.nodes[size_t(x)].parent;
        const auto a=s.tree.children[size_t(s.tree.nodes[size_t(x)].children_begin)];
        const auto b=s.tree.children[size_t(s.tree.nodes[size_t(x)].children_begin+1)];
        const auto l=s.tree.children[size_t(s.tree.nodes[size_t(p)].children_begin)];
        const auto r=s.tree.children[size_t(s.tree.nodes[size_t(p)].children_begin+1)];const auto c=l==x?r:l;
        chosen_cut=s.tree.nodes[size_t(swap?a:b)].source;chosen_target=s.tree.nodes[size_t(c)].source;
        best=near_total;best_ua=near_ua;strict=best<current_total;
        if(!rs_spr_detail::snapshot(s.tree,chosen_cut,chosen_target,next,*s.scratch,work))return false;
        if(!strict){
          record.nni_plateau=true;
          // A complete nonimproving neighbor is still a useful structural
          // alternative. Adopt only in private, export, then stop/escape from
          // the unchanged certified current topology below.
          rs_materialize_detail::tree prior{*s.scratch};
          if(!rs_spr_detail::snapshot(s.tree,none,none,prior,*s.scratch,work)||!s.adopt(next,rs_local_spr_limits{.kernel=remaining()},work)||!evaluate({}))return false;
          if(response.identity_total()!=best||response.identity_ua()!=best_ua)
            return fail(err,errc::invalid_graph,0,"RS NNI retained alternative realization differs");
          if(!s.key_into(key,control,work,canonical_keys)||!retain(best,best_ua)||!s.adopt(prior,rs_local_spr_limits{.kernel=remaining()},work))return false;
          if(!limits.max_spr_escapes){record.stop=rs_local_refinement_stop::nni_plateau;complete=true;break;}
          spr_next=true;continue;
        }
      }else{
        if(!spr_pending){
          if(record.spr_attempted>=limits.max_spr_escapes){record.stop=rs_local_refinement_stop::spr_limit;break;}
          ++record.spr_attempted;s.nni_mode=false;
          if(!s.rebuild_protection(work))return false;
          const bool cursor_enabled=cut_limit!=none;
          // Admit provider/coordinate, best/tie and phase stores before the
          // new cursor is installed. Refusal leaves no newly installed cursor.
          if(cursor_enabled&&!work.take(10))return false;
          spr_cursored=cursor_enabled;
          if(cursor_enabled)spr_cursor={&control};
          spr_best=current_total;spr_cut=spr_target=none;
          spr_pending=true;
          if(cursor_enabled)control.note_copy(sizeof(spr_cut_cursor)+3*sizeof(uint64_t)+2*sizeof(bool));
        }
        auto policy=rs_local_spr_limits{.kernel=remaining()};policy.cut_batch=8;policy.max_trials=limits.max_trials-record.candidates_scored-record.seed_evaluations;
        rs_local_spr_metrics scanned{};bool trials{};uint64_t actual_trials{};
        const auto scratch_entry=s.scratch->current();
        auto scope=spr_scan_result::exhausted;
        const bool swept=[&]() noexcept {
          if(spr_policy==rs_local_prepared_spr_policy::first_improving_cut){
            scope=s.scan_first_cut(policy,spr_best,spr_cut,spr_target,scanned,err,&trials,&actual_trials,
              spr_cursored?&spr_cursor:nullptr,cut_limit-call_cuts);
            return scope==spr_scan_result::improving_cut||scope==spr_scan_result::exhausted||scope==spr_scan_result::yielded;
          }
          const bool done=s.scan(policy,spr_best,spr_cut,spr_target,scanned,err,&trials,nullptr,&actual_trials,
            rs_local_prepared_spr_policy::best_complete,nullptr,nullptr,spr_cursored?&spr_cursor:nullptr,cut_limit-call_cuts);
          if(done&&spr_cursored&&spr_cursor.yielded)scope=spr_scan_result::yielded;
          return done;
        }();
        cancelled|=scanned.cancelled;
        const bool charged=add(spent,scanned.work,err)&&add(record.candidates_scored,actual_trials,err);
        if(arrivals){
          rs_local_prepared_spr_metrics observed{};observed.attempted=true;
          observed.batch=scanned.batch;observed.work=scanned.work;observed.candidates_scored=actual_trials;
          observed.cuts_completed=scanned.cuts_completed;observed.tiles=scanned.tiles;
          observed.neighborhood=record.spr_attempted;observed.next_cut=spr_cursored?spr_cursor.next:none;
          observed.neighborhood_cuts=spr_cursored?spr_cursor.cuts:scanned.cuts_completed;
          observed.advances=1;observed.pending=observed.yielded=swept&&scope==spr_scan_result::yielded;
          observed.frozen_cells=scanned.frozen_cells;observed.patched_cells=scanned.patched_cells;observed.reused_rows=scanned.reused_rows;
          observed.scratch_entry_bytes=scratch_entry;observed.scratch_return_bytes=s.scratch->current();observed.scratch_peak_bytes=s.scratch->peak();
          const bool diagnosed=observe_spr_metrics(spr,observed,err);
          if(!charged||!diagnosed)return false;
        }else if(!charged)return false;
        if(swept&&actual_trials!=scanned.moves_scored)return fail(err,errc::invalid_graph,0,"RS refinement complete SPR trial observations differ");
        if(!swept){if(trials)record.stop=rs_local_refinement_stop::trial_limit;return false;}
        if(!add(call_cuts,scanned.cuts_completed,err))return false;
        if(scope==spr_scan_result::yielded)return work.take(0);
        spr_pending=false;best=spr_best;chosen_cut=spr_cut;chosen_target=spr_target;
        if(scope==spr_scan_result::improving_cut){if(!add(record.spr_improving_prefixes,1,err))return false;}
        else ++record.spr_completed;
        record.prefix_completed=true;
        if(chosen_cut==none){record.spr_plateau=true;record.stop=rs_local_refinement_stop::spr_plateau;complete=true;break;}
        strict=true;if(!rs_spr_detail::snapshot(s.tree,chosen_cut,chosen_target,next,*s.scratch,work))return false;
      }
      s.nni_mode=true;
      if(!s.adopt(next,rs_local_spr_limits{.kernel=remaining()},work)||!evaluate({}))return false;
      if(response.identity_total()!=best||(spr_next?false:response.identity_ua()!=best_ua))
        return fail(err,errc::invalid_graph,0,"RS refinement accepted NNI/SPR exact objective differs");
      current_total=response.identity_total();current_ua=response.identity_ua();
      if(!s.key_into(key,control,work,canonical_keys)||!retain(current_total,current_ua))return false;
      if(spr_next)++record.accepted_spr;else ++record.accepted_nni;
      spr_next=false;record.nni_plateau=record.spr_plateau=false;
    }
    if(!spr_pending&&record.stop==rs_local_refinement_stop::none&&
        record.nni_attempted+record.spr_attempted==limits.max_neighborhoods)
      record.stop=rs_local_refinement_stop::neighborhood_limit;
    return work.take(0);
  }();
  report.search_work=spent;report.cancelled|=cancelled;
  const bool usable=initialized&&!cancelled&&(done||err.code==errc::resource_limit);
  if(!usable)return false;
  if(!done&&record.stop==rs_local_refinement_stop::none)record.stop=rs_local_refinement_stop::work_limit;
  terminal=record.stop!=rs_local_refinement_stop::none;
  return true;
}
bool rs_local_refinement_detail::access::kernel::export_to(
    rs_local_contributor_detail::collection& result,error& err) noexcept {
  namespace local=rs_local_contributor_detail;
  auto& s=*prepared.data_;const auto* source=s.context.carrier_view(err);if(!source)return false;
  if(!legacy||!initialized||cancelled)return fail(err,errc::invalid_graph,0,"RS refinement has no exact endpoint prefix");
  auto& saved=legacy->saved;const auto count=legacy->count;
  // The reserved copy tail is available to this exact complete-key export.
  meter final{limits.kernel,spent,cancelled,err};
  if(!final.take()||!result.prepare(count,err))return false;
  for(uint64_t i=0;i<count;++i)if(!saved[i].words.empty()&&
      !result.entries_[size_t(i)].assign({saved[i].words.data(),saved[i].words.size()},
      {saved[i].members.data(),saved[i].members.size()},saved[i].contextual_total,saved[i].contextual_ua,
      limits.kernel,spent,cancelled,err)){report.search_work=spent;return false;}
  uint64_t per{},edge_work{};
  if(!checked_mul(source->alternative_count(),4,edge_work)||!checked_add(source->observations().leaf_count(),edge_work,per)||
     !checked_add(per,1,per)||!checked_mul(per,source->observations().class_count(),result.score_work_))return fail(err,errc::overflow,0,"RS refinement whole score geometry overflows");
  rs_context_metrics context{};if(!s.context.inspect(context,err))return false;
  result.best_=count&&saved[0].contextual_total<context.identity_total?0:local::none;result.ready_=true;
  record.selected_endpoints=count;record.endpoint_total=saved[0].contextual_total;record.endpoint_ua=saved[0].contextual_ua;
  record.outcome=complete?rs_local_refinement_outcome::complete:rs_local_refinement_outcome::retained_incomplete;
  report.search_work=spent;return true;
}
bool rs_local_refinement_detail::access::search(rs_local_spr& prepared,
    const rs_local_endpoint_detail::context_profile& profile,rs_local_refinement_limits limits,
    rs_local_contributor_detail::collection& result,rs_local_refinement_metrics& report,
    rs_local_refinement_record& record,error& err) noexcept {
  if(!prepared.usable()||result.attempted_||!limits.retain||limits.retain>2)
    return fail(err,errc::invalid_graph,0,"RS refinement needs a fresh bounded endpoint owner");
  result.attempted_=true;
  one_shot_endpoints retained{result.memory_};
  kernel engine{prepared,profile,limits,result.memory_,record,&retained};
  const bool done=engine.begin_call(limits.kernel,err)&&engine.run(limits.max_neighborhoods,err)&&engine.export_to(result,err);
  report.search_work=engine.spent;report.cancelled|=engine.cancelled;
  if(!add(report.node_class_cells,engine.report.node_class_cells,err)||
      !add(report.edge_class_cells,engine.report.edge_class_cells,err)||!add(report.tiles,engine.report.tiles,err))return false;
  return done;
}

struct rs_local_refinement_detail::prepared_search {
  rs_local_spr& prepared;
  const rs_local_endpoint_detail::context_profile& profile;
  memory_budget& control;
  rs_local_prepared_limits limits;
  rs_local_prepared_start starts[8]{};
  rs_local_refinement_record records[8]{};
  uint64_t start_count{},active{},started{},completed{},retained_count{},key_words{};
  bool stopped{},failed{},cancelled{},capture_terminals{};
  rs_materialize_detail::tree basis;
  buffer<uint64_t> basis_key,generated_key,start_keys;
  ogi::owned_object_array<rs_local_contributor_detail::endpoint_handle> retained;
  rs_local_contributor_detail::endpoint_handle local[2];
  rs_local_contributor_detail::endpoint_handle restarts[8];
  rs_local_contributor_detail::terminal_bank terminals;
  uint64_t captured_declarations{};
  uint64_t local_count{};
  error allocation_error{};
  void* kernel_storage{};
  access::kernel* current{};
  prepared_search(rs_local_spr& p,const rs_local_endpoint_detail::context_profile& f,
      memory_budget& c,rs_local_prepared_limits l,bool capture) noexcept
    :prepared{p},profile{f},control{c},limits{l},capture_terminals{capture},basis{c},basis_key{c,true},generated_key{c,true},start_keys{c,true}{limits.kernel.cancellation={};}
  ~prepared_search(){if(current)current->~kernel();if(kernel_storage)control.deallocate(kernel_storage);}
  static void* acquire(void* context,size_t bytes) noexcept {
    auto& owner=*static_cast<prepared_search*>(context);return owner.control.allocate(bytes,owner.allocation_error);
  }
  static void release(void* context,void* allocation) noexcept {
    static_cast<prepared_search*>(context)->control.deallocate(allocation);
  }
  void observe(prepared_search_metrics& out) const noexcept {
    out.starts_started=started;out.starts_completed=completed;out.active_start=active;out.retained=retained_count;
    out.next_spr=current&&current->spr_next;out.completed=active==start_count&&!stopped;
    out.cancelled=cancelled;out.ready=!failed&&(retained_count||(current&&current->initialized));
    for(size_t i=0;i<8;++i){out.start[i]=records[i];
      out.candidates_scored+=records[i].candidates_scored;out.seed_evaluations+=records[i].seed_evaluations;
      out.accepted_nni+=records[i].accepted_nni;out.accepted_spr+=records[i].accepted_spr;
      out.spr_improving_prefixes+=records[i].spr_improving_prefixes;}
  }
  bool capture_current(rs_context_limits limits,uint64_t& spent,bool& cancelled,error& err) noexcept {
    using handle=rs_local_contributor_detail::endpoint_handle;
    if(!capture_terminals||!local_count||active>=start_count||active>=8||
       (captured_declarations&(uint64_t{1}<<active)))return true;
    if(spent>limits.work.max_work||terminal_capture_work>limits.work.max_work-spent)
      return fail(err,errc::resource_limit,spent,"prepared terminal capture cannot admit its control tail");
    meter work{limits,spent,cancelled,err};handle pinned;
    const bool done=[&]() noexcept {
      if(!work.take(2))return false;
      if(terminals.count>=8||!local[0])return fail(err,errc::invalid_graph,active,"prepared terminal capture bank is inconsistent");
      if(!work.take())return false;
      if(!pinned.try_share_from(local[0]))return fail(err,errc::resource_limit,active,"prepared terminal reference is unavailable");
      control.note_copy(sizeof(handle));
      if(!work.take()||!work.take(16))return false;
      const auto& record=records[size_t(active)];const auto& payload=pinned->payload;
      rs_local_prepared_terminal provenance{};
      provenance.declaration=active;provenance.seed_identity=record.seed_identity;
      provenance.generator_seed=record.generator_seed;provenance.generator_depth=record.generator_depth;
      provenance.generator_next_rng=record.generator_next_rng;provenance.generator_draws=record.generator_draws;
      provenance.generator_edits=record.generator_edits;provenance.members=payload.members.size();
      provenance.key_words=payload.words.size();provenance.total=payload.contextual_total;provenance.ua=payload.contextual_ua;
      provenance.seed_kind=record.seed_kind;provenance.stop=record.stop;
      auto& entry=terminals.entries[size_t(terminals.count)];
      entry.value=static_cast<handle&&>(pinned);entry.provenance=provenance;
      ++terminals.count;captured_declarations|=uint64_t{1}<<active;
      control.note_copy(sizeof(handle)+sizeof(provenance)+2*sizeof(uint64_t));return true;
    }();
    // Release of an unpublished temporary cannot be cancelled. The complete
    // capture tail was admitted above, including this possible release/store.
    if(pinned){spent+=2;pinned.clear();control.note_copy(sizeof(handle));}
    return done;
  }
  bool merge(ogi::span<const uint64_t> key,ogi::span<const uint64_t> members,uint64_t total,uint64_t ua,rs_context_limits limits,
      uint64_t& spent,bool& cancelled,error& err) noexcept {
    using handle=rs_local_contributor_detail::endpoint_handle;
    meter work{limits,spent,cancelled,err};
    if(!work.take())return false;
    const handle* source{};bool global_duplicate{},local_duplicate{};
    const auto inspect=[&](const handle& value,bool& duplicate) noexcept {
      if(!work.take())return false;
      bool same=source&&source->get()==value.get();
      if(!same){const auto& payload=value->payload;same=payload.words.size()==key.size();
        for(size_t j=0;same&&j<key.size();++j){if(!work.take())return false;same=payload.words[j]==key[j];}}
      if(!same)return true;
      if(!work.take(2))return false;
      if(value->payload.contextual_total!=total||value->payload.contextual_ua!=ua)
        return fail(err,errc::invalid_graph,0,"prepared refinement duplicate topology has contradictory objectives");
      duplicate=true;if(!source)source=&value;return true;
    };
    for(uint64_t i=0;i<retained_count&&!global_duplicate;++i)if(!inspect(retained[size_t(i)],global_duplicate))return false;
    if(!work.take(3))return false;
    const bool better=!retained_count||total<retained[0]->payload.contextual_total;
    const bool append=retained_count<limits_retain();
    const bool keep_global=!global_duplicate&&(append||better);
    handle created;
    const auto materialize=[&]() noexcept {
      if(source)return true;
      if(!work.take(2))return false;
      auto* allocation=control.allocate(sizeof(rs_local_contributor_detail::endpoint_backing),err);if(!allocation)return false;
      auto* backing=::new(allocation) rs_local_contributor_detail::endpoint_backing{control};created.reset_adopt(backing);
      control.note_copy(sizeof(memory_budget*)+sizeof(uint64_t));
      if(!backing->payload.assign(key,members,total,ua,limits,spent,cancelled,err))return false;
      source=&created;return true;
    };
    const auto acquire=[&](handle& out,const handle& from) noexcept {
      // One counted reference acquisition and one typed owning-slot store.
      if(!work.take(2))return false;
      if(!out.try_share_from(from))return fail(err,errc::resource_limit,0,"prepared endpoint reference is unavailable");
      control.note_copy(sizeof(handle));return true;
    };
    const auto exchange=[&](handle& a,handle& b) noexcept {
      auto old=static_cast<handle&&>(a);a=static_cast<handle&&>(b);b=static_cast<handle&&>(old);
      control.note_copy(3*sizeof(handle));
    };
    if(keep_global){
      const auto at=append?retained_count:retained_count-1;handle replacement;
      if(!materialize()||!acquire(replacement,*source)||!work.take(3+uint64_t(append)+3*uint64_t(better&&at)+uint64_t(!append)))return false;
      exchange(retained[size_t(at)],replacement);
      if(append){++retained_count;control.note_copy(sizeof(uint64_t));}
      if(better&&at)exchange(retained[0],retained[size_t(at)]);
    }
    // Global complete certificates survive a later local diagnostic stop.
    // Local slots are independent strong views, never movable global indices.
    for(uint64_t i=0;i<local_count&&!local_duplicate;++i)if(!inspect(local[size_t(i)],local_duplicate))return false;
    if(!work.take(3))return false;
    const auto local_limit=limits_retain()>1?uint64_t{2}:uint64_t{1};
    const bool local_better=local_count&&total<local[0]->payload.contextual_total;
    const bool keep_local=!local_duplicate&&(local_count<local_limit||local_better);
    if(keep_local){
      handle replacement,previous;const bool preserve=local_better&&local_count==1&&local_limit==2;
      if(!materialize()||!acquire(replacement,*source)||(preserve&&!acquire(previous,local[0])))return false;
      const bool local_append=!local_better;
      if(!work.take(3+uint64_t(local_better)+3*uint64_t(preserve)+uint64_t(local_append||preserve)))return false;
      if(preserve){exchange(local[1],previous);local_count=2;control.note_copy(sizeof(uint64_t));}
      exchange(local[size_t(local_better?0:local_count)],replacement);
      if(local_append){++local_count;control.note_copy(sizeof(uint64_t));}
    }
    return true;
  }
  uint64_t limits_retain() const noexcept{return limits.retain;}
};

bool rs_local_refinement_detail::access::kernel::retain_arrival(uint64_t total,uint64_t ua,
    rs_context_limits numerical,error& err) noexcept {
  const auto& members=prepared.data_->tree.members;
  return arrivals->merge({key.data(),key.size()},{members.data(),members.size()},total,ua,
    numerical,spent,cancelled,err);
}

bool rs_local_refinement_detail::access::begin_prepared(rs_local_spr& prepared,
    const rs_local_endpoint_detail::context_profile& profile,const rs_local_prepared_start* starts,size_t count,
    rs_local_prepared_limits limits,memory_budget& control,const rs_local_contributor_detail::terminal_bank* input,
    bool capture_terminals,prepared_search*& output,
    prepared_search_metrics& report,error& err) noexcept {
  report={};err={};
  if(output||!prepared.usable()||!starts||!count||count>8||!limits.retain||limits.retain>16||
      !limits.max_neighborhoods||limits.max_neighborhoods>512||limits.max_spr_escapes>128||
      !limits.kernel.work.max_work||!limits.kernel.max_classes||!limits.kernel.tile_classes||limits.kernel.tile_classes>64||
      uint64_t(limits.spr_policy)>uint64_t(rs_local_prepared_spr_policy::first_improving_cut)||
      (!capture_terminals&&limits.spr_policy!=rs_local_prepared_spr_policy::best_complete))
    return fail(err,errc::invalid_graph,0,"prepared refinement requires a fresh finite declared session");
  auto& s=*prepared.data_;
  const auto width=limits.kernel.tile_classes<s.pattern_count()?limits.kernel.tile_classes:s.pattern_count();
  if(&control==s.owner||&control==s.scratch||!profile.matches(s.context))
    return fail(err,errc::invalid_graph,0,"prepared refinement control or exact boundary differs");
  if(limits.kernel.max_classes<s.metrics.classes||width>s.numeric_stride)
    return fail(err,errc::invalid_graph,0,"prepared refinement limits exceed its prepared numerical geometry");
  for(size_t i=0;i<count;++i){const auto& seed=starts[i];
    const bool terminal=seed.kind==rs_local_refinement_seed_kind::prepared_terminal;
    if((seed.kind!=rs_local_refinement_seed_kind::current&&seed.kind!=rs_local_refinement_seed_kind::independent&&
        seed.kind!=rs_local_refinement_seed_kind::perturbed&&!terminal)||
        (terminal?(!capture_terminals||!seed.terminal_attempt||seed.terminal_index>=8||seed.generator_seed||seed.generator_depth):
          bool(seed.terminal_attempt||seed.terminal_index))||
        (seed.kind==rs_local_refinement_seed_kind::current&&(seed.generator_seed||seed.generator_depth))||
        (seed.kind==rs_local_refinement_seed_kind::independent&&seed.generator_depth)||
        (seed.kind==rs_local_refinement_seed_kind::perturbed&&(!seed.generator_depth||seed.generator_depth>64)))
      return fail(err,errc::invalid_graph,i,"prepared refinement start declaration is invalid");
  }
  auto* allocation=control.allocate(sizeof(prepared_search),err);if(!allocation)return false;
  auto* owner=::new(allocation) prepared_search{prepared,profile,control,limits,capture_terminals};
  auto construction=limits.kernel;
  const auto cleanup_reserve=capture_terminals?uint64_t{16}:0;
  construction.work.max_work=cleanup_reserve<=construction.work.max_work?construction.work.max_work-cleanup_reserve:0;
  bool cancelled{};meter work{construction,report.work,cancelled,err};
  const bool done=[&]() noexcept {
    if(!work.take()||!checked_mul(s.tree.nodes.size(),2,owner->key_words)||
        !owner->basis_key.reserve(size_t(owner->key_words),err)||
        !rs_spr_detail::snapshot(s.tree,none,none,owner->basis,control,work)||
        !s.adopt(owner->basis,rs_local_spr_limits{.kernel=limits.kernel},work)||
        !s.key_into(owner->basis_key,control,work,true))return false;
    uint64_t all_keys{};if(!checked_mul(owner->key_words,count,all_keys)||all_keys>__SIZE_MAX__)
      return fail(err,errc::overflow,count,"prepared refinement start keys overflow");
    if(!owner->start_keys.reserve(size_t(all_keys),err))return false;
    owner->allocation_error={};const auto allocated=owner->retained.try_allocate(size_t(limits.retain),{owner,prepared_search::acquire,prepared_search::release});
    if(!allocated){if(owner->allocation_error.code!=errc::none){err=owner->allocation_error;return false;}
      return fail(err,errc::resource_limit,limits.retain,"prepared refinement local retention allocation failed");}
    for(uint64_t i=0;i<limits.retain;++i){
      if(!work.take())return false;
      if(!owner->retained.try_emplace_back())return fail(err,errc::invalid_graph,i,"prepared refinement retention construction failed");
      control.note_copy(sizeof(rs_local_contributor_detail::endpoint_handle));
    }
    owner->kernel_storage=control.allocate(sizeof(kernel),err);if(!owner->kernel_storage)return false;
    for(size_t i=0;i<count;++i){if(!work.take())return false;owner->starts[i]=starts[i];
      if(starts[i].kind==rs_local_refinement_seed_kind::prepared_terminal){
        if(!work.take(3))return false;
        if(!input||input->count>8||input->attempt!=starts[i].terminal_attempt||starts[i].terminal_index>=input->count)
          return fail(err,errc::invalid_graph,i,"prepared terminal declaration is unavailable");
        const auto& entry=input->entries[size_t(starts[i].terminal_index)];const auto* payload=rs_local_contributor_detail::endpoint_payload(entry.value);
        if(!payload||payload->members.size()!=s.tree.members.size()||payload->words.size()!=owner->key_words||
           entry.provenance.members!=payload->members.size()||entry.provenance.key_words!=payload->words.size())
          return fail(err,errc::invalid_graph,i,"prepared terminal dimensions differ from the current part");
        for(size_t j=0;j<payload->members.size();++j){if(!work.take())return false;
          if(payload->members[j]!=s.tree.members[j])return fail(err,errc::invalid_graph,i,"prepared terminal changes exact current part members");}
        if(!work.take())return false;
        if(!owner->restarts[i].try_share_from(entry.value))return fail(err,errc::resource_limit,i,"prepared terminal start reference is unavailable");
        control.note_copy(sizeof(rs_local_contributor_detail::endpoint_handle));
        if(!work.take())return false;
      }
    }
    owner->start_count=count;control.note_copy(count*sizeof(rs_local_prepared_start));return work.take(0);
  }();
  report.cancelled=cancelled;
  if(!done){
    for(auto& value:owner->restarts)if(value){report.work+=2;value.clear();control.note_copy(sizeof(rs_local_contributor_detail::endpoint_handle));}
    owner->~prepared_search();control.deallocate(owner);return false;
  }
  output=owner;owner->observe(report);return true;
}

bool rs_local_refinement_detail::access::prepared_terminal(const prepared_search& owner) noexcept {
  return owner.stopped||owner.active>=owner.start_count;
}

bool rs_local_refinement_detail::access::advance_prepared(prepared_search& owner,rs_local_prepared_quantum quantum,
    uint64_t remaining_joint_trials,rs_context_limits limits,prepared_search_metrics& report,error& err) noexcept {
  report={};err={};
  const auto trial_ceiling=rs_local_contributor_detail::experiment_profile(owner.capture_terminals?
    rs_locus_experiment_kind::continued_large:rs_locus_experiment_kind::large).trial_ceiling;
  if(!quantum.neighborhoods||quantum.neighborhoods>512||quantum.spr_cuts>100000||!trial_ceiling||remaining_joint_trials>trial_ceiling||owner.failed||owner.stopped||owner.active>=owner.start_count||!limits.work.max_work){
    owner.observe(report);return fail(err,errc::invalid_graph,owner.active,"prepared refinement advance needs a live declared start");}
  auto& s=*owner.prepared.data_;
  if(!limits.tile_classes||limits.tile_classes>owner.limits.kernel.tile_classes||
      limits.max_classes<s.metrics.classes||limits.max_classes>owner.limits.kernel.max_classes){
    owner.observe(report);return fail(err,errc::invalid_graph,0,"prepared refinement advance changes its captured numerical geometry");}
  uint64_t used{};bool cancelled{};meter work{limits,used,cancelled,err};
  const auto remaining=[&]() noexcept {auto out=limits;out.work.max_work=used<=limits.work.max_work?limits.work.max_work-used:0;return out;};
  bool duplicate{},capture_attempted{};
  const bool done=[&]() noexcept {
    if(!work.take())return false;
    auto& record=owner.records[size_t(owner.active)];
    if(!owner.current){
      if(!remaining_joint_trials){owner.stopped=true;record.stop=rs_local_refinement_stop::trial_limit;
        return fail(err,errc::resource_limit,0,"prepared refinement has no joint seed trial allowance");}
      const auto& seed=owner.starts[size_t(owner.active)];
      record.seed_kind=seed.kind;record.structural_retention=true;
      record.generator_seed=seed.generator_seed;record.generator_depth=seed.generator_depth;
      if(owner.active){s.nni_mode=true;if(!s.adopt(owner.basis,rs_local_spr_limits{.kernel=remaining()},work))return false;}
      owner.generated_key.clear();
      if(seed.kind==rs_local_refinement_seed_kind::current){
        if(!s.key_into(owner.generated_key,owner.control,work,true))return false;
      }else if(seed.kind==rs_local_refinement_seed_kind::prepared_terminal){
        const auto* saved=rs_local_contributor_detail::endpoint_payload(owner.restarts[size_t(owner.active)]);
        if(!saved)return fail(err,errc::invalid_graph,owner.active,"prepared terminal start lost its owning pin");
        rs_materialize_detail::tree decoded{*s.scratch};
        if(!rs_local_endpoint_detail::decode_key({saved->words.data(),saved->words.size()},
            {saved->members.data(),saved->members.size()},decoded,*s.scratch,limits,used,cancelled,err))return false;
        s.nni_mode=true;
        if(!s.adopt(decoded,rs_local_spr_limits{.kernel=remaining()},work)||
           !s.key_into(owner.generated_key,owner.control,work,true))return false;
        if(owner.generated_key.size()!=saved->words.size())return fail(err,errc::invalid_graph,owner.active,"prepared terminal key extent changed");
        for(size_t i=0;i<owner.generated_key.size();++i){if(!work.take())return false;
          if(owner.generated_key[i]!=saved->words[i])return fail(err,errc::invalid_graph,owner.active,"prepared terminal key is not canonical");}
        record.seed_identity=seed.terminal_attempt;
        if(!work.take(2))return false;
        owner.restarts[size_t(owner.active)].clear();owner.control.note_copy(sizeof(rs_local_contributor_detail::endpoint_handle));
      }else{
        rs_local_refinement_seed request{};request.kind=seed.kind;request.generator_seed=seed.generator_seed;request.generator_depth=seed.generator_depth;
        uint64_t generated{};bool stopped{};
        const bool made=generate(owner.prepared,request,owner.basis_key,owner.generated_key,owner.control,remaining(),record,generated,stopped,err);
        cancelled|=stopped;if(!add(used,generated,err)||!made)return false;
        // The compatible generator retains its historical raw-key path. New
        // session identity uses the same unordered canonical key as CURRENT
        // and retained visited alternatives, under this one cumulative meter.
        if(!s.key_into(owner.generated_key,owner.control,work,true))return false;
      }
      ++owner.started;
      if(owner.generated_key.size()!=owner.key_words)
        return fail(err,errc::invalid_graph,owner.active,"prepared refinement start key extent changed");
      duplicate=record.duplicate_starts!=0;
      const auto prior=owner.start_keys.size()/size_t(owner.key_words);
      for(size_t i=0;i<prior&&!duplicate;++i){bool same=true;
        for(size_t j=0;j<owner.generated_key.size()&&same;++j){if(!work.take())return false;same=owner.start_keys[i*size_t(owner.key_words)+j]==owner.generated_key[j];}
        duplicate=same;
      }
      if(duplicate){record.duplicate_starts=1;++owner.active;return true;}
      for(const auto word:owner.generated_key){if(!work.take()||!owner.start_keys.push(word,err))return false;owner.control.note_copy(sizeof(uint64_t));}
      rs_local_refinement_limits policy{};policy.kernel=remaining();policy.max_neighborhoods=owner.limits.max_neighborhoods;
      policy.max_spr_escapes=owner.limits.max_spr_escapes;policy.max_trials=remaining_joint_trials;policy.retain=owner.limits.retain>1?2:1;
      owner.current=::new(owner.kernel_storage) kernel{owner.prepared,owner.profile,policy,owner.control,record};
      owner.current->arrivals=&owner;
      owner.current->spr_policy=owner.limits.spr_policy;
      owner.current->capture_reserve=owner.capture_terminals?terminal_capture_work:0;
      owner.current->key_limit=1024;
      owner.current->canonical_keys=true;
    }
    auto& current=*owner.current;
    current.cut_limit=quantum.spr_cuts?quantum.spr_cuts:none;
    uint64_t old_trials{};
    if(!checked_add(record.candidates_scored,record.seed_evaluations,old_trials)||
        !checked_add(old_trials,remaining_joint_trials,current.limits.max_trials))
      return fail(err,errc::overflow,old_trials,"prepared refinement remaining trial ceiling overflows");
    const bool advanced=current.begin_call(remaining(),err)&&current.run(quantum.neighborhoods,err);
    current.limits.kernel.cancellation={};
    report.spr=current.spr;
    if(!add(used,current.spent,err))return false;
    cancelled|=current.cancelled;report.node_class_cells=current.report.node_class_cells;
    report.edge_class_cells=current.report.edge_class_cells;report.tiles=current.report.tiles;
    if(!advanced)return false;
    record.selected_endpoints=owner.local_count;
    if(owner.local_count){record.endpoint_total=owner.local[0]->payload.contextual_total;record.endpoint_ua=owner.local[0]->payload.contextual_ua;}
    record.outcome=current.complete?rs_local_refinement_outcome::complete:rs_local_refinement_outcome::retained_incomplete;
    if(current.terminal){
      record.finished=true;++owner.completed;
      capture_attempted=true;
      if(!owner.capture_current(limits,used,cancelled,err))return false;
      if(record.stop==rs_local_refinement_stop::work_limit||record.stop==rs_local_refinement_stop::trial_limit||
          record.stop==rs_local_refinement_stop::key_limit){owner.stopped=true;return true;}
      if(!work.take(2*owner.local_count+1))return false;
      for(auto& value:owner.local)value.clear();
      owner.control.note_copy(owner.local_count*sizeof(rs_local_contributor_detail::endpoint_handle)+sizeof(uint64_t));
      owner.local_count=0;
      current.~kernel();owner.current=nullptr;++owner.active;
    }
    return work.take(0);
  }();
  if(!done){
    if(cancelled||err.code!=errc::resource_limit){owner.failed=true;owner.cancelled|=cancelled;}
    else{
      owner.stopped=true;
      if(owner.capture_terminals&&owner.current&&!capture_attempted){auto& record=owner.records[size_t(owner.active)];
        if(record.stop==rs_local_refinement_stop::none)record.stop=rs_local_refinement_stop::work_limit;
        (void)owner.capture_current(limits,used,cancelled,err);
      }
    }
  }
  report.work=used;owner.cancelled|=cancelled;
  if(owner.current)owner.current->limits.kernel.cancellation={};
  owner.observe(report);return done;
}

bool rs_local_refinement_detail::access::export_prepared(prepared_search& owner,
    rs_local_contributor_detail::collection& result,rs_context_limits limits,
    prepared_search_metrics& report,error& err) noexcept {
  report={};err={};
  if(owner.failed||owner.cancelled||result.attempted_){
    owner.observe(report);return fail(err,errc::invalid_graph,0,"prepared refinement export has no usable exact owner");}
  result.attempted_=true;bool cancelled{};meter work{limits,report.work,cancelled,err};
  const bool done=[&]() noexcept {
    if(!work.take())return false;
    if(!owner.retained_count)return fail(err,errc::invalid_graph,0,"prepared refinement has no complete exact endpoint");
    if(!result.prepare_shared(owner.retained_count,work,err))return false;
    for(uint64_t i=0;i<owner.retained_count;++i){
      if(!work.take(2)||!result.shared_entries_[size_t(i)].try_share_from(owner.retained[size_t(i)]))
        return err.code!=errc::none?false:fail(err,errc::resource_limit,i,"prepared publication endpoint reference is unavailable");
      result.memory_.note_copy(sizeof(rs_local_contributor_detail::endpoint_handle));
    }
    auto& s=*owner.prepared.data_;const auto* source=s.context.carrier_view(err);if(!source)return false;
    uint64_t per{},edges{};rs_context_metrics context{};
    if(!checked_mul(source->alternative_count(),4,edges)||!checked_add(source->observations().leaf_count(),edges,per)||
        !checked_add(per,1,per)||!checked_mul(per,source->observations().class_count(),result.score_work_))
      return fail(err,errc::overflow,0,"prepared refinement whole score geometry overflows");
    if(!s.context.inspect(context,err)||!work.take(0))return false;
    result.best_=owner.retained[0]->payload.contextual_total<context.identity_total?0:rs_local_contributor_detail::none;
    result.actual_trials_=0;result.ready_=true;return true;
  }();
  owner.cancelled|=cancelled;if(cancelled)owner.failed=true;
  owner.observe(report);return done;
}
bool rs_local_refinement_detail::access::export_terminals(prepared_search& owner,
    rs_local_contributor_detail::terminal_bank& output,rs_context_limits limits,
    prepared_search_metrics& report,error& err) noexcept {
  namespace local=rs_local_contributor_detail;
  report={};err={};
  if(!owner.capture_terminals||owner.failed||owner.cancelled||output.count){
    owner.observe(report);return fail(err,errc::invalid_graph,0,"prepared terminal export needs a fresh staged bank");}
  // Keep release/store cells per possible temporary pin. Failure cleanup is
  // unavoidable ownership work and must remain admitted after cancellation.
  auto bounded=limits;bounded.work.max_work=bounded.work.max_work>=16?bounded.work.max_work-16:0;
  bool cancelled{};meter work{bounded,report.work,cancelled,err};local::endpoint_handle pending[8];
  const bool done=[&]() noexcept {
    if(!owner.capture_current(bounded,report.work,cancelled,err)||!work.take())return false;
    for(const auto& entry:output.entries){if(!work.take())return false;
      if(entry.value)return fail(err,errc::invalid_graph,0,"prepared terminal export destination owns hidden entries");}
    if(owner.terminals.count>8)return fail(err,errc::invalid_graph,0,"prepared terminal export count exceeds its bank");
    for(uint64_t i=0;i<owner.terminals.count;++i){
      if(!work.take(2))return false;
      if(!owner.terminals.entries[size_t(i)].value)return fail(err,errc::invalid_graph,i,"prepared terminal export entry is empty");
      if(!pending[size_t(i)].try_share_from(owner.terminals.entries[size_t(i)].value))
        return fail(err,errc::resource_limit,i,"prepared terminal publication reference is unavailable");
      owner.control.note_copy(sizeof(local::endpoint_handle));
    }
    if(!work.take(owner.terminals.count+10))return false;
    for(uint64_t i=0;i<8;++i){
      if(i<owner.terminals.count){
        output.entries[size_t(i)].value=static_cast<local::endpoint_handle&&>(pending[size_t(i)]);
        output.entries[size_t(i)].provenance=owner.terminals.entries[size_t(i)].provenance;
      }else output.entries[size_t(i)].provenance={};
    }
    output.count=owner.terminals.count;output.spr_policy=owner.limits.spr_policy;
    owner.control.note_copy(owner.terminals.count*sizeof(local::endpoint_handle)+8*sizeof(rs_local_prepared_terminal)+
      sizeof(output.count)+sizeof(output.spr_policy));return true;
  }();
  for(auto& value:pending)if(value){report.work+=2;value.clear();owner.control.note_copy(sizeof(local::endpoint_handle));}
  owner.cancelled|=cancelled;if(cancelled)owner.failed=true;
  owner.observe(report);return done;
}
uint64_t rs_local_refinement_detail::access::prepared_retirement_work(const prepared_search& owner) noexcept {
  uint64_t work{};
  for(const auto& value:owner.restarts)if(value)work+=2;
  for(const auto& entry:owner.terminals.entries)if(entry.value)work+=2;
  return work;
}
void rs_local_refinement_detail::access::retire_prepared_terminals(prepared_search& owner) noexcept {
  // The domain admits prepared_retirement_work before its nonfallible close.
  // Each live slot pays one release and one handle store, including pins for
  // declared starts which were never reached.
  for(auto& value:owner.restarts)if(value){value.clear();owner.control.note_copy(sizeof(value));}
  for(auto& entry:owner.terminals.entries)if(entry.value){
    entry.value.clear();owner.control.note_copy(sizeof(entry.value));}
}
void rs_local_refinement_detail::access::destroy_prepared(prepared_search*& owner) noexcept {
  if(!owner)return;
  auto& memory=owner->control;owner->~prepared_search();memory.deallocate(owner);owner=nullptr;
}
} // namespace ogi_phylo
