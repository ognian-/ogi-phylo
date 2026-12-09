#include <larch3/larch3_workspace.hpp>
#include <larch3/topology_bound.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include "topology_certify_intake.hpp"

namespace matsen::larch3 {
namespace topology_intake {

bool valid_text(const graph& g,text_ref s) noexcept {
  return s.offset<=g.strings.size()&&s.size<=g.strings.size()-s.offset;
}

int reference_base(uint8_t letter) noexcept {
  switch(letter){
    case 'A':case 'a':return 0;
    case 'C':case 'c':return 1;
    case 'G':case 'g':return 2;
    case 'T':case 't':return 3;
    default:return -1;
  }
}

uint8_t reference_mask(const graph& g,size_t site) noexcept {
  return uint8_t(1u<<unsigned(reference_base(g.strings[g.reference_sequence.offset+site])));
}

text_ref leaf_name(const graph& g,uint64_t id) noexcept {
  const auto& n=g.nodes[id];
  return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;
}

bool compare_text(const graph& a,text_ref x,const graph& b,text_ref y,int& order,
    topology_bound_meter& work) noexcept {
  const auto size=x.size<y.size?x.size:y.size;
  for(uint64_t i=0;i<size;++i){
    if(!work.take())return false;
    const auto left=a.strings[x.offset+i],right=b.strings[y.offset+i];
    if(left!=right){order=left<right?-1:1;return true;}
  }
  order=x.size<y.size?-1:x.size>y.size?1:0;
  return work.take();
}

struct leaf_ranking {
  const graph& source;
  topology_bound_meter& work;
};

bool compare_names(void* data,uint64_t a,uint64_t b,int& order) noexcept {
  auto& rank=*static_cast<leaf_ranking*>(data);
  return compare_text(rank.source,leaf_name(rank.source,a),rank.source,leaf_name(rank.source,b),order,rank.work);
}

bool before_name_swap(void* data,ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(data)->take();
}

bool collect_leaves(const graph& g,bool tree,buffer<uint64_t>& leaves,
    topology_bound_meter& work,error& err) noexcept {
  if(!g.finalized||!g.memory||g.nodes.size()<2||g.root>=g.nodes.size()||
     !valid_text(g,g.reference_sequence)||!valid_text(g,g.reference_id)||
     !g.reference_sequence.size||g.reference_sequence.size>__INT32_MAX__||
     g.incoming.size()!=g.edges.size()||g.outgoing.size()!=g.edges.size()||
     g.topological.size()!=g.nodes.size()||g.topological[0]!=g.root)
    return fail(err,errc::invalid_graph,0,"topology bound requires a finalized whole graph with a reference");
  const auto& ua=g.nodes[g.root];
  if(ua.kind!=node_kind::ua||ua.incoming_count||ua.genome.id||ua.genome.count||!ua.outgoing_count)
    return fail(err,errc::unsupported,g.root,"topology bound requires an ordinary reference UA");
  if(tree&&(ua.outgoing_count!=1||g.edges.size()!=g.nodes.size()-1))
    return fail(err,errc::invalid_graph,g.root,"topology bound witness must be one ordinary TREE");
  for(uint64_t i=0;i<g.reference_sequence.size;++i){
    if(!work.take())return false;
    if(reference_base(g.strings[g.reference_sequence.offset+i])<0)
      return fail(err,errc::unsupported,i+1,"topology bound requires a concrete reference");
  }
  for(uint64_t id=0;id<g.nodes.size();++id){
    if(!work.take())return false;
    const auto& n=g.nodes[id];
    if(n.outgoing_begin>g.outgoing.size()||n.outgoing_count>g.outgoing.size()-n.outgoing_begin)
      return fail(err,errc::invalid_graph,id,"topology bound outgoing edge extent is invalid");
    if(tree)for(uint64_t j=0;j<n.outgoing_count;++j){
      if(!work.take())return false;
      const auto edge_id=g.outgoing[n.outgoing_begin+j];
      if(edge_id>=g.edges.size()||g.edges[edge_id].parent!=id||g.edges[edge_id].clade!=j)
        return fail(err,errc::invalid_graph,id,"topology bound witness has alternatives within a child group");
    }
    if(id==g.root)continue;
    if(n.kind!=(n.outgoing_count?node_kind::inner:node_kind::leaf)||
       !n.incoming_count||(tree&&n.incoming_count!=1))
      return fail(err,errc::invalid_graph,id,"topology bound graph has an invalid non-UA node");
    if(n.kind!=node_kind::leaf)continue;
    if(n.outgoing_count||n.sample_count>1||(n.sample_count&&n.samples_begin>=g.samples.size())||
       (!n.sample_count&&!n.compat_sample_present))
      return fail(err,errc::unsupported,id,"topology bound needs singly named uncondensed terminals");
    const auto name=leaf_name(g,id);
    if(!name.size||!valid_text(g,name))
      return fail(err,errc::invalid_graph,id,"topology bound terminal name is invalid");
    if(n.sample_count&&n.compat_sample_present){
      int order{};
      if(!valid_text(g,n.compat_sample))
        return fail(err,errc::invalid_graph,id,"topology bound terminal alias is invalid");
      if(!compare_text(g,name,g,n.compat_sample,order,work))return false;
      if(order)return fail(err,errc::invalid_graph,id,"topology bound terminal aliases disagree");
    }
    if(!leaves.push(id,err))return false;
  }
  if(leaves.empty())return fail(err,errc::invalid_graph,0,"topology bound found no named observations");
  leaf_ranking rank{g,work};
  if(!ogi::controlled_fallible_sort_u64(leaves.data(),leaves.size(),compare_names,&rank,
                                       {&work,before_name_swap,nullptr}))return false;
  for(size_t i=1;i<leaves.size();++i){
    int order{};
    if(!compare_names(&rank,leaves[i-1],leaves[i],order))return false;
    if(!order)return fail(err,errc::unsupported,leaves[i],"topology bound requires unique terminal names");
  }
  return true;
}

// Keep lower-level cursor operations inside WORK by admitting their worst
// remaining cost first and charging actual visits, including shared skips.
bool afford(topology_bound_meter& work,uint64_t maximum) noexcept {
  return work.take(0)&&(maximum<=work.limit-work.used||work.take(maximum));
}

bool genome_visits(topology_bound_meter& work,const genome_work& visits,error& err) noexcept {
  uint64_t count{};
  if(!checked_add(visits.branch_visits,visits.leaf_visits,count)||
     !checked_add(count,visits.shared_subtrees_skipped,count))
    return fail(err,errc::overflow,0,"topology bound genome work overflows");
  if(count>work.limit-work.used)
    return fail(err,errc::invalid_graph,0,"topology bound genome work exceeded its admitted cost");
  work.used+=count;
  return work.take(0);
}

bool advance_genome(const graph& g,genome_cursor& cursor,genome_entry& entry,bool& present,
    topology_bound_meter& work,error& err) noexcept {
  if(!afford(work,33)||!work.take())return false;
  genome_work visits{};
  present=g.genome_storage.next(cursor,entry,&visits);
  return genome_visits(work,visits,err);
}

struct last_write { uint64_t edge_token{}, record{}; };

bool check_routes(const graph& g,memory_budget& memory,topology_bound_meter& work,
    uint64_t* total,uint64_t* ua,error& err) noexcept {
  buffer<last_write> writes{memory,true};
  const auto sites=size_t(g.reference_sequence.size);
  if(!work.take(sites)||!writes.resize(sites,err))return false;
  uint64_t root_edges{};
  for(uint64_t id=0;id<g.edges.size();++id){
    if(!work.take())return false;
    const auto& e=g.edges[id];
    if(e.parent>=g.nodes.size()||e.child>=g.nodes.size()||e.child==g.root||
       e.mutation_begin>g.mutations.size()||e.mutation_count>g.mutations.size()-e.mutation_begin)
      return fail(err,errc::invalid_graph,id,"topology bound edge or mutation extent is invalid");
    if(e.parent==g.root){
      if(e.clade)return fail(err,errc::unsupported,id,"topology bound UA needs one child group");
      ++root_edges;
    }
    const auto parent=g.nodes[e.parent].genome,child=g.nodes[e.child].genome;
    for(uint64_t at=0;at<e.mutation_count;++at){
      if(!work.take())return false;
      const auto record=e.mutation_begin+at;
      const auto& m=g.mutations[record];
      if(m.position<=0||uint64_t(m.position)>sites)
        return fail(err,errc::invalid_graph,record,"topology bound mutation coordinate is outside the reference");
      if(m.allele_count!=1||m.alleles_begin>=g.alleles.size()||
         g.alleles[m.alleles_begin]<0||g.alleles[m.alleles_begin]>3)
        return fail(err,errc::unsupported,record,"topology bound graph intake requires concrete singleton alleles");
      writes[size_t(m.position-1)]={id+1,record};
    }
    for(uint64_t at=0;at<e.mutation_count;++at){
      if(!work.take())return false;
      const auto record=e.mutation_begin+at;
      const auto& m=g.mutations[record];
      if(writes[size_t(m.position-1)].record!=record)continue;
      if(!afford(work,32))return false;
      genome_work visits{};bool present{};int32_t value{};
      if(!g.genome_storage.lookup(child,m.position,present,value,err,&visits)||
         !genome_visits(work,visits,err))return false;
      const auto reference=reference_base(g.strings[g.reference_sequence.offset+uint64_t(m.position-1)]);
      const auto expected=g.alleles[m.alleles_begin];
      if((present?value:reference)!=expected)
        return fail(err,errc::invalid_graph,id,"topology bound found inconsistent genomes across incoming routes");
    }
    uint64_t entries{},maximum{};
    if(!checked_add(parent.count,child.count,entries)||!checked_mul(entries,4,maximum)||
       !checked_add(maximum,2,maximum))
      return fail(err,errc::overflow,id,"topology bound edge proof work overflows");
    if(parent.id==child.id&&parent.count==child.count)maximum=3;
    if(!afford(work,maximum))return false;
    genome_difference_cursor cursor{};
    if(!g.genome_storage.begin_difference(parent,child,cursor,err))return false;
    uint64_t distance{};
    if(parent.id!=child.id||parent.count!=child.count)for(;;){
      if(!work.take())return false;
      genome_work visits{};genome_difference difference{};
      const bool found=g.genome_storage.next_difference(cursor,difference,&visits);
      if(!genome_visits(work,visits,err))return false;
      if(!found)break;
      if(difference.position<=0||uint64_t(difference.position)>sites||
         writes[size_t(difference.position-1)].edge_token!=id+1)
        return fail(err,errc::invalid_graph,id,"topology bound found an unrecorded difference on an incoming route");
      ++distance;
    }
    if(total&&!checked_add(*total,distance,*total))
      return fail(err,errc::overflow,id,"topology bound witness score overflows");
    if(ua&&e.parent==g.root)*ua=distance;
  }
  return root_edges==g.nodes[g.root].outgoing_count||
    fail(err,errc::invalid_graph,g.root,"topology bound UA edge count is inconsistent");
}

bool same_observations(const graph& source,const buffer<uint64_t>& leaves,const graph& witness,
    const buffer<uint64_t>& candidate,topology_bound_meter& work,error& err) noexcept {
  int order{};
  if(!compare_text(source,source.reference_id,witness,witness.reference_id,order,work))return false;
  if(order||leaves.size()!=candidate.size())
    return fail(err,errc::invalid_graph,0,"topology bound witness reference ID or named universe differs");
  if(!compare_text(source,source.reference_sequence,witness,witness.reference_sequence,order,work))return false;
  if(order)return fail(err,errc::invalid_graph,0,"topology bound witness reference sequence differs");
  for(size_t i=0;i<leaves.size();++i){
    if(!compare_text(source,leaf_name(source,leaves[i]),witness,leaf_name(witness,candidate[i]),order,work))return false;
    const auto left=source.nodes[leaves[i]].genome,right=witness.nodes[candidate[i]].genome;
    if(order||left.count!=right.count)
      return fail(err,errc::invalid_graph,i,"topology bound witness named observations differ");
    auto a=source.genome_storage.begin(left),b=witness.genome_storage.begin(right);
    for(uint64_t j=0;j<left.count;++j){
      genome_entry x{},y{};bool have_x{},have_y{};
      if(!advance_genome(source,a,x,have_x,work,err)||!advance_genome(witness,b,y,have_y,work,err))return false;
      if(!have_x||!have_y||x.position!=y.position||x.base!=y.base)
        return fail(err,errc::invalid_graph,i,"topology bound witness original leaf states differ");
    }
  }
  return true;
}

// SHA-256 v1: reference prefix is domain text (NUL included), u64 LE
// reference-ID length + bytes, u64 LE reference length + exact bytes. The
// observation pin covers that prefix, then logical-leaf count and each
// byte-lexicographic named row: u64 LE name length + bytes, u64 LE deviation
// count, and ordered (u64 LE 1-based position, byte A/C/G/T code 0..3).
constexpr char identity_domain[]{"larch3-topology-bound:v1"};

bool census(const graph& g,const buffer<uint64_t>& leaves,buffer<topology_bound_column>& columns,
    uint64_t& entries,memory_budget& memory,topology_bound_meter& work,topology_bound_report& report,
    error& err) noexcept {
  const auto sites=size_t(g.reference_sequence.size);
  uint64_t prefix{},size{};
  if(!checked_add(sizeof(identity_domain)+16,g.reference_id.size,prefix)||
     !checked_add(prefix,sites,prefix)||!checked_add(prefix,8,size))
    return fail(err,errc::overflow,0,"topology bound reference pin extent overflows");
  for(const auto id:leaves){
    if(!work.take())return false;
    const auto count=g.nodes[id].genome.count;
    uint64_t bytes{};
    if(!checked_add(entries,count,entries)||!checked_mul(count,9,bytes)||
       !checked_add(bytes,16,bytes)||!checked_add(bytes,leaf_name(g,id).size,bytes)||!checked_add(size,bytes,size))
      return fail(err,errc::overflow,id,"topology bound observation pin extent overflows");
  }
  if(size>__SIZE_MAX__||size>__UINT64_MAX__/8)
    return fail(err,errc::overflow,0,"topology bound observation pin extent is unrepresentable");
  uint64_t planned{};
  if(!checked_add(size,sites,planned))
    return fail(err,errc::overflow,0,"topology bound census admission work overflows");
  buffer<uint8_t> bytes{memory,true};
  if(!work.take(planned)||!columns.resize(sites,err)||!bytes.resize(size_t(size),err))return false;
  size_t offset{};
  const auto write_integer=[&](uint64_t value) noexcept {
    for(unsigned i=0;i<8;++i){bytes[offset++]=uint8_t(value);value>>=8;}
  };
  const auto write_text=[&](text_ref text) noexcept {
    write_integer(text.size);
    for(uint64_t i=0;i<text.size;++i)bytes[offset++]=g.strings[text.offset+i];
  };
  for(const char byte:identity_domain)bytes[offset++]=uint8_t(byte);
  write_text(g.reference_id);write_text(g.reference_sequence);
  if(offset!=prefix)return fail(err,errc::invalid_graph,offset,"topology bound reference pin extent changed");
  write_integer(leaves.size());
  for(size_t i=0;i<sites;++i)columns[i].reference_mask=reference_mask(g,i);
  for(const auto id:leaves){
    const auto genome=g.nodes[id].genome;
    write_text(leaf_name(g,id));write_integer(genome.count);
    auto cursor=g.genome_storage.begin(genome);
    for(uint64_t j=0;j<genome.count;++j){
      genome_entry entry{};bool present{};
      if(!advance_genome(g,cursor,entry,present,work,err))return false;
      if(!present||entry.position<=0||uint64_t(entry.position)>sites||entry.base<0||entry.base>3)
        return fail(err,errc::invalid_graph,id,"topology bound sparse leaf row is invalid");
      const auto index=size_t(entry.position-1);
      const auto mask=uint8_t(1u<<unsigned(entry.base));
      if(mask==reference_mask(g,index))
        return fail(err,errc::invalid_graph,id,"topology bound sparse leaf row repeats the reference");
      columns[index].reference_mask|=mask;++columns[index].size;
      write_integer(uint64_t(entry.position));bytes[offset++]=uint8_t(entry.base);
    }
  }
  if(offset!=size)return fail(err,errc::invalid_graph,offset,"topology bound observation pin extent changed");
  if(!checked_add(size,prefix,planned)||!checked_add(planned,sites,planned))
    return fail(err,errc::overflow,0,"topology bound pin and floor work overflows");
  if(!work.take(planned))return false;
  uint64_t floor{},active{};
  for(size_t i=0;i<sites;++i){
    auto& column=columns[i];
    const auto states=unsigned(__builtin_popcount(unsigned(column.reference_mask)));
    if(states>1)++active;
    if(!checked_add(floor,states-1,floor))
      return fail(err,errc::overflow,i+1,"topology bound distinct-state floor overflows");
    column.reference_mask=reference_mask(g,i);
  }
  if(!ogi::sha256({bytes.data(),size_t(prefix)},report.reference_sha256)||
     !ogi::sha256({bytes.data(),bytes.size()},report.observations_sha256))
    return fail(err,errc::overflow,0,"topology bound observation pin failed");
  report.leaves=leaves.size();report.sites=sites;report.active_sites=active;
  report.state_words=report.leaves/64+1;  // Includes the UA at rank leaves.
  uint64_t groups{},cells{};
  if(!checked_add(floor,active,groups)||!checked_mul(groups,report.state_words,cells)||
     !checked_mul(cells,sizeof(uint64_t),report.state_set_bytes))
    report.state_set_bytes=__UINT64_MAX__;
  report.identity_available=true;report.distinct_floor=floor;
  report.lower_bound=floor;report.lower_available=true;
  return true;
}

bool gather_columns(const graph& g,const buffer<uint64_t>& leaves,buffer<topology_bound_column>& columns,
    uint64_t entries,memory_budget& memory,buffer<topology_bound_deviation>& values,
    topology_bound_meter& work,error& err) noexcept {
  if(entries>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"topology bound sparse column extent overflows");
  buffer<size_t> positions{memory,true};
  if(!work.take(entries)||!work.take(columns.size())||
     !values.resize(size_t(entries),err)||!positions.resize(columns.size(),err))return false;
  size_t offset{};
  for(auto& column:columns){
    if(!work.take())return false;
    if(column.size>values.size()-offset)
      return fail(err,errc::invalid_graph,offset,"topology bound sparse column extent changed");
    column.deviations=column.size?values.data()+offset:nullptr;
    offset+=column.size;
  }
  if(offset!=values.size())
    return fail(err,errc::invalid_graph,offset,"topology bound sparse observation extent changed");
  for(size_t rank=0;rank<leaves.size();++rank){
    const auto genome=g.nodes[leaves[rank]].genome;
    auto cursor=g.genome_storage.begin(genome);
    for(uint64_t j=0;j<genome.count;++j){
      genome_entry entry{};bool present{};
      if(!advance_genome(g,cursor,entry,present,work,err))return false;
      if(!present||entry.position<=0||size_t(entry.position)>columns.size()||entry.base<0||entry.base>3)
        return fail(err,errc::invalid_graph,rank,"topology bound sparse observation changed during scatter");
      const auto site=size_t(entry.position-1);
      const auto& column=columns[site];auto& position=positions[site];
      if(position>=column.size)
        return fail(err,errc::invalid_graph,rank,"topology bound sparse column scatter exceeded its allocation");
      const auto start=size_t(column.deviations-values.data());
      values[start+position++]={rank,uint8_t(1u<<unsigned(entry.base))};
    }
  }
  for(size_t site=0;site<columns.size();++site){
    if(!work.take())return false;
    if(positions[site]!=columns[site].size)
      return fail(err,errc::invalid_graph,site+1,"topology bound sparse column scatter was incomplete");
  }
  return true;
}

} // namespace topology_intake

bool workspace::topology_bound(object_handle source,object_handle witness,memory_budget& memory,
    topology_bound_meter& work,topology_bound_certificate& certificate,topology_bound_report& report,
    error& err) noexcept {
  using namespace topology_intake;
  report={};err={};
  report.work_limit=work.limit;report.bytes_limit=memory.limit();
  const auto finish=[&](bool okay) noexcept {
    if(!okay&&err.code==errc::resource_limit&&work.stop==topology_bound_stop::none)
      work.stop=topology_bound_stop::memory_limit;
    report.work=work.used;report.peak_bytes=memory.peak();
    if(work.stop!=topology_bound_stop::none)report.stop=work.stop;
    if(!okay&&work.stop!=topology_bound_stop::none&&(err.code==errc::none||err.code==errc::resource_limit)){
      err={};return true;
    }
    if(!okay){report.lower_available=false;report.globally_optimal=false;}
    return okay;
  };
  if(!memory.limit()||memory.limit()==__UINT64_MAX__||memory.current()||!work.limit||
     work.limit==__UINT64_MAX__||work.used||work.stop!=topology_bound_stop::none||
     !certificate.pairs.empty()||!certificate.groups.empty())
    return finish(fail(err,errc::invalid_graph,0,"topology bound requires unused finite WORK, BYTES and certificate"));
  if(work.cancellation.stop_possible()&&options_.cancellation.stop_possible()&&work.cancellation!=options_.cancellation)
    return finish(fail(err,errc::invalid_graph,0,"topology bound and workspace must share a cancellation token"));
  if(!work.cancellation.stop_possible())work.cancellation=options_.cancellation;
  const auto* graph=graph_view(source,err);if(!graph)return finish(false);
  if(!witness.owner&&(witness.slot!=__UINT32_MAX__||witness.generation))
    return finish(fail(err,errc::invalid_graph,0,"invalid optional topology bound witness handle"));
  const auto* tree=witness.owner?graph_view(witness,err):nullptr;
  if(witness.owner&&!tree)return finish(false);
  if(objects_[source.slot].kind==object_kind::anchored_fragment||
     (tree&&objects_[witness.slot].kind==object_kind::anchored_fragment))
    return finish(fail(err,errc::unsupported,0,"topology bound needs a complete Source and optional whole witness"));
  if(!admission(memory.limit(),false,err))return finish(false);
  buffer<uint64_t> leaves{memory,true};
  buffer<topology_bound_column> columns{memory,true};
  uint64_t entries{};
  if(!collect_leaves(*graph,false,leaves,work,err)||!check_routes(*graph,memory,work,nullptr,nullptr,err)||
     !census(*graph,leaves,columns,entries,memory,work,report,err))return finish(false);
  if(tree){
    report.phase=topology_bound_phase::witness;
    buffer<uint64_t> named{memory,true};uint64_t total{},ua{};
    if(!collect_leaves(*tree,true,named,work,err)||!same_observations(*graph,leaves,*tree,named,work,err)||
       !check_routes(*tree,memory,work,&total,&ua,err))return finish(false);
    if(total<report.lower_bound)
      return finish(fail(err,errc::invalid_graph,total,"topology bound exceeds the verified witness score"));
    report.upper_bound=total;report.actual_ua=ua;report.upper_available=true;
    if(total==report.lower_bound){
      report.globally_optimal=true;report.phase=topology_bound_phase::complete;
      work.stop=topology_bound_stop::optimum;return finish(true);
    }
  }
  report.phase=topology_bound_phase::floor;
  buffer<topology_bound_deviation> deviations{memory,true};
  if(!gather_columns(*graph,leaves,columns,entries,memory,deviations,work,err))return finish(false);
  leaves=buffer<uint64_t>{memory,true};
  const auto sealed=report;
  const bool okay=prove_topology_bound({columns.data(),columns.size(),report.leaves},memory,work,certificate,report,err);
  if(okay&&!report.lower_available){
    // The typed engine must validate its inputs independently. A cap during
    // that pass leaves the fully checked graph census and its floor intact.
    report.leaves=sealed.leaves;report.sites=sealed.sites;report.active_sites=sealed.active_sites;
    report.state_words=sealed.state_words;report.state_set_bytes=sealed.state_set_bytes;
    report.identity_available=sealed.identity_available;
    report.observations_sha256=sealed.observations_sha256;report.reference_sha256=sealed.reference_sha256;
    report.lower_available=true;report.lower_bound=report.distinct_floor=sealed.distinct_floor;
    report.upper_available=sealed.upper_available;report.upper_bound=sealed.upper_bound;
    report.actual_ua=sealed.actual_ua;
  }
  return finish(okay);
}

} // namespace matsen::larch3
