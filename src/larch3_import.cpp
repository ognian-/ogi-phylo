#include <ogi_phylo/larch3_workspace.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct timer {uint64_t& elapsed;uint64_t start{clock_ns()};~timer(){elapsed=clock_ns()-start;}};
bool path_valid(const char* path,error& err) noexcept {
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"text import requires a file path, not REPL stdin");
  size_t length{};while(length<4096&&path[length])++length;
  return length<4096||fail(err,errc::resource_limit,0,"text import path exceeds 4095 bytes");
}
struct output_owner {
  memory_budget& main;resident_text_import_report& report;
  memory_budget* budget{};graph* value{};
  ~output_owner(){
    observe();
    if(value){value->~graph();main.deallocate(value);}
    if(budget){report.output_current_bytes=budget->current();budget->~memory_budget();main.deallocate(budget);}
  }
  bool create(uint64_t limit,error& err) noexcept {
    auto* allocation=main.allocate(sizeof(memory_budget),err);if(!allocation)return false;
    budget=::new(allocation)memory_budget{limit};
    allocation=main.allocate(sizeof(graph),err);if(!allocation)return false;
    value=::new(allocation)graph{};return true;
  }
  void observe() noexcept {
    if(!budget)return;
    report.output_current_bytes=budget->current();report.output_peak_bytes=budget->peak();
    report.output_scratch_peak_bytes=budget->scratch_peak();
  }
  void release() noexcept {observe();value=nullptr;budget=nullptr;}
};
}

bool workspace::load_fasta_newick(const char* name,const char* fasta,const char* newick,const char* reference,
                                 object_handle& result,resident_text_import_report& report,error& err) noexcept {
  report={};timer total{report.total_ns};report.input_count=3;report.output_limit_bytes=options_.output_bytes;
  uint32_t slot{};
  if(!graph_slot(name,slot,err)||!path_valid(fasta,err)||!path_valid(newick,err)||!path_valid(reference,err))return false;
  if(!options_.workers||options_.workers>64||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"invalid text import worker/output plan");
  if(loads_==__UINT64_MAX__)return fail(err,errc::overflow,0,"workspace load counter exhausted");
  if(!admission(options_.output_bytes,false,err))return false;
  output_owner owner{*memory_,report};if(!owner.create(options_.output_bytes,err))return false;
  {
    input_source inputs[3]{};const char* paths[]{fasta,newick,reference};
    for(unsigned i=0;i<3;++i){const auto opened=inputs[i].open(paths[i],options_.input,*owner.budget,err);
      report.inputs[i]=inputs[i].metrics();if(!opened)return false;}
    load_options options{.memory=owner.budget,.storage=options_.storage,.workers=options_.workers,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    report.attempted=true;
    report.completed=ogi_phylo::load_fasta_newick(inputs[0].view(),inputs[1].view(),inputs[2].view(),options,*owner.value,err,report.fasta);
    if(!report.completed)return false;
  }
  auto& object=objects_[slot];memcpy(object.name,name,strlen(name)+1);object.value=owner.value;
  object.private_budget=owner.budget;object.kind=object_kind::imported_tree;object.load_number=++loads_;
  const object_handle published{slot,object.generation,this};report.load_number=object.load_number;report.published=true;
  owner.release();result=published;return true;
}
bool workspace::apply_vcf_snps(const char* name,object_handle source_handle,const char* path,byte_view contig,
                               object_handle& result,resident_text_import_report& report,error& err) noexcept {
  report={};timer total{report.total_ns};report.source=source_handle;report.input_count=1;report.output_limit_bytes=options_.output_bytes;
  uint32_t slot{};if(!graph_slot(name,slot,err)||!path_valid(path,err))return false;
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  if(objects_[source_handle.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"VCF text import requires a complete TREE source");
  if(!source->finalized||source->nodes.size()>options_.max_nodes||source->edges.size()>options_.max_edges)
    return fail(err,errc::resource_limit,0,"VCF text import source exceeds workspace graph bounds");
  if(!contig.data||!contig.size)return fail(err,errc::malformed,0,"text import requires an explicit contig");
  for(size_t i=0;i<contig.size;++i)if(contig.data[i]<0x20||contig.data[i]==0x7f)
    return fail(err,errc::malformed,i,"text import contig contains an ASCII control byte");
  if(!options_.workers||options_.workers>64||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"invalid text import worker/output plan");
  if(loads_==__UINT64_MAX__)return fail(err,errc::overflow,0,"workspace load counter exhausted");
  if(!admission(options_.output_bytes,false,err))return false;
  output_owner owner{*memory_,report};if(!owner.create(options_.output_bytes,err))return false;
  {
    input_source input;const auto opened=input.open(path,options_.input,*owner.budget,err);
    report.inputs[0]=input.metrics();if(!opened)return false;
    load_options options{.memory=owner.budget,.storage=options_.storage,.workers=options_.workers,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    report.attempted=true;
    report.completed=ogi_phylo::apply_vcf_snps(*source,input.view(),contig,options,*owner.value,err,report.vcf);
    if(!report.completed)return false;
  }
  auto& object=objects_[slot];memcpy(object.name,name,strlen(name)+1);object.value=owner.value;
  object.private_budget=owner.budget;object.kind=object_kind::imported_tree;object.load_number=++loads_;
  const object_handle published{slot,object.generation,this};report.load_number=object.load_number;report.published=true;
  owner.release();result=published;return true;
}

}  // namespace ogi_phylo::larch3
