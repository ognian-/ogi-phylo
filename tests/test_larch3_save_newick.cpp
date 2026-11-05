#include "final_context_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/newick.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/save_newick.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"Newick science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr const char* names[]{"O'Brien","two words","\xce\xbb:[]()","plain_name"};
constexpr const char* expected[]{
  "('O''Brien',('two words','\xce\xbb:[]()'),'plain_name');\n",
  "(('O''Brien','two words'),'\xce\xbb:[]()','plain_name');\n"
};
// Native export preserves full aliases; reload projects their first name.
// The direct in-memory TREE still uses its existing compatibility spelling.
constexpr const char* reloaded_names[]{"alias must stay hidden",names[1],names[2],names[3]};
constexpr const char* reloaded_expected[]{
  "('alias must stay hidden',('two words','\xce\xbb:[]()'),'plain_name');\n",
  "(('alias must stay hidden','two words'),'\xce\xbb:[]()','plain_name');\n"
};
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
text_ref put(graph& g,uint64_t& used,const char* value){const auto size=strlen(value);const text_ref out{used,size};
  for(size_t i=0;i<size;++i)g.strings[used++]=uint8_t(value[i]);return out;}
// Two whole-tree alternatives share four named leaves. The children and their
// clades, not dense IDs, define the two literal expected export shapes.
bool fixture(graph& g,const load_options& o,error& e){
  constexpr uint64_t parent[]{0,0,1,1,1,3,3,2,2,2,8,8},child[]{1,2,3,6,7,4,5,4,8,7,5,6};
  constexpr uint64_t clade[]{0,0,0,1,2,0,1,0,1,2,0,1};
  constexpr uint8_t state[]{0,0,0,0,0,1,1,2,0};uint64_t mutations{};
  for(unsigned i=0;i<12;++i)mutations+=state[parent[i]]!=state[child[i]];
  if(!g.initialize({.nodes=9,.edges=12,.mutations=mutations,.alleles=mutations,.strings=512,.samples=6,.annotations=2},o,e))return false;
  uint64_t used{};g.reference_sequence=put(g,used,"AAA");g.reference_id=put(g,used,"reference");g.newick=put(g,used,"stale metadata;");
  const auto a=put(g,used,names[0]),b=put(g,used,names[1]),c=put(g,used,names[2]),d=put(g,used,names[3]);
  const auto alias=put(g,used,"alias must stay hidden"),second=put(g,used,"second alias"),hidden=put(g,used,"internal name ignored");
  g.samples[0]=alias;g.samples[1]=second;g.samples[2]=b;g.samples[3]=second;g.samples[4]=c;g.samples[5]=d;
  g.annotations[0]=alias;g.annotations[1]=hidden;
  for(unsigned n=0;n<9;++n){g.nodes[n].source_id=int64_t(700-13*n);g.nodes[n].label=(n==2||n==8)?text_ref{}:hidden;
    g.nodes[n].annotations_begin=n%2;g.nodes[n].annotation_count=1;}
  g.nodes[4].samples_begin=0;g.nodes[4].sample_count=2;g.nodes[4].compat_sample_present=true;g.nodes[4].compat_sample=a;
  g.nodes[5].samples_begin=2;g.nodes[5].sample_count=2; // First-alias fallback, no compatibility name.
  g.nodes[6].samples_begin=4;g.nodes[6].sample_count=1;g.nodes[6].compat_sample_present=true;g.nodes[6].compat_sample=c;
  g.nodes[7].samples_begin=5;g.nodes[7].sample_count=1;g.nodes[7].compat_sample_present=true;g.nodes[7].compat_sample=d;
  uint64_t at{};for(unsigned i=0;i<12;++i){auto& edge=g.edges[i];edge={.source_id=int64_t(300-7*i),.parent=parent[i],.child=child[i],.clade=clade[i],.mutation_begin=at,.weight=i?float(i)*-3.25f:-0.0f};
    if(state[parent[i]]!=state[child[i]]){edge.mutation_count=1;g.mutations[at]={.position=1,.parent=state[parent[i]],.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=state[child[i]];}}
  return used<=g.strings.size()&&at==mutations&&finalize_graph(g,o,e)&&validate_semantics(g,o,e);
}
bool read(const char* path,char (&bytes)[1024],size_t& count){auto* file=fopen(path,"rb");if(!file)return false;
  count=fread(bytes,1,sizeof(bytes),file);const bool okay=count<sizeof(bytes)&&!ferror(file);return !fclose(file)&&okay;}
bool decoded(const newick_entry& entry,const char* value){const auto size=strlen(value);if(entry.label_size!=size)return false;size_t out{};
  for(size_t i=0;i<entry.label.size;++i){const auto byte=entry.label.data[i];if(out==size||byte!=uint8_t(value[out++]))return false;
    if(entry.quoted&&byte=='\''){if(i+1==entry.label.size||entry.label.data[++i]!='\'')return false;}}
  return out==size;
}
void literal(const char* path,unsigned id,bool reloaded=false){char bytes[1024]{};size_t count{};REQUIRE(read(path,bytes,count));
  const auto* wanted=reloaded?reloaded_expected[id]:expected[id];const auto* primary_names=reloaded?reloaded_names:names;
  if(count!=strlen(wanted)||memcmp(bytes,wanted,count))fprintf(stderr,"Newick literal mismatch path=%.511s context=%s expected=%.*s actual=%.*s\n",path,reloaded?"reloaded/authored":"direct",int(strlen(wanted)),wanted,int(count),bytes);
  CHECK(count==strlen(wanted)&&!memcmp(bytes,wanted,count));
  newick_result measured{},parsed{};const wire::slice input{reinterpret_cast<const uint8_t*>(bytes),count,0};
  REQUIRE(scan_newick(input,nullptr,0,nullptr,0,measured));newick_entry entries[8]{};newick_frame frames[8]{};
  REQUIRE(scan_newick(input,entries,8,frames,8,parsed));CHECK(measured.count==6&&parsed.count==6&&measured.depth==2&&parsed.depth==2);
  constexpr size_t none=static_cast<size_t>(-1),parents[2][6]{{none,0,0,2,2,0},{none,0,1,1,0,0}},clades[2][6]{{0,0,1,0,1,2},{0,0,0,1,1,2}};
  constexpr int label[2][6]{{-1,0,-1,1,2,3},{-1,-1,0,1,2,3}};
  for(unsigned i=0;i<6;++i){const auto which=label[id][i];CHECK(entries[i].parent==parents[id][i]&&entries[i].clade==clades[id][i]&&entries[i].internal==(which<0));
    CHECK(decoded(entries[i],which<0?"":primary_names[which])&&entries[i].quoted==(which>=0));}
}
void metrics(const newick_save_metrics& m,const memory_budget& writer,uint64_t allocations,uint64_t copies,unsigned id){
  CHECK(m.nodes==6&&m.edges==5&&m.leaves==4&&m.max_depth==3&&m.encoded_bytes==strlen(expected[id])&&m.bytes_written==m.encoded_bytes&&m.write_calls&&
    m.buffer_bytes==65536&&m.stack_bytes&&m.scratch_charge_bytes==writer.peak()&&m.allocations==writer.allocation_count()-allocations&&
    m.tracked_copy_bytes==writer.tracked_copy_bytes()-copies&&!m.tracked_copy_bytes&&!writer.current());
}
void native(const char* directory,const char* input_path){memory_budget source_memory{32*mib},sample_memory{32*mib},owned_memory{32*mib},setup{8*mib};error e{};{graph assigned[2]{};
  {graph source{};load_options so{.memory=&source_memory};REQUIRE(fixture(source,so,e));memory_budget writer{8*mib};REQUIRE(save_native(source,input_path,writer,e));
    tree_sampler sampler{};REQUIRE(sampler.initialize(source,so,e));fitch_test::frozen frozen{source};const auto* node_address=&source.nodes[0];const auto* edge_address=&source.edges[0];
    for(unsigned id=0;id<2;++id){graph sampled{};sampling_metrics sm{};load_options sampled_options{.memory=&sample_memory};
      REQUIRE(sampler.sample(1979,id,sampled,sampled_options,sm,e)&&sampler.verify(sampled,sampled_options,e)&&larch3_test::independent_sample(source,sampled,1979,id));
      CHECK(sm.rng_draws==1&&sm.choice_groups==1&&sm.selected_nodes==7&&sm.selected_edges==6);
      tree_fitch owner{};load_options init{.memory=&setup},out{.memory=&owned_memory,.storage=id?storage_backend::cdra:storage_backend::chain};fitch_metrics fm{};
      REQUIRE(owner.initialize(sampled,init,e)&&owner.reassign(assigned[id],out,{},fm,e)&&owner.verify(assigned[id],out,{},e)&&larch3_test::exact_assignment(sampled,assigned[id]));
      CHECK(fm.score==(id?3u:2u)&&fm.ua_score==(id?1u:0u)&&source.nodes.size()==9&&source.edges.size()==12&&frozen.unchanged(source)&&&source.nodes[0]==node_address&&&source.edges[0]==edge_address);
    }
  }CHECK(!source_memory.current()&&!sample_memory.current()&&!setup.current());
  // Both owning input DAG and sampled trees have died. These independent
  // assigned TREEs still contain their own metadata, aliases and genomes.
  for(unsigned id=0;id<2;++id){auto& g=assigned[id];fitch_test::frozen frozen{g};const auto* node_address=&g.nodes[0];const auto* edge_address=&g.edges[0];
    memory_budget writer{8*mib};const auto allocations=writer.allocation_count(),copies=writer.tracked_copy_bytes();newick_save_metrics observed{};char path[512]{};
    snprintf(path,sizeof path,"%s/native-%u.nwk",directory,id);REQUIRE(save_newick(g,path,writer,e,observed));metrics(observed,writer,allocations,copies,id);literal(path,id);
    CHECK(frozen.unchanged(g)&&&g.nodes[0]==node_address&&&g.edges[0]==edge_address);CHECK(!unlink(path));}}
  CHECK(!owned_memory.current());
}
void one_leaf(const char* directory){memory_budget memory{8*mib},writer{8*mib};error e{};
  {fc::model model{};model.nodes=2;model.state[0][0]=model.state[1][0]=1;model.name[1]='x';fc::add(model,0,1,0,-7.0f);graph g{};
    REQUIRE(fc::emit(model,g,{.memory=&memory},e));CHECK(g.nodes[g.root].genome.count==1);fitch_test::frozen frozen{g};char path[512]{};snprintf(path,sizeof path,"%s/single.nwk",directory);
    newick_save_metrics m{};REQUIRE(save_newick(g,path,writer,e,m));char bytes[1024]{};size_t count{};REQUIRE(read(path,bytes,count));
    CHECK(count==5&&!memcmp(bytes,"'x';\n",5)&&m.nodes==1&&!m.edges&&m.leaves==1&&m.max_depth==1&&m.encoded_bytes==5&&m.bytes_written==5&&frozen.unchanged(g));
    newick_entry entry{};newick_frame frame{};newick_result parsed{};CHECK(scan_newick({reinterpret_cast<const uint8_t*>(bytes),count,0},&entry,1,&frame,1,parsed)&&parsed.count==1&&!entry.internal&&decoded(entry,"x"));
    CHECK(!writer.current()&&!unlink(path));}CHECK(!memory.current());
}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e,uint64_t commits){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(workers,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"Newick authored command %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}
  CHECK(d.committed_commands==commits);return true;
}
void authored(const char* directory,const char* input_path,unsigned id,unsigned workers){memory_budget main{32*mib},parse{16*mib};error e{};
  {auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);larch3::workspace w{main,o};larch3::command_frontend front{parse};char command[2048]{},path[512]{};
    snprintf(command,sizeof command,"load(source,\"%s\");sample(tree,source,1979,%u);fitch(assigned,tree);",input_path,id);REQUIRE(submit(front,w,command,workers,nullptr,e,3));
    larch3::object_handle handles[3]{};REQUIRE(w.lookup("source",handles[0],e)&&w.lookup("tree",handles[1],e)&&w.lookup("assigned_0",handles[2],e));
    const auto* a=w.graph_view(handles[0],e);const auto* b=w.graph_view(handles[1],e);const auto* c=w.graph_view(handles[2],e);REQUIRE(a&&b&&c);
    fitch_test::frozen fa{*a},fb{*b},fc{*c};const auto* node_address=&c->nodes[0];const auto* edge_address=&c->edges[0];
    snprintf(path,sizeof path,"%s/authored-%u.nwk",directory,id);snprintf(command,sizeof command,"save(assigned_0,\"%s\",newick);",path);FILE* output=tmpfile();REQUIRE(output&&submit(front,w,command,workers,output,e,1));
    CHECK(!fflush(output)&&!fseek(output,0,SEEK_SET));char line[2048]{};CHECK(fgets(line,sizeof line,output)&&!strncmp(line,"saved_newick assigned_0 ",23));fclose(output);literal(path,id,true);
    CHECK(w.object_count()==3&&fa.unchanged(*a)&&fb.unchanged(*b)&&fc.unchanged(*c)&&&c->nodes[0]==node_address&&&c->edges[0]==edge_address);
    REQUIRE(submit(front,w,"drop(source);drop(tree);drop(assigned_0);",workers,nullptr,e,3));CHECK(!w.object_count()&&!unlink(path));
  }CHECK(!main.current()&&!parse.current());
}
}
int main(){char directory[]="/tmp/ogi-save-newick-XXXXXX";if(!mkdtemp(directory))return 1;char input[512]{};snprintf(input,sizeof input,"%s/source.pb",directory);
  native(directory,input);one_leaf(directory);authored(directory,input,0,1);authored(directory,input,1,4);CHECK(!unlink(input)&&!rmdir(directory));
  if(!failures)puts("Newick literal topology/name projection, sampled/Fitch TREE export and authored saves pass");return failures?1:0;
}
