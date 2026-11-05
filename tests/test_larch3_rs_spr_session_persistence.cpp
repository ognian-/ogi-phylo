// Independent App347 resident original. Public declarations/contract and held
// fixtures only; no current persistence/workspace/grammar implementation.
#include "rs_spr_batch_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace f=rs_context_test;namespace o=rs_spr_batch_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr const char* shape="(((a,b),c),((d,e),f))";
const char* stage="setup";uint64_t lifecycles{},namespaces{},fragments{},rejections{};
[[noreturn]] void fail(const char* x,int line){fprintf(stderr,"resident SPR persistence:%d %s stage=%s\n",line,x,stage);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool same(l::rs_spr_session_handle a,l::rs_spr_session_handle b){return a.owner==b.owner&&a.generation==b.generation;}
f::domain data(){f::domain d{};d.sites=4;const uint8_t c[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};for(unsigned s=0;s<4;++s){d.reference[s]=uint8_t(s==3);for(unsigned n=0;n<6;++n)d.masks[n][s]=c[s][n];}return d;}
l::workspace_options options(storage_backend b=storage_backend::chain,uint32_t workers=1){auto v=larch3_test::options(b,workers);v.max_node_site_work=1000000000;v.tile_sites=2;return v;}
rs_spr_limits limits(){rs_spr_limits v{};v.reuse_inside=true;v.cut_batch=1;v.tile_classes=2;v.work.max_work=1000000000;return v;}
struct loaded{l::object_handle raw{};l::rs_fold_handle fold{};};
loaded load(l::workspace& w,const char* path,bool raw=false){loaded v{};error e{};l::resident_rs_fold_report r{};CHECK(w.load("raw",path,v.raw,e)&&w.create_rs_fold("carrier",v.raw,rs_normalization::input_order_left_comb,{},v.fold,r,e));if(!raw)CHECK(w.drop_graph(v.raw,e));return v;}
l::resident_rs_spr_session_report inspect(l::workspace& w,l::rs_spr_session_handle h){error e{};l::resident_rs_spr_session_report r{};CHECK(w.inspect_rs_spr_session(h,r,e)&&same(r.session,h)&&!r.published);return r;}
l::workspace_snapshot snapshot(l::workspace& w){error e{};l::workspace_snapshot s{};CHECK(w.list_objects(s,e));return s;}
void empty(l::workspace& w){const auto s=snapshot(w);CHECK(!w.object_count()&&!s.graph_count&&!s.fold_count&&!s.has_run&&!s.has_merger&&!s.has_part_bank&&!s.private_owned_bytes&&!s.private_reserved_bytes);}
void progress(const rs_spr_session_metrics& a,const rs_spr_session_metrics& b){
  CHECK(a.phase==b.phase&&a.stop==b.stop&&a.next_source==b.next_source&&a.advances==b.advances&&a.completed_batches==b.completed_batches&&a.neighborhood_complete==b.neighborhood_complete&&a.retained==b.retained);
  CHECK(a.sweep.work==b.sweep.work&&a.sweep.prepare_work==b.sweep.prepare_work&&a.sweep.seed_work==b.sweep.seed_work&&a.sweep.search_work==b.sweep.search_work&&a.sweep.cuts_completed==b.sweep.cuts_completed&&a.sweep.moves_scored==b.sweep.moves_scored&&a.sweep.target_class_cells==b.sweep.target_class_cells&&a.sweep.reuse_work==b.sweep.reuse_work&&a.sweep.reuse_copy_bytes==b.sweep.reuse_copy_bytes&&a.sweep.selected_cut==b.sweep.selected_cut&&a.sweep.selected_target==b.sweep.selected_target&&a.sweep.frozen_cache_bytes==b.sweep.frozen_cache_bytes&&a.sweep.frozen_cache_ready==b.sweep.frozen_cache_ready&&a.sweep.frozen_outside_cache_bytes==b.sweep.frozen_outside_cache_bytes&&a.sweep.frozen_outside_cache_ready==b.sweep.frozen_outside_cache_ready);
}
void held(l::workspace& w,l::rs_spr_session_handle h,const l::resident_rs_spr_session_report& before){const auto after=inspect(w,h);progress(before.progress,after.progress);CHECK(before.query.current_bytes==after.query.current_bytes&&before.query.allocations==after.query.allocations&&before.reserved_bytes==after.reserved_bytes);}
void verify(l::workspace& w,l::rs_fold_handle h){error e{};const auto* fold=w.rs_fold_view(h,e);CHECK(fold);const auto d=data();const auto truth=o::independent(o::authored_tree(shape),d);CHECK(truth.score==5&&truth.ua==1&&truth.cut==0&&truth.target==2);o::same_topology(*fold,truth.tree);CHECK(fold->observations().class_count()==3&&fold->observations().site_count()==4&&fold->observations().leaf_count()==6);for(unsigned n=0;n<6;++n)for(unsigned s=0;s<4;++s){uint8_t mask{};CHECK(fold->mask(n,s+1,mask,e)&&mask==d.masks[n][s]);}l::resident_rs_score_report scored{};CHECK(w.rs_score(h,{},scored,e)&&scored.completed&&scored.scoring.score==truth.score&&scored.scoring.ua_score==truth.ua);}
void write_fixture(const char* path,bool science=false){memory_budget mem{32*mib};graph g{};error e{};CHECK(science?larch3_test::fixture(g,{.memory=&mem},e):f::fixture(g,{.memory=&mem},e,shape,data()));CHECK(save_native(g,path,mem,e));}
// Read only public v1 count-shaped fields to lower-bound decoded plane stores.
// Zero-width/zero-word disabled planes legitimately contribute zero bytes.
uint64_t decoded_cache_payload(const char* path){
  FILE* file=fopen(path,"rb");CHECK(file&&!fseek(file,0,SEEK_END));const auto extent=ftell(file);CHECK(extent>24&&extent<65536&&!fseek(file,0,SEEK_SET));
  const auto body=uint64_t(extent)-24;uint64_t at{},payload{};
  const auto skip=[&](uint64_t count){CHECK(at<=body&&count<=body-at&&!fseek(file,long(count),SEEK_CUR));at+=count;};
  const auto u=[&](){CHECK(at<=body&&8<=body-at);unsigned char b[8]{};CHECK(fread(b,1,8,file)==8);at+=8;uint64_t value{};for(unsigned i=0;i<8;++i)value|=uint64_t(b[i])<<(8*i);return value;};
  skip(8);CHECK(u()==1&&u()==1);skip(8*8);CHECK(u()==2);skip(7*8);CHECK(u()==3&&u()==60);skip(61*8);
  CHECK(u()==4);const auto nodes=u(),leaves=u(),sites=u(),classes=u();CHECK(nodes==11&&leaves==6&&sites==4&&classes==3);skip(u());
  for(uint64_t leaf=0;leaf<leaves;++leaf)skip(u());
  for(uint64_t cls=0;cls<classes;++cls)skip(3*8+leaves);
  skip(sites*8);CHECK(u()==5&&u()==nodes);skip(nodes*6*8);const auto children=u();CHECK(children<=2*nodes);skip(children*8);const auto members=u();CHECK(members<=nodes*leaves);skip(members*8);
  for(uint64_t tag=6;tag<=7;++tag){CHECK(u()==tag);const auto width=u(),words=u();CHECK(width==0||width==2||width==8);CHECK(width||!words);CHECK(!width||words<=body/width);const auto bytes=width*words;skip(bytes);payload+=bytes;}
  CHECK(at==body&&!fclose(file));return payload;
}
void make_archive(const char* source,const char* archive,l::resident_rs_spr_persistence_report* saved=nullptr){memory_budget memory{64*mib};{l::workspace w{memory,options()};error e{};const auto c=load(w,source);l::rs_spr_session_handle h{};l::resident_rs_spr_session_report r{};l::resident_rs_spr_persistence_report p{};CHECK(w.begin_rs_spr_session("session",c.fold,limits(),h,r,e)&&w.advance_rs_spr_session(h,1,r,e)&&r.progress.phase==rs_spr_session_phase::paused&&w.checkpoint_rs_spr_session(h,archive,{},p,e));CHECK(p.persistence.completed&&p.persistence.published&&!p.persistence.restored&&p.published);if(saved)*saved=p;w.clear();empty(w);}CHECK(!memory.current());}
void lifecycle(const char* source,const char* archive,storage_backend backend,uint32_t workers){
  stage="fresh workspace restore, handles, source retirement, graph capacity and owned finish";
  const auto decoded_payload=decoded_cache_payload(archive);CHECK(decoded_payload>0);
  memory_budget memory{64*mib},foreign_memory{64*mib};
  {l::workspace w{memory,options(backend,workers)},foreign{foreign_memory,options()};error e{};const auto c=load(w,source,true);l::rs_spr_session_handle h{};l::resident_rs_spr_persistence_report p{};
    CHECK(w.restore_rs_spr_session("continued",c.fold,archive,{},h,p,e)&&same(h,p.session)&&p.persistence.restored&&p.persistence.completed&&p.persistence.integrity_checked&&p.persistence.carrier_matched&&!p.persistence.published&&p.published&&p.source_current);
    CHECK(!p.io.current_bytes&&p.io.peak_bytes==p.persistence.io_peak_bytes&&p.persistence.mapped_bytes==p.persistence.bytes&&p.persistence.bytes>0&&p.query.limit_bytes==p.persistence.saved_query_limit_bytes);
    CHECK(p.persistence.copy_bytes>=decoded_payload);
    const auto before=inspect(w,h);CHECK(before.progress.completed_batches==1&&before.progress.phase==rs_spr_session_phase::paused);
    l::resident_rs_spr_session_report zero{};CHECK(w.advance_rs_spr_session(h,0,zero,e));held(w,h,before);
    l::rs_spr_session_handle sentinel{991,nullptr};const auto old=sentinel;l::resident_rs_spr_persistence_report rejected{};
    CHECK(!w.restore_rs_spr_session("other",c.fold,archive,{},sentinel,rejected,e)&&same(sentinel,old));held(w,h,before);
    CHECK(!foreign.restore_rs_spr_session("foreign",c.fold,archive,{},sentinel,rejected,e)&&same(sentinel,old));held(w,h,before);
    CHECK(!foreign.checkpoint_rs_spr_session(h,"/unreachable/foreign",{},rejected,e)&&!foreign.drop_rs_spr_session(h,e));held(w,h,before);empty(foreign);
    CHECK(w.drop_rs_fold(c.fold,e));l::object_handle replacement{};CHECK(w.load("replacement",source,replacement,e)&&replacement.slot==c.fold.slot&&replacement.generation!=c.fold.generation);
    CHECK(!inspect(w,h).source_current&&w.drop_graph(c.raw,e)&&w.drop_graph(replacement,e));
    l::resident_rs_spr_session_report r{};CHECK(w.advance_rs_spr_session(h,none,r,e)&&r.progress.neighborhood_complete&&!r.progress.sweep.completed&&!r.progress.sweep.verified);
    l::rs_fold_handle winner{};CHECK(w.finish_rs_spr_session("winner",h,winner,r,e)&&r.published&&r.progress.sweep.completed&&r.progress.sweep.verified&&r.progress.sweep.selected_cut==0&&r.progress.sweep.selected_target==2);
    CHECK(w.drop_rs_spr_session(h,e)&&!w.inspect_rs_spr_session(h,r,e)&&!w.checkpoint_rs_spr_session(h,"/unreachable/stale",{},rejected,e));verify(w,winner);
    CHECK(w.begin_rs_spr_session("continued",winner,limits(),sentinel,r,e)&&sentinel.generation!=h.generation&&w.drop_rs_spr_session(sentinel,e));verify(w,winner);CHECK(w.drop_rs_fold(winner,e));empty(w);++lifecycles;
  }CHECK(!memory.current()&&!foreign_memory.current());
}
enum class kind{graph,fold,run,merger,bank};
struct named_owner{l::object_handle graph{};l::rs_fold_handle fold{};l::run_handle run{};l::merger_handle merger{};l::rs_part_bank_handle bank{};};
bool create(l::workspace& w,kind k,const char* name,const char* path,loaded c,l::object_handle tree,named_owner& out,error& e){switch(k){case kind::graph:return w.load(name,path,out.graph,e);case kind::fold:{l::resident_rs_fold_report r{};return w.create_rs_fold(name,c.raw,rs_normalization::input_order_left_comb,{},out.fold,r,e);}case kind::run:return w.begin_run(name,tree,larch3_test::roots,4,1,1,2718,out.run,e);case kind::merger:{l::resident_merger_begin_report r{};return w.begin_merger(name,tree,out.merger,r,e);}case kind::bank:{l::resident_rs_part_bank_report r{};l::rs_part_anchor_selector a{text("a-full-context-leaf"),3};return w.begin_rs_part_bank(name,c.fold,a,{},out.bank,r,e);}}return false;}
void remove(l::workspace& w,kind k,named_owner n){error e{};switch(k){case kind::graph:CHECK(w.drop_graph(n.graph,e));break;case kind::fold:CHECK(w.drop_rs_fold(n.fold,e));break;case kind::run:CHECK(w.retire_run(n.run,e));break;case kind::merger:{l::resident_merger_retire_report r{};CHECK(w.retire_merger(n.merger,r,e));break;}case kind::bank:CHECK(w.retire_rs_part_bank(n.bank,e));break;}}
void namespace_matrix(const char* source,const char* science,const char* archive){
  stage="restored session shared namespace in both orders";constexpr kind kinds[]{kind::graph,kind::fold,kind::run,kind::merger,kind::bank};
  for(auto k:kinds)for(unsigned order=0;order<2;++order){memory_budget memory{64*mib};{l::workspace w{memory,options()};error e{};const auto c=load(w,source,true);l::object_handle raw{},tree{};CHECK(w.load("science",science,raw,e)&&w.sample("tree",raw,1979,12,tree,e)&&w.drop_graph(raw,e));named_owner named{};l::rs_spr_session_handle h{},sentinel{887,nullptr};l::resident_rs_spr_persistence_report r{};
    if(!order){CHECK(create(w,k,"shared",source,c,tree,named,e));const auto before=snapshot(w);CHECK(!w.restore_rs_spr_session("shared",c.fold,archive,{},sentinel,r,e)&&sentinel.generation==887&&!sentinel.owner);const auto after=snapshot(w);CHECK(before.owned_bytes==after.owned_bytes&&before.reserved_bytes==after.reserved_bytes);remove(w,k,named);CHECK(w.restore_rs_spr_session("shared",c.fold,archive,{},h,r,e)&&w.drop_rs_spr_session(h,e));}
    else{CHECK(w.restore_rs_spr_session("shared",c.fold,archive,{},h,r,e));const auto before=inspect(w,h);CHECK(!create(w,k,"shared",source,c,tree,named,e));held(w,h,before);CHECK(w.drop_rs_spr_session(h,e)&&create(w,k,"shared",source,c,tree,named,e));remove(w,k,named);}
    w.clear();empty(w);++namespaces;}CHECK(!memory.current());}
}
void capacity_and_caps(const char* source,const char* archive){
  stage="standalone restore with full graph table; current work/class/tile caps";
  uint64_t source_reservation{};FILE* file=fopen(archive,"rb");CHECK(file&&!fseek(file,0,SEEK_END));const auto archive_bytes=ftell(file);CHECK(archive_bytes>0&&!fclose(file));
  {memory_budget memory{64*mib};l::workspace w{memory,options()};error e{};const auto c=load(w,source,true);source_reservation=snapshot(w).reserved_bytes;l::rs_fold_handle aliases[14]{};l::resident_rs_share_report shared{};for(unsigned i=0;i<14;++i){char label[32]{};snprintf(label,sizeof label,"alias_%u",i);CHECK(w.share_rs_fold(label,c.fold,aliases[i],shared,e));}CHECK(w.object_count()==16);l::rs_spr_session_handle h{};l::resident_rs_spr_persistence_report p{};CHECK(w.restore_rs_spr_session("restored",c.fold,archive,{},h,p,e)&&w.object_count()==16);l::resident_rs_spr_session_report r{};CHECK(w.advance_rs_spr_session(h,none,r,e));const auto before=inspect(w,h);l::rs_fold_handle held_result{991,881,nullptr};CHECK(!w.finish_rs_spr_session("winner",h,held_result,r,e)&&held_result.slot==991&&held_result.generation==881&&!held_result.owner);held(w,h,before);CHECK(w.drop_rs_fold(aliases[0],e)&&w.finish_rs_spr_session("winner",h,held_result,r,e));verify(w,held_result);w.clear();empty(w);}
  for(unsigned mode=0;mode<7;++mode){memory_budget memory{64*mib};auto opts=options();if(mode==0)--opts.max_node_site_work;if(mode==1)opts.tile_sites=1;if(mode==2)opts.max_active_sites=3;if(mode==5)++opts.score_bytes;if(mode==6)opts.aggregate_bytes=source_reservation+2*opts.score_bytes+uint64_t(archive_bytes)-1;ogi::stop_source stop{};opts.cancellation=stop.get_token();{l::workspace w{memory,opts};error e{};const auto c=load(w,source);if(mode==3)CHECK(stop.request_stop());rs_spr_persistence_limits pl{};if(mode==4)pl.work.max_work=1;const auto before=snapshot(w);l::rs_spr_session_handle h{771,nullptr};l::resident_rs_spr_persistence_report p{};CHECK(!w.restore_rs_spr_session("denied",c.fold,archive,pl,h,p,e)&&h.generation==771&&!h.owner&&!p.published&&!p.persistence.restored);l::rs_spr_session_handle absent{};CHECK(!w.lookup_rs_spr_session("denied",absent,e));const auto after=snapshot(w);CHECK(before.owned_bytes==after.owned_bytes&&before.reserved_bytes==after.reserved_bytes);w.clear();empty(w);++rejections;}CHECK(!memory.current());}
}
uint64_t occurrences(FILE* file,const char* prefix){CHECK(!fflush(file)&&!fseek(file,0,SEEK_SET));uint64_t n{};char line[16384]{};while(fgets(line,sizeof line,file))n+=!strncmp(line,prefix,strlen(prefix));CHECK(!ferror(file));return n;}
void fragmented(const char* source,const char* archive,const char* copy,storage_backend b,uint32_t workers){
  stage="fragmented restore/checkpoint grammar actions commit exactly once";memory_budget memory{64*mib},arena{16*mib};
  {l::workspace w{memory,options(b,workers)};const auto c=load(w,source);error e{};l::command_frontend front{arena};FILE* output=tmpfile();CHECK(output);l::dispatch_result dispatch{};char tail[2048]{};
    CHECK(front.begin(text("rs_spr_restore(resumed,carrier,\""),e)&&front.refine(workers,e)==l::parse_status::need_input);CHECK(!front.dispatch(w,output,dispatch,e)&&!dispatch.committed_commands);l::rs_spr_session_handle absent{};CHECK(!w.lookup_rs_spr_session("resumed",absent,e));
    CHECK(snprintf(tail,sizeof tail,"%s\");rs_spr_checkpoint(resumed,\"%s\");rs_spr_status(resumed);",archive,copy)>0);CHECK(front.append(text(tail),e)&&front.refine(workers,e)==l::parse_status::ready&&front.dispatch(w,output,dispatch,e)&&dispatch.committed_commands==3);
    l::rs_spr_session_handle h{};CHECK(w.lookup_rs_spr_session("resumed",h,e));const auto before=inspect(w,h);CHECK(!fflush(output));const auto extent=ftell(output);CHECK(extent>0);
    CHECK(front.refine(workers,e)==l::parse_status::ready&&front.dispatch(w,output,dispatch,e)&&dispatch.committed_commands==3&&!fflush(output)&&ftell(output)==extent);held(w,h,before);
    CHECK(occurrences(output,"rs_spr_restore ")==1&&occurrences(output,"rs_spr_checkpoint ")==1&&occurrences(output,"rs_spr_status ")==1);
    CHECK(w.drop_rs_fold(c.fold,e));l::resident_rs_spr_session_report r{};l::rs_fold_handle winner{};CHECK(w.advance_rs_spr_session(h,none,r,e)&&w.finish_rs_spr_session("winner",h,winner,r,e)&&w.drop_rs_spr_session(h,e));verify(w,winner);CHECK(w.drop_rs_fold(winner,e));empty(w);CHECK(!fclose(output)&&!unlink(copy));++fragments;
  }CHECK(!memory.current()&&!arena.current());
}
}
int main(){
  char source[]="/tmp/ogi-persist-source-XXXXXX",science[]="/tmp/ogi-persist-science-XXXXXX",archive[]="/tmp/ogi-persist-state-XXXXXX",copy[]="/tmp/ogi-persist-copy-XXXXXX";char* paths[]{source,science,archive,copy};for(auto* p:paths){const auto fd=mkstemp(p);CHECK(fd>=0&&!close(fd)&&!unlink(p));}write_fixture(source);write_fixture(science,true);make_archive(source,archive);
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};for(auto b:backends)for(auto n:workers){lifecycle(source,archive,b,n);fragmented(source,archive,copy,b,n);}namespace_matrix(source,science,archive);capacity_and_caps(source,archive);CHECK(!unlink(source)&&!unlink(science)&&!unlink(archive));
  printf("resident SPR persistence lifecycles=%llu namespaces=%llu fragmented=%llu rejected=%llu\n",(unsigned long long)lifecycles,(unsigned long long)namespaces,(unsigned long long)fragments,(unsigned long long)rejections);
}
