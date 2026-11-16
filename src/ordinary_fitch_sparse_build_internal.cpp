#include "ordinary_fitch_sparse_build_internal.hpp"
#include "working_fitch_sparse_build_internal.hpp"
#include <ogi_phylo/working_fitch.hpp>
#include <ogi/sort.hpp>

namespace ogi_phylo::working_fitch_detail {
namespace {
struct site_state {
  uint64_t stamp{},counts[4]{};
  uint8_t fixed{};
};
bool increase(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||
    fail(err,errc::overflow,0,"sparse event Fitch work or score overflows");
}
uint64_t payload_bound(uint64_t total,uint64_t count,uint64_t width) noexcept {
  uint64_t bytes{};
  return checked_mul(count,width,bytes)&&checked_add(total,bytes,total)?total:__UINT64_MAX__;
}
bool event_site(ogi::span<const int32_t> sites,const graph& source,const genome_entry& entry,
    size_t& out,error& err) noexcept {
  if(entry.position<=0||uint64_t(entry.position)>source.reference_sequence.size||entry.base<0||entry.base>3)
    return fail(err,errc::invalid_graph,uint64_t(entry.position),"sparse event Fitch genome position/state is invalid");
  size_t begin{},end=sites.size();
  while(begin<end){const auto middle=begin+(end-begin)/2;
    if(sites[middle]<entry.position)begin=middle+1;else end=middle;}
  if(begin==sites.size()||sites[begin]!=entry.position)
    return fail(err,errc::invalid_graph,uint64_t(entry.position),"sparse event Fitch genome coordinate is absent from discovery");
  out=begin;return true;
}
}

bool build_sparse_event_baseline(sparse_support& support,const working_tree& tree,
    ogi::span<const uint64_t> order,ogi::span<const uint64_t> dense,
    ogi::span<const int32_t> sites,size_t row_capacity,memory_budget& memory,
    buffer<uint64_t>& row_costs,working_fitch_metrics& work,
    working_fitch_index_metrics& observed,error& err,ogi::stop_token cancellation,bool retained_leaves) noexcept {
  if(row_costs.size()<order.size()||dense.size()!=tree.node_slots()||(dense.size()&&!dense.data))
    return fail(err,errc::invalid_graph,0,"sparse event Fitch borrowed row geometry is invalid");
  if(sites.size()>__SIZE_MAX__/sizeof(site_state))
    return fail(err,errc::overflow,0,"sparse event Fitch accumulator extent overflows");
  if(!retained_leaves){
    if(!initialize_sparse_direct(support,tree,order,sites,row_capacity,memory,observed,err,cancellation))return false;
  }else if(!support.initialized()||support.site_count()!=sites.size()||support.row_capacity()!=row_capacity)
    return fail(err,errc::invalid_graph,0,"sparse event retained leaves need fresh current row metadata");
  const auto& source=*tree.source();
  buffer<site_state> states{memory,true};buffer<uint64_t> touched{memory,true};
  const auto earlier_workspace=work.workspace_bytes;
  const auto check_cancel=[&](uint64_t at) noexcept {
    return !cancellation.stop_requested()||fail(err,errc::unsupported,at,"sparse event Fitch construction cancelled");
  };
  const auto observe=[&]() noexcept {
    auto bytes=payload_bound(earlier_workspace,states.capacity(),sizeof(site_state));
    bytes=payload_bound(bytes,touched.capacity(),sizeof(uint64_t));
    if(bytes>work.workspace_bytes)work.workspace_bytes=bytes;
    bytes=payload_bound(bytes,support.payload_bytes(),1);
    if(bytes>observed.workspace_bytes)observed.workspace_bytes=bytes;
    observed.sparse_bytes=support.payload_bytes();observed.sparse_prepared=support.initialized();
  };
  uint64_t total{};
  const bool done=[&]() noexcept {
    // Confirm the borrowed correspondence without allocating a second stable-ID
    // map. Strictly earlier parents make reverse ORDER a complete bottom-up pass.
    for(size_t row=0;row<order.size();++row){
      if(!check_cancel(row))return false;
      const auto id=order[row];
      if(id>=dense.size()||dense[size_t(id)]!=uint64_t(row)+1)
        return fail(err,errc::invalid_graph,id,"sparse event Fitch row map differs from its exact order");
      if(row){const auto edge=tree.node_at(id).parent_edge;
        if(edge>=tree.edge_slots())return fail(err,errc::invalid_graph,id,"sparse event Fitch parent edge is absent");
        const auto& link=tree.edge_at(edge);
        if(!link.active||link.child!=id||link.parent>=dense.size()||!dense[size_t(link.parent)]||
            dense[size_t(link.parent)]>row)
          return fail(err,errc::invalid_graph,id,"sparse event Fitch order is not parent before child");
      }
    }
    if(!check_cancel(0)||!states.resize(sites.size(),err)||!touched.reserve(sites.size(),err)||
        !increase(work.dp_passes,1,err))return false;
    for(size_t row=0;row<order.size();++row)row_costs[row]=0;
    if(sites.empty()){
      work.score=work.ua_score=0;observed.serial_baseline_objective=true;return check_cancel(order.size());
    }
    for(size_t row=order.size();row-- >0;){
      if(!check_cancel(row))return false;
      const auto id=order[row];const auto& node=tree.node_at(id);
      if(node.kind==node_kind::leaf){
        // Same-SCORE captured cells already passed the original cursor/count/
        // EOF gates and exact current WORK/Source identity checks. No new leaf
        // reduction, capture write or genome cursor work is claimed here.
        if(retained_leaves)continue;
        auto cursor=source.genome_storage.begin(node.genome);genome_entry entry{};uint64_t entries{};
        int32_t previous{};
        if(!increase(work.leaf_cursor_initializations,1,err))return false;
        for(;;){
          if(!check_cancel(id)||!increase(work.leaf_cursor_advances,1,err))return false;
          if(!source.genome_storage.next(cursor,entry,&work.leaf_projection_genome))break;
          if(!increase(entries,1,err)||!increase(work.leaf_cursor_entries,1,err))return false;
          if(entry.position<=previous)
            return fail(err,errc::invalid_graph,id,"sparse event Fitch leaf events are not increasing");
          size_t site{};if(!event_site(sites,source,entry,site,err))return false;
          previous=entry.position;const uint64_t counts[4]{};
          if(!increase(work.leaf_lookups,1,err)||!increase(work.node_site_cells,1,err)||
              !capture_sparse_direct(support,row,site,counts,0,uint8_t(1U<<unsigned(entry.base)),0,
                support.reference(site),true,memory,err)||!increase(observed.sparse_capture_cells,1,err))return false;
        }
        if(entries!=node.genome.count)
          return fail(err,errc::invalid_graph,id,"sparse event Fitch leaf genome handle/count changed");
        continue;
      }
      touched.clear();const auto stamp=uint64_t(row)+1;
      const auto touch=[&](size_t site) noexcept ->site_state* {
        auto& value=states[site];if(value.stamp!=stamp){
          value.stamp=stamp;value.fixed=support.reference(site);
          for(unsigned base=0;base<4;++base)value.counts[base]=(value.fixed&(1U<<base))?node.child_count:0;
          if(!touched.push(uint64_t(site),err))return nullptr;
        }
        return &value;
      };
      uint64_t children{};
      for(auto edge=node.first_child;edge!=spr_no_id;){
        if(!check_cancel(id))return false;
        if(edge>=tree.edge_slots()||children>=node.child_count)
          return fail(err,errc::invalid_graph,id,"sparse event Fitch child list exceeds its degree");
        const auto& link=tree.edge_at(edge);
        if(!link.active||link.parent!=id||link.child>=dense.size())
          return fail(err,errc::invalid_graph,id,"sparse event Fitch child edge changed");
        const auto encoded=dense[size_t(link.child)];
        if(!encoded||encoded>order.size()||encoded<=row+1||order[size_t(encoded-1)]!=link.child)
          return fail(err,errc::invalid_graph,link.child,"sparse event Fitch child row is not a completed later row");
        const auto* child=support.row_at(size_t(encoded-1));
        if(!child)return fail(err,errc::invalid_graph,link.child,"sparse event Fitch child support is absent");
        for(const auto& cell:child->cells){
          if(!check_cancel(cell.site))return false;
          if(cell.site>=sites.size()||!cell.mask||cell.mask>15)
            return fail(err,errc::invalid_graph,cell.site,"sparse event Fitch child output is invalid");
          const auto reference=support.reference(size_t(cell.site));
          // Hidden child support has already contributed its own local cost;
          // reference output contributes only the parent's implicit vote.
          if(cell.mask==reference)continue;
          auto* value=touch(size_t(cell.site));if(!value)return false;
          for(unsigned base=0;base<4;++base){const auto bit=uint8_t(1U<<base);
            if((reference&bit)&&!(cell.mask&bit)){
              if(!value->counts[base])return fail(err,errc::invalid_graph,cell.site,"sparse event Fitch reference support underflows");
              --value->counts[base];
            }else if(!(reference&bit)&&(cell.mask&bit)){
              if(value->counts[base]>=node.child_count)
                return fail(err,errc::invalid_graph,cell.site,"sparse event Fitch alternative support exceeds degree");
              ++value->counts[base];
            }
          }
          if(!increase(work.edge_site_cells,1,err))return false;
        }
        ++children;edge=link.next;
      }
      if(children!=node.child_count)
        return fail(err,errc::invalid_graph,id,"sparse event Fitch child list and degree differ");
      if(!row){
        // The UA's actual inherited genome, not the reference template, fixes
        // this row. Boundary-only events matter even when every child defaults.
        auto cursor=source.genome_storage.begin(node.genome);genome_entry entry{};uint64_t entries{};
        int32_t previous{};
        while(source.genome_storage.next(cursor,entry,&work.genome)){
          if(!check_cancel(id)||!increase(entries,1,err))return false;
          if(entry.position<=previous)
            return fail(err,errc::invalid_graph,id,"sparse event Fitch UA events are not increasing");
          size_t site{};if(!event_site(sites,source,entry,site,err))return false;
          previous=entry.position;const auto mask=uint8_t(1U<<unsigned(entry.base));
          if(mask!=support.reference(site)){auto* value=touch(site);if(!value)return false;value->fixed=mask;}
        }
        if(entries!=node.genome.count)
          return fail(err,errc::invalid_graph,id,"sparse event Fitch fixed-UA genome handle/count changed");
      }
      if(touched.size()>1)ogi::sort(touched.begin(),touched.end());
      if(!check_cancel(row))return false;
      if(!row&&touched.empty()){
        work.score=total;work.ua_score=0;observed.serial_baseline_objective=true;
      }
      for(size_t at=0;at<touched.size();++at){
        const auto site=touched[at];if(!check_cancel(site))return false;
        const auto& value=states[size_t(site)];uint8_t mask{};uint64_t cost{};
        if(!sparse_reduce(value.counts,node.child_count,row?uint8_t{0}:value.fixed,mask,cost,err)||
            !increase(row_costs[row],cost,err)||!increase(work.node_site_cells,1,err))return false;
        if(!row&&at+1==touched.size()){
          uint64_t complete{};if(!checked_add(total,row_costs[row],complete))
            return fail(err,errc::overflow,0,"sparse event Fitch complete objective overflows");
          work.score=complete;work.ua_score=row_costs[row];observed.serial_baseline_objective=true;
        }
        if(!capture_sparse_direct(support,row,site,value.counts,node.child_count,mask,cost,
            support.reference(size_t(site)),false,memory,err)||!increase(observed.sparse_capture_cells,1,err))return false;
      }
      if(!increase(total,row_costs[row],err))return false;
    }
    return check_cancel(order.size());
  }();
  observe();
  if(!done){support.reset();observed.sparse_bytes=0;observed.sparse_prepared=false;return false;}
  work.score=total;work.ua_score=row_costs[0];observed.serial_baseline_objective=true;err={};return true;
}
} // namespace ogi_phylo::working_fitch_detail
