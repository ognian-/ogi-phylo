#include <ogi/magic/cstddef.hpp>
#include <ogi_phylo/native_witness.hpp>
#include <ogi/sort.hpp>
#include <ogi/new.hpp>
namespace ogi_phylo {
namespace { constexpr uint64_t none=__UINT64_MAX__;
bool text_valid(const graph& g,text_ref x) noexcept {return x.offset<=g.strings.size()&&x.size<=g.strings.size()-x.offset;}
int compare(const graph& a,text_ref x,const graph& b,text_ref y) noexcept {
  const auto count=x.size<y.size?x.size:y.size;
  for(uint64_t i=0;i<count;++i){const auto u=a.strings[x.offset+i],v=b.strings[y.offset+i];if(u!=v)return u<v?-1:1;}
  return x.size<y.size?-1:x.size>y.size?1:0;
}
text_ref primary(const graph& g,const node& n) noexcept {
  if(n.compat_sample_present&&n.compat_sample.size)return n.compat_sample;
  return n.sample_count&&n.samples_begin<g.samples.size()?g.samples[n.samples_begin]:text_ref{};
}
} // namespace
bool native_tree_records(const graph& g,uint64_t& total,uint64_t& ua,error& err) noexcept {
  total=ua=0;
  for(const auto& edge:g.edges)if(!checked_add(total,edge.mutation_count,total)||
      (edge.parent==g.root&&!checked_add(ua,edge.mutation_count,ua)))return fail(err,errc::overflow,0,"record total overflows");
  return true;
}
bool check_native_observations(const graph& a,const graph& b,memory_budget& scratch,error& err) noexcept {
  if(!text_valid(a,a.reference_sequence)||!text_valid(b,b.reference_sequence)||compare(a,a.reference_sequence,b,b.reference_sequence)||
     !text_valid(a,a.reference_id)||!text_valid(b,b.reference_id)||compare(a,a.reference_id,b,b.reference_id))
    return fail(err,errc::invalid_graph,0,"reference identity/sequence changed");
  buffer<uint64_t> x{scratch,true},y{scratch,true};
  const auto collect=[&](const graph& g,buffer<uint64_t>& ids) noexcept {
    for(uint64_t i=0;i<g.nodes.size();++i)if(g.nodes[i].kind==node_kind::leaf){const auto name=primary(g,g.nodes[i]);
      if(!name.size||!text_valid(g,name))return fail(err,errc::invalid_graph,i,"leaf primary identity absent");
      if(!ids.push(i,err))return false;}
    ogi::heap_sort_in_place(ids.begin(),ids.end(),[&](uint64_t p,uint64_t q){return compare(g,primary(g,g.nodes[p]),g,primary(g,g.nodes[q]))<0;});
    for(size_t i=1;i<ids.size();++i)if(!compare(g,primary(g,g.nodes[ids[i-1]]),g,primary(g,g.nodes[ids[i]])))
      return fail(err,errc::unsupported,i,"duplicate leaf primary identity");
    return true;
  };
  if(!collect(a,x)||!collect(b,y))return false;
  if(x.size()!=y.size())return fail(err,errc::invalid_graph,0,"leaf universe changed");
  for(size_t i=0;i<x.size();++i){const auto& p=a.nodes[x[i]];const auto& q=b.nodes[y[i]];int order{};
    if(compare(a,primary(a,p),b,primary(b,q))||!a.genome_storage.compare(p.genome,b.genome_storage,q.genome,order,err)||order)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"named original leaf genome changed");}
  return true;
}
namespace { struct node_pair {uint64_t raw{},fresh{};}; }
bool compose_native_witness_map(const graph& raw,const graph& fresh,const buffer<uint64_t>& raw_to_chart,
    memory_budget& memory,buffer<uint64_t>& fresh_to_raw,buffer<uint64_t>& fresh_to_chart,uint64_t map_work_cap,uint64_t& paid,error& err) noexcept {
  if(!map_work_cap||map_work_cap==none||&fresh_to_raw==&fresh_to_chart||&raw_to_chart==&fresh_to_raw||&raw_to_chart==&fresh_to_chart)
    return fail(err,errc::invalid_graph,0,"node-map proof requires finite cap and distinct buffers");
  paid=0;
  const auto spend=[&](uint64_t amount=1) noexcept {
    if(amount>map_work_cap-paid)return fail(err,errc::resource_limit,paid,"explicit node-map proof WORK exhausted");
    paid+=amount;return true;
  };
  if(!raw.finalized||!fresh.finalized||raw.nodes.size()!=fresh.nodes.size()||raw.edges.size()!=fresh.edges.size()||
     raw_to_chart.size()!=raw.nodes.size()||raw.root>=raw.nodes.size()||fresh.root>=fresh.nodes.size()||
     raw.nodes[raw.root].outgoing_count!=1||fresh.nodes[fresh.root].outgoing_count!=1)
    return fail(err,errc::invalid_graph,0,"node-map proof requires equal complete ordinary TREE extents");
  buffer<uint64_t> raw_to_fresh{memory,true};buffer<node_pair> queue{memory,true};
  uint64_t initialization{};
  if(!checked_mul(3,raw.nodes.size(),initialization))return fail(err,errc::overflow,0,"node-map initialization work overflows");
  if(!spend(initialization)||!raw_to_fresh.resize(raw.nodes.size(),err)||!fresh_to_raw.resize(fresh.nodes.size(),err)||
     !fresh_to_chart.resize(fresh.nodes.size(),err))return false;
  for(auto& id:raw_to_fresh)id=none;
  for(auto& id:fresh_to_raw)id=none;
  const auto add=[&](uint64_t old_id,uint64_t new_id) noexcept {
    if(!spend())return false;
    if(old_id>=raw.nodes.size()||new_id>=fresh.nodes.size()||raw_to_fresh[size_t(old_id)]!=none||fresh_to_raw[size_t(new_id)]!=none)
      return fail(err,errc::invalid_graph,old_id,"node-map proof is not a TREE bijection");
    raw_to_fresh[size_t(old_id)]=new_id;fresh_to_raw[size_t(new_id)]=old_id;
    fresh_to_chart[size_t(new_id)]=raw_to_chart[size_t(old_id)];return queue.push({old_id,new_id},err);
  };
  if(!add(raw.root,fresh.root))return false;
  for(size_t at=0;at<queue.size();++at){
    if(!spend())return false;
    const auto pair=queue[at];const auto& a=raw.nodes[pair.raw];const auto& b=fresh.nodes[pair.fresh];
    if(a.kind!=b.kind||a.outgoing_count!=b.outgoing_count||a.outgoing_begin>raw.outgoing.size()||a.outgoing_count>raw.outgoing.size()-a.outgoing_begin||
       b.outgoing_begin>fresh.outgoing.size()||b.outgoing_count>fresh.outgoing.size()-b.outgoing_begin)
      return fail(err,errc::invalid_graph,pair.raw,"node-map proof kind/ordered-child extent differs");
    if(a.kind==node_kind::leaf){const auto x=primary(raw,a),y=primary(fresh,b);int order{};uint64_t text_work{};
      if(!text_valid(raw,x)||!text_valid(fresh,y)||!x.size||!checked_add(x.size,y.size,text_work)||!spend(text_work)||compare(raw,x,fresh,y)||
         !raw.genome_storage.compare(a.genome,fresh.genome_storage,b.genome,order,err)||order)
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,pair.raw,"node-map proof named leaf differs");}
    for(uint64_t j=0;j<a.outgoing_count;++j){
      if(!spend())return false;
      const auto ae=raw.outgoing[a.outgoing_begin+j],be=fresh.outgoing[b.outgoing_begin+j];
      if(ae>=raw.edges.size()||be>=fresh.edges.size())return fail(err,errc::invalid_graph,pair.raw,"node-map proof edge is outside TREE");
      const auto& x=raw.edges[ae];const auto& y=fresh.edges[be];uint32_t wx{},wy{};
      ogi::magic::memcpy(&wx,&x.weight,sizeof(wx));ogi::magic::memcpy(&wy,&y.weight,sizeof(wy));
      if(x.parent!=pair.raw||y.parent!=pair.fresh||x.clade!=y.clade||wx!=wy||!add(x.child,y.child))
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,pair.raw,"node-map proof ordered branch differs");
    }
  }
  return queue.size()==raw.nodes.size()||fail(err,errc::invalid_graph,queue.size(),"node-map proof does not cover every node");
}

bool clone_native_graph(const graph& source,graph& output,const load_options& options,error& err) noexcept {
  if(&source==&output||!source.finalized||!source.memory||!options.memory||source.memory==options.memory||
     output.memory||output.finalized||output.nodes.size()||output.edges.size()||options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count||
     source.nodes.size()>options.max_nodes||source.edges.size()>options.max_edges||
     source.root>=source.nodes.size()||source.nodes[source.root].genome.id||source.nodes[source.root].genome.count)
    return fail(err,errc::invalid_graph,0,"native clone requires fresh distinct ordinary reference-UA ownership");
  const graph_plan plan{source.nodes.size(),source.edges.size(),source.mutations.size(),source.alleles.size(),
    source.strings.size(),source.samples.size(),source.annotations.size()};
  if(!output.initialize(plan,options,err))return false;
  uint64_t copied{};
  const auto copy=[&](const auto& in,auto& out) noexcept {
    if(in.size()!=out.size())return fail(err,errc::invalid_graph,0,"native clone table extents differ");
    for(size_t i=0;i<in.size();++i)out[i]=in[i];
    uint64_t bytes{},next{};
    if(!checked_mul(in.size(),sizeof(in[0]),bytes)||!checked_add(copied,bytes,next))
      return fail(err,errc::overflow,0,"native clone copy counter overflows");
    copied=next;return true;
  };
  if(!copy(source.nodes,output.nodes)||!copy(source.edges,output.edges)||!copy(source.mutations,output.mutations)||
     !copy(source.alleles,output.alleles)||!copy(source.strings,output.strings)||!copy(source.samples,output.samples)||
     !copy(source.annotations,output.annotations))return false;
  for(auto& n:output.nodes)n.genome={};
  output.root=source.root;output.reference_id=source.reference_id;output.reference_sequence=source.reference_sequence;
  output.newick=source.newick;output.format=source.format;
  options.memory->note_copy(copied);
  return finalize_graph(output,options,err);
}

namespace {
template<class ID,class Sequence>
bool restore_reference_bytes(graph& unpublished,uint64_t id_size,uint64_t sequence_size,
    ID id,Sequence sequence,memory_budget& query,error& err) noexcept {
  if(!unpublished.finalized||!unpublished.memory||&query==unpublished.memory||
     !text_valid(unpublished,unpublished.reference_id)||!text_valid(unpublished,unpublished.reference_sequence)||
     unpublished.reference_sequence.size!=sequence_size)
    return fail(err,errc::invalid_graph,0,"reference identity restoration requires matching owned sequences and private query");
  for(uint64_t i=0;i<sequence_size;++i)if(unpublished.strings[unpublished.reference_sequence.offset+i]!=sequence(i))
    return fail(err,errc::invalid_graph,0,"reference identity restoration sequence differs");
  bool equal=unpublished.reference_id.size==id_size;
  if(equal)for(uint64_t i=0;i<id_size;++i)if(unpublished.strings[unpublished.reference_id.offset+i]!=id(i)){equal=false;break;}
  if(equal)return true;
  if(unpublished.reference_id.size)return fail(err,errc::invalid_graph,0,"owned snapshot already has a different reference ID");
  const auto old_size=unpublished.strings.size();uint64_t size{};
  if(!checked_add(old_size,id_size,size)||old_size>__SIZE_MAX__||id_size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"restored reference ID string size overflows");
  buffer<uint8_t> prefix{query,true},owned_id{query,true};
  if(!prefix.resize(size_t(old_size),err)||!owned_id.resize(size_t(id_size),err))return false;
  for(uint64_t i=0;i<old_size;++i)prefix[size_t(i)]=unpublished.strings[i];
  for(uint64_t i=0;i<id_size;++i)owned_id[size_t(i)]=id(i);
  query.note_copy(size);
  // Preserve all old offsets, and consume the expected ID before replacing the
  // private table. Admitted failure leaves an unpublished destroy-only graph.
  unpublished.finalized=false;
  using strings_table=table<uint8_t>;
  unpublished.strings.~strings_table();::new(&unpublished.strings) strings_table{};
  if(!unpublished.strings.initialize(size,unpublished.pool,err))return false;
  for(uint64_t i=0;i<old_size;++i)unpublished.strings[i]=prefix[size_t(i)];
  for(uint64_t i=0;i<id_size;++i)unpublished.strings[old_size+i]=owned_id[size_t(i)];
  unpublished.memory->note_copy(size);
  unpublished.reference_id={old_size,id_size};unpublished.plan.strings=size;
  unpublished.metrics.planned_bytes=unpublished.pool.metrics.planned_bytes;
  unpublished.metrics.reserved_bytes=unpublished.pool.metrics.reserved_bytes;
  unpublished.metrics.metadata_bytes=unpublished.pool.metrics.metadata_bytes;
  unpublished.metrics.virtual_bytes=unpublished.pool.metrics.virtual_bytes;
  unpublished.finalized=true;return true;
}
} // namespace
bool restore_native_reference_id(graph& unpublished,const graph& original,memory_budget& query,error& err) noexcept {
  if(&unpublished==&original||!original.finalized||!original.memory||&query==original.memory||unpublished.memory==original.memory||
     !text_valid(original,original.reference_id)||!text_valid(original,original.reference_sequence))
    return fail(err,errc::invalid_graph,0,"reference identity restoration requires distinct owned provenance");
  return restore_reference_bytes(unpublished,original.reference_id.size,original.reference_sequence.size,
    [&](uint64_t i) noexcept {return original.strings[original.reference_id.offset+i];},
    [&](uint64_t i) noexcept {return original.strings[original.reference_sequence.offset+i];},query,err);
}
bool restore_native_reference_id(graph& unpublished,byte_view id,byte_view sequence,memory_budget& query,error& err) noexcept {
  if((id.size&&!id.data)||(sequence.size&&!sequence.data))return fail(err,errc::invalid_graph,0,"reference provenance bytes are missing");
  return restore_reference_bytes(unpublished,id.size,sequence.size,[&](uint64_t i) noexcept {return id.data[i];},
    [&](uint64_t i) noexcept {return sequence.data[i];},query,err);
}

} // namespace ogi_phylo
