// External ORIGINAL App372 tests. Compile/run only under root coordination.
#include "archive_wire.hpp"

namespace a=archive372;
using namespace ogi_phylo;
namespace {
uint64_t roundtrips{},rejections{},minima{},checksums{};
struct artifact {uint64_t bytes{},work{},max_cuts{},freezes{};};

rs_local_spr_session_metrics begin(a::prepared& input,a::roles& roles,unsigned batch,rs_local_spr_session& session){
  rs_local_spr_session_metrics m{};error e{};
  ARCH372(session.begin(input.local,73,roles.budgets(),roles.options(),a::search(batch),m,e));
  ARCH372(m.phase==rs_local_spr_session_phase::paused&&m.limits.local.cut_batch==batch);
  ARCH372(session.advance(1,m,e)&&m.phase==rs_local_spr_session_phase::paused&&m.search.starts_finished==1);
  return m;
}
rs_local_spr_persistence_metrics save(rs_local_spr_session& session,const char* path,memory_budget& io,
    rs_spr_persistence_limits limits=a::persistence()){
  error e{};rs_local_spr_session_metrics before{},after{};ARCH372(session.inspect(before,e));
  rs_local_spr_persistence_metrics m{};
  ARCH372(session.checkpoint(path,io,limits,m,e)&&m.storage.attempted&&m.storage.completed&&m.storage.published&&!m.storage.restored);
  ARCH372(m.storage.bytes&&m.storage.work&&m.storage.work<=limits.work.max_work&&!io.current());
  ARCH372(session.inspect(after,e));a::same_progress(before,after);return m;
}
void reject(const rs_fold& basis,const char* path,rs_spr_persistence_limits limits=a::persistence(),
    const uint64_t* caps=nullptr){
  uint64_t defaults[6]{};for(auto& cap:defaults)cap=64*a::mib;
  if(caps)for(unsigned i=0;i<6;++i)defaults[i]=caps[i];
  a::roles roles{defaults};memory_budget io{16*a::mib};rs_local_spr_session session{};
  rs_local_spr_persistence_metrics r{};error e{};
  ARCH372(!session.restore(basis,path,roles.budgets(),roles.options(),io,limits,r,e));
  ARCH372(e.code!=errc::none&&!r.storage.completed&&!r.storage.restored&&!r.storage.published&&!io.current());
  rs_local_spr_session_metrics absent{};error inspection{};ARCH372(!session.inspect(absent,inspection));
  session.reset();ARCH372(roles.empty());++rejections;
}
void local_minimum(const rs_fold& result,const a::old::data& data,uint64_t expected){
  auto tree=a::old::read_tree(result);tree.part=-1;
  for(unsigned id=0;id<tree.count;++id)if(a::old::members(tree,int(id))==63){ARCH372(tree.part<0);tree.part=int(id);}
  ARCH372(tree.part>=0);const auto moves=a::old::enumerate(tree);
  for(unsigned i=0;i<moves.count;++i){int bridge{};const auto residual=a::old::residual(tree,moves.rows[i].cut,bridge);
    const auto candidate=a::old::graft(tree,residual,moves.rows[i].cut,moves.rows[i].target);
    ARCH372(a::old::score(candidate,data).total>=expected);++minima;}
}
void completed(rs_local_spr_session& session,a::prepared& input,rs_local_spr_session_metrics& m){
  error e{};ARCH372(session.advance(a::none,m,e));
  ARCH372(m.phase==rs_local_spr_session_phase::complete||m.phase==rs_local_spr_session_phase::stopped);
  rs_local_spr_collection output{};ARCH372(session.finish(output,m,e)&&output.usable()&&m.search.retained);
  const auto* best=output.best_view(e);ARCH372(best);a::verify(*best,input.input,m.search.score,m.search.ua_score);
  if(m.search.completed)local_minimum(*best,input.input,m.search.score);
}
artifact roundtrip(const char* directory,unsigned batch){
  a::phase="independent public session checkpoints and exact restored suffix";
  a::prepared input{batch};a::roles running{},restored{};
  memory_budget io{16*a::mib};rs_local_spr_session first{},second{};
  const auto prefix=begin(input,running,batch,first);
  char good[1024]{},copy[1024]{},again[1024]{},bad[1024]{},byte_limited[1024]{},leaf[80]{};
  snprintf(leaf,sizeof leaf,"local-B%u.good",batch);a::path(good,directory,leaf);
  snprintf(leaf,sizeof leaf,"local-B%u.copy",batch);a::path(copy,directory,leaf);
  snprintf(leaf,sizeof leaf,"local-B%u.restored",batch);a::path(again,directory,leaf);
  snprintf(leaf,sizeof leaf,"local-B%u.bad",batch);a::path(bad,directory,leaf);
  snprintf(leaf,sizeof leaf,"local-B%u.byte-limit-refusal",batch);a::path(byte_limited,directory,leaf);
  a::erase(good);a::erase(copy);a::erase(again);a::erase(bad);a::erase(byte_limited);
  const auto saved=save(first,good,io);save(first,copy,io);a::same_file(good,copy);
  error e{};rs_local_spr_persistence_metrics loaded{};
  ARCH372(second.restore(input.source,good,restored.budgets(),restored.options(),io,a::persistence(),loaded,e));
  ARCH372(loaded.storage.completed&&loaded.storage.restored&&loaded.storage.integrity_checked&&!loaded.storage.published&&!io.current());
  rs_local_spr_session_metrics observed{};ARCH372(second.inspect(observed,e));a::same_progress(prefix,observed);
  save(second,again,io);a::same_file(good,again);
  rs_local_spr_session_metrics live{},resumed{};completed(first,input,live);completed(second,input,resumed);
  ARCH372(live.search.score==resumed.search.score&&live.search.ua_score==resumed.search.ua_score&&live.search.next_rng_state==resumed.search.next_rng_state);
  ARCH372(live.search.work==resumed.search.work&&live.search.moves_scored==resumed.search.moves_scored&&live.search.starts_finished==resumed.search.starts_finished);
  first.reset();second.reset();ARCH372(running.empty()&&restored.empty());
  a::bytes wire;wire.read(good);ARCH372(wire.size==saved.storage.bytes);
  const auto framing=a::local(wire);ARCH372(framing.version==(batch==1?1u:2u)&&framing.batch==batch);
  if(batch==1){
    const auto& d=prefix.search.batch;ARCH372(!d.requested&&!d.max_cuts_used&&!d.batches_started&&!d.batches_completed&&!d.freezes&&!d.cut_replays&&!d.target_rows&&!d.copy_bytes&&!d.metadata_capacity_bytes&&!d.subtotal_capacity_bytes);
  }else{
    const auto& d=prefix.search.batch;const uint64_t expected[]{d.requested,d.max_cuts_used,d.batches_started,d.batches_completed,d.freezes,d.cut_replays,d.target_rows,d.copy_bytes,d.metadata_capacity_bytes,d.subtotal_capacity_bytes};
    ARCH372(framing.tail_count==3920&&framing.outer_cut==4008);
    for(unsigned i=0;i<10;++i)ARCH372(framing.counters[i]==expected[i]);
  }
  // Transport malformed inputs are authored without understanding or reading
  // producer fields. Every failure must leave an unavailable, retryable owner.
  const uint64_t short_sizes[]{0,7,15,wire.size/2,wire.size-1};
  for(auto size:short_sizes){
    a::truncated(wire,bad,size);reject(input.source,bad);}
  a::appended(wire,bad);reject(input.source,bad);
  {a::bytes flipped;a::clone(wire,flipped);ARCH372(flipped.size>40);flipped.data[flipped.size/2]^=0x80;flipped.write(bad);reject(input.source,bad);++checksums;}
  auto limited=a::persistence();limited.max_bytes=wire.size-1;reject(input.source,good,limited);
  limited=a::persistence();limited.max_record_bytes=1;reject(input.source,good,limited);
  limited=a::persistence();limited.work.max_work=1;reject(input.source,good,limited);
  ARCH372(loaded.storage.work>0);
  limited=a::persistence();limited.work.max_work=loaded.storage.work-1;reject(input.source,good,limited);
  {a::roles exact{};rs_local_spr_session bounded{};rs_local_spr_persistence_metrics p{};
    limited=a::persistence();limited.work.max_work=loaded.storage.work;limited.max_bytes=wire.size;
    ARCH372(bounded.restore(input.source,good,exact.budgets(),exact.options(),io,limited,p,e)&&p.storage.restored&&p.storage.work==loaded.storage.work);
    bounded.reset();ARCH372(exact.empty());}
  ogi::stop_source cancelled{};ARCH372(cancelled.request_stop());limited=a::persistence();limited.cancellation=cancelled.get_token();reject(input.source,good,limited);
  // The completed App365 original tests a role below its saved ceiling.
  // Minima do not justify rejecting a larger current provider.
  for(unsigned role=0;role<6;++role){uint64_t caps[6]{};for(auto& cap:caps)cap=64*a::mib;caps[role]-=1;reject(input.source,good,a::persistence(),caps);}
  const auto corrupt_word=[&](uint64_t offset,uint64_t value){a::bytes changed;a::clone(wire,changed);changed.set(offset,value);a::seal(changed,"L3LSPEN\0");changed.write(bad);reject(input.source,bad);};
  corrupt_word(8,0);corrupt_word(8,3);corrupt_word(160,batch==1?14:13);corrupt_word(160,15);
  corrupt_word(8+20*8,0); // Frozen WORK cannot authorize its recorded prefix.
  corrupt_word(8+26*8,0);corrupt_word(8+26*8,65);corrupt_word(8+27*8,2);
  if(batch>1){
    corrupt_word(272,0);corrupt_word(272,1);corrupt_word(272,9);corrupt_word(272,a::none);
    corrupt_word(3920,9);corrupt_word(3920,11);corrupt_word(3920,a::none);
    corrupt_word(3928,1);corrupt_word(3928,batch+1);corrupt_word(3928,a::none);
    corrupt_word(3936,batch+1);corrupt_word(3936,a::none);
    ARCH372(framing.counters[2]<a::none);corrupt_word(3952,framing.counters[2]+1);
  }
  // Changing just the version cannot relabel an unchanged legacy/extended
  // record stream. Each malformed body receives a correct fresh trailer.
  corrupt_word(8,batch==1?2:1);
  // Checkpoint pre-admission and exclusive-publication failures are pure.
  a::roles paused_roles{};rs_local_spr_session paused{};const auto held=begin(input,paused_roles,batch,paused);
  rs_local_spr_persistence_metrics denied{};
  ARCH372(!paused.checkpoint(good,io,a::persistence(),denied,e)&&!denied.storage.published);
  rs_local_spr_session_metrics after{};ARCH372(paused.inspect(after,e));a::same_progress(held,after);a::same_file(good,copy);
  limited=a::persistence();limited.max_bytes=1;ARCH372(!a::exists(byte_limited));
  ARCH372(!paused.checkpoint(byte_limited,io,limited,denied,e)&&!denied.storage.published&&!a::exists(byte_limited));
  ARCH372(paused.inspect(after,e));a::same_progress(held,after);paused.reset();ARCH372(paused_roles.empty()&&!io.current());
  ++roundtrips;return {wire.size,saved.storage.work,prefix.search.batch.max_cuts_used,prefix.search.batch.freezes};
}
}
int main(int argc,char** argv){
  ARCH372(argc==2);const auto legacy=roundtrip(argv[1],1);
  for(unsigned batch=2;batch<=8;++batch){const auto current=roundtrip(argv[1],batch);ARCH372(current.bytes==legacy.bytes+96);}
  printf("ORIGINAL App372 archive public PASS roundtrips=%llu refusals=%llu checksum_refusals=%llu literal_local_minima=%llu\n",
    (unsigned long long)roundtrips,(unsigned long long)rejections,(unsigned long long)checksums,(unsigned long long)minima);
}
