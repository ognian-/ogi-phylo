#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident save assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t roots[4]{2,3,2,3};
struct paths {
  char directory[128]{};unsigned next{};
  bool make(){memcpy(directory,"/tmp/ogi-resident-save-XXXXXX",29);return mkdtemp(directory)!=nullptr;}
  void name(char* destination,size_t size){snprintf(destination,size,"%s/output-%u.pb",directory,next++);}
};
bool exists(const char* path){struct stat st{};return lstat(path,&st)==0;}
bool bytes_equal(const char* path,const uint8_t* bytes,size_t count) {
  auto* file=fopen(path,"rb");if(!file)return false;bool okay=true;
  for(size_t i=0;i<count;++i)if(fgetc(file)!=bytes[i])okay=false;
  okay=okay&&fgetc(file)==EOF&&!ferror(file);if(fclose(file))okay=false;return okay;
}
bool write_bytes(const char* path,const uint8_t* bytes,size_t count) {
  const auto fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);if(fd<0)return false;size_t at{};
  while(at<count){const auto n=write(fd,bytes+at,count-at);if(n<=0){close(fd);return false;}at+=size_t(n);}return close(fd)==0;
}
bool files_equal(const char* first,const char* second) {
  auto* a=fopen(first,"rb");auto* b=fopen(second,"rb");bool okay=a&&b;uint8_t x[4096]{},y[4096]{};
  while(okay){const auto n=fread(x,1,sizeof(x),a),m=fread(y,1,sizeof(y),b);if(n!=m||memcmp(x,y,n)){okay=false;break;}if(n<sizeof(x)){okay=!ferror(a)&&!ferror(b);break;}}
  if(a&&fclose(a))okay=false;if(b&&fclose(b))okay=false;return okay;
}
bool read_source(const char* path,graph& source,memory_budget& memory,storage_backend backing,uint32_t workers,error& err) {
  input_source input{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return input.open(path,{},memory,err)&&load_native(input.view(),o,source,err)&&finalize_graph(source,o,err);
}
bool sample_reference(const graph& source,graph& sample,memory_budget& memory,storage_backend backing,uint32_t workers,error& err) {
  tree_sampler sampler{};sampling_metrics metrics{};load_options o{.memory=&memory,.storage=backing,.workers=workers};
  return sampler.initialize(source,o,err)&&sampler.sample(1979,12,sample,o,metrics,err)&&larch3_test::independent_sample(source,sample,1979,12);
}
native_save_metrics dirty_metrics(){return {99,98,97,96,95,94,93,92,91,90,89,88};}
bool zero_metrics(const native_save_metrics& m){return !m.nodes&&!m.edges&&!m.mutations&&!m.alleles&&!m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&
  !m.buffer_bytes&&!m.scratch_charge_bytes&&!m.allocations&&!m.tracked_copy_bytes&&!m.total_ns;}
bool same_snapshot(const larch3::workspace_snapshot& a,const larch3::workspace_snapshot& b) {
  if(a.graph_count!=b.graph_count||a.has_run!=b.has_run)return false;
  for(uint64_t i=0;i<a.graph_count;++i){const auto& x=a.graphs[i];const auto& y=b.graphs[i];
    if(strcmp(x.name,y.name)||x.handle.slot!=y.handle.slot||x.handle.generation!=y.handle.generation||x.handle.owner!=y.handle.owner||x.kind!=y.kind||x.nodes!=y.nodes||x.edges!=y.edges||x.mutations!=y.mutations||
      x.load_number!=y.load_number||x.private_budget!=y.private_budget||x.private_owned_bytes!=y.private_owned_bytes||x.private_reserved_bytes!=y.private_reserved_bytes)return false;}
  if(a.has_run&&(strcmp(a.run.name,b.run.name)||a.run.handle.generation!=b.run.handle.generation||a.run.handle.owner!=b.run.handle.owner||a.run.phase!=b.run.phase||
    a.run.source.slot!=b.run.source.slot||a.run.source.generation!=b.run.source.generation||a.run.source.owner!=b.run.source.owner))return false;
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(main_owned_bytes);FIELD(main_reserved_bytes);FIELD(private_owned_bytes);FIELD(private_reserved_bytes);FIELD(run_owned_bytes);FIELD(run_reserved_bytes);
  FIELD(owned_bytes);FIELD(reserved_bytes);FIELD(aggregate_limit_bytes);FIELD(load_count);FIELD(inspection_count);
#undef FIELD
  return true;
}
struct charge {uint64_t current{},peak{},allocations{},copies{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies};}
struct stamp {larch3::workspace_snapshot objects{};charge budgets[32]{};size_t count{};};
stamp observe(larch3::workspace& w,memory_budget& memory,const anchored_retained_session* run=nullptr) {
  stamp value{};error err{};CHECK(w.list_objects(value.objects,err));value.budgets[value.count++]=observe(memory);
  for(uint64_t i=0;i<value.objects.graph_count;++i)if(value.objects.graphs[i].private_budget){const auto* g=w.graph_view(value.objects.graphs[i].handle,err);if(g)value.budgets[value.count++]=observe(*g->memory);}
  if(run){value.budgets[value.count++]=observe(*run->atlas()->memory());value.budgets[value.count++]=observe(run->metrics().merge_budget);
    for(unsigned slot=0;slot<4;++slot)for(unsigned phase=0;phase<3;++phase)value.budgets[value.count++]=observe(run->graph_budget(slot,phase));}
  return value;
}
bool same_stamp(const stamp& a,const stamp& b) {
  if(a.count!=b.count||!same_snapshot(a.objects,b.objects))return false;
  for(size_t i=0;i<a.count;++i){const auto& x=a.budgets[i];const auto& y=b.budgets[i];if(x.current!=y.current||x.peak!=y.peak||x.allocations!=y.allocations||x.copies!=y.copies)return false;}return true;
}
// This is a projected wire oracle, not archival graph identity: dense IDs,
// primary samples and encoded edge/reference fields survive; labels, aliases,
// annotations, source provenance and original genome handles are not promised.
bool projection(const graph& original,const graph& loaded) {
  if(original.nodes.size()!=loaded.nodes.size()||original.edges.size()!=loaded.edges.size()||original.mutations.size()!=loaded.mutations.size()||original.alleles.size()!=loaded.alleles.size()||original.root!=loaded.root||loaded.newick.size||
    !larch3_test::same_text(original,original.reference_sequence,loaded,loaded.reference_sequence)||!larch3_test::same_text(original,original.reference_id,loaded,loaded.reference_id))return false;
  for(uint64_t i=0;i<original.nodes.size();++i){const auto& a=original.nodes[i];const auto& b=loaded.nodes[i];text_ref primary{};
    if(a.kind==node_kind::leaf)primary=a.compat_sample_present?a.compat_sample:a.sample_count?original.samples[a.samples_begin]:text_ref{};
    if(b.source_id!=int64_t(i)||b.kind!=a.kind||b.label.size||b.annotation_count||b.compat_sample_present!=(a.kind==node_kind::leaf)||b.sample_count!=uint64_t(a.kind==node_kind::leaf)||
      !larch3_test::same_text(original,primary,loaded,b.compat_sample)||!larch3_test::same_genome(original,i,loaded,i))return false;}
  for(uint64_t i=0;i<original.edges.size();++i){const auto& a=original.edges[i];const auto& b=loaded.edges[i];
    if(b.source_id!=int64_t(i)||a.parent!=b.parent||a.child!=b.child||a.clade!=b.clade||a.mutation_count!=b.mutation_count||larch3_test::float_bits(a.weight)!=larch3_test::float_bits(b.weight))return false;
    for(uint64_t j=0;j<a.mutation_count;++j){const auto& x=original.mutations[a.mutation_begin+j];const auto& y=loaded.mutations[b.mutation_begin+j];
      if(x.position!=y.position||x.parent!=y.parent||x.allele_count!=y.allele_count||!larch3_test::same_text(original,x.chromosome,loaded,y.chromosome))return false;
      for(uint64_t k=0;k<x.allele_count;++k)if(original.alleles[x.alleles_begin+k]!=loaded.alleles[y.alleles_begin+k])return false;}}
  return true;
}
void save_and_compare(paths& files,larch3::workspace& w,memory_budget& memory,larch3::object_handle handle,const graph& direct,
    storage_backend backing,uint32_t workers,const anchored_retained_session* run=nullptr) {
  char actual[256]{},expected[256]{};files.name(actual,sizeof(actual));files.name(expected,sizeof(expected));error err{};
  memory_budget writer{uint64_t{128}<<10},control_writer{uint64_t{128}<<10};auto metrics=dirty_metrics();const auto before=observe(w,memory,run);
  const larch3::workspace& readonly=w;REQUIRE(readonly.save_graph(handle,actual,writer,err,metrics));
  CHECK(same_stamp(before,observe(w,memory,run))&&writer.current()==0&&writer.scratch_current()==0&&metrics.buffer_bytes==65536&&metrics.scratch_charge_bytes==writer.peak()&&
    metrics.allocations==1&&metrics.tracked_copy_bytes==0&&metrics.bytes_written==metrics.encoded_bytes&&metrics.write_calls>0);
  REQUIRE(save_native(direct,expected,control_writer,err));CHECK(files_equal(actual,expected));
  {memory_budget reload_memory{uint64_t{32}<<20};graph reloaded{};REQUIRE(read_source(actual,reloaded,reload_memory,backing,workers,err));
    CHECK(projection(direct,reloaded)&&validate_semantics(reloaded,{.memory=&reload_memory,.storage=backing,.workers=workers},err));}
  CHECK(metrics.nodes==direct.nodes.size()&&metrics.edges==direct.edges.size()&&metrics.mutations==direct.mutations.size()&&metrics.alleles==direct.alleles.size());
  struct stat st{};CHECK(stat(actual,&st)==0&&uint64_t(st.st_size)==metrics.bytes_written);
  CHECK(unlink(actual)==0&&unlink(expected)==0);
}
void phase_case(paths& files,const char* source_path,storage_backend backing,uint32_t workers,larch3::run_phase wanted) {
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},control{uint64_t{64}<<20},output_memory{uint64_t{32}<<20},held_memory{uint64_t{32}<<20};
  graph reference{},sample{},expected{},held_expected{};error err{};auto o=larch3_test::options(backing,workers);if(wanted==larch3::run_phase::failed)o.max_node_site_work=30;
  REQUIRE(read_source(source_path,reference,reference_memory,backing,workers,err)&&sample_reference(reference,sample,sample_memory,backing,workers,err));
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},result{},held{};larch3::run_handle run{},prelude{};
    REQUIRE(w.load("parent",source_path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));
    REQUIRE(w.begin_run("prelude",tree,roots,4,1,1,31415,prelude,err)&&w.advance(prelude,err)&&w.finish("held",prelude,held,err)&&w.retire_run(prelude,err));
    {anchored_retained_session held_control{};auto d=larch3_test::session_options(control,o,tree.generation);d.roots=roots;d.waves=1;d.operation.trials=1;d.operation.seed=31415;
      REQUIRE(held_control.initialize(sample,d,err)&&held_control.run_wave(err)&&held_control.snapshot_merged(held_expected,
        {.memory=&held_memory,.storage=backing,.workers=workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges},err));}
    REQUIRE(w.begin_run("run",tree,larch3_test::roots,4,2,1,2718,run,err));
    anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);d.operation.trials=1;REQUIRE(direct.initialize(sample,d,err));
    if(wanted==larch3::run_phase::failed){CHECK(!w.advance(run,err));CHECK(!direct.run_wave(err));}
    else if(wanted!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(wanted==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&direct.run_wave(err));
      if(wanted==larch3::run_phase::finalized){REQUIRE(w.finish("result",run,result,err)&&direct.snapshot_merged(expected,{.memory=&output_memory,.storage=backing,.workers=workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges},err));}}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==wanted);const auto* resident=w.search_view(run,err);REQUIRE(resident);
    const graph* views[8]{};for(unsigned i=0;i<4;++i){views[i]=resident->projection(i);views[4+i]=resident->output(i);}
    save_and_compare(files,w,memory,parent,reference,backing,workers,resident);save_and_compare(files,w,memory,tree,sample,backing,workers,resident);
    save_and_compare(files,w,memory,held,held_expected,backing,workers,resident); // Every kind in EVERY retained phase.
    if(result.owner)save_and_compare(files,w,memory,result,expected,backing,workers,resident);
    CHECK(larch3_test::same_session(*resident,direct)&&larch3_test::same_graph(*w.graph_view(parent,err),reference)&&larch3_test::same_graph(*w.graph_view(tree,err),sample));
    for(unsigned i=0;i<4;++i)CHECK(resident->projection(i)==views[i]&&resident->output(i)==views[4+i]&&larch3_test::same_graph(*views[i],*direct.projection(i))&&larch3_test::same_graph(*views[4+i],*direct.output(i)));
    // Known aliases must reject without accidentally using a graph/controller
    // budget for serialization, even when an alias has ample spare capacity.
    char rejected[256]{};files.name(rejected,sizeof(rejected));auto metrics=dirty_metrics();const auto before=observe(w,memory,resident);
    CHECK(!w.save_graph(tree,rejected,memory,err,metrics)&&zero_metrics(metrics));metrics=dirty_metrics();
    CHECK(!w.save_graph(tree,rejected,*resident->atlas()->memory(),err,metrics)&&zero_metrics(metrics));
    metrics=dirty_metrics();CHECK(!w.save_graph(held,rejected,*w.graph_view(held,err)->memory,err,metrics)&&zero_metrics(metrics));
    CHECK(!exists(rejected)&&same_stamp(before,observe(w,memory,resident)));w.clear();CHECK(memory.current()==0);
  }
  CHECK(memory.current()==0&&control.current()==0);
  printf("resident_save backing=%s workers=%u phase=%u exact_unchanged=1 direct_wire_bytes=1 projected_reload=1 zero_writer_live=1\n",backing==storage_backend::chain?"chain":"cdra",workers,unsigned(wanted));
}

void preflight_and_targets(paths& files,const char* source_path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20},writer{uint64_t{128}<<10};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o},foreign{memory,o};larch3::object_handle graph{},tree{};larch3::run_handle run{};
    REQUIRE(w.load("graph",source_path,graph,err)&&w.sample("tree",graph,1979,12,tree,err)&&w.begin_run("run",tree,roots,4,2,1,2718,run,err));
    const auto* resident=w.search_view(run,err);REQUIRE(resident);const auto before=observe(w,memory,resident);char target[256]{};files.name(target,sizeof(target));
    auto metrics=dirty_metrics();auto stale=graph;++stale.generation;CHECK(!w.save_graph(stale,target,writer,err,metrics)&&zero_metrics(metrics));
    auto other=graph;other.owner=&foreign;metrics=dirty_metrics();CHECK(!w.save_graph(other,target,writer,err,metrics)&&zero_metrics(metrics));
    larch3::object_handle wrong{};CHECK(!w.lookup("run",wrong,err));metrics=dirty_metrics();CHECK(!w.save_graph(wrong,target,writer,err,metrics)&&zero_metrics(metrics));
    const char* invalid[]{nullptr,"","-"};for(auto* name:invalid){metrics=dirty_metrics();CHECK(!w.save_graph(graph,name,writer,err,metrics)&&zero_metrics(metrics));}
    char overlong[4097]{};for(unsigned i=0;i<4096;++i)overlong[i]='a';metrics=dirty_metrics();CHECK(!w.save_graph(graph,overlong,writer,err,metrics)&&zero_metrics(metrics));
    void* held=writer.allocate(1,err);REQUIRE(held);const auto held_current=writer.current();metrics=dirty_metrics();
    CHECK(!w.save_graph(graph,target,writer,err,metrics)&&zero_metrics(metrics)&&writer.current()==held_current);writer.deallocate(held);
    CHECK(!exists(target)&&same_stamp(before,observe(w,memory,resident)));
    constexpr uint8_t sentinel[]{0x13,0x37,0x00,0xff};char existing[256]{},link[256]{},dangling[256]{},missing[256]{},fifo[256]{};
    files.name(existing,sizeof(existing));files.name(link,sizeof(link));files.name(dangling,sizeof(dangling));files.name(missing,sizeof(missing));files.name(fifo,sizeof(fifo));
    REQUIRE(write_bytes(existing,sentinel,sizeof(sentinel))&&symlink(existing,link)==0&&symlink(missing,dangling)==0&&mkfifo(fifo,0600)==0);
    const char* targets[]{existing,link,dangling,fifo,"/dev/null","/dev/stdout"};
    for(auto* name:targets){struct stat first{},last{};REQUIRE(lstat(name,&first)==0);metrics=dirty_metrics();CHECK(!w.save_graph(graph,name,writer,err,metrics));
      CHECK(err.code==errc::io&&metrics.bytes_written==0&&metrics.write_calls==0&&metrics.allocations==1&&writer.current()==0&&writer.scratch_current()==0);
      CHECK(lstat(name,&last)==0&&first.st_mode==last.st_mode&&first.st_ino==last.st_ino&&first.st_dev==last.st_dev&&first.st_size==last.st_size);}
    CHECK(bytes_equal(existing,sentinel,sizeof(sentinel))&&!exists(missing)&&same_stamp(before,observe(w,memory,resident)));
    CHECK(unlink(existing)==0&&unlink(link)==0&&unlink(dangling)==0&&unlink(fifo)==0);w.clear();CHECK(memory.current()==0);
  }
}

void budget_bounds(paths& files,const char* source_path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};uint64_t charge{};
  {
    larch3::workspace w{memory,o};larch3::object_handle graph{};REQUIRE(w.load("graph",source_path,graph,err));
    memory_budget writer{uint64_t{128}<<10};native_save_metrics m{};char target[256]{};files.name(target,sizeof(target));REQUIRE(w.save_graph(graph,target,writer,err,m));charge=m.scratch_charge_bytes;
    CHECK(charge>65536&&m.buffer_bytes==65536&&writer.current()==0&&writer.scratch_current()==0);CHECK(unlink(target)==0);
    memory_budget short_writer{charge-1},exact_writer{charge};files.name(target,sizeof(target));m=dirty_metrics();
    CHECK(!w.save_graph(graph,target,short_writer,err,m)&&err.code==errc::resource_limit&&!exists(target)&&short_writer.current()==0&&short_writer.scratch_current()==0&&m.allocations==0&&m.buffer_bytes==0&&m.bytes_written==0);
    REQUIRE(w.save_graph(graph,target,exact_writer,err,m));CHECK(m.scratch_charge_bytes==charge&&exact_writer.current()==0&&exact_writer.peak()==charge);CHECK(unlink(target)==0);
  }
  CHECK(memory.current()==0);o.aggregate_bytes=memory.limit()+charge;
  {
    larch3::workspace w{memory,o};larch3::object_handle graph{};REQUIRE(w.load("graph",source_path,graph,err));memory_budget exact{charge},excess{charge+1};native_save_metrics m{};char target[256]{};files.name(target,sizeof(target));
    REQUIRE(w.save_graph(graph,target,exact,err,m));CHECK(unlink(target)==0);files.name(target,sizeof(target));m=dirty_metrics();const auto before=observe(w,memory);
    CHECK(!w.save_graph(graph,target,excess,err,m)&&err.code==errc::resource_limit&&zero_metrics(m)&&!exists(target)&&excess.current()==0&&same_stamp(before,observe(w,memory)));
  }
  CHECK(memory.current()==0);o.aggregate_bytes=__UINT64_MAX__;
  {
    larch3::workspace w{memory,o};larch3::object_handle graph{};REQUIRE(w.load("graph",source_path,graph,err));
    memory_budget exact{__UINT64_MAX__-memory.limit()},overflow{__UINT64_MAX__-memory.limit()+1};native_save_metrics m{};char target[256]{};files.name(target,sizeof(target));
    REQUIRE(w.save_graph(graph,target,exact,err,m));CHECK(exact.current()==0&&unlink(target)==0);files.name(target,sizeof(target));m=dirty_metrics();
    CHECK(!w.save_graph(graph,target,overflow,err,m)&&err.code==errc::overflow&&zero_metrics(m)&&overflow.current()==0&&!exists(target));
  }
  CHECK(memory.current()==0);
}

class file_limit {
  rlimit old_{};struct sigaction action_{};bool limited_{},ignored_{};
 public:
  bool enter(){if(getrlimit(RLIMIT_FSIZE,&old_)||sigaction(SIGXFSZ,nullptr,&action_))return false;struct sigaction ignore{};ignore.sa_handler=SIG_IGN;sigemptyset(&ignore.sa_mask);
    if(sigaction(SIGXFSZ,&ignore,nullptr))return false;ignored_=true;auto tiny=old_;tiny.rlim_cur=1;if(setrlimit(RLIMIT_FSIZE,&tiny))return false;limited_=true;return true;}
  bool restore(){bool okay=true;if(limited_){const auto success=setrlimit(RLIMIT_FSIZE,&old_)==0;limited_=!success;okay=success;}
    if(ignored_){const auto success=sigaction(SIGXFSZ,&action_,nullptr)==0;ignored_=!success;okay=okay&&success;}return okay;}
  ~file_limit(){restore();}
};
void partial_and_stopped(paths& files,const char* source_path,storage_backend backing,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20},writer{uint64_t{128}<<10};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle graph{},tree{};larch3::run_handle run{};
    REQUIRE(w.load("graph",source_path,graph,err)&&w.sample("tree",graph,1979,12,tree,err)&&w.begin_run("run",tree,roots,4,2,1,2718,run,err)&&w.advance(run,err)&&stop.request_stop());
    CHECK(!w.advance(run,err));const auto* resident=w.search_view(run,err);REQUIRE(resident);
    char target[256]{};files.name(target,sizeof(target));native_save_metrics m{};REQUIRE(w.save_graph(graph,target,writer,err,m));CHECK(stop.stop_requested()&&unlink(target)==0);
    files.name(target,sizeof(target));const auto before=observe(w,memory,resident);rlimit original{},restored{};struct sigaction original_action{},restored_action{};
    REQUIRE(getrlimit(RLIMIT_FSIZE,&original)==0&&sigaction(SIGXFSZ,nullptr,&original_action)==0);
    file_limit guard{};const bool entered=guard.enter();bool saved{};struct stat st{};int stated=-1;
    if(entered){saved=w.save_graph(graph,target,writer,err,m);stated=stat(target,&st);}const bool reset=guard.restore();
    // All test diagnostics occur AFTER restoring process limits and signals.
    // If restoration itself fails, exit without invoking stdio under the cap.
    if(!reset)_exit(2);
    CHECK(entered&&reset&&!saved&&stated==0&&st.st_size==1&&m.bytes_written==1&&m.write_calls>=2&&m.encoded_bytes>1&&err.code==errc::io);
    CHECK(getrlimit(RLIMIT_FSIZE,&restored)==0&&restored.rlim_cur==original.rlim_cur&&restored.rlim_max==original.rlim_max&&
      sigaction(SIGXFSZ,nullptr,&restored_action)==0&&restored_action.sa_handler==original_action.sa_handler);
    CHECK(writer.current()==0&&writer.scratch_current()==0&&same_stamp(before,observe(w,memory,resident)));
    uint8_t first{};auto* file=fopen(target,"rb");REQUIRE(file);const auto byte=fgetc(file);CHECK(byte!=EOF&&fgetc(file)==EOF);first=uint8_t(byte);CHECK(fclose(file)==0);
    m=dirty_metrics();CHECK(!w.save_graph(graph,target,writer,err,m)&&m.bytes_written==0&&m.write_calls==0&&bytes_equal(target,&first,1));
    CHECK(unlink(target)==0);w.clear();CHECK(memory.current()==0);
  }
}

void golden(paths& files,storage_backend backing,uint32_t workers) {
  // Independently specified protobuf: UA0 -> leaf1("x"), clade0, weight1,
  // reference ID"r" and sequence"A". No serialization helper builds it.
  constexpr uint8_t expected[]{0x0a,0x0d,0x08,0x00,0x10,0x00,0x18,0x00,0x20,0x01,0x35,0x00,0x00,0x80,0x3f,
    0x12,0x02,0x08,0x00,0x12,0x05,0x08,0x01,0x12,0x01,0x78,0x1a,0x01,0x72,0x22,0x01,0x41};
  char source[256]{},target[256]{};files.name(source,sizeof(source));files.name(target,sizeof(target));REQUIRE(write_bytes(source,expected,sizeof(expected)));
  memory_budget memory{uint64_t{32}<<20},writer{uint64_t{128}<<10};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{memory,o};larch3::object_handle graph{};REQUIRE(w.load("golden",source,graph,err));native_save_metrics m{};
    REQUIRE(w.save_graph(graph,target,writer,err,m));CHECK(bytes_equal(target,expected,sizeof(expected))&&m.bytes_written==sizeof(expected));
    {memory_budget reload_memory{uint64_t{8}<<20};ogi_phylo::graph reloaded{};REQUIRE(read_source(target,reloaded,reload_memory,backing,workers,err));CHECK(projection(*w.graph_view(graph,err),reloaded));}
    w.clear();CHECK(memory.current()==0);}
  CHECK(unlink(source)==0&&unlink(target)==0);
}
} // namespace

int main() {
  paths files{};if(!files.make()){perror("mkdtemp");return 1;}char source_path[256]{};files.name(source_path,sizeof(source_path));
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,source_path,memory,err)){
      fprintf(stderr,"cannot create resident save fixture: %s\n",err.message);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};
  constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){for(auto phase:phases)phase_case(files,source_path,backing,count,phase);
    preflight_and_targets(files,source_path,backing,count);budget_bounds(files,source_path,backing,count);partial_and_stopped(files,source_path,backing,count);golden(files,backing,count);}
  CHECK(unlink(source_path)==0&&rmdir(files.directory)==0);return failures?1:0;
}
