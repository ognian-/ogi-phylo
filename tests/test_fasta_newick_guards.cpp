#include "fitch_fixture.hpp"
#include <ogi_phylo/fasta_newick.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
constexpr char alignment[]=">a\nACGT\n>b\nAGGT\n",topology[]="(a,b);",reference[]="ACGT";
void check(bool value,int line){if(!value){fprintf(stderr,"FASTA/Newick guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool fresh(const graph& g){return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&g.root==__UINT64_MAX__;}
void reject(const char* fasta,const char* tree,const char* ref,errc code){memory_budget memory{16*mib};error e{};
  {graph output{};fasta_newick_metrics m{};m.records=99;m.sites=99;CHECK(!load_fasta_newick(text(fasta),text(tree),text(ref),{.memory=&memory},output,e,m)&&e.code==code&&m.records<=3&&m.leaves<=3&&m.sites<=4&&fresh(output)&&!memory.current()&&!memory.scratch_current());}
  CHECK(!memory.current()&&!memory.scratch_current());}
void cheap_inputs(){
  // Each row is a distinct contract failure, not a Cartesian format matrix.
  struct bad{const char* input;errc code;};
  const bad bad_fasta[]{{"",errc::malformed},{"ACGT\n",errc::malformed},{"> \t\r\nACGT\n>b\nAGGT\n",errc::malformed},{">a\n>b\nAGGT\n",errc::malformed},{">a\nACGT\n>b\nAGG\n",errc::invalid_graph},
    {">a\nACNT\n>b\nAGGT\n",errc::unsupported},{">a\nACRT\n>b\nAGGT\n",errc::unsupported},{">a\nAC-T\n>b\nAGGT\n",errc::unsupported},
    {"> a \nACGT\n>a\nAGGT\n",errc::invalid_graph},{">a\nACGT\n",errc::invalid_graph},{">a\nACGT\n>b\nAGGT\n>c\nACGT\n",errc::invalid_graph},
    {">a description\nACGT\n>b\nAGGT\n",errc::invalid_graph},{">A\nACGT\n>b\nAGGT\n",errc::invalid_graph}};
  for(const auto& value:bad_fasta)reject(value.input,topology,reference,value.code);
  const bad bad_tree[]{{"(a,a);",errc::invalid_graph},{"(a,c);",errc::invalid_graph},{"(:1,b);",errc::malformed},{"(a,b)",errc::malformed},{"(a,b);(a,b);",errc::malformed},{"(a:bad,b);",errc::malformed}};
  for(const auto& value:bad_tree)reject(alignment,value.input,reference,value.code);
  const bad bad_reference[]{{"",errc::malformed},{"ACGN",errc::unsupported},{"ACG",errc::invalid_graph},{">one\nACGT\n>two\nACGT\n",errc::invalid_graph}};
  for(const auto& value:bad_reference)reject(alignment,topology,value.input,value.code);
}
void limits_and_quota(){error e{};
  for(unsigned kind=0;kind<3;++kind){memory_budget memory{16*mib};{graph output{};load_options o{.memory=&memory};if(!kind)o.max_nodes=3;else if(kind==1)o.max_edges=2;else o.max_record_bytes=1;fasta_newick_metrics m{};
      CHECK(!load_fasta_newick(text(alignment),text(topology),text(reference),o,output,e,m)&&e.code==errc::resource_limit&&fresh(output)&&!memory.current()&&!memory.scratch_current());}CHECK(!memory.current());}
  memory_budget tiny{1};{graph output{};fasta_newick_metrics m{};CHECK(!load_fasta_newick(text(alignment),text(topology),text(reference),{.memory=&tiny},output,e,m)&&e.code==errc::resource_limit&&!tiny.scratch_current());
    // A failed admitted loader may leave partial owned output. Destruction,
    // rather than an invented rollback promise, must release all of it.
  }CHECK(!tiny.current()&&!tiny.scratch_current());
}
void destination_and_boundary(){memory_budget memory{16*mib},other{16*mib};error e{};
  {graph original{};REQUIRE(load_fasta_newick(text(alignment),text(topology),text(reference),{.memory=&memory},original,e));fitch_test::frozen frozen{original};const auto owner=observe(memory),foreign=observe(other);const auto* node_address=&original.nodes[0];const auto* edge_address=&original.edges[0];fasta_newick_metrics m{};m.records=99;
    CHECK(!load_fasta_newick(text(alignment),text(topology),text(reference),{.memory=&other},original,e,m)&&e.code==errc::invalid_graph&&same(owner,observe(memory))&&same(foreign,observe(other))&&frozen.unchanged(original)&&&original.nodes[0]==node_address&&&original.edges[0]==edge_address);
    graph output{};load_options o{.memory=&other,.root_boundary={&original.genome_storage,original.nodes[original.root].genome}};
    CHECK(!original.nodes[original.root].genome.count&&!load_fasta_newick(text(alignment),text(topology),text(reference),o,output,e,m)&&e.code==errc::unsupported&&fresh(output)&&same(foreign,observe(other))&&same(owner,observe(memory))&&frozen.unchanged(original));
  }CHECK(!memory.current()&&!other.current()&&!memory.scratch_current()&&!other.scratch_current());
}
}
int main(){cheap_inputs();limits_and_quota();destination_and_boundary();if(!failures)puts("FASTA/Newick strict join, reference/base/shape/limit guards, fresh-destination ownership and external-boundary rejection preserve honest loader drain");return failures?1:0;}
