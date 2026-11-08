#include <ogi_phylo/rs_local_spr_search.hpp>
#include "rs_locus_trajectory_internal.hpp"
#include "rs_context_internal.hpp"
#include "rs_context_owner.hpp"
#include "rs_fold_internal.hpp"
#include "rs_spr_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_local_spr_execution_internal.hpp"
#include <ogi/fallible_sort_u64.hpp>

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
  bool factor_policy{};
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
      rs_local_spr_execution_detail::context* execution=nullptr) noexcept {
    auto& s=*this;meter work{limits.kernel,report.work,report.cancelled,err};
    return [&]() noexcept {
      for(auto cut:s.order){
        if(!work.take())return false;
        if(!cut)continue;
        const auto count=s.cut_moves(cut);
        if(!count){if(!add(report.cuts_completed,1,err))return false;continue;}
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
            if(allowed){s.targets[size_t(used)]=target;s.totals[size_t(used++)]=s.metrics.patterns.constant_total;s.scratch->note_copy(sizeof(uint64_t));}
          }
        }
        if(used!=admitted)return fail(err,errc::invalid_graph,cut,"RS local SPR target count disagrees");
        if(!s.select_cut(cut,work))return false;
        rs_local_spr_score_metrics phase{};meter phase_work{limits.kernel,report.work,report.cancelled,err};
        const bool scored=[&]() noexcept {
          for(uint64_t first=0;first<s.pattern_count();){
            const auto left=s.pattern_count()-first,columns=left<limits.kernel.tile_classes?left:limits.kernel.tile_classes;
            const auto* source=s.context.carrier_view(err);if(!source)return false;
            const rs_local_spr_execution_detail::cut_plan plan{*source,s.context,s.tree,
              {s.path.data(),s.path.size()},{s.patched.data(),s.patched.size()},
              {s.targets.data(),size_t(used)},cut,first,columns,s.pattern_map(),s.metrics.patterns.enabled};
            if(!rs_local_spr_execution_detail::execute_tile(execution,plan,s.numeric_rows(),s.totals,phase_work,phase))return false;
            first+=columns;
          }
          return phase_work.take(0);
        }();
        if(!add(report.tiles,phase.tiles,err)||!add(report.frozen_cells,phase.frozen_cells,err)||
           !add(report.patched_cells,phase.patched_cells,err)||!add(report.reused_rows,phase.reused_rows,err)||!scored)return false;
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
      }
      if(report.moves_scored!=s.eligible_moves()||report.cuts_completed!=s.metrics.cuts)
        return fail(err,errc::invalid_graph,0,"RS local SPR complete neighborhood coverage disagrees");
      return work.take(0);
    }();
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
  bool key_into(buffer<uint64_t>& key,memory_budget& memory,meter& work) noexcept {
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
    rs_local_spr_preparation_metrics& report,error& err,const state* reuse) noexcept {
  report={};err={};
  if(attempted_){report.status=rs_status::invalid;return fail(err,errc::invalid_graph,0,"RS local SPR initialized twice");}
  attempted_=true;meter work{limits.kernel,report.work,report.cancelled,err};
  const auto owned_copies=owner.tracked_copy_bytes(),scratch_copies=scratch.tracked_copy_bytes(),scratch_begin=scratch.current();
  const bool prepared=[&]() noexcept {
    if(!work.take())return false;
    if(!limits.workers||limits.workers>64)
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
    rs_materialize_detail::tree local{*s.scratch},whole_selected{*s.scratch};
    rs_context_detail::fixed_tree whole{*s.scratch};
    struct queued {uint64_t id{};bool local{};};buffer<queued> queue{*s.scratch,true};
    return [&]() noexcept {
      if(!rs_spr_detail::snapshot(s.tree,pair.cut,pair.target,local,*s.scratch,work)||
         !rs_context_detail::prepare_tree(*source,source->root(),source->root(),whole,work)||
         !queue.push({0,false},err))return false;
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

rs_local_spr_outcome rs_local_spr::sweep(rs_fold& destination,const load_options& output,
    rs_local_spr_limits limits,rs_local_spr_metrics& report,error& err) noexcept {
  report={};err={};
  if(!usable()||destination.attempted_||!limits.workers||limits.workers>64){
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
  seed_reused=false;
  report={};err={};report.initial_rng_state=report.attempted_rng_state=report.next_rng_state=seed;
  if(collection.attempted_){fail(err,errc::invalid_graph,0,"RS local endpoint collection initialized twice");return report.outcome;}
  collection.attempted_=true;
  if(!prepared.usable()||!limits.starts||limits.starts>16||!limits.max_sweeps||limits.max_sweeps>64||
     limits.perturbations>64||limits.max_donors>16||!limits.local.workers||limits.local.workers>64){
    fail(err,errc::invalid_graph,0,"RS local multistart limits or prepared problem are invalid");return report.outcome;
  }
  auto& original=*prepared.data_;
  report.patterns=original.pattern_observation();
  if(limits.local.factor_invariant_patterns!=original.factor_policy){
    fail(err,errc::invalid_graph,0,"RS local multistart factor policy differs from preparation");return report.outcome;
  }
  rs_local_spr_execution_detail::pool owned_runtime{control};
  auto& runtime=borrowed?*borrowed:owned_runtime;
  rs_local_spr_execution_detail::context execution{runtime,*original.scratch,report.execution};
  struct runtime_observation {
    rs_local_spr_search_metrics& value;uint64_t started;
    ~runtime_observation(){if(value.execution.attempted){
      value.execution.completed=value.completed;value.execution.cancelled=value.cancelled;
      value.execution.total_ns=clock_ns()-started;}}
  } runtime_observed{report,limits.local.workers>1?clock_ns():0};
  const auto width=limits.local.kernel.tile_classes<original.pattern_count()?
    limits.local.kernel.tile_classes:original.pattern_count();
  if(!limits.local.kernel.tile_classes||limits.local.kernel.tile_classes>64||width>original.numeric_stride||
     &control==original.owner||&control==original.scratch||output.memory==&control||
     !rs_local_spr::valid_output(original,output,err)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"RS local multistart providers or tile capacity are invalid");
    return report.outcome;
  }
  if(original.metrics.nodes>limits.local.max_nodes||original.metrics.moves>limits.local.max_moves||
     original.metrics.classes>limits.local.kernel.max_classes){
    fail(err,errc::resource_limit,original.metrics.moves,"RS local multistart initial admission ceiling reached");return report.outcome;
  }
  struct key_record {
    uint64_t first{},first_start{none},donor{none},total{},ua{};bool endpoint{};
  };
  const auto n=original.tree.nodes.size();uint64_t key_words{},word_capacity{},word_bytes{},record_bytes{},key_bytes{},capacity_bytes{};
  if(!checked_mul(n,2,key_words)||key_words>__SIZE_MAX__||
     !checked_mul(key_words,limits.max_keys,word_capacity)||word_capacity>__SIZE_MAX__||
     !checked_mul(word_capacity,sizeof(uint64_t),word_bytes)||word_bytes>__SIZE_MAX__||
     !checked_mul(limits.max_keys,sizeof(key_record),record_bytes)||record_bytes>__SIZE_MAX__||
     !checked_mul(key_words,sizeof(uint64_t),key_bytes)||key_bytes>__SIZE_MAX__||
     !checked_add(word_bytes,record_bytes,capacity_bytes)||!checked_add(capacity_bytes,key_bytes,capacity_bytes)){
    fail(err,errc::overflow,0,"RS local multistart key capacity overflows");return report.outcome;
  }
  const auto* source=original.context.carrier_view(err);if(!source)return report.outcome;
  rs_local_spr working{};rs_local_spr_preparation_metrics working_preparation{};
  meter work{limits.local.kernel,report.work,report.cancelled,err};
  const auto control_copies=control.tracked_copy_bytes(),scratch_copies=original.scratch->tracked_copy_bytes();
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
  rs_local_spr::state::protection_scope protection_observation{current,report.protection,true};
  if(original.protection.enabled){
    phase_charge phase{report.work,report.start_work};
    if(!current.bind_protection(original.bound_cuts.data(),original.bound_cuts.size(),work))return report.outcome;
    current.protection.requested=original.protection.requested;
  }
  rs_materialize_detail::tree next{control};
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
    if(!pool.seed.share_from(*source,err))return report.outcome;
    pool.ready=true;report.retained=report.retained_is_seed=true;
    report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;
  }
  uint64_t rng=seed,draws{},key_baseline=control.current();
  buffer<key_record> records{control,true};buffer<uint64_t> words{control,true},key{control,true};
  rs_local_spr_start_metrics* active{};uint64_t active_draws{};
  bool capped{};rs_local_spr_search_stop cause{rs_local_spr_search_stop::none};
  const auto observe=[&]() noexcept {
    report.attempted_rng_state=rng;report.rng_draws=draws;report.keys=records.size();report.donors=pool.count;
    report.best_donor=pool.best;report.retained_is_seed=pool.best==none;
    if(pool.best==none){report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;}
    else{report.score=pool.total[size_t(pool.best)];report.ua_score=pool.ua[size_t(pool.best)];}
    report.improved=report.score<report.seed_verification.score;
    const auto key_charge=control.current()-key_baseline;
    report.key_bytes=key_charge;if(key_charge>report.key_peak_bytes)report.key_peak_bytes=key_charge;
    uint64_t copied{};
    if(checked_add(control.tracked_copy_bytes()-control_copies,original.scratch->tracked_copy_bytes()-scratch_copies,copied))report.copy_bytes=copied;
  };
  const auto stopped=[&]() noexcept {
    observe();
    if(err.code!=errc::resource_limit){
      pool.ready=false;report.retained=false;report.score=report.ua_score=0;
      report.stop=rs_local_spr_search_stop::invalid;report.stop_error=err;return rs_local_spr_outcome::unavailable;
    }
    const auto stop=report.cancelled?rs_local_spr_search_stop::cancelled:
      cause==rs_local_spr_search_stop::none?rs_local_spr_search_stop::resource_limit:cause;
    if(active){active->attempted_rng_state=rng;active->rng_draws=draws-active_draws;active->stop=stop;}
    report.stop=stop;report.stop_error=err;err={};report.outcome=rs_local_spr_outcome::retained_incomplete;
    return report.outcome;
  };
  if(limits.local.workers>1){
    report.execution.attempted=true;report.execution.workers_requested=limits.local.workers;
    const bool ready=original.pattern_count()<2||runtime.ensure(limits.local.workers,original.metrics.classes,err);
    key_baseline=control.current();
    report.execution.prepared=runtime.prepared;report.execution.serial_fallback=runtime.fallback;
    report.execution.runtime_control_bytes=runtime.owned_bytes;report.execution.runtime_stack_bytes=runtime.stack_bytes;
    if(!ready)return stopped();
  }
  if(!limits.max_keys){cause=rs_local_spr_search_stop::key_limit;fail(err,errc::resource_limit,0,"RS local multistart key limit reached");return stopped();}
  {
    phase_charge phase{report.work,report.key_work};
    if(!work.take()||!records.reserve(size_t(limits.max_keys),err)||!words.reserve(size_t(word_capacity),err)||
       !key.reserve(size_t(key_words),err))return stopped();
  }
  observe();
  const auto intern=[&](bool visited,uint64_t& index) noexcept {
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
    if(records.size()>=limits.max_keys){cause=rs_local_spr_search_stop::key_limit;
      return fail(err,errc::resource_limit,records.size(),"RS local multistart key limit reached");}
    const auto first=words.size();
    for(const auto value:key){
      if(!work.take()||!words.push(value,err))return false;
      control.note_copy(sizeof(uint64_t));
    }
    if(!work.take()||!records.push({first},err))return false;
    control.note_copy(sizeof(key_record));index=records.size()-1;return work.take(0);
  };
  uint64_t seed_key{};
  if(!intern(false,seed_key))return stopped();
  records[size_t(seed_key)].endpoint=true;records[size_t(seed_key)].total=report.score;records[size_t(seed_key)].ua=report.ua_score;
  const auto rebuild=[&](bool reset,rs_local_spr_pair pair) noexcept {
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
  };
  for(uint64_t start=0;start<limits.starts;++start){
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
      if(!previous.verified){fail(err,errc::invalid_graph,prior,"RS local multistart duplicate has no verified prior checkpoint");return stopped();}
      row.duplicate_of=prior;row.start_duplicate=row.endpoint_duplicate=row.verified=true;
      row.contextual_total=previous.contextual_total;row.score=previous.score;row.ua_score=previous.ua_score;row.donor=previous.donor;
      row.completed=previous.completed;row.plateau=previous.plateau;row.no_eligible=previous.no_eligible;row.stop=previous.stop;
      row.attempted_rng_state=row.next_rng_state=rng;row.rng_draws=draws-active_draws;
      ++report.start_duplicates;++report.endpoint_duplicates;++report.starts_finished;report.next_rng_state=rng;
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
          limits.local.workers>1?&execution:nullptr);
        report.cancelled=report.cancelled||scan.cancelled;
        const bool counted=consume(scan.work)&&add(report.moves_scored,scan.moves_scored,err)&&
          add(row.moves_scored,scan.moves_scored,err)&&add(report.tiles,scan.tiles,err)&&add(report.frozen_cells,scan.frozen_cells,err)&&
          add(report.patched_cells,scan.patched_cells,err)&&add(report.reused_rows,scan.reused_rows,err);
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
        rs_fold endpoint{};rs_joint_metrics emission{};rs_score_metrics verification{};
        if(!rs_local_spr::emit_state(current,{},endpoint,output,limits.local.kernel,report.work,report.cancelled,emission,err))return stopped();
        ++report.endpoint_materializations;
        const bool verified=endpoint.score({limits.local.kernel.work.max_work-report.work},verification,err,original.scratch);
        if(!consume(verification.work)||!verified)return stopped();
        if(verification.score!=total){fail(err,errc::invalid_graph,current_key,"RS local multistart endpoint whole TOTAL differs");return stopped();}
        ++report.endpoint_verifications;
        if(!work.take())return stopped();
        const auto donor=pool.count;
        if(!pool.endpoint[size_t(donor)].share_from(endpoint,err))return stopped();
        pool.total[size_t(donor)]=verification.score;pool.ua[size_t(donor)]=verification.ua_score;++pool.count;
        record.endpoint=true;record.donor=donor;record.total=verification.score;record.ua=verification.ua_score;
        row.donor=donor;row.score=verification.score;row.ua_score=verification.ua_score;
        const auto previous=pool.best==none?report.seed_verification.score:pool.total[size_t(pool.best)];
        if(verification.score<previous)pool.best=donor;
      }
      row.verified=true;row.attempted_rng_state=row.next_rng_state=rng;row.rng_draws=draws-active_draws;
      ++report.starts_finished;report.next_rng_state=rng;
      if(row.plateau)++report.plateaus;
    }
    active=nullptr;
  }
  observe();report.no_eligible=!current.eligible_moves();
  report.completed=!capped;report.stop=capped?rs_local_spr_search_stop::sweep_limit:rs_local_spr_search_stop::none;
  report.outcome=capped?rs_local_spr_outcome::retained_incomplete:rs_local_spr_outcome::complete;
  return report.outcome;
}
} // namespace ogi_phylo
