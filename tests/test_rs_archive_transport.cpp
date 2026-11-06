#include "rs_spr_batch_fixture.hpp"
#include "rs_chart_optimize_fixture.hpp"
#include "rs_checkpoint_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_spr_descent_session.hpp>
#include <ogi_phylo/rs_chart_session.hpp>
#include <ogi/new.hpp>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

extern "C" int __real_mkstemp(char*);
extern "C" int __real_open(const char*,int,...);
extern "C" ssize_t __real_write(int,const void*,size_t);
extern "C" int __real_close(int);
extern "C" void* __real_mmap(void*,size_t,int,int,int,off_t);
extern "C" int __real_munmap(void*,size_t);

namespace {
using namespace ogi_phylo;
namespace sf=rs_context_test;
namespace so=rs_spr_batch_test;
namespace cf=rs_chart_test;
namespace cb=rs_scaffold_test;
constexpr uint64_t mib=uint64_t{1}<<20,capacity=16*mib,search_cap=1000000000,none=__UINT64_MAX__;
const char* stage="entry";
uint64_t saves{},restores{},denials{},framed{},whole_checks{};
[[noreturn]] void failed(const char* expression,int line){
  fprintf(stderr,"archive transport:%d %s stage=%s saves=%llu restores=%llu denials=%llu\n",line,expression,stage,
          (unsigned long long)saves,(unsigned long long)restores,(unsigned long long)denials);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)

struct io_trace {
  bool active{},saving{},close_error{};
  const char* read_path{};
  int descriptor{-1};
  uint64_t writes{},written{},interrupts{},partials{},maps{},unmaps{},closes{};
  uint64_t fail_after{none};size_t max_piece{};unsigned interrupt_left{};
  void* mapping{};size_t mapped_bytes{};char order[8]{};unsigned order_size{};
} trace;
void mark(char value){CHECK(trace.order_size<sizeof trace.order);trace.order[trace.order_size++]=value;}
void saving(bool close_error=false,uint64_t fail_after=none){
  trace={};trace.active=trace.saving=true;trace.close_error=close_error;
  trace.interrupt_left=1;trace.max_piece=7;trace.fail_after=fail_after;
}
void reading(const char* path,bool close_error=false){
  trace={};trace.active=true;trace.read_path=path;trace.close_error=close_error;
}
io_trace stop(){trace.active=false;return trace;}
void mapped_and_retired(const io_trace& observed){
  CHECK(observed.maps==1&&observed.unmaps==1&&observed.closes==1&&observed.mapped_bytes);
  CHECK(observed.order_size==2&&observed.order[0]=='U'&&observed.order[1]=='C');
}
void drained(const memory_budget& memory){CHECK(!memory.current()&&!memory.scratch_current());}
void retire(rs_fold& f){auto* place=&f;f.~rs_fold();::new(static_cast<void*>(place))rs_fold{};CHECK(!f.usable());}

struct files {
  char directory[80]{"/tmp/ogi-rs-binary-transport-XXXXXX"};
  files(){CHECK(mkdtemp(directory));}
  ~files(){CHECK(rs_checkpoint_test::directory_entries(directory)==0);CHECK(!rmdir(directory));}
  void path(char (&out)[256],const char* name)const{
    const auto n=snprintf(out,sizeof out,"%s/%s",directory,name);CHECK(n>0&&size_t(n)<sizeof out);
  }
};
struct blob {uint8_t bytes[65536]{};size_t size{};};
blob read_file(const char* path){
  blob out{};const int fd=__real_open(path,O_RDONLY|O_CLOEXEC);CHECK(fd>=0);
  struct stat info{};CHECK(!fstat(fd,&info)&&S_ISREG(info.st_mode)&&info.st_size>0&&uint64_t(info.st_size)<=sizeof out.bytes);
  out.size=size_t(info.st_size);size_t at{};
  while(at<out.size){const auto n=read(fd,out.bytes+at,out.size-at);if(n<0&&errno==EINTR)continue;CHECK(n>0);at+=size_t(n);}
  uint8_t extra{};CHECK(read(fd,&extra,1)==0&&!__real_close(fd));return out;
}
void write_file(const char* path,const blob& b){
  const int fd=__real_open(path,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);CHECK(fd>=0);size_t at{};
  while(at<b.size){const auto n=__real_write(fd,b.bytes+at,b.size-at);if(n<0&&errno==EINTR)continue;CHECK(n>0);at+=size_t(n);}
  CHECK(!__real_close(fd));
}
bool equal(const blob& a,const blob& b){return a.size==b.size&&!memcmp(a.bytes,b.bytes,a.size);}
uint64_t u64(const blob& b,size_t at){
  CHECK(at<=b.size&&8<=b.size-at);uint64_t v{};for(unsigned i=0;i<8;++i)v|=uint64_t(b.bytes[at+i])<<(8*i);return v;
}
void put(blob& b,size_t at,uint64_t value){CHECK(at<=b.size&&8<=b.size-at);for(unsigned i=0;i<8;++i)b.bytes[at+i]=uint8_t(value>>(8*i));}
uint64_t fnv(const uint8_t* p,size_t n){uint64_t hash=14695981039346656037ULL;for(size_t i=0;i<n;++i){hash^=p[i];hash*=1099511628211ULL;}return hash;}
void seal(blob& b){CHECK(b.size>=24);put(b,b.size-24,b.size-24);put(b,b.size-16,fnv(b.bytes,b.size-24));}
void framing(const blob& b,const char* header,const char* end){
  CHECK(b.size>=40&&!memcmp(b.bytes,header,8)&&u64(b,8)==1&&!memcmp(b.bytes+b.size-8,end,8));
  CHECK(u64(b,b.size-24)==b.size-24&&u64(b,b.size-16)==fnv(b.bytes,b.size-24));++framed;
}
uint64_t take(const blob& b,size_t& at){const auto v=u64(b,at);at+=8;return v;}
void bytes(const blob& b,size_t& at,uint64_t count){CHECK(at<=b.size&&count<=b.size-at);at+=size_t(count);}
void identity(const blob& b,size_t& at,uint64_t expected_nodes,uint64_t expected_leaves,uint64_t expected_sites){
  const auto nodes=take(b,at),leaves=take(b,at),sites=take(b,at),classes=take(b,at);
  CHECK(nodes==expected_nodes&&leaves==expected_leaves&&sites==expected_sites&&classes==3);
  const auto n=take(b,at);bytes(b,at,n);
  for(uint64_t i=0;i<leaves;++i){const auto length=take(b,at);bytes(b,at,length);}
  for(uint64_t c=0;c<classes;++c){CHECK(take(b,at)>=1);CHECK(take(b,at)>0);CHECK(take(b,at)<4);bytes(b,at,leaves);}
  bytes(b,at,8*sites);
}
size_t spr_payload(const blob& b,size_t at){
  CHECK(take(b,at)==1);bytes(b,at,8*8);CHECK(take(b,at)==2);bytes(b,at,7*8);
  CHECK(take(b,at)==3&&take(b,at)==60);bytes(b,at,61*8);
  CHECK(take(b,at)==4);identity(b,at,11,6,4);
  CHECK(take(b,at)==5&&take(b,at)==11);bytes(b,at,11*6*8);
  auto count=take(b,at);CHECK(count<=22);bytes(b,at,count*8);
  count=take(b,at);CHECK(count<=66);bytes(b,at,count*8);
  uint64_t cache_bytes{};
  for(unsigned side=0;side<2;++side){CHECK(take(b,at)==6+side);const auto width=take(b,at),words=take(b,at);
    CHECK(width==0||width==2||width==8);CHECK(width||!words);CHECK(!width||words<=b.size/width);
    if(!side)CHECK(width==2&&words>0);
    cache_bytes+=width*words;bytes(b,at,width*words);
  }
  CHECK(cache_bytes>0);return at;
}
void spr_wire(const blob& b){framing(b,"L3SPRST","L3SPEND");CHECK(spr_payload(b,16)+24==b.size);}
void descent_wire(const blob& b){
  framing(b,"L3DESCT","L3DESEN");size_t at=16;
  CHECK(take(b,at)==1);bytes(b,at,16*8);CHECK(take(b,at)==2);(void)take(b,at);(void)take(b,at);
  CHECK(take(b,at)==1&&take(b,at)==25);bytes(b,at,25*8);
  CHECK(take(b,at)==3);(void)take(b,at);(void)take(b,at);CHECK(take(b,at)==60);bytes(b,at,60*8);
  (void)take(b,at);(void)take(b,at);(void)take(b,at);CHECK(take(b,at)==25);bytes(b,at,25*8);
  CHECK(take(b,at)==4);identity(b,at,11,6,4);
  CHECK(take(b,at)==5&&take(b,at)==11);bytes(b,at,11*5*8);const auto children=take(b,at);CHECK(children==10);bytes(b,at,children*8);
  CHECK(take(b,at)==6&&take(b,at)==1);CHECK(spr_payload(b,at)+24==b.size);
}
struct chart_layout {size_t tag[7]{},payload[7]{},length[7]{};};
chart_layout chart_wire(const blob& b){
  framing(b,"L3CHART","L3CHEND");CHECK(u64(b,16)==7);chart_layout out{};size_t at=24;
  for(unsigned i=0;i<7;++i){out.tag[i]=at;CHECK(take(b,at)==i+1);const auto n=take(b,at);out.payload[i]=at;out.length[i]=size_t(n);bytes(b,at,n);}
  CHECK(at+24==b.size&&out.length[0]==144&&out.length[1]==64);
  CHECK(u64(b,out.payload[0])==search_cap&&u64(b,out.payload[0]+16)==1);
  CHECK(u64(b,out.payload[1])==1&&u64(b,out.payload[1]+4*8)==1);
  CHECK(u64(b,out.payload[2])==7&&u64(b,out.payload[3])==2);
  CHECK(u64(b,out.payload[3]+8)==0&&u64(b,out.payload[3]+16)==1);
  CHECK(u64(b,out.payload[3]+24)==12&&u64(b,out.payload[3]+32)==3&&u64(b,out.payload[3]+40)==2);
  return out;
}

sf::domain data(){
  sf::domain d{};d.sites=4;const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};
  for(unsigned s=0;s<4;++s){d.reference[s]=uint8_t(s==3);for(unsigned l=0;l<6;++l)d.masks[l][s]=columns[s][l];}return d;
}
constexpr const char* initial_shape="(((a,b),c),((d,e),f))";
void build(rs_fold& f,memory_budget& owner,const char* shape=initial_shape){
  memory_budget raw{capacity};graph g{};error e{};rs_fold_metrics metrics{};
  CHECK(sf::fixture(g,{.memory=&raw},e,shape,data())&&f.initialize(g,{.memory=&owner,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},metrics,e));
}
rs_spr_limits spr_limits(){rs_spr_limits l{};l.reuse_inside=true;l.cut_batch=1;l.tile_classes=2;l.work.max_work=search_cap;return l;}
load_options output(memory_budget& owner){return {.memory=&owner,.force_hash_collisions=true};}
void spr_whole(const rs_fold& f,const so::numeric& expected,uint64_t total,uint64_t ua){
  so::same_topology(f,expected);const auto d=data();const auto truth=so::full_assignments(expected,d);CHECK(truth.total==total&&truth.ua==ua);
  error e{};for(unsigned l=0;l<6;++l)for(uint64_t s=0;s<4;++s){uint8_t mask{};CHECK(f.mask(l,s+1,mask,e)&&mask==d.masks[l][s]);}
  memory_budget query{capacity};rs_score_metrics score{};CHECK(f.score({},score,e,&query)&&score.completed&&score.score==total&&score.ua_score==ua);drained(query);++whole_checks;
}
void chart_whole(const rs_fold& f){
  const auto expected=cb::display();const auto d=cb::observations();const auto truth=cf::oracle(expected,d);CHECK(truth.total==13&&truth.ua==1);cf::exact(f,expected,d);
  memory_budget query{capacity};rs_score_metrics score{};error e{};CHECK(f.score({},score,e,&query)&&score.completed&&score.score==13&&score.ua_score==1);drained(query);++whole_checks;
}
void owned_reload(const rs_fold& f,const char* path,uint64_t total,uint64_t ua){
  memory_budget writer{65552},graph_memory{capacity},fold_memory{capacity},query{capacity};rs_checkpoint_metrics m{};error e{};
  CHECK(f.checkpoint_native(path,{&writer,&graph_memory,&fold_memory,&query},{},m,e)&&m.completed&&m.verified&&m.published&&m.compatibility.compatible);
  CHECK(m.source_score.score==total&&m.source_score.ua_score==ua&&m.reload_score.score==total&&m.reload_score.ua_score==ua);
  rs_checkpoint_test::wire wire{};CHECK(rs_checkpoint_test::inspect_wire(f,path,wire,e));
  if(f.observations().leaf_count()==6){const auto truth=rs_checkpoint_test::direct_score(wire);CHECK(truth.total==total&&truth.ua==ua);}
  drained(writer);drained(graph_memory);drained(fold_memory);drained(query);CHECK(!unlink(path));++whole_checks;
}
void same_spr(const rs_spr_session_metrics& a,const rs_spr_session_metrics& b){
  CHECK(a.phase==b.phase&&a.stop==b.stop&&a.next_source==b.next_source&&a.advances==b.advances&&a.completed_batches==b.completed_batches&&a.neighborhood_complete==b.neighborhood_complete);
  const auto& x=a.sweep;const auto& y=b.sweep;
  CHECK(x.work==y.work&&x.prepare_work==y.prepare_work&&x.search_work==y.search_work&&x.seed_work==y.seed_work&&x.cuts_completed==y.cuts_completed&&x.moves_scored==y.moves_scored&&x.target_class_cells==y.target_class_cells&&x.frozen_tiles==y.frozen_tiles&&x.frozen_cache_bytes==y.frozen_cache_bytes&&x.frozen_outside_cache_bytes==y.frozen_outside_cache_bytes&&x.frozen_cache_ready==y.frozen_cache_ready&&x.frozen_outside_cache_ready==y.frozen_outside_cache_ready&&x.selected_cut==y.selected_cut&&x.selected_target==y.selected_target);
}
void spr_accounting(const rs_spr_persistence_metrics& p,const blob& file,bool restored,bool single=true){
  CHECK(p.attempted&&p.completed&&p.published==!restored&&p.restored==restored&&p.integrity_checked==restored&&p.carrier_matched==restored);
  CHECK(p.bytes==file.size&&p.mapped_bytes==(restored?file.size:0)&&p.saved_query_limit_bytes==capacity);
  if(single)CHECK(p.search_limits.work.max_work==search_cap);
  CHECK(p.work==p.io_work+p.identity_work+p.structure_work+p.cache_work+p.rebuild_work&&p.work<=100000000);
  if(!restored)CHECK(p.io_work==file.size);
}
}

extern "C" int __wrap_mkstemp(char* path){const int fd=__real_mkstemp(path);if(trace.active&&trace.saving&&fd>=0)trace.descriptor=fd;return fd;}
extern "C" int __wrap_open(const char* path,int flags,...){
  mode_t mode{};if(flags&O_CREAT){va_list args;va_start(args,flags);mode=mode_t(va_arg(args,int));va_end(args);}
  const int fd=(flags&O_CREAT)?__real_open(path,flags,mode):__real_open(path,flags);
  if(trace.active&&!trace.saving&&trace.read_path&&path&&!strcmp(path,trace.read_path)&&fd>=0)trace.descriptor=fd;return fd;
}
extern "C" ssize_t __wrap_write(int fd,const void* p,size_t n){
  if(!trace.active||!trace.saving||fd!=trace.descriptor)return __real_write(fd,p,n);
  ++trace.writes;if(trace.interrupt_left){--trace.interrupt_left;++trace.interrupts;errno=EINTR;return -1;}
  if(trace.written>=trace.fail_after){errno=EIO;return -1;}
  size_t count=n;if(trace.max_piece&&count>trace.max_piece)count=trace.max_piece;
  if(uint64_t(count)>trace.fail_after-trace.written)count=size_t(trace.fail_after-trace.written);
  if(count<n)++trace.partials;const auto done=__real_write(fd,p,count);if(done>0)trace.written+=uint64_t(done);return done;
}
extern "C" void* __wrap_mmap(void* at,size_t n,int prot,int flags,int fd,off_t offset){
  void* p=__real_mmap(at,n,prot,flags,fd,offset);
  if(trace.active&&!trace.saving&&fd==trace.descriptor&&p!=MAP_FAILED){++trace.maps;trace.mapping=p;trace.mapped_bytes=n;CHECK(prot==PROT_READ&&flags==MAP_PRIVATE&&!offset);}return p;
}
extern "C" int __wrap_munmap(void* p,size_t n){
  if(trace.active&&!trace.saving&&p==trace.mapping){++trace.unmaps;mark('U');CHECK(n==trace.mapped_bytes);}return __real_munmap(p,n);
}
extern "C" int __wrap_close(int fd){
  if(!trace.active||fd!=trace.descriptor)return __real_close(fd);++trace.closes;mark('C');const int r=__real_close(fd);
  if(trace.close_error){CHECK(!r);errno=EIO;return -1;}return r;
}

namespace {
void single_sweep(const files& paths){
  stage="single SPR complete save/restore transport, cache words and frozen suffix";
  char valid[256]{},again[256]{},bad[256]{},absent[256]{},owned[256]{};
  paths.path(valid,"spr.valid");paths.path(again,"spr.again");paths.path(bad,"spr.bad");paths.path(absent,"spr.absent");paths.path(owned,"spr.pb");
  const auto seed=so::authored_tree(initial_shape);const auto truth=so::independent(seed,data());CHECK(truth.baseline==7&&truth.score==5&&truth.ua==1&&truth.cut==0&&truth.target==2);
  memory_budget source_memory{capacity},basis_memory{capacity},query{capacity},restored_query{capacity},io{capacity},result_memory{capacity};
  {
    rs_fold source{},basis{};build(source,source_memory);build(basis,basis_memory);rs_spr_session saved{},resumed{};rs_spr_session_metrics m{};error e{};
    CHECK(saved.begin(source,query,spr_limits(),m,e)&&saved.advance(1,m,e)&&m.phase==rs_spr_session_phase::paused&&m.completed_batches==1);
    const auto frozen=m;const auto live=query.current(),copies=query.tracked_copy_bytes();rs_spr_persistence_metrics p{};
    saving();++saves;CHECK(saved.checkpoint(valid,io,{},p,e));const auto written=stop();const auto file=read_file(valid);spr_wire(file);spr_accounting(p,file,false);
    CHECK(written.interrupts==1&&written.partials&&written.written==file.size&&written.closes==1);drained(io);
    CHECK(query.current()==live&&query.tracked_copy_bytes()==copies);same_spr(p.session,frozen);
    ++saves;CHECK(saved.checkpoint(again,io,{},p,e)&&equal(file,read_file(again)));CHECK(!unlink(again));
    ++saves;CHECK(!saved.checkpoint(valid,io,{},p,e)&&e.code==errc::io&&!p.published&&equal(file,read_file(valid)));++denials;
    for(unsigned failure=0;failure<6;++failure){
      rs_spr_persistence_limits limit{};ogi::stop_source cancellation{};memory_budget tiny{1};
      if(failure==0)limit.max_bytes=file.size-1;
      if(failure==1)limit.max_record_bytes=1;
      if(failure==2){CHECK(cancellation.request_stop());limit.cancellation=cancellation.get_token();}
      if(failure==3)limit.work.max_work=1;
      if(failure>=4)saving(failure==4,failure==5?17:none);
      ++saves;const bool ok=saved.checkpoint(absent,io,limit,p,e);const auto observed=stop();
      CHECK(!ok&&!p.completed&&!p.published&&access(absent,F_OK));CHECK(e.code==(failure>=4?errc::io:errc::resource_limit));
      if(failure==2)CHECK(p.cancelled);if(failure>=4)CHECK(observed.closes==1);
      if(failure==5)CHECK(observed.written==17&&observed.interrupts==1&&p.io_work>=observed.written);
      rs_spr_session_metrics after{};CHECK(saved.inspect(after,e));same_spr(after,frozen);drained(io);drained(tiny);++denials;
    }
    auto reject=[&](const char* archive,rs_spr_persistence_limits limit,bool closing=false){
      memory_budget q{capacity},in{capacity};rs_spr_session x{};rs_spr_persistence_metrics report{};reading(archive,closing);
      ++restores;const bool ok=x.restore(basis,archive,q,in,limit,report,e);const auto observed=stop();
      if(closing)mapped_and_retired(observed);
      CHECK(!ok&&!report.completed&&!report.restored&&!report.published);rs_spr_session_metrics empty{};CHECK(!x.inspect(empty,e));drained(q);drained(in);++denials;return report;
    };
    auto corrupt=file;corrupt.bytes[corrupt.size-1]^=1;write_file(bad,corrupt);auto failed_report=reject(bad,{});
    CHECK(failed_report.io_work==24&&!failed_report.identity_work&&!failed_report.structure_work&&!failed_report.cache_work&&!failed_report.rebuild_work);
    corrupt=file;corrupt.bytes[24]^=1;write_file(bad,corrupt);failed_report=reject(bad,{});
    CHECK(failed_report.io_work==file.size&&!failed_report.identity_work&&!failed_report.structure_work&&!failed_report.cache_work&&!failed_report.rebuild_work);
    rs_spr_persistence_limits limited{};limited.work.max_work=24;failed_report=reject(valid,limited);CHECK(failed_report.work==24&&failed_report.io_work==24);
    limited={};limited.max_record_bytes=1;(void)reject(valid,limited);(void)reject(valid,{},true);
    saved.reset();drained(query);retire(source);drained(source_memory);
    memory_budget tiny_io{1};reading(valid);++restores;CHECK(resumed.restore(basis,valid,restored_query,tiny_io,{},p,e));mapped_and_retired(stop());
    spr_accounting(p,file,true);same_spr(p.session,frozen);CHECK(!p.io_peak_bytes&&!tiny_io.peak());drained(tiny_io);retire(basis);
    const auto before_zero=p.session;CHECK(resumed.advance(0,m,e));same_spr(m,before_zero);
    unsigned calls{};while(m.phase==rs_spr_session_phase::paused){CHECK(++calls<=16&&resumed.advance(2,m,e));CHECK(m.sweep.work>=frozen.sweep.work&&m.sweep.work<=search_cap);}
    CHECK(m.phase==rs_spr_session_phase::scanned&&m.neighborhood_complete&&m.sweep.cuts_completed==10&&m.sweep.moves_scored==68);
    rs_fold result{};CHECK(resumed.finish(result,output(result_memory),m,e)&&m.sweep.completed&&m.sweep.verified&&m.retained_score==5&&m.retained_ua_score==1);
    spr_whole(result,truth.tree,5,1);owned_reload(result,owned,5,1);resumed.reset();drained(restored_query);retire(result);drained(result_memory);drained(basis_memory);
    CHECK(equal(file,read_file(valid))&&!unlink(valid)&&!unlink(bad));
  }
  drained(source_memory);drained(basis_memory);drained(query);drained(restored_query);drained(io);drained(result_memory);
}

void repeated_descent(const files& paths){
  stage="repeated SPR descent envelope plus active frame save/restore";
  char valid[256]{},again[256]{},bad[256]{},absent[256]{},owned[256]{};
  paths.path(valid,"descent.valid");paths.path(again,"descent.again");paths.path(bad,"descent.bad");paths.path(absent,"descent.absent");paths.path(owned,"descent.pb");
  auto best=so::authored_tree(initial_shape);for(unsigned i=0;i<2;++i)best=so::independent(best,data()).tree;
  CHECK(so::full_assignments(best,data()).total==4);
  memory_budget source_memory{capacity},basis_memory{capacity},a{capacity},b{capacity},query{capacity},ra{capacity},rb{capacity},rq{capacity},io{capacity};
  {
    rs_fold source{},basis{};build(source,source_memory);build(basis,basis_memory,"((b,(c,a)),(e,(f,d)))");
    rs_spr_descent_session saved{},resumed{};rs_spr_descent_limits limits{};limits.sweep=spr_limits();limits.max_sweeps=4;rs_spr_descent_session_metrics m{};error e{};
    CHECK(saved.begin(source,output(a),b,query,limits,m,e));retire(source);CHECK(saved.advance(1,m,e)&&m.phase==rs_spr_descent_session_phase::paused&&m.active_sweep&&!m.descent.improvements);
    const auto frozen=m;rs_spr_descent_persistence_metrics p{};saving();++saves;CHECK(saved.checkpoint(valid,io,{},p,e));const auto emitted=stop();const auto file=read_file(valid);descent_wire(file);
    CHECK(emitted.interrupts==1&&emitted.partials&&emitted.written==file.size&&emitted.closes==1);
    spr_accounting(p.storage,file,false,false);CHECK(p.search_limits.sweep.work.max_work==search_cap&&p.session.descent.work==frozen.descent.work&&p.session.active.sweep.work==frozen.active.sweep.work);drained(io);
    ++saves;CHECK(saved.checkpoint(again,io,{},p,e)&&equal(file,read_file(again)));CHECK(!unlink(again));
    ++saves;CHECK(!saved.checkpoint(valid,io,{},p,e)&&e.code==errc::io&&!p.storage.published&&equal(file,read_file(valid)));++denials;
    for(unsigned failure=0;failure<4;++failure){
      rs_spr_persistence_limits l{};ogi::stop_source token{};
      if(failure==0){CHECK(token.request_stop());l.cancellation=token.get_token();}
      if(failure==1)l.max_bytes=file.size-1;
      if(failure>=2)saving(failure==2,failure==3?17:none);
      ++saves;const bool ok=saved.checkpoint(absent,io,l,p,e);const auto observed=stop();
      CHECK(!ok&&!p.storage.completed&&!p.storage.published&&access(absent,F_OK));CHECK(e.code==(failure>=2?errc::io:errc::resource_limit));
      if(failure==0)CHECK(p.storage.cancelled);if(failure>=2)CHECK(observed.closes==1);if(failure==3)CHECK(observed.written==17);
      rs_spr_descent_session_metrics after{};CHECK(saved.inspect(after,e)&&after.descent.work==frozen.descent.work&&after.completed_batches==frozen.completed_batches&&after.active.sweep.work==frozen.active.sweep.work);drained(io);++denials;
    }
    auto reject=[&](const char* archive,rs_spr_persistence_limits l,bool closing=false){
      memory_budget xa{capacity},xb{capacity},xq{capacity},xi{capacity};rs_spr_descent_session x{};rs_spr_descent_persistence_metrics report{};
      reading(archive,closing);++restores;const bool ok=x.restore(basis,archive,output(xa),xb,xq,xi,l,report,e);const auto observed=stop();
      if(closing)mapped_and_retired(observed);
      CHECK(!ok&&!report.storage.completed&&!report.storage.restored&&!report.storage.published);rs_spr_descent_session_metrics empty{};CHECK(!x.inspect(empty,e));
      drained(xa);drained(xb);drained(xq);drained(xi);++denials;return report;
    };
    auto corrupt=file;corrupt.bytes[corrupt.size-1]^=1;write_file(bad,corrupt);auto failed_report=reject(bad,{});
    CHECK(failed_report.storage.io_work==24&&!failed_report.storage.structure_work&&!failed_report.storage.identity_work&&!failed_report.storage.cache_work&&!failed_report.storage.rebuild_work);
    corrupt=file;corrupt.bytes[24]^=1;write_file(bad,corrupt);failed_report=reject(bad,{});CHECK(failed_report.storage.io_work==file.size&&!failed_report.storage.rebuild_work&&!failed_report.retained_verification_work);
    rs_spr_persistence_limits l{};l.work.max_work=24;failed_report=reject(valid,l);CHECK(failed_report.storage.work==24&&failed_report.storage.io_work==24);
    l={};l.max_record_bytes=1;(void)reject(valid,l);(void)reject(valid,{},true);
    saved.reset();drained(a);drained(b);drained(query);drained(source_memory);
    reading(valid);++restores;CHECK(resumed.restore(basis,valid,output(ra),rb,rq,io,{},p,e));mapped_and_retired(stop());spr_accounting(p.storage,file,true,false);
    CHECK(p.search_limits.sweep.work.max_work==search_cap);
    CHECK(p.retained_verification_work>0&&p.retained_verification_work<=p.storage.work&&p.primary_limit_bytes==capacity&&p.alternate_limit_bytes==capacity);
    CHECK(p.session.descent.work==frozen.descent.work&&p.session.completed_batches==frozen.completed_batches&&p.session.descent.retained_budget==2);same_spr(p.session.active,frozen.active);
    drained(io);retire(basis);CHECK(resumed.advance(0,m,e)&&m.descent.work==frozen.descent.work&&m.completed_batches==frozen.completed_batches);
    unsigned calls{};while(m.phase==rs_spr_descent_session_phase::paused){CHECK(++calls<=64&&resumed.advance(2,m,e)&&m.descent.work<=search_cap&&m.descent.work>=frozen.descent.work);}
    CHECK(m.phase==rs_spr_descent_session_phase::complete&&m.descent.completed&&m.descent.plateau&&m.descent.improvements==2&&m.descent.score==4&&m.descent.ua_score==1);
    rs_fold result{};CHECK(resumed.finish(result,m,e));spr_whole(result,best,4,1);owned_reload(result,owned,4,1);resumed.reset();drained(rq);retire(result);
    drained(ra);drained(rb);drained(basis_memory);CHECK(equal(file,read_file(valid))&&!unlink(valid)&&!unlink(bad));
  }
  drained(source_memory);drained(basis_memory);drained(a);drained(b);drained(query);drained(ra);drained(rb);drained(rq);drained(io);
}

void coherent_chart(const files& paths){
  stage="chart two-pass section measurement, projection and fresh paused continuation";
  char valid[256]{},again[256]{},bad[256]{},absent[256]{},owned[256]{};
  paths.path(valid,"chart.valid");paths.path(again,"chart.again");paths.path(bad,"chart.bad");paths.path(absent,"chart.absent");paths.path(owned,"chart.pb");
  memory_budget source_memory{capacity},fresh_memory{capacity},a{capacity},b{capacity},domain{capacity},query{capacity},ra{capacity},rb{capacity},rd{capacity},rq{capacity},io{capacity};
  {
    const auto d=cb::observations();rs_fold carrier{},donor{},fresh_carrier{},fresh_donor{};
    cf::initialize(carrier,source_memory,cb::display(15),d);cf::initialize(donor,source_memory,cb::display(),d);
    cf::initialize(fresh_carrier,fresh_memory,cb::display(15),d);cf::initialize(fresh_donor,fresh_memory,cb::display(),d);
    const rs_fold* sources[]{&donor};const rs_fold* fresh[]{&fresh_donor};rs_chart_session saved{},resumed{};
    rs_chart_session_limits limits{};limits.family.kernel.work.max_work=search_cap;limits.family.kernel.tile_classes=1;rs_chart_session_metrics m{};error e{};
    CHECK(saved.begin(carrier,sources,1,{3,6},output(a),b,domain,query,limits,m,e)&&saved.advance(1,m,e));
    CHECK(m.phase==rs_chart_session_phase::paused&&m.prefixes_completed==1&&m.search.upper_bound==14);
    const auto frozen=m;const auto live_domain=domain.current(),live_query=query.current();rs_chart_persistence_metrics p{};
    saving();++saves;CHECK(saved.checkpoint(valid,io,{},p,e));const auto emitted=stop();const auto file=read_file(valid);const auto wire=chart_wire(file);
    CHECK(emitted.interrupts==1&&emitted.partials&&emitted.written==file.size&&emitted.closes==1);
    CHECK(p.completed&&p.published&&!p.restored&&p.bytes==file.size&&p.io_work==file.size&&p.structure_work>0&&p.identity_work>0);
    CHECK(p.work==p.io_work+p.identity_work+p.structure_work+p.rebuild_work+p.verification_work&&!p.rebuild_work&&!p.verification_work);
    CHECK(p.session.work==frozen.work&&p.session.prefixes_completed==1&&domain.current()==live_domain&&query.current()==live_query);drained(io);
    ++saves;CHECK(saved.checkpoint(again,io,{},p,e)&&equal(file,read_file(again)));CHECK(!unlink(again));
    ++saves;CHECK(!saved.checkpoint(valid,io,{},p,e)&&e.code==errc::io&&!p.published&&equal(file,read_file(valid)));++denials;
    for(unsigned failure=0;failure<6;++failure){
      rs_chart_persistence_limits l{};ogi::stop_source token{};memory_budget tiny{1};
      if(failure==0)l.max_bytes=file.size-1;
      if(failure==1)l.max_record_bytes=1;
      if(failure==2){CHECK(token.request_stop());l.cancellation=token.get_token();}
      if(failure==3)l.work.max_work=1;
      if(failure>=4)saving(failure==4,failure==5?17:none);
      ++saves;const bool ok=saved.checkpoint(absent,io,l,p,e);const auto observed=stop();
      CHECK(!ok&&!p.completed&&!p.published&&access(absent,F_OK));CHECK(e.code==(failure>=4?errc::io:errc::resource_limit));
      if(failure==2)CHECK(p.cancelled);if(failure>=4)CHECK(observed.closes==1);if(failure==5)CHECK(observed.written==17);
      rs_chart_session_metrics after{};CHECK(saved.inspect(after,e)&&after.work==frozen.work&&after.advances==frozen.advances&&after.prefixes_completed==1&&after.next_depth==frozen.next_depth&&after.next_ordinal==frozen.next_ordinal);
      CHECK(domain.current()==live_domain&&query.current()==live_query);drained(io);drained(tiny);++denials;
    }
    auto reject=[&](const char* archive,rs_chart_persistence_limits l,bool closing=false,uint64_t io_limit=capacity){
      memory_budget xa{capacity},xb{capacity},xd{capacity},xq{capacity},xi{io_limit};rs_chart_session x{};rs_chart_persistence_metrics report{};
      reading(archive,closing);++restores;const bool ok=x.restore(fresh_carrier,fresh,1,archive,output(xa),xb,xd,xq,xi,l,report,e);const auto observed=stop();
      if(closing)mapped_and_retired(observed);
      CHECK(!ok&&!report.completed&&!report.restored&&!report.published);rs_chart_session_metrics empty{};empty.work=991;CHECK(!x.inspect(empty,e)&&empty.work==991);
      drained(xa);drained(xb);drained(xd);drained(xq);drained(xi);++denials;return report;
    };
    auto corrupt=file;corrupt.bytes[corrupt.size-1]^=1;write_file(bad,corrupt);auto failed_report=reject(bad,{});
    CHECK(failed_report.work==27&&failed_report.io_work==24&&failed_report.structure_work==3&&!failed_report.identity_work&&!failed_report.rebuild_work&&!failed_report.verification_work);
    corrupt=file;corrupt.bytes[24]^=1;write_file(bad,corrupt);failed_report=reject(bad,{});CHECK(failed_report.work==file.size+3&&failed_report.io_work==file.size&&failed_report.structure_work==3&&!failed_report.identity_work&&!failed_report.rebuild_work&&!failed_report.verification_work);
    corrupt=file;put(corrupt,wire.tag[0]+8,143);seal(corrupt);write_file(bad,corrupt);failed_report=reject(bad,{});CHECK(failed_report.structure_work>3&&!failed_report.rebuild_work);
    rs_chart_persistence_limits l{};l.work.max_work=27;failed_report=reject(valid,l);CHECK(failed_report.work==27&&failed_report.io_work==24&&failed_report.structure_work==3&&!failed_report.identity_work&&!failed_report.rebuild_work&&!failed_report.verification_work);
    l={};l.max_record_bytes=1;(void)reject(valid,l);(void)reject(valid,{},true);(void)reject(valid,{},false,1);
    saved.reset();drained(a);drained(b);drained(domain);drained(query);retire(carrier);retire(donor);drained(source_memory);
    reading(valid);++restores;CHECK(resumed.restore(fresh_carrier,fresh,1,valid,output(ra),rb,rd,rq,io,{},p,e));mapped_and_retired(stop());
    CHECK(p.completed&&p.restored&&p.integrity_checked&&p.snapshot_matched&&!p.published&&p.mapped_bytes==file.size);
    CHECK(p.session.work==frozen.work&&p.session.admission_work==frozen.admission_work&&p.session.advances==frozen.advances&&p.session.prefixes_completed==1&&p.saved_domain_limit_bytes==capacity&&p.saved_query_limit_bytes==capacity);
    CHECK(p.work==p.io_work+p.identity_work+p.structure_work+p.rebuild_work+p.verification_work&&p.rebuild_work&&p.verification_work&&p.io_peak_bytes>=file.size);drained(io);
    retire(fresh_carrier);retire(fresh_donor);CHECK(resumed.advance(0,m,e)&&m.work==frozen.work&&m.advances==frozen.advances&&m.prefixes_completed==1);
    CHECK(resumed.advance(none,m,e)&&m.phase==rs_chart_session_phase::complete&&m.search.completed&&m.search.optimal&&m.search.upper_bound==13&&m.search.lower_bound==13&&m.search.selected_derivation_available&&m.search.selected_derivation==51&&m.prefixes_completed==22&&m.work<=search_cap);
    rs_fold result{};CHECK(resumed.finish(result,m,e));chart_whole(result);owned_reload(result,owned,13,1);resumed.reset();drained(rd);drained(rq);retire(result);drained(ra);drained(rb);drained(fresh_memory);
    CHECK(equal(file,read_file(valid))&&!unlink(valid)&&!unlink(bad));
  }
  drained(source_memory);drained(fresh_memory);drained(a);drained(b);drained(domain);drained(query);drained(ra);drained(rb);drained(rd);drained(rq);drained(io);
}
}

int main(){
  files paths;single_sweep(paths);repeated_descent(paths);coherent_chart(paths);
  CHECK(saves==25&&restores==20&&denials==36&&framed==3&&whole_checks==6);
  printf("PASS archive_transport six_routes=6 saves=%llu restores=%llu denials=%llu framing=%llu whole=%llu\n",
         (unsigned long long)saves,(unsigned long long)restores,(unsigned long long)denials,(unsigned long long)framed,(unsigned long long)whole_checks);
}
