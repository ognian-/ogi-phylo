#include <ogi_phylo/larch3_plateau.hpp>

#include "larch3_plateau_internal.hpp"
#include "larch3_plateau_owner.hpp"
#include "larch3_plateau_pairs.hpp"
#include "larch3_plateau_pure.hpp"
#include "larch3_plateau_regions.hpp"
#include "larch3_plateau_spr.hpp"

#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi/coro/stop_token.hpp>
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ogi_phylo::larch3::plateau {
namespace {
constexpr uint32_t sha_rounds[]{
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
constexpr uint32_t rotr(uint32_t value,unsigned shift) noexcept {
  return (value>>shift)|(value<<(32-shift));
}
} // namespace

uint64_t worker_seed(uint64_t seed,uint64_t lane,uint64_t attempt) noexcept {
  if(!lane&&!attempt)return seed;
  // Three uint64 decimal fields and separators fit SHA-256's two-block case.
  uint8_t input[128]{};
  const size_t size=static_cast<size_t>(snprintf(reinterpret_cast<char*>(input),sizeof(input),
    "%llu:worker:%llu:%llu",static_cast<unsigned long long>(seed),
    static_cast<unsigned long long>(lane),static_cast<unsigned long long>(attempt)));
  const size_t padded=size<56?64:128;
  input[size]=0x80;
  input[padded-2]=uint8_t(size>>5);
  input[padded-1]=uint8_t(size<<3);
  uint32_t state[]{0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  for(size_t offset=0;offset<padded;offset+=64){
    uint32_t words[64]{};
    for(size_t i=0;i<16;++i){
      const auto* p=input+offset+i*4;
      words[i]=(uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];
    }
    for(size_t i=16;i<64;++i){
      const auto x=words[i-15],y=words[i-2];
      words[i]=words[i-16]+(rotr(x,7)^rotr(x,18)^(x>>3))+words[i-7]+(rotr(y,17)^rotr(y,19)^(y>>10));
    }
    auto a=state[0],b=state[1],c=state[2],d=state[3],e=state[4],f=state[5],g=state[6],h=state[7];
    for(size_t i=0;i<64;++i){
      const auto t1=h+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^(~e&g))+sha_rounds[i]+words[i];
      const auto t2=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&b)^(a&c)^(b&c));
      h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
    }
    state[0]+=a;state[1]+=b;state[2]+=c;state[3]+=d;
    state[4]+=e;state[5]+=f;state[6]+=g;state[7]+=h;
  }
  return (uint64_t(state[0])<<32)|state[1];
}
} // namespace ogi_phylo::larch3::plateau

namespace ogi_phylo::larch3 {
namespace {
using namespace plateau;
constexpr uint64_t mib=uint64_t{1}<<20,ns=1000000000;
constexpr uint64_t no_score=__UINT64_MAX__;
constexpr uint64_t normal_work=40000000,full_work=600000000000;
constexpr uint64_t source_nodes=120000,source_edges=240000;
constexpr size_t path_capacity=4096;
using path_buffer=char[path_capacity];

uint64_t low(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
uint64_t high(uint64_t a,uint64_t b) noexcept {return a>b?a:b;}

bool run_path(path_buffer& path,const char* dir,const char* name,error& err) noexcept {
  const auto n=snprintf(path,sizeof(path),"%s/%s",dir,name);
  return (n>=0&&size_t(n)<sizeof(path))||fail(err,errc::overflow,0,"optimization output path too long");
}

bool json_string(FILE* file,const char* value) noexcept {
  if(fputc('"',file)==EOF)return false;
  for(auto p=reinterpret_cast<const unsigned char*>(value);*p;++p){
    if(*p=='"'||*p=='\\'){
      if(fputc('\\',file)==EOF||fputc(*p,file)==EOF)return false;
    }else if(*p<32){
      if(fprintf(file,"\\u%04x",unsigned(*p))<0)return false;
    }else if(fputc(*p,file)==EOF)return false;
  }
  return fputc('"',file)!=EOF;
}

struct logical_core {int package{},core{};};
bool cpu_topology(int cpu,logical_core& identity) noexcept {
  char path[128];
  const auto field=[&](const char* name,int& value) noexcept {
    const auto n=snprintf(path,sizeof(path),"/sys/devices/system/cpu/cpu%d/topology/%s",cpu,name);
    if(n<0||size_t(n)>=sizeof(path))return false;
    auto* f=fopen(path,"r");if(!f)return false;
    const bool read=fscanf(f,"%d",&value)==1;
    return fclose(f)==0&&read;
  };
  return field("physical_package_id",identity.package)&&field("core_id",identity.core);
}

bool choose_cpus(const plateau_options& options,int (&cpus)[4],error& err) noexcept {
  cpu_set_t allowed;
  CPU_ZERO(&allowed);
  if(sched_getaffinity(0,sizeof(allowed),&allowed)!=0)
    return fail(err,errc::io,0,"could not inspect available CPUs");
  logical_core chosen[4]{};unsigned used{};
  for(int index=0;used<4&&index<(options.explicit_cpu_list?4:CPU_SETSIZE);++index){
    const auto cpu=options.explicit_cpu_list?int(options.cpus[index]):index;
    logical_core id{};
    bool usable=CPU_ISSET(cpu,&allowed)&&cpu_topology(cpu,id);
    for(unsigned j=0;usable&&j<used;++j)
      usable=id.package!=chosen[j].package||id.core!=chosen[j].core;
    if(usable){chosen[used]=id;cpus[used++]=cpu;}
    else if(options.explicit_cpu_list)return fail(err,errc::invalid_graph,unsigned(cpu),"select available CPUs on distinct physical cores");
  }
  return used==4||fail(err,errc::resource_limit,used,"optimization requires four available physical cores");
}

class owner_affinity {
  cpu_set_t saved_{};
  bool bound_{};
 public:
  owner_affinity()=default;
  owner_affinity(const owner_affinity&)=delete;
  ~owner_affinity(){if(bound_)(void)sched_setaffinity(0,sizeof(saved_),&saved_);}

  bool bind(int cpu,error& err) noexcept {
    cpu_set_t owner;
    CPU_ZERO(&owner);CPU_SET(cpu,&owner);
    if(sched_getaffinity(0,sizeof(saved_),&saved_)!=0||sched_setaffinity(0,sizeof(owner),&owner)!=0)
      return fail(err,errc::io,unsigned(cpu),"could not pin the retained optimizer to its owner CPU");
    bound_=true;
    return true;
  }
};

// Every owner call also observes its operation-specific work caps. This
// watchdog handles expiry during a cooperative native kernel or local search.
class deadline_stop {
  pthread_mutex_t lock_=PTHREAD_MUTEX_INITIALIZER;
  pthread_cond_t cv_{};
  pthread_t thread_{};
  timespec until_{};
  ogi::stop_source stop_{};
  bool condition_{},started_{},done_{};
  static void* watch(void* data) noexcept {
    auto& self=*static_cast<deadline_stop*>(data);
    pthread_mutex_lock(&self.lock_);
    int status{};
    while(!self.done_&&!status)status=pthread_cond_timedwait(&self.cv_,&self.lock_,&self.until_);
    const bool expired=!self.done_;
    pthread_mutex_unlock(&self.lock_);
    if(expired)(void)self.stop_.request_stop();
    return nullptr;
  }
 public:
  deadline_stop()=default;
  deadline_stop(const deadline_stop&)=delete;
  ~deadline_stop(){
    if(started_){
      pthread_mutex_lock(&lock_);done_=true;pthread_cond_signal(&cv_);pthread_mutex_unlock(&lock_);
      pthread_join(thread_,nullptr);
    }
    if(condition_)pthread_cond_destroy(&cv_);
    pthread_mutex_destroy(&lock_);
  }
  bool start(uint64_t end,error& err) noexcept {
    until_={time_t(end/ns),long(end%ns)};
    pthread_condattr_t cond_attr;
    auto status=pthread_condattr_init(&cond_attr);
    if(!status){
      status=pthread_condattr_setclock(&cond_attr,CLOCK_MONOTONIC);
      if(!status)status=pthread_cond_init(&cv_,&cond_attr);
      pthread_condattr_destroy(&cond_attr);
    }
    if(status)return fail(err,errc::resource_limit,unsigned(status),"could not create optimization deadline condition");
    condition_=true;
    pthread_attr_t attr;
    status=pthread_attr_init(&attr);
    if(!status){
      status=pthread_attr_setstacksize(&attr,256*1024);
      if(!status)status=pthread_create(&thread_,&attr,watch,this);
      pthread_attr_destroy(&attr);
    }
    if(status)return fail(err,errc::resource_limit,unsigned(status),"could not start optimization deadline watcher");
    started_=true;
    return true;
  }
  ogi::stop_token token() noexcept {return stop_.get_token();}
};

workspace_options owner_options(uint64_t bytes,ogi::stop_token stop) noexcept {
  workspace_options options{};
  options.aggregate_bytes=bytes;
  options.controller_bytes=low(2048*mib,bytes/5);
  options.working_bytes=low(256*mib,bytes/10);
  options.score_bytes=low(1024*mib,bytes/9);
  options.merge_bytes=low(2048*mib,bytes/5);
  options.output_bytes=low(512*mib,bytes/10);
  options.max_nodes=200000;options.max_edges=400000;
  options.max_search_nodes=200000;options.max_search_leaves=100000;
  options.max_active_sites=30000;options.max_node_site_work=full_work;
  options.genome_access=fitch_genome_access::stream_bulk;
  options.emission=fitch_emission::transition_journal;
  options.max_journal_entries=10000000;
  options.cancellation=stop;
  auto& chart=options.native_chart.limits;
  chart={.max_work=300000000000,.max_combinations=1000000,.max_states=1000000,.max_patterns=1000000,
    .max_nodes=source_nodes,.max_edges=source_edges,.cancellation=stop,.relaxation=false};
  return options;
}

fitch_options producer_fitch() noexcept {
  return {.tile_sites=64,.max_active_sites=30000,.max_node_site_work=full_work,
    .genome_access=fitch_genome_access::stream_bulk,.emission=fitch_emission::transition_journal,
    .max_journal_entries=10000000};
}

enum class producer_kind {pure,regional,paid};
struct menu_item {producer_kind kind;int depth;};
constexpr menu_item short_menu[]{{producer_kind::pure,0},{producer_kind::regional,0},
  {producer_kind::paid,0},{producer_kind::paid,1},{producer_kind::paid,2},{producer_kind::paid,3}};
constexpr menu_item long_menu[]{{producer_kind::pure,0},{producer_kind::paid,0},{producer_kind::regional,0},
  {producer_kind::paid,1},{producer_kind::paid,2},{producer_kind::paid,3}};
const char* producer_name(producer_kind kind) noexcept {
  switch(kind){
    case producer_kind::pure:return "pure";
    case producer_kind::regional:return "regional";
    case producer_kind::paid:return "paid";
  }
  return "invalid";
}

struct job_result {
  const char* stop{"unavailable"};
  uint64_t work{},publication_work{},trials{},selected{},attempted{},offers{};
  bool complete{};
};

struct output_state {
  const char* dir{};
  FILE* ledger{};
  uint64_t best_total{no_score},best_ua{};
  bool have_best{};
  path_buffer best{};
  uint64_t serial{},last_chart_ns{},neutral_retained{};
  ~output_state(){if(ledger)fclose(ledger);}

  bool begin(error& err) noexcept {
    path_buffer name{};
    if(!run_path(name,dir,"LEDGER.jsonl",err))return false;
    ledger=fopen(name,"wx");
    return ledger||fail(err,errc::io,0,"could not create optimization ledger");
  }

  bool remember(const char* candidate,uint64_t total,uint64_t ua,error& err) noexcept {
    if(have_best&&total>=best_total)return true;
    const auto length=strlen(candidate);
    if(length>=sizeof(best)||ua>total)return fail(err,errc::invalid_graph,total,"invalid best checked candidate");
    memcpy(best,candidate,length+1);
    best_total=total;best_ua=ua;have_best=true;
    return true;
  }

  bool checkpoint(plateau_owner& owner,const plateau_tree& witness,error& err) noexcept {
    if(have_best&&witness.total>=best_total)return true;
    char name[64];
    snprintf(name,sizeof(name),"checkpoint-%06llu.pb",static_cast<unsigned long long>(owner.generation()));
    path_buffer file{};if(!run_path(file,dir,name,err))return false;
    memory_budget writer{4*mib};native_save_metrics metrics{};
    if(!owner.space().save_graph(witness.handle,file,writer,err,metrics))return false;
    return remember(file,witness.total,witness.ua,err);
  }

  bool clean_ledger(error& err) noexcept {
    const int status=fclose(ledger);ledger=nullptr;
    return !status||fail(err,errc::io,0,"could not close optimization ledger");
  }
};

bool offer_file(plateau_owner& owner,output_state& output,const char* path,uint64_t total,uint64_t ua,
    uint64_t end,bool& complete,error& err) noexcept {
  if(!output.remember(path,total,ua,err))return false;
  const auto current=owner.exact_total();
  const bool neutral=total>=current;
  if(neutral&&(total-current>4||output.neutral_retained>=16)){
    return fprintf(output.ledger,"{\"event\":\"enrichment-offer-screened\",\"TOTAL\":%llu,\"reason\":\"retention_allowance\"}\n",
      static_cast<unsigned long long>(total))>=0||fail(err,errc::io,0,"could not write enrichment admission report");
  }
  if(clock_ns()>=end)return fail(err,errc::resource_limit,0,"enrichment admission reached its deadline");
  const auto began=clock_ns();
  plateau_admission receipt{};
  const char* files[]{path};
  const bool handled=owner.offer(files,1,receipt,err);
  if(!handled&&(!owner.healthy()||!owner.exact()||
      (err.code!=errc::resource_limit&&err.code!=errc::unsupported)))return false;
  if(!handled)complete=false;
  const auto refusal=handled?errc::none:err.code;
  err={};
  if(receipt.verified&&(receipt.best_total!=total||receipt.best_ua!=ua))
    return fail(err,errc::invalid_graph,total,"producer and admission checks disagree");
  if(fprintf(output.ledger,"{\"event\":\"enrichment-offer\",\"TOTAL\":%llu,\"actual_UA\":%llu,"
     "\"admitted\":%s,\"unchanged\":%s,\"pending\":%s,\"refusal\":%u,\"generation\":%llu}\n",
     static_cast<unsigned long long>(total),static_cast<unsigned long long>(ua),receipt.accepted?"true":"false",
     receipt.unchanged?"true":"false",receipt.pending?"true":"false",static_cast<unsigned>(refusal),
     static_cast<unsigned long long>(owner.generation()))<0)
    return fail(err,errc::io,0,"could not write enrichment admission report");
  const bool settled=owner.settle(end,err);
  if(receipt.accepted){
    output.last_chart_ns=clock_ns()-began;
    output.neutral_retained+=neutral;
  }
  return settled;
}

bool stage_pairs_or_pure(plateau_owner& owner,output_state& output,const graph& basis,const menu_item& item,
    uint64_t bytes,uint64_t work,uint64_t producer_end,uint64_t search_end,job_result& job,error& err) noexcept {
  using namespace plateau_detail;
  const auto scratch_bytes=bytes/2;
  const auto staging_bytes=bytes/4;
  constexpr auto writer_bytes=4*mib;
  memory_budget scratch{scratch_bytes},staging{staging_bytes},verified_bytes{bytes-scratch_bytes-staging_bytes-writer_bytes};
  graph candidate;
  const load_options limits{.memory=&verified_bytes,.max_nodes=source_nodes,.max_edges=source_edges};
  deadline_stop cancellation;
  if(!cancellation.start(producer_end,err))return false;
  const auto start=clock_ns();
  if(start>=producer_end){job.stop="time_budget";return true;}
  uint64_t total{},ua{};bool verified{},success{};
  if(item.kind==producer_kind::pure){
    meter search{.limit=work,.deadline=producer_end,.started=start,.problem=err,.cancellation=cancellation.token()};
    meter publication{.limit=full_work,.deadline=producer_end,.started=start,.problem=err,.cancellation=cancellation.token()};
    pure_report report{};
    success=produce_pure(basis,scratch,staging,limits,producer_fitch(),search,publication,candidate,report);
    verified=report.status==pure_status::offer;
    total=report.candidate_total;ua=report.candidate_actual_ua;
    job.complete=report.status==pure_status::flat||verified;
    job.stop=report.stop;job.work=report.work;job.publication_work=report.verification_work;
  }else{
    pair_report report{};
    const pair_policy policy{.deep=item.depth>0,.rung=item.depth,.search_work=work,
      .publication_work=full_work,.deadline_ns=producer_end};
    success=produce_pairs(basis,candidate,limits,scratch,staging,producer_fitch(),policy,report,err,cancellation.token());
    verified=report.verified;total=report.total;ua=report.ua;
    job.complete=report.completed_menu&&!verified;
    job.stop=report.stop;job.work=report.work;job.publication_work=report.publication_work;
  }
  if(!success&&err.code!=errc::resource_limit)return false;
  err={};
  if(!verified)return true;
  ++job.offers;
  char name[64];
  snprintf(name,sizeof(name),"enrichment-%06llu.pb",static_cast<unsigned long long>(output.serial));
  path_buffer path{};if(!run_path(path,output.dir,name,err))return false;
  memory_budget writer{writer_bytes};
  if(!save_native(candidate,path,writer,err))return false;
  return offer_file(owner,output,path,total,ua,search_end,job.complete,err);
}

const char* region_stop(plateau_region_status value) noexcept {
  switch(value){
    case plateau_region_status::complete:return "complete";
    case plateau_region_status::bounded_targets:return "bounded_targets";
    case plateau_region_status::time_budget:return "time_budget";
    case plateau_region_status::memory_budget:return "memory_budget";
    case plateau_region_status::basis_unverified:return "basis_unverified";
    default:return "incomplete";
  }
}

bool stage_regions(plateau_owner& owner,output_state& output,const graph& basis,const plateau_tree& current,
    uint64_t bytes,uint64_t producer_end,uint64_t search_end,uint64_t seed,bool deep,unsigned neutral,
    job_result& job,error& err) noexcept {
  const auto* source=owner.space().graph_view(owner.source(),err);if(!source)return false;
  char name[64];
  snprintf(name,sizeof(name),"regional-%06llu",static_cast<unsigned long long>(output.serial));
  path_buffer prefix{};if(!run_path(prefix,output.dir,name,err))return false;
  deadline_stop cancellation;
  if(!cancellation.start(producer_end,err))return false;
  plateau_region_result result{};
  const plateau_region_options options{.prefix=prefix,.memory_bytes=bytes,.deadline_ns=producer_end,.seed=seed,
    .neutrals=neutral,.geometry_plan=deep};
  const bool success=plateau_search_regions(*source,basis,current.total,current.ua,options,result,err,cancellation.token());
  job={.stop=region_stop(result.status),.work=result.work,.trials=result.trials,.selected=result.selected,
    .attempted=result.attempted_targets,.offers=result.offer_count,.complete=result.registered_plan_complete};
  if(!success&&err.code!=errc::resource_limit)return false;
  err={};
  // Selection and publication finished before any Source mutation. The old
  // numerical basis can now retire as each saved TREE reaches the owner.
  for(size_t i=0;i<result.offer_count;++i){
    const auto& offer=result.offers[i];
    if(!output.remember(offer.path,offer.total,offer.actual_ua,err))return false;
  }
  for(size_t i=0;i<result.offer_count;++i){
    const auto& offer=result.offers[i];
    if(!offer_file(owner,output,offer.path,offer.total,offer.actual_ua,search_end,job.complete,err))return false;
  }
  return true;
}

bool write_job(FILE* file,const menu_item& item,uint64_t generation,uint64_t total,
    const job_result& job,uint64_t began,error& err) noexcept {
  return (fprintf(file,"{\"event\":\"enrichment-job\",\"kind\":\"%s\",\"depth\":%d,\"generation\":%llu,"
    "\"input_TOTAL\":%llu,\"complete\":%s,\"stop\":\"%s\",\"work\":%llu,\"publication_work\":%llu,"
    "\"trials\":%llu,\"selected\":%llu,\"attempted_targets\":%llu,\"offers\":%llu,\"wall_ns\":%llu}\n",
    producer_name(item.kind),item.depth,static_cast<unsigned long long>(generation),static_cast<unsigned long long>(total),
    job.complete?"true":"false",job.stop,static_cast<unsigned long long>(job.work),
    static_cast<unsigned long long>(job.publication_work),static_cast<unsigned long long>(job.trials),
    static_cast<unsigned long long>(job.selected),static_cast<unsigned long long>(job.attempted),
    static_cast<unsigned long long>(job.offers),static_cast<unsigned long long>(clock_ns()-began))>=0&&fflush(file)==0)
    ||fail(err,errc::io,0,"could not write optimization job receipt");
}

const char* enrich(plateau_owner& owner,output_state& output,uint64_t search_end,uint64_t bytes,uint64_t seed,
    bool deep,uint64_t& rounds,error& err) noexcept {
  const auto& menu=deep?long_menu:short_menu;
  uint64_t neutral_at=no_score;
  while(clock_ns()<search_end){
    plateau_tree opening{};
    if(!owner.exact_tree(opening,err))return "enrichment_chart_incomplete";
    if(!output.checkpoint(owner,opening,err))return "enrichment_checkpoint_failed";
    const auto generation=owner.generation();
    bool complete=true;
    for(const auto item:menu){
      const auto now=clock_ns();
      const auto repair_reserve=high(4*ns,output.last_chart_ns);
      if(now>=search_end||search_end-now<=repair_reserve)return "enrichment_time_limit";
      plateau_tree current{};if(!owner.exact_tree(current,err))return "enrichment_chart_incomplete";
      const auto* basis=owner.space().graph_view(current.handle,err);if(!basis)return "enrichment_chart_incomplete";
      auto work=normal_work;
      uint64_t allowance=deep?110*ns:40*ns;
      if(item.kind==producer_kind::regional)allowance=(deep?320:220)*ns;
      if(deep&&item.kind==producer_kind::paid&&item.depth==3){work=120000000;allowance=205*ns;}
      const auto producer_end=now+low(allowance,search_end-now-repair_reserve);
      if(producer_end<=now)return "enrichment_time_limit";
      const auto job_generation=owner.generation();
      ++output.serial;
      job_result job{};
      bool okay{};
      if(item.kind==producer_kind::regional){
        const unsigned neutral=current.total!=neutral_at;neutral_at=current.total;
        okay=stage_regions(owner,output,*basis,current,bytes,producer_end,search_end,seed+output.serial,deep,neutral,job,err);
      }else okay=stage_pairs_or_pure(owner,output,*basis,item,bytes,work,producer_end,search_end,job,err);
      if(!write_job(output.ledger,item,job_generation,current.total,job,now,err))return "ledger_failed";
      if(!okay||!owner.exact())return "enrichment_repair_incomplete";
      complete=complete&&job.complete;
      if(owner.exact_total()<opening.total){complete=false;break;}
    }
    ++rounds;
    if(fprintf(output.ledger,"{\"event\":\"plateau-enrichment-round\",\"round\":%llu,\"start_generation\":%llu,"
        "\"end_generation\":%llu,\"start_TOTAL\":%llu,\"end_TOTAL\":%llu,\"menu_complete\":%s}\n",
        static_cast<unsigned long long>(rounds),static_cast<unsigned long long>(generation),
        static_cast<unsigned long long>(owner.generation()),static_cast<unsigned long long>(opening.total),
        static_cast<unsigned long long>(owner.exact_total()),complete?"true":"false")<0||fflush(output.ledger)!=0){
      fail(err,errc::io,0,"could not write enrichment round receipt");return "ledger_failed";
    }
    if(owner.generation()!=generation)continue;
    if(output.have_best&&output.best_total<owner.exact_total())return "enrichment_offers_pending";
    return complete?"declared_enrichment_plateau":"enrichment_scope_incomplete";
  }
  return "enrichment_time_limit";
}

struct run_result {
  const char* stop{"source_unavailable"};
  plateau_spr_report spr{};
  plateau_tree terminal{};
  uint64_t handoff{no_score},generation{},rounds{},elapsed{};
  bool have_source{},exact{},qualified{};
};

bool write_tree(FILE* file,const char* path,uint64_t total,uint64_t ua) noexcept {
  return fputs("{\"witness\":{\"path\":",file)>=0&&json_string(file,path)&&
    fprintf(file,"},\"score\":{\"TOTAL\":%llu,\"actual_UA\":%llu}}",
      static_cast<unsigned long long>(total),static_cast<unsigned long long>(ua))>=0;
}

bool write_result(const output_state& out,const run_result& result,const plateau_options& options,
    const int (&cpus)[4],const path_buffer& source,const path_buffer& witness,int code,error& err) noexcept {
  path_buffer name{},temporary{};
  if(!run_path(name,out.dir,"RESULT.json",err)||!run_path(temporary,out.dir,".RESULT.json.partial",err))return false;
  FILE* file=fopen(temporary,"wx");if(!file)return fail(err,errc::io,0,"could not create optimization result");
  const auto u=[](uint64_t n) noexcept{return static_cast<unsigned long long>(n);};
  bool okay=fprintf(file,"{\n\"status\":\"%s\",\"controller\":\"native\",\"optimizer_stop\":\"%s\","
    "\"wall_ns\":%llu,\"generation\":%llu,\"terminal_chart_exact\":%s,\"plateau\":{\"status\":\"%s\",\"rounds\":%llu},"
    "\n\"settings\":{\"cpus\":[%d,%d,%d,%d],\"memory_mib\":%llu,\"seed\":%llu,\"spr_seconds\":%llu,\"seconds\":%llu},"
    "\n\"handoff\":",code==2?"failed":"checked",result.stop,u(result.elapsed),u(result.generation),result.exact?"true":"false",
    result.qualified?"qualified":"unresolved",u(result.rounds),cpus[0],cpus[1],cpus[2],cpus[3],u(options.memory_mib),
    u(options.seed),u(options.spr_seconds),u(options.seconds))>=0;
  const auto& spr=result.spr;
  if(result.handoff!=no_score)okay=okay&&fprintf(file,"{\"latest_exact_total\":%llu,\"reason\":\"%s\",\"issued\":%llu,"
    "\"checked\":%llu,\"native_capped\":%llu,\"worker_censored\":%llu,\"worker_failed\":%llu,\"completed_drift\":%llu,"
    "\"offers_admitted\":%llu,\"offers_refused\":%llu,\"offers_deferred\":%llu,\"neutral_retained\":%llu,\"waves\":%llu}",
    u(result.handoff),spr.reason,u(spr.issued),u(spr.checked),u(spr.native_capped),u(spr.worker_censored),u(spr.worker_failed),
    u(spr.completed_drift),u(spr.offers_admitted),u(spr.offers_refused),u(spr.offers_deferred),u(spr.neutral_retained),u(spr.waves))>=0;
  else okay=okay&&fputs("null",file)>=0;
  okay=okay&&fputs(",\n\"terminal_chart\":",file)>=0;
  if(result.exact)okay=okay&&write_tree(file,witness,result.terminal.total,result.terminal.ua);
  else okay=okay&&fputs("null",file)>=0;
  okay=okay&&fputs(",\n\"best_checked\":",file)>=0;
  if(out.have_best)okay=okay&&write_tree(file,out.best,out.best_total,out.best_ua);
  else okay=okay&&fputs("null",file)>=0;
  okay=okay&&fputs(",\n\"source\":",file)>=0;
  if(result.have_source)okay=okay&&fputs("{\"path\":",file)>=0&&json_string(file,source)&&fputc('}',file)!=EOF;
  else okay=okay&&fputs("null",file)>=0;
  okay=okay&&fputs("\n}\n",file)>=0;
  if(fclose(file)!=0)okay=false;
  if(okay)okay=link(temporary,name)==0;
  unlink(temporary);
  return okay||fail(err,errc::io,0,"could not publish optimization result");
}

bool ordinary_founder(workspace& space,object_handle source,bool& deep,error& err) noexcept {
  const auto* graph=space.graph_view(source,err);if(!graph)return false;
  if(graph->nodes.size()<2||graph->edges.size()!=graph->nodes.size()-1||graph->root>=graph->nodes.size()||
     graph->nodes[graph->root].kind!=node_kind::ua||graph->nodes[graph->root].outgoing_count!=1||
     graph->nodes[graph->root].genome.count||graph->nodes[graph->root].genome.id)
    return fail(err,errc::invalid_graph,0,"optimization requires one ordinary reference-UA TREE");
  deep=graph->nodes.size()>12000;
  return true;
}

void run_search(workspace& space,plateau_owner& owner,output_state& output,const plateau_options& options,
    const int (&cpus)[4],uint64_t started,uint64_t search_end,uint64_t worker_bytes,ogi::stop_token cancel,
    run_result& result,error& err) noexcept {
  object_handle source{};bool deep{};
  if(!space.load("plateau_founder",options.source,source,err))return;
  if(!ordinary_founder(space,source,deep,err)){
    result.stop="plateau_requires_single_tree";return;
  }
  if(!owner.open(source,err)||!owner.settle(search_end,err)){
    // Keep a checked feasible TREE even when the opening chart is bounded.
    error fallback_error{};
    uint64_t total{},ua{};
    path_buffer fallback{};
    memory_budget writer{4*mib};
    native_save_metrics metrics{};
    const resident_fitch_request request{source,"plateau_checked_founder"};
    object_handle checked[4]{};
    resident_fitch_report receipt{};
    if(space.fitch_trees(&request,1,checked,receipt,fallback_error)&&receipt.published==1){
      const auto* graph=space.graph_view(checked[0],fallback_error);
      if(graph&&plateau_tree_score(*graph,total,ua,fallback_error)&&
         total==receipt.jobs[0].validation.score&&ua==receipt.jobs[0].validation.ua_score&&
         run_path(fallback,output.dir,"founder.pb",fallback_error)&&
         space.save_graph(checked[0],fallback,writer,fallback_error,metrics))
        (void)output.remember(fallback,total,ua,fallback_error);
    }
    result.stop="opening_chart_incomplete";
    return;
  }
  plateau_tree founder{};
  if(!owner.exact_tree(founder,err)||!output.checkpoint(owner,founder,err))return;
  result.stop="plateau_spr_window_exhausted_during_startup";
  const auto spr_end=low(search_end,started+options.spr_seconds*ns);
  const auto now=clock_ns();
  if(now>=spr_end||spr_end-now<=6*ns)return;
  path_buffer spr_fallback{};
  if(!run_path(spr_fallback,output.dir,"spr-unadmitted.pb",err))return;
  const plateau_spr_options spr_policy{.deadline_ns=spr_end,.handoff_deadline_ns=search_end,.worker_bytes=worker_bytes,
    .seed=options.seed,.lane_count=static_cast<size_t>(low(3,high(1,worker_bytes/(768*mib)))),
    .cpus={cpus[0],cpus[1],cpus[2],cpus[3]},.deep=deep,.ledger=output.ledger,
    .unadmitted_witness_path=spr_fallback,.cancellation=cancel};
  result.stop="spr_chart_incomplete";
  const bool spr_okay=run_plateau_spr(space,owner,spr_policy,result.spr,err);
  if(result.spr.unadmitted_published&&
     !output.remember(spr_fallback,result.spr.best_worker_total,result.spr.best_worker_ua,err))return;
  if(!spr_okay||!owner.settle(search_end,err))return;
  plateau_tree handoff{};
  if(!owner.exact_tree(handoff,err)||!output.checkpoint(owner,handoff,err))return;
  result.handoff=handoff.total;
  if(fprintf(output.ledger,"{\"event\":\"spr-handoff\",\"latest_exact_total\":%llu,\"actual_UA\":%llu,"
    "\"generation\":%llu,\"checked\":%llu}\n",static_cast<unsigned long long>(handoff.total),
    static_cast<unsigned long long>(handoff.ua),static_cast<unsigned long long>(owner.generation()),
    static_cast<unsigned long long>(result.spr.checked))<0||fflush(output.ledger)!=0){
    fail(err,errc::io,0,"could not write SPR handoff receipt");result.stop="ledger_failed";return;
  }
  if(!result.spr.checked){result.stop="plateau_spr_without_checked_endpoint";return;}
  output.neutral_retained=result.spr.neutral_retained;
  result.stop=enrich(owner,output,search_end,worker_bytes,options.seed,deep,result.rounds,err);
  if(result.spr.offers_deferred&&strcmp(result.stop,"declared_enrichment_plateau")==0)
    result.stop="spr_offers_pending";
}
} // namespace

const char* plateau_options_error(const plateau_options& options) noexcept {
  if(!options.source||!options.source[0]||!options.out||!options.out[0])return "optimization requires source and output paths";
  if(options.memory_mib<1024||options.memory_mib>__UINT64_MAX__/mib)return "invalid optimization memory allowance";
  if(options.spr_seconds<10||options.seconds>__UINT64_MAX__/ns||options.seconds<=15||
     options.spr_seconds>=options.seconds-15)return "optimization needs separate SPR and enrichment windows";
  if(options.explicit_cpu_list){
    for(unsigned i=0;i<4;++i){
      if(options.cpus[i]>=CPU_SETSIZE)return "CPU identity is out of range";
      for(unsigned j=0;j<i;++j)if(options.cpus[i]==options.cpus[j])return "CPU identities must be distinct";
    }
  }
  return nullptr;
}
int optimize_plateau(const plateau_options& options,FILE* progress,FILE* diagnostics) noexcept {
  const auto diagnostic=[&](const char* reason) noexcept {
    if(diagnostics)fprintf(diagnostics,"larch3 optimize: %s\n",reason);
  };
  if(const auto* reason=plateau_options_error(options)){diagnostic(reason);return 2;}
  const auto started=clock_ns();
  uint64_t deadline{};
  if(!started||!checked_add(started,options.seconds*ns,deadline)){
    diagnostic("optimization deadline cannot be represented");return 2;
  }
  error err{};int cpus[4]{};
  if(!choose_cpus(options,cpus,err)){diagnostic(err.message);return 2;}
  owner_affinity affinity;
  if(!affinity.bind(cpus[0],err)){diagnostic(err.message);return 2;}
  if(strlen(options.out)>=path_capacity-128||mkdir(options.out,0700)!=0){
    diagnostic("could not create a new optimization output directory");return 2;
  }
  path_buffer resolved{};
  if(!realpath(options.out,resolved)){
    diagnostic("could not resolve optimization output directory");return 2;
  }
  path_buffer source_path{},winner_path{};
  output_state out{.dir=resolved};
  if(!run_path(source_path,resolved,"source.pb",err)||!run_path(winner_path,resolved,"witness.pb",err)||!out.begin(err)){
    diagnostic(err.message);return 2;
  }
  const auto total_bytes=options.memory_mib*mib;
  const auto host_bytes=low(total_bytes/4,512*mib);
  const auto shared_bytes=(total_bytes-host_bytes)/100*55;
  const auto worker_bytes=total_bytes-host_bytes-shared_bytes;
  const auto owner_bytes=shared_bytes-64*mib;
  struct stat info{};
  const auto large_file=stat(options.source,&info)==0&&info.st_size>int64_t(mib);
  const auto reserve=low(options.seconds/3,large_file?92:10)*ns;
  const auto search_end=deadline-reserve;
  deadline_stop cancellation;
  if(!cancellation.start(deadline,err)){diagnostic(err.message);return 2;}
  auto token=cancellation.token();
  int code{};run_result result{};
  {
    memory_budget memory{low(512*mib,owner_bytes/12)};
    workspace space{memory,owner_options(owner_bytes,token)};
    const plateau_owner_limits limits{.membership_owner_bytes=low(64*mib,host_bytes/4),
      .membership_query_bytes=low(128*mib,host_bytes/2),.cancellation=token};
    plateau_owner owner{space,limits};
    run_search(space,owner,out,options,cpus,started,search_end,worker_bytes,token,result,err);
    const error search_error=err;
    if(owner.source().owner){
      memory_budget writer{4*mib};native_save_metrics saved{};
      error output_error{};
      if(owner.healthy()&&!owner.exact()){
        // Use the terminal reserve for pending chart work, with time left
        // to serialize the checked Source and witness.
        const auto publication_reserve=low(reserve/2,high(4*ns,out.last_chart_ns));
        error settlement_error{};
        (void)owner.settle(deadline-publication_reserve,settlement_error);
        if(err.code==errc::none)err=settlement_error;
      }
      result.have_source=space.save_graph(owner.source(),source_path,writer,output_error,saved);
      if(!result.have_source){
        unlink(source_path);
        result.stop="source_publication_failed";err=output_error;
      }
      if(result.have_source&&owner.exact()&&owner.finish(result.terminal,output_error)){
        result.exact=space.save_graph(result.terminal.handle,winner_path,writer,output_error,saved);
        if(result.exact) (void)out.remember(winner_path,result.terminal.total,result.terminal.ua,output_error);
        else unlink(winner_path);
      }
      if(result.have_source&&output_error.code!=errc::none){
        result.stop="terminal_publication_incomplete";
        if(err.code==errc::none)err=output_error;
      }
    }
    result.generation=owner.generation();
    result.qualified=result.exact&&result.have_source&&search_error.code==errc::none&&err.code==errc::none&&
      strcmp(result.stop,"declared_enrichment_plateau")==0&&out.best_total==result.terminal.total;
  }
  const bool failed=err.code!=errc::none&&err.code!=errc::resource_limit;
  code=failed||!out.have_best?2:result.qualified?0:3;
  result.elapsed=clock_ns()-started;
  if(!out.clean_ledger(err)||!write_result(out,result,options,cpus,source_path,winner_path,code,err)){
    diagnostic(err.message);return 2;
  }
  if(progress)fprintf(progress,"optimize status=%s stop=%s checked=%u total=%llu actual_ua=%llu\n",
    result.qualified?"qualified":code==3?"bounded":"failed",result.stop,unsigned(out.have_best),
    static_cast<unsigned long long>(out.have_best?out.best_total:0),static_cast<unsigned long long>(out.have_best?out.best_ua:0));
  if(code==2)diagnostic(err.code==errc::none?result.stop:err.message);
  return code;
}
} // namespace ogi_phylo::larch3
