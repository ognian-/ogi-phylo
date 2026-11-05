#include "rs_spr_session_internal.hpp"
#include "rs_fold_internal.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint8_t magic[8]{'L','3','S','P','R','S','T',0};
constexpr uint8_t ending[8]{'L','3','S','P','E','N','D',0};
constexpr uint64_t hash_seed=14695981039346656037ULL,hash_prime=1099511628211ULL;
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
  int descriptor{-1};const uint8_t* data{};size_t size{};bool mapped{};
  ~archive_input(){if(mapped)::munmap(const_cast<uint8_t*>(data),size);if(descriptor>=0)::close(descriptor);}
  bool finish(error& err) noexcept {
    bool unmap_failed{},close_failed{};
    if(mapped){unmap_failed=::munmap(const_cast<uint8_t*>(data),size)!=0;if(!unmap_failed)mapped=false;}
    const auto closing=descriptor;descriptor=-1;
    if(closing>=0)close_failed=::close(closing)!=0;
    if(unmap_failed)return fail(err,errc::io,0,"cannot unmap RS SPR archive");
    return !close_failed||fail(err,errc::io,0,"cannot close RS SPR archive");
  }
  bool open(const char* path,persistence_meter& meter) noexcept {
    descriptor=::open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
    if(descriptor<0)return fail(meter.err,errc::io,0,"cannot open RS SPR archive");
    struct stat status{};
    if(::fstat(descriptor,&status))return fail(meter.err,errc::io,0,"cannot inspect RS SPR archive");
    if(!S_ISREG(status.st_mode)||status.st_size<0)
      return fail(meter.err,errc::malformed,0,"RS SPR restore needs a regular plain archive");
    meter.report.bytes=uint64_t(status.st_size);
    if(uint64_t(status.st_size)>meter.limits.max_bytes||uint64_t(status.st_size)>__SIZE_MAX__)
      return fail(meter.err,errc::resource_limit,uint64_t(status.st_size),"RS SPR archive byte limit reached");
    if(status.st_size<40)return fail(meter.err,errc::malformed,0,"RS SPR archive is truncated");
    size=size_t(status.st_size);
    auto* mapping=::mmap(nullptr,size,PROT_READ,MAP_PRIVATE,descriptor,0);
    if(mapping==MAP_FAILED)return fail(meter.err,errc::io,0,"cannot map RS SPR archive");
    data=static_cast<const uint8_t*>(mapping);mapped=true;meter.report.mapped_bytes=size;return true;
  }
};
uint64_t read64(const uint8_t* p) noexcept {
  uint64_t value{};for(unsigned i=0;i<8;++i)value|=uint64_t(p[i])<<(8*i);return value;
}
struct wire {
  persistence_meter& meter;native_detail::writer* output{};byte_view input{};uint64_t at{},hash{hash_seed};
  bool reading{};
  bool raw(byte_view& bytes) noexcept {
    uint64_t next{};
    if(!checked_add(at,bytes.size,next)||next>meter.limits.max_bytes)
      return fail(meter.err,errc::resource_limit,at,"RS SPR archive byte limit reached");
    if(reading&&next>input.size)return fail(meter.err,errc::malformed,at,"RS SPR archive is truncated");
    if(!meter.take(bytes.size,meter.report.io_work))return false;
    if(reading)bytes={input.data+size_t(at),bytes.size,input.offset+at};
    else{
      if(bytes.size&&!bytes.data)return fail(meter.err,errc::invalid_graph,at,"RS SPR archive bytes are unavailable");
      for(size_t i=0;i<bytes.size;++i)hash=(hash^bytes.data[i])*hash_prime;
      if(!output->raw(bytes))return false;
    }
    at=next;if(!reading)meter.report.bytes=at;return true;
  }
  bool integer(uint64_t& value) noexcept {
    uint8_t encoded[8]{};
    if(!reading)for(unsigned i=0;i<8;++i)encoded[i]=uint8_t(value>>(8*i));
    byte_view bytes{encoded,8};if(!raw(bytes))return false;
    if(reading)value=read64(bytes.data);
    return true;
  }
  bool same(uint64_t expected,uint64_t& phase) noexcept {
    uint64_t value=expected;if(!integer(value)||!meter.take(1,phase))return false;
    return value==expected||fail(meter.err,errc::malformed,at-8,"RS SPR archive field differs from its exact carrier or version");
  }
  bool exact(byte_view expected,uint64_t& phase) noexcept {
    byte_view actual=expected;if(!raw(actual)||!meter.take(expected.size,phase))return false;
    return !expected.size||!memcmp(actual.data,expected.data,expected.size)||
      fail(meter.err,errc::malformed,at-expected.size,"RS SPR archive carrier bytes differ");
  }
  bool named(byte_view expected) noexcept {
    if(expected.size>meter.limits.max_record_bytes)
      return fail(meter.err,errc::resource_limit,at,"RS SPR archive name/reference record limit reached");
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
     (codec.reading&&payload>codec.input.size-codec.at))
    return fail(codec.meter.err,errc::malformed,codec.at,"RS SPR saved cache geometry is invalid");
  if(codec.reading&&width){
    if(!query||!codec.meter.take(count,codec.meter.report.rebuild_work))return false;
    if(!(width==2?small.resize(size_t(count),codec.meter.err):wide.resize(size_t(count),codec.meter.err)))return false;
  }
  if(!codec.reading&&!wide.empty()&&!small.empty())
    return fail(codec.meter.err,errc::invalid_graph,codec.at,"RS SPR saved cache has two active owners");
  for(uint64_t i=0;i<count;++i){
    if(!codec.meter.take(1,codec.meter.report.cache_work))return false;
    uint64_t value=codec.reading?0:width==2?small[size_t(i)]:wide[size_t(i)];
    uint8_t bytes[8]{};if(!codec.reading)for(unsigned b=0;b<width;++b)bytes[b]=uint8_t(value>>(8*b));
    byte_view encoded{bytes,size_t(width)};if(!codec.raw(encoded))return false;
    if(codec.reading){value=0;for(unsigned b=0;b<width;++b)value|=uint64_t(encoded.data[b])<<(8*b);}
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
    uint8_t trailer[24]{};const uint64_t values[]{codec.at,codec.hash};
    for(unsigned j=0;j<2;++j)for(unsigned i=0;i<8;++i)trailer[j*8+i]=uint8_t(values[j]>>(8*i));
    memcpy(trailer+16,ending,8);byte_view tail{trailer,sizeof trailer};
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
    const byte_view bytes{input.data,input.size};
    const auto body=bytes.size-24;const auto* trailer=bytes.data+body;
    if(!meter.take(24,report.io_work))return false;
    if(read64(trailer)!=body||memcmp(trailer+16,ending,8))return fail(err,errc::malformed,body,"RS SPR archive trailer length or magic differs");
    uint64_t hash=hash_seed;
    for(size_t at=0;at<body;){
      const auto count=body-at<4096?body-at:size_t(4096);if(!meter.take(count,report.io_work))return false;
      for(size_t i=0;i<count;++i)hash=(hash^bytes.data[at+i])*hash_prime;
      at+=count;
    }
    if(hash!=read64(trailer+8))return fail(err,errc::malformed,body,"RS SPR archive integrity check failed");
    report.integrity_checked=true;wire codec{meter,nullptr,{bytes.data,body,bytes.offset},0,hash_seed,true};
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
    if((flags&7)!=7||(flags&~uint64_t(31)))return fail(err,errc::malformed,codec.at,"RS SPR archive flags are invalid");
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
    if(query.scratch_current()-base!=saved.sweep.reuse_buffer_bytes||codec.at!=body)
      return fail(err,errc::malformed,codec.at,"RS SPR archive scratch charge or exact extent differs");
    if(!meter.take(0,report.structure_work)||!input.finish(err))return false;
    report.bytes=bytes.size;return true;
  }();
  report.copy_bytes=query.tracked_copy_bytes()-query_copy_before+io.tracked_copy_bytes()-copy_before;
  report.io_peak_bytes=io.peak();report.query_peak_bytes=query.peak();
  if(!restored){if(staged){staged->~state();query.deallocate(staged);}return false;}
  state_=staged;memory_=&query;report.session=staged->progress;report.completed=report.restored=true;return true;
}
} // namespace ogi_phylo
