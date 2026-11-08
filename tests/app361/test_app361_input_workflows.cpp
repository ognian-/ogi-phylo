// All three mature input engines, using only completed public APIs.
#include "app361_fixture.hpp"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <sys/mman.h>
#include <sys/stat.h>
using namespace app361;
extern "C" int __real_open(const char*,int,...);
extern "C" int __real_fstat(int,struct stat*);
extern "C" void* __real_mmap(void*,size_t,int,int,int,off_t);
extern "C" int __real_munmap(void*,size_t);
extern "C" int __real_close(int);
extern "C" void* __real_malloc(size_t);
namespace {
struct observation{bool active{},stat_error{},map_error{},unmap_error{},close_error{},mapped{};const char* path{};memory_budget* io{};size_t extent{};int fd{-1};unsigned opens{},stats{},maps{},unmaps{},closes{},early_heap{};char order[8]{};unsigned used{};} trace;
void arm(const char* p,memory_budget& io,size_t extent,unsigned kind){trace={};trace.active=true;trace.path=p;trace.io=&io;trace.extent=extent;trace.stat_error=kind==1;trace.map_error=kind==2;trace.unmap_error=kind==3;trace.close_error=kind==4;}
observation stop(){trace.active=false;return trace;}
void mark(char c){REQUIRE(trace.used<sizeof trace.order);trace.order[trace.used++]=c;}
unsigned restores{},denials{},successes{};
}
extern "C" int __wrap_open(const char* p,int flags,...){mode_t mode{};if(flags&O_CREAT){va_list args;va_start(args,flags);mode=mode_t(va_arg(args,int));va_end(args);}int fd=(flags&O_CREAT)?__real_open(p,flags,mode):__real_open(p,flags);if(trace.active&&!strcmp(p,trace.path)){REQUIRE(trace.fd<0&&fd>=0&&(flags&O_CLOEXEC)&&(flags&O_NONBLOCK)&&!(flags&O_ACCMODE));trace.fd=fd;++trace.opens;}return fd;}
extern "C" int __wrap_fstat(int fd,struct stat* st){if(trace.active&&trace.fd>=0&&fd==trace.fd){++trace.stats;if(trace.stat_error){errno=EIO;return -1;}}return __real_fstat(fd,st);}
extern "C" void* __wrap_mmap(void* a,size_t n,int p,int flags,int fd,off_t offset){if(trace.active&&trace.fd>=0&&fd==trace.fd){++trace.maps;REQUIRE(n==trace.extent&&p==PROT_READ&&(flags&MAP_PRIVATE)&&!offset&&trace.io->current()==trace.extent);if(trace.map_error){errno=ENOMEM;return MAP_FAILED;}trace.mapped=true;}return __real_mmap(a,n,p,flags,fd,offset);}
extern "C" int __wrap_munmap(void* a,size_t n){if(trace.active&&trace.mapped&&n==trace.extent){++trace.unmaps;mark('U');REQUIRE(trace.io->current()==trace.extent);if(trace.unmap_error&&trace.unmaps==1){errno=EIO;return -1;}trace.mapped=false;}return __real_munmap(a,n);}
extern "C" int __wrap_close(int fd){if(trace.active&&trace.fd>=0&&fd==trace.fd){++trace.closes;mark('C');REQUIRE(trace.closes==1);trace.fd=-1;const int r=__real_close(fd);if(trace.close_error){errno=EIO;return -1;}return r;}return __real_close(fd);}
extern "C" void* __wrap_malloc(size_t n){if(trace.active&&trace.fd>=0&&!trace.maps&&n>=trace.extent)++trace.early_heap;return __real_malloc(n);}
int main(){char directory[]="/tmp/app361-three-inputs-XXXXXX";REQUIRE(mkdtemp(directory));const unsigned n=65;auto data=observations(n);data.reference.push_back(0);for(unsigned leaf=0;leaf<n;++leaf)data.masks[leaf].push_back(leaf==1||leaf==2?2:1);auto tree0=literal(n),tree1=literal(n,true);const auto carrier_truth=sankoff(tree0,data),donor_truth=sankoff(tree1,data);REQUIRE(donor_truth.total<carrier_truth.total);memory_budget source{cap};rs_fold carrier{},donor{};build(carrier,source,tree0,data);build(donor,source,tree1,data);verify(carrier,tree0,data);verify(donor,tree1,data);const rs_fold* donors[]{&donor};auto plan0=plan(carrier,n);error error{};
  for(unsigned consumer=0;consumer<3;++consumer){char path[512]{};REQUIRE(snprintf(path,sizeof path,"%s/consumer-%u",directory,consumer)>0);memory_budget domain{cap},query{cap},primary{cap},alternate{cap},io{cap};rs_conditional_chart_builder conditional{};rs_chart_builder retained{};rs_chart_session session{};rs_chart_session_limits search{};search.family=family();search.max_prefixes=1000;search.max_extra_witnesses=4;
    if(consumer==0){start(conditional,carrier,donor,n,domain,query);rs_conditional_chart_persistence_metrics p{};REQUIRE(conditional.checkpoint(path,io,{},p,error));}
    if(consumer==1){rs_chart_builder_update_metrics u{};REQUIRE(retained.initialize(carrier,donors,1,{3,n-1},domain,query,family(),u,error));rs_chart_builder_persistence_metrics p{};REQUIRE(retained.checkpoint(path,io,{},p,error));}
    if(consumer==2){rs_chart_session_metrics m{};REQUIRE(session.begin(carrier,donors,1,{3,n-1},output(primary),alternate,domain,query,search,m,error));rs_chart_persistence_metrics p{};REQUIRE(session.checkpoint(path,io,{},p,error));}
    auto original=read(path);drained(io);if(consumer==1)REQUIRE(!memcmp(original.data(),"L3CBLD1",7)&&get(original,8)==1&&!memcmp(original.data()+original.size()-8,"L3CBEND",7));if(consumer==2)REQUIRE(get(original,8)==1);
    // A full fresh restore for each error arm, never a half-retired destination.
    for(unsigned kind=0;kind<9;++kind){memory_budget d{cap},q{cap},a{cap},z{cap},mapping{kind==5?original.size()-1:cap};rs_conditional_chart_builder cb{};rs_chart_builder rb{};rs_chart_session ss{};rs_chart_persistence_limits limits{};ogi::stop_source cancel{};if(kind==6)limits.work={0};if(kind==7){REQUIRE(cancel.request_stop());limits.cancellation=cancel.get_token();}if(kind==8)limits.max_bytes=original.size()-1;bool ok{};bool completed{},published{},restored{},integrity_checked{},snapshot_matched{};uint64_t bytes{},mapped{},peak{},work_done{},io_work{};arm(path,mapping,original.size(),kind);
      if(consumer==0){rs_conditional_chart_persistence_metrics p{};ok=cb.restore(carrier,donors,1,&plan0,1,{3,n-1},path,d,q,mapping,limits,p,error);completed=p.completed;published=p.published;restored=p.restored;integrity_checked=p.integrity_checked;snapshot_matched=p.snapshot_matched;bytes=p.bytes;mapped=p.mapped_bytes;peak=p.io_peak_bytes;work_done=p.work;io_work=p.io_work;}
      if(consumer==1){rs_chart_builder_persistence_metrics p{};ok=rb.restore(carrier,donors,1,path,d,q,mapping,limits,p,error);completed=p.completed;published=p.published;restored=p.restored;integrity_checked=p.integrity_checked;snapshot_matched=p.snapshot_matched;bytes=p.bytes;mapped=p.mapped_bytes;peak=p.io_peak_bytes;work_done=p.work;io_work=p.io_work;}
      if(consumer==2){rs_chart_persistence_metrics p{};ok=ss.restore(carrier,donors,1,path,output(a),z,d,q,mapping,limits,p,error);completed=p.completed;published=p.published;restored=p.restored;integrity_checked=p.integrity_checked;snapshot_matched=p.snapshot_matched;bytes=p.bytes;mapped=p.mapped_bytes;peak=p.io_peak_bytes;work_done=p.work;io_work=p.io_work;}
      auto seen=stop();++restores;REQUIRE(ok==(kind==0)&&!seen.early_heap);if(ok){REQUIRE(completed&&published==(consumer!=2)&&restored&&integrity_checked&&snapshot_matched&&bytes==original.size()&&mapped==original.size()&&!mapping.current()&&!mapping.scratch_current()&&(consumer==2?(peak==mapping.peak()&&peak>=original.size()&&peak<2*original.size()&&mapping.tracked_copy_bytes()<original.size()):(peak==original.size()&&mapping.peak()==original.size()&&!mapping.tracked_copy_bytes()))&&io_work==2*original.size()-24&&work_done>=io_work);REQUIRE(seen.opens==1&&seen.stats==1&&seen.maps==1&&seen.unmaps==1&&seen.closes==1&&seen.used==2&&!memcmp(seen.order,"UC",2));++successes;}else{REQUIRE(!completed&&!published&&!restored);++denials;if(kind==1)REQUIRE(seen.opens==1&&seen.stats==1&&!seen.maps&&!mapping.peak()&&!bytes);if(kind==2)REQUIRE(seen.maps==1&&!seen.unmaps&&seen.closes==1&&mapping.peak()==original.size());if(kind==3)REQUIRE(seen.maps==1&&seen.unmaps==2&&seen.closes==1&&seen.used==3&&!memcmp(seen.order,"UCU",3));if(kind==4)REQUIRE(seen.maps==1&&seen.unmaps==1&&seen.closes==1);if(kind==5||kind==8)REQUIRE(seen.opens==1&&seen.stats==1&&!seen.maps&&bytes==original.size()&&!mapping.peak());if(kind==6||kind==7)REQUIRE(!seen.opens&&!seen.stats&&!seen.maps&&!mapping.peak());}
      cb.reset();rb.reset();ss.reset();drained(d);drained(q);drained(a);drained(z);drained(mapping);
    }
    // DOMAIN and QUERY must be distinct from each other and pinned sources.
    // Retained sessions permit IO=DOMAIN; conditional/retained builders require private IO.
    for(unsigned role=0;role<4;++role){memory_budget d{cap},q{cap},a{cap},z{cap};memory_budget& chosen_d=role==0?q:role==1?source:d;memory_budget& chosen_q=role==2?source:q;rs_conditional_chart_builder cb{};rs_chart_builder rb{};rs_chart_session ss{};bool ok{};if(consumer==0){rs_conditional_chart_persistence_metrics p{};ok=cb.restore(carrier,donors,1,&plan0,1,{3,n-1},path,chosen_d,chosen_q,role==3?d:io,{},p,error);}if(consumer==1){rs_chart_builder_persistence_metrics p{};ok=rb.restore(carrier,donors,1,path,chosen_d,chosen_q,role==3?d:io,{},p,error);}if(consumer==2){rs_chart_persistence_metrics p{};ok=ss.restore(carrier,donors,1,path,output(a),z,chosen_d,chosen_q,role==3?d:io,{},p,error);}REQUIRE(ok==(consumer==2&&role==3));cb.reset();rb.reset();ss.reset();drained(d);drained(q);drained(a);drained(z);drained(io);}
    conditional.reset();retained.reset();session.reset();drained(domain);drained(query);drained(primary);drained(alternate);REQUIRE(read(path)==original&&!unlink(path));
  }
  retire(carrier);retire(donor);drained(source);REQUIRE(restores==27&&successes==3&&denials==24&&!rmdir(directory));printf("PASS App361 three complete workflows restores=%u exact_maps=%u denials=%u\n",restores,successes,denials);
}
