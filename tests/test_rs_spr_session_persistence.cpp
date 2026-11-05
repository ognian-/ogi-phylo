// Independent App347 original: public declarations/wire contract and held
// exhaustive prune/graft/state fixtures only. No selected producer bodies.
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi/coro/stop_token.hpp>
#include <ogi/new.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace f=rs_context_test;namespace o=rs_spr_batch_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,query_cap=16*mib;
constexpr const char* shape="(((a,b),c),((d,e),f))";
const char* stage="setup";uint64_t roundtrips{},rejections{},corruptions{};
[[noreturn]] void fail(const char* x,int line){fprintf(stderr,"SPR persistence:%d %s stage=%s\n",line,x,stage);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
f::domain data(unsigned variant=0){
  f::domain d{};d.sites=4;
  const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};
  for(unsigned s=0;s<4;++s){d.reference[s]=uint8_t(s==3);for(unsigned l=0;l<6;++l)d.masks[l][s]=columns[s][l];}
  if(variant==1)d.masks[0][0]=15;
  if(variant==2)d.reference[0]=3;
  if(variant==3)d.sites=3;
  if(variant==4)for(unsigned s=0;s<4;++s)for(unsigned l=0;l<6;++l)d.masks[l][s]=15;
  return d;
}
void build(rs_fold& fold,memory_budget& owner,const f::domain& d,const char* topology=shape){
  memory_budget raw{16*mib};graph g{};error e{};rs_fold_metrics m{};
  CHECK(f::fixture(g,{.memory=&raw},e,topology,d));
  CHECK(fold.initialize(g,{.memory=&owner,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},m,e));
}
void retire_source(rs_fold& fold){
  auto* place=&fold;fold.~rs_fold();::new(static_cast<void*>(place)) rs_fold{};
  CHECK(!fold.usable());
}
rs_spr_limits limits(uint64_t batch=1,uint64_t cap=1000000000){
  rs_spr_limits l{};l.reuse_inside=true;l.cut_batch=batch;l.tile_classes=2;l.work.max_work=cap;return l;
}
void name(char* out,size_t n,const char* dir,const char* label,uint64_t serial){
  CHECK(snprintf(out,n,"%s/%s-%llu",dir,label,(unsigned long long)serial)>0);
}
struct bytes{unsigned char value[65536]{};size_t size{};};
bytes read(const char* path){bytes b{};FILE* p=fopen(path,"rb");CHECK(p);b.size=fread(b.value,1,sizeof b.value,p);CHECK(b.size&&b.size<sizeof b.value&&!ferror(p)&&feof(p)&&!fclose(p));return b;}
void write(const char* path,const bytes& b){FILE* p=fopen(path,"wb");CHECK(p&&fwrite(b.value,1,b.size,p)==b.size&&!fclose(p));}
bool equal(const bytes& a,const bytes& b){return a.size==b.size&&!memcmp(a.value,b.value,a.size);}
uint64_t get(const bytes& b,size_t at){CHECK(at<=b.size&&8<=b.size-at);uint64_t v{};for(unsigned i=0;i<8;++i)v|=uint64_t(b.value[at+i])<<(8*i);return v;}
void put(bytes& b,size_t at,uint64_t v){CHECK(at<=b.size&&8<=b.size-at);for(unsigned i=0;i<8;++i)b.value[at+i]=uint8_t(v>>(8*i));}
void seal(bytes& b){CHECK(b.size>=24);uint64_t h=14695981039346656037ULL;for(size_t i=0;i<b.size-24;++i){h^=b.value[i];h*=1099511628211ULL;}put(b,b.size-24,b.size-24);put(b,b.size-16,h);}
// Public v1 framing only: tag, then fixed/count-shaped contents (no TLV size).
struct layout{size_t tag1{},tag2{},tag3{},flags{},tag4{},tag5{},inside{},outside{};};
layout locate(const bytes& b){
  layout x{};size_t p=16;auto u=[&](){const auto v=get(b,p);p+=8;return v;};
  x.tag1=p;CHECK(u()==1);p+=8*8;x.tag2=p;CHECK(u()==2);p+=7*8;
  x.tag3=p;CHECK(u()==3&&u()==60);p+=60*8;x.flags=p;(void)u();
  x.tag4=p;CHECK(u()==4);const auto nodes=u(),leaves=u(),sites=u(),classes=u();
  CHECK(nodes==11&&leaves==6&&sites<=8&&classes<=8);const auto identity=u();CHECK(identity<=b.size-p);p+=size_t(identity);
  for(uint64_t l=0;l<leaves;++l){const auto n=u();CHECK(n<=b.size-p);p+=size_t(n);}
  for(uint64_t c=0;c<classes;++c)p+=3*8+size_t(leaves);
  p+=size_t(sites)*8;x.tag5=p;CHECK(u()==5);const auto n=u();CHECK(n==nodes);p+=size_t(n)*6*8;
  const auto children=u();CHECK(children<=2*nodes);p+=size_t(children)*8;
  const auto members=u();CHECK(members<=nodes*leaves);p+=size_t(members)*8;
  x.inside=p;CHECK(u()==6);auto width=u(),count=u();CHECK(width==0||width==2||width==8);CHECK(count<=b.size);p+=size_t(width*count);
  x.outside=p;CHECK(u()==7);width=u();count=u();CHECK(width==0||width==2||width==8);CHECK(count<=b.size);p+=size_t(width*count);
  CHECK(p+24==b.size);return x;
}
uint64_t decoded_cache_payload(const bytes& b){
  const auto x=locate(b);uint64_t bytes{};const size_t sections[]{x.inside,x.outside};
  for(auto section:sections){const auto width=get(b,section+8),words=get(b,section+16);CHECK(width||!words);CHECK(!width||words<=b.size/width);bytes+=width*words;}
  return bytes;
}
#define COUNTERS(F) F(nodes) F(classes) F(sites) F(logical_leaves) F(cuts) F(moves) \
 F(cuts_started) F(cuts_completed) F(moves_scored) F(classes_completed) F(tiles) F(max_tile_classes) \
 F(inside_node_class_cells) F(outside_node_class_cells) F(target_class_cells) F(reuse_batch_capacity) \
 F(reuse_batches) F(reuse_positive_cuts) F(reuse_scalar_cells) F(reuse_scalar_bytes) F(reuse_buffer_bytes) \
 F(frozen_tiles) F(frozen_node_class_cells) F(patched_node_class_cells) F(reused_message_reads) F(patched_message_reads) \
 F(frozen_cache_bytes) F(frozen_cache_hits) F(frozen_cache_init_work) F(frozen_cache_encode_work) \
 F(frozen_outside_cache_bytes) F(frozen_outside_cache_init_work) F(frozen_outside_cache_encode_work) \
 F(frozen_outside_cache_word_bytes) F(frozen_outside_node_class_cells) F(frozen_outside_reuse_cells) \
 F(reuse_plan_replays) F(reuse_plan_work) F(reuse_patch_work) F(reuse_copy_bytes) F(reuse_work) \
 F(work) F(prepare_work) F(search_work) F(seed_work) F(seed_score) F(seed_ua_score) F(selected_cut) F(selected_target) \
 F(winner_attempts) F(winner_verified) F(winner_work) F(winner_score_work) F(winner_materialized_nodes) \
 F(winner_topology_copy_bytes) F(materialized_nodes) F(materialized_clade_members) F(topology_copy_bytes) F(score) F(ua_score)
void same(const rs_spr_session_metrics& a,const rs_spr_session_metrics& b){
  CHECK(a.phase==b.phase&&a.stop==b.stop&&a.next_source==b.next_source&&a.advances==b.advances&&a.completed_batches==b.completed_batches&&a.neighborhood_complete==b.neighborhood_complete&&a.retained==b.retained&&a.retained_is_seed==b.retained_is_seed&&a.retained_score==b.retained_score&&a.retained_ua_score==b.retained_ua_score&&a.stop_error.code==b.stop_error.code&&a.stop_error.offset==b.stop_error.offset);
#define FIELD(n) CHECK(a.sweep.n==b.sweep.n);
  COUNTERS(FIELD)
#undef FIELD
  CHECK(a.sweep.frozen_cache_ready==b.sweep.frozen_cache_ready&&a.sweep.frozen_outside_cache_ready==b.sweep.frozen_outside_cache_ready);
  CHECK(a.sweep.prepared==b.sweep.prepared&&a.sweep.seed_verified==b.sweep.seed_verified&&a.sweep.reuse_enabled==b.sweep.reuse_enabled&&a.sweep.completed==b.sweep.completed&&a.sweep.verified==b.sweep.verified&&a.sweep.improved==b.sweep.improved&&a.sweep.plateau==b.sweep.plateau&&a.sweep.no_eligible==b.sweep.no_eligible&&a.sweep.cancelled==b.sweep.cancelled&&a.sweep.verification.work==b.sweep.verification.work);
}
rs_spr_session_metrics inspect(const rs_spr_session& s){rs_spr_session_metrics m{};error e{};CHECK(s.inspect(m,e));return m;}
void witness(const rs_fold& fold,const f::domain& d,const o::numeric& tree,uint64_t total,uint64_t ua){
  CHECK(fold.usable());o::same_topology(fold,tree);CHECK(o::full_assignments(tree,d).total==total&&o::full_assignments(tree,d).ua==ua);
  CHECK(fold.observations().class_count()==o::class_count(d,tree.leaves));
  error e{};for(unsigned l=0;l<tree.leaves;++l){char expected[64]{};const auto length=snprintf(expected,sizeof expected,"%c-full-context-leaf",'a'+l);CHECK(length>0&&fold.name(l).size==unsigned(length)&&!memcmp(fold.name(l).data,expected,size_t(length)));for(uint64_t s=0;s<d.sites;++s){uint8_t mask{};CHECK(fold.mask(l,s+1,mask,e)&&mask==d.masks[l][s]);const auto* cls=fold.observations().class_info(fold.observations().site_class(s+1));CHECK(cls&&cls->reference==d.reference[s]);}}
  memory_budget q{8*mib};rs_score_metrics m{};CHECK(fold.score({},m,e,&q)&&m.completed&&m.score==total&&m.ua_score==ua&&!q.current());
}
void report(const rs_spr_persistence_metrics& p,bool restored,size_t size,uint64_t cap){
  CHECK(p.attempted&&p.completed&&p.restored==restored&&p.published==!restored&&!p.cancelled&&p.bytes==size&&p.saved_query_limit_bytes==query_cap);
  CHECK(p.integrity_checked==restored&&p.carrier_matched==restored&&p.mapped_bytes==(restored?size:0));
  CHECK(p.work==p.identity_work+p.structure_work+p.cache_work+p.io_work+p.rebuild_work&&p.work<=100000000);
  CHECK(p.search_limits.work.max_work==cap&&p.search_limits.reuse_inside&&p.io_peak_bytes<=16*mib&&p.query_peak_bytes<=query_cap);
  CHECK(p.session.phase==rs_spr_session_phase::paused&&!p.session.neighborhood_complete&&!p.session.retained&&!p.session.sweep.completed&&!p.session.sweep.verified);
}
void roundtrip(const char* dir,uint64_t serial,unsigned variant,uint64_t batch,uint64_t chunk){
  stage="exact saved prefix and suffix against independent weighted/mask/tie oracle";
  const auto d=data(variant);const auto seed=o::authored_tree(shape);const auto truth=o::independent(seed,d);
  if(!variant)CHECK(truth.baseline==7&&truth.baseline_ua==1&&truth.score==5&&truth.ua==1&&truth.cut==0&&truth.target==2);
  memory_budget owner{16*mib},fresh_owner{16*mib},q1{query_cap},q2{query_cap},qc{query_cap},io{16*mib},out1{16*mib},out2{16*mib};
  {rs_fold source{},fresh{};build(source,owner,d);build(fresh,fresh_owner,d);rs_spr_session saved{},resumed{},control{};error e{};rs_spr_session_metrics a{},b{};
    const auto l=limits(batch);CHECK(saved.begin(source,q1,l,a,e)&&control.begin(source,qc,l,b,e));same(a,b);
    CHECK(saved.advance(1,a,e)&&control.advance(1,b,e));same(a,b);CHECK(a.phase==rs_spr_session_phase::paused&&a.completed_batches==1);
    const auto live=q1.current(),allocations=q1.allocation_count();char archive[512]{};name(archive,sizeof archive,dir,"valid",serial);
    rs_spr_persistence_metrics written{};CHECK(saved.checkpoint(archive,io,{},written,e));const auto file=read(archive);const auto decoded_payload=decoded_cache_payload(file);if(serial==1)CHECK(decoded_payload>0);report(written,false,file.size,l.work.max_work);same(written.session,a);same(inspect(saved),a);
    CHECK(q1.current()==live&&q1.allocation_count()==allocations&&!io.current()&&!io.scratch_current());
    rs_spr_persistence_metrics denied{};CHECK(!saved.checkpoint(archive,io,{},denied,e)&&e.code==errc::io&&equal(file,read(archive)));same(inspect(saved),a);
    saved.reset();CHECK(!q1.current());retire_source(source);rs_spr_persistence_metrics loaded{};e={};
    CHECK(resumed.restore(fresh,archive,q2,io,{},loaded,e));CHECK(loaded.copy_bytes>=decoded_payload);report(loaded,true,file.size,l.work.max_work);same(loaded.session,a);same(inspect(resumed),a);
    CHECK(!io.current()&&!io.scratch_current());retire_source(fresh);
    while(a.phase==rs_spr_session_phase::paused){CHECK(resumed.advance(chunk,a,e)&&control.advance(chunk,b,e));same(a,b);}
    CHECK(a.phase==rs_spr_session_phase::scanned&&a.neighborhood_complete&&!a.sweep.verified);
    rs_fold first{},second{};CHECK(resumed.finish(first,{.memory=&out1},a,e)&&control.finish(second,{.memory=&out2},b,e));same(a,b);
    CHECK(a.sweep.completed&&a.sweep.verified&&a.retained_score==truth.score&&a.retained_ua_score==truth.ua&&a.sweep.selected_cut==truth.cut&&a.sweep.selected_target==truth.target);
    witness(first,d,truth.tree,truth.score,truth.ua);witness(second,d,truth.tree,truth.score,truth.ua);
    char ineligible[512]{};name(ineligible,sizeof ineligible,dir,"finished",serial);CHECK(!resumed.checkpoint(ineligible,io,{},loaded,e)&&e.code==errc::invalid_graph&&access(ineligible,F_OK));same(inspect(resumed),a);
    resumed.reset();control.reset();CHECK(!q2.current()&&!qc.current());CHECK(!unlink(archive));++roundtrips;
  }CHECK(!owner.current()&&!fresh_owner.current()&&!out1.current()&&!out2.current());
}
void failure_matrix(const char* dir){
  stage="observational save, atomic failed restore, separate limits and malformed wire";
  memory_budget owner{16*mib},q{query_cap},io{16*mib};rs_fold source{};build(source,owner,data());rs_spr_session session{};error e{};rs_spr_session_metrics m{};CHECK(session.begin(source,q,limits(),m,e));
  char archive[512]{},bad[512]{},absent[512]{};name(archive,sizeof archive,dir,"failure-source",0);name(bad,sizeof bad,dir,"bad",0);name(absent,sizeof absent,dir,"absent",0);
  rs_spr_persistence_metrics p{};CHECK(!session.checkpoint(absent,io,{},p,e)&&e.code==errc::invalid_graph&&access(absent,F_OK));same(inspect(session),m);
  CHECK(session.advance(1,m,e)&&session.checkpoint(archive,io,{},p,e));const auto successful_io_work=p.work;CHECK(successful_io_work>1);const auto good=read(archive);const auto map=locate(good);const auto initial=inspect(session);
  for(unsigned mode=0;mode<6;++mode){rs_spr_persistence_limits l{};memory_budget tiny{1};ogi::stop_source stop{};
    if(mode==0)l.work.max_work=1;if(mode==1)l.max_bytes=1;if(mode==2)l.max_record_bytes=1;
    if(mode==3){CHECK(stop.request_stop());l.cancellation=stop.get_token();}
    if(mode==5)l.work.max_work=successful_io_work-1;
    e={};CHECK(!session.checkpoint(absent,mode==4?tiny:io,l,p,e)&&e.code==errc::resource_limit&&!p.completed&&!p.published&&access(absent,F_OK));
    CHECK(p.cancelled==(mode==3));if(mode==5)CHECK(p.temporary_created);same(inspect(session),initial);CHECK(!io.current()&&!tiny.current());++rejections;
  }
  e={};CHECK(!session.checkpoint(absent,q,{},p,e)&&e.code==errc::invalid_graph);same(inspect(session),initial);
  e={};CHECK(!session.checkpoint(absent,owner,{},p,e)&&e.code==errc::invalid_graph);same(inspect(session),initial);
  auto reject=[&](const char* path,rs_spr_persistence_limits l,errc expected,uint64_t qcap=query_cap,unsigned alias=0,bool cancelled=false){
    memory_budget rq{qcap},ri{16*mib};rs_spr_session restored{};rs_spr_persistence_metrics r{};r.completed=r.restored=true;r.session.advances=999;error err{};
    CHECK(!restored.restore(source,path,rq,alias?rq:ri,l,r,err)&&err.code==expected&&!r.completed&&!r.restored&&r.cancelled==cancelled&&r.session.phase==rs_spr_session_phase::unavailable&&!rq.current()&&!ri.current());
    rs_spr_session_metrics empty{};CHECK(!restored.inspect(empty,err));++rejections;
  };
  reject(archive,{},errc::resource_limit,query_cap-1);reject(archive,{},errc::resource_limit,query_cap+1);reject(archive,{},errc::invalid_graph,query_cap,1);
  {memory_budget rq{query_cap};rs_spr_session restored{};const auto held_owner=owner.current();e={};CHECK(!restored.restore(source,archive,rq,owner,{},p,e)&&e.code==errc::invalid_graph&&!rq.current()&&owner.current()==held_owner);++rejections;}
  {memory_budget rq{query_cap},tiny_io{1};rs_spr_session restored{};e={};CHECK(restored.restore(source,archive,rq,tiny_io,{},p,e)&&p.completed&&p.restored&&p.integrity_checked&&p.carrier_matched&&!p.io_peak_bytes&&!tiny_io.current()&&!tiny_io.peak()&&p.bytes==good.size&&p.mapped_bytes==good.size&&p.copy_bytes>=decoded_cache_payload(good));same(p.session,initial);same(inspect(restored),initial);restored.reset();CHECK(!rq.current()&&!tiny_io.current());}
  for(unsigned mode=0;mode<4;++mode){rs_spr_persistence_limits l{};ogi::stop_source stop{};
    if(mode==0)l.work.max_work=1;if(mode==1)l.max_bytes=good.size-1;if(mode==2)l.max_record_bytes=1;
    if(mode==3){CHECK(stop.request_stop());l.cancellation=stop.get_token();}reject(archive,l,errc::resource_limit,query_cap,0,mode==3);
  }
  for(unsigned variant=1;variant<=3;++variant){memory_budget other_owner{16*mib},rq{query_cap},ri{16*mib};rs_fold other{};build(other,other_owner,data(variant));rs_spr_session restored{};e={};CHECK(!restored.restore(other,archive,rq,ri,{},p,e)&&e.code==errc::malformed&&!rq.current()&&!ri.current());++rejections;}
  {memory_budget other_owner{16*mib},rq{query_cap},ri{16*mib};rs_fold other{};build(other,other_owner,data(),"(((a,c),b),((d,e),f))");rs_spr_session restored{};e={};CHECK(!restored.restore(other,archive,rq,ri,{},p,e)&&e.code==errc::malformed&&!rq.current()&&!ri.current());++rejections;}
  for(unsigned kind=0;kind<17;++kind){bytes changed=good;
    if(kind==0)changed.size=7;
    if(kind==1)--changed.size;
    if(kind==2)changed.value[changed.size++]=0;
    if(kind==3)changed.value[24]^=1; // checksum mismatch, no reseal
    if(kind==4){put(changed,8,2);seal(changed);}
    if(kind==5){put(changed,map.tag1,2);seal(changed);}
    if(kind==6){put(changed,map.tag3+8,59);seal(changed);}
    if(kind==7){put(changed,map.flags,get(changed,map.flags)|128);seal(changed);}
    if(kind==8){put(changed,map.tag3+16,12);seal(changed);}
    if(kind==9){put(changed,map.tag2+16,none);seal(changed);}
    if(kind==10){put(changed,map.inside+8,3);seal(changed);}
    if(kind==11){put(changed,map.outside+8,3);seal(changed);}
    if(kind==12){CHECK(get(changed,map.inside+8)==2&&get(changed,map.inside+16)>0);changed.value[map.inside+24]=changed.value[map.inside+25]=0;seal(changed);}
    if(kind==13){put(changed,map.tag3+16+8,4);seal(changed);}
    if(kind==14){size_t p=map.tag4+40;const auto identity=get(changed,p);p+=8+size_t(identity);CHECK(get(changed,p)>0);p+=8;CHECK(p<changed.size-24);changed.value[p]^=1;seal(changed);}
    if(kind==15){CHECK(changed.size+1<sizeof changed.value);memmove(changed.value+changed.size-23,changed.value+changed.size-24,24);changed.value[changed.size-24]=0;++changed.size;seal(changed);}
    if(kind==16)put(changed,changed.size-24,changed.size-23);
    write(bad,changed);reject(bad,{},errc::malformed);CHECK(equal(changed,read(bad)));++corruptions;
  }
  // A successful restore cannot overwrite even an initialized owner.
  {memory_budget rq{query_cap},ri{16*mib};rs_spr_session restored{};CHECK(restored.restore(source,archive,rq,ri,{},p,e));const auto before=inspect(restored);CHECK(!restored.restore(source,archive,rq,ri,{},p,e)&&e.code==errc::invalid_graph);same(before,inspect(restored));}
  CHECK(session.advance(none,m,e)&&m.phase==rs_spr_session_phase::scanned);CHECK(!session.checkpoint(absent,io,{},p,e)&&e.code==errc::invalid_graph&&access(absent,F_OK));same(inspect(session),m);
  CHECK(!unlink(archive)&&!unlink(bad));session.reset();retire_source(source);CHECK(!q.current()&&!io.current()&&!owner.current());
}
void frozen_cap(const char* dir){
  stage="persistence never refuels frozen work; hard-stop suffix retains verified seed";
  memory_budget owner{16*mib},probe_q{query_cap},q{query_cap},rq{query_cap},io{16*mib},out{16*mib};rs_fold source{};const auto d=data();build(source,owner,d);error e{};rs_spr_session_metrics m{};
  rs_spr_session probe{};CHECK(probe.begin(source,probe_q,limits(),m,e)&&probe.advance(1,m,e));const auto cap=m.sweep.work+1;probe.reset();
  rs_spr_session original{},restored{};CHECK(original.begin(source,q,limits(1,cap),m,e)&&original.advance(1,m,e)&&m.phase==rs_spr_session_phase::paused);const auto before=m;
  char archive[512]{};name(archive,sizeof archive,dir,"frozen",0);rs_spr_persistence_metrics p{};CHECK(original.checkpoint(archive,io,{},p,e)&&p.search_limits.work.max_work==cap);original.reset();
  CHECK(restored.restore(source,archive,rq,io,{},p,e));same(p.session,before);CHECK(p.search_limits.work.max_work==cap&&p.work>0);
  CHECK(restored.advance(none,m,e)&&m.phase==rs_spr_session_phase::stopped&&m.stop==rs_spr_session_stop::resource_limit&&m.sweep.work<=cap);
  char stopped[512]{};name(stopped,sizeof stopped,dir,"stopped",0);const auto halted=m;CHECK(!restored.checkpoint(stopped,io,{},p,e)&&e.code==errc::invalid_graph&&access(stopped,F_OK));same(inspect(restored),halted);
  rs_fold result{};CHECK(restored.finish(result,{.memory=&out},m,e)&&m.retained_is_seed&&!m.sweep.completed&&!m.sweep.plateau);const auto seed=o::authored_tree(shape);const auto truth=o::full_assignments(seed,d);witness(result,d,seed,truth.total,truth.ua);CHECK(!unlink(archive));
}
// Optional producer for the CLI parent. Exactly argc4: executable,
// --archive-producer, independently authored input PB, exclusive archive path.
// It saves genuine paused computation, without modifying an archive's history.
int archive_producer(const char* input_path,const char* archive_path){
  stage="public API produces genuine low-search-cap archive under larger persistence allowance";
  constexpr uint64_t cli_query_cap=8*mib;
  memory_budget raw_memory{16*mib},owner{16*mib},query{cli_query_cap},io{16*mib};
  uint64_t cap{},prefix_work{},persistence_work{},extent{},seed_total{},seed_ua{};
  {input_source input{};graph raw{};rs_fold carrier{};error e{};rs_fold_metrics built{};const load_options raw_options{.memory=&raw_memory};
    CHECK(input.open(input_path,{},raw_memory,e)&&load_native(input.view(),raw_options,raw,e)&&finalize_graph(raw,raw_options,e)&&validate_semantics(raw,raw_options,e));
    CHECK(carrier.initialize(raw,{.memory=&owner},rs_normalization::input_order_left_comb,{},built,e));
    rs_spr_session probe{};rs_spr_session_metrics m{};CHECK(probe.begin(carrier,query,limits(),m,e)&&probe.advance(1,m,e)&&m.phase==rs_spr_session_phase::paused&&m.completed_batches==1);
    cap=m.sweep.work+1;probe.reset();CHECK(!query.current());
    rs_spr_session actual{};CHECK(actual.begin(carrier,query,limits(1,cap),m,e)&&actual.advance(1,m,e)&&m.phase==rs_spr_session_phase::paused&&m.completed_batches==1&&m.sweep.work<cap);
    const auto before=m;rs_spr_persistence_metrics p{};CHECK(actual.checkpoint(archive_path,io,{},p,e)&&p.completed&&p.published&&!p.restored&&p.search_limits.work.max_work==cap&&p.saved_query_limit_bytes==cli_query_cap);
    same(p.session,before);same(inspect(actual),before);CHECK(!io.current());prefix_work=m.sweep.work;persistence_work=p.work;extent=p.bytes;seed_total=m.sweep.seed_score;seed_ua=m.sweep.seed_ua_score;
    actual.reset();CHECK(!query.current());
  }CHECK(!raw_memory.current()&&!owner.current()&&!query.current()&&!io.current());
  printf("{\"status\":\"SAVED_GENUINE_PAUSED_LOW_CAP\",\"search_max_work\":%llu,\"search_work\":%llu,\"persistence_work\":%llu,\"saved_query_limit_bytes\":%llu,\"bytes\":%llu,\"seed_total\":%llu,\"seed_ua\":%llu}\n",(unsigned long long)cap,(unsigned long long)prefix_work,(unsigned long long)persistence_work,(unsigned long long)cli_query_cap,(unsigned long long)extent,(unsigned long long)seed_total,(unsigned long long)seed_ua);
  return 0;
}
}
int main(int argc,char** argv){
  if(argc==4&&!strcmp(argv[1],"--archive-producer"))return archive_producer(argv[2],argv[3]);
  CHECK(argc==1);
  char directory[]="/tmp/ogi-spr-persistence-XXXXXX";CHECK(mkdtemp(directory));uint64_t serial{};
  constexpr unsigned variants[]{0,4};constexpr uint64_t batches[]{1,2},chunks[]{1,2,7,none};
  for(unsigned variant:variants)for(uint64_t batch:batches)for(uint64_t chunk:chunks)roundtrip(directory,++serial,variant,batch,chunk);
  failure_matrix(directory);frozen_cap(directory);CHECK(!rmdir(directory));
  printf("SPR persistence roundtrips=%llu rejected=%llu malformed=%llu\n",(unsigned long long)roundtrips,(unsigned long long)rejections,(unsigned long long)corruptions);
}
