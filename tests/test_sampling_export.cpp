#include "sampling_fixture.hpp"
#include <ogi_phylo/sampling_session.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace sampling_test;
namespace {
int failures{};
constexpr sampling_output_mode outputs[]{sampling_output_mode::owned,
  sampling_output_mode::source_view,sampling_output_mode::view_materialized};
constexpr const char* suffixes[]{"pb","map"};
void check(bool value,int line) { if(!value) { printf("sampling export assertion failed at %d\n",line); ++failures; } }
#define CHECK(value) check(bool(value),__LINE__)
void path(char* out,size_t size,const char* prefix,uint64_t id,const char* suffix) {
  snprintf(out,size,"%s.sample-%llu.%s",prefix,(unsigned long long)id,suffix);
}
bool equal_files(const char* a,const char* b) {
  const auto x=open(a,O_RDONLY|O_CLOEXEC),y=open(b,O_RDONLY|O_CLOEXEC);
  if(x<0||y<0) { if(x>=0)close(x); if(y>=0)close(y); return false; }
  uint8_t left[4096],right[4096]; bool equal=true;
  for(;;) {
    const auto n=read(x,left,sizeof(left)),m=read(y,right,sizeof(right));
    if(n<0||m!=n||(n&&memcmp(left,right,size_t(n)))) { equal=false; break; }
    if(!n)break;
  }
  close(x);close(y);return equal;
}
void remove_pairs(const char* prefix,uint64_t start,uint64_t count) {
  char name[256];
  for(uint64_t id=start;id<start+count;++id)for(const auto* suffix:suffixes) {
    path(name,sizeof(name),prefix,id,suffix); if(unlink(name)!=0)CHECK(errno==ENOENT);
  }
}
bool create_sentinel(const char* prefix,uint64_t id,const char* suffix) {
  char name[256];path(name,sizeof(name),prefix,id,suffix);
  const auto fd=open(name,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
  if(fd<0)return false; const bool good=write(fd,"untouched",9)==9;return close(fd)==0&&good;
}
bool sentinel_untouched(const char* prefix,uint64_t id,const char* suffix) {
  char name[256];path(name,sizeof(name),prefix,id,suffix);const auto fd=open(name,O_RDONLY|O_CLOEXEC);
  if(fd<0)return false;char bytes[10]{};const auto n=read(fd,bytes,sizeof(bytes));close(fd);
  return n==9&&!memcmp(bytes,"untouched",9);
}
sampling_session_options options(memory_budget& controller,storage_backend pool,genome_mode mode,
                                  sampling_output_mode output,uint64_t waves=2,uint64_t width=4) {
  return {.graphs={.storage=pool,.genomes=mode,.force_hash_collisions=true},
    .batch={.memory=&controller,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20},
    .waves=waves,.width=width,.start=37,.seed=1979,.job_bytes=uint64_t{16}<<20,
    .mode=output,.consume=true,.export_workers=4};
}
void identity(storage_backend pool,genome_mode genome,sampling_output_mode output) {
  char directory[]="/tmp/ogi-phylo-parallel-export-XXXXXX";CHECK(mkdtemp(directory));
  char serial[192],parallel[192];snprintf(serial,sizeof(serial),"%s/serial",directory);
  snprintf(parallel,sizeof(parallel),"%s/parallel",directory);
  memory_budget source_memory{uint64_t{32}<<20},controller{uint64_t{128}<<20};
  {
    graph source{};error err{};load_options source_options{.memory=&source_memory};
    CHECK(fixture(source,source_options,err,true));frozen_tables frozen{source};
    sampling_session session{};CHECK(session.initialize(source,options(controller,pool,genome,output),err));
    const auto control_allocations=controller.allocation_count(),control_live=controller.current();
    const auto runtime=session.metrics().executor;
    sampling_export_job records[4]{};
    sampling_export_batch_metrics batch{};
    records[0].allocation_delta=991;
    CHECK(!session.export_wave(parallel,records,4,batch,err));CHECK(records[0].allocation_delta==991);
    for(uint64_t wave=0;wave<2;++wave) {
      CHECK(session.run_wave(err));size_t count{},journal_count{};
      const auto* jobs=session.last_wave(count);const auto* journal=session.job_journal(journal_count);
      CHECK(count==4&&journal_count==(wave+1)*4);
      const auto source_id=jobs[0].view?jobs[0].view->source_node_id(0):uint64_t(jobs[0].output->nodes[0].source_id);
      if(!wave) {
        CHECK(!session.run_wave(err));size_t unchanged{};CHECK(session.last_wave(unchanged)==jobs&&unchanged==count);
        CHECK((jobs[0].view?jobs[0].view->source_node_id(0):uint64_t(jobs[0].output->nodes[0].source_id))==source_id);
      }
      const auto kernel_record=journal[wave*4];
      uint64_t allocations[4]{},copies[4]{},live[4]{};
      for(size_t slot=0;slot<count;++slot) {
        sample_export_metrics serial_metrics{};CHECK(save_sample_pair(jobs[slot],1979,serial,err,serial_metrics));
        CHECK(serial_metrics.native_complete&&serial_metrics.map_complete);
        CHECK(serial_metrics.native.encoded_bytes==serial_metrics.native.bytes_written);
        CHECK(serial_metrics.map.encoded_bytes==serial_metrics.map.bytes_written);
        CHECK(serial_metrics.map.encoded_bytes==40+8*(jobs[slot].sampling.selected_nodes+jobs[slot].sampling.selected_edges));
        live[slot]=jobs[slot].options.memory->current();
        allocations[slot]=jobs[slot].options.memory->allocation_count();copies[slot]=jobs[slot].options.memory->tracked_copy_bytes();
      }
      records[0].allocation_delta=991;
      CHECK(!session.export_wave(nullptr,records,count,batch,err));CHECK(records[0].allocation_delta==991);
      CHECK(!session.export_wave(parallel,records,count-1,batch,err));CHECK(records[0].allocation_delta==991);
      CHECK(session.export_wave(parallel,records,count,batch,err));
      CHECK(batch.started&&batch.workers_requested==4&&batch.workers_used==4&&batch.submitted==4&&batch.succeeded==4);
      CHECK(!batch.failed&&!batch.cancelled&&batch.total_ns&&batch.aggregate_reserved_bytes<=uint64_t{256}<<20);
      for(size_t slot=0;slot<count;++slot) {
        const auto& record=records[slot];CHECK(record.sample==jobs+slot&&record.status==sampling_job_status::succeeded);
        CHECK(record.problem.code==errc::none&&record.metrics.native_complete&&record.metrics.map_complete);
        CHECK(record.allocation_delta==3&&record.copy_delta==0);
        CHECK(jobs[slot].options.memory->allocation_count()==allocations[slot]+record.allocation_delta);
        CHECK(jobs[slot].options.memory->tracked_copy_bytes()==copies[slot]);
        CHECK(jobs[slot].options.memory->current()==live[slot]&&!jobs[slot].options.memory->scratch_current());
        char a[256],b[256];for(const auto* suffix:suffixes) {
          path(a,sizeof(a),serial,jobs[slot].id,suffix);path(b,sizeof(b),parallel,jobs[slot].id,suffix);CHECK(equal_files(a,b));
        }
      }
      const auto completed=records[0];CHECK(!session.export_wave(parallel,records,count,batch,err));
      CHECK(records[0].sample==completed.sample&&records[0].metrics.total_ns==completed.metrics.total_ns);
      CHECK(!memcmp(journal+wave*4,&kernel_record,sizeof(kernel_record)));
      CHECK(controller.allocation_count()==control_allocations&&controller.current()==control_live);
      const auto after=session.metrics();CHECK(after.source_preparations==1&&after.executor_preparations==1);
      CHECK(after.executor.queue_bytes==runtime.queue_bytes&&after.executor.frame_bytes==runtime.frame_bytes);
      CHECK(after.executor.scope_bytes==runtime.scope_bytes&&after.runtime_virtual_bytes==runtime.virtual_bytes);
      CHECK(frozen.unchanged(source));
    }
    CHECK(session.terminal());
  }
  CHECK(!source_memory.current()&&!controller.current()&&!controller.scratch_current());
  remove_pairs(serial,37,8);remove_pairs(parallel,37,8);CHECK(rmdir(directory)==0);
}
void failures_and_cancellation(storage_backend pool,sampling_output_mode mode) {
  char directory[]="/tmp/ogi-phylo-parallel-failure-XXXXXX";CHECK(mkdtemp(directory));
  char prefix[192];snprintf(prefix,sizeof(prefix),"%s/output",directory);
  memory_budget source_memory{uint64_t{32}<<20};graph source{};error err{};
  load_options so{.memory=&source_memory};CHECK(fixture(source,so,err,true));frozen_tables frozen{source};
  for(unsigned variant=0;variant<3;++variant) {
    memory_budget controller{uint64_t{128}<<20};ogi::stop_source cancellation{};
    {
      sampling_session session{};auto requested=options(controller,pool,genome_mode::shared,mode);
      requested.batch.cancellation=cancellation.get_token();CHECK(session.initialize(source,requested,err));
      CHECK(session.run_wave(err));size_t count{};const auto* jobs=session.last_wave(count);CHECK(count==4);
      sampling_export_job records[4]{};sampling_export_batch_metrics batch{};
      void* held{};
      if(variant==0) {
        CHECK(create_sentinel(prefix,37,"pb"));CHECK(create_sentinel(prefix,38,"map"));
      } else if(variant==1) {
        auto& budget=*jobs[0].options.memory;const auto remaining=budget.limit()-budget.current();
        CHECK(remaining>64);held=budget.allocate(size_t(remaining-32),err);CHECK(held);
      } else CHECK(cancellation.request_stop());
      CHECK(!session.export_wave(prefix,records,count,batch,err));CHECK(session.terminal());
      CHECK(batch.started);
      if(variant==0) {
        CHECK(batch.submitted==4&&batch.failed==2&&batch.succeeded==2&&!batch.cancelled);
        CHECK(records[0].status==sampling_job_status::failed&&records[0].problem.code==errc::io);
        CHECK(!records[0].metrics.native_complete&&!records[0].metrics.native.bytes_written);
        CHECK(records[1].status==sampling_job_status::failed&&records[1].metrics.native_complete);
        CHECK(!records[1].metrics.map_complete&&!records[1].metrics.map.bytes_written);
        CHECK(sentinel_untouched(prefix,37,"pb")&&sentinel_untouched(prefix,38,"map"));
        CHECK(err.code==records[0].problem.code&&err.offset==records[0].problem.offset);
      } else if(variant==1) {
        CHECK(batch.submitted==4&&batch.failed==1&&batch.succeeded==3&&!batch.cancelled);
        CHECK(records[0].problem.code==errc::resource_limit&&!records[0].metrics.native_complete);
        CHECK(!records[0].metrics.native.bytes_written&&!records[0].metrics.map.bytes_written);
        jobs[0].options.memory->deallocate(held);
      } else {
        CHECK(!batch.succeeded&&!batch.failed&&batch.cancelled==4);
        for(const auto& record:records)CHECK(record.status==sampling_job_status::cancelled&&
          !record.metrics.native.bytes_written&&!record.metrics.map.bytes_written&&!record.allocation_delta);
      }
      for(size_t slot=0;slot<count;++slot)CHECK(jobs[slot].status==sampling_job_status::succeeded&&
        !jobs[slot].options.memory->scratch_current());
      CHECK(!session.run_wave(err)&&!session.export_wave(prefix,records,count,batch,err));
      CHECK(frozen.unchanged(source));
    }
    CHECK(!controller.current()&&!controller.scratch_current());remove_pairs(prefix,37,4);
  }
  CHECK(rmdir(directory)==0);
}
void executor_validation() {
  memory_budget source_memory{uint64_t{32}<<20},controller{uint64_t{64}<<20};graph source{};error err{};
  load_options so{.memory=&source_memory};CHECK(fixture(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
  memory_budget sample_memory{uint64_t{16}<<20};graph output{};sampling_metrics sampled{};
  auto sample_options=so;sample_options.memory=&sample_memory;
  CHECK(sampler.sample(1979,1,output,sample_options,sampled,err));CHECK(sampler.verify(output,sample_options,err));
  sampling_job job{.id=1,.output=&output,.options=sample_options,.status=sampling_job_status::succeeded};
  sampling_executor executor{};sampling_batch_options opts{.memory=&controller,.workers=1,.aggregate_owned_bytes=uint64_t{128}<<20};
  CHECK(executor.initialize(1,opts,err));sampling_export_job record{.sample=&job};record.allocation_delta=777;
  sampling_export_batch_metrics batch{};const auto allocations=controller.allocation_count();
  CHECK(!executor.run_exports(sampler,1979,nullptr,&record,1,batch,err));CHECK(record.allocation_delta==777);
  CHECK(!batch.started);
  job.status=sampling_job_status::failed;
  CHECK(!executor.run_exports(sampler,1979,"/no-created-output",&record,1,batch,err));CHECK(record.allocation_delta==777);
  job.status=sampling_job_status::succeeded;record.status=sampling_job_status::running;
  CHECK(!executor.run_exports(sampler,1979,"/no-created-output",&record,1,batch,err));CHECK(record.allocation_delta==777);
  CHECK(controller.allocation_count()==allocations);
  char directory[]="/tmp/ogi-phylo-export-one-XXXXXX";CHECK(mkdtemp(directory));
  char prefix[192];snprintf(prefix,sizeof(prefix),"%s/output",directory);record.status=sampling_job_status::pending;
  CHECK(executor.run_exports(sampler,1979,prefix,&record,1,batch,err));
  CHECK(batch.started&&batch.workers_requested==1&&batch.workers_used==1&&batch.submitted==1&&batch.succeeded==1);
  CHECK(record.metrics.native_complete&&record.metrics.map_complete&&record.allocation_delta==3);
  CHECK(controller.allocation_count()==allocations);remove_pairs(prefix,1,1);CHECK(rmdir(directory)==0);
  constexpr uint32_t invalid_workers[]{0,2,65};
  for(uint32_t invalid:invalid_workers) {
    sampling_session session{};auto requested=options(controller,storage_backend::chain,genome_mode::shared,sampling_output_mode::owned);
    requested.export_workers=invalid;CHECK(!session.initialize(source,requested,err));CHECK(controller.allocation_count()==allocations);
  }
}
void admission_preserves_records() {
  char directory[]="/tmp/ogi-phylo-export-preflight-XXXXXX";CHECK(mkdtemp(directory));
  char prefix[192];snprintf(prefix,sizeof(prefix),"%s/output",directory);
  memory_budget source_memory{uint64_t{32}<<20},controller{uint64_t{128}<<20};
  {
    graph source{};error err{};load_options so{.memory=&source_memory};CHECK(fixture(source,so,err));
    sampling_session session{};auto requested=options(controller,storage_backend::chain,genome_mode::shared,
      sampling_output_mode::source_view);requested.batch.aggregate_owned_bytes=uint64_t{80}<<20;
    CHECK(session.initialize(source,requested,err));CHECK(session.run_wave(err));
    size_t count{};const auto* jobs=session.last_wave(count);CHECK(count==4);
    sampling_export_job records[4]{};records[0].allocation_delta=777;
    sampling_export_batch_metrics batch{};
    CHECK(!session.export_wave(prefix,reinterpret_cast<sampling_export_job*>(const_cast<sampling_job*>(jobs)),count,batch,err));
    CHECK(!batch.started&&!session.terminal()&&jobs[0].status==sampling_job_status::succeeded);
    size_t journal_count{},wave_count{};const auto* journal=session.job_journal(journal_count);
    const auto* waves=session.wave_journal(wave_count);CHECK(journal_count==4&&wave_count==1);
    const auto first_job=journal[0];const auto first_wave=waves[0];
    CHECK(!session.export_wave(prefix,reinterpret_cast<sampling_export_job*>(
      const_cast<sampling_session_job_record*>(journal)),count,batch,err));
    CHECK(!batch.started&&!session.terminal()&&!memcmp(journal,&first_job,sizeof(first_job)));
    CHECK(!session.export_wave(prefix,reinterpret_cast<sampling_export_job*>(
      const_cast<sampling_session_wave_record*>(waves)),count,batch,err));
    CHECK(!batch.started&&!session.terminal()&&!memcmp(waves,&first_wave,sizeof(first_wave)));
    char absent[256];path(absent,sizeof(absent),prefix,37,"pb");CHECK(access(absent,F_OK)!=0);
    auto* held=controller.allocate(size_t(uint64_t{24}<<20),err);CHECK(held);
    CHECK(!session.export_wave(prefix,records,count,batch,err));
    CHECK(err.code==errc::resource_limit&&!batch.started&&!session.terminal()&&records[0].allocation_delta==777);
    controller.deallocate(held);CHECK(session.export_wave(prefix,records,count,batch,err));CHECK(batch.started);
    CHECK(session.run_wave(err));CHECK(session.export_wave(prefix,records,count,batch,err));
  }
  CHECK(!source_memory.current()&&!controller.current());remove_pairs(prefix,37,8);CHECK(rmdir(directory)==0);
}
// A fixed star has no random topology choices. Its runtime node/edge IDs are
// exactly the public BFS order, deliberately unlike its legacy source_id data.
constexpr uint64_t rollover_leaves=4096,rollover_nodes=rollover_leaves+2;
constexpr uint64_t rollover_edges=rollover_leaves+1;
constexpr uint64_t rollover_bytes=40+8*(rollover_nodes+rollover_edges);
bool rollover_fixture(graph& source,const load_options& opts,error& err) {
  if(!source.initialize({.nodes=rollover_nodes,.edges=rollover_edges,
       .strings=1+rollover_leaves*10,.samples=rollover_leaves},opts,err))return false;
  source.strings[0]='A';source.reference_sequence={0,1};
  for(uint64_t n=0;n<rollover_nodes;++n)source.nodes[n].source_id=int64_t(100000+17*n);
  for(uint64_t leaf=0;leaf<rollover_leaves;++leaf) {
    char name[10];if(snprintf(name,sizeof(name),"leaf-%04u",unsigned(leaf))!=9)return false;
    const auto offset=1+10*leaf;
    for(uint64_t c=0;c<10;++c)source.strings[offset+c]=uint8_t(name[c]);
    source.samples[leaf]={offset,9};auto& out=source.nodes[leaf+2];
    out.samples_begin=leaf;out.sample_count=1;out.compat_sample_present=true;
    out.compat_sample=source.samples[leaf];
  }
  source.edges[0]={.source_id=200000,.parent=0,.child=1,.clade=0,.weight=1};
  for(uint64_t e=1;e<rollover_edges;++e)
    source.edges[e]={.source_id=int64_t(200000+11*e),.parent=1,.child=e+1,.clade=e-1,.weight=1};
  return finalize_graph(source,opts,err);
}
bool read_exact(int fd,uint8_t* bytes,size_t count) {
  size_t offset{};
  while(offset<count) {
    const auto n=read(fd,bytes+offset,count-offset);
    if(n<0&&errno==EINTR)continue;
    if(n<=0)return false;
    offset+=size_t(n);
  }
  return true;
}
bool read_le64(int fd,uint64_t& value) {
  uint8_t bytes[8];if(!read_exact(fd,bytes,sizeof(bytes)))return false;
  value=0;for(unsigned c=0;c<8;++c)value|=uint64_t(bytes[c])<<(8*c);
  return true;
}
// Decode the wire independently, including an intentionally retained partial
// file. No production encoder/decoder supplies the expected bytes or IDs.
bool rollover_map(const char* filename,uint64_t seed,uint64_t id,uint64_t byte_count) {
  if(byte_count<40||(byte_count-40)%8||byte_count>rollover_bytes)return false;
  const auto fd=open(filename,O_RDONLY|O_CLOEXEC);if(fd<0)return false;
  uint8_t magic[8];bool good=read_exact(fd,magic,sizeof(magic))&&!memcmp(magic,"OGISMAP1",8);
  const uint64_t fields[]{seed,id,rollover_nodes,rollover_edges};
  for(auto expected:fields){uint64_t actual{};good=read_le64(fd,actual)&&actual==expected&&good;}
  const auto ids=(byte_count-40)/8;
  for(uint64_t i=0;i<ids;++i){uint64_t actual{};
    const auto expected=i<rollover_nodes?i:i-rollover_nodes;
    good=read_le64(fd,actual)&&actual==expected&&good;
  }
  uint8_t extra{};ssize_t end{};do{end=read(fd,&extra,1);}while(end<0&&errno==EINTR);
  return close(fd)==0&&end==0&&good;
}
void rollover_write(const sampling_job& job,uint64_t seed,const char* filename,bool direct) {
  auto& budget=*job.options.memory;
  const auto baseline=budget.current(),scratch=budget.scratch_current();
  const auto allocations=budget.allocation_count(),copies=budget.tracked_copy_bytes();
  error err{};map_save_metrics actual{};CHECK(save_provenance_map(job,seed,filename,direct,actual,err));
  CHECK(err.code==errc::none&&actual.encoded_bytes==rollover_bytes&&actual.bytes_written==rollover_bytes);
  CHECK(actual.write_calls==2&&actual.buffer_bytes==65536&&actual.scratch_charge_bytes==65552);
  CHECK(actual.allocations==1&&!actual.tracked_copy_bytes);
  CHECK(budget.current()==baseline&&budget.scratch_current()==scratch);
  CHECK(budget.allocation_count()==allocations+1&&budget.tracked_copy_bytes()==copies);
  CHECK(rollover_map(filename,seed,job.id,rollover_bytes));
}
void rollover_partial_failure(const sampling_job& job,uint64_t seed,const char* filename) {
  // The child owns its signal/limit changes. The first full buffer succeeds,
  // then a short final flush reaches the real file limit and fails with EFBIG.
  rlimit parent_before{},parent_after{};CHECK(getrlimit(RLIMIT_FSIZE,&parent_before)==0);
  fflush(stdout);const auto child=fork();CHECK(child>=0);
  if(child==0) {
    const auto before=failures;constexpr rlim_t limit=65544;rlimit confined=parent_before;
    CHECK(confined.rlim_max==RLIM_INFINITY||confined.rlim_max>=limit);
    confined.rlim_cur=limit;CHECK(setrlimit(RLIMIT_FSIZE,&confined)==0);
    CHECK(signal(SIGXFSZ,SIG_IGN)!=SIG_ERR);
    auto& budget=*job.options.memory;const auto live=budget.current(),scratch=budget.scratch_current();
    const auto allocations=budget.allocation_count(),copies=budget.tracked_copy_bytes();
    error err{};map_save_metrics actual{};
    CHECK(!save_provenance_map(job,seed,filename,true,actual,err));CHECK(err.code==errc::io);
    CHECK(actual.encoded_bytes==rollover_bytes&&actual.bytes_written==limit&&actual.write_calls==3);
    CHECK(actual.buffer_bytes==65536&&actual.scratch_charge_bytes==65552);
    CHECK(actual.allocations==1&&!actual.tracked_copy_bytes);
    CHECK(budget.current()==live&&budget.scratch_current()==scratch);
    CHECK(budget.allocation_count()==allocations+1&&budget.tracked_copy_bytes()==copies);
    CHECK(rollover_map(filename,seed,job.id,limit));
    fflush(stdout);_exit(failures==before?0:1);
  }
  if(child>0) {
    int status{};pid_t waited{};do{waited=waitpid(child,&status,0);}while(waited<0&&errno==EINTR);
    CHECK(waited==child&&WIFEXITED(status)&&WEXITSTATUS(status)==0);
  }
  CHECK(getrlimit(RLIMIT_FSIZE,&parent_after)==0);
  CHECK(parent_before.rlim_cur==parent_after.rlim_cur&&parent_before.rlim_max==parent_after.rlim_max);
}
void map_rollover() {
  char directory[]="/tmp/ogi-phylo-map-rollover-XXXXXX";CHECK(mkdtemp(directory));
  char direct[256],owned_path[256],partial[256];
  snprintf(direct,sizeof(direct),"%s/direct.map",directory);
  snprintf(owned_path,sizeof(owned_path),"%s/owned.map",directory);
  snprintf(partial,sizeof(partial),"%s/partial.map",directory);
  memory_budget source_memory{uint64_t{32}<<20},view_memory{uint64_t{32}<<20},owned_memory{uint64_t{32}<<20};
  {
    graph source{},owned{};sampled_tree_view view{};tree_sampler sampler{};error err{};
    load_options so{.memory=&source_memory},vo{.memory=&view_memory},oo{.memory=&owned_memory};
    CHECK(rollover_fixture(source,so,err));CHECK(sampler.initialize(source,so,err));
    constexpr uint64_t seed=0xfedcba9876543210ULL,id=0x8070605040302010ULL;
    sampling_metrics sampled{},materialized{};
    CHECK(sampler.sample_view(seed,id,view,vo,sampled,err));CHECK(sampler.verify_view(view,vo,err));
    CHECK(sampler.materialize_view(view,owned,oo,materialized,err));CHECK(sampler.verify(owned,oo,err));
    CHECK(view.node_count()==rollover_nodes&&view.edge_count()==rollover_edges);
    CHECK(owned.nodes.size()==rollover_nodes&&owned.edges.size()==rollover_edges&&!sampled.rng_draws);
    for(uint64_t n=0;n<rollover_nodes;++n) {
      CHECK(view.source_node_id(n)==n&&owned.nodes[n].source_id==int64_t(n));
      CHECK(source.nodes[n].source_id==int64_t(100000+17*n));
    }
    for(uint64_t e=0;e<rollover_edges;++e) {
      CHECK(view.source_edge_id(e)==e&&owned.edges[e].source_id==int64_t(e));
      CHECK(source.edges[e].source_id==int64_t(200000+11*e));
    }
    sampling_job direct_job{.id=id,.options=vo,.status=sampling_job_status::succeeded,
      .view=&view,.mode=sampling_output_mode::source_view};
    sampling_job owned_job{.id=id,.output=&owned,.options=oo,.status=sampling_job_status::succeeded,
      .mode=sampling_output_mode::view_materialized};
    rollover_write(direct_job,seed,direct,true);rollover_write(owned_job,seed,owned_path,false);
    CHECK(equal_files(direct,owned_path));rollover_partial_failure(direct_job,seed,partial);
  }
  CHECK(!source_memory.current()&&!view_memory.current()&&!owned_memory.current());
  CHECK(!source_memory.scratch_current()&&!view_memory.scratch_current()&&!owned_memory.scratch_current());
  CHECK(unlink(direct)==0&&unlink(owned_path)==0&&unlink(partial)==0);CHECK(rmdir(directory)==0);
}
}  // namespace
int main() {
  for(auto pool:pools)for(auto genome:modes)for(auto output:outputs)identity(pool,genome,output);
  for(auto pool:pools)for(auto output:outputs)failures_and_cancellation(pool,output);
  executor_validation();admission_preserves_records();map_rollover();return failures?1:0;
}
