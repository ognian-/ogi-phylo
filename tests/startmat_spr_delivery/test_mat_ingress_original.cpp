// Independent Original; public ingress contract only. No optimizer oracle.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi/coro/stop_token.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

using namespace ogi_phylo;
namespace L = ogi_phylo::larch3;
namespace {
const char* phase = "entry";
[[noreturn]] void failed(int line, const char* expression) {
  fprintf(stderr, "MAT ingress Original %s:%d: %s\n", phase, line, expression);
  exit(1);
}
#define CHECK(x) do { if (!(x)) failed(__LINE__, #x); } while (false)
constexpr uint64_t mib = uint64_t{1} << 20;
const char* names[] = {"Original-alpha-full-name", "Original-beta-full-name", "Original-gamma-full-name"};
constexpr uint8_t leaf_masks[3][4] = {{5,8,4,1}, {2,2,6,1}, {1,2,4,8}};
constexpr uint8_t reference_masks[4] = {1,2,4,8};
constexpr char reference[] = "aCgT";
constexpr char raw_reference[] = "a C\ng\tT\n";
constexpr char fasta_reference[] = ">syntax-only-header-not-a-MAT-reference-ID\naC\ngT\n";

struct encoded {
  uint8_t bytes[2048]{}; size_t count{};
  void byte(uint8_t c) { CHECK(count < sizeof bytes); bytes[count++] = c; }
  void varint(uint64_t n) { do { const uint8_t c = n & 127; n >>= 7; byte(c | (n ? 128 : 0)); } while (n); }
  void integer(unsigned f, uint64_t n) { varint(uint64_t(f) << 3); varint(n); }
  void data(unsigned f, const void* p, size_t n) {
    varint((uint64_t(f) << 3) | 2); varint(n); const auto* b = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; ++i) byte(b[i]);
  }
  void text(unsigned f, const char* s) { data(f, s, strlen(s)); }
  void message(unsigned f, const encoded& e) { data(f, e.bytes, e.count); }
};
void add_mutation(encoded& list, unsigned site, unsigned parent, unsigned ref,
              unsigned a, int b = -1) {
  encoded m; m.integer(1,site); m.integer(2,ref); m.integer(3,parent); m.integer(4,a);
  if (b >= 0) m.integer(4,unsigned(b));
  list.message(1,m);
}
encoded mat_fixture() {
  encoded wire, root, alpha, beta, gamma;
  wire.text(1,"(Original-alpha-full-name,Original-beta-full-name,Original-gamma-full-name);");
  add_mutation(root,4,3,3,0);       // inherited T -> A, distinct from fixed reference UA
  add_mutation(alpha,1,0,0,0,2);  // ambiguous A/G must remain a two-allele observation
  add_mutation(alpha,2,1,1,3);
  add_mutation(beta,1,0,0,1);
  add_mutation(beta,3,2,2,1,2);   // ambiguous C/G
  add_mutation(gamma,4,0,3,3);    // reset inherited A to reference T
  wire.message(2,root); wire.message(2,alpha); wire.message(2,beta); wire.message(2,gamma);
  return wire;
}
void path(char (&out)[512], const char* directory, const char* file) {
  const int n = snprintf(out,sizeof out,"%s/%s",directory,file);
  CHECK(n > 0 && size_t(n) < sizeof out);
}
void write_file(const char* name, const void* bytes, size_t count, bool gzip) {
  CHECK(access(name,F_OK) != 0);
  if (gzip) {
    gzFile f = gzopen(name,"wb"); CHECK(f);
    CHECK(count <= 2048 && gzwrite(f,bytes,unsigned(count)) == int(count)); CHECK(gzclose(f) == Z_OK);
  } else {
    FILE* f = fopen(name,"wbx"); CHECK(f);
    CHECK(fwrite(bytes,1,count,f) == count); CHECK(fclose(f) == 0);
  }
}
void poison_file(const char* name) {
  FILE* f=fopen(name,"wb"); CHECK(f); const uint8_t invalid[4]={255,255,255,255};
  CHECK(fwrite(invalid,1,sizeof invalid,f)==sizeof invalid); CHECK(fclose(f)==0);
}
L::workspace_options options() {
  L::workspace_options o{}; o.workers=1; o.aggregate_bytes=512*mib;
  o.controller_bytes=8*mib; o.seed_bytes=8*mib; o.working_bytes=8*mib;
  o.score_bytes=8*mib; o.merge_bytes=8*mib; o.merge_preparation_bytes=8*mib;
  o.output_bytes=16*mib; o.max_nodes=32; o.max_edges=32;
  o.input.max_input_bytes=4096; o.input.max_spool_bytes=4096;
  return o;
}
bool same(L::object_handle a, L::object_handle b) {
  return a.slot==b.slot && a.generation==b.generation && a.owner==b.owner;
}
L::workspace_snapshot inventory(const L::workspace& w) {
  L::workspace_snapshot s{}; error e{}; CHECK(w.list_objects(s,e)); return s;
}
void unchanged(const L::workspace_snapshot& a, const L::workspace_snapshot& b) {
  CHECK(a.graph_count==b.graph_count && a.fold_count==b.fold_count && a.load_count==b.load_count);
  CHECK(a.private_owned_bytes==b.private_owned_bytes && a.private_reserved_bytes==b.private_reserved_bytes);
  for (uint64_t i=0;i<a.graph_count;++i) {
    CHECK(!strcmp(a.graphs[i].name,b.graphs[i].name)); CHECK(same(a.graphs[i].handle,b.graphs[i].handle));
    CHECK(a.graphs[i].kind==b.graphs[i].kind && a.graphs[i].nodes==b.graphs[i].nodes &&
          a.graphs[i].edges==b.graphs[i].edges && a.graphs[i].mutations==b.graphs[i].mutations &&
          a.graphs[i].load_number==b.graphs[i].load_number);
  }
}
bool text(const graph& g, text_ref r, const char* s) {
  return g.text_equal(r,{reinterpret_cast<const uint8_t*>(s),strlen(s),0});
}
int leaf_name(const graph& g, const node& n) {
  int found=-1;
  if (n.sample_count) {
    CHECK(n.sample_count==1 && n.samples_begin<g.samples.size());
    for (int i=0;i<3;++i) if (text(g,g.samples[n.samples_begin],names[i])) found=i;
  } else {
    CHECK(n.compat_sample_present);
    for (int i=0;i<3;++i) if (text(g,n.compat_sample,names[i])) found=i;
  }
  CHECK(found>=0); return found;
}
void raw_mutation(const graph& g, const mutation& m, unsigned site, unsigned parent,
                  unsigned ref, unsigned a, int b=-1) {
  if (!(m.position==int32_t(site) && m.parent==int32_t(parent) && m.has_reference && m.reference==int32_t(ref))) {
    fprintf(stderr,"MAT raw metadata actual position=%lld parent=%lld has_reference=%u reference=%lld; expected position=%u parent=%u has_reference=1 reference=%u; allele_count=%llu\n",
            static_cast<long long>(m.position),static_cast<long long>(m.parent),unsigned(m.has_reference),
            static_cast<long long>(m.reference),site,parent,ref,static_cast<unsigned long long>(m.allele_count));
    if (m.alleles_begin<=g.alleles.size() && m.allele_count<=g.alleles.size()-m.alleles_begin) {
      fprintf(stderr,"MAT raw alleles actual:");
      for (uint64_t i=0;i<m.allele_count;++i) fprintf(stderr," %lld",static_cast<long long>(g.alleles[m.alleles_begin+i]));
      fprintf(stderr,"; expected: %u",a); if (b>=0) fprintf(stderr," %d",b); fprintf(stderr,"\n");
    }
  }
  CHECK(m.position==int32_t(site) && m.parent==int32_t(parent) && m.has_reference && m.reference==int32_t(ref));
  CHECK(m.allele_count==uint64_t(b>=0 ? 2 : 1));
  CHECK(m.alleles_begin<=g.alleles.size() && m.allele_count<=g.alleles.size()-m.alleles_begin);
  CHECK(g.alleles[m.alleles_begin]==int32_t(a));
  if (b>=0) CHECK(g.alleles[m.alleles_begin+1]==b);
}
// Independent reference: every DFS frame owns a four-site mask copy. No undo,
// genome_store materialization, scientific scorer, or producer ID arithmetic.
void observations(const graph& g, bool raw) {
  CHECK(g.finalized && g.root<g.nodes.size() && g.nodes.size()==5 && g.edges.size()==4);
  CHECK(text(g,g.reference_sequence,reference));
  CHECK(g.nodes[g.root].kind==node_kind::ua && !g.nodes[g.root].genome.count);
  CHECK(g.nodes[g.root].outgoing_count==1);
  struct frame { uint64_t id; uint8_t masks[4]; } stack[16]{};
  bool visited[16]{}, named[3]{}; unsigned count=1, seen=0, leaves=0;
  stack[0].id=g.root; ::memcpy(stack[0].masks,reference_masks,4);
  while (count) {
    const frame current=stack[--count]; CHECK(current.id<g.nodes.size() && !visited[current.id]);
    visited[current.id]=true; ++seen; const node& n=g.nodes[current.id];
    CHECK(n.outgoing_begin<=g.outgoing.size() && n.outgoing_count<=g.outgoing.size()-n.outgoing_begin);
    if (!n.outgoing_count) {
      CHECK(n.kind==node_kind::leaf); const int name=leaf_name(g,n); CHECK(!named[name]); named[name]=true; ++leaves;
      CHECK(!::memcmp(current.masks,leaf_masks[name],4));
    }
    for (uint64_t j=0;j<n.outgoing_count;++j) {
      const uint64_t eid=g.outgoing[n.outgoing_begin+j]; CHECK(eid<g.edges.size()); const edge& e=g.edges[eid];
      CHECK(e.parent==current.id && e.child<g.nodes.size() && count<16);
      if (current.id==g.root) CHECK(g.nodes[e.child].kind==node_kind::inner && g.nodes[e.child].outgoing_count==3);
      else CHECK(n.kind==node_kind::inner && g.nodes[e.child].kind==node_kind::leaf && !g.nodes[e.child].outgoing_count);
      frame child{e.child,{}}; ::memcpy(child.masks,current.masks,4);
      CHECK(e.mutation_begin<=g.mutations.size() && e.mutation_count<=g.mutations.size()-e.mutation_begin);
      for (uint64_t k=0;k<e.mutation_count;++k) {
        const mutation& m=g.mutations[e.mutation_begin+k]; CHECK(m.position>=1 && m.position<=4 && m.allele_count);
        CHECK(m.alleles_begin<=g.alleles.size() && m.allele_count<=g.alleles.size()-m.alleles_begin);
        uint8_t mask=0; for (uint64_t a=0;a<m.allele_count;++a) {
          const int32_t allele=g.alleles[m.alleles_begin+a]; CHECK(allele>=0 && allele<4); mask|=uint8_t(1u<<allele);
        }
        child.masks[m.position-1]=mask;
      }
      if (raw) {
        const node& target=g.nodes[e.child];
        if (target.kind!=node_kind::leaf) {
          CHECK(current.id==g.root && e.mutation_count==1);
          raw_mutation(g,g.mutations[e.mutation_begin],4,3,3,0);
        } else {
          const int name=leaf_name(g,target); CHECK(e.mutation_count==uint64_t(name==2 ? 1 : 2));
          const mutation& first=g.mutations[e.mutation_begin];
          if (name==0) { raw_mutation(g,first,1,0,0,0,2); raw_mutation(g,g.mutations[e.mutation_begin+1],2,1,1,3); }
          if (name==1) { raw_mutation(g,first,1,0,0,1); raw_mutation(g,g.mutations[e.mutation_begin+1],3,2,2,1,2); }
          if (name==2) raw_mutation(g,first,4,0,3,3);
        }
      }
      stack[count++]=child;
    }
  }
  CHECK(seen==g.nodes.size() && leaves==3 && named[0] && named[1] && named[2]);
  if (raw) CHECK(g.format==source_format::usher && g.mutations.size()==6 && g.alleles.size()==8 && text(g,g.reference_id,""));
}
void observe(L::workspace& w, L::object_handle h, bool raw) {
  error e{}; const graph* g=w.graph_view(h,e); CHECK(g); observations(*g,raw);
}
void success_report(L::workspace& w, L::object_handle h, const L::resident_usher_import_report& r, bool gzip) {
  CHECK(r.attempted && r.completed && r.published && !r.cancelled && r.input_count==2 && r.reference_sites==4);
  CHECK(r.inputs[0].compressed==gzip && r.inputs[1].compressed==gzip);
  CHECK(r.inputs[0].source_bytes && r.inputs[0].decoded_bytes && r.inputs[1].source_bytes && r.inputs[1].decoded_bytes);
  CHECK(r.output_current_bytes && r.output_current_bytes<=r.output_peak_bytes && r.output_peak_bytes<=r.output_limit_bytes);
  error e{}; L::object_stats s{}; CHECK(w.inspect(h,s,e)); CHECK(s.kind==L::object_kind::imported_tree);
  CHECK(r.nodes==s.nodes && r.edges==s.edges && r.mutations==6 && r.alleles==8 && r.leaves==3 && r.load_number==s.load_number);
}
void deny(L::workspace& w, const char* mat, const char* ref, L::object_handle keep,
          bool cancelled, errc expected, bool have_keeper=true) {
  phase="transactional refusal"; const auto before=inventory(w); error e{};
  L::object_handle out=keep; L::resident_usher_import_report r{};
  CHECK(!w.load_usher("refused",mat,ref,out,r,e));
  CHECK((cancelled ? e.code!=errc::none : e.code==expected) && same(out,keep));
  CHECK(!r.completed && !r.published && r.cancelled==cancelled && !r.output_current_bytes);
  unchanged(before,inventory(w)); if (have_keeper) observe(w,keep,false);
  L::object_handle missing=keep; e={}; CHECK(!w.lookup("refused",missing,e));
}
void prepare(const char* directory) {
  phase="create literal inputs"; CHECK(mkdir(directory,0700)==0);
  char mat[512],gzmat[512],raw[512],fasta[512],gzfasta[512],bad[512],saved[512];
  path(mat,directory,"literal.mat"); path(gzmat,directory,"literal.mat.gz"); path(raw,directory,"reference.raw");
  path(fasta,directory,"reference.fa"); path(gzfasta,directory,"reference.fa.gz"); path(bad,directory,"malformed.mat"); path(saved,directory,"logical.pb");
  encoded wire=mat_fixture(); write_file(mat,wire.bytes,wire.count,false); write_file(gzmat,wire.bytes,wire.count,true);
  write_file(raw,raw_reference,sizeof raw_reference-1,false); write_file(fasta,fasta_reference,sizeof fasta_reference-1,false);
  write_file(gzfasta,fasta_reference,sizeof fasta_reference-1,true); const uint8_t truncated=128; write_file(bad,&truncated,1,false);
  memory_budget main{64*mib};
  {
    L::workspace w{main,options()}; error e{}; L::object_handle plain{},compressed{},authored{}; L::resident_usher_import_report r{};
    phase="typed plain MAT/raw reference"; CHECK(w.load_usher("plain",mat,raw,plain,r,e)); success_report(w,plain,r,false); observe(w,plain,true);
    phase="typed gzip MAT/gzip FASTA"; r={};e={}; CHECK(w.load_usher("compressed",gzmat,gzfasta,compressed,r,e)); success_report(w,compressed,r,true); observe(w,compressed,true);
    phase="authored quoted paths";
    {
      memory_budget parse{16*mib}; L::command_frontend frontend{parse}; char source[1200];
      CHECK(!strchr(gzmat,'"') && !strchr(gzmat,'\\') && !strchr(fasta,'"') && !strchr(fasta,'\\'));
      const int n=snprintf(source,sizeof source,"load_usher(authored,\"%s\",\"%s\");",gzmat,fasta);
      CHECK(n>0 && size_t(n)<sizeof source); CHECK(frontend.begin({reinterpret_cast<const uint8_t*>(source),size_t(n),0},e));
      const auto status=frontend.refine(4,e);
      if (status!=L::parse_status::ready) {
        const auto m=frontend.metrics();
        fprintf(stderr,"MAT authored refine workers=4 status=%u error=%u offset=%llu message=%s source_bytes=%llu regions=%llu rule_runs=%llu reused_regions=%llu invalidated_regions=%llu live_bytes=%llu peak_bytes=%llu\n",
                unsigned(status),unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message ? e.message : "",
                static_cast<unsigned long long>(m.source_bytes),static_cast<unsigned long long>(m.regions),
                static_cast<unsigned long long>(m.rule_runs),static_cast<unsigned long long>(m.reused_regions),
                static_cast<unsigned long long>(m.invalidated_regions),static_cast<unsigned long long>(m.live_bytes),
                static_cast<unsigned long long>(m.peak_bytes));
      }
      CHECK(status==L::parse_status::ready); FILE* output=tmpfile(); CHECK(output); L::dispatch_result d{};
      CHECK(frontend.dispatch(w,output,d,e) && d.committed_commands==1 && !d.quit);
      CHECK(w.lookup("authored",authored,e)); observe(w,authored,true); const auto before=inventory(w);
      L::dispatch_result replay{}; CHECK(frontend.dispatch(w,output,replay,e) && replay.committed_commands==1);
      unchanged(before,inventory(w)); CHECK(fclose(output)==0); ::memset(source,0xcc,sizeof source);
    }
    phase="malformed MAT preserves all owners"; deny(w,bad,raw,plain,false,errc::malformed);
    phase="owned logical native save"; memory_budget writer{2*mib}; native_save_metrics metrics{};
    CHECK(w.save_graph(authored,saved,writer,e,metrics) && metrics.bytes_written && metrics.bytes_written==metrics.encoded_bytes);
    CHECK(!writer.current());
    poison_file(mat); poison_file(gzmat); poison_file(raw); poison_file(fasta); poison_file(gzfasta);
    observe(w,plain,true); observe(w,compressed,true); observe(w,authored,true);
    CHECK(unlink(mat)==0 && unlink(gzmat)==0 && unlink(raw)==0 && unlink(fasta)==0 && unlink(gzfasta)==0 && unlink(bad)==0);
    ::memset(wire.bytes,0xcc,sizeof wire.bytes); observe(w,plain,true); observe(w,compressed,true); observe(w,authored,true);
    CHECK(w.drop_graph(plain,e)); observe(w,compressed,true); observe(w,authored,true);
  }
  CHECK(!main.current());
  // Restore one tiny input pair for finite refusal controls; native keeper is MAIN-backed.
  wire=mat_fixture(); write_file(mat,wire.bytes,wire.count,false); write_file(raw,raw_reference,sizeof raw_reference-1,false);
  for (unsigned fault=0;fault<3;++fault) {
    ogi::stop_source stop{}; auto o=options(); o.cancellation=stop.get_token();
    if (fault==0) o.output_bytes=1;
    if (fault==1) o.input.max_input_bytes=1;
    memory_budget held{64*mib};
    {
      L::workspace w{held,o}; L::object_handle keep{}; error e{};
      // A one-byte global input ceiling cannot admit the native keeper either.
      // This refusal therefore proves an empty transaction; the other two
      // resource/cancel cases preserve a real independently loaded owner.
      if (fault!=1) { CHECK(w.load("keeper",saved,keep,e)); observe(w,keep,false); }
      if (fault==2) CHECK(stop.request_stop());
      deny(w,mat,raw,keep,fault==2,fault==2 ? errc::unsupported : errc::resource_limit,fault!=1);
    }
    CHECK(!held.current());
  }
  CHECK(unlink(mat)==0 && unlink(raw)==0);
}
void fresh(const char* directory) {
  phase="fresh normal workspace reload"; char saved[512]; path(saved,directory,"logical.pb"); memory_budget main{64*mib};
  { L::workspace w{main,options()}; error e{}; L::object_handle h{}; CHECK(w.load("fresh",saved,h,e)); observe(w,h,false);
    CHECK(w.drop_graph(h,e)); const graph* absent=w.graph_view(h,e); CHECK(!absent); }
  CHECK(!main.current());
}
}
int main(int argc,char** argv) {
  CHECK(argc==3);
  if (!strcmp(argv[1],"prepare")) prepare(argv[2]);
  else if (!strcmp(argv[1],"fresh")) fresh(argv[2]);
  else CHECK(false);
  return 0;
}
