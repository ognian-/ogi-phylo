#include <ogi_phylo/rs_tree.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t hash_seed=14695981039346656037ULL;
uint64_t hash_byte(uint64_t hash,uint8_t value) noexcept {return (hash^value)*1099511628211ULL;}
uint64_t hash_number(uint64_t hash,uint64_t value) noexcept {
  for(unsigned i=0;i<8;++i){hash=hash_byte(hash,uint8_t(value));value>>=8;}return hash;
}
}

bool rs_tree::prepare_site_classes(bool force_collisions,rs_limits limits,
    rs_score_metrics& report,error& err) noexcept {
  // A logical leaf selects one immutable payload. Every stored payload must
  // have a logical representative, so equality on these payload coordinates
  // is exactly full logical-column equality. Multiplicity does not change a
  // pattern's site weight or constrain the independent terminal labels.
  const auto take=[&](uint64_t count=1) noexcept {
    if(count>limits.max_work-report.work)
      return fail(err,errc::resource_limit,report.work,"RS site-pattern work limit reached");
    report.work+=count;report.pattern_work+=count;return true;
  };
  if(!memory_||reference_.empty()||payloads_.empty()||leaves_.empty()||
     site_classes_.size()!=reference_.size()||!classes_.empty())
    return fail(err,errc::invalid_graph,0,"RS site patterns need owned observations");
  const auto sites=reference_.size();
  if(sites==__SIZE_MAX__||sites>__SIZE_MAX__/2)
    return fail(err,errc::overflow,0,"RS site-pattern index span overflows");
  size_t index_capacity=16;
  while(index_capacity<sites*2){
    if(index_capacity>__SIZE_MAX__/2)
      return fail(err,errc::overflow,0,"RS site-pattern index capacity overflows");
    index_capacity*=2;
  }
  struct deviation {uint64_t payload{};uint8_t mask{};};
  buffer<uint8_t> used{*memory_,true};
  buffer<uint64_t> offsets{*memory_,true},class_index{*memory_,true};
  buffer<deviation> columns{*memory_,true};
  const auto scratch_begin=memory_->scratch_current();
  const auto scratch=[&]() noexcept {
    const auto live=memory_->scratch_current()-scratch_begin;
    if(live>report.pattern_scratch_bytes)report.pattern_scratch_bytes=live;
  };
  if(!used.resize(payloads_.size(),err)){scratch();return false;}scratch();
  if(!offsets.resize(sites+1,err)){scratch();return false;}scratch();
  for(const auto& leaf:leaves_){
    if(!take())return false;
    if(leaf.payload>=used.size())return fail(err,errc::invalid_graph,leaf.payload,"RS logical payload is invalid");
    used[size_t(leaf.payload)]=1;
  }
  for(size_t id=0;id<payloads_.size();++id){
    if(!take())return false;
    const auto& row=payloads_[id];
    if(!used[id]||row.begin>entries_.size()||row.count>entries_.size()-row.begin)
      return fail(err,errc::invalid_graph,id,"RS sparse payload is unused or invalid");
    uint64_t previous{};
    for(uint64_t at=0;at<row.count;++at){
      if(!take())return false;
      const auto& entry=entries_[size_t(row.begin+at)];
      if(!entry.site||entry.site<=previous||entry.site>sites||!entry.mask||entry.mask>15||
         reference_[size_t(entry.site-1)]>3||entry.mask==uint8_t(1u<<reference_[size_t(entry.site-1)]))
        return fail(err,errc::invalid_graph,entry.site,"RS sparse deviation is not canonical");
      previous=entry.site;
      auto& count=offsets[size_t(entry.site-1)];
      if(!checked_add(count,1,count)||!checked_add(report.pattern_entries,1,report.pattern_entries))
        return fail(err,errc::overflow,entry.site,"RS sparse deviation count overflows");
    }
  }
  uint64_t total{};
  for(size_t site=0;site<sites;++site){
    if(!take())return false;
    if(!checked_add(total,offsets[site],total))return fail(err,errc::overflow,site,"RS site-pattern prefix overflows");
    offsets[site]=total;
  }
  offsets[sites]=total;
  if(total!=report.pattern_entries||total>__SIZE_MAX__)
    return fail(err,errc::overflow,total,"RS site-pattern event span overflows");
  if(!columns.resize(size_t(total),err)){scratch();return false;}scratch();
  // Prefixes start as column ends. Reverse payload order fills each column
  // backwards into ascending payload-ID order without a comparison sort.
  for(size_t id=payloads_.size();id-- >0;){
    if(!take())return false;
    const auto& row=payloads_[id];
    for(uint64_t at=0;at<row.count;++at){
      if(!take())return false;
      const auto& entry=entries_[size_t(row.begin+at)];
      auto& end=offsets[size_t(entry.site-1)];
      if(!end)return fail(err,errc::invalid_graph,entry.site,"RS site-pattern transpose underflows");
      columns[size_t(--end)]={uint64_t(id),entry.mask};
    }
  }
  if(!class_index.resize(index_capacity,err)){scratch();return false;}scratch();
  // Ascending sites retain the original first-representative IDs and weights.
  // Hashes are diagnostic; collisions always compare complete sparse lists.
  for(size_t site=0;site<sites;++site){
    if(!take())return false;
    const auto reference=reference_[site];const auto first=offsets[site],last=offsets[site+1];
    if(reference>3||first>last||last>columns.size())
      return fail(err,errc::invalid_graph,site+1,"RS sparse pattern column is invalid");
    uint64_t hash=hash_byte(hash_seed,reference);
    for(uint64_t at=first;at<last;++at){
      if(!take())return false;
      const auto& entry=columns[size_t(at)];hash=hash_byte(hash_number(hash,entry.payload),entry.mask);
    }
    if(force_collisions)hash=1;
    size_t slot=size_t(hash)&(class_index.size()-1);uint64_t class_id=__UINT64_MAX__;
    for(;;){
      if(!take())return false;
      ++report.pattern_probes;
      if(!class_index[slot])break;
      const auto candidate_id=class_index[slot]-1;const auto& candidate=classes_[size_t(candidate_id)];
      const auto other=size_t(candidate.representative_site-1);
      if(candidate.hash==hash&&candidate.reference==reference&&offsets[other+1]-offsets[other]==last-first){
        bool equal=true;
        for(uint64_t at=0;at<last-first;++at){
          if(!take())return false;
          ++report.pattern_comparisons;
          const auto& a=columns[size_t(first+at)];const auto& b=columns[size_t(offsets[other]+at)];
          if(a.payload!=b.payload||a.mask!=b.mask){equal=false;break;}
        }
        if(equal){class_id=candidate_id;break;}
      }
      slot=(slot+1)&(class_index.size()-1);
    }
    if(class_id==__UINT64_MAX__){
      class_id=classes_.size();if(!classes_.push({uint64_t(site)+1,0,hash,reference},err))return false;
      class_index[slot]=class_id+1;
    }
    if(!take())return false;
    ++classes_[size_t(class_id)].weight;site_classes_[site]=class_id;
  }
  return true;
}
} // namespace ogi_phylo
