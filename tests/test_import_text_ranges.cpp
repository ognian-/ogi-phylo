#include <ogi_phylo/fasta_newick.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent U294 public-loader original. Root installs only after all four
// reviewed production source-first commits, then commits before runtime.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr size_t sites=5003,leaf_bytes=8201,root_bytes=4099,reference_id_bytes=83;
constexpr size_t annotation_bytes=17011,long_sample_bytes=65;
const char* stage="setup";
storage_backend backend=storage_backend::chain;
unsigned fasta_successes{},usher_successes{},negative_calls{},nonfresh_calls{};
uint64_t checked_bytes{};
#define CHECK(x) do{if(!(x)){fprintf(stderr,"import_text_ranges:%d %s stage=%s backend=%s\n",__LINE__,#x,stage,backend==storage_backend::chain?"chain":"cdra");abort();}}while(false)

struct payload {
  uint8_t* data{};size_t size{},capacity{};
  explicit payload(size_t cap=65536):capacity(cap){data=static_cast<uint8_t*>(malloc(cap));CHECK(data);}
  ~payload(){free(data);}
  payload(const payload&)=delete;payload& operator=(const payload&)=delete;
  void byte(uint8_t b){CHECK(size<capacity);data[size++]=b;}
  void raw(const uint8_t* p,size_t n){CHECK(n<=capacity-size&&(!n||p));if(n)memcpy(data+size,p,n);size+=n;}
  void text(const char* p){raw(reinterpret_cast<const uint8_t*>(p),strlen(p));}
  void varint(uint64_t v){do{const auto b=uint8_t(v&127);v>>=7;byte(uint8_t(b|(v?128:0)));}while(v);}
  void integer(unsigned field,uint64_t v){varint(uint64_t(field)<<3);varint(v);}
  void blob(unsigned field,const uint8_t* p,size_t n){varint((uint64_t(field)<<3)|2);varint(n);raw(p,n);}
  void blob(unsigned field,const payload& p){blob(field,p.data,p.size);}
  void literal(unsigned field,const char* s){blob(field,reinterpret_cast<const uint8_t*>(s),strlen(s));}
};
struct borrowed {
  uint8_t* data{};size_t size{};uint64_t offset{};
  borrowed(const payload& p,uint64_t at):size(p.size),offset(at){data=static_cast<uint8_t*>(malloc(size?size:1));CHECK(data);if(size)memcpy(data,p.data,size);}
  borrowed(const borrowed&)=delete;borrowed& operator=(const borrowed&)=delete;
  ~borrowed(){retire();}
  byte_view view()const{return {data,size,offset};}
  void retire(){if(data){memset(data,0xa5,size);free(data);data=nullptr;}}
};
struct ledger {
  uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};
  friend bool operator==(ledger,ledger)=default;
};
ledger observe(const memory_budget& b){return {b.current(),b.peak(),b.allocation_count(),b.tracked_copy_bytes(),b.scratch_current(),b.scratch_peak()};}
byte_view text(const char* p){return {reinterpret_cast<const uint8_t*>(p),strlen(p),0};}
void drained(const memory_budget& b){CHECK(!b.current()&&!b.scratch_current());}
void fresh(const graph& g){CHECK(!g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&g.root==__UINT64_MAX__);}
void same_ref(text_ref a,text_ref b){CHECK(a.offset==b.offset&&a.size==b.size);}
void empty_default(text_ref r){CHECK(!r.offset&&!r.size);}
void genome(const graph& g,uint64_t id,int32_t position=-1,int32_t base=-1){
  const auto handle=g.nodes[id].genome;CHECK(handle.count==uint64_t(position>0));
  auto cursor=g.genome_storage.begin(handle);genome_entry entry{};
  if(position>0)CHECK(g.genome_storage.next(cursor,entry)&&entry.position==position&&entry.base==base);
  CHECK(!g.genome_storage.next(cursor,entry));
}
struct text_cursor {
  uint64_t position{};
  void field(const graph& g,text_ref r,const uint8_t* p,size_t n){
    CHECK(r.offset==position&&r.size==n&&r.offset<=g.strings.size()&&r.size<=g.strings.size()-r.offset);
    for(size_t i=0;i<n;++i){CHECK(g.strings[r.offset+i]==p[i]);++checked_bytes;}
    position+=n;
  }
  void field(const graph& g,text_ref r,const payload& p){field(g,r,p.data,p.size);}
  void empty(const graph& g,text_ref r){field(g,r,nullptr,0);}
  void finish(const graph& g,uint64_t literal){
    CHECK(position==literal&&g.plan.strings==literal&&g.strings.size()==literal&&g.metrics.copied_bytes==literal);
  }
};

void pattern(payload& p,size_t count,char first){
  for(size_t i=0;i<count;++i)p.byte(uint8_t(first+i%19));
}
void named(payload& p,size_t count,char first){
  pattern(p,count,first);CHECK(count>41);p.data[17]='\'';p.data[count-3]='\'';p.data[41]=0xce;
}
void quoted(payload& out,const payload& name){out.byte('\'');for(size_t i=0;i<name.size;++i){out.byte(name.data[i]);if(name.data[i]=='\'')out.byte('\'');}out.byte('\'');}
void sequence(payload& out,const payload& reference,unsigned mutation){
  for(size_t i=0;i<reference.size;++i){
    auto b=reference.data[i];if(mutation==1&&i==16)b='C';if(mutation==2&&i==18)b='T';
    if(i&1)b=uint8_t(b+('a'-'A'));out.byte(b);
    if(i%113==112)out.byte(' ');if(i%127==126)out.text("\r\n");
  }out.byte('\n');
}
struct names {
  payload a,b,root,reference,id;
  names(){named(a,leaf_bytes,'A');b.text("B'B");named(root,root_bytes,'R');
    for(size_t i=0;i<sites;++i)reference.byte(uint8_t("ACGT"[i%4]));pattern(id,reference_id_bytes,'a');}
};

void fasta_content(const graph& g,const names& n,bool header){
  CHECK(g.finalized&&g.format==source_format::fasta_newick&&g.root==3&&g.nodes.size()==4&&g.edges.size()==3);
  CHECK(g.plan.nodes==4&&g.plan.edges==3&&g.mutations.size()==2&&g.alleles.size()==2&&g.samples.size()==2&&!g.annotations.size());
  empty_default(g.newick);empty_default(g.nodes[3].label);CHECK(g.nodes[3].kind==node_kind::ua);
  text_cursor cursor;
  if(header)cursor.field(g,g.reference_id,n.id);else cursor.empty(g,g.reference_id);
  cursor.field(g,g.reference_sequence,n.reference);
  if(header)cursor.field(g,g.nodes[0].label,n.root);else cursor.empty(g,g.nodes[0].label);
  cursor.field(g,g.nodes[1].label,n.a);cursor.field(g,g.nodes[2].label,n.b);
  cursor.finish(g,header?17389:13207);
  for(uint64_t i=0;i<3;++i){const auto& e=g.edges[i];CHECK(e.child==i&&e.parent==(i?0:3)&&e.clade==(i?i-1:0));uint32_t bits{};memcpy(&bits,&e.weight,4);CHECK(!bits);}
  CHECK(g.nodes[0].kind==node_kind::inner&&!g.nodes[0].sample_count&&!g.nodes[0].compat_sample_present);
  for(uint64_t i=1;i<=2;++i){const auto& node=g.nodes[i];CHECK(node.kind==node_kind::leaf&&node.sample_count==1&&node.compat_sample_present&&!node.annotation_count);
    same_ref(g.samples[node.samples_begin],node.label);same_ref(node.compat_sample,node.label);}
  CHECK(!g.edges[0].mutation_count);
  for(unsigned i=0;i<2;++i){const auto& e=g.edges[i+1];CHECK(e.mutation_count==1);const auto& m=g.mutations[e.mutation_begin];
    CHECK(m.position==(i?19:17)&&m.parent==(i?2:0)&&m.has_reference&&m.reference==(i?2:0)&&m.allele_count==1&&g.alleles[m.alleles_begin]==(i?3:1)&&!m.chromosome.size);}
  genome(g,3);genome(g,0);genome(g,1,17,1);genome(g,2,19,3);
}
void fasta_case(bool header){
  stage=header?"FASTA long header and decoded labels":"FASTA empty ID/internal label and logical offsets";
  names n;payload alignment,tree,reference;
  // Reverse alignment order makes the expected label/sample order independent
  // of FASTA enumeration. Expected labels are pre-encoding literal byte arrays.
  alignment.text("> \t");alignment.raw(n.b.data,n.b.size);alignment.text(" \t\r\n");sequence(alignment,n.reference,2);
  alignment.text("> ");alignment.raw(n.a.data,n.a.size);alignment.text(" \r\n");sequence(alignment,n.reference,1);
  tree.byte('(');quoted(tree,n.a);tree.byte(',');quoted(tree,n.b);tree.byte(')');if(header)quoted(tree,n.root);tree.text(";\n");
  if(header){reference.text("> \t");reference.raw(n.id.data,n.id.size);reference.text(" \t\r\n");}sequence(reference,n.reference,0);
  memory_budget memory{64*mib},foreign{64*mib};error e{};
  {graph g;load_options options{.memory=&memory,.storage=backend};fasta_newick_metrics metrics{};
    borrowed a{alignment,11},t{tree,37},r{reference,91};
    const bool loaded=header?load_fasta_newick(a.view(),t.view(),r.view(),options,g,e,metrics):load_fasta_newick(a.view(),t.view(),r.view(),options,g,e);
    if(!loaded)fprintf(stderr,"FASTA load %u/%llu %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message);
    CHECK(loaded);++fasta_successes;a.retire();t.retire();r.retire();fasta_content(g,n,header);
    if(header)CHECK(metrics.records==2&&metrics.leaves==2&&metrics.sites==sites&&metrics.nodes==4&&metrics.edges==3&&metrics.mutations==2);
    CHECK(!memory.scratch_current());
    const auto own=observe(memory),other=observe(foreign);const auto* first_node=&g.nodes[0];const auto* first_edge=&g.edges[0];
    load_options rejected{.memory=&foreign,.storage=backend};metrics.records=99;
    CHECK(!load_fasta_newick({},{},{},rejected,g,e,metrics)&&e.code==errc::invalid_graph);++nonfresh_calls;
    CHECK(observe(memory)==own&&observe(foreign)==other&&&g.nodes[0]==first_node&&&g.edges[0]==first_edge&&!metrics.records);
    fasta_content(g,n,header);
  }drained(memory);drained(foreign);
}

void append_mutation(payload& list,unsigned position,unsigned parent,unsigned allele,const uint8_t* chromosome,size_t n,bool present){
  payload m;m.integer(1,position);m.integer(2,parent);m.integer(3,parent);m.integer(4,allele);if(present)m.blob(5,chromosome,n);list.blob(1,m);
}
struct usher_fixture {
  names n;payload tree,wire,big_annotation,binary_annotation,chromosome,binary_sample,long_sample,c;
  usher_fixture(){
    c.text("C");tree.byte('(');quoted(tree,n.a);tree.byte(',');quoted(tree,n.b);tree.byte(',');quoted(tree,c);tree.byte(')');quoted(tree,n.root);tree.text(";\n");
    pattern(big_annotation,annotation_bytes,'a');big_annotation.data[5]=0;big_annotation.data[17000]=255;
    const uint8_t ann[]{'a',0,254,'n'},chr[]{'c',0,253,'h','r'},sample[]{'s',0,252,'x'};
    binary_annotation.raw(ann,sizeof ann);chromosome.raw(chr,sizeof chr);binary_sample.raw(sample,sizeof sample);pattern(long_sample,long_sample_bytes,'A');
    payload group_b,group_a,root_list,a_list,b_list,c_list,root_meta,a_meta,b_meta,c_meta;
    group_b.blob(2,nullptr,0);group_b.blob(2,binary_sample);group_b.blob(1,n.b);group_b.blob(2,long_sample);
    group_a.blob(1,n.a); // Zero samples: alias the already decoded label.
    append_mutation(a_list,17,0,1,nullptr,0,false);append_mutation(b_list,19,2,3,chromosome.data,chromosome.size,true);append_mutation(c_list,23,2,0,nullptr,0,true);
    root_meta.blob(1,big_annotation);root_meta.blob(1,nullptr,0);b_meta.blob(1,binary_annotation);b_meta.blob(1,nullptr,0);c_meta.blob(1,nullptr,0);
    wire.literal(1,"discarded");wire.blob(3,group_b);
    wire.blob(4,root_meta);wire.blob(2,root_list);wire.blob(4,a_meta);wire.blob(2,a_list);
    wire.blob(4,b_meta);wire.blob(2,b_list);wire.blob(4,c_meta);wire.blob(2,c_list);
    wire.blob(3,group_a);wire.blob(1,tree);wire.integer(91,777);
  }
};
void usher_content(const graph& g,const usher_fixture& f,bool finalized){
  CHECK(g.finalized==finalized&&g.format==source_format::usher&&g.root==4&&g.nodes.size()==7&&g.edges.size()==6);
  CHECK(g.plan.nodes==7&&g.plan.edges==6&&g.samples.size()==5&&g.annotations.size()==5&&g.mutations.size()==3&&g.alleles.size()==3);
  empty_default(g.reference_id);empty_default(g.nodes[4].label);CHECK(g.nodes[4].kind==node_kind::ua&&g.nodes[4].source_id==-1);
  text_cursor cursor;cursor.field(g,g.newick,f.tree);cursor.field(g,g.reference_sequence,f.n.reference);
  cursor.field(g,g.nodes[0].label,f.n.root);cursor.field(g,g.nodes[1].label,f.n.a);cursor.field(g,g.nodes[2].label,f.n.b);cursor.field(g,g.nodes[3].label,f.c);
  cursor.field(g,g.annotations[0],f.big_annotation);cursor.empty(g,g.annotations[1]);
  cursor.empty(g,g.mutations[0].chromosome); // Omitted null/zero field at nonzero cursor.
  cursor.field(g,g.annotations[2],f.binary_annotation);cursor.empty(g,g.annotations[3]);
  cursor.field(g,g.mutations[1].chromosome,f.chromosome);cursor.empty(g,g.annotations[4]);cursor.empty(g,g.mutations[2].chromosome);
  same_ref(g.samples[0],g.nodes[1].label);cursor.empty(g,g.samples[1]);cursor.field(g,g.samples[2],f.binary_sample);cursor.field(g,g.samples[3],f.long_sample);same_ref(g.samples[4],g.nodes[3].label);
  cursor.finish(g,46719);CHECK(g.metrics.source_records==11);
  CHECK(g.nodes[0].annotation_count==2&&g.nodes[0].annotations_begin==0&&!g.nodes[1].annotation_count&&g.nodes[2].annotation_count==2&&g.nodes[2].annotations_begin==2&&g.nodes[3].annotation_count==1&&g.nodes[3].annotations_begin==4);
  const uint64_t sample_nodes[]{1,2,5,6,3};
  for(uint64_t i=0;i<5;++i){const auto& node=g.nodes[sample_nodes[i]];CHECK(node.kind==node_kind::leaf&&node.sample_count==1&&node.samples_begin==i&&!node.compat_sample_present);}
  for(uint64_t clone=5;clone<=6;++clone){same_ref(g.nodes[clone].label,g.nodes[2].label);CHECK(g.nodes[clone].source_id==2&&g.nodes[clone].annotations_begin==2&&g.nodes[clone].annotation_count==2);}
  for(uint64_t i=0;i<6;++i){const auto& e=g.edges[i];const auto child=i<4?i:i+1;CHECK(e.child==child&&e.parent==(i?0:4)&&e.clade==(i?i-1:0));uint32_t bits{};memcpy(&bits,&e.weight,4);CHECK(!bits);}
  CHECK(!g.edges[0].mutation_count);
  const int32_t positions[]{17,19,23},parents[]{0,2,2},alleles[]{1,3,0};
  for(unsigned i=0;i<3;++i){const auto& e=g.edges[i+1];const auto& m=g.mutations[i];CHECK(e.mutation_begin==i&&e.mutation_count==1&&m.position==positions[i]&&m.reference==parents[i]&&m.parent==parents[i]&&m.has_reference&&m.allele_count==1&&g.alleles[m.alleles_begin]==alleles[i]);}
  for(uint64_t i=4;i<=5;++i)CHECK(g.edges[i].source_id==2&&g.edges[i].mutation_begin==1&&g.edges[i].mutation_count==1);
  if(finalized){genome(g,4);genome(g,0);genome(g,1,17,1);genome(g,2,19,3);genome(g,3,23,0);genome(g,5,19,3);genome(g,6,19,3);}
}
void usher_case(){
  stage="UShER wire-order binary fields, sample aliases and input retirement";usher_fixture fixture;memory_budget memory{64*mib};error e{};
  {graph g;load_options options{.memory=&memory,.storage=backend};borrowed input{fixture.wire,151},reference{fixture.n.reference,509};
    const bool loaded=load_usher(input.view(),reference.view(),options,g,e);
    if(!loaded)fprintf(stderr,"UShER load %u/%llu %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message);
    CHECK(loaded);++usher_successes;input.retire();reference.retire();usher_content(g,fixture,false);
    CHECK(finalize_graph(g,options,e)&&validate_semantics(g,options,e));usher_content(g,fixture,true);CHECK(!memory.scratch_current());
  }drained(memory);
}

void failures(){
  stage="FASTA selected early guards and admitted quota cleanup";
  constexpr char a[]=">a\nA\n>b\nC\n",t[]="(a,b);",r[]="A";
  for(unsigned kind=0;kind<3;++kind){memory_budget memory{kind==2?uint64_t{1}:64*mib};error e{};
    {graph g;load_options options{.memory=&memory,.storage=backend};if(kind==1)options.max_record_bytes=1;
      const byte_view alignment=kind==0?byte_view{nullptr,1,17}:text(a);
      CHECK(!load_fasta_newick(alignment,text(t),text(r),options,g,e));++negative_calls;
      CHECK(e.code==(kind?errc::resource_limit:errc::malformed));if(!kind)CHECK(e.offset==17);
      if(kind<2){fresh(g);CHECK(!memory.current()&&!memory.scratch_current());}
    }drained(memory);
  }
  stage="UShER errors and destruction drain without invented rollback";usher_fixture fixture;
  for(unsigned kind=0;kind<3;++kind){memory_budget memory{kind==2?uint64_t{64}:64*mib};error e{};
    {graph g;load_options options{.memory=&memory,.storage=backend};if(kind==1)options.max_record_bytes=1;
      const byte_view input=kind==0?byte_view{nullptr,1,17}:byte_view{fixture.wire.data,fixture.wire.size,151};
      CHECK(!load_usher(input,{fixture.n.reference.data,fixture.n.reference.size,509},options,g,e));++negative_calls;
      CHECK(e.code==(kind?errc::resource_limit:errc::malformed));if(!kind)CHECK(e.offset==17);
      // Parsing may change allocation/peak/time counters or leave owned output.
      // The existing contract requires cleanup at destruction, not rollback.
    }drained(memory);
  }
}
}
int main(){
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  for(auto selected:backends){backend=selected;fasta_case(false);fasta_case(true);usher_case();failures();}
  CHECK(fasta_successes==4&&usher_successes==2&&negative_calls==12&&nonfresh_calls==4&&checked_bytes==309260);
  printf("import text ranges: FASTA=%u UShER=%u intended_rejections=%u nonfresh=%u literal_byte_checks=%llu; chain/CDRA, exact text refs/copy bytes, quote/binary/empty fields and ownership drain: PASS; physical piece count unmeasured\n",fasta_successes,usher_successes,negative_calls,nonfresh_calls,static_cast<unsigned long long>(checked_bytes));
}
