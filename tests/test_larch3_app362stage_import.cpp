#include "app362stage_fixture.hpp"
#include <ogi_phylo/fasta_newick.hpp>
using namespace app362stage;
namespace {
constexpr const char* alignment=">a\nCAA\n>b\nCAA\n>c\nGAA\n>d\nAAA\n";
constexpr const char* topology="((a,b),(c,d));\n";
constexpr const char* reference=">held-reference\nAAA\n";
constexpr const char* calls="#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\ta\tb\tc\td\nchr1\t1\t.\tA\tC,G\t.\tPASS\t.\tGT\t0\t2\t0\t1\n";
constexpr const char* bad_calls="#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\ta\nchr1\t1\t.\tA\tC\t.\tPASS\t.\tGT\t0/1\n";
constexpr const char* bad_alignment=">a\nCAA\n>b\nCAA\n>c\nGAA\n>d\nNAA\n";
bool equals(const graph& g,text_ref r,const char* s) {
  if(r.size!=strlen(s)||r.offset>g.strings.size()||r.size>g.strings.size()-r.offset)return false;
  for(uint64_t i=0;i<r.size;++i)if(g.strings[r.offset+i]!=uint8_t(s[i]))return false;return true;
}
void values(const graph& g,bool overlaid) {
  STAGE_CHECK(g.finalized&&g.nodes.size()==8&&g.edges.size()==7&&g.samples.size()==4);
  STAGE_CHECK(equals(g,g.reference_sequence,"AAA")&&equals(g,g.reference_id,"held-reference"));
  STAGE_CHECK(g.mutations.size()==(overlaid?2u:3u)&&g.alleles.size()==g.mutations.size());
  bool seen[4]{};constexpr uint8_t before[]{1,1,2,0},after[]{0,2,0,1};
  for(uint64_t n=0;n<g.nodes.size();++n) {
    const auto& node=g.nodes[n];uint8_t expected{};
    if(node.kind==node_kind::leaf) {
      STAGE_CHECK(node.sample_count==1&&node.compat_sample_present);
      const auto name=g.samples[node.samples_begin];STAGE_CHECK(name.size==1);
      const auto index=unsigned(g.strings[name.offset]-'a');STAGE_CHECK(index<4&&!seen[index]);
      seen[index]=true;expected=overlaid?after[index]:before[index];
      STAGE_CHECK(node.compat_sample.size==1&&g.strings[node.compat_sample.offset]==uint8_t('a'+index));
    }
    STAGE_CHECK(fitch_test::base(g,n,1)==expected&&fitch_test::base(g,n,2)==0&&fitch_test::base(g,n,3)==0);
  }
  for(bool found:seen)STAGE_CHECK(found);semantic_check(g);
}
void observed(const l3::resident_text_import_report& r,const graph& g,uint64_t inputs,uint64_t load) {
  STAGE_CHECK(r.attempted&&r.completed&&r.published&&r.input_count==inputs&&r.load_number==load);
  STAGE_CHECK(r.output_limit_bytes==32*mib&&r.output_current_bytes==g.memory->current()&&r.output_current_bytes);
  STAGE_CHECK(r.output_peak_bytes>=r.output_current_bytes&&r.output_scratch_peak_bytes<=r.output_peak_bytes);
}
void owned(storage_backend storage) {
  files p;const char* fa=p.write("tips.fa",alignment),*nw=p.write("tree.nwk",topology);
  const char* ref=p.write("reference.fa",reference),*vcf=p.write("calls.vcf",calls);
  const char* bad=p.write("bad.vcf",bad_calls);memory_budget main{64*mib};error e{};
  {
    l3::workspace w{main,settings(32*mib,1,storage)};l3::object_handle source{},overlay{};
    const ledger empty{main};l3::resident_text_import_report imported{};
    STAGE_CHECK(w.load_fasta_newick("input",fa,nw,ref,source,imported,e));
    const auto* g=w.graph_view(source,e);STAGE_CHECK(g&&g->memory!=&main);values(*g,false);
    observed(imported,*g,3,1);wrappers(main,empty,2,1);record("fasta-published",main,empty);
    STAGE_CHECK(imported.inputs[0].decoded_bytes==strlen(alignment)&&imported.inputs[1].decoded_bytes==strlen(topology)&&imported.inputs[2].decoded_bytes==strlen(reference));
    p.retire(fa);p.retire(nw);p.retire(ref);values(*g,false);
    fitch_test::frozen frozen{*g};const auto* stable=&g->nodes[g->root];
    const ledger before{main};l3::resident_text_import_report applied{};
    STAGE_CHECK(w.apply_vcf_snps("changed",source,vcf,text("chr1"),overlay,applied,e));
    const auto* out=w.graph_view(overlay,e);STAGE_CHECK(out&&out->memory!=g->memory&&out->memory!=&main);
    values(*out,true);observed(applied,*out,1,2);wrappers(main,before,2,1);
    STAGE_CHECK(applied.vcf.calls==4&&applied.vcf.reference_calls==2&&applied.vcf.changed_leaves==4&&applied.vcf.mutations==2);
    STAGE_CHECK(same_handle(applied.source,source)&&unchanged(frozen,*g)&&&g->nodes[g->root]==stable);
    // A later algorithm failure must preserve the previous published pair,
    // retain its first error, and report the aborted attempt after graph drain.
    const ledger failed_before{main};auto rejected=overlay;l3::resident_text_import_report failed{};
    STAGE_CHECK(!w.apply_vcf_snps("invalid",source,bad,text("chr1"),rejected,failed,e));
    STAGE_CHECK(e.code==errc::unsupported&&e.message&&*e.message&&!failed.completed&&!failed.published);
    STAGE_CHECK(failed.attempted&&!failed.output_current_bytes&&failed.output_peak_bytes>=failed.output_scratch_peak_bytes);
    STAGE_CHECK(same_handle(rejected,overlay)&&w.object_count()==2&&w.load_count()==2&&unchanged(frozen,*g));
    wrappers(main,failed_before,2,0);values(*out,true);p.retire(vcf);p.retire(bad);
    STAGE_CHECK(w.drop_graph(source,e));values(*out,true);STAGE_CHECK(main.current()==pair_charge);
    l3::workspace_snapshot snapshot{};STAGE_CHECK(w.list_objects(snapshot,e)&&snapshot.graph_count==1);
    STAGE_CHECK(snapshot.graphs[0].private_budget&&snapshot.graphs[0].private_owned_bytes==applied.output_current_bytes);
    STAGE_CHECK(w.drop_graph(overlay,e)&&!w.object_count()&&!main.current());
  }
  STAGE_CHECK(!main.current()&&!main.scratch_current());
}
void refusals(bool vcf_form) {
  files p;const char* fa=p.write("tips.fa",alignment),*nw=p.write("tree.nwk",topology);
  const char* ref=p.write("reference.fa",reference),*vcf=p.write("calls.vcf",calls);
  for(unsigned refusal=0;refusal<3;++refusal) {
    memory_budget main{64*mib};error e{};
    {
      l3::workspace w{main,settings(refusal==2?1:32*mib)};l3::object_handle source{};
      // The VCF source is loaded with its own normal output allowance.
      if(vcf_form) {
        if(refusal==2) {
          // A native file SOURCE uses the main provider, independent of the
          // workspace's private output limit; no public option is modified.
          memory_budget source_memory{16*mib},writer{mib};graph native{};
          STAGE_CHECK(load_fasta_newick(text(alignment),text(topology),text(reference),output(source_memory),native,e));
          const char* saved=p.path("input.pb");STAGE_CHECK(save_native(native,saved,writer,e)&&w.load("source",saved,source,e));
        } else {l3::resident_text_import_report r{};STAGE_CHECK(w.load_fasta_newick("source",fa,nw,ref,source,r,e));}
      }
      const auto run=[&]() {
        const ledger before{main};auto out=source;l3::resident_text_import_report r{};
        const bool okay=vcf_form?w.apply_vcf_snps("denied",source,vcf,text("chr1"),out,r,e):
          w.load_fasta_newick("denied",fa,nw,ref,out,r,e);
        STAGE_CHECK(!okay&&e.code==errc::resource_limit&&e.offset==0&&!strcmp(e.message,"owned-memory budget exceeded"));
        // Only the two main-owner refusals precede native algorithm entry.
        // Plain inputs map without private charges; OUTPUT1 fails inside it.
        STAGE_CHECK(r.attempted==(refusal==2)&&!r.completed&&!r.published&&!r.output_current_bytes&&same_handle(out,source));
        STAGE_CHECK(r.output_peak_bytes>=r.output_scratch_peak_bytes&&w.object_count()==(vcf_form?1u:0u));
        wrappers(main,before,refusal==2?2:refusal,0);record(vcf_form?"vcf-refused":"fasta-refused",main,before);
      };
      if(refusal<2) {ballast fill{main,refusal?budget_charge:budget_charge-1};run();}
      else run();
      if(vcf_form){const auto* g=w.graph_view(source,e);STAGE_CHECK(g);values(*g,false);STAGE_CHECK(w.drop_graph(source,e));}
      STAGE_CHECK(!main.current());
    }
    STAGE_CHECK(!main.current());
  }
}
void failed_import_observation() {
  // The same public native operation supplies the original algorithm error.
  // This oracle does not predict any private stage implementation detail.
  error expected{};memory_budget reference_memory{32*mib};
  {graph rejected{};STAGE_CHECK(!load_fasta_newick(text(bad_alignment),text(topology),text(reference),output(reference_memory),rejected,expected));}
  STAGE_CHECK(expected.code==errc::unsupported&&!reference_memory.current());
  files p;const char* fa=p.write("bad.fa",bad_alignment),*nw=p.write("tree.nwk",topology),*ref=p.write("reference.fa",reference);
  memory_budget main{64*mib};error e{};
  {
    l3::workspace w{main,settings()};const ledger before{main};l3::object_handle out{};l3::resident_text_import_report r{};
    STAGE_CHECK(!w.load_fasta_newick("failed",fa,nw,ref,out,r,e));
    STAGE_CHECK(e.code==expected.code&&e.offset==expected.offset&&!strcmp(e.message,expected.message));
    STAGE_CHECK(r.attempted&&!r.completed&&!r.published&&!r.output_current_bytes&&r.output_peak_bytes);
    STAGE_CHECK(r.output_scratch_peak_bytes<=r.output_peak_bytes&&!w.object_count()&&!w.load_count());
    wrappers(main,before,2,0);record("fasta-allocated-algorithm-error",main,before);
  }
  STAGE_CHECK(!main.current());
}
}
int main() {
  owned(storage_backend::chain);owned(storage_backend::cdra);refusals(false);refusals(true);failed_import_observation();
  puts("app362stage import/VCF usable detached values, both provider refusals, late private denial and report drain pass");
}
