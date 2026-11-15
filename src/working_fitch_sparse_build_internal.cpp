#include "working_fitch_sparse_build_internal.hpp"
#include <ogi_phylo/working_fitch.hpp>

namespace ogi_phylo::working_fitch_detail {
namespace {
uint8_t reference_mask(const graph& source,int32_t position) noexcept {
  // Match the exact existing working-Fitch reference_base mapping. Validated
  // source admission owns reference spelling; this helper changes no scoring.
  switch(source.strings[source.reference_sequence.offset+uint64_t(position-1)]){
    case 'C':case 'c':return 2;
    case 'G':case 'g':return 4;
    case 'T':case 't':return 8;
    default:return 1;
  }
}
}
bool initialize_sparse_direct(sparse_support& support,const working_tree& tree,
    ogi::span<const uint64_t> order,ogi::span<const int32_t> sites,size_t capacity,
    memory_budget& memory,working_fitch_index_metrics& observed,error& err,
    ogi::stop_token cancellation) noexcept {
  if(support.initialized())return fail(err,errc::invalid_graph,0,"direct sparse Fitch construction requires fresh private support");
  const auto* source=tree.source();
  if(!tree.usable()||tree.trial_pending()||!source||!source->finalized||!source->memory||!tree.memory()||
      &memory==source->memory||&memory==tree.memory()||!order.size()||!order.data||
      (sites.size()&&!sites.data)||order.size()!=tree.live_node_count()||order.size()>capacity||
      tree.root()>=tree.node_slots()||order[0]!=tree.root())
    return fail(err,errc::invalid_graph,0,"direct sparse Fitch construction needs an exact validated private baseline");
  uint64_t reference_end{},degree_bytes{},temporary_bytes{},append_bytes{};
  if(!checked_add(source->reference_sequence.offset,source->reference_sequence.size,reference_end)||
      reference_end>source->strings.size())
    return fail(err,errc::invalid_graph,0,"direct sparse Fitch frozen reference bounds changed");
  if(!checked_mul(order.size(),sizeof(uint64_t),degree_bytes)||
      degree_bytes>__SIZE_MAX__||!checked_add(degree_bytes,sites.size(),temporary_bytes)||temporary_bytes>__SIZE_MAX__||
      !ogi::owned_object_array<sparse_row>::allocation_bytes(capacity)||
      !checked_mul(capacity,sizeof(uint64_t),append_bytes)||append_bytes>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"direct sparse Fitch metadata extent overflows");
  const auto boundary=tree.boundary();const auto& ua=tree.node_at(tree.root());
  if(!ua.active||ua.kind!=node_kind::ua||ua.parent_edge!=spr_no_id||ua.child_count!=1||
      boundary.storage!=&source->genome_storage||boundary.genome.id!=ua.genome.id||boundary.genome.count!=ua.genome.count)
    return fail(err,errc::invalid_graph,tree.root(),"direct sparse Fitch fixed UA boundary changed");
  buffer<uint64_t> degrees{memory,true};buffer<uint8_t> references{memory,true};
  const auto observe=[&]() noexcept {
    uint64_t bytes{};
    if(!checked_mul(degrees.capacity(),sizeof(uint64_t),bytes)||!checked_add(bytes,references.capacity(),bytes)||
        !checked_add(bytes,support.payload_bytes(),bytes))bytes=__UINT64_MAX__;
    if(bytes>observed.workspace_bytes)observed.workspace_bytes=bytes;
    observed.sparse_bytes=support.payload_bytes();observed.sparse_prepared=support.initialized();
  };
  const auto check_cancel=[&](uint64_t at) noexcept {
    return !cancellation.stop_requested()||fail(err,errc::unsupported,at,"direct sparse Fitch construction cancelled");
  };
  const bool done=[&]() noexcept {
    if(!check_cancel(0)||!degrees.resize(order.size(),err)||!references.resize(sites.size(),err))return false;
    for(size_t row=0;row<order.size();++row){
      if(!check_cancel(row))return false;
      const auto id=order[row];
      if(id>=tree.node_slots())return fail(err,errc::invalid_graph,id,"direct sparse Fitch ordered node is out of range");
      const auto& node=tree.node_at(id);
      if(!node.active||(row&&node.kind!=node_kind::leaf&&node.kind!=node_kind::inner)||
          (node.kind==node_kind::leaf&&node.child_count)||
          (node.kind==node_kind::inner&&node.child_count<2))
        return fail(err,errc::invalid_graph,id,"direct sparse Fitch ordered row metadata is invalid");
      degrees[row]=node.child_count;memory.note_copy(sizeof(uint64_t));
    }
    for(size_t site=0;site<sites.size();++site){
      if(!check_cancel(site))return false;
      if(sites[site]<=0||uint64_t(sites[site])>source->reference_sequence.size||
          (site&&sites[site-1]>=sites[site]))
        return fail(err,errc::invalid_graph,site,"direct sparse Fitch active sites are not valid increasing positions");
      references[site]=reference_mask(*source,sites[site]);memory.note_copy(sizeof(uint8_t));
    }
    if(!check_cancel(0)||!support.initialize(capacity,{degrees.data(),degrees.size()},
        {references.data(),references.size()},err))return false;
    for(size_t row=0;row<order.size();++row){
      if(!check_cancel(row))return false;
      auto* target=support.row_at(row);
      if(!target)return fail(err,errc::invalid_graph,row,"direct sparse Fitch initialized row is unavailable");
      target->leaf=tree.node_at(order[row]).kind==node_kind::leaf;memory.note_copy(sizeof(bool));
    }
    return check_cancel(order.size());
  }();
  observe();
  if(!done){support.reset();observed.sparse_bytes=0;observed.sparse_prepared=false;}
  return done;
}
} // namespace ogi_phylo::working_fitch_detail
