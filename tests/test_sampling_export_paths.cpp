#include "sampling_fixture.hpp"
#include <ogi_phylo/sampling_export.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace sampling_test;
namespace {
int failures{};
uint64_t active_id{};
constexpr uint64_t seed=1979;
constexpr sampling_output_mode outputs[]{sampling_output_mode::owned,
  sampling_output_mode::source_view,sampling_output_mode::view_materialized};
void check(bool value,int line) {
  if(!value) { printf("sampling path assertion failed at %d (id=%llu)\n",line,
                     (unsigned long long)active_id);++failures; }
}
#define CHECK(value) check(bool(value),__LINE__)

struct ledger {
  uint64_t live,scratch,allocations,copies;
  explicit ledger(const memory_budget& m):live{m.current()},scratch{m.scratch_current()},
    allocations{m.allocation_count()},copies{m.tracked_copy_bytes()} {}
  bool restored(const memory_budget& m,uint64_t delta)const {
    return m.current()==live&&m.scratch_current()==scratch&&
      m.allocation_count()==allocations+delta&&m.tracked_copy_bytes()==copies;
  }
};
sample_export_metrics dirty_metrics() {
  sample_export_metrics m{};
  m.native={.nodes=91,.edges=92,.mutations=93,.alleles=94,.encoded_bytes=95,
    .bytes_written=96,.write_calls=97,.buffer_bytes=98,.scratch_charge_bytes=99,
    .allocations=100,.tracked_copy_bytes=101,.total_ns=102};
  m.map={.encoded_bytes=103,.bytes_written=104,.write_calls=105,.buffer_bytes=106,
    .scratch_charge_bytes=107,.allocations=108,.tracked_copy_bytes=109,.total_ns=110};
  m.total_ns=111;m.native_complete=true;m.map_complete=true;return m;
}
bool zero_native(const native_save_metrics& m) {
  return !m.nodes&&!m.edges&&!m.mutations&&!m.alleles&&!m.encoded_bytes&&
    !m.bytes_written&&!m.write_calls&&!m.buffer_bytes&&!m.scratch_charge_bytes&&
    !m.allocations&&!m.tracked_copy_bytes&&!m.total_ns;
}
bool zero_map(const map_save_metrics& m) {
  return !m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&!m.buffer_bytes&&
    !m.scratch_charge_bytes&&!m.allocations&&!m.tracked_copy_bytes&&!m.total_ns;
}
bool absent(const char* path) {
  struct stat info{};return lstat(path,&info)<0&&errno==ENOENT;
}
bool file_size(const char* path,uint64_t expected) {
  struct stat info{};return stat(path,&info)==0&&S_ISREG(info.st_mode)&&
    info.st_size>=0&&uint64_t(info.st_size)==expected;
}
bool sentinel(const char* path) {
  const auto fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
  if(fd<0)return false;
  const bool written=write(fd,"untouched",9)==9;return close(fd)==0&&written;
}
bool untouched(const char* path) {
  const auto fd=open(path,O_RDONLY|O_CLOEXEC);if(fd<0)return false;
  char bytes[10]{};const auto n=read(fd,bytes,sizeof(bytes));
  return close(fd)==0&&n==9&&!memcmp(bytes,"untouched",9);
}
bool read_exact(int fd,uint8_t* bytes,size_t size) {
  size_t done{};
  while(done<size) {
    const auto n=read(fd,bytes+done,size-done);
    if(n<0&&errno==EINTR)continue;
    if(n<=0)return false;
    done+=size_t(n);
  }
  return true;
}
// Literal OGISMAP1 header, independently decoded without an encoder/helper.
bool map_header(const char* path,uint64_t id,uint64_t nodes,uint64_t edges) {
  const auto fd=open(path,O_RDONLY|O_CLOEXEC);if(fd<0)return false;
  uint8_t bytes[40]{};bool good=read_exact(fd,bytes,sizeof(bytes));
  good=good&&!memcmp(bytes,"OGISMAP1",8);
  const uint64_t fields[]{seed,id,nodes,edges};
  for(unsigned field=0;field<4;++field) {
    uint64_t actual{};
    for(unsigned c=0;c<8;++c)actual|=uint64_t(bytes[8+8*field+c])<<(8*c);
    good=good&&actual==fields[field];
  }
  return close(fd)==0&&good;
}
uint64_t node_count(const sampling_job& job) {
  return job.mode==sampling_output_mode::source_view?job.view->node_count():job.output->nodes.size();
}
uint64_t edge_count(const sampling_job& job) {
  return job.mode==sampling_output_mode::source_view?job.view->edge_count():job.output->edges.size();
}
void complete_native(const native_save_metrics& m,const char* path) {
  CHECK(m.bytes_written>0&&m.encoded_bytes==m.bytes_written);
  CHECK(m.allocations==1&&!m.tracked_copy_bytes);
  CHECK(m.buffer_bytes==65536&&m.scratch_charge_bytes==65552);
  CHECK(file_size(path,m.bytes_written));
}
void success(const sampling_job& job,const char* prefix,const char* native,const char* map) {
  CHECK(absent(native)&&absent(map));
  auto& memory=*job.options.memory;const ledger before{memory};
  error err{};auto metrics=dirty_metrics();
  CHECK(save_sample_pair(job,seed,prefix,err,metrics));
  CHECK(err.code==errc::none&&metrics.native_complete&&metrics.map_complete);
  CHECK(before.restored(memory,3));complete_native(metrics.native,native);
  const auto bytes=uint64_t{40}+8*(node_count(job)+edge_count(job));
  CHECK(metrics.map.encoded_bytes==bytes&&metrics.map.bytes_written==bytes);
  CHECK(metrics.map.allocations==1&&!metrics.map.tracked_copy_bytes);
  CHECK(metrics.map.buffer_bytes==65536&&metrics.map.scratch_charge_bytes==65552);
  CHECK(file_size(map,bytes)&&map_header(map,job.id,node_count(job),edge_count(job)));
  CHECK(unlink(native)==0);CHECK(unlink(map)==0);
}
void allocation_failure(const sampling_job& job) {
  constexpr const char* native="starved.sample-0.pb";
  constexpr const char* map="starved.sample-0.map";
  CHECK(absent(native)&&absent(map));
  auto& memory=*job.options.memory;const ledger original{memory};error err{};
  const auto remaining=memory.limit()-memory.current();CHECK(remaining>64);
  if(remaining<=64)return;
  // A real successful public allocation leaves too little budget for the path.
  auto* held=memory.allocate(size_t(remaining-32),err);CHECK(held);if(!held)return;
  const ledger admitted{memory};auto metrics=dirty_metrics();err={};
  CHECK(!save_sample_pair(job,seed,"starved",err,metrics));
  CHECK(err.code==errc::resource_limit&&err.offset==0);
  CHECK(!strcmp(err.message,"owned-memory budget exceeded"));
  CHECK(!metrics.native_complete&&!metrics.map_complete);
  CHECK(zero_native(metrics.native)&&zero_map(metrics.map));
  CHECK(admitted.restored(memory,0)&&absent(native)&&absent(map));
  memory.deallocate(held);CHECK(original.restored(memory,1));
}
void native_collision(const sampling_job& job) {
  constexpr const char* native="native.sample-18446744073709551615.pb";
  constexpr const char* map="native.sample-18446744073709551615.map";
  CHECK(absent(native)&&absent(map));CHECK(sentinel(native));
  auto& memory=*job.options.memory;const ledger before{memory};
  error err{};auto metrics=dirty_metrics();
  CHECK(!save_sample_pair(job,seed,"native",err,metrics));CHECK(err.code==errc::io);
  CHECK(!metrics.native_complete&&!metrics.map_complete);
  CHECK(metrics.native.allocations==1&&!metrics.native.tracked_copy_bytes);
  CHECK(metrics.native.buffer_bytes==65536&&metrics.native.scratch_charge_bytes==65552);
  CHECK(!metrics.native.bytes_written&&!metrics.native.write_calls);
  CHECK(zero_map(metrics.map)&&before.restored(memory,2));
  CHECK(untouched(native)&&absent(map));CHECK(unlink(native)==0);
}
void map_collision(const sampling_job& job) {
  constexpr const char* native="map.sample-0.pb";
  constexpr const char* map="map.sample-0.map";
  CHECK(absent(native)&&absent(map));CHECK(sentinel(map));
  auto& memory=*job.options.memory;const ledger before{memory};
  error err{};auto metrics=dirty_metrics();
  CHECK(!save_sample_pair(job,seed,"map",err,metrics));CHECK(err.code==errc::io);
  CHECK(metrics.native_complete&&!metrics.map_complete);
  complete_native(metrics.native,native);
  CHECK(metrics.map.allocations==1&&!metrics.map.tracked_copy_bytes);
  CHECK(metrics.map.buffer_bytes==65536&&metrics.map.scratch_charge_bytes==65552);
  CHECK(!metrics.map.bytes_written&&!metrics.map.write_calls);
  CHECK(before.restored(memory,3)&&untouched(map));
  // Native publication survives the later exclusive-map failure.
  CHECK(unlink(native)==0);CHECK(unlink(map)==0);
}
void null_prefix() {
  active_id=__UINT64_MAX__;
  sampling_job job{.id=__UINT64_MAX__}; // No output or budget: null is the no-op.
  error err{};auto metrics=dirty_metrics();
  CHECK(save_sample_pair(job,seed,nullptr,err,metrics));
  CHECK(err.code==errc::none);
  CHECK(zero_native(metrics.native)&&zero_map(metrics.map)&&!metrics.total_ns);
  CHECK(!metrics.native_complete&&!metrics.map_complete);
  CHECK(absent(".sample-18446744073709551615.pb")&&absent(".sample-18446744073709551615.map"));
}
void run(storage_backend pool,sampling_output_mode mode,uint64_t id) {
  active_id=id;
  memory_budget source_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20};
  {
    graph source{};tree_sampler sampler{};error err{};
    load_options so{.memory=&source_memory,.storage=pool,.genomes=genome_mode::shared};
    const bool loaded=fixture(source,so,err,true);CHECK(loaded);if(!loaded)return;
    const bool prepared=sampler.initialize(source,so,err);CHECK(prepared);if(!prepared)return;
    frozen_tables frozen{source};
    {
      graph owned{};sampled_tree_view view{};sampling_metrics sampled{},materialized{};
      load_options opts{.memory=&sample_memory,.storage=pool,.genomes=genome_mode::shared};
      bool ready{};
      if(mode==sampling_output_mode::owned) {
        ready=sampler.sample(seed,id,owned,opts,sampled,err)&&sampler.verify(owned,opts,err);
      } else {
        ready=sampler.sample_view(seed,id,view,opts,sampled,err)&&sampler.verify_view(view,opts,err);
        if(ready&&mode==sampling_output_mode::view_materialized)
          ready=sampler.materialize_view(view,owned,opts,materialized,err)&&sampler.verify(owned,opts,err);
      }
      CHECK(ready);if(!ready)return;
      sampling_job job{.id=id,.output=mode==sampling_output_mode::source_view?nullptr:&owned,
        .options=opts,.status=sampling_job_status::succeeded,
        .view=mode==sampling_output_mode::owned?nullptr:&view,.mode=mode};
      if(id==0) {
        success(job,"",".sample-0.pb",".sample-0.map");
        const char high[]{'b',char(0x80),char(0xff),0};
        success(job,high,"b\x80\xff.sample-0.pb","b\x80\xff.sample-0.map");
        allocation_failure(job);map_collision(job);
      } else {
        success(job,"max","max.sample-18446744073709551615.pb",
                "max.sample-18446744073709551615.map");
        const char cut[]{'c','u','t',0,'x',0};
        success(job,cut,"cut.sample-18446744073709551615.pb",
                "cut.sample-18446744073709551615.map");
        CHECK(absent("cutx.sample-18446744073709551615.pb")&&
              absent("cutx.sample-18446744073709551615.map"));
        native_collision(job);
      }
    }
    CHECK(!sample_memory.current()&&!sample_memory.scratch_current());
    CHECK(frozen.unchanged(source));
  }
  CHECK(!source_memory.current()&&!source_memory.scratch_current());
}
} // namespace
int main() {
  const auto original=open(".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);CHECK(original>=0);
  if(original<0)return 1;
  char directory[]="/tmp/ogi-phylo-path-original-XXXXXX";
  const bool made=mkdtemp(directory)!=nullptr;CHECK(made);
  if(!made){close(original);return 1;}
  const bool entered=chdir(directory)==0;CHECK(entered);
  if(entered) {
    null_prefix();
    constexpr uint64_t ids[]{0,__UINT64_MAX__};
    for(auto pool:pools)for(auto mode:outputs)for(auto id:ids)run(pool,mode,id);
    CHECK(fchdir(original)==0);
  }
  CHECK(close(original)==0);CHECK(rmdir(directory)==0);
  return failures?1:0;
}
