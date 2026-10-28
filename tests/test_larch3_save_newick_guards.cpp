#include "final_context_fixture.hpp"
#include "spr_min_collect_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/save_newick.hpp>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"Newick guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
// Graph-local immutability is distinct from the containing owner's history.
bool payload(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);return equal&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
struct paths{const char* directory{};unsigned next{};void name(char* out,size_t size){snprintf(out,size,"%s/output-%u.nwk",directory,next++);}};
bool exists(const char* path){struct stat s{};return lstat(path,&s)==0;}
bool bytes(const char* path,const char* expected,size_t count){FILE* f=fopen(path,"rb");if(!f)return false;bool equal=true;for(size_t i=0;i<count;++i)equal=fgetc(f)==static_cast<unsigned char>(expected[i])&&equal;equal=fgetc(f)==EOF&&!ferror(f)&&equal;return fclose(f)==0&&equal;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
void native_preflight(paths& files){memory_budget source{32*mib},writer{mib};error e{};graph tree{},dag{};REQUIRE(fc::emit(constant(),tree,{.memory=&source},e)&&collect_test::emit(dag,{.memory=&source},e));
  const auto reject=[&](const graph& g,errc code){char target[512]{};files.name(target,sizeof target);fitch_test::frozen frozen{g};const auto memory=observe(source);newick_save_metrics m{};m.bytes_written=99;m.encoded_bytes=99;CHECK(!save_newick(g,target,writer,e,m)&&e.code==code&&!m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&!exists(target)&&!writer.current()&&!writer.scratch_current()&&same(memory,observe(source))&&payload(frozen,g));};
  reject(dag,errc::unsupported);const auto root=tree.root;tree.root=tree.nodes.size();reject(tree,errc::invalid_graph);tree.root=root;
  tree.finalized=false;reject(tree,errc::invalid_graph);tree.finalized=true;
  const auto leaf=tree.nodes[3];tree.nodes[3].compat_sample_present=false;tree.nodes[3].sample_count=0;reject(tree,errc::invalid_graph);tree.nodes[3]=leaf;
  tree.nodes[3].compat_sample={tree.strings.size(),1};reject(tree,errc::invalid_graph);tree.nodes[3]=leaf;
  const auto at=leaf.compat_sample.offset;const auto name=tree.strings[at];tree.strings[at]=0;reject(tree,errc::invalid_graph);tree.strings[at]='\n';reject(tree,errc::invalid_graph);tree.strings[at]=name;
  const auto edge=tree.edges[1];tree.edges[1].child=tree.nodes.size();reject(tree,errc::invalid_graph);tree.edges[1]=edge;
  char target[512]{};files.name(target,sizeof target);memory_budget tiny{1};newick_save_metrics m{};fitch_test::frozen frozen{tree};const auto memory=observe(source);CHECK(!save_newick(tree,target,tiny,e,m)&&e.code==errc::resource_limit&&!m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&!exists(target)&&!tiny.current()&&!tiny.scratch_current()&&same(memory,observe(source))&&payload(frozen,tree));
  const char* bad_paths[]{nullptr,""};for(const auto* path:bad_paths)CHECK(!save_newick(tree,path,writer,e,m)&&!m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&!writer.current()&&!writer.scratch_current()&&payload(frozen,tree));}
void natural_io(paths& files){memory_budget source{16*mib},writer{mib};error e{};graph tree{};REQUIRE(fc::emit(constant(),tree,{.memory=&source},e));fitch_test::frozen frozen{tree};const auto memory=observe(source);newick_save_metrics m{};char target[512]{};files.name(target,sizeof target);FILE* f=fopen(target,"wb");REQUIRE(f);constexpr char marker[]="existing output\n";REQUIRE(fwrite(marker,1,sizeof marker-1,f)==sizeof marker-1&&fclose(f)==0);
  CHECK(!save_newick(tree,target,writer,e,m)&&e.code==errc::io&&!m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&bytes(target,marker,sizeof marker-1)&&!writer.current()&&!writer.scratch_current()&&payload(frozen,tree)&&same(memory,observe(source)));CHECK(!unlink(target));
  snprintf(target,sizeof target,"%s/absent/output.nwk",files.directory);CHECK(!save_newick(tree,target,writer,e,m)&&e.code==errc::io&&!m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&!exists(target)&&!writer.current()&&!writer.scratch_current()&&payload(frozen,tree)&&same(memory,observe(source)));}
void real_partial_write(paths& files){memory_budget source{16*mib};error e{};graph tree{};REQUIRE(fc::emit(constant(),tree,{.memory=&source},e));fitch_test::frozen frozen{tree};char target[512]{};files.name(target,sizeof target);struct rlimit before{},after{};struct sigaction signal_before{},signal_after{};REQUIRE(!getrlimit(RLIMIT_FSIZE,&before)&&!sigaction(SIGXFSZ,nullptr,&signal_before));
  // Only this isolated child changes limits/signals. Its genuine short kernel
  // write followed by EFBIG must leave a truthful, newly created partial file.
  const auto pid=fork();REQUIRE(pid>=0);if(!pid){auto limited=before;limited.rlim_cur=1;if(setrlimit(RLIMIT_FSIZE,&limited)||signal(SIGXFSZ,SIG_IGN)==SIG_ERR)_exit(10);memory_budget writer{mib};newick_save_metrics m{};const bool saved=save_newick(tree,target,writer,e,m);_exit(!saved&&e.code==errc::io&&m.bytes_written==1&&m.encoded_bytes>1&&m.write_calls>=2&&!writer.current()&&!writer.scratch_current()&&payload(frozen,tree)?0:11);}
  int status{};pid_t joined{};do{joined=waitpid(pid,&status,0);}while(joined<0&&errno==EINTR);CHECK(joined==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0&&bytes(target,"(",1));CHECK(!getrlimit(RLIMIT_FSIZE,&after)&&before.rlim_cur==after.rlim_cur&&before.rlim_max==after.rlim_max&&!sigaction(SIGXFSZ,nullptr,&signal_after)&&signal_before.sa_handler==signal_after.sa_handler&&payload(frozen,tree));
  memory_budget writer{mib};newick_save_metrics m{};CHECK(!save_newick(tree,target,writer,e,m)&&e.code==errc::io&&!m.bytes_written&&!m.write_calls&&bytes(target,"(",1)&&!writer.current()&&!writer.scratch_current());CHECK(!unlink(target));}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;return o;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
void resident_guards(paths& files,const char* input){memory_budget main{64*mib},writer{mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()},foreign{main,options()};larch3::object_handle held{};REQUIRE(w.load("tree",input,held,e));const graph* owned=w.graph_view(held,e);REQUIRE(owned);fitch_test::frozen frozen{*owned};const auto memory=observe(main);const auto reservation=w.reserved_bytes();char target[512]{};files.name(target,sizeof target);newick_save_metrics m{};
    auto stale=held;++stale.generation;auto other=held;other.owner=&foreign;const larch3::object_handle invalid[]{stale,other,{}};for(auto handle:invalid){const auto io=observe(writer);m.bytes_written=99;CHECK(!w.save_graph_newick(handle,target,writer,e,m)&&e.code==errc::invalid_graph&&!m.bytes_written&&!m.write_calls&&!m.encoded_bytes&&same(io,observe(writer))&&!exists(target));}
    const char* bad_paths[]{nullptr,"","-"};for(const auto* path:bad_paths){const auto io=observe(writer);CHECK(!w.save_graph_newick(held,path,writer,e,m)&&!m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&same(io,observe(writer)));}
    CHECK(!w.save_graph_newick(held,target,main,e,m)&&!m.bytes_written&&!m.write_calls&&!m.encoded_bytes&&!exists(target)&&same(memory,observe(main)));void* busy=writer.allocate(1,e);REQUIRE(busy);const auto io=observe(writer);CHECK(!w.save_graph_newick(held,target,writer,e,m)&&same(io,observe(writer))&&!m.bytes_written&&!m.write_calls&&!exists(target));writer.deallocate(busy);
    memory_budget overflow{__UINT64_MAX__};CHECK(!w.save_graph_newick(held,target,overflow,e,m)&&e.code==errc::overflow&&!m.bytes_written&&!m.write_calls&&!m.encoded_bytes&&!overflow.current()&&!exists(target));
    larch3::command_frontend frontend{parse};const char* formats[]{"nexus","\"newick\"","newick,1"};for(const auto* format:formats){char command[2048]{};snprintf(command,sizeof command,"save(tree,\"%s\",%s);drop(tree);",target,format);CHECK(frontend.begin(text(command),e)&&frontend.refine(4,e)==larch3::parse_status::invalid);larch3::dispatch_result d{};CHECK(!frontend.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!exists(target)&&w.graph_view(held,e)==owned&&payload(frozen,*owned)&&same(memory,observe(main))&&w.reserved_bytes()==reservation);}
    CHECK(!writer.current()&&!writer.scratch_current()&&w.graph_view(held,e)==owned&&payload(frozen,*owned)&&same(memory,observe(main))&&w.reserved_bytes()==reservation);w.clear();
  }CHECK(!main.current()&&!writer.current()&&!parse.current());}
}
int main(){char directory[]="/tmp/ogi-newick-guards-XXXXXX";if(!mkdtemp(directory))return 1;paths files{directory};char input[512]{};snprintf(input,sizeof input,"%s/source.pb",directory);{memory_budget source{16*mib},writer{mib};graph tree{};error e{};if(!fc::emit(constant(),tree,{.memory=&source},e)||!save_native(tree,input,writer,e))return 1;}native_preflight(files);natural_io(files);real_partial_write(files);resident_guards(files,input);CHECK(!unlink(input)&&!rmdir(directory));if(!failures)puts("Newick guards preserve preflight/no-create, exclusive targets, real child short-write prefixes, resident ownership and graph payload with drained writer budgets");return failures?1:0;}
