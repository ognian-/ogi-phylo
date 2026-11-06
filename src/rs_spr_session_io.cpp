#include "rs_spr_session_internal.hpp"
#include "rs_spr_descent_session_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/binary_cursor.hpp>
#include <ogi/fnv1a.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint8_t magic[8]{'L','3','S','P','R','S','T',0};
constexpr uint8_t ending[8]{'L','3','S','P','E','N','D',0};
using metric_member=uint64_t rs_spr_metrics::*;
// Explicit version1 order, independent of padding, ABI and future members.
constexpr metric_member fields[]{
  &rs_spr_metrics::nodes,&rs_spr_metrics::classes,&rs_spr_metrics::sites,&rs_spr_metrics::logical_leaves,
  &rs_spr_metrics::cuts,&rs_spr_metrics::moves,&rs_spr_metrics::cuts_started,&rs_spr_metrics::cuts_completed,
  &rs_spr_metrics::moves_scored,&rs_spr_metrics::classes_completed,&rs_spr_metrics::tiles,&rs_spr_metrics::max_tile_classes,
  &rs_spr_metrics::inside_node_class_cells,&rs_spr_metrics::outside_node_class_cells,&rs_spr_metrics::target_class_cells,
  &rs_spr_metrics::reuse_batch_capacity,&rs_spr_metrics::reuse_batches,&rs_spr_metrics::reuse_positive_cuts,
  &rs_spr_metrics::reuse_scalar_cells,&rs_spr_metrics::reuse_scalar_bytes,&rs_spr_metrics::reuse_buffer_bytes,
  &rs_spr_metrics::frozen_tiles,&rs_spr_metrics::frozen_node_class_cells,&rs_spr_metrics::patched_node_class_cells,
  &rs_spr_metrics::reused_message_reads,&rs_spr_metrics::patched_message_reads,&rs_spr_metrics::frozen_cache_bytes,
  &rs_spr_metrics::frozen_cache_hits,&rs_spr_metrics::frozen_cache_init_work,&rs_spr_metrics::frozen_cache_encode_work,
  &rs_spr_metrics::frozen_outside_cache_bytes,&rs_spr_metrics::frozen_outside_cache_init_work,
  &rs_spr_metrics::frozen_outside_cache_encode_work,&rs_spr_metrics::frozen_outside_cache_word_bytes,
  &rs_spr_metrics::frozen_outside_node_class_cells,&rs_spr_metrics::frozen_outside_reuse_cells,
  &rs_spr_metrics::reuse_plan_replays,&rs_spr_metrics::reuse_plan_work,&rs_spr_metrics::reuse_patch_work,
  &rs_spr_metrics::reuse_copy_bytes,&rs_spr_metrics::reuse_work,&rs_spr_metrics::work,&rs_spr_metrics::prepare_work,
  &rs_spr_metrics::search_work,&rs_spr_metrics::seed_work,&rs_spr_metrics::seed_score,&rs_spr_metrics::seed_ua_score,
  &rs_spr_metrics::selected_cut,&rs_spr_metrics::selected_target,&rs_spr_metrics::winner_attempts,
  &rs_spr_metrics::winner_verified,&rs_spr_metrics::winner_work,&rs_spr_metrics::winner_score_work,
  &rs_spr_metrics::winner_materialized_nodes,&rs_spr_metrics::winner_topology_copy_bytes,
  &rs_spr_metrics::materialized_nodes,&rs_spr_metrics::materialized_clade_members,&rs_spr_metrics::topology_copy_bytes,
  &rs_spr_metrics::score,&rs_spr_metrics::ua_score
};
static_assert(sizeof fields/sizeof *fields==60);
struct persistence_meter {
  const rs_spr_persistence_limits& limits;rs_spr_persistence_metrics& report;error& err;
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    if(limits.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS SPR persistence cancelled");
    }
    if(report.work>limits.work.max_work||amount>limits.work.max_work-report.work)
      return fail(err,errc::resource_limit,report.work,"RS SPR persistence work limit reached");
    report.work+=amount;phase+=amount;return true;
  }
};
// Plain framed archives never use the general input codec/spool path. The
// caller keeps this regular file unchanged for the synchronous mapped read.
struct archive_input {
  ogi::io::owned_readonly_file file{};
  bool finish(error& err) noexcept {
    if(!file.finish())return true;
    return fail(err,errc::io,0,file.error_operation()==ogi::io::owned_readonly_file_operation::unmap?
                "cannot unmap RS SPR archive":"cannot close RS SPR archive");
  }
  bool open(const char* path,persistence_meter& meter) noexcept {
    if(file.open_readonly(path,true))return fail(meter.err,errc::io,0,"cannot open RS SPR archive");
    ogi::io::readonly_file_status status{};
    if(file.inspect(status))return fail(meter.err,errc::io,0,"cannot inspect RS SPR archive");
    if(!status.regular||status.negative_size)
      return fail(meter.err,errc::malformed,0,"RS SPR restore needs a regular plain archive");
    meter.report.bytes=status.bytes;
    if(status.bytes>meter.limits.max_bytes||status.bytes>__SIZE_MAX__)
      return fail(meter.err,errc::resource_limit,status.bytes,"RS SPR archive byte limit reached");
    if(status.bytes<40)return fail(meter.err,errc::malformed,0,"RS SPR archive is truncated");
    const auto size=size_t(status.bytes);
    if(file.map_readonly(size))return fail(meter.err,errc::io,0,"cannot map RS SPR archive");
    meter.report.mapped_bytes=size;return true;
  }
};
struct wire {
  persistence_meter& meter;bool reading{};ogi::io::binary_cursor transport;
  static bool write(void* context,ogi::span<const ogi::uint8_t> bytes) noexcept {
    return static_cast<native_detail::writer*>(context)->raw({bytes.data,size_t(bytes.count)});
  }
  wire(persistence_meter& work,native_detail::writer* output) noexcept
    :meter{work},transport{ogi::io::binary_cursor_mode::write,work.limits.max_bytes,{output,write}}{}
  wire(persistence_meter& work,byte_view input) noexcept
    :meter{work},reading{true},transport{{input.data,input.size,input.offset},work.limits.max_bytes}{}
  uint64_t at() const noexcept {return transport.position();}
  uint64_t remaining() const noexcept {return transport.remaining();}
  bool checked(ogi::io::binary_cursor_error result) noexcept {
    using problem=ogi::io::binary_cursor_error;
    if(result==problem::none)return true;
    if(result==problem::sink)return false; // The existing writer owns its precise error.
    if(result==problem::limit)return fail(meter.err,errc::resource_limit,at(),"RS SPR archive byte limit reached");
    if(result==problem::truncated)return fail(meter.err,errc::malformed,at(),"RS SPR archive is truncated");
    return fail(meter.err,errc::invalid_graph,at(),"RS SPR archive bytes are unavailable");
  }
  bool raw(byte_view& bytes) noexcept {
    if(!checked(transport.preflight(bytes.size))||!meter.take(bytes.size,meter.report.io_work))return false;
    ogi::io::binary_slice value{bytes.data,bytes.size,bytes.offset};
    if(!checked(transport.raw(value)))return false;
    if(reading)bytes={value.data,value.size,value.offset};else meter.report.bytes=at();
    return true;
  }
  bool integer(uint64_t& value) noexcept {
    if(!checked(transport.preflight(8))||!meter.take(8,meter.report.io_work)||!checked(transport.fixed64(value)))return false;
    if(!reading)meter.report.bytes=at();
    return true;
  }
  bool small_integer(ogi::uint16_t& value) noexcept {
    if(!checked(transport.preflight(2))||!meter.take(2,meter.report.io_work)||!checked(transport.fixed16(value)))return false;
    if(!reading)meter.report.bytes=at();
    return true;
  }
  bool same(uint64_t expected,uint64_t& phase) noexcept {
    uint64_t value=expected;if(!integer(value)||!meter.take(1,phase))return false;
    return value==expected||fail(meter.err,errc::malformed,at()-8,"RS SPR archive field differs from its exact carrier or version");
  }
  bool exact(byte_view expected,uint64_t& phase) noexcept {
    byte_view actual=expected;if(!raw(actual)||!meter.take(expected.size,phase))return false;
    return !expected.size||!memcmp(actual.data,expected.data,expected.size)||
      fail(meter.err,errc::malformed,at()-expected.size,"RS SPR archive carrier bytes differ");
  }
  bool named(byte_view expected) noexcept {
    if(expected.size>meter.limits.max_record_bytes)
      return fail(meter.err,errc::resource_limit,at(),"RS SPR archive name/reference record limit reached");
    return same(expected.size,meter.report.identity_work)&&exact(expected,meter.report.identity_work);
  }
  bool tag(uint64_t value) noexcept {return same(value,meter.report.structure_work);}
};
bool carrier_identity(wire& codec,const rs_fold& source) noexcept {
  auto& work=codec.meter.report.identity_work;const auto& observations=source.observations();
  if(!codec.tag(4)||!codec.same(source.node_count(),work)||!codec.same(observations.leaf_count(),work)||
     !codec.same(observations.site_count(),work)||!codec.same(observations.class_count(),work)||
     !codec.named(observations.reference_identity()))return false;
  for(uint64_t leaf=0;leaf<observations.leaf_count();++leaf)if(!codec.named(source.name(leaf)))return false;
  for(uint64_t c=0;c<observations.class_count();++c){
    const auto* cls=observations.class_info(c);
    if(!cls||!cls->weight||cls->reference>3||!cls->representative_site||cls->representative_site>observations.site_count())
      return fail(codec.meter.err,errc::invalid_graph,c,"RS SPR carrier class is invalid");
    if(!codec.same(cls->representative_site,work)||!codec.same(cls->weight,work)||!codec.same(cls->reference,work))return false;
    for(uint64_t leaf=0;leaf<observations.leaf_count();++leaf){
      uint8_t mask{};
      if(!codec.meter.take(1,work)||!source.mask(leaf,cls->representative_site,mask,codec.meter.err))return false;
      if(!mask||mask>15)return fail(codec.meter.err,errc::invalid_graph,leaf,"RS SPR carrier mask is invalid");
      if(!codec.exact({&mask,1},work))return false;
    }
  }
  for(uint64_t site=1;site<=observations.site_count();++site){
    const auto cls=observations.site_class(site);
    if(cls>=observations.class_count())return fail(codec.meter.err,errc::invalid_graph,site,"RS SPR carrier site class is invalid");
    if(!codec.same(cls,work))return false;
  }
  return true;
}
bool tree_identity(wire& codec,const rs_context_detail::fixed_tree& tree) noexcept {
  auto& work=codec.meter.report.structure_work;
  if(!codec.tag(5)||!codec.same(tree.nodes.size(),work))return false;
  for(const auto& node:tree.nodes){
    if(!codec.same(node.source,work)||!codec.same(node.parent,work)||!codec.same(node.logical_leaf,work)||
       !codec.same(node.children_begin,work)||!codec.same(node.child_count,work)||!codec.same(node.selected?1:0,work))return false;
  }
  if(!codec.same(tree.children.size(),work))return false;
  for(auto value:tree.children)if(!codec.same(value,work))return false;
  if(!codec.same(tree.members.size(),work))return false;
  for(auto value:tree.members)if(!codec.same(value,work))return false;
  return true;
}
bool rebuild_tree(const rs_fold& source,rs_context_detail::fixed_tree& tree,buffer<uint64_t>& index,
    buffer<uint64_t>& subtree,persistence_meter& meter) noexcept {
  const rs_context_limits limits{.work=meter.limits.work,.cancellation=meter.limits.cancellation};
  rs_context_detail::meter work{limits,meter.report.work,meter.report.cancelled,meter.err};
  const auto before=meter.report.work;
  const bool prepared=rs_context_detail::prepare_tree(source,source.root(),source.root(),tree,work);
  meter.report.rebuild_work+=meter.report.work-before;if(!prepared)return false;
  const auto n=source.node_count();
  if(n>__SIZE_MAX__||tree.nodes.size()!=n)
    return fail(meter.err,errc::invalid_graph,0,"RS SPR restore carrier has unreachable forms or an invalid size");
  if(!index.resize(size_t(n),meter.err)||!subtree.resize(size_t(n),meter.err))return false;
  for(auto& value:index){if(!meter.take(1,meter.report.rebuild_work))return false;value=none;}
  for(size_t id=tree.nodes.size();id-- >0;){
    if(!meter.take(1,meter.report.rebuild_work))return false;
    const auto& node=tree.nodes[id];
    if(node.source>=n||index[size_t(node.source)]!=none||
       (node.logical_leaf==none&&node.child_count!=2)||
       node.children_begin>tree.children.size()||node.child_count>tree.children.size()-node.children_begin)
      return fail(meter.err,errc::invalid_graph,id,"RS SPR restore carrier is not a fixed binary tree");
    index[size_t(node.source)]=id;uint64_t count=1;
    for(uint64_t c=0;c<node.child_count;++c){
      if(!meter.take(1,meter.report.rebuild_work))return false;
      const auto child=tree.children[size_t(node.children_begin+c)];
      if(child<=id||child>=n||!checked_add(count,subtree[size_t(child)],count))
        return fail(meter.err,errc::invalid_graph,id,"RS SPR restore carrier subtree is invalid");
    }
    subtree[id]=count;
  }
  return true;
}
bool boundary(const rs_fold& source,const rs_spr_limits& limits,const rs_spr_session_metrics& progress,
    const rs_context_detail::fixed_tree& tree,const buffer<uint64_t>& index,const buffer<uint64_t>& subtree,
    const rs_spr_detail::reuse_state& engine,const rs_spr_detail::sweep_rank& rank,uint64_t search_begin,
    persistence_meter& meter) noexcept {
  const auto& r=progress.sweep;const uint64_t n=tree.nodes.size(),classes=source.observations().class_count();
  if(!meter.take(1,meter.report.structure_work))return false;
  if(progress.phase!=rs_spr_session_phase::paused||progress.stop!=rs_spr_session_stop::none||
     progress.stop_error.code!=errc::none||progress.stop_error.offset||progress.neighborhood_complete||
     progress.retained||progress.retained_is_seed||progress.retained_score||progress.retained_ua_score||
     !progress.completed_batches||!progress.advances||progress.advances>progress.completed_batches||
     !engine.prepared||engine.failed||engine.complete||
     engine.next!=progress.next_source||engine.completed_batches!=progress.completed_batches||
     !engine.next||engine.next>=n||!limits.reuse_inside||!limits.cut_batch||limits.cut_batch>64||!limits.tile_classes||
     !n||n!=source.node_count()||index.size()!=n||subtree.size()!=n||r.nodes!=n||r.classes!=classes||
     r.sites!=source.observations().site_count()||r.logical_leaves!=source.observations().leaf_count()||
     classes>limits.max_classes||r.cuts>limits.max_cuts||r.moves>limits.max_moves||r.work>limits.work.max_work||
     r.status!=rs_status::incomplete||!r.prepared||!r.seed_verified||!r.reuse_enabled||
     r.completed||r.verified||r.improved||r.plateau||r.no_eligible||r.cancelled||
     r.selected_cut!=none||r.selected_target!=none||r.winner_attempts||r.winner_verified||r.winner_work||
     r.winner_score_work||r.winner_materialized_nodes||r.winner_topology_copy_bytes||r.materialized_nodes||
     r.materialized_clade_members||r.topology_copy_bytes||r.score||r.ua_score||r.verification.prepared||r.verification.completed)
    return fail(meter.err,errc::malformed,0,"RS SPR persistence needs an unfinished completed-batch boundary");
  uint64_t begin{},total{};
  if(!checked_add(r.prepare_work,r.seed_work,begin)||!checked_add(begin,1,begin)||begin!=search_begin||
     !checked_add(search_begin,r.search_work,total)||total!=r.work||r.search_work!=r.reuse_work||
     r.reuse_batches!=progress.completed_batches||r.classes_completed!=classes||r.seed_ua_score>r.seed_score)
    return fail(meter.err,errc::malformed,0,"RS SPR saved cumulative work is inconsistent");
  uint64_t cuts{},moves{},positive{},seen{},seen_moves{},seen_positive{};
  for(uint64_t source_id=0;source_id<n;++source_id){
    if(!meter.take(1,meter.report.structure_work))return false;
    const auto local=index[size_t(source_id)];
    if(local>=n)return fail(meter.err,errc::malformed,source_id,"RS SPR saved source index is invalid");
    if(!local)continue;
    if(subtree[size_t(local)]>n-2)return fail(meter.err,errc::malformed,source_id,"RS SPR saved cut size is invalid");
    const auto targets=n-subtree[size_t(local)]-2;
    if(!checked_add(cuts,1,cuts)||!checked_add(moves,targets,moves)||!checked_add(positive,targets!=0,positive))
      return fail(meter.err,errc::overflow,source_id,"RS SPR saved cut counters overflow");
    if(source_id<engine.next){
      ++seen;if(!checked_add(seen_moves,targets,seen_moves))
        return fail(meter.err,errc::overflow,source_id,"RS SPR saved prefix move counter overflows");
      if(targets)++seen_positive;
    }
  }
  uint64_t batches{},cells{},scalars{},target_cells{};
  const auto capacity=positive<limits.cut_batch?positive:limits.cut_batch;
  const auto width=classes<limits.tile_classes?classes:limits.tile_classes;
  if(!capacity||!checked_mul(progress.completed_batches,capacity,batches)||batches!=seen_positive||
     !checked_mul(n,width,cells)||!checked_mul(n,capacity,scalars)||!checked_mul(seen_moves,classes,target_cells)||
     cuts!=r.cuts||moves!=r.moves||positive!=r.reuse_positive_cuts||seen!=r.cuts_started||seen!=r.cuts_completed||
     seen_moves!=r.moves_scored||target_cells!=r.target_class_cells||engine.capacity!=capacity||
     capacity!=r.reuse_batch_capacity||engine.cells!=cells||scalars!=r.reuse_scalar_cells||width!=r.max_tile_classes)
    return fail(meter.err,errc::malformed,0,"RS SPR saved cursor coverage is inconsistent");
  uint64_t inside_cells{},actual{},padded{},cache_tiles=width?classes/width+uint64_t(classes%width!=0):0;
  if(!checked_add(r.frozen_node_class_cells,r.patched_node_class_cells,inside_cells)||inside_cells!=r.inside_node_class_cells||
     !checked_mul(n,classes,actual)||!checked_mul(cells,cache_tiles,padded)||
     ((r.frozen_cache_ready||r.frozen_outside_cache_ready)&&
       (positive<=capacity||!width||classes<=width))||
     (r.frozen_outside_cache_ready&&!r.frozen_cache_ready)||
     r.frozen_cache_init_work!=(r.frozen_cache_ready?padded:0)||
     r.frozen_cache_encode_work!=(r.frozen_cache_ready?actual:0)||
     r.frozen_outside_cache_init_work!=(r.frozen_outside_cache_ready?padded:0)||
     r.frozen_outside_cache_encode_work!=(r.frozen_outside_cache_ready?actual:0)||
     r.frozen_outside_node_class_cells!=(r.frozen_outside_cache_ready?actual:0)||
     r.frozen_outside_cache_word_bytes!=(r.frozen_outside_cache_ready?(n<=(__UINT16_MAX__>>4)?2u:8u):0))
    return fail(meter.err,errc::malformed,0,"RS SPR saved cache admission or preparation counters differ");
  if(rank.cut==none){
    if(rank.target!=none||rank.score!=r.seed_score)
      return fail(meter.err,errc::malformed,0,"RS SPR saved identity rank differs");
  }else{
    if(rank.cut>=engine.next||rank.target>=n||rank.score>=r.seed_score||!index[size_t(rank.cut)])
      return fail(meter.err,errc::malformed,0,"RS SPR saved strict rank is invalid");
    const auto cut=index[size_t(rank.cut)],target=index[size_t(rank.target)],parent=tree.nodes[size_t(cut)].parent;
    if(parent>=n||tree.nodes[size_t(parent)].child_count!=2)
      return fail(meter.err,errc::malformed,0,"RS SPR saved ranked parent is invalid");
    const auto& p=tree.nodes[size_t(parent)];const auto a=tree.children[size_t(p.children_begin)],b=tree.children[size_t(p.children_begin+1)];
    const auto sibling=a==cut?b:a;
    if((a!=cut&&b!=cut)||target==parent||target==sibling)
      return fail(meter.err,errc::malformed,0,"RS SPR saved ranked target is an identity or absent edge");
    for(auto at=target;at!=none;at=tree.nodes[size_t(at)].parent){
      if(!meter.take(1,meter.report.structure_work))return false;
      if(at>=n||at==cut)return fail(meter.err,errc::malformed,0,"RS SPR saved target lies in its cut");
    }
  }
  return true;
}
bool plane(wire& codec,uint64_t tag,uint64_t n,uint64_t classes,uint64_t tile,
    buffer<uint64_t>& wide,buffer<ogi::uint16_t>& small,uint64_t recorded_charge,bool ready,
    memory_budget* query) noexcept {
  if(!codec.tag(tag))return false;
  uint64_t width=small.empty()?(wide.empty()?0:8):2,count=small.empty()?wide.size():small.size();
  if(!codec.integer(width)||!codec.integer(count))return false;
  uint64_t cells{},tiles=tile?classes/tile+uint64_t(classes%tile!=0):0,expected{},payload{},charge{};
  const auto expected_width=n<=(__UINT16_MAX__>>4)?2u:8u;
  if(!checked_mul(n,tile,cells)||!checked_mul(cells,tiles,expected)||
     (width!=0&&width!=expected_width)||(!width&&count)||
     (width&&(count!=expected||!count||!ready||n>(none>>4)))||
     (!width&&(ready||recorded_charge))||
     (width&&(!checked_mul(count,width,payload)||!checked_add(payload,16,charge)||charge!=recorded_charge))||
     count>__SIZE_MAX__||payload>codec.meter.limits.max_bytes||
     (codec.reading&&payload>codec.remaining()))
    return fail(codec.meter.err,errc::malformed,codec.at(),"RS SPR saved cache geometry is invalid");
  if(codec.reading&&width){
    if(!query||!codec.meter.take(count,codec.meter.report.rebuild_work))return false;
    if(!(width==2?small.resize(size_t(count),codec.meter.err):wide.resize(size_t(count),codec.meter.err)))return false;
  }
  if(!codec.reading&&!wide.empty()&&!small.empty())
    return fail(codec.meter.err,errc::invalid_graph,codec.at(),"RS SPR saved cache has two active owners");
  for(uint64_t i=0;i<count;++i){
    if(!codec.meter.take(1,codec.meter.report.cache_work))return false;
    uint64_t value=codec.reading?0:width==2?small[size_t(i)]:wide[size_t(i)];
    if(width==2){
      auto narrow=ogi::uint16_t(value);if(!codec.small_integer(narrow))return false;
      if(codec.reading)value=narrow;
    }else if(!codec.integer(value))return false;
    const auto col=i%tile,block=i/cells;const bool actual=block*tile+col<classes;
    if((actual&&(!(value&15)||(value>>4)>n))||(!actual&&value))
      return fail(codec.meter.err,errc::malformed,i,"RS SPR saved cache cell or padding is invalid");
    if(codec.reading){
      if(width==2)small[size_t(i)]=ogi::uint16_t(value);else wide[size_t(i)]=value;
      query->note_copy(width);
    }
  }
  return true;
}
bool mandatory(rs_spr_detail::reuse_state& e,uint64_t n,uint64_t width,uint64_t capacity,
    memory_budget& query,persistence_meter& meter,uint64_t& base) noexcept {
  uint64_t cells{},scalars{};
  if(!checked_mul(n,width,cells)||!checked_mul(n,capacity,scalars)||n>__SIZE_MAX__||cells>__SIZE_MAX__||scalars>__SIZE_MAX__)
    return fail(meter.err,errc::overflow,0,"RS SPR restored scratch span overflows");
  base=query.scratch_current();
  if(!meter.take(scalars,meter.report.rebuild_work)||!e.totals.resize(size_t(scalars),meter.err)||
     !meter.take(cells,meter.report.rebuild_work)||!e.frozen.resize(size_t(cells),meter.err)||
     !meter.take(cells,meter.report.rebuild_work)||!e.patched.resize(size_t(cells),meter.err)||
     !meter.take(cells,meter.report.rebuild_work)||!e.incoming.resize(size_t(cells),meter.err)||
     !meter.take(width,meter.report.rebuild_work)||!e.raw.resize(size_t(width),meter.err)||
     !meter.take(capacity,meter.report.rebuild_work)||!e.cuts.resize(size_t(capacity),meter.err)||
     !meter.take(n,meter.report.rebuild_work)||!e.patch_index.resize(size_t(n),meter.err)||
     !meter.take(n,meter.report.rebuild_work)||!e.path.resize(size_t(n),meter.err)||
     !meter.take(n,meter.report.rebuild_work)||!e.residual.nodes.resize(size_t(n),meter.err)||
     !meter.take(n-1,meter.report.rebuild_work)||!e.residual.children.resize(size_t(n-1),meter.err))return false;
  e.path.clear();e.residual.nodes.clear();e.residual.children.clear();e.capacity=capacity;e.cells=cells;
  return true;
}
bool valid_path(const char* path,error& err) noexcept {
  return (path&&*path&&strcmp(path,"-"))||fail(err,errc::malformed,0,"RS SPR persistence needs a nonempty file path");
}
} // namespace

bool rs_spr_session::checkpoint(const char* path,memory_budget& io,rs_spr_persistence_limits limits,
    rs_spr_persistence_metrics& report,error& err) const noexcept {
  report={};report.attempted=true;
  if(!state_)return fail(err,errc::invalid_graph,0,"RS SPR session is unavailable");
  const auto& s=*state_;
  if(s.progress.phase!=rs_spr_session_phase::paused||!s.progress.completed_batches||!s.progress.advances||!s.engine||!s.source.usable())
    return fail(err,errc::invalid_graph,0,"RS SPR checkpoint needs an unfinished paused session");
  if(&io==memory_||&io==s.source.storage_->memory_||&io==s.source.storage_->observation_owner_->memory_)
    return fail(err,errc::invalid_graph,0,"RS SPR checkpoint needs a private IO budget");
  if(!valid_path(path,err))return false;
  persistence_meter meter{limits,report,err};report.session=s.progress;report.search_limits=s.limits;report.search_limits.cancellation={};
  report.saved_query_limit_bytes=s.query.limit();
  if(!s.engine||!boundary(s.source,s.limits,s.progress,s.whole,s.index,s.subtree,*s.engine,s.rank,s.search_begin,meter))return false;
  const auto copy_before=io.tracked_copy_bytes();native_save_metrics written{};
  const bool completed=[&]() noexcept {
    native_detail::owned_native_file file{io};
    struct temporary_observation {
      native_detail::owned_native_file& file;rs_spr_persistence_metrics& report;
      ~temporary_observation(){report.temporary_created=file.temporary_created();report.temporary_cleaned=file.temporary_cleaned();}
    } observed{file,report};
    native_detail::writer output{io,err,written};
    if(!meter.take(0,report.io_work)||!output.prepare()||!file.create(path,err)||!output.attach(file.release_descriptor()))return false;
    wire codec{meter,&output};byte_view signature{magic,8};if(!codec.raw(signature)||!codec.same(1,report.structure_work)||!codec.tag(1))return false;
    uint64_t config[]{s.query.limit(),s.limits.work.max_work,s.limits.max_classes,s.limits.tile_classes,s.limits.max_cuts,
      s.limits.max_moves,s.limits.cut_batch,s.source.root()};
    for(auto value:config)if(!codec.integer(value))return false;
    if(!codec.tag(2))return false;
    uint64_t progress[]{s.progress.advances,s.engine->next,s.engine->completed_batches,s.rank.score,s.rank.cut,s.rank.target,s.search_begin};
    for(auto value:progress)if(!codec.integer(value))return false;
    if(!codec.tag(3)||!codec.same(sizeof fields/sizeof *fields,report.structure_work))return false;
    for(auto member:fields){auto value=s.progress.sweep.*member;if(!codec.integer(value))return false;}
    uint64_t flags=7|uint64_t(s.progress.sweep.frozen_cache_ready)*8|uint64_t(s.progress.sweep.frozen_outside_cache_ready)*16;
    if(!codec.integer(flags)||!carrier_identity(codec,s.source)||!tree_identity(codec,s.whole))return false;
    // Read-only codec never writes these arrays when QUERY is null.
    auto& e=*s.engine;
    if(!plane(codec,6,s.whole.nodes.size(),s.progress.sweep.classes,s.progress.sweep.max_tile_classes,
         e.frozen_cache,e.frozen_small_cache,s.progress.sweep.frozen_cache_bytes,s.progress.sweep.frozen_cache_ready,nullptr)||
       !plane(codec,7,s.whole.nodes.size(),s.progress.sweep.classes,s.progress.sweep.max_tile_classes,
         e.frozen_outside_cache,e.frozen_outside_small,s.progress.sweep.frozen_outside_cache_bytes,s.progress.sweep.frozen_outside_cache_ready,nullptr))return false;
    ogi::io::binary_trailer trailer{};
    if(ogi::io::make_binary_trailer(codec.at(),codec.transport.hash(),{ending,8},trailer)!=ogi::io::binary_cursor_error::none)
      return fail(err,errc::invalid_graph,codec.at(),"RS SPR archive trailer could not encode");
    byte_view tail{trailer.bytes,sizeof trailer.bytes};
    if(!codec.raw(tail)||!output.finish()||!meter.take(0,report.io_work)||!file.publish_no_replace(err))return false;
    report.completed=report.published=true;return true;
  }();
  report.bytes=written.encoded_bytes;
  report.copy_bytes=io.tracked_copy_bytes()-copy_before;report.io_peak_bytes=io.peak();report.query_peak_bytes=s.query.peak();
  return completed;
}

bool rs_spr_session::restore(const rs_fold& source,const char* path,memory_budget& query,memory_budget& io,
    rs_spr_persistence_limits limits,rs_spr_persistence_metrics& report,error& err) noexcept {
  report={};report.attempted=true;
  if(state_)return fail(err,errc::invalid_graph,0,"RS SPR restore needs an empty session");
  if(!source.usable()||source.metrics().root_union)return fail(err,errc::unsupported,0,"RS SPR restore needs a ready fixed carrier");
  if(&io==&query||&io==source.storage_->memory_||&query==source.storage_->memory_||
     &io==source.storage_->observation_owner_->memory_||&query==source.storage_->observation_owner_->memory_)
    return fail(err,errc::invalid_graph,0,"RS SPR restore needs private distinct query and IO budgets");
  if(!valid_path(path,err))return false;
  persistence_meter meter{limits,report,err};state* staged{};
  const auto copy_before=io.tracked_copy_bytes(),query_copy_before=query.tracked_copy_bytes();
  const bool restored=[&]() noexcept {
    archive_input input{};
    if(!meter.take(0,report.io_work)||!input.open(path,meter))return false;
    const auto mapped=input.file.view();const byte_view bytes{mapped.data,mapped.count};
    const auto body=bytes.size-24;ogi::io::binary_frame frame{};
    if(!meter.take(24,report.io_work))return false;
    if(ogi::io::inspect_binary_trailer({bytes.data,bytes.size,bytes.offset},{ending,8},frame)!=ogi::io::binary_cursor_error::none)
      return fail(err,errc::malformed,body,"RS SPR archive trailer length or magic differs");
    uint64_t hash=ogi::fnv1a_init();
    for(size_t at=0;at<body;){
      const auto count=body-at<4096?body-at:size_t(4096);if(!meter.take(count,report.io_work))return false;
      hash=ogi::fnv1a_fold(hash,reinterpret_cast<const char*>(bytes.data+at),count);
      at+=count;
    }
    if(hash!=frame.expected_hash)return fail(err,errc::malformed,body,"RS SPR archive integrity check failed");
    report.integrity_checked=true;wire codec{meter,{frame.body.data,frame.body.size,frame.body.offset}};
    byte_view signature{magic,8};if(!codec.exact(signature,report.structure_work)||!codec.same(1,report.structure_work)||!codec.tag(1))return false;
    uint64_t config[8]{};for(auto& value:config)if(!codec.integer(value))return false;
    report.saved_query_limit_bytes=config[0];
    report.search_limits={.work={config[1]},.max_classes=config[2],.tile_classes=config[3],.max_cuts=config[4],.max_moves=config[5],
      .reuse_inside=true,.cut_batch=config[6]};
    if(config[0]!=query.limit()||!config[0])return fail(err,errc::resource_limit,config[0],"RS SPR restore query limit differs from the saved limit");
    if(!config[3]||!config[6]||config[6]>64||config[7]!=source.root())
      return fail(err,errc::malformed,0,"RS SPR archive frozen limits or carrier root are invalid");
    if(!codec.tag(2))return false;
    uint64_t progress[7]{};for(auto& value:progress)if(!codec.integer(value))return false;
    if(!codec.tag(3)||!codec.same(sizeof fields/sizeof *fields,report.structure_work))return false;
    rs_spr_session_metrics saved{};saved.phase=rs_spr_session_phase::paused;
    saved.advances=progress[0];saved.next_source=progress[1];saved.completed_batches=progress[2];
    saved.sweep.status=rs_status::incomplete;
    for(auto member:fields)if(!codec.integer(saved.sweep.*member))return false;
    uint64_t flags{};if(!codec.integer(flags))return false;
    if((flags&7)!=7||(flags&~uint64_t(31)))return fail(err,errc::malformed,codec.at(),"RS SPR archive flags are invalid");
    saved.sweep.prepared=saved.sweep.seed_verified=saved.sweep.reuse_enabled=true;
    saved.sweep.frozen_cache_ready=flags&8;saved.sweep.frozen_outside_cache_ready=flags&16;
    if(!carrier_identity(codec,source))return false;
    report.carrier_matched=true;
    auto* allocation=query.allocate(sizeof(state),err);if(!allocation)return false;
    staged=::new(allocation) state{query};auto& s=*staged;s.limits=report.search_limits;s.progress=saved;
    s.rank={progress[3],progress[4],progress[5]};s.search_begin=progress[6];
    if(!s.source.share_from(source,err)||!rebuild_tree(source,s.whole,s.index,s.subtree,meter)||!tree_identity(codec,s.whole))return false;
    auto* engine=query.allocate(sizeof(rs_spr_detail::reuse_state),err);if(!engine)return false;
    s.engine=::new(engine) rs_spr_detail::reuse_state{query};auto& e=*s.engine;
    e.next=progress[1];e.completed_batches=progress[2];e.prepared=true;
    e.capacity=saved.sweep.reuse_batch_capacity;
    if(!checked_mul(s.whole.nodes.size(),saved.sweep.max_tile_classes,e.cells))return fail(err,errc::overflow,0,"RS SPR restored cache span overflows");
    if(!boundary(source,s.limits,s.progress,s.whole,s.index,s.subtree,e,s.rank,s.search_begin,meter))return false;
    uint64_t base{};
    if(!mandatory(e,s.whole.nodes.size(),saved.sweep.max_tile_classes,e.capacity,query,meter,base)||
       !plane(codec,6,s.whole.nodes.size(),saved.sweep.classes,saved.sweep.max_tile_classes,
         e.frozen_cache,e.frozen_small_cache,saved.sweep.frozen_cache_bytes,saved.sweep.frozen_cache_ready,&query)||
       !plane(codec,7,s.whole.nodes.size(),saved.sweep.classes,saved.sweep.max_tile_classes,
         e.frozen_outside_cache,e.frozen_outside_small,saved.sweep.frozen_outside_cache_bytes,saved.sweep.frozen_outside_cache_ready,&query))return false;
    if(query.scratch_current()-base!=saved.sweep.reuse_buffer_bytes||codec.at()!=body)
      return fail(err,errc::malformed,codec.at(),"RS SPR archive scratch charge or exact extent differs");
    if(!meter.take(0,report.structure_work)||!input.finish(err))return false;
    report.bytes=bytes.size;return true;
  }();
  report.copy_bytes=query.tracked_copy_bytes()-query_copy_before+io.tracked_copy_bytes()-copy_before;
  report.io_peak_bytes=io.peak();report.query_peak_bytes=query.peak();
  if(!restored){if(staged){staged->~state();query.deallocate(staged);}return false;}
  state_=staged;memory_=&query;report.session=staged->progress;report.completed=report.restored=true;return true;
}
namespace {
constexpr uint8_t descent_magic[8]{'L','3','D','E','S','C','T',0};
constexpr uint8_t descent_ending[8]{'L','3','D','E','S','E','N',0};
using descent_member=uint64_t rs_spr_descent_metrics::*;
constexpr descent_member descent_fields[]{
  &rs_spr_descent_metrics::nodes,&rs_spr_descent_metrics::classes,&rs_spr_descent_metrics::sites,
  &rs_spr_descent_metrics::logical_leaves,&rs_spr_descent_metrics::work,&rs_spr_descent_metrics::prepare_work,
  &rs_spr_descent_metrics::seed_work,&rs_spr_descent_metrics::controller_work,&rs_spr_descent_metrics::sweep_work,
  &rs_spr_descent_metrics::sweeps_attempted,&rs_spr_descent_metrics::sweeps_completed,
  &rs_spr_descent_metrics::improvements,&rs_spr_descent_metrics::cuts_completed,&rs_spr_descent_metrics::moves_scored,
  &rs_spr_descent_metrics::target_class_cells,&rs_spr_descent_metrics::frozen_node_class_cells,
  &rs_spr_descent_metrics::patched_node_class_cells,&rs_spr_descent_metrics::reuse_plan_work,
  &rs_spr_descent_metrics::reuse_work,&rs_spr_descent_metrics::reuse_copy_bytes,
  &rs_spr_descent_metrics::seed_score,&rs_spr_descent_metrics::seed_ua_score,
  &rs_spr_descent_metrics::score,&rs_spr_descent_metrics::ua_score,&rs_spr_descent_metrics::retained_budget
};
using score_member=uint64_t rs_score_metrics::*;
constexpr score_member score_fields[]{
  &rs_score_metrics::nodes,&rs_score_metrics::edges,&rs_score_metrics::physical_leaves,
  &rs_score_metrics::logical_leaves,&rs_score_metrics::payloads,&rs_score_metrics::sites,
  &rs_score_metrics::classes,&rs_score_metrics::observation_entries,&rs_score_metrics::work,
  &rs_score_metrics::score,&rs_score_metrics::ua_score,&rs_score_metrics::row_scan_work,
  &rs_score_metrics::pattern_work,&rs_score_metrics::pattern_entries,&rs_score_metrics::pattern_probes,
  &rs_score_metrics::pattern_comparisons,&rs_score_metrics::pattern_scratch_bytes,
  &rs_score_metrics::row_prepare_work,&rs_score_metrics::row_active_entries,&rs_score_metrics::row_state_updates,
  &rs_score_metrics::row_sort_comparisons,&rs_score_metrics::row_peak_active,&rs_score_metrics::row_state_bytes,
  &rs_score_metrics::row_active_bytes,&rs_score_metrics::row_snapshot_bytes
};
static_assert(sizeof descent_fields/sizeof *descent_fields==25);
static_assert(sizeof score_fields/sizeof *score_fields==25);
uint64_t sweep_flags(const rs_spr_metrics& value) noexcept {
  return uint64_t(value.prepared)|(uint64_t(value.seed_verified)<<1)|(uint64_t(value.completed)<<2)|
    (uint64_t(value.verified)<<3)|(uint64_t(value.improved)<<4)|(uint64_t(value.plateau)<<5)|
    (uint64_t(value.no_eligible)<<6)|(uint64_t(value.cancelled)<<7)|(uint64_t(value.reuse_enabled)<<8)|
    (uint64_t(value.frozen_cache_ready)<<9)|(uint64_t(value.frozen_outside_cache_ready)<<10);
}
bool score_record(wire& codec,rs_score_metrics& value) noexcept {
  uint64_t status=uint64_t(value.status),resolution=uint64_t(value.resolution),
    flags=uint64_t(value.prepared)|(uint64_t(value.completed)<<1);
  if(!codec.integer(status)||!codec.integer(resolution)||!codec.integer(flags)||
     !codec.same(sizeof score_fields/sizeof *score_fields,codec.meter.report.structure_work))return false;
  if(status>uint64_t(rs_status::unsupported)||resolution>uint64_t(rs_resolution::fixed_binary)||(flags&~uint64_t{3}))
    return fail(codec.meter.err,errc::malformed,codec.at(),"RS descent saved verification state is invalid");
  if(codec.reading){value.status=rs_status(status);value.resolution=rs_resolution(resolution);
    value.prepared=flags&1;value.completed=flags&2;}
  for(auto member:score_fields)if(!codec.integer(value.*member))return false;
  if((value.completed&&(!value.prepared||value.status!=rs_status::complete||value.ua_score>value.score))||
     (!value.completed&&(value.score||value.ua_score)))
    return fail(codec.meter.err,errc::malformed,codec.at(),"RS descent saved verification flags and totals disagree");
  return true;
}
bool sweep_record(wire& codec,rs_spr_metrics& value) noexcept {
  uint64_t status=uint64_t(value.status),flags=sweep_flags(value);
  if(!codec.integer(status)||!codec.integer(flags)||
     !codec.same(sizeof fields/sizeof *fields,codec.meter.report.structure_work))return false;
  if(status>uint64_t(rs_status::unsupported)||(flags&~uint64_t{2047}))
    return fail(codec.meter.err,errc::malformed,codec.at(),"RS descent saved sweep state is invalid");
  if(codec.reading){
    value.status=rs_status(status);value.prepared=flags&1;value.seed_verified=flags&2;
    value.completed=flags&4;value.verified=flags&8;value.improved=flags&16;value.plateau=flags&32;
    value.no_eligible=flags&64;value.cancelled=flags&128;value.reuse_enabled=flags&256;
    value.frozen_cache_ready=flags&512;value.frozen_outside_cache_ready=flags&1024;
  }
  for(auto member:fields)if(!codec.integer(value.*member))return false;
  return score_record(codec,value.verification);
}
bool same_sweep(const rs_spr_metrics& a,const rs_spr_metrics& b) noexcept {
  if(a.status!=b.status||sweep_flags(a)!=sweep_flags(b))return false;
  for(auto member:fields)if(a.*member!=b.*member)return false;
  const auto& x=a.verification;const auto& y=b.verification;
  if(x.status!=y.status||x.resolution!=y.resolution||x.prepared!=y.prepared||x.completed!=y.completed)return false;
  for(auto member:score_fields)if(x.*member!=y.*member)return false;
  return true;
}
bool descent_boundary(const rs_fold& current,const rs_spr_descent_limits& limits,
    const rs_spr_descent_session_metrics& progress,persistence_meter& meter) noexcept {
  const auto& d=progress.descent;uint64_t work{},controller{},attempts{},minimum_batches{};
  if(!meter.take(1,meter.report.structure_work))return false;
  if(progress.phase!=rs_spr_descent_session_phase::paused||!progress.completed_batches||!progress.advances||
     !current.usable()||current.metrics().root_union||!limits.max_sweeps||!limits.sweep.reuse_inside||
     !limits.sweep.cut_batch||limits.sweep.cut_batch>64||!limits.sweep.tile_classes||
     d.status!=rs_status::incomplete||d.outcome!=rs_spr_descent_outcome::retained_incomplete||
     d.stop!=rs_spr_descent_stop::none||d.stop_error.code!=errc::none||d.stop_error.offset||
     !d.prepared||!d.seed_verified||!d.retained||d.retained_is_seed!=(d.improvements==0)||
     d.completed||d.plateau||d.no_eligible||d.cancelled||d.retained_budget>2||
     d.nodes!=current.node_count()||d.classes!=current.observations().class_count()||
     d.sites!=current.observations().site_count()||d.logical_leaves!=current.observations().leaf_count()||
     d.classes>limits.sweep.max_classes||d.work>limits.sweep.work.max_work||
     !checked_add(d.controller_work,d.sweep_work,work)||work!=d.work||
     !checked_add(d.sweeps_attempted,1,controller)||controller!=d.controller_work||
     d.improvements!=d.sweeps_completed||d.sweeps_attempted>limits.max_sweeps||
     (!progress.active_sweep&&d.sweeps_attempted==limits.max_sweeps)||
     !checked_add(d.sweeps_completed,progress.active_sweep?1:0,attempts)||attempts!=d.sweeps_attempted||
     d.seed_ua_score>d.seed_score||d.ua_score>d.score||d.score>d.seed_score||
     (d.improvements&&d.score>=d.seed_score)||(!d.improvements&&(d.score!=d.seed_score||d.ua_score!=d.seed_ua_score))||
     d.prepare_work>d.sweep_work||d.seed_work>d.sweep_work||d.reuse_work>d.sweep_work||
     !checked_add(d.improvements,progress.active_sweep?progress.active.completed_batches:0,minimum_batches)||
     minimum_batches>progress.completed_batches)
    return fail(meter.err,errc::malformed,0,"RS descent saved outer boundary is inconsistent");
  const auto& last=d.last_sweep;
  if(last.nodes!=d.nodes||last.classes!=d.classes||last.sites!=d.sites||last.logical_leaves!=d.logical_leaves||
     last.work>d.sweep_work||last.prepare_work>d.prepare_work||last.seed_work>d.seed_work||
     last.cuts_completed>d.cuts_completed||last.moves_scored>d.moves_scored||
     last.target_class_cells>d.target_class_cells||last.frozen_node_class_cells>d.frozen_node_class_cells||
     last.patched_node_class_cells>d.patched_node_class_cells||last.reuse_plan_work>d.reuse_plan_work||
     last.reuse_work>d.reuse_work||last.reuse_copy_bytes>d.reuse_copy_bytes)
    return fail(meter.err,errc::malformed,0,"RS descent saved sweep accounting exceeds its history");
  if(progress.active_sweep){
    if(!same_sweep(last,progress.active.sweep)||progress.active.sweep.seed_score!=d.score||
       progress.active.sweep.seed_ua_score!=d.ua_score||!progress.active.completed_batches||
       progress.active.completed_batches>progress.completed_batches||progress.active.advances>progress.advances)
      return fail(meter.err,errc::malformed,0,"RS descent saved active sweep disagrees with current");
  }else if(!d.improvements||last.status!=rs_status::complete||!last.prepared||!last.seed_verified||
      !last.reuse_enabled||!last.completed||!last.verified||!last.improved||last.plateau||last.no_eligible||last.cancelled||
      last.cuts_completed!=last.cuts||last.moves_scored!=last.moves||last.classes_completed!=last.classes||
      last.selected_cut>=last.nodes||last.selected_target>=last.nodes||last.seed_score<=last.score||
      last.score!=d.score||last.ua_score!=d.ua_score||!last.verification.completed||
      last.verification.score!=d.score||last.verification.ua_score!=d.ua_score)
    return fail(meter.err,errc::malformed,0,"RS descent saved promotion boundary is invalid");
  return true;
}
bool topology_record(wire& codec,rs_context_detail::fixed_tree& tree,uint64_t expected_nodes) noexcept {
  if(!codec.tag(5))return false;
  uint64_t n=tree.nodes.size();if(!codec.integer(n))return false;
  uint64_t node_bytes{},edge_bytes{},minimum{};
  if(n!=expected_nodes||!n||n>__SIZE_MAX__||!checked_mul(n,40,node_bytes)||
     !checked_mul(n-1,8,edge_bytes)||!checked_add(node_bytes,edge_bytes,minimum)||
     !checked_add(minimum,8,minimum)||
     (codec.reading&&minimum>codec.remaining()))
    return fail(codec.meter.err,errc::malformed,codec.at(),"RS descent saved current topology dimensions differ");
  if(codec.reading&&(!codec.meter.take(n,codec.meter.report.rebuild_work)||!tree.nodes.resize(size_t(n),codec.meter.err)))return false;
  for(auto& node:tree.nodes){
    if(!codec.integer(node.source)||!codec.integer(node.parent)||!codec.integer(node.logical_leaf)||
       !codec.integer(node.children_begin)||!codec.integer(node.child_count))return false;
  }
  uint64_t count=tree.children.size();if(!codec.integer(count))return false;
  if(count!=n-1)return fail(codec.meter.err,errc::malformed,codec.at(),"RS descent saved current child count differs");
  if(codec.reading&&(!codec.meter.take(count,codec.meter.report.rebuild_work)||!tree.children.resize(size_t(count),codec.meter.err)))return false;
  for(auto& value:tree.children)if(!codec.integer(value))return false;
  return true;
}
bool validate_topology(const rs_context_detail::fixed_tree& tree,uint64_t leaves,
    memory_budget& io,persistence_meter& meter) noexcept {
  const auto n=tree.nodes.size();buffer<uint8_t> sources{io,true},parents{io,true},terminals{io,true};
  if(!leaves||leaves>__SIZE_MAX__||!sources.resize(n,meter.err)||!parents.resize(n,meter.err)||
     !terminals.resize(size_t(leaves),meter.err))return false;
  uint64_t seen{};
  for(size_t i=0;i<n;++i){
    if(!meter.take(1,meter.report.structure_work))return false;
    const auto& node=tree.nodes[i];
    if(node.source>=n||sources[size_t(node.source)]||
       (i?node.parent>=i:node.parent!=none)||node.children_begin>tree.children.size()||
       node.child_count>tree.children.size()-node.children_begin||
       (node.logical_leaf==none?node.child_count!=2:node.child_count!=0))
      return fail(meter.err,errc::malformed,i,"RS descent saved current node is invalid");
    sources[size_t(node.source)]=1;
    if(node.logical_leaf!=none){
      if(node.logical_leaf>=leaves||terminals[size_t(node.logical_leaf)]||node.source!=node.logical_leaf)
        return fail(meter.err,errc::malformed,i,"RS descent saved current logical leaf is invalid");
      terminals[size_t(node.logical_leaf)]=1;++seen;
    }
    for(uint64_t k=0;k<node.child_count;++k){
      if(!meter.take(1,meter.report.structure_work))return false;
      const auto child=tree.children[size_t(node.children_begin+k)];
      if(child<=i||child>=n||parents[size_t(child)]||tree.nodes[size_t(child)].parent!=i||
         tree.nodes[size_t(child)].source>=node.source)
        return fail(meter.err,errc::malformed,i,"RS descent saved current edge is invalid");
      parents[size_t(child)]=1;
    }
  }
  if(seen!=leaves)return fail(meter.err,errc::malformed,seen,"RS descent saved current omits logical leaves");
  for(size_t i=1;i<n;++i){
    if(!meter.take(1,meter.report.structure_work))return false;
    if(!parents[i])return fail(meter.err,errc::malformed,i,"RS descent saved current has an orphan");
  }
  return true;
}
bool compare_topology(const rs_context_detail::fixed_tree& a,const rs_context_detail::fixed_tree& b,
    persistence_meter& meter) noexcept {
  if(a.nodes.size()!=b.nodes.size()||a.children.size()!=b.children.size())
    return fail(meter.err,errc::malformed,0,"RS descent reconstructed current dimensions differ");
  for(size_t i=0;i<a.nodes.size();++i){
    if(!meter.take(1,meter.report.structure_work))return false;
    const auto& x=a.nodes[i];const auto& y=b.nodes[i];
    if(x.source!=y.source||x.parent!=y.parent||x.logical_leaf!=y.logical_leaf||
       x.children_begin!=y.children_begin||x.child_count!=y.child_count)
      return fail(meter.err,errc::malformed,i,"RS descent reconstructed current source mapping differs");
  }
  for(size_t i=0;i<a.children.size();++i){
    if(!meter.take(1,meter.report.structure_work))return false;
    if(a.children[i]!=b.children[i])return fail(meter.err,errc::malformed,i,"RS descent reconstructed current child order differs");
  }
  return true;
}
} // namespace

bool rs_spr_descent_session::checkpoint(const char* path,memory_budget& io,rs_spr_persistence_limits limits,
    rs_spr_descent_persistence_metrics& report,error& err) const noexcept {
  report={};report.storage.attempted=true;
  if(!state_)return fail(err,errc::invalid_graph,0,"RS descent checkpoint needs an initialized session");
  const auto& s=*state_;auto& stored=report.storage;
  if(s.progress.phase!=rs_spr_descent_session_phase::paused||!s.current.usable())
    return fail(err,errc::invalid_graph,0,"RS descent checkpoint needs an unfinished paused carrier");
  if(&io==memory_||&io==&s.primary||&io==&s.alternate||
     &io==s.current.storage_->memory_||&io==s.current.storage_->observation_owner_->memory_)
    return fail(err,errc::invalid_graph,0,"RS descent checkpoint needs a private IO budget");
  if(!valid_path(path,err))return false;
  persistence_meter meter{limits,stored,err};
  report.session=s.progress;report.search_limits=s.limits;report.search_limits.sweep.cancellation={};
  report.primary_limit_bytes=s.primary.limit();report.alternate_limit_bytes=s.alternate.limit();
  stored.saved_query_limit_bytes=s.query.limit();stored.search_limits=s.limits.sweep;
  if(!descent_boundary(s.current,s.limits,s.progress,meter))return false;
  if(s.progress.active_sweep){
    const auto* a=s.inner.state_;
    if(!a||!a->engine||!a->source.shares_backing(s.current))
      return fail(err,errc::invalid_graph,0,"RS descent checkpoint active owner differs from current");
    if(!boundary(a->source,a->limits,a->progress,a->whole,a->index,a->subtree,*a->engine,a->rank,a->search_begin,meter))return false;
    stored.session=a->progress;stored.search_limits=a->limits;stored.search_limits.cancellation={};
  }else if(s.inner.state_)return fail(err,errc::invalid_graph,0,"RS descent between-sweep checkpoint retained an active owner");
  const auto io_copy=io.tracked_copy_bytes(),query_copy=s.query.tracked_copy_bytes();
  native_save_metrics written{};
  const bool completed=[&]() noexcept {
    rs_context_detail::fixed_tree topology{io};
    const rs_context_limits tree_limits{.work=limits.work,.cancellation=limits.cancellation};
    rs_context_detail::meter tree_work{tree_limits,stored.work,stored.cancelled,err};
    const auto before=stored.work;
    const bool prepared=rs_context_detail::prepare_tree(s.current,s.current.root(),s.current.root(),topology,tree_work);
    stored.rebuild_work+=stored.work-before;
    if(!prepared||!validate_topology(topology,s.current.observations().leaf_count(),io,meter))return false;
    native_detail::owned_native_file file{io};
    struct temporary_observation {
      native_detail::owned_native_file& file;rs_spr_persistence_metrics& report;
      ~temporary_observation(){report.temporary_created=file.temporary_created();report.temporary_cleaned=file.temporary_cleaned();}
    } observed{file,stored};
    native_detail::writer output{io,err,written};
    if(!meter.take(0,stored.io_work)||!output.prepare()||!file.create(path,err)||!output.attach(file.release_descriptor()))return false;
    wire codec{meter,&output};byte_view signature{descent_magic,8};
    if(!codec.raw(signature)||!codec.same(1,stored.structure_work)||!codec.tag(1))return false;
    uint64_t config[]{s.query.limit(),s.primary.limit(),s.alternate.limit(),s.limits.sweep.work.max_work,
      s.limits.sweep.max_classes,s.limits.sweep.tile_classes,s.limits.sweep.max_cuts,s.limits.sweep.max_moves,
      s.limits.sweep.cut_batch,s.limits.max_sweeps,uint64_t(s.storage),uint64_t(s.force_hash_collisions),
      s.max_nodes,s.max_edges,uint64_t(s.current.storage_->policy_),uint64_t(s.current.metrics().normalization)};
    for(auto value:config)if(!codec.integer(value))return false;
    if(!codec.tag(2))return false;
    uint64_t outer[]{s.progress.advances,s.progress.completed_batches,uint64_t(s.progress.active_sweep)};
    for(auto value:outer)if(!codec.integer(value))return false;
    if(!codec.same(sizeof descent_fields/sizeof *descent_fields,stored.structure_work))return false;
    for(auto member:descent_fields){auto value=s.progress.descent.*member;if(!codec.integer(value))return false;}
    auto last=s.progress.descent.last_sweep;
    if(!codec.tag(3)||!sweep_record(codec,last)||!carrier_identity(codec,s.current)||
       !topology_record(codec,topology,s.current.node_count())||!codec.tag(6))return false;
    uint64_t active=s.progress.active_sweep;if(!codec.integer(active))return false;
    if(active){
      auto& a=*s.inner.state_;auto& e=*a.engine;
      if(!codec.tag(1))return false;
      uint64_t config_active[]{a.query.limit(),a.limits.work.max_work,a.limits.max_classes,a.limits.tile_classes,
        a.limits.max_cuts,a.limits.max_moves,a.limits.cut_batch,a.source.root()};
      for(auto value:config_active)if(!codec.integer(value))return false;
      if(!codec.tag(2))return false;
      uint64_t progress[]{a.progress.advances,e.next,e.completed_batches,a.rank.score,a.rank.cut,a.rank.target,a.search_begin};
      for(auto value:progress)if(!codec.integer(value))return false;
      if(!codec.tag(3)||!codec.same(sizeof fields/sizeof *fields,stored.structure_work))return false;
      for(auto member:fields){auto value=a.progress.sweep.*member;if(!codec.integer(value))return false;}
      uint64_t flags=7|uint64_t(a.progress.sweep.frozen_cache_ready)*8|uint64_t(a.progress.sweep.frozen_outside_cache_ready)*16;
      if(!codec.integer(flags)||!carrier_identity(codec,a.source)||!tree_identity(codec,a.whole)||
         !plane(codec,6,a.whole.nodes.size(),a.progress.sweep.classes,a.progress.sweep.max_tile_classes,
           e.frozen_cache,e.frozen_small_cache,a.progress.sweep.frozen_cache_bytes,a.progress.sweep.frozen_cache_ready,nullptr)||
         !plane(codec,7,a.whole.nodes.size(),a.progress.sweep.classes,a.progress.sweep.max_tile_classes,
           e.frozen_outside_cache,e.frozen_outside_small,a.progress.sweep.frozen_outside_cache_bytes,
           a.progress.sweep.frozen_outside_cache_ready,nullptr))return false;
    }
    ogi::io::binary_trailer trailer{};
    if(ogi::io::make_binary_trailer(codec.at(),codec.transport.hash(),{descent_ending,8},trailer)!=ogi::io::binary_cursor_error::none)
      return fail(err,errc::invalid_graph,codec.at(),"RS SPR archive trailer could not encode");
    byte_view tail{trailer.bytes,sizeof trailer.bytes};
    if(!codec.raw(tail)||!output.finish()||!meter.take(0,stored.io_work)||!file.publish_no_replace(err))return false;
    stored.completed=stored.published=true;return true;
  }();
  stored.bytes=written.encoded_bytes;stored.copy_bytes=io.tracked_copy_bytes()-io_copy+s.query.tracked_copy_bytes()-query_copy;
  stored.io_peak_bytes=io.peak();stored.query_peak_bytes=s.query.peak();
  return completed;
}

bool rs_spr_descent_session::restore(const rs_fold& basis,const char* path,const load_options& primary,
    memory_budget& alternate,memory_budget& query,memory_budget& io,rs_spr_persistence_limits limits,
    rs_spr_descent_persistence_metrics& report,error& err) noexcept {
  report={};auto& stored=report.storage;stored.attempted=true;
  if(state_)return fail(err,errc::invalid_graph,0,"RS descent restore needs an empty session");
  if(!basis.usable()||basis.metrics().root_union)
    return fail(err,errc::unsupported,0,"RS descent restore needs a ready observation basis");
  const auto* observations=basis.storage_->observation_owner_->memory_;
  if(!primary.memory||primary.memory==&alternate||primary.memory==&query||primary.memory==&io||
     &alternate==&query||&alternate==&io||&query==&io||
     primary.memory==basis.storage_->memory_||&alternate==basis.storage_->memory_||
     &query==basis.storage_->memory_||&io==basis.storage_->memory_||
     primary.memory==observations||&alternate==observations||&query==observations||&io==observations)
    return fail(err,errc::invalid_graph,0,"RS descent restore needs distinct private output/query/IO budgets");
  if(primary.root_boundary.storage||primary.root_boundary.genome.id||primary.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"RS descent restore keeps ordinary reference UA");
  if(!valid_path(path,err))return false;
  persistence_meter meter{limits,stored,err};state* staged{};
  const auto io_copy=io.tracked_copy_bytes(),query_copy=query.tracked_copy_bytes(),
    primary_copy=primary.memory->tracked_copy_bytes(),alternate_copy=alternate.tracked_copy_bytes();
  const bool restored=[&]() noexcept {
    archive_input input{};
    if(!meter.take(0,stored.io_work)||!input.open(path,meter))return false;
    const auto mapped=input.file.view();const byte_view bytes{mapped.data,mapped.count};
    const auto body=bytes.size-24;ogi::io::binary_frame archive_frame{};
    if(!meter.take(24,stored.io_work))return false;
    if(ogi::io::inspect_binary_trailer({bytes.data,bytes.size,bytes.offset},{descent_ending,8},archive_frame)!=ogi::io::binary_cursor_error::none)
      return fail(err,errc::malformed,body,"RS descent archive trailer length or magic differs");
    uint64_t hash=ogi::fnv1a_init();
    for(size_t at=0;at<body;){
      const auto count=body-at<4096?body-at:size_t(4096);
      if(!meter.take(count,stored.io_work))return false;
      hash=ogi::fnv1a_fold(hash,reinterpret_cast<const char*>(bytes.data+at),count);
      at+=count;
    }
    if(hash!=archive_frame.expected_hash)return fail(err,errc::malformed,body,"RS descent archive integrity check failed");
    stored.integrity_checked=true;
    wire codec{meter,{archive_frame.body.data,archive_frame.body.size,archive_frame.body.offset}};
    byte_view signature{descent_magic,8};
    if(!codec.exact(signature,stored.structure_work)||!codec.same(1,stored.structure_work)||!codec.tag(1))return false;
    uint64_t config[16]{};for(auto& value:config)if(!codec.integer(value))return false;
    stored.saved_query_limit_bytes=config[0];report.primary_limit_bytes=config[1];report.alternate_limit_bytes=config[2];
    if(!config[0]||config[0]!=query.limit()||config[1]!=primary.memory->limit()||config[2]!=alternate.limit())
      return fail(err,errc::resource_limit,0,"RS descent restore budget limits differ from saved values");
    if(!config[5]||!config[8]||config[8]>64||!config[9]||config[10]>uint64_t(storage_backend::cdra)||
       config[11]>1||config[14]>uint64_t(rs_resolution::fixed_binary)||
       config[15]>uint64_t(rs_normalization::explicit_binary)||uint64_t(basis.storage_->policy_)!=config[14])
      return fail(err,errc::malformed,0,"RS descent archive frozen configuration is invalid");
    if(config[12]>primary.max_nodes||config[13]>primary.max_edges)
      return fail(err,errc::resource_limit,0,"RS descent saved output bounds exceed current admission");
    report.search_limits={.sweep={.work={config[3]},.max_classes=config[4],.tile_classes=config[5],
      .max_cuts=config[6],.max_moves=config[7],.reuse_inside=true,.cut_batch=config[8]},.max_sweeps=config[9]};
    stored.search_limits=report.search_limits.sweep;
    if(!codec.tag(2))return false;
    uint64_t outer[3]{};for(auto& value:outer)if(!codec.integer(value))return false;
    if(outer[2]>1)return fail(err,errc::malformed,codec.at(),"RS descent archive active flag differs");
    if(!codec.same(sizeof descent_fields/sizeof *descent_fields,stored.structure_work))return false;
    rs_spr_descent_session_metrics saved{};saved.phase=rs_spr_descent_session_phase::paused;
    saved.advances=outer[0];saved.completed_batches=outer[1];saved.active_sweep=outer[2];
    auto& total=saved.descent;
    for(auto member:descent_fields)if(!codec.integer(total.*member))return false;
    total.status=rs_status::incomplete;total.outcome=rs_spr_descent_outcome::retained_incomplete;
    total.prepared=total.seed_verified=total.retained=true;total.retained_is_seed=total.improvements==0;
    if(total.retained_budget>2||total.nodes!=basis.node_count()||total.classes!=basis.observations().class_count()||
       total.sites!=basis.observations().site_count()||total.logical_leaves!=basis.observations().leaf_count()||
       total.work>config[3]||total.classes>config[4]||
       (total.improvements&&total.retained_budget==0))
      return fail(err,errc::malformed,codec.at(),"RS descent archive current dimensions or role are invalid");
    if(!codec.tag(3)||!sweep_record(codec,total.last_sweep)||!carrier_identity(codec,basis))return false;
    stored.carrier_matched=true;
    rs_context_detail::fixed_tree topology{io};
    if(!topology_record(codec,topology,total.nodes)||
       !validate_topology(topology,total.logical_leaves,io,meter))return false;

    auto* allocation=query.allocate(sizeof(state),err);if(!allocation)return false;
    staged=::new(allocation) state{*primary.memory,alternate,query};auto& s=*staged;
    s.storage=storage_backend(config[10]);s.force_hash_collisions=config[11];s.max_nodes=config[12];s.max_edges=config[13];
    s.limits=report.search_limits;s.progress=saved;
    // A source-backed saved seed is reconstructed in ALTERNATE. Its logical
    // history stays seed/improvements0, while actual placement2 preserves the
    // uninterrupted next-winner destination PRIMARY, even for unequal caps.
    const auto physical_role=total.retained_budget?total.retained_budget:uint64_t{2};
    s.progress.descent.retained_budget=physical_role;
    load_options output{};output.memory=physical_role==1?primary.memory:&alternate;
    output.storage=s.storage;output.force_hash_collisions=s.force_hash_collisions;
    output.max_nodes=s.max_nodes;output.max_edges=s.max_edges;
    rs_materialize_detail::tree selected{io};
    if(!meter.take(topology.nodes.size(),stored.rebuild_work)||!selected.nodes.resize(topology.nodes.size(),err)||
       !meter.take(topology.children.size(),stored.rebuild_work)||!selected.children.resize(topology.children.size(),err))return false;
    for(size_t i=0;i<topology.nodes.size();++i){
      if(!meter.take(1,stored.rebuild_work))return false;
      const auto& node=topology.nodes[i];
      selected.nodes[i].logical_leaf=node.logical_leaf;selected.nodes[i].children_begin=node.children_begin;
      selected.nodes[i].child_count=node.child_count;
    }
    for(size_t i=0;i<topology.children.size();++i){
      if(!meter.take(1,stored.rebuild_work))return false;
      selected.children[i]=topology.children[i];
    }
    const rs_envelope_limits emission_limits{.work=limits.work,.cancellation=limits.cancellation};
    rs_envelope_detail::meter emission{emission_limits,stored.work,stored.cancelled,err};
    rs_joint_metrics emitted{};const auto emission_begin=stored.work;s.current.attempted_=true;
    const bool materialized=s.current.emit_fixed_tree(basis,selected,output,io,emission,emitted,rs_normalization(config[15]),err);
    stored.rebuild_work+=stored.work-emission_begin;if(!materialized)return false;

    // The emitter has canonical DFS-postorder form IDs. Cached rows and rank
    // use the SAVED current source IDs, so rebuild their exact permutation on
    // this private output before accepting any numerical frame.
    const auto n=topology.nodes.size();const auto leaves=total.logical_leaves;
    auto& backing=*s.current.storage_;
    if(backing.nodes_.size()!=n||backing.alternatives_.size()!=n-1||
       !backing.qualified_alternatives_.empty()||!backing.root_partitions_.empty())
      return fail(err,errc::malformed,0,"RS descent reconstructed current is not local fixed storage");
    struct frame {uint64_t node{},next{};};buffer<frame> stack{io,true};
    buffer<uint64_t> source_ids{io,true};buffer<rs_fold_node> reordered{io,true};
    if(!source_ids.resize(n,err)||!reordered.resize(n,err)||!stack.push({0,0},err))return false;
    uint64_t next_inner=leaves;
    while(!stack.empty()){
      if(!meter.take(1,stored.rebuild_work))return false;
      auto& active=stack[stack.size()-1];const auto& node=topology.nodes[size_t(active.node)];
      if(active.next<node.child_count){
        const auto child=topology.children[size_t(node.children_begin+active.next++)];
        if(!stack.push({child,0},err))return false;
        continue;
      }
      const auto id=active.node;stack.pop();
      const auto emitted_id=node.logical_leaf==none?next_inner++:node.logical_leaf;
      if(emitted_id>=n)return fail(err,errc::malformed,id,"RS descent reconstructed form order exceeds its span");
      source_ids[size_t(emitted_id)]=node.source;
    }
    if(next_inner!=n)return fail(err,errc::malformed,0,"RS descent reconstructed form count differs");
    uint64_t copied_nodes{},copied_ids{};
    if(!checked_mul(uint64_t(n),sizeof(rs_fold_node),copied_nodes)||!checked_mul(uint64_t(n-1),sizeof(uint64_t),copied_ids))
      return fail(err,errc::overflow,0,"RS descent restored topology copy bytes overflow");
    for(size_t i=0;i<n;++i){
      if(!meter.take(1,stored.rebuild_work))return false;
      const auto& node=backing.nodes_[i];
      if(node.logical_leaf==none){
        if(node.partition_count!=1||node.partitions_begin>=backing.partitions_.size())
          return fail(err,errc::malformed,i,"RS descent reconstructed inner partition differs");
        const auto& partition=backing.partitions_[size_t(node.partitions_begin)];
        if(partition.slot_count!=2||partition.slots_begin>backing.slots_.size()||
           partition.slot_count>backing.slots_.size()-partition.slots_begin)
          return fail(err,errc::malformed,i,"RS descent reconstructed inner slots differ");
        for(uint64_t j=0;j<partition.slot_count;++j){
          if(!meter.take(1,stored.rebuild_work))return false;
          const auto& slot=backing.slots_[size_t(partition.slots_begin+j)];
          if(slot.alternative_count!=1||slot.alternatives_begin>=backing.alternatives_.size())
            return fail(err,errc::malformed,i,"RS descent reconstructed alternative differs");
        }
      }else if(node.partition_count||node.logical_leaf!=i)
        return fail(err,errc::malformed,i,"RS descent reconstructed leaf form differs");
      reordered[size_t(source_ids[i])]=node;
    }
    io.note_copy(copied_nodes);
    for(size_t i=0;i<n;++i){if(!meter.take(1,stored.rebuild_work))return false;backing.nodes_[i]=reordered[i];}
    output.memory->note_copy(copied_nodes);
    for(auto& value:backing.alternatives_){
      if(!meter.take(1,stored.rebuild_work))return false;
      if(value>=n)return fail(err,errc::malformed,value,"RS descent reconstructed alternative ID is invalid");
      value=source_ids[size_t(value)];
    }
    output.memory->note_copy(copied_ids);backing.root_=source_ids[size_t(backing.root_)];
    rs_context_detail::fixed_tree reconstructed{io};
    const rs_context_limits tree_limits{.work=limits.work,.cancellation=limits.cancellation};
    rs_context_detail::meter tree_work{tree_limits,stored.work,stored.cancelled,err};
    const auto tree_begin=stored.work;
    const bool rebuilt=rs_context_detail::prepare_tree(s.current,s.current.root(),s.current.root(),reconstructed,tree_work);
    stored.rebuild_work+=stored.work-tree_begin;
    if(!rebuilt||!compare_topology(topology,reconstructed,meter))return false;
    if(!meter.take(0,stored.rebuild_work))return false;
    rs_score_metrics verified{};
    const bool scored=s.current.score({limits.work.max_work-stored.work},verified,err,&io);
    uint64_t after_verification{};
    if(!checked_add(stored.work,verified.work,after_verification)||after_verification>limits.work.max_work)
      return fail(err,errc::overflow,0,"RS descent restored verification work exceeds its allowance");
    stored.work=after_verification;stored.rebuild_work+=verified.work;report.retained_verification_work=verified.work;
    if(!scored||!meter.take(0,stored.rebuild_work))return false;
    if(!verified.completed||verified.score!=total.score||verified.ua_score!=total.ua_score)
      return fail(err,errc::malformed,0,"RS descent restored current whole TOTAL/UA differs");

    if(!codec.tag(6))return false;
    uint64_t active{};if(!codec.integer(active))return false;
    if(active!=outer[2])return fail(err,errc::malformed,codec.at(),"RS descent saved active presence differs");
    if(active){
      if(!codec.tag(1))return false;
      uint64_t config_active[8]{};for(auto& value:config_active)if(!codec.integer(value))return false;
      const auto& d=s.progress.descent;
      if(d.work<d.last_sweep.work||d.work-d.last_sweep.work>config[3]||
         config_active[0]!=query.limit()||config_active[1]!=config[3]-(d.work-d.last_sweep.work)||
         config_active[2]!=config[4]||config_active[3]!=config[5]||config_active[4]!=config[6]||
         config_active[5]!=config[7]||config_active[6]!=config[8]||config_active[7]!=s.current.root())
        return fail(err,errc::malformed,codec.at(),"RS descent saved active limits differ from the frozen remainder");
      stored.search_limits={.work={config_active[1]},.max_classes=config_active[2],.tile_classes=config_active[3],
        .max_cuts=config_active[4],.max_moves=config_active[5],.reuse_inside=true,.cut_batch=config_active[6]};
      if(!codec.tag(2))return false;
      uint64_t progress[7]{};for(auto& value:progress)if(!codec.integer(value))return false;
      if(!codec.tag(3)||!codec.same(sizeof fields/sizeof *fields,stored.structure_work))return false;
      rs_spr_session_metrics saved_active{};saved_active.phase=rs_spr_session_phase::paused;
      saved_active.advances=progress[0];saved_active.next_source=progress[1];saved_active.completed_batches=progress[2];
      saved_active.sweep.status=rs_status::incomplete;
      for(auto member:fields)if(!codec.integer(saved_active.sweep.*member))return false;
      uint64_t flags{};if(!codec.integer(flags))return false;
      if((flags&7)!=7||(flags&~uint64_t(31)))return fail(err,errc::malformed,codec.at(),"RS descent saved active flags differ");
      saved_active.sweep.prepared=saved_active.sweep.seed_verified=saved_active.sweep.reuse_enabled=true;
      saved_active.sweep.frozen_cache_ready=flags&8;saved_active.sweep.frozen_outside_cache_ready=flags&16;
      if(!carrier_identity(codec,s.current))return false;
      auto* active_allocation=query.allocate(sizeof(rs_spr_session::state),err);if(!active_allocation)return false;
      s.inner.state_=::new(active_allocation) rs_spr_session::state{query};s.inner.memory_=&query;
      auto& a=*s.inner.state_;a.limits=stored.search_limits;a.progress=saved_active;
      a.rank={progress[3],progress[4],progress[5]};a.search_begin=progress[6];
      if(!a.source.share_from(s.current,err)||!rebuild_tree(a.source,a.whole,a.index,a.subtree,meter)||!tree_identity(codec,a.whole))return false;
      auto* engine=query.allocate(sizeof(rs_spr_detail::reuse_state),err);if(!engine)return false;
      a.engine=::new(engine) rs_spr_detail::reuse_state{query};auto& e=*a.engine;
      e.next=progress[1];e.completed_batches=progress[2];e.prepared=true;e.capacity=saved_active.sweep.reuse_batch_capacity;
      if(!checked_mul(a.whole.nodes.size(),saved_active.sweep.max_tile_classes,e.cells))
        return fail(err,errc::overflow,0,"RS descent restored active span overflows");
      if(!boundary(a.source,a.limits,a.progress,a.whole,a.index,a.subtree,e,a.rank,a.search_begin,meter))return false;
      uint64_t base{};
      if(!mandatory(e,a.whole.nodes.size(),saved_active.sweep.max_tile_classes,e.capacity,query,meter,base)||
         !plane(codec,6,a.whole.nodes.size(),saved_active.sweep.classes,saved_active.sweep.max_tile_classes,
           e.frozen_cache,e.frozen_small_cache,saved_active.sweep.frozen_cache_bytes,saved_active.sweep.frozen_cache_ready,&query)||
         !plane(codec,7,a.whole.nodes.size(),saved_active.sweep.classes,saved_active.sweep.max_tile_classes,
           e.frozen_outside_cache,e.frozen_outside_small,saved_active.sweep.frozen_outside_cache_bytes,
           saved_active.sweep.frozen_outside_cache_ready,&query))return false;
      if(query.scratch_current()-base!=saved_active.sweep.reuse_buffer_bytes)
        return fail(err,errc::malformed,codec.at(),"RS descent restored active scratch charge differs");
      s.progress.active=saved_active;s.accounted=saved_active.sweep;s.accounted_batches=saved_active.completed_batches;
      stored.session=saved_active;
    }
    if(codec.at()!=body)return fail(err,errc::malformed,codec.at(),"RS descent archive exact extent differs");
    if(!descent_boundary(s.current,s.limits,s.progress,meter))return false;
    if(!meter.take(0,stored.structure_work)||!input.finish(err))return false;
    stored.bytes=bytes.size;return true;
  }();
  stored.copy_bytes=io.tracked_copy_bytes()-io_copy+query.tracked_copy_bytes()-query_copy+
    primary.memory->tracked_copy_bytes()-primary_copy+alternate.tracked_copy_bytes()-alternate_copy;
  stored.io_peak_bytes=io.peak();stored.query_peak_bytes=query.peak();
  if(!restored){if(staged){staged->~state();query.deallocate(staged);}return false;}
  state_=staged;memory_=&query;report.session=staged->progress;
  stored.completed=stored.restored=true;return true;
}

} // namespace ogi_phylo
