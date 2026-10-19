// Independent source embedding, parent-only SPR replay and four-state Sankoff.
// Deliberately includes no anchored.hpp, fitch.hpp or production SPR kernel.
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t absent=__UINT64_MAX__;
bool number(const char* s,uint64_t& v){if(!s||!*s)return false;v=0;for(;*s;++s){if(*s<'0'||*s>'9'||v>(absent-uint64_t(*s-'0'))/10)return false;v=v*10+uint64_t(*s-'0');}return true;}
int32_t reference(uint8_t c){switch(c){case'A':case'a':return 0;case'C':case'c':return 1;case'G':case'g':return 2;case'T':case't':return 3;default:return 0;}}
bool same_text(const graph& a,text_ref x,const graph& b,text_ref y){if(x.size!=y.size)return false;for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;return true;}
bool same_genome(const graph& a,uint64_t x,const graph& b,uint64_t y){
  if(a.nodes[x].genome.count!=b.nodes[y].genome.count)return false;
  auto ac=a.genome_storage.begin(a.nodes[x].genome),bc=b.genome_storage.begin(b.nodes[y].genome);genome_entry ae{},be{};
  for(;;){const bool av=a.genome_storage.next(ac,ae),bv=b.genome_storage.next(bc,be);if(av!=bv)return false;if(!av)return true;if(ae.position!=be.position||ae.base!=be.base)return false;}}
bool base(const graph& g,uint64_t n,int32_t p,int32_t& out,error& err){bool present{};if(!g.genome_storage.lookup(g.nodes[n].genome,p,present,out,err))return false;
  if(!present)out=reference(g.strings[g.reference_sequence.offset+uint64_t(p-1)]);return true;}
bool same_weight(float a,float b){uint32_t x{},y{};memcpy(&x,&a,4);memcpy(&y,&b,4);return x==y;}
text_ref primary(const graph& g,const node& n){return n.compat_sample_present?n.compat_sample:n.sample_count?g.samples[n.samples_begin]:text_ref{};}
bool same_reference(const graph& a,const graph& b){return same_text(a,a.reference_sequence,b,b.reference_sequence)&&same_text(a,a.reference_id,b,b.reference_id);}
bool load(const char* path,const load_options& o,graph& g,memory_budget& memory,error& err){input_source bytes{};return bytes.open(path,{},memory,err)&&load_native(bytes.view(),o,g,err)&&finalize_graph(g,o,err)&&validate_semantics(g,o,err);}
struct map_reader{byte_view bytes{};size_t at{8};bool u64(uint64_t& value,error& err){if(at>bytes.size||bytes.size-at<8)return fail(err,errc::malformed,at,"truncated anchor map");value=0;for(unsigned i=0;i<8;++i)value|=uint64_t(bytes.data[at++])<<(8*i);return true;}};
struct mapping {
  uint64_t id{},generation{},sn{},se{},anchor{},parent{},edge{},begin{},end{},n{},e{};
  buffer<uint64_t> nodes,edges;
  explicit mapping(memory_budget& m):nodes{m,true},edges{m,true}{}
  bool read(byte_view bytes,error& err){if(bytes.size<96||memcmp(bytes.data,"OGIAMAP1",8))return fail(err,errc::malformed,0,"unknown anchor map");map_reader r{bytes};
    uint64_t* fields[]{&id,&generation,&sn,&se,&anchor,&parent,&edge,&begin,&end,&n,&e};for(auto f:fields)if(!r.u64(*f,err))return false;
    uint64_t records{},payload{},length{};if(!checked_add(n,e,records)||!checked_mul(records,8,payload)||!checked_add(96,payload,length)||length!=bytes.size||n<2||e!=n-1||n>__SIZE_MAX__||e>__SIZE_MAX__)
      return fail(err,errc::malformed,0,"anchor map span/dimensions differ");
    if(!nodes.resize(size_t(n),err)||!edges.resize(size_t(e),err))return false;
    for(auto& v:nodes)if(!r.u64(v,err))return false;for(auto& v:edges)if(!r.u64(v,err))return false;return true;}
};
bool embedding(const graph& source,const graph& fragment,const mapping& m,memory_budget& memory,error& err){
  const auto n=source.nodes.size();if(m.sn!=n||m.se!=source.edges.size()||m.anchor>=n||m.anchor==source.root||m.parent>=n||m.edge>=source.edges.size()||m.n!=fragment.nodes.size()||m.e!=fragment.edges.size()||fragment.root!=0||!same_reference(source,fragment))
    return fail(err,errc::invalid_graph,0,"anchor source/reference/map dimensions differ");
  if(source.edges[m.edge].parent!=m.parent||source.edges[m.edge].child!=m.anchor||source.nodes[m.anchor].incoming_count!=1||source.incoming[source.nodes[m.anchor].incoming_begin]!=m.edge)
    return fail(err,errc::invalid_graph,m.anchor,"anchor attachment differs");
  buffer<uint64_t> stack{memory,true},preorder{memory,true},reverse{memory,true};
  if(!stack.resize(size_t(n),err)||!preorder.resize(size_t(n),err)||!reverse.resize(size_t(n),err))return false;
  for(auto& v:reverse)v=absent;uint64_t pending=1,count{};stack[0]=source.root;
  while(pending){const auto node=stack[size_t(--pending)];if(node>=n||reverse[size_t(node)]!=absent)return fail(err,errc::invalid_graph,node,"source is not a tree");
    reverse[size_t(node)]=count;preorder[size_t(count++)]=node;const auto& record=source.nodes[node];
    for(uint64_t j=record.outgoing_count;j-- >0;){if(pending>=n)return fail(err,errc::invalid_graph,node,"source DFS overflow");stack[size_t(pending++)]=source.edges[source.outgoing[record.outgoing_begin+j]].child;}}
  if(count!=n||m.begin!=reverse[size_t(m.anchor)]||m.end<m.begin||m.end>n||m.end-m.begin!=m.n-1||m.nodes[0]!=m.parent||!same_genome(source,m.parent,fragment,0))
    return fail(err,errc::invalid_graph,m.anchor,"anchor boundary/DFS interval differs");
  // Independently determine the closure, rather than trusting an interval end.
  pending=1;count=0;stack[0]=m.anchor;
  while(pending){const auto node=stack[size_t(--pending)];if(count>=m.n-1||preorder[size_t(m.begin+count)]!=node||m.nodes[size_t(count+1)]!=node)
      return fail(err,errc::invalid_graph,node,"anchor descendant closure/map differs");++count;const auto& v=source.nodes[node];
    for(uint64_t j=v.outgoing_count;j-- >0;)stack[size_t(pending++)]=source.edges[source.outgoing[v.outgoing_begin+j]].child;}
  if(count!=m.n-1||fragment.nodes[0].kind!=node_kind::ua||fragment.nodes[0].outgoing_count!=1)return fail(err,errc::invalid_graph,0,"fragment closure/root differs");
  for(uint64_t i=1;i<m.n;++i){const auto original=m.nodes[size_t(i)];const auto& a=source.nodes[original];const auto& b=fragment.nodes[i];
    if(a.kind!=b.kind||b.source_id!=int64_t(i)||!same_genome(source,original,fragment,i)||(a.kind==node_kind::leaf&&!same_text(source,primary(source,a),fragment,primary(fragment,b))))
      return fail(err,errc::invalid_graph,i,"fragment genome/kind/sample differs");
    const auto expected=source.incoming[a.incoming_begin];if(m.edges[size_t(i-1)]!=expected)return fail(err,errc::invalid_graph,i,"fragment source edge map differs");
    const auto& x=source.edges[expected];const auto& y=fragment.edges[i-1];
    if(y.child!=i||y.parent>=m.n||m.nodes[size_t(y.parent)]!=x.parent||y.clade!=(i==1?0:x.clade)||!same_weight(x.weight,y.weight)||x.mutation_count!=y.mutation_count)
      return fail(err,errc::invalid_graph,i,"fragment endpoint/clade/weight differs");
    for(uint64_t j=0;j<x.mutation_count;++j){const auto& u=source.mutations[x.mutation_begin+j];const auto& v=fragment.mutations[y.mutation_begin+j];
      if(u.position!=v.position||u.parent!=v.parent||u.allele_count!=v.allele_count||!same_text(source,u.chromosome,fragment,v.chromosome))return fail(err,errc::invalid_graph,i,"fragment mutation payload differs");
      for(uint64_t k=0;k<u.allele_count;++k)if(source.alleles[u.alleles_begin+k]!=fragment.alleles[v.alleles_begin+k])return fail(err,errc::invalid_graph,i,"fragment allele order differs");}}
  return true;
}
bool endpoint_score(const graph& g,uint64_t& score,error& err){score=0;for(uint64_t i=0;i<g.edges.size();++i){const auto& e=g.edges[i];genome_difference_cursor c{};genome_difference d{};
    if(!g.genome_storage.begin_difference(g.nodes[e.parent].genome,g.nodes[e.child].genome,c,err))return false;while(g.genome_storage.next_difference(c,d))++score;}return true;}
bool canonical_edges(const graph& g,error& err){
  uint64_t total{};for(uint64_t i=0;i<g.edges.size();++i){const auto& e=g.edges[i];genome_difference_cursor c{};genome_difference d{};uint64_t at{};
    if(!g.genome_storage.begin_difference(g.nodes[e.parent].genome,g.nodes[e.child].genome,c,err))return false;
    while(g.genome_storage.next_difference(c,d)){if(at>=e.mutation_count)return fail(err,errc::invalid_graph,i,"SPR missing endpoint mutation");const auto& m=g.mutations[e.mutation_begin+at++];
      const auto ref=reference(g.strings[g.reference_sequence.offset+uint64_t(d.position-1)]);const auto a=d.left_present?d.left_base:ref,b=d.right_present?d.right_base:ref;
      if(m.position!=d.position||m.parent!=a||m.allele_count!=1||g.alleles[m.alleles_begin]!=b||m.chromosome.size)return fail(err,errc::invalid_graph,i,"SPR canonical endpoint mutation differs");}
    if(at!=e.mutation_count)return fail(err,errc::invalid_graph,i,"SPR extra endpoint mutation");total+=at;}
  return (g.mutations.size()==total&&g.alleles.size()==total)||fail(err,errc::invalid_graph,0,"SPR endpoint mutation totals differ");
}
struct result{uint64_t score{},ua{},sites{},leaves{},entries{};};
bool sankoff(const graph& source,const graph& candidate,memory_budget& memory,result& out,error& err){
  const auto n=source.nodes.size(),e=source.edges.size();if(n!=candidate.nodes.size()||e!=candidate.edges.size()||source.root!=candidate.root||!same_reference(source,candidate)||!same_genome(source,source.root,candidate,candidate.root))
    return fail(err,errc::invalid_graph,0,"anchored Fitch dimensions/reference/boundary differ");
  for(uint64_t i=0;i<n;++i){const auto& a=source.nodes[i];const auto& b=candidate.nodes[i];if(a.kind!=b.kind||(a.kind==node_kind::leaf&&!same_text(source,primary(source,a),candidate,primary(candidate,b))))
      return fail(err,errc::invalid_graph,i,"anchored Fitch leaf/kind differs");if(a.kind==node_kind::leaf)++out.leaves;}
  for(uint64_t i=0;i<e;++i){const auto& a=source.edges[i];const auto& b=candidate.edges[i];if(a.parent!=b.parent||a.child!=b.child||a.clade!=b.clade||!same_weight(a.weight,b.weight))return fail(err,errc::invalid_graph,i,"anchored Fitch topology/weight differs");}
  buffer<uint8_t> bitmap{memory,true},masks{memory,true},assigned{memory,true};buffer<uint64_t> costs{memory,true},entries{memory,true},cursor{memory,true};
  uint64_t cells{};if(!checked_mul(n,4,cells)||cells>__SIZE_MAX__||source.reference_sequence.size>__SIZE_MAX__)return fail(err,errc::overflow,0,"oracle workspace overflow");
  if(!bitmap.resize(size_t(source.reference_sequence.size),err)||!masks.resize(size_t(n),err)||!assigned.resize(size_t(n),err)||!costs.resize(size_t(cells),err)||!entries.resize(size_t(n),err)||!cursor.resize(size_t(e),err))return false;
  for(auto& b:bitmap)b=0;for(auto& v:entries)v=0;for(auto& v:cursor)v=0;
  for(uint64_t i=0;i<source.mutations.size();++i){const auto p=source.mutations[i].position;if(p<1||uint64_t(p)>bitmap.size())return fail(err,errc::invalid_graph,i,"invalid oracle source site");bitmap[size_t(p-1)]=1;}
  auto boundary=source.genome_storage.begin(source.nodes[source.root].genome);genome_entry entry{};
  while(source.genome_storage.next(boundary,entry)){if(entry.position<1||uint64_t(entry.position)>bitmap.size())return fail(err,errc::invalid_graph,0,"invalid boundary site");bitmap[size_t(entry.position-1)]=1;}
  constexpr uint64_t infinity=absent/8;
  for(uint64_t site=0;site<bitmap.size();++site)if(bitmap[size_t(site)]){++out.sites;const auto p=int32_t(site+1),ref=reference(source.strings[source.reference_sequence.offset+site]);
    for(uint64_t j=n;j-- >0;){const auto id=source.topological[j];const auto& node=source.nodes[id];uint64_t minimum=infinity;uint8_t mask{};int32_t leaf{};
      if(node.kind==node_kind::leaf&&!base(source,id,p,leaf,err))return false;
      for(int32_t b=0;b<4;++b){uint64_t c{};if(node.kind==node_kind::leaf)c=leaf==b?0:infinity;
        else for(uint64_t k=0;k<node.outgoing_count;++k){const auto child=source.edges[source.outgoing[node.outgoing_begin+k]].child;uint64_t best=infinity;
          for(int32_t d=0;d<4;++d){const auto v=costs[size_t(child*4+uint64_t(d))]+uint64_t(b!=d);if(v<best)best=v;}c+=best;}
        costs[size_t(id*4+uint64_t(b))]=c;if(c<minimum){minimum=c;mask=uint8_t(1u<<b);}else if(c==minimum)mask|=uint8_t(1u<<b);}
      masks[size_t(id)]=mask;}
    int32_t root{};if(!base(source,source.root,p,root,err))return false;const auto optimum=costs[size_t(source.root*4+uint64_t(root))];uint64_t actual_score{};
    for(uint64_t j=0;j<n;++j){const auto id=source.topological[j];int32_t b=root;if(id!=source.root){b=assigned[size_t(source.edges[source.incoming[source.nodes[id].incoming_begin]].parent)];
        if(!(masks[size_t(id)]&(1u<<b))){b=0;while(!(masks[size_t(id)]&(1u<<b)))++b;}}
      assigned[size_t(id)]=uint8_t(b);int32_t actual{};if(!base(candidate,id,p,actual,err))return false;if(actual!=b)return fail(err,errc::invalid_graph,id,"anchored deterministic state differs");if(b!=ref)++entries[size_t(id)];}
    for(uint64_t i=0;i<e;++i){const auto& edge=candidate.edges[i];const auto a=assigned[size_t(edge.parent)],b=assigned[size_t(edge.child)];if(a==b)continue;++actual_score;if(edge.parent==candidate.root)++out.ua;
      auto& at=cursor[size_t(i)];if(at>=edge.mutation_count)return fail(err,errc::invalid_graph,i,"missing anchored canonical mutation");const auto& mutation=candidate.mutations[edge.mutation_begin+at++];
      if(mutation.position!=p||mutation.parent!=a||mutation.allele_count!=1||candidate.alleles[mutation.alleles_begin]!=b||mutation.chromosome.size)return fail(err,errc::invalid_graph,i,"anchored canonical mutation differs");}
    if(actual_score!=optimum)return fail(err,errc::invalid_graph,site,"anchored fixed-parent assignment is not optimal");out.score+=optimum;}
  for(uint64_t i=0;i<n;++i){if(entries[size_t(i)]!=candidate.nodes[i].genome.count)return fail(err,errc::invalid_graph,i,"anchored extra genome site");out.entries+=entries[size_t(i)];}
  for(uint64_t i=0;i<e;++i)if(cursor[size_t(i)]!=candidate.edges[i].mutation_count)return fail(err,errc::invalid_graph,i,"anchored extra mutation");
  if(candidate.mutations.size()!=out.score||candidate.alleles.size()!=out.score)return fail(err,errc::invalid_graph,0,"anchored mutation total differs");return true;
}
struct move_record{uint64_t step{},src{},dst{},parent{},dp{},new_parent{},bridge{},suppressed{};};
bool read_move(const char* path,move_record& out,error& err){FILE* f=fopen(path,"r");if(!f)return fail(err,errc::io,0,"cannot open anchored SPR log");char header[256]{},line[512]{};
  const bool lines=fgets(header,sizeof(header),f)&&fgets(line,sizeof(line),f);char extra[2]{};const bool trailing=fgets(extra,sizeof(extra),f);fclose(f);
  if(!lines||strcmp(header,"step\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n")||trailing)return fail(err,errc::malformed,0,"invalid anchored SPR log");
  unsigned long long v[9]{};char tail{};if(sscanf(line,"%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu %c",&v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&v[6],&v[7],&tail)!=8)return fail(err,errc::malformed,0,"invalid anchored SPR row");
  out={uint64_t(v[0]),uint64_t(v[1]),uint64_t(v[2]),uint64_t(v[3]),uint64_t(v[4]),uint64_t(v[5]),uint64_t(v[6]),uint64_t(v[7])};return true;}
bool replay(const graph& source,const graph& snapshot,const move_record& m,memory_budget& memory,error& err){
  const auto n=source.nodes.size();if(m.step!=1||m.src>=n||m.dst>=n||m.src==source.root||m.dst==source.root||m.src==m.dst||m.new_parent!=n||!same_reference(source,snapshot))return fail(err,errc::invalid_graph,0,"invalid anchored SPR pair");
  buffer<uint64_t> parent{memory,true},remap{memory,true};buffer<uint8_t> active{memory,true};if(!parent.resize(size_t(n+1),err)||!remap.resize(size_t(n+1),err)||!active.resize(size_t(n+1),err))return false;
  for(uint64_t i=0;i<n;++i){active[size_t(i)]=1;parent[size_t(i)]=i==source.root?absent:source.edges[source.incoming[source.nodes[i].incoming_begin]].parent;}
  const auto old=parent[size_t(m.src)],dp=parent[size_t(m.dst)];if(old==source.root||old!=m.parent||dp!=m.dp||m.suppressed!=uint64_t(source.nodes[old].outgoing_count==2))return fail(err,errc::invalid_graph,0,"anchored SPR old parent/suppression differs");
  if(m.suppressed&&(m.dst==old||dp==old))return fail(err,errc::invalid_graph,m.dst,"anchored SPR invalid sibling destination");
  for(auto id=m.dst;id!=source.root;id=parent[size_t(id)])if(id==m.src)return fail(err,errc::invalid_graph,id,"anchored SPR destination inside prune");
  if(m.suppressed){uint64_t sibling=absent;for(uint64_t k=0;k<source.nodes[old].outgoing_count;++k){const auto child=source.edges[source.outgoing[source.nodes[old].outgoing_begin+k]].child;if(child!=m.src)sibling=child;}
    if(sibling!=m.bridge)return fail(err,errc::invalid_graph,0,"anchored SPR bridge differs");parent[size_t(sibling)]=parent[size_t(old)];active[size_t(old)]=0;}
  active[size_t(n)]=1;parent[size_t(n)]=dp;parent[size_t(m.src)]=parent[size_t(m.dst)]=n;uint64_t count{};
  for(uint64_t i=0;i<=n;++i)remap[size_t(i)]=active[size_t(i)]?count++:absent;
  if(snapshot.nodes.size()!=count||snapshot.edges.size()!=count-1||snapshot.root!=remap[size_t(source.root)])return fail(err,errc::invalid_graph,0,"anchored SPR snapshot dimensions differ");
  for(uint64_t i=0;i<=n;++i)if(active[size_t(i)]){const auto local=remap[size_t(i)],original=i<n?i:dp;const auto& v=snapshot.nodes[local];
    if(!same_genome(source,original,snapshot,local)||(i<n&&(source.nodes[i].kind!=v.kind||(v.kind==node_kind::leaf&&!same_text(source,primary(source,source.nodes[i]),snapshot,primary(snapshot,v)))))||(i==n&&v.kind!=node_kind::inner))
      return fail(err,errc::invalid_graph,i,"anchored SPR inherited genome/sample differs");
    if(i!=source.root){if(v.incoming_count!=1)return fail(err,errc::invalid_graph,i,"anchored SPR degree differs");const auto& edge=snapshot.edges[snapshot.incoming[v.incoming_begin]];
      const float weight=i==n||i==m.src||i==m.dst||(m.suppressed&&i==m.bridge)?1.0f:source.edges[source.incoming[source.nodes[i].incoming_begin]].weight;
      if(edge.parent!=remap[size_t(parent[size_t(i)])]||!same_weight(edge.weight,weight))return fail(err,errc::invalid_graph,i,"anchored SPR parent/weight differs");}
    for(uint64_t k=0;k<v.outgoing_count;++k)if(snapshot.edges[snapshot.outgoing[v.outgoing_begin+k]].clade!=k)return fail(err,errc::invalid_graph,i,"anchored SPR clade order differs");}
  return canonical_edges(snapshot,err);
}
}
int main(int argc,char** argv){
  const char *source_path=nullptr,*fragment_path=nullptr,*map_path=nullptr,*normal_path=nullptr,*snapshot_path=nullptr,*candidate_path=nullptr,*log_path=nullptr;
  uint64_t anchor=absent,id{},generation=1,limit=uint64_t{4}<<30;
  for(int i=1;i<argc;++i){if(i+1>=argc)return 2;const auto* key=argv[i++];const auto* value=argv[i];
    if(!strcmp(key,"--source"))source_path=value;else if(!strcmp(key,"--fragment"))fragment_path=value;else if(!strcmp(key,"--map"))map_path=value;
    else if(!strcmp(key,"--normalized"))normal_path=value;else if(!strcmp(key,"--snapshot"))snapshot_path=value;else if(!strcmp(key,"--candidate"))candidate_path=value;
    else if(!strcmp(key,"--spr-log"))log_path=value;else if(!strcmp(key,"--anchor")){if(!number(value,anchor))return 2;}else if(!strcmp(key,"--id")){if(!number(value,id))return 2;}
    else if(!strcmp(key,"--generation")){if(!number(value,generation))return 2;}else if(!strcmp(key,"--memory-bytes")){if(!number(value,limit)||!limit)return 2;}else return 2;}
  if(!source_path||!fragment_path||!map_path||anchor==absent||bool(snapshot_path)!=bool(candidate_path)||bool(snapshot_path)!=bool(log_path)||(snapshot_path&&!normal_path))return 2;
  memory_budget memory{limit};load_options options{.memory=&memory,.genomes=genome_mode::shared};graph source{},fragment{},normalized{},snapshot{},candidate{};input_source map_bytes{};mapping m{memory};error err{};
  result normal{},changed{};uint64_t original_score{};bool okay=load(source_path,options,source,memory,err)&&map_bytes.open(map_path,{},memory,err)&&m.read(map_bytes.view(),err);
  if(okay&&(m.id!=id||m.generation!=generation||m.anchor!=anchor||m.parent>=source.nodes.size()))okay=fail(err,errc::invalid_graph,0,"anchor logical ID/generation/root differs");
  if(okay){options.root_boundary={&source.genome_storage,source.nodes[m.parent].genome};okay=load(fragment_path,options,fragment,memory,err)&&embedding(source,fragment,m,memory,err)&&endpoint_score(fragment,original_score,err);}
  if(okay&&normal_path)okay=load(normal_path,options,normalized,memory,err)&&sankoff(fragment,normalized,memory,normal,err);
  if(okay&&snapshot_path){move_record move{};okay=load(snapshot_path,options,snapshot,memory,err)&&read_move(log_path,move,err)&&replay(normalized,snapshot,move,memory,err)&&load(candidate_path,options,candidate,memory,err)&&sankoff(snapshot,candidate,memory,changed,err);}
  if(!okay){fprintf(stderr,"Anchor verification failed: %s at %llu\n",err.message,(unsigned long long)err.offset);return 1;}
  const auto selected=normal_path?(snapshot_path&&changed.score<normal.score?changed.score:normal.score):original_score;
  printf("verified\t%s\nid\t%llu\ngeneration\t%llu\nanchor\t%llu\nparent\t%llu\nnodes\t%llu\nedges\t%llu\nboundary_entries\t%llu\noriginal_score\t%llu\nnormalized_score\t%llu\ncandidate_score\t%llu\nselected_score\t%llu\nimproved\t%u\nnormalization_active_sites\t%llu\ncandidate_active_sites\t%llu\nleaves\t%llu\n",
    normal_path?"exact_anchored_sankoff":"exact_anchor_embedding",
    (unsigned long long)id,(unsigned long long)generation,(unsigned long long)anchor,(unsigned long long)m.parent,(unsigned long long)m.n,(unsigned long long)m.e,
    (unsigned long long)source.nodes[m.parent].genome.count,(unsigned long long)original_score,(unsigned long long)normal.score,(unsigned long long)changed.score,
    (unsigned long long)selected,unsigned(selected<original_score),(unsigned long long)normal.sites,
    (unsigned long long)changed.sites,(unsigned long long)normal.leaves);
  return 0;
}
