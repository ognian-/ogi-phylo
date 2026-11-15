#include "rs_spr_internal.hpp"
#include "rs_spr_execution_internal.hpp"
#include "rs_attached_minimum.hpp"
#include "rs_weighted_product.hpp"
#include <ogi_phylo/sampling.hpp>
#include <ogi/atomic.hpp>
#include <ogi/checked_span.hpp>

namespace ogi_phylo::rs_spr_detail {
ogi::uint64_t weight_limit(ogi::uint64_t weight) noexcept {
  constexpr auto maximum=~ogi::uint64_t{0};
  return weight?maximum/weight:maximum;
}
bool multiply_with_limit(ogi::uint64_t minimum,ogi::uint64_t weight,
                        ogi::uint64_t valid_limit,ogi::uint64_t& out) noexcept {
  if(minimum>valid_limit)return false;
  out=minimum*weight;return true;
}
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::fixed_tree;
using rs_context_detail::message;
using rs_context_detail::cost_row;
using rs_context_detail::meter;
bool count(uint64_t& value,uint64_t n,error& err) noexcept {
  uint64_t next{};
  if(!checked_add(value,n,next))return fail(err,errc::overflow,0,"RS SPR reuse counter overflows");
  value=next;return true;
}
bool copied(uint64_t bytes,memory_budget& memory,rs_spr_metrics& report,error& err) noexcept {
  if(!count(report.reuse_copy_bytes,bytes,err))return false;
  memory.note_copy(bytes);return true;
}
template<class T> bool slice_cache_tile(buffer<T>& bank,uint64_t offset,uint64_t cells,
    ogi::span<T>& out) noexcept {
  if(offset>__SIZE_MAX__||cells>__SIZE_MAX__)return false;
  const auto slice=ogi::try_slice(ogi::span<T>{bank.data(),bank.size()},size_t(offset),size_t(cells));
  if(!slice)return false;
  out=*slice;return true;
}
// Callers supply hot unit-tree responses: nonempty masks, minima<=N and
// N<=MAX>>4. Every raw state sum is <=2N+2<MAX, including losing states.
message hot_unit_pair(message a,message b) noexcept {
  const auto intersection=uint8_t(a.states&b.states);
  return {a.minimum+b.minimum+uint64_t(!intersection),
    intersection?intersection:uint8_t(a.states|b.states)};
}
// Tile-local rows own no storage. Checked acquisitions stay in get(); trusted
// value loads follow the completed incoming or checked-column invariants.
struct response_row {
  const message* messages{};const uint64_t* words{};
  const ogi::uint16_t* small{};
  bool available() const noexcept {return messages||words||small;}
  bool same_storage(const response_row& other) const noexcept {
    return available()&&messages==other.messages&&words==other.words&&small==other.small;
  }
  message load(uint64_t col) const noexcept {
    if(small||words){
      const auto word=small?uint64_t(small[size_t(col)]):words[size_t(col)];
      return {word>>4,uint8_t(word&15)};
    }
    return messages[size_t(col)];
  }
  bool matches(uint64_t col,const message& value) const noexcept {
    if(small||words)return rs_joint_detail::compare_packed_response(
      small?uint64_t(small[size_t(col)]):words[size_t(col)],value.minimum,value.states)==
      rs_joint_detail::packed_response_match::matched;
    const auto& original=messages[size_t(col)];
    return original.minimum==value.minimum&&original.states==value.states;
  }
};
struct checked_response_row {response_row row{};bool patched{};};
// Exactly one typed span belongs to a completed outside tile. Narrow words
// widen before the existing full-width comparison and decode operations.
struct outside_tile_view {
  ogi::span<const ogi::uint16_t> narrow{};
  ogi::span<const uint64_t> wide{};
  bool available() const noexcept {return narrow.count||wide.count;}
  uint64_t word(uint64_t cell) const noexcept {
    return narrow.count?uint64_t(narrow.data[size_t(cell)]):wide.data[size_t(cell)];
  }
};
struct responses {
  const fixed_tree& whole;
  const buffer<uint64_t>& source_index;
  const buffer<uint64_t>& patch_index;
  ogi::span<const message> frozen;
  const buffer<message>& patched;
  uint64_t width{},columns{},ready{};
  meter& work;rs_spr_metrics& report;
  bool frozen_only{};
  ogi::span<const uint64_t> frozen_words{};
  ogi::span<const ogi::uint16_t> frozen_small{};
  uint64_t frozen_stride{},frozen_column{};
  uint64_t shared_stride() const noexcept {return frozen_stride?frozen_stride:width;}
  response_row frozen_row(uint64_t local) const noexcept {
    const auto offset=size_t(local*shared_stride()+frozen_column);
    if(frozen_small.count)return {nullptr,nullptr,frozen_small.data+offset};
    return frozen_words.count?response_row{nullptr,frozen_words.data+offset}:
      response_row{frozen.data+offset,nullptr};
  }
  // Address only: callers checked row indices/readiness themselves, or through
  // a completed incoming traversal. This acquires no new checked message.
  response_row borrowed_row(uint64_t source) const noexcept {
    const auto patch=frozen_only?none:patch_index[size_t(source)];
    return patch!=none?response_row{patched.data()+size_t(patch*width),nullptr}:
      frozen_row(source_index[size_t(source)]);
  }
  bool get(uint64_t source,uint64_t col,checked_response_row& checked,message& out) noexcept {
    if(!work.take())return false;
    if(source>=source_index.size()||source>=patch_index.size()||col>=columns||col>=width){
      fail(work.err,errc::invalid_graph,source,"RS SPR reuse response index is invalid");return false;
    }
    const bool row_ready=checked.row.available();
    bool is_patched{};
    if(row_ready)is_patched=checked.patched;
    else{
      const auto patch=frozen_only?none:patch_index[size_t(source)];
      is_patched=patch!=none;
      if(is_patched){
        if(patch>=ready||patch>=whole.nodes.size()){
          fail(work.err,errc::invalid_graph,source,"RS SPR reuse patch is not ready");return false;
        }
      }else{
        const auto id=source_index[size_t(source)];
        if(id>=whole.nodes.size()){
          fail(work.err,errc::invalid_graph,source,"RS SPR frozen FORM is unavailable");return false;
        }
      }
    }
    auto& reads=is_patched?report.patched_message_reads:report.reused_message_reads;
    if(!count(reads,1,work.err))return false;
    const auto row=row_ready?checked.row:borrowed_row(source);
    const auto result=row.load(col);
    if(!result.states||result.states>15||result.minimum==none){
      fail(work.err,errc::invalid_graph,source,"RS SPR reused attached response is invalid");return false;
    }
    if(result.states!=15&&result.minimum==none-1){
      fail(work.err,errc::overflow,source,"RS SPR reused attached response overflows a state");return false;
    }
    if(!row_ready){checked.row=row;checked.patched=is_patched;}
    out=result;return true;
  }
};
bool patch_tile(const fixed_tree& whole,uint64_t suppressed,uint64_t sibling,const buffer<uint64_t>& path,
    buffer<message>& patched,responses& view,meter& work,rs_spr_metrics& report) noexcept {
  for(size_t row=0;row<path.size();++row){
    const auto id=path[row];const auto& node=whole.nodes[size_t(id)];
    if(node.child_count!=2)return fail(work.err,errc::invalid_graph,node.source,"RS SPR patch is not binary");
    auto left=whole.children[size_t(node.children_begin)],right=whole.children[size_t(node.children_begin+1)];
    if(left==suppressed)left=sibling;
    if(right==suppressed)right=sibling;
    checked_response_row left_row{},right_row{};
    for(uint64_t col=0;col<view.columns;++col){
      if(!work.take())return false;
      uint64_t all{},changed{};
      if(!checked_add(report.inside_node_class_cells,1,all)||!checked_add(report.patched_node_class_cells,1,changed))
        return fail(work.err,errc::overflow,id,"RS SPR patch cell counter overflows");
      report.inside_node_class_cells=all;report.patched_node_class_cells=changed;
      message a{},b{};
      if(!view.get(whole.nodes[size_t(left)].source,col,left_row,a))return false;
      if(!view.get(whole.nodes[size_t(right)].source,col,right_row,b))return false;
      message result{};
      if(view.frozen_words.count||view.frozen_small.count){
        if(!work.take())return false;
        result=hot_unit_pair(a,b);
      }else{
        const auto joined=rs_joint_detail::combine_two_attached(a,b);
        for(unsigned state=0;state<4;++state){
          if(!work.take())return false;
          if(joined.status!=rs_joint_detail::attached_pair_status::matched&&joined.failure_state==state){
            if(joined.status==rs_joint_detail::attached_pair_status::invalid_response)
              return fail(work.err,errc::invalid_graph,0,"RS SPR reuse response is invalid");
            return fail(work.err,errc::overflow,0,"RS context finite cost overflows");
          }
        }
        result={joined.minimum,joined.states};
      }
      patched[size_t(row*view.width+col)]=result;
    }
    view.ready=row+1;
  }
  return work.take(0);
}
bool encode_cached_response(const message& value,uint64_t& out,error& err,uint64_t id,
    const char* invalid_message,const char* overflow_message) noexcept {
  if(!value.states||value.states>15)
    return fail(err,errc::invalid_graph,id,invalid_message);
  if(value.minimum>(none>>4))
    return fail(err,errc::overflow,id,overflow_message);
  out=(value.minimum<<4)|uint64_t(value.states);return true;
}
bool encode_cached_response16(const message& value,ogi::uint16_t& out,error& err,uint64_t id,
    const char* invalid_message,const char* overflow_message) noexcept {
  uint64_t staged{};
  if(!encode_cached_response(value,staged,err,id,invalid_message,overflow_message))return false;
  if(staged>__UINT16_MAX__)return fail(err,errc::overflow,id,overflow_message);
  out=ogi::uint16_t(staged);return true;
}
bool decode_cached_response(uint64_t word,message& out,error& err,uint64_t id,
    const char* invalid_message) noexcept {
  const message value{word>>4,uint8_t(word&15)};
  // The word itself may be UINT64_MAX. Only the decoded response matters;
  // its 60-bit minimum leaves every attached state cost finite.
  if(!value.states||value.states>15||value.minimum==none)
    return fail(err,errc::invalid_graph,id,invalid_message);
  out=value;return true;
}
bool incoming_tile(const fixed_tree& residual,const rs_tree& classes,uint64_t first,
    ogi::span<message> incoming,responses& view,meter& work,rs_spr_metrics& report,
    outside_tile_view frozen_outside={}) noexcept {
  for(size_t id=0;id<residual.nodes.size();++id){
    const auto& node=residual.nodes[id];
    checked_response_row sibling_row{};
    uint64_t original_parent_row{};
    response_row original_sibling_row{};
    uint64_t original_target_row{};bool original_rows_ready{},original_sibling_same{};
    for(uint64_t col=0;col<view.columns;++col){
      if(!work.take()||!count(report.outside_node_class_cells,1,work.err))return false;
      if(view.frozen_only&&!count(report.frozen_outside_node_class_cells,1,work.err))return false;
      if(!id){
        const auto* cls=classes.class_info(first+col);
        if(!cls||cls->reference>3)return fail(work.err,errc::invalid_graph,first+col,"RS SPR reuse reference is invalid");
        incoming.data[size_t(col)]={0,uint8_t(1u<<cls->reference)};continue;
      }
      if(node.parent>=id)return fail(work.err,errc::invalid_graph,id,"RS SPR reused residual parent is invalid");
      const auto& p=residual.nodes[size_t(node.parent)];
      if(p.child_count!=2)return fail(work.err,errc::invalid_graph,id,"RS SPR reused residual is not binary");
      const auto left=residual.children[size_t(p.children_begin)],right=residual.children[size_t(p.children_begin+1)];
      const auto sibling=left==id?right:left;
      if((left!=id&&right!=id)||sibling>=residual.nodes.size())return fail(work.err,errc::invalid_graph,id,"RS SPR reused sibling is invalid");
      message part{};
      if(!view.get(residual.nodes[size_t(sibling)].source,col,sibling_row,part))return false;
      const auto& parent_incoming=incoming.data[size_t(node.parent*view.width+col)];
      if(frozen_outside.available()){
        // Use the original TARGET recurrence, even when suppression changed
        // its current parent. Every current structural/get gate precedes this
        // predicate, and only a completely built baseline tile reaches here.
        if(!original_rows_ready){
          if(node.source>=view.source_index.size())
            return fail(work.err,errc::invalid_graph,id,"RS SPR cached outside source is invalid");
          const auto original=view.source_index[size_t(node.source)];
          if(!original||original>=view.whole.nodes.size())
            return fail(work.err,errc::invalid_graph,id,"RS SPR cached outside target is invalid");
          const auto original_parent=view.whole.nodes[size_t(original)].parent;
          if(original_parent>=original)
            return fail(work.err,errc::invalid_graph,id,"RS SPR cached outside parent is invalid");
          const auto& original_p=view.whole.nodes[size_t(original_parent)];
          if(original_p.child_count!=2||original_p.children_begin>=view.whole.children.size()||
             view.whole.children.size()-original_p.children_begin<2)
            return fail(work.err,errc::invalid_graph,id,"RS SPR cached outside parent is invalid");
          const auto a=view.whole.children[size_t(original_p.children_begin)],
            b=view.whole.children[size_t(original_p.children_begin+1)];
          const auto original_sibling=a==original?b:a;
          if((a!=original&&b!=original)||original_sibling>=view.whole.nodes.size())
            return fail(work.err,errc::invalid_graph,id,"RS SPR cached outside sibling is invalid");
          original_parent_row=original_parent*view.shared_stride()+view.frozen_column;
          original_sibling_row=view.frozen_row(original_sibling);
          original_target_row=original*view.shared_stride()+view.frozen_column;
          original_sibling_same=sibling_row.row.same_storage(original_sibling_row);
          original_rows_ready=true;
        }
        const auto parent_match=rs_joint_detail::compare_packed_response(frozen_outside.word(original_parent_row+col),
          parent_incoming.minimum,parent_incoming.states);
        if(parent_match==rs_joint_detail::packed_response_match::invalid_cached_response)
          return fail(work.err,errc::invalid_graph,id,"RS SPR cached outside response is invalid");
        if(parent_match==rs_joint_detail::packed_response_match::matched&&
           (original_sibling_same||original_sibling_row.matches(col,part))){
          if(!count(report.frozen_outside_reuse_cells,1,work.err))return false;
          message original_target{};
          if(!decode_cached_response(frozen_outside.word(original_target_row+col),original_target,work.err,id,
               "RS SPR cached outside response is invalid"))return false;
          incoming.data[size_t(id*view.width+col)]=original_target;
          continue;
        }
      }
      message result{};
      if(view.frozen_words.count||view.frozen_small.count){
        if(!work.take())return false;
        result=hot_unit_pair(parent_incoming,part);
      }else{
        const auto joined=rs_joint_detail::combine_two_attached(parent_incoming,part);
        for(unsigned state=0;state<4;++state){
          if(!work.take())return false;
          if(joined.status!=rs_joint_detail::attached_pair_status::matched&&joined.failure_state==state){
            if(joined.status==rs_joint_detail::attached_pair_status::invalid_response)
              return fail(work.err,errc::invalid_graph,0,"RS SPR reuse response is invalid");
            return fail(work.err,errc::overflow,0,"RS context finite cost overflows");
          }
        }
        result={joined.minimum,joined.states};
      }
      incoming.data[size_t(id*view.width+col)]=result;
    }
  }
  return work.take(0);
}
struct total_view {
  uint64_t* scalar{};
  rs_spr_execution_detail::target_total* partial{};
  uint64_t base{};
  uint64_t& at(uint64_t id) const noexcept {return scalar?scalar[size_t(base+id)]:partial[size_t(id)].value;}
  void ready(uint64_t id) const noexcept {if(partial)partial[size_t(id)].present=true;}
};
// The common numerical body has no allocator, owner mutation or rank update.
// Shared frozen rows retain the original tile stride; only private rows narrow.
bool numeric_tile(const rs_spr_execution_detail::cut_plan& plan,uint64_t offset,uint64_t columns,uint64_t width,
    buffer<message>& patched,buffer<message>& incoming,buffer<cost_row>& raw,total_view totals,
    bool reset_totals,uint64_t& checked_weight_columns,meter& work,rs_spr_metrics& report) noexcept {
  const auto& whole=plan.whole;const auto& source=plan.source;const auto& residual=plan.residual;
  const auto& path=plan.path;const auto parent=plan.parent,sibling=plan.sibling,bridge=plan.bridge,first=plan.first+offset;
  responses view{whole,plan.source_index,plan.patch_index,plan.frozen,patched,width,columns,0,work,report,
    false,plan.frozen_words,plan.frozen_small,plan.width,offset};
  const outside_tile_view frozen_outside_tile{plan.outside_small,plan.outside_words};
  const auto patch_begin=report.work;
  const bool patch_ready=patch_tile(whole,parent,sibling,path,patched,view,work,report);
  if(!count(report.reuse_patch_work,report.work-patch_begin,work.err))return false;
  if(!patch_ready||!incoming_tile(residual,source.observations(),first,
       {incoming.data(),incoming.size()},view,work,report,frozen_outside_tile))return false;
  checked_response_row checked_cut_row{};uint64_t checked_cut_columns{};
  for(size_t target=0;target<residual.nodes.size();++target){
    const auto target_source=residual.nodes[target].source;
    if(target_source==bridge)continue;
    response_row checked_target_row{};
    checked_response_row checked_root_row{};
    for(uint64_t col=0;col<columns;++col){
      if(!work.take()||!count(report.target_class_cells,1,work.err))return false;
      auto& total=totals.at(target_source);
      if(reset_totals&&!col){total=0;totals.ready(target_source);}
      message x{};
      const bool cut_seen=col<checked_cut_columns;
      if(cut_seen)x=checked_cut_row.row.load(col);
      else{
        // The first target validates columns at their original use.
        // This immutable row belongs only to the current cut/tile.
        // Row readiness does not admit unvisited columns.
        if(!view.get(plan.cut,col,checked_cut_row,x))return false;
        ++checked_cut_columns;
      }
      message part{};
      if(!target){
        if(!view.get(target_source,col,checked_root_row,part))return false;
      }else{
        // Incoming propagation checked each nonroot row as a sibling.
        if(!checked_target_row.available())checked_target_row=view.borrowed_row(target_source);
        part=checked_target_row.load(col);
      }
      // A mask15 cut adds its constant minimum to the whole residual
      // optimum at every legal target, including the fixed-UA edge.
      // Hot unit-tree messages have minima<=N and N<=MAX>>4, so ALL
      // state sums are <=3N+3<MAX, not just the selected minimum.
      const bool packed_hot=plan.frozen_words.count||plan.frozen_small.count;
      const bool neutral_hot=packed_hot&&x.states==15;
      uint64_t minimum{};
      if(packed_hot&&!neutral_hot){
        if(!work.take())return false;
        const auto& outside=incoming[size_t(target*width+col)];
        const auto common=x.states&part.states&outside.states;
        const auto paired=(x.states&part.states)|(x.states&outside.states)|(part.states&outside.states);
        // Nonempty masks give a best-state penalty of 0, 1 or 2.
        minimum=x.minimum+part.minimum+outside.minimum+uint64_t(common?0:paired?1:2);
      }else if(cut_seen&&neutral_hot)minimum=raw[size_t(col)].cost[1];
      else{
        const auto joined=rs_joint_detail::minimum_three_attached(x,part,incoming[size_t(target*width+col)]);
        for(unsigned state=0;state<4;++state){
          if(!work.take())return false;
          if(joined.status!=rs_joint_detail::attached_triple_status::matched&&joined.failure_state==state){
            if(joined.status==rs_joint_detail::attached_triple_status::invalid_response)
              return fail(work.err,errc::invalid_graph,0,"RS SPR reuse response is invalid");
            return fail(work.err,errc::overflow,0,"RS context finite cost overflows");
          }
        }
        minimum=joined.minimum;
      }
      const bool weight_ready=col<checked_weight_columns;
      const auto* cls=weight_ready?nullptr:source.observations().class_info(first+col);
      if(!weight_ready&&!cls)
        return fail(work.err,errc::overflow,first+col,"RS SPR reused weighted total overflows");
      const auto weight=weight_ready?raw[size_t(col)].cost[0]:cls->weight;
      const auto limit=weight_ready?raw[size_t(col)].cost[2]:weight_limit(weight);
      uint64_t weighted{};
      if(!multiply_with_limit(minimum,weight,limit,weighted)||!checked_add(total,weighted,total))
        return fail(work.err,errc::overflow,first+col,"RS SPR reused weighted total overflows");
      // First-target success publishes this cut/tile's derived value;
      // any earlier failure exits before another target can read it.
      if(!cut_seen&&neutral_hot)raw[size_t(col)].cost[1]=minimum;
      if(!weight_ready){
        raw[size_t(col)].cost[0]=weight;
        raw[size_t(col)].cost[2]=limit;
        ++checked_weight_columns;
      }
    }
  }
  return true;
}
bool charged(uint64_t payload,uint64_t& sum) noexcept {
  return checked_add(payload,16,payload)&&checked_add(sum,payload,sum);
}
bool scratch_plan(uint64_t nodes,uint64_t width,size_t lanes,uint64_t& bytes) noexcept {
  using namespace rs_spr_execution_detail;
  const auto records=ogi::owned_object_array<lane>::allocation_bytes(lanes);
  bytes=0;uint64_t jobs{};
  if(!records||!checked_mul(lanes,sizeof(job),jobs)||jobs>__SIZE_MAX__||
      !charged(*records,bytes)||!charged(jobs,bytes))return false;
  for(size_t i=0;i<lanes;++i){
    const auto stride=width/lanes+uint64_t(i<width%lanes);
    uint64_t cells{},plane{},raw{},totals{};
    if(!checked_mul(nodes,stride,cells)||!checked_mul(cells,sizeof(message),plane)||
       !checked_mul(stride,sizeof(cost_row),raw)||!checked_mul(nodes,sizeof(target_total),totals)||
       plane>__SIZE_MAX__||raw>__SIZE_MAX__||totals>__SIZE_MAX__||
       !charged(plane,bytes)||!charged(plane,bytes)||!charged(raw,bytes)||!charged(totals,bytes))return false;
  }
  return true;
}
bool prepare(rs_spr_execution_detail::context& c,uint64_t nodes,uint64_t width,error& err) noexcept {
  using rs_spr_execution_detail::lane;
  if(c.lanes.size()&&c.nodes==nodes&&c.width==width)return true;
  c.retire();
  const auto maximum=uint64_t(c.limits.max_lanes)<width?uint64_t(c.limits.max_lanes):width;
  const auto available=c.query.limit()-c.query.current();size_t selected{};uint64_t expected{};
  for(uint64_t candidate=maximum;candidate>=2;--candidate){
    uint64_t required{};
    if(scratch_plan(nodes,width,size_t(candidate),required)&&required<=c.limits.max_scratch_bytes&&required<=available){
      selected=size_t(candidate);expected=required;break;
    }
  }
  if(!selected){c.report.serial_fallback=true;return true;}
  const auto baseline=c.query.current();
  const auto observe=[&]() noexcept {
    c.owned_bytes=c.query.current()-baseline;
    if(c.owned_bytes>c.report.scratch_peak_bytes)c.report.scratch_peak_bytes=c.owned_bytes;
  };
  c.allocation_error={};
  const auto allocated=c.lanes.try_allocate(selected,{&c,rs_spr_execution_detail::context::acquire,
    rs_spr_execution_detail::context::release});
  if(!allocated){
    if(c.allocation_error.code!=errc::none)err=c.allocation_error;
    else fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::invalid_graph,
      selected,"RS SPR lane backing cannot be prepared");
    return false;
  }
  observe();
  for(size_t i=0;i<selected;++i)if(!c.lanes.try_emplace_back(c.query))
    return fail(err,errc::invalid_graph,i,"RS SPR constructed lane prefix differs");
  if(!c.jobs.resize(selected,err)){observe();return false;}observe();
  for(size_t i=0;i<selected;++i){
    auto& current=c.lanes[i];current.stride=width/selected+uint64_t(i<width%selected);uint64_t cells{};
    if(!checked_mul(nodes,current.stride,cells)||cells>__SIZE_MAX__||nodes>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS SPR lane extent overflows");
    if(!current.patched.resize(size_t(cells),err)){observe();return false;}observe();
    if(!current.incoming.resize(size_t(cells),err)){observe();return false;}observe();
    if(!current.raw.resize(size_t(current.stride),err)){observe();return false;}observe();
    if(!current.totals.resize(size_t(nodes),err)){observe();return false;}observe();
  }
  if(c.owned_bytes!=expected)return fail(err,errc::invalid_graph,0,"RS SPR lane backing differs from admission plan");
  c.nodes=nodes;c.width=width;return true;
}
bool absorb(meter& work,uint64_t amount) noexcept {
  if(work.work>work.limits.work.max_work||amount>work.limits.work.max_work-work.work)
    return fail(work.err,errc::overflow,work.work,"RS SPR admitted lane exceeded its work allowance");
  work.work+=amount;return true;
}
bool absorb_counters(rs_spr_metrics& destination,const rs_spr_metrics& lane,error& err) noexcept {
  return count(destination.inside_node_class_cells,lane.inside_node_class_cells,err)&&
    count(destination.outside_node_class_cells,lane.outside_node_class_cells,err)&&
    count(destination.target_class_cells,lane.target_class_cells,err)&&
    count(destination.patched_node_class_cells,lane.patched_node_class_cells,err)&&
    count(destination.reused_message_reads,lane.reused_message_reads,err)&&
    count(destination.patched_message_reads,lane.patched_message_reads,err)&&
    count(destination.frozen_outside_reuse_cells,lane.frozen_outside_reuse_cells,err)&&
    count(destination.reuse_patch_work,lane.reuse_patch_work,err);
}
bool execute_tile(rs_spr_execution_detail::context* execution,const rs_spr_execution_detail::cut_plan& plan,
    uint64_t columns,buffer<message>& patched,buffer<message>& incoming,buffer<cost_row>& raw,
    buffer<uint64_t>& totals,uint64_t total_row,uint64_t& checked_weight_columns,meter& work,rs_spr_metrics& report) noexcept {
  using rs_spr_execution_detail::lane_status;
  const auto serial=[&]() noexcept {
    if(!execution)return numeric_tile(plan,0,columns,plan.width,patched,incoming,raw,
      {totals.data(),nullptr,total_row},!plan.first,checked_weight_columns,work,report);
    auto& runtime=execution->report;
    if(!runtime.workers_used)runtime.workers_used=1;
    if(!count(runtime.serial_tiles,1,work.err))return false;
    const auto before=work.work;
    const bool computed=numeric_tile(plan,0,columns,plan.width,patched,incoming,raw,
      {totals.data(),nullptr,total_row},!plan.first,checked_weight_columns,work,report);
    return count(runtime.kernel_work,work.work-before,work.err)&&computed;
  };
  if(!execution||execution->limits.max_lanes==1||columns<2)return serial();
  auto& c=*execution;auto& runtime=c.report;
  if(!prepare(c,plan.whole.nodes.size(),plan.width,work.err))return false;
  const auto active=c.lanes.size()<columns?c.lanes.size():size_t(columns);
  if(active<2)return serial();
  if(!work.take()||!count(runtime.planning_work,1,work.err))return false;
  const auto n=uint64_t(plan.whole.nodes.size()),r=uint64_t(plan.residual.nodes.size());
  uint64_t hwork{},rwork{},twork{},per_class{},kernel{},initial{},reduction{},metadata{},required{};
  const bool bounded=r&&checked_mul(plan.path.size(),7,hwork)&&checked_mul(r,6,rwork)&&
    checked_mul(r-1,5,twork)&&checked_add(hwork,rwork,per_class)&&checked_add(per_class,twork,per_class)&&
    checked_add(per_class,2,per_class)&&checked_mul(columns,per_class,kernel)&&checked_mul(n,active,initial)&&
    checked_add(kernel,initial,kernel)&&checked_mul(n,active,reduction)&&checked_mul(active,2,metadata)&&
    checked_add(kernel,reduction,required)&&checked_add(required,metadata,required);
  if(!bounded||work.work>work.limits.work.max_work||required>work.limits.work.max_work-work.work){
    if(!count(runtime.serial_tail_tiles,1,work.err))return false;
    return serial();
  }
  // Every admitted worker and its immutable plan lease end at this join.
  struct release_views {
    rs_spr_execution_detail::context& c;
    ~release_views(){for(size_t i=0;i<c.lanes.size();++i)c.lanes[i].plan=nullptr;}
  } views{c};
  uint64_t offset{};
  for(size_t i=0;i<active;++i){
    if(!work.take()||!count(runtime.planning_work,1,work.err))return false;
    auto& lane=c.lanes[i];lane.plan=&plan;lane.offset=offset;
    lane.count=columns/active+uint64_t(i<columns%active);offset+=lane.count;
    lane.report={};lane.problem={};lane.status=lane_status::pending;
    uint64_t numeric{};
    if(lane.count>lane.stride||!checked_mul(lane.count,per_class,numeric)||!checked_add(numeric,n,lane.limit))
      return fail(work.err,errc::overflow,plan.first,"RS SPR lane bound overflows");
    c.jobs[i]={&lane,&c.active,&c.peak};
  }
  if(!work.take(0))return false;
  const bool executed=c.executor.run_rs_spr_tiles(c.jobs.data(),active,runtime,work.err);
  const auto cause=work.err;
  if(c.peak>runtime.peak_active_jobs)runtime.peak_active_jobs=c.peak;
  bool accounted=true;
  for(size_t i=0;i<active;++i){
    const auto& lane=c.lanes[i];
    const bool observed=absorb(work,1)&&count(runtime.planning_work,1,work.err);
    const bool numerical=absorb(work,lane.report.work)&&count(runtime.kernel_work,lane.report.work,work.err)&&
      absorb_counters(report,lane.report,work.err);
    accounted=observed&&numerical&&accounted;
  }
  if(!accounted)return false;
  if(!executed){work.err=cause;if(runtime.cancelled)work.cancelled=true;return false;}
  for(uint64_t target=0;target<n;++target){
    const auto present=c.lanes[0].totals[size_t(target)].present;
    for(size_t i=0;i<active;++i){
      if(!absorb(work,1)||!count(runtime.reduction_work,1,work.err))return false;
      const auto& part=c.lanes[i].totals[size_t(target)];
      if(part.present!=present)return fail(work.err,errc::invalid_graph,target,"RS SPR lane target domains disagree");
      if(!present)continue;
      auto& total=totals[size_t(total_row+target)];
      if(!plan.first&&!i)total=0;
      if(!checked_add(total,part.value,total))
        return fail(work.err,errc::overflow,plan.first,"RS SPR parallel weighted total overflows");
    }
  }
  if(runtime.cancelled){
    work.cancelled=true;return fail(work.err,errc::resource_limit,work.work,"RS SPR cancelled after bounded tile");
  }
  if(!work.take(0)){runtime.cancelled=runtime.cancelled||work.cancelled;return false;}
  return true;
}
} // namespace
reuse_state::reuse_state(memory_budget& memory) noexcept
  :frozen{memory,true},patched{memory,true},incoming{memory,true},raw{memory,true},
   totals{memory,true},cuts{memory,true},patch_index{memory,true},path{memory,true},residual{memory},
   frozen_cache{memory,true},frozen_outside_cache{memory,true},frozen_small_cache{memory,true},frozen_outside_small{memory,true}{}
bool reuse_prepare(reuse_state& state,const fixed_tree& whole,const buffer<uint64_t>& source_index,
    const buffer<uint64_t>& subtree,const rs_spr_limits& limits,memory_budget& memory,meter& work,
    rs_spr_metrics& report) noexcept {
  if(state.prepared||state.failed)return fail(work.err,errc::invalid_graph,0,"RS SPR reuse preparation initialized twice");
  const auto begin=report.work;
  const bool ready=[&]() noexcept {
    auto& frozen=state.frozen;auto& patched=state.patched;auto& incoming=state.incoming;
    auto& raw=state.raw;auto& totals=state.totals;auto& cuts=state.cuts;
    auto& patch_index=state.patch_index;auto& path=state.path;auto& residual=state.residual;
    auto& frozen_cache=state.frozen_cache;auto& frozen_outside_cache=state.frozen_outside_cache;
    auto& frozen_small_cache=state.frozen_small_cache;auto& frozen_outside_small=state.frozen_outside_small;
    const auto n=whole.nodes.size(),width=report.max_tile_classes;
    if(!limits.cut_batch||limits.cut_batch>64||source_index.size()!=n||subtree.size()!=n)
      return fail(work.err,errc::invalid_graph,0,"RS SPR reuse inputs are invalid");
    for(uint64_t source_id=0;source_id<n;++source_id){
      if(!work.take())return false;
      const auto local=source_index[size_t(source_id)];
      if(local&&local<n&&n-subtree[size_t(local)]-2)
        if(!count(report.reuse_positive_cuts,1,work.err))return false;
    }
    if(!report.reuse_positive_cuts){
      if(report.moves)return fail(work.err,errc::invalid_graph,0,"RS SPR zero-target admission disagrees");
      if(!work.take(report.cuts)||!count(report.cuts_started,report.cuts,work.err)||
         !count(report.cuts_completed,report.cuts,work.err))return false;
      state.next=n;if(!work.take(0))return false;
      state.complete=true;return true;
    }
    const auto capacity=report.reuse_positive_cuts<limits.cut_batch?report.reuse_positive_cuts:limits.cut_batch;
    state.capacity=capacity;auto& cells=state.cells;uint64_t scalars{};
    if(!checked_mul(n,width,cells)||!checked_mul(n,capacity,scalars)||cells>__SIZE_MAX__||scalars>__SIZE_MAX__||n>__SIZE_MAX__)
      return fail(work.err,errc::overflow,0,"RS SPR reuse buffer span overflows");
    report.reuse_batch_capacity=capacity;report.reuse_scalar_cells=scalars;
    const auto memory_begin=memory.scratch_current();
    uint64_t frozen_charge{};
    const bool allocated=[&]() noexcept {
      const auto table_begin=memory.scratch_current();
      const bool table=totals.resize(size_t(scalars),work.err);
      report.reuse_scalar_bytes=memory.scratch_current()-table_begin;
      if(!table)return false;
      const auto frozen_begin=memory.current();
      if(!frozen.resize(size_t(cells),work.err))return false;
      frozen_charge=memory.current()-frozen_begin;
      if(!patched.resize(size_t(cells),work.err)||!incoming.resize(size_t(cells),work.err)||
         !raw.resize(size_t(width),work.err)||!cuts.resize(size_t(capacity),work.err)||!patch_index.resize(n,work.err)||
         !path.resize(n,work.err)||!residual.nodes.resize(n,work.err)||!residual.children.resize(n-1,work.err))return false;
      path.clear();residual.nodes.clear();residual.children.clear();return true;
    }();
    report.reuse_buffer_bytes=memory.scratch_current()-memory_begin;
    if(!allocated||!work.take(0))return false;
    if(report.reuse_positive_cuts>capacity&&width&&report.classes>width){
      uint64_t held_payload{};
      if(!checked_mul(cells,sizeof(message),held_payload)||frozen_charge<held_payload)
        return fail(work.err,errc::invalid_graph,0,"RS SPR frozen allocation charge is invalid");
      const auto header=frozen_charge-held_payload;
      const auto tiles=report.classes/width+uint64_t(report.classes%width!=0);
      uint64_t cache_cells{},cache_payload{},cache_charge{};
      // Unit-cost inside minima are bounded by the tree's node count.
      // Keep compact admission explicit while scratch stays full-width.
      const bool narrow_inside=n<=(__UINT16_MAX__>>4);
      const uint64_t cache_word_bytes=narrow_inside?sizeof(ogi::uint16_t):sizeof(uint64_t);
      const bool representable=n<=(none>>4)&&checked_mul(cells,tiles,cache_cells)&&
        checked_mul(cache_cells,cache_word_bytes,cache_payload)&&checked_add(cache_payload,header,cache_charge)&&
        cache_cells<=__SIZE_MAX__&&cache_charge<=__SIZE_MAX__;
      // Decide only after every held buffer and its stop gate. A nonfitting
      // cache leaves the bounded tiled consumer live; admitted failure does
      // not retry that consumer or replenish its work allowance.
      if(representable&&cache_charge<=memory.limit()-memory.current()){
        const auto cache_begin=memory.current();
        if(!(narrow_inside?frozen_small_cache.reserve(size_t(cache_cells),work.err):
             frozen_cache.reserve(size_t(cache_cells),work.err)))return false;
        report.frozen_cache_bytes=memory.current()-cache_begin;
        report.reuse_buffer_bytes=memory.scratch_current()-memory_begin;
        for(uint64_t i=0;i<cache_cells;++i){
          if(!work.take()||!(narrow_inside?frozen_small_cache.push(ogi::uint16_t{},work.err):
               frozen_cache.push(uint64_t{},work.err))||
             !count(report.frozen_cache_init_work,1,work.err))return false;
        }
        // The second cache is optional only before admission. A failed
        // admitted allocation or preparation never retries the old path.
        uint64_t outside_payload{},outside_charge{};
        // A valid unit-cost tree outside minimum is at most its node count.
        // Choose once before admission; narrow failure never retries wide.
        const bool narrow_outside=n<=(__UINT16_MAX__>>4);
        const uint64_t outside_word_bytes=narrow_outside?sizeof(ogi::uint16_t):sizeof(uint64_t);
        const bool outside_representable=n<=(none>>4)&&
          checked_mul(cache_cells,outside_word_bytes,outside_payload)&&
          checked_add(outside_payload,header,outside_charge)&&outside_charge<=__SIZE_MAX__;
        if(outside_representable&&outside_charge<=memory.limit()-memory.current()){
          const auto outside_begin=memory.current();
          if(!(narrow_outside?frozen_outside_small.reserve(size_t(cache_cells),work.err):
               frozen_outside_cache.reserve(size_t(cache_cells),work.err)))return false;
          report.frozen_outside_cache_bytes=memory.current()-outside_begin;
          report.frozen_outside_cache_word_bytes=outside_word_bytes;
          report.reuse_buffer_bytes=memory.scratch_current()-memory_begin;
          for(uint64_t i=0;i<cache_cells;++i){
            if(!work.take()||!(narrow_outside?frozen_outside_small.push(ogi::uint16_t{},work.err):
                 frozen_outside_cache.push(uint64_t{},work.err))||
               !count(report.frozen_outside_cache_init_work,1,work.err))return false;
          }
        }
      }
    }
    return true;
  }();
  state.prepared=ready;state.failed=!ready;
  if(!count(report.reuse_work,report.work-begin,work.err)){state.failed=true;return false;}
  return ready;
}
bool reuse_advance(reuse_state& state,const rs_fold& source,const fixed_tree& whole,
    const buffer<uint64_t>& source_index,const buffer<uint64_t>& subtree,const rs_spr_limits&,
    memory_budget& memory,meter& work,rs_spr_metrics& report,sweep_rank& rank,uint64_t max_batches,rs_spr_execution_detail::context* execution) noexcept {
  if(!state.prepared||state.failed)return fail(work.err,errc::invalid_graph,0,"RS SPR reuse cursor is not resumable");
  if(state.complete||!max_batches)return true;
  const auto begin=report.work;
  const bool advanced=[&]() noexcept {
    const auto n=whole.nodes.size(),width=report.max_tile_classes,capacity=state.capacity,cells=state.cells;
    auto& next=state.next;
    auto& frozen=state.frozen;auto& patched=state.patched;auto& incoming=state.incoming;
    auto& raw=state.raw;auto& totals=state.totals;auto& cuts=state.cuts;
    auto& patch_index=state.patch_index;auto& path=state.path;auto& residual=state.residual;
    auto& frozen_cache=state.frozen_cache;auto& frozen_outside_cache=state.frozen_outside_cache;
    auto& frozen_small_cache=state.frozen_small_cache;auto& frozen_outside_small=state.frozen_outside_small;
    uint64_t batches{};
    while(next<n&&batches<max_batches){
      if(!work.take())return false;
      uint64_t used{};
      while(next<n&&used<capacity){
        if(!work.take())return false;
        const auto source_id=next++,local=source_index[size_t(source_id)];
        if(!local||local==none)continue;
        if(!count(report.cuts_started,1,work.err))return false;
        if(n-subtree[size_t(local)]-2==0){
          if(!count(report.cuts_completed,1,work.err))return false;
          continue;
        }
        cuts[size_t(used++)]=source_id;
        if(!copied(sizeof(uint64_t),memory,report,work.err))return false;
      }
      if(!used)break;
      if(!count(report.reuse_batches,1,work.err))return false;
      for(uint64_t i=0;i<used*n;++i){if(!work.take())return false;totals[size_t(i)]=none;}
      uint64_t bridge{};
      for(uint64_t first=0;first<report.classes;){
        if(!work.take())return false;
        const auto remaining=report.classes-first,columns=remaining<width?remaining:width;
        ogi::span<message> frozen_tile{frozen.data(),size_t(cells)};
        ogi::span<ogi::uint16_t> cached_small_tile{};ogi::span<uint64_t> cached_tile{};
        ogi::span<const uint64_t> active_frozen_words{};
        ogi::span<const ogi::uint16_t> active_frozen_small{};
        if(!frozen_small_cache.empty()||!frozen_cache.empty()){
          uint64_t offset{};
          if(!checked_mul(first/width,cells,offset)||
               !(frozen_small_cache.empty()?slice_cache_tile(frozen_cache,offset,cells,cached_tile):
                 slice_cache_tile(frozen_small_cache,offset,cells,cached_small_tile)))
            return fail(work.err,errc::invalid_graph,first,"RS SPR frozen cache tile span is invalid");
        }
        if(report.frozen_cache_ready){
          if(!count(report.frozen_cache_hits,1,work.err))return false;
          if(!work.take(0))return false;
          // Checked/trusted row reads use this immutable tile directly. The
          // full scratch still belongs to cold construction, never hot reads.
          active_frozen_words={cached_tile.data,cached_tile.count};
          active_frozen_small={cached_small_tile.data,cached_small_tile.count};
        }else{
          if(!count(report.frozen_tiles,1,work.err))return false;
          const auto before=report.inside_node_class_cells;
          const bool frozen_ready=rs_context_detail::inside_tile(source,source.observations(),whole,first,columns,width,
            frozen_tile,raw,work,report.inside_node_class_cells);
          if(!count(report.frozen_node_class_cells,report.inside_node_class_cells-before,work.err))return false;
          if(!frozen_ready)return false;
          if(cached_small_tile.count||cached_tile.count){
            for(uint64_t id=0;id<n;++id)for(uint64_t col=0;col<columns;++col){
              if(!work.take()||!count(report.frozen_cache_encode_work,1,work.err))return false;
              const auto cell=size_t(id*width+col);
              const bool encoded=cached_small_tile.count?
                encode_cached_response16(frozen_tile.data[cell],cached_small_tile.data[cell],work.err,id,
                  "RS SPR cached inside response is invalid","RS SPR cached inside minimum cannot be encoded"):
                encode_cached_response(frozen_tile.data[cell],cached_tile.data[cell],work.err,id,
                  "RS SPR cached inside response is invalid","RS SPR cached inside minimum cannot be encoded");
              if(!encoded)return false;
            }
            if(!work.take(0))return false;
            if(first+columns==report.classes)report.frozen_cache_ready=true;
          }
        }
        outside_tile_view frozen_outside_tile{};
        if(!frozen_outside_small.empty()||!frozen_outside_cache.empty()){
          ogi::span<ogi::uint16_t> outside_small_tile{};ogi::span<uint64_t> outside_tile{};
          uint64_t offset{};
          if(!checked_mul(first/width,cells,offset)||
               !(frozen_outside_small.empty()?slice_cache_tile(frozen_outside_cache,offset,cells,outside_tile):
                 slice_cache_tile(frozen_outside_small,offset,cells,outside_small_tile)))
            return fail(work.err,errc::invalid_graph,first,"RS SPR frozen outside cache tile span is invalid");
          if(!report.frozen_outside_cache_ready){
            // Patch indices can describe the previous cut. This reader is
            // frozen-only, and receives no baseline from which to reuse.
            responses original{whole,source_index,patch_index,{frozen_tile.data,frozen_tile.count},
              patched,width,columns,0,work,report,true};
            if(!incoming_tile(whole,source.observations(),first,
                 {incoming.data(),incoming.size()},original,work,report))return false;
            // Incoming scratch is dead before cut replay. Keep the baseline
            // kernel full-width, then meter every actual packed result store.
            for(uint64_t id=0;id<n;++id)for(uint64_t col=0;col<columns;++col){
              if(!work.take()||!count(report.frozen_outside_cache_encode_work,1,work.err))return false;
              const auto cell=size_t(id*width+col);
              const bool encoded=outside_small_tile.count?
                encode_cached_response16(incoming[cell],outside_small_tile.data[cell],work.err,id,
                  "RS SPR cached outside response is invalid","RS SPR cached outside minimum cannot be encoded"):
                encode_cached_response(incoming[cell],outside_tile.data[cell],work.err,id,
                  "RS SPR cached outside response is invalid","RS SPR cached outside minimum cannot be encoded");
              if(!encoded)return false;
            }
            if(!work.take(0))return false;
            if(first+columns==report.classes)report.frozen_outside_cache_ready=true;
          }
          // Publication follows the whole baseline and packed tile's final
          // stop gates, not any admitted build/encode prefix or allocation.
          frozen_outside_tile={{outside_small_tile.data,outside_small_tile.count},{outside_tile.data,outside_tile.count}};
        }
        // Selected-inside raw costs are dead after frozen_tile is ready.
        // Reuse one lane for immutable weights, checked lazily at first use.
        uint64_t checked_weight_columns{};
        for(uint64_t b=0;b<used;++b){
          if(!work.take()||!count(report.tiles,1,work.err)||!count(report.reuse_plan_replays,1,work.err))return false;
          const auto local=source_index[size_t(cuts[size_t(b)])],parent=whole.nodes[size_t(local)].parent;
          const auto& p=whole.nodes[size_t(parent)];
          const auto left=whole.children[size_t(p.children_begin)],right=whole.children[size_t(p.children_begin+1)];
          const auto sibling=left==local?right:left;
          // Only a singleton batch retains its plan across tiles. Numerical
          // kernels below read these structures without changing them;
          // reuse_plan_replays still counts every cut/tile use of the plan.
          if(used!=1||!first){
            residual.nodes.clear();residual.children.clear();path.clear();
            const auto plan_begin=report.work;
            const bool planned=[&]() noexcept {
              if(!prepare_residual(whole,local,residual,bridge,work))return false;
              for(auto& value:patch_index){if(!work.take())return false;value=none;}
              auto ancestor=whole.nodes[size_t(parent)].parent;
              while(ancestor!=none){
                if(!work.take())return false;
                if(ancestor>=n||path.size()>=n)return fail(work.err,errc::invalid_graph,ancestor,"RS SPR ancestor path is invalid");
                patch_index[size_t(whole.nodes[size_t(ancestor)].source)]=path.size();
                if(!path.push(ancestor,work.err)||!copied(sizeof(uint64_t),memory,report,work.err))return false;
                ancestor=whole.nodes[size_t(ancestor)].parent;
              }
              return work.take(0);
            }();
            if(!count(report.reuse_plan_work,report.work-plan_begin,work.err))return false;
            uint64_t node_bytes{},child_bytes{},bytes{};
            if(!checked_mul(residual.nodes.size(),sizeof(rs_context_detail::fixed_node),node_bytes)||
               !checked_mul(residual.children.size(),sizeof(uint64_t),child_bytes)||!checked_add(node_bytes,child_bytes,bytes))
              return fail(work.err,errc::overflow,0,"RS SPR residual copy span overflows");
            if(!copied(bytes,memory,report,work.err))return false;
            if(!planned)return false;
          }
          const rs_spr_execution_detail::cut_plan plan{source,whole,source_index,patch_index,path,residual,
            {frozen_tile.data,frozen_tile.count},active_frozen_words,frozen_outside_tile.wide,
            active_frozen_small,frozen_outside_tile.narrow,cuts[size_t(b)],parent,sibling,bridge,first,width};
          if(!execute_tile(execution,plan,columns,patched,incoming,raw,totals,b*n,checked_weight_columns,work,report))return false;
          if(!work.take(0))return false;
          if(first+columns>report.classes_completed)report.classes_completed=first+columns;
        }
        first+=columns;
      }
      for(uint64_t b=0;b<used;++b){
        const auto cut=cuts[size_t(b)],local=source_index[size_t(cut)];
        for(uint64_t target=0;target<n;++target){
          if(!work.take())return false;
          if(totals[size_t(b*n+target)]<rank.score)rank={totals[size_t(b*n+target)],cut,target};
        }
        if(!work.take(0)||!count(report.moves_scored,n-subtree[size_t(local)]-2,work.err)||
           !count(report.cuts_completed,1,work.err))return false;
      }
      ++batches;++state.completed_batches;
    }
    if(next<n)return true;
    if(report.cuts_completed!=report.cuts||report.moves_scored!=report.moves)
      return fail(work.err,errc::invalid_graph,0,"RS SPR reused sweep coverage disagrees");
    if(!work.take(0))return false;
    state.complete=true;return true;
  }();
  if(!advanced)state.failed=true;
  if(!count(report.reuse_work,report.work-begin,work.err)){state.failed=true;return false;}
  return advanced;
}
bool reuse_search(const rs_fold& source,const fixed_tree& whole,const buffer<uint64_t>& source_index,
    const buffer<uint64_t>& subtree,const rs_spr_limits& limits,memory_budget& memory,meter& work,
    rs_spr_metrics& report,sweep_rank& rank) noexcept {
  reuse_state state{memory};
  return reuse_prepare(state,whole,source_index,subtree,limits,memory,work,report)&&
    reuse_advance(state,source,whole,source_index,subtree,limits,memory,work,report,rank,none);
}
} // namespace ogi_phylo::rs_spr_detail

namespace ogi_phylo::rs_spr_execution_detail {
void lane::run() noexcept {
  status=lane_status::running;report={};problem={};bool cancelled{};
  rs_context_limits limits{.work={limit}};
  rs_context_detail::meter work{limits,report.work,cancelled,problem};
  const bool completed=[&]() noexcept {
    if(!plan||!count||count>stride||offset>plan->width||count>plan->width-offset||
       totals.size()!=plan->whole.nodes.size())
      return fail(problem,errc::invalid_graph,0,"RS SPR lane column lease is invalid");
    for(auto& total:totals){if(!work.take())return false;total={};}
    uint64_t checked_weight_columns{};
    return rs_spr_detail::numeric_tile(*plan,offset,count,stride,patched,incoming,raw,
      {nullptr,totals.data(),0},true,checked_weight_columns,work,report)&&work.take(0);
  }();
  status=completed?lane_status::succeeded:lane_status::failed;
}
void job::run() noexcept {
  const auto running=ogi::atomic_fetch_add(active,uint64_t{1},ogi::memory_order::relaxed)+1;
  auto largest=ogi::atomic_load(peak,ogi::memory_order::relaxed);
  while(largest<running&&!ogi::atomic_compare_exchange_weak(peak,&largest,running,
      ogi::memory_order::relaxed,ogi::memory_order::relaxed)){}
  input->run();
  (void)ogi::atomic_fetch_sub(active,uint64_t{1},ogi::memory_order::relaxed);
}
void* context::acquire(void* opaque,size_t bytes) noexcept {
  auto& owner=*static_cast<context*>(opaque);
  return owner.query.allocate(bytes,owner.allocation_error,true);
}
void context::release(void* opaque,void* allocation) noexcept {
  static_cast<context*>(opaque)->query.deallocate(allocation);
}
context::~context(){retire();}
void context::retire() noexcept {
  lanes.reset();
  jobs=buffer<job>{query,true};nodes=width=owned_bytes=0;
}
}
