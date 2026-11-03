// Independent C286/App318 original. Uses held public APIs and literal payloads.
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/vcf.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20, text_bytes = 12037;
constexpr text_ref samples[]{{41,3},{49,4},{61,0},{73,4113},{37,7},{9001,37}};
constexpr text_ref annotations[]{{97,701},{8351,23},{text_bytes,0},{5,3},{101,2011}};
constexpr text_ref labels[]{{text_bytes,0},{73,4113},{73,4113},{41,3},{49,4}};
constexpr float dag_weights[]{-0.0f,2.5f,4.0f,-0.5f,7.0f,1.25f};
constexpr uint64_t seeds[]{(uint64_t{0}-0x9e3779b97f4a7c15ULL)^0xe220a8397b1dcdafULL,
                           0xe220a8397b1dcdafULL};
int failures{};
uint64_t sampled_publications{}, vcf_publications{}, resource_rejections{};
void check(bool good, int line) { if (!good) { fprintf(stderr,"metadata publication assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while(false)
bool ref(text_ref a,text_ref b) { return a.offset==b.offset && a.size==b.size; }
bool weight(float a,float b) { uint32_t x{},y{}; memcpy(&x,&a,4); memcpy(&y,&b,4); return x==y; }
uint8_t byte(uint64_t i) {
  if (i>=7 && i<11) return uint8_t("ACGT"[i-7]);
  if (i>=19 && i<25) { constexpr uint8_t id[]{'r',0,0xe9,'f','0','1'}; return id[i-19]; }
  if (i>=41 && i<44) return uint8_t("oak"[i-41]);
  if (i>=49 && i<53) return uint8_t("pine"[i-49]);
  return uint8_t((i*29+137)%251);
}
void metadata(graph& g) {
  for (uint64_t i=0;i<text_bytes;++i) g.strings[i]=byte(i);
  for (unsigned i=0;i<6;++i) g.samples[i]=samples[i];
  for (unsigned i=0;i<5;++i) g.annotations[i]=annotations[i];
  g.reference_sequence={7,4}; g.reference_id={19,6};
}
bool metadata_ok(const graph& g) {
  if (g.strings.size()!=text_bytes || g.samples.size()!=6 || g.annotations.size()!=5 ||
      !ref(g.reference_sequence,{7,4}) || !ref(g.reference_id,{19,6}) || !ref(g.newick,{})) return false;
  for (uint64_t i=0;i<text_bytes;++i) if (g.strings[i]!=byte(i)) return false;
  for (unsigned i=0;i<6;++i) if (!ref(g.samples[i],samples[i])) return false;
  for (unsigned i=0;i<5;++i) if (!ref(g.annotations[i],annotations[i])) return false;
  return true;
}
void node_payload(node& n,uint64_t role,uint64_t id) {
  n.source_id=int64_t(900+17*id); n.label=labels[role];
  n.annotations_begin=role==0?0:role<3?1:role==3?4:2; n.annotation_count=1;
  if (role>=3) { n.samples_begin=role-3; n.sample_count=1; n.compat_sample_present=true; n.compat_sample=samples[role-3]; }
}
bool node_payload_ok(const node& n,uint64_t role,int64_t id) {
  return n.source_id==id && n.kind==(role==0?node_kind::ua:role<3?node_kind::inner:node_kind::leaf) &&
    ref(n.label,labels[role]) && n.annotations_begin==(role==0?0:role<3?1:role==3?4:2) && n.annotation_count==1 &&
    n.sample_count==uint64_t(role>=3) && n.compat_sample_present==(role>=3) &&
    (role<3 ? n.samples_begin==0 && ref(n.compat_sample,{}) : n.samples_begin==role-3 && ref(n.compat_sample,samples[role-3]));
}
bool genome_ok(const graph& g,uint64_t id,int32_t first,int32_t second=1) {
  int32_t states[]{0,1,2,3}; bool seen[4]{};
  auto cursor=g.genome_storage.begin(g.nodes[id].genome); genome_entry value{};
  while (g.genome_storage.next(cursor,value)) {
    if (value.position<1 || value.position>4 || seen[value.position-1]) return false;
    seen[value.position-1]=true; states[value.position-1]=value.base;
  }
  return states[0]==first && states[1]==second && states[2]==2 && states[3]==3 &&
    g.nodes[id].genome.count==uint64_t(first!=0)+uint64_t(second!=1);
}
bool make_dag(graph& g,const load_options& o,error& e) {
  if (!g.initialize({.nodes=5,.edges=6,.mutations=6,.alleles=6,.strings=text_bytes,.samples=6,.annotations=5},o,e)) return false;
  metadata(g); for (uint64_t n=0;n<5;++n) node_payload(g.nodes[n],n,n);
  constexpr uint64_t parents[]{0,0,1,1,2,2}, children[]{1,2,3,4,3,4}, clades[]{0,0,0,1,0,1};
  constexpr int32_t from[]{0,0,1,1,2,2}, to[]{1,2,3,0,3,0};
  for (uint64_t i=0;i<6;++i) {
    g.edges[i]={.source_id=int64_t(700+13*i),.parent=parents[i],.child=children[i],.clade=clades[i],.mutation_begin=i,.mutation_count=1,.weight=dag_weights[i]};
    g.mutations[i]={.position=1,.parent=from[i],.reference=0,.has_reference=true,.alleles_begin=i,.allele_count=1,.chromosome={8351,23}};
    g.alleles[i]=to[i];
  }
  return finalize_graph(g,o,e);
}
bool make_tree(graph& g,const load_options& o,error& e) {
  if (!g.initialize({.nodes=4,.edges=3,.mutations=2,.alleles=2,.strings=text_bytes,.samples=6,.annotations=5},o,e)) return false;
  metadata(g); constexpr uint64_t roles[]{0,1,3,4};
  for (uint64_t n=0;n<4;++n) node_payload(g.nodes[n],roles[n],n);
  g.edges[0]={.source_id=800,.parent=0,.child=1,.weight=-0.0f};
  g.edges[1]={.source_id=813,.parent=1,.child=2,.clade=0,.mutation_count=1,.weight=4.25f};
  g.edges[2]={.source_id=826,.parent=1,.child=3,.clade=1,.mutation_begin=1,.mutation_count=1,.weight=-3.5f};
  g.mutations[0]={.position=1,.parent=0,.reference=0,.has_reference=true,.allele_count=1,.chromosome={8351,23}};
  g.mutations[1]={.position=2,.parent=1,.reference=1,.has_reference=true,.alleles_begin=1,.allele_count=1,.chromosome={101,2011}};
  g.alleles[0]=1; g.alleles[1]=2;
  return finalize_graph(g,o,e);
}
// Byte-exact source preservation, including unused tables and generated indexes.
template<class T,size_t N> struct saved {
  T values[N]{}; uint64_t size{};
  explicit saved(const table<T>& t):size{t.size()} { for(uint64_t i=0;i<size;++i) memcpy(&values[i],&t[i],sizeof(T)); }
  bool unchanged(const table<T>& t) const { if(t.size()!=size)return false; for(uint64_t i=0;i<size;++i)if(memcmp(&values[i],&t[i],sizeof(T)))return false;return true; }
};
struct frozen {
  saved<node,5> nodes; saved<edge,6> edges; saved<mutation,6> mutations; saved<int32_t,6> alleles;
  saved<uint8_t,text_bytes> strings; saved<text_ref,6> samples_copy; saved<text_ref,5> annotations_copy;
  saved<uint64_t,6> outgoing,incoming; saved<uint64_t,5> topological;
  graph_metrics metrics{}; genome_metrics genomes{}; graph_plan plan{}; uint64_t live{},copies{},allocations{},root{};
  source_format format{}; bool finalized{};
  explicit frozen(const graph& g):nodes{g.nodes},edges{g.edges},mutations{g.mutations},alleles{g.alleles},strings{g.strings},
    samples_copy{g.samples},annotations_copy{g.annotations},outgoing{g.outgoing},incoming{g.incoming},topological{g.topological},
    live{g.memory->current()},copies{g.memory->tracked_copy_bytes()},allocations{g.memory->allocation_count()},root{g.root},format{g.format},finalized{g.finalized} {
    memcpy(&metrics,&g.metrics,sizeof(metrics)); memcpy(&genomes,&g.genome_storage.metrics(),sizeof(genomes));memcpy(&plan,&g.plan,sizeof(plan));
  }
  bool unchanged(const graph& g) const {
    return nodes.unchanged(g.nodes)&&edges.unchanged(g.edges)&&mutations.unchanged(g.mutations)&&alleles.unchanged(g.alleles)&&
      strings.unchanged(g.strings)&&samples_copy.unchanged(g.samples)&&annotations_copy.unchanged(g.annotations)&&
      outgoing.unchanged(g.outgoing)&&incoming.unchanged(g.incoming)&&topological.unchanged(g.topological)&&
      !memcmp(&metrics,&g.metrics,sizeof(metrics))&&!memcmp(&genomes,&g.genome_storage.metrics(),sizeof(genomes))&&
      !memcmp(&plan,&g.plan,sizeof(plan))&&root==g.root&&format==g.format&&finalized==g.finalized&&
      live==g.memory->current()&&copies==g.memory->tracked_copy_bytes()&&allocations==g.memory->allocation_count()&&metadata_ok(g)&&
      genome_ok(g,0,0)&&(nodes.size==5?genome_ok(g,1,1)&&genome_ok(g,2,2)&&genome_ok(g,3,3)&&genome_ok(g,4,0):
        genome_ok(g,1,0)&&genome_ok(g,2,1)&&genome_ok(g,3,0,2));
  }
};
constexpr uint64_t sample_payload=4*sizeof(node)+3*sizeof(edge)+3*sizeof(mutation)+3*sizeof(int32_t)+text_bytes+11*sizeof(text_ref);
bool sample_ok(const graph& g,unsigned choice) {
  if (!g.finalized || g.root!=0 || g.nodes.size()!=4 || g.edges.size()!=3 || g.mutations.size()!=3 || g.alleles.size()!=3 || !metadata_ok(g)) return false;
  const uint64_t roles[]{0,choice+1,3,4}, source_edges[]{choice,2+2*choice,3+2*choice};
  constexpr uint64_t parents[]{0,1,1},children[]{1,2,3},clades[]{0,0,1};
  const int32_t from[]{0,int32_t(choice+1),int32_t(choice+1)},to[]{int32_t(choice+1),3,0};
  for(unsigned n=0;n<4;++n) if(!node_payload_ok(g.nodes[n],roles[n],int64_t(roles[n])))return false;
  for(unsigned i=0;i<3;++i) {
    const auto& e=g.edges[i];const auto& m=g.mutations[i];
    if(e.source_id!=int64_t(source_edges[i])||e.parent!=parents[i]||e.child!=children[i]||e.clade!=clades[i]||
       e.mutation_begin!=i||e.mutation_count!=1||!weight(e.weight,dag_weights[source_edges[i]])||m.position!=1||m.parent!=from[i]||
       m.reference!=0||!m.has_reference||m.alleles_begin!=i||m.allele_count!=1||!ref(m.chromosome,{8351,23})||g.alleles[i]!=to[i])return false;
  }
  return genome_ok(g,0,0)&&genome_ok(g,1,int32_t(choice+1))&&genome_ok(g,2,3)&&genome_ok(g,3,0)&&g.metrics.copied_bytes==sample_payload;
}
void sampling(storage_backend source_pool,genome_mode source_mode,storage_backend output_pool,genome_mode output_mode,unsigned choice) {
  memory_budget sm{32*mib},vm{32*mib},om{32*mib},bm{32*mib}; error e{};
  {
    graph owned{},bridge{}; load_options oo{.memory=&om,.storage=output_pool,.genomes=output_mode};auto bo=oo;bo.memory=&bm;
    {
      graph source{};load_options so{.memory=&sm,.storage=source_pool,.genomes=source_mode};REQUIRE(make_dag(source,so,e));
      tree_sampler sampler{};REQUIRE(sampler.initialize(source,so,e));frozen before{source};
      { memory_budget tiny{1};{graph failed{};sampling_metrics m{};auto to=oo;to.memory=&tiny;
          CHECK(!sampler.sample(seeds[choice],0,failed,to,m,e)&&e.code==errc::resource_limit);++resource_rejections;}
        CHECK(!tiny.current()&&!tiny.scratch_current()); }
      sampling_metrics direct{},borrowed{},materialized{};
      REQUIRE(sampler.sample(seeds[choice],0,owned,oo,direct,e));REQUIRE(sampler.verify(owned,oo,e));
      {
        sampled_tree_view view{};load_options vo{.memory=&vm,.storage=output_pool,.genomes=output_mode};
        REQUIRE(sampler.sample_view(seeds[choice],0,view,vo,borrowed,e));REQUIRE(sampler.verify_view(view,vo,e));
        const uint64_t expected_nodes[]{0,choice+1,3,4},expected_edges[]{choice,2+2*choice,3+2*choice};
        CHECK(view.node_count()==4&&view.edge_count()==3&&view.source()==&source&&borrowed.payload_copied_bytes==0);
        for(unsigned n=0;n<4;++n)CHECK(view.source_node_id(n)==expected_nodes[n]);
        for(unsigned i=0;i<3;++i)CHECK(view.source_edge_id(i)==expected_edges[i]);
        REQUIRE(sampler.materialize_view(view,bridge,bo,materialized,e));REQUIRE(sampler.verify(bridge,bo,e));
      }
      const sampling_metrics* observations[]{&direct,&borrowed,&materialized};
      for(const auto* m:observations)CHECK(m->selected_nodes==4&&m->selected_edges==3&&m->selected_mutations==3&&m->selected_alleles==3&&m->rng_draws==1);
      CHECK(direct.payload_copied_bytes==sample_payload&&materialized.payload_copied_bytes==sample_payload);
      CHECK(om.tracked_copy_bytes()>=sample_payload&&bm.tracked_copy_bytes()>=sample_payload);
      CHECK(sample_ok(owned,choice)&&sample_ok(bridge,choice)&&before.unchanged(source)&&!vm.current()&&!vm.scratch_current());
    }
    CHECK(!sm.current()&&!sm.scratch_current());
    CHECK(sample_ok(owned,choice)&&sample_ok(bridge,choice));
    CHECK(validate_semantics_dense(owned,oo,e)&&validate_semantics_dense(bridge,bo,e));sampled_publications+=2;
  }
  CHECK(!om.current()&&!bm.current()&&!vm.current()&&!om.scratch_current()&&!bm.scratch_current());
}
bool vcf_ok(const graph& g) {
  if(!g.finalized||g.root!=0||g.nodes.size()!=4||g.edges.size()!=3||g.mutations.size()!=2||g.alleles.size()!=2||!metadata_ok(g))return false;
  constexpr uint64_t roles[]{0,1,3,4};for(unsigned n=0;n<4;++n)if(!node_payload_ok(g.nodes[n],roles[n],int64_t(900+17*n)))return false;
  constexpr float weights[]{-0.0f,4.25f,-3.5f};
  for(unsigned i=0;i<3;++i){const auto& e=g.edges[i];if(e.source_id!=int64_t(800+13*i)||e.parent!=(i?1:0)||e.child!=i+1||
      e.clade!=(i==2?1:0)||e.mutation_begin!=(i?i-1:0)||e.mutation_count!=uint64_t(i!=0)||!weight(e.weight,weights[i]))return false;
    if(i){const auto& m=g.mutations[e.mutation_begin];if(m.position!=int32_t(i)||m.parent!=int32_t(i-1)||m.reference!=int32_t(i-1)||
        !m.has_reference||m.alleles_begin!=i-1||m.allele_count!=1||m.chromosome.size||g.alleles[m.alleles_begin]!=2)return false;}}
  return genome_ok(g,0,0)&&genome_ok(g,1,0)&&genome_ok(g,2,2)&&genome_ok(g,3,0,2)&&g.metrics.source_records==1&&g.metrics.copied_bytes==text_bytes;
}
void vcf(storage_backend source_pool,genome_mode source_mode,storage_backend output_pool,genome_mode output_mode) {
  memory_budget sm{32*mib},om{32*mib};error e{};
  {
    graph output{};load_options oo{.memory=&om,.storage=output_pool,.genomes=output_mode};
    {
      graph source{};load_options so{.memory=&sm,.storage=source_pool,.genomes=source_mode};REQUIRE(make_tree(source,so,e));frozen before{source};
      CHECK(genome_ok(source,2,1)&&genome_ok(source,3,0,2));
      uint8_t row[]="#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\toak\tpine\nchrQ\t1\t.\tA\tG\t.\tPASS\t.\tGT\t1\t0\n";
      uint8_t contig[]{'c','h','r','Q'};vcf_metrics metrics{};
      {memory_budget tiny{1};{graph failed{};auto to=oo;to.memory=&tiny;
          CHECK(!apply_vcf_snps(source,{row,sizeof(row)-1},{contig,4},to,failed,e)&&e.code==errc::resource_limit);++resource_rejections;}
        CHECK(!tiny.current()&&!tiny.scratch_current());}
      REQUIRE(apply_vcf_snps(source,{row,sizeof(row)-1},{contig,4},oo,output,e,metrics));
      memset(row,0x55,sizeof(row));memset(contig,0x55,sizeof(contig));
      CHECK(metrics.sample_columns==2&&metrics.records==1&&metrics.calls==2&&metrics.reference_calls==1&&metrics.changed_calls==1&&
            metrics.changed_leaves==1&&metrics.nodes==4&&metrics.edges==3&&metrics.mutations==2);
      CHECK(vcf_ok(output)&&before.unchanged(source));
    }
    CHECK(!sm.current()&&!sm.scratch_current()&&vcf_ok(output));CHECK(validate_semantics_dense(output,oo,e));++vcf_publications;
  }
  CHECK(!om.current()&&!om.scratch_current());
}
}
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for(auto sp:pools)for(auto sm:modes)for(auto op:pools)for(auto om:modes){for(unsigned c=0;c<2;++c)sampling(sp,sm,op,om,c);vcf(sp,sm,op,om);}
  CHECK(sampled_publications==64&&vcf_publications==16&&resource_rejections==48);
  if(!failures)printf("full metadata: sampling=%llu VCF=%llu resource_rejections=%llu strings=%llu sample_payload=%llu; all bytes/descriptors, literal choices/genomes, retirement and legacy copy metrics PASS\n",
    (unsigned long long)sampled_publications,(unsigned long long)vcf_publications,(unsigned long long)resource_rejections,
    (unsigned long long)text_bytes,(unsigned long long)sample_payload);
  return failures?1:0;
}
