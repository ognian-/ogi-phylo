#include <ogi_phylo/vcf.hpp>
#include <ogi_phylo/wire.hpp>
#include <ogi/ranges.hpp>
#include <ogi/sort.hpp>

namespace ogi_phylo {
namespace {
struct timer {uint64_t& elapsed;uint64_t start{clock_ns()};~timer(){elapsed=clock_ns()-start;}};
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,0,"VCF observation or plan overflow");
}
int base(uint8_t value) noexcept {
  switch(value){case 'A':case 'a':return 0;case 'C':case 'c':return 1;
    case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}
}
bool equal(wire::slice value,const char* text) noexcept {
  const auto size=strlen(text);return value.size==size&&(!size||!memcmp(value.data,text,size));
}
bool equal(wire::slice left,byte_view right) noexcept {
  return left.size==right.size&&(!left.size||!memcmp(left.data,right.data,left.size));
}
bool text_equal(const graph& g,text_ref text,wire::slice name) noexcept {
  return g.text_equal(text,{name.data,name.size,uint64_t(name.offset)});
}
bool decimal(wire::slice text,uint64_t& value,error& err) noexcept {
  value=0;
  if(!text.size)return fail(err,errc::malformed,text.offset,"VCF requires a full decimal integer");
  for(size_t i=0;i<text.size;++i){const auto ch=text.data[i];
    if(ch<'0'||ch>'9')return fail(err,errc::malformed,text.offset+i,"VCF requires a full decimal integer");
    if(value>(__UINT64_MAX__-uint64_t(ch-'0'))/10)return fail(err,errc::overflow,text.offset+i,"VCF integer overflow");
    value=value*10+uint64_t(ch-'0');}
  return true;
}
bool split(wire::slice line,buffer<wire::slice>& fields,uint64_t limit,error& err) noexcept {
  fields.clear();size_t begin{};
  for(size_t i=0;i<=line.size;++i)if(i==line.size||line.data[i]=='\t'){
    if(fields.size()==limit)return fail(err,errc::malformed,line.offset+i,"VCF has too many columns");
    if(!fields.push({line.data+begin,i-begin,line.offset+begin},err))return false;
    begin=i+1;}
  return true;
}
text_ref primary(const graph& g,const node& n) noexcept {
  return n.compat_sample_present?n.compat_sample:n.sample_count?g.samples[n.samples_begin]:text_ref{};
}
struct node_state {const genome_store* store{};genome_handle genome{};bool changed{},selected{};};
struct leaf_name {text_ref text{};uint64_t node{};};
int compare_name(const graph& source,text_ref left,wire::slice right) noexcept {
  const auto count=left.size<right.size?left.size:right.size;
  for(uint64_t i=0;i<count;++i){const auto a=source.strings[left.offset+i],b=right.data[i];if(a<b)return -1;if(a>b)return 1;}
  return left.size<right.size?-1:left.size!=right.size;
}
int compare_name(const graph& source,text_ref left,text_ref right) noexcept {
  const auto count=left.size<right.size?left.size:right.size;
  for(uint64_t i=0;i<count;++i){const auto a=source.strings[left.offset+i],b=source.strings[right.offset+i];if(a<b)return -1;if(a>b)return 1;}
  return left.size<right.size?-1:left.size!=right.size;
}
struct scratch {
  memory_budget& memory;vcf_metrics& metrics;
  storage_pool pool{};genome_store updated{};bool initialized{};
  buffer<node_state> states;
  buffer<uint64_t> samples;
  buffer<wire::slice> columns;
  buffer<genome_entry> entries;
  buffer<leaf_name> names;
  scratch(memory_budget& m,vcf_metrics& report) noexcept
    :memory{m},metrics{report},states{m,true},samples{m,true},columns{m,true},entries{m,true},names{m,true}{}
  ~scratch(){observe();}
  void observe() noexcept {
    uint64_t bytes{},part{};const uint64_t count[]{states.capacity(),samples.capacity(),columns.capacity(),entries.capacity(),names.capacity()};
    const uint64_t width[]{sizeof(node_state),sizeof(uint64_t),sizeof(wire::slice),sizeof(genome_entry),sizeof(leaf_name)};
    for(unsigned i=0;i<5;++i)if(!checked_mul(count[i],width[i],part)||!checked_add(bytes,part,bytes)){bytes=__UINT64_MAX__;break;}
    if(bytes>metrics.workspace_bytes)metrics.workspace_bytes=bytes;
  }
};
void sort_names(const graph& source,buffer<leaf_name>& names) noexcept {
  const auto less=[&](size_t a,size_t b){return compare_name(source,names[a].text,names[b].text)<0;};
  const auto sift=[&](size_t root,size_t count){while(root<count/2){size_t child=root*2+1;
    if(child+1<count&&less(child,child+1))++child;
    if(!less(root,child))break;
    const auto temporary=names[root];names[root]=names[child];names[child]=temporary;root=child;}};
  for(size_t i=names.size()/2;i-->0;)sift(i,names.size());
  for(size_t end=names.size();end>1;--end){const auto temporary=names[0];names[0]=names[end-1];names[end-1]=temporary;sift(0,end-1);}
}
bool bind_header(const graph& source,scratch& work,error& err) noexcept {
  constexpr const char* fixed[]{"#CHROM","POS","ID","REF","ALT","QUAL","FILTER","INFO","FORMAT"};
  if(work.columns.size()<10)return fail(err,errc::malformed,0,"VCF #CHROM header requires FORMAT and sample columns");
  for(unsigned i=0;i<9;++i)if(!equal(work.columns[i],fixed[i]))
    return fail(err,errc::malformed,work.columns[i].offset,"VCF fixed header columns disagree with the SNP profile");
  for(size_t i=9;i<work.columns.size();++i){const auto name=work.columns[i];
    if(!name.size)return fail(err,errc::malformed,name.offset,"VCF sample name is empty");
    const auto found=ogi::lower_bound(work.names.begin(),work.names.end(),name,
      [&source](const leaf_name& candidate,const wire::slice& query) noexcept {return compare_name(source,candidate.text,query)<0;});
    if(found==work.names.end()||compare_name(source,found->text,name))
      return fail(err,errc::invalid_graph,name.offset,"VCF sample has no exact primary source leaf");
    const auto lo=size_t(found-work.names.begin());
    if(lo+1<work.names.size()&&!compare_name(source,work.names[lo+1].text,name))
      return fail(err,errc::invalid_graph,name.offset,"VCF sample matches multiple primary leaves");
    const auto selected=work.names[lo].node;
    const auto& leaf=source.nodes[selected];
    if(leaf.sample_count>1||(leaf.sample_count&&leaf.compat_sample_present&&
       !text_equal(source,source.samples[leaf.samples_begin],name)))
      return fail(err,errc::unsupported,name.offset,"VCF selected leaf has multiple sample identities");
    if(work.states[size_t(selected)].selected)return fail(err,errc::invalid_graph,name.offset,"duplicate VCF sample column");
    work.states[size_t(selected)].selected=true;
    if(!work.samples.push(selected,err))return false;
  }
  work.metrics.sample_columns=work.samples.size();return true;
}
bool format_gt(wire::slice format,size_t& gt,size_t& count,error& err) noexcept {
  gt=__SIZE_MAX__;count=0;size_t begin{};
  for(size_t i=0;i<=format.size;++i)if(i==format.size||format.data[i]==':'){
    const wire::slice field{format.data+begin,i-begin,format.offset+begin};
    if(!field.size)return fail(err,errc::malformed,field.offset,"VCF FORMAT has an empty key");
    if(equal(field,"GT")){if(gt!=__SIZE_MAX__)return fail(err,errc::malformed,field.offset,"VCF FORMAT repeats GT");gt=count;}
    ++count;begin=i+1;}
  return gt!=__SIZE_MAX__||fail(err,errc::unsupported,format.offset,"VCF FORMAT must contain GT");
}
bool allele_index(wire::slice sample,size_t gt,size_t format_count,uint64_t& selected,error& err) noexcept {
  wire::slice genotype{};size_t begin{},count{};
  for(size_t i=0;i<=sample.size;++i)if(i==sample.size||sample.data[i]==':'){
    if(count==gt)genotype={sample.data+begin,i-begin,sample.offset+begin};
    ++count;begin=i+1;}
  if(count>format_count)return fail(err,errc::malformed,sample.offset,"VCF sample has more fields than FORMAT");
  if(count<=gt||!genotype.size)return fail(err,errc::unsupported,sample.offset,"VCF missing GT is not a concrete observation");
  size_t separator=genotype.size;
  for(size_t i=0;i<genotype.size;++i){const auto ch=genotype.data[i];
    if(ch=='.')return fail(err,errc::unsupported,genotype.offset+i,"VCF missing GT is not a concrete observation");
    if(ch=='/'||ch=='|'){
      if(separator!=genotype.size)return fail(err,errc::unsupported,genotype.offset+i,"VCF supports haploid or homozygous diploid GT only");
      separator=i;}}
  if(!decimal({genotype.data,separator,genotype.offset},selected,err))return false;
  if(separator!=genotype.size){uint64_t other{};
    if(!decimal({genotype.data+separator+1,genotype.size-separator-1,genotype.offset+separator+1},other,err))return false;
    if(other!=selected)return fail(err,errc::unsupported,genotype.offset,"VCF heterozygous GT is not a concrete observation");}
  return true;
}
bool apply_call(const graph& source,scratch& work,const load_options& options,uint64_t node,
                int32_t position,int32_t value,int32_t reference,error& err) noexcept {
  auto& state=work.states[size_t(node)];bool present{};int32_t old{};
  if(!state.store->lookup(state.genome,position,present,old,err))return false;
  if(!present)old=reference;
  if(old==value)return true;
  if(!work.initialized){
    if(!work.pool.initialize(work.memory,options.storage,err)||
       !work.updated.initialize(work.memory,work.pool,genome_mode::shared,err,options.force_hash_collisions))return false;
    work.initialized=true;}
  if(state.store!=&work.updated){
    work.entries.clear();auto cursor=source.genome_storage.begin(state.genome);genome_entry entry{};
    while(source.genome_storage.next(cursor,entry))if(!work.entries.push(entry,err))return false;
    genome_handle imported{};
    if(!work.updated.from_entries(work.entries.data(),work.entries.size(),imported,err))return false;
    state.store=&work.updated;state.genome=imported;
  }
  genome_handle updated{};
  if(!work.updated.update(state.genome,position,value,reference,updated,err))return false;
  state.genome=updated;
  if(!add(work.metrics.changed_calls,1,err))return false;
  if(!state.changed){state.changed=true;if(!add(work.metrics.changed_leaves,1,err))return false;}
  return true;
}
bool parse(const graph& source,byte_view input,byte_view contig,const load_options& options,
           scratch& work,error& err) noexcept {
  if(!work.states.resize(size_t(source.nodes.size()),err))return false;
  for(uint64_t i=0;i<source.nodes.size();++i){const auto& node=source.nodes[i];
    work.states[size_t(i)]={&source.genome_storage,node.genome,false,false};
    if(node.kind==node_kind::leaf){const auto text=primary(source,node);if(text.size&&!work.names.push({text,i},err))return false;}}
  sort_names(source,work.names);
  bool header{};size_t position{};uint64_t previous{};
  while(position<input.size){const auto begin=position;
    while(position<input.size&&input.data[position]!='\r'&&input.data[position]!='\n')++position;
    const wire::slice line{input.data+begin,position-begin,size_t(input.offset+begin)};
    if(position<input.size){const auto ch=input.data[position++];if(ch=='\r'&&position<input.size&&input.data[position]=='\n')++position;}
    if(position-begin>options.max_record_bytes)return fail(err,errc::resource_limit,line.offset,"VCF line exceeds max_record_bytes");
    if(!line.size)continue;
    for(size_t i=0;i<line.size;++i)if((line.data[i]<0x20&&line.data[i]!='\t')||line.data[i]==0x7f)
      return fail(err,errc::malformed,line.offset+i,"VCF text contains an ASCII control byte");
    if(line.size>=2&&line.data[0]=='#'&&line.data[1]=='#'){
      if(header)return fail(err,errc::malformed,line.offset,"VCF metadata must precede #CHROM");
      continue;}
    if(!split(line,work.columns,source.nodes.size()+9,err))return false;
    if(line.data[0]=='#'){
      if(header)return fail(err,errc::malformed,line.offset,"VCF repeats its #CHROM header");
      if(!bind_header(source,work,err))return false;
      header=true;continue;}
    if(!header)return fail(err,errc::malformed,line.offset,"VCF data requires a preceding #CHROM header");
    if(work.columns.size()!=work.samples.size()+9)return fail(err,errc::malformed,line.offset,"VCF record column count differs from header");
    for(unsigned i=0;i<9;++i)if(!work.columns[i].size)return fail(err,errc::malformed,work.columns[i].offset,"VCF fixed data column is empty");
    if(!equal(work.columns[0],contig))return fail(err,errc::invalid_graph,work.columns[0].offset,"VCF CHROM differs from explicit contig mapping");
    uint64_t coordinate{};
    if(!decimal(work.columns[1],coordinate,err))return false;
    if(!coordinate||coordinate>uint64_t(__INT32_MAX__)||coordinate>source.reference_sequence.size)
      return fail(err,errc::invalid_graph,work.columns[1].offset,"VCF POS is outside source reference coordinates");
    if(coordinate<=previous)return fail(err,errc::invalid_graph,work.columns[1].offset,"VCF positions must be unique and increasing");
    const auto ref=work.columns[3];
    if(ref.size!=1||base(ref.data[0])<0)return fail(err,errc::unsupported,ref.offset,"VCF REF must be a concrete single-base SNP");
    const int reference=base(source.strings[source.reference_sequence.offset+coordinate-1]);
    if(base(ref.data[0])!=reference)return fail(err,errc::invalid_graph,ref.offset,"VCF REF differs from source reference");
    int alleles[4]{reference};size_t allele_count=1,first{};unsigned mask=1u<<reference;
    const auto alt=work.columns[4];
    for(size_t i=0;i<=alt.size;++i)if(i==alt.size||alt.data[i]==','){
      if(i-first!=1||base(alt.data[first])<0)return fail(err,errc::unsupported,alt.offset+first,"VCF ALT must contain concrete single-base SNPs");
      const auto value=base(alt.data[first]);
      if(mask&(1u<<value))return fail(err,errc::invalid_graph,alt.offset+first,"VCF ALT alleles must be distinct and differ from REF");
      mask|=1u<<value;alleles[allele_count++]=value;first=i+1;}
    size_t gt{},format_count{};
    if(!format_gt(work.columns[8],gt,format_count,err))return false;
    for(size_t i=0;i<work.samples.size();++i){uint64_t selected{};
      if(!allele_index(work.columns[9+i],gt,format_count,selected,err))return false;
      if(selected>=allele_count)return fail(err,errc::invalid_graph,work.columns[9+i].offset,"VCF GT allele index exceeds ALT list");
      if(!add(work.metrics.calls,1,err)||(selected==0&&!add(work.metrics.reference_calls,1,err)))return false;
      if(!apply_call(source,work,options,work.samples[i],int32_t(coordinate),alleles[selected],reference,err))return false;
    }
    previous=coordinate;if(!add(work.metrics.records,1,err))return false;
  }
  return header||fail(err,errc::malformed,input.offset,"VCF requires a #CHROM header");
}
template<class Emit>
bool differences(const graph& source,const scratch& work,const edge& link,Emit emit,error& err) noexcept {
  const auto& parent=work.states[size_t(link.parent)];const auto& child=work.states[size_t(link.child)];
  genome_difference_cursor cursor{};
  if(!parent.store->begin_difference(parent.genome,*child.store,child.genome,cursor,err))return false;
  genome_difference entry{};
  while(parent.store->next_difference(cursor,entry)){
    if(entry.position<=0||uint64_t(entry.position)>source.reference_sequence.size)
      return fail(err,errc::invalid_graph,link.child,"VCF endpoint genome exceeds reference");
    const auto ref=base(source.strings[source.reference_sequence.offset+uint64_t(entry.position-1)]);
    const auto before=entry.left_present?entry.left_base:ref,after=entry.right_present?entry.right_base:ref;
    if(before!=after&&!emit(entry.position,before,after,ref))return false;
  }
  return true;
}
bool build(const graph& source,byte_view input,byte_view contig,const load_options& options,
           graph& output,error& err,vcf_metrics& metrics) noexcept {
  scratch work{*options.memory,metrics};
  {timer elapsed{metrics.parse_ns};if(!parse(source,input,contig,options,work,err))return false;}
  work.observe();timer elapsed{metrics.build_ns};
  graph_plan plan{.nodes=source.nodes.size(),.edges=source.edges.size(),.strings=source.strings.size(),
    .samples=source.samples.size(),.annotations=source.annotations.size()};
  for(uint64_t i=0;i<source.edges.size();++i){const auto& link=source.edges[i];
    if(!differences(source,work,link,[&](int32_t,int32_t,int32_t,int32_t){return add(plan.mutations,1,err);},err))return false;
  }
  plan.alleles=plan.mutations;metrics.nodes=plan.nodes;metrics.edges=plan.edges;metrics.mutations=plan.mutations;
  if(!output.initialize(plan,options,err))return false;
  output.format=source.format;output.root=source.root;output.reference_id=source.reference_id;
  output.reference_sequence=source.reference_sequence;output.newick=source.newick;
  ogi::copy(ogi::range{source.strings.begin(),source.strings.iter_at(plan.strings)},output.strings.begin());
  ogi::copy(ogi::range{source.samples.begin(),source.samples.iter_at(plan.samples)},output.samples.begin());
  ogi::copy(ogi::range{source.annotations.begin(),source.annotations.iter_at(plan.annotations)},output.annotations.begin());
  for(uint64_t i=0;i<source.nodes.size();++i){output.nodes[i]=source.nodes[i];output.nodes[i].genome={};}
  uint64_t at{};
  for(uint64_t i=0;i<source.edges.size();++i){const auto& link=source.edges[i];auto& target=output.edges[i];target=link;target.mutation_begin=at;
    if(!differences(source,work,link,[&](int32_t position,int32_t before,int32_t after,int32_t ref){
      if(at==plan.mutations)return fail(err,errc::invalid_graph,i,"VCF endpoint fill exceeds mutation plan");
      output.mutations[at]={.position=position,.parent=before,.reference=ref,.has_reference=true,.alleles_begin=at,.allele_count=1};
      output.alleles[at++]=after;return true;},err))return false;
    target.mutation_count=at-target.mutation_begin;}
  if(at!=plan.mutations)return fail(err,errc::invalid_graph,0,"VCF endpoint fill differs from mutation plan");
  output.metrics.source_records=metrics.records;output.metrics.copied_bytes=source.strings.size();return true;
} // All staging genomes/parser buffers die before graph finalization.
}  // namespace

bool apply_vcf_snps(const graph& source,byte_view input,byte_view contig,const load_options& options,
                    graph& output,error& err,vcf_metrics& metrics) noexcept {
  metrics={};timer total{metrics.total_ns};
  if(&source==&output||output.memory||output.finalized||output.nodes.size()||output.edges.size()||
     !source.finalized||!source.memory||!options.memory||options.memory==source.memory)
    return fail(err,errc::invalid_graph,0,"VCF needs immutable finalized source and fresh independently budgeted output");
  if(options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"VCF supports ordinary reference UA options only");
  if((options.storage!=storage_backend::chain&&options.storage!=storage_backend::cdra)||
     (options.genomes!=genome_mode::shared&&options.genomes!=genome_mode::copied))
    return fail(err,errc::invalid_graph,0,"VCF requires supported storage and genome policies");
  if(!options.workers||options.workers>256)return fail(err,errc::resource_limit,0,"invalid VCF worker count");
  if(source.nodes.size()>options.max_nodes||source.edges.size()>options.max_edges)
    return fail(err,errc::resource_limit,0,"VCF output exceeds explicit graph limits");
  uint64_t end{};
  if((input.size&&!input.data)||!contig.data||!contig.size)
    return fail(err,errc::malformed,input.offset,"VCF and explicit contig views must be valid");
  if(!checked_add(input.offset,input.size,end)||!checked_add(source.nodes.size(),9,end))
    return fail(err,errc::overflow,input.offset,"VCF source offset or column bound overflow");
  for(size_t i=0;i<contig.size;++i)if(contig.data[i]<0x20||contig.data[i]==0x7f)
    return fail(err,errc::malformed,i,"VCF contig contains an ASCII control byte");
  validation_metrics checked{};
  if(source.root>=source.nodes.size()||source.nodes[source.root].kind!=node_kind::ua)
    return fail(err,errc::invalid_graph,0,"VCF source has no valid universal ancestor");
  const auto ua=source.nodes[source.root].genome;genome_difference_cursor root_check{};
  if(!source.genome_storage.begin_difference(ua,ua,root_check,err))return false;
  if(ua.count)return fail(err,errc::unsupported,source.root,"VCF supports an ordinary reference universal ancestor only");
  if(!validate_semantics(source,options,err,&checked))return false;
  if(!checked.tree_fast_path)return fail(err,errc::unsupported,0,"VCF SNP overlay currently requires an explicit TREE");
  for(uint64_t i=0;i<source.reference_sequence.size;++i)
    if(base(source.strings[source.reference_sequence.offset+i])<0)
      return fail(err,errc::unsupported,i,"VCF source reference must contain concrete A/C/G/T only");
  if(!build(source,input,contig,options,output,err,metrics))return false;
  timer finalized{metrics.finalize_ns};return finalize_graph(output,options,err)&&validate_semantics(output,options,err);
}
bool apply_vcf_snps(const graph& source,byte_view input,byte_view contig,const load_options& options,
                    graph& output,error& err) noexcept {
  vcf_metrics metrics{};return apply_vcf_snps(source,input,contig,options,output,err,metrics);
}

}  // namespace ogi_phylo
