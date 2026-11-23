// Independent public-API exporter and bounded raw-column owned-output oracle.
#include "../grammar_native_donor_original/fixtures.hpp"
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/save_native.hpp>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>

namespace {
using namespace grammar_reuse_test;
// Add one exterior leaf and ancestor: old whole9 becomes the earlier proper9.
fixture productive_fixture(){auto f=grammar_donor_test::crossed();f.name="productive-later-eight";f.node_count=27;NC_CHECK(f.edges[0].parent==0&&f.edges[0].child==1);f.edges[0].child=25;add(f,25,1,0);add(f,25,26,1);f.names[26]="f";f.states[26]="AC";return f;}
constexpr size_t node_cap=512,edge_cap=2048,root_cap=16;
constexpr uint64_t infinity=1000000;
struct raw_graph {
  const graph& g;const fixture& observed;
  uint64_t leaves[node_cap]{},group_masks[edge_cap]{};
  uint64_t roots[root_cap]{},root_count{},selected{UINT64_MAX},port{};
  uint8_t marked[node_cap]{};
  uint64_t dp[node_cap][4]{};
  raw_graph(const graph& graph,const fixture& f,uint64_t full_port=1):g{graph},observed{f},port{full_port}{
    NC_CHECK(g.finalized&&g.nodes.size()<=node_cap&&g.edges.size()<=edge_cap);
    NC_CHECK(g.root<g.nodes.size());
    for(size_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf){
      size_t k{};for(;k<f.node_count;++k)if(f.leaf(k)&&g.text_equal(g.nodes[n].compat_sample,
        {reinterpret_cast<const uint8_t*>(f.names[k]),strlen(f.names[k])}))break;
      NC_CHECK(k<f.node_count&&k<64);leaves[n]=uint64_t{1}<<k;
    }
    (void)clade(g.root,0);
  }
  uint64_t clade(uint64_t n,size_t depth){
    NC_CHECK(n<g.nodes.size()&&depth<=32);
    if(marked[n]==2)return leaves[n];
    NC_CHECK(!marked[n]);marked[n]=1;
    const auto& v=g.nodes[n];uint64_t combined{};
    for(uint64_t i=0;i<v.outgoing_count;++i){const auto ei=g.outgoing[v.outgoing_begin+i];const auto& e=g.edges[ei];
      bool first=true;for(uint64_t j=0;j<i;++j)first&=g.edges[g.outgoing[v.outgoing_begin+j]].clade!=e.clade;
      if(!first)continue;
      uint64_t mask{},count{};
      for(uint64_t j=i;j<v.outgoing_count;++j){const auto ej=g.outgoing[v.outgoing_begin+j];const auto& a=g.edges[ej];if(a.clade!=e.clade)continue;
        const auto m=clade(a.child,depth+1);NC_CHECK(m);if(count)NC_CHECK(m==mask);mask=m;++count;group_masks[ej]=m;
      }
      NC_CHECK(!(combined&mask));combined|=mask;
      // All fixture proposals edit the single full-R group, not its descendants.
      if(count>1)NC_CHECK(n==port&&e.clade==0);
      if(n==port&&e.clade==0){
        for(uint64_t j=i;j<v.outgoing_count;++j){const auto& a=g.edges[g.outgoing[v.outgoing_begin+j]];if(a.clade==e.clade){NC_CHECK(root_count<root_cap);roots[root_count++]=a.child;}}
      }
    }
    if(v.kind==node_kind::leaf)NC_CHECK(v.outgoing_count==0&&leaves[n]);else NC_CHECK(combined);
    if(v.kind!=node_kind::leaf)leaves[n]=combined;
    marked[n]=2;return leaves[n];
  }
  bool used(const edge& e)const{return e.parent!=port||e.clade!=0||selected==UINT64_MAX||e.child==selected;}
  uint64_t score_node(uint64_t n,size_t site,size_t depth){
    NC_CHECK(depth<=32);const auto& v=g.nodes[n];
    if(v.kind==node_kind::leaf){size_t k{};for(;k<observed.node_count;++k)if(leaves[n]==(uint64_t{1}<<k))break;NC_CHECK(k<observed.node_count);
      const auto state=base(observed.sequence(k)[site]);for(size_t x=0;x<4;++x)dp[n][x]=x==state?0:infinity;return 0;}
    for(size_t x=0;x<4;++x)dp[n][x]=0;
    for(uint64_t i=0;i<v.outgoing_count;++i){const auto& e=g.edges[g.outgoing[v.outgoing_begin+i]];if(!used(e))continue;
      (void)score_node(e.child,site,depth+1);
      for(size_t x=0;x<4;++x){uint64_t best=infinity;for(size_t y=0;y<4;++y){const auto cost=dp[e.child][y]+uint64_t(x!=y);if(cost<best)best=cost;}dp[n][x]+=best;}
    }
    return 0;
  }
  uint64_t total(uint64_t root){selected=root;uint64_t result{};
    for(size_t s=0;s<observed.sites();++s){(void)score_node(g.root,s,0);result+=dp[g.root][base(observed.reference[s])];}return result;}

};
bool same_shape(const raw_graph& a,uint64_t an,const raw_graph& b,uint64_t bn,size_t depth=0){
  NC_CHECK(depth<=32);if(a.leaves[an]!=b.leaves[bn])return false;
  const bool al=a.g.nodes[an].kind==node_kind::leaf,bl=b.g.nodes[bn].kind==node_kind::leaf;
  if(al||bl)return al&&bl;
  uint64_t ac[16]{},bc[16]{};size_t na{},nb{};
  const auto collect=[](const raw_graph& r,uint64_t n,uint64_t* children,size_t& count){const auto& v=r.g.nodes[n];
    for(uint64_t i=0;i<v.outgoing_count;++i){const auto& e=r.g.edges[r.g.outgoing[v.outgoing_begin+i]];if(r.used(e)){NC_CHECK(count<16);children[count++]=e.child;}}};
  collect(a,an,ac,na);collect(b,bn,bc,nb);if(na!=nb)return false;
  bool seen[16]{};for(size_t i=0;i<na;++i){bool found{};for(size_t j=0;j<nb;++j)if(!seen[j]&&same_shape(a,ac[i],b,bc[j],depth+1)){seen[j]=true;found=true;break;}if(!found)return false;}return true;
}
uint64_t assigned_edges(const graph& g,const fixture& f,uint64_t& ua,error& err){
  uint64_t total{};ua=0;
  for(size_t n=0;n<g.nodes.size();++n){auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry entry{};
    while(g.genome_storage.next(cursor,entry))NC_CHECK(entry.position>0&&uint64_t(entry.position)<=f.sites());}
  for(size_t e=0;e<g.edges.size();++e){const auto& edge=g.edges[e];for(size_t s=0;s<f.sites();++s){int32_t states[2]{};const uint64_t nodes[]{edge.parent,edge.child};
    for(size_t k=0;k<2;++k){bool present{};int32_t state{};GP_CALL(g.genome_storage.lookup(g.nodes[nodes[k]].genome,int32_t(s+1),present,state,err));states[k]=present?state:base(f.reference[s]);NC_CHECK(states[k]>=0&&states[k]<4);}
    if(edge.parent==g.root)NC_CHECK(states[0]==base(f.reference[s]));
    const uint64_t change=states[0]!=states[1];total+=change;if(edge.parent==g.root)ua+=change;}}
  return total;
}
void load(const char* path,memory_budget& owner,memory_budget& verify,graph& actual,error& err){
  static uint8_t wire[4*mib];FILE* input=fopen(path,"rb");NC_CHECK(input);const size_t n=fread(wire,1,sizeof wire,input);
  const bool okay=n&&fgetc(input)==EOF&&!ferror(input);const bool closed=fclose(input)==0;NC_CHECK(okay&&closed);
  GP_CALL(load_native({wire,n},options(owner),actual,err));GP_CALL(finalize_graph(actual,options(owner),err));
  GP_CALL(validate_semantics(actual,options(verify),err));NC_CHECK(!verify.current());
}
// save_native writes CURRENT dense IDs, not source provenance. On reload
// source_id names that serialized origin, independently of local table order.
uint64_t dense_origin(const graph& g,uint64_t n){
  NC_CHECK(n<g.nodes.size()&&g.nodes[n].source_id>=0&&uint64_t(g.nodes[n].source_id)<g.nodes.size());
  return uint64_t(g.nodes[n].source_id);
}
uint64_t origin_node(const graph& g,uint64_t origin){
  uint64_t result=UINT64_MAX;
  for(size_t n=0;n<g.nodes.size();++n)if(g.nodes[n].source_id>=0&&uint64_t(g.nodes[n].source_id)==origin){NC_CHECK(result==UINT64_MAX);result=n;}
  NC_CHECK(result!=UINT64_MAX);return result;
}
bool same_payload(const graph& a,const edge& x,const graph& b,const edge& y){
  if(x.weight!=y.weight||x.mutation_count!=y.mutation_count)return false;
  for(uint64_t i=0;i<x.mutation_count;++i){const auto& u=a.mutations[x.mutation_begin+i];const auto& v=b.mutations[y.mutation_begin+i];
    if(u.position!=v.position||u.parent!=v.parent||u.reference!=v.reference||u.has_reference!=v.has_reference||u.allele_count!=v.allele_count||!text_equal(a,u.chromosome,b,v.chromosome))return false;
    for(uint64_t j=0;j<u.allele_count;++j)if(a.alleles[u.alleles_begin+j]!=b.alleles[v.alleles_begin+j])return false;
  }
  return true;
}
void old_span(const graph& old,const graph& now,const fixture& f,error& err){
  NC_CHECK(now.nodes.size()>=old.nodes.size()&&now.nodes.size()<=node_cap&&now.edges.size()>=old.edges.size()&&now.edges.size()<=edge_cap);
  NC_CHECK(text_equal(old,old.reference_id,now,now.reference_id)&&text_equal(old,old.reference_sequence,now,now.reference_sequence));
  uint64_t mapped[node_cap]{};bool origins[node_cap]{},old_origins[node_cap]{},used[edge_cap]{};
  for(size_t n=0;n<now.nodes.size();++n){const auto origin=dense_origin(now,n);NC_CHECK(!origins[origin]);origins[origin]=true;
    auto cursor=now.genome_storage.begin(now.nodes[n].genome);genome_entry entry{};
    while(now.genome_storage.next(cursor,entry))NC_CHECK(entry.position>0&&uint64_t(entry.position)<=f.sites());
  }
  for(size_t n=0;n<old.nodes.size();++n){const auto origin=dense_origin(old,n);NC_CHECK(!old_origins[origin]);old_origins[origin]=true;
    // The literal fixture's typed requests name CURRENT runtime1/2/6. Verify
    // its input wire-origin binding rather than assuming it from table order.
    NC_CHECK(origin==n);mapped[n]=origin_node(now,origin);const auto& a=old.nodes[n];const auto& b=now.nodes[mapped[n]];
    NC_CHECK(a.kind==b.kind&&a.sample_count==b.sample_count&&a.compat_sample_present==b.compat_sample_present);
    if(a.compat_sample_present)NC_CHECK(text_equal(old,a.compat_sample,now,b.compat_sample));
    for(uint64_t i=0;i<a.sample_count;++i)NC_CHECK(text_equal(old,old.samples[a.samples_begin+i],now,now.samples[b.samples_begin+i]));
    for(size_t site=0;site<f.sites();++site){bool ap{},bp{};int32_t av{},bv{};
      GP_CALL(old.genome_storage.lookup(a.genome,int32_t(site+1),ap,av,err));GP_CALL(now.genome_storage.lookup(b.genome,int32_t(site+1),bp,bv,err));
      NC_CHECK((ap?av:base(f.reference[site]))==(bp?bv:base(f.reference[site])));
    }
  }
  NC_CHECK(now.root==mapped[old.root]);
  for(size_t e=0;e<old.edges.size();++e){const auto& a=old.edges[e];size_t match=now.edges.size();
    for(size_t j=0;j<now.edges.size();++j){const auto& b=now.edges[j];if(!used[j]&&b.parent==mapped[a.parent]&&b.child==mapped[a.child]&&b.clade==a.clade&&same_payload(old,a,now,b)){match=j;break;}}
    NC_CHECK(match<now.edges.size());used[match]=true;
  }
  // New alternatives may extend an old group; a new mandatory product group
  // at an old parent would remove old displays and is forbidden.
  for(size_t e=0;e<now.edges.size();++e)if(!used[e]){const auto& a=now.edges[e];const auto parent=dense_origin(now,a.parent);if(parent<old.nodes.size()){
    bool existing{};for(size_t j=0;j<old.edges.size();++j)existing|=dense_origin(old,old.edges[j].parent)==parent&&old.edges[j].clade==a.clade;NC_CHECK(existing);
  }}
}
void oracle_controls(const fixture& f){
  using namespace grammar_donor_test;
  const auto old=whole(f);NC_CHECK(old.count==2&&old.minimum==3);
  for(size_t i=0;i<old.count;++i)NC_CHECK(old.trees[i].total==3);
  const auto r9=function(f,1);NC_CHECK(r9.count==2);bool ac_c=false,a_ac=false;
  for(size_t i=0;i<r9.count;++i){const auto& r=r9.rows[i];NC_CHECK(r.base==3);ac_c|=r.masks[0]==3&&r.masks[1]==2;a_ac|=r.masks[0]==1&&r.masks[1]==3;}NC_CHECK(ac_c&&a_ac);
  const uint64_t outer[]{1},inner[]{2,6};const auto b=expected_catalogue(f,outer,1),p=expected_catalogue(f,inner,2);
  NC_CHECK(b.count==22&&b.pair_count==1&&b.requests_count==1);
  // Count/membership only: actual outer edit-port is25:0, not helper's1:0.
  const auto pair=b.requests[0];NC_CHECK(pair.donors[0].parent==1&&pair.donors[0].clade==0&&pair.donors[1].parent==1&&pair.donors[1].clade==1);
  NC_CHECK(p.count==20&&p.pair_count==5&&p.requests_count==5);
  size_t represented{},neutral{},strict{};
  for(size_t i=0;i<p.requests_count;++i){const auto plus=joined(f,p.requests[i]);const auto w=whole(plus);uint64_t through=UINT64_MAX;for(size_t t=0;t<w.count;++t)if(has(w.trees[t].nodes,plus.node_count-1)&&w.trees[t].total<through)through=w.trees[t].total;NC_CHECK(through<UINT64_MAX&&w.minimum==(through<3?through:3));if(spans(f,plus)){++represented;NC_CHECK(through==3);}else if(through==3)++neutral;else{++strict;NC_CHECK(through==2);}}
  NC_CHECK(represented==2&&neutral==2&&strict==1);
}
int check(const char* original_path,const char* family_path,const char* context_path,uint64_t expected){
  stage="productive-caller-owned-source-context-check";const auto f=productive_fixture();
  memory_budget source_owner{32*mib},family_owner{32*mib},context_owner{32*mib},verify{32*mib};graph original,family,context;error err{};
  load(original_path,source_owner,verify,original,err);
  NC_CHECK(original.nodes.size()==27&&original.edges.size()==34);
  load(family_path,family_owner,verify,family,err);load(context_path,context_owner,verify,context,err);
  exact_leaf_observations(f,original,err);
  exact_leaf_observations(f,family,err);exact_leaf_observations(f,context,err);old_span(original,family,f,err);
  NC_CHECK(family.text_equal(family.reference_id,{reinterpret_cast<const uint8_t*>("ref"),3})&&context.text_equal(context.reference_id,{reinterpret_cast<const uint8_t*>("ref"),3}));
  raw_graph source{family,f,origin_node(family,1)},tree{context,f},old{original,f,origin_node(original,1)};NC_CHECK(source.root_count>=2&&source.root_count<=10&&old.root_count==2);
  memory_budget desired_owner{32*mib};graph desired;const auto wanted=grammar_donor_test::joined(f,grammar_donor_test::donor_request());
  build_fixture(wanted,desired_owner,desired,err);raw_graph target{desired,f};target.selected=f.node_count;
  bool old_seen[2]{},donor_seen{};
  for(size_t n=0;n<context.nodes.size();++n)NC_CHECK(context.nodes[n].incoming_count==(n==context.root?0:1));
  const auto literal=tree.total(UINT64_MAX);NC_CHECK(literal==expected);uint64_t ua{};NC_CHECK(assigned_edges(context,f,ua,err)==expected&&ua==0);
  uint64_t minimum=UINT64_MAX;bool member{};for(size_t i=0;i<source.root_count;++i){const auto score=source.total(source.roots[i]);
    printf("{\"kind\":\"family_member\",\"root\":%llu,\"exact_value\":%llu}\n",(unsigned long long)dense_origin(family,source.roots[i]),(unsigned long long)score);
    if(score<minimum)minimum=score;member|=same_shape(source,family.root,tree,context.root);
    for(size_t k=0;k<2;++k){old.selected=old.roots[k];old_seen[k]|=same_shape(source,family.root,old,original.root);}
    donor_seen|=same_shape(source,family.root,target,desired.root);}
  NC_CHECK(minimum==expected&&member&&old_seen[0]&&old_seen[1]);const bool new_parse=expected<3;NC_CHECK(!new_parse||(source.root_count>=3&&donor_seen));
  for(size_t n=0;n<family.nodes.size();++n){const auto& v=family.nodes[n];for(uint64_t i=0;i<v.outgoing_count;++i){const auto& e=family.edges[family.outgoing[v.outgoing_begin+i]];bool first=true;for(uint64_t j=0;j<i;++j)first&=family.edges[family.outgoing[v.outgoing_begin+j]].clade!=e.clade;if(first)
    printf("{\"kind\":\"family_group\",\"parent\":%llu,\"clade\":%llu,\"leaf_mask\":%llu}\n",(unsigned long long)dense_origin(family,n),(unsigned long long)e.clade,(unsigned long long)source.group_masks[family.outgoing[v.outgoing_begin+i]]);}}
  printf("{\"kind\":\"owned_check\",\"complete\":true,\"observations_preserved\":true,\"old_span_preserved\":true,\"context_source_member\":true,\"new_parse\":%s,\"source_optimum\":%llu,\"context_optimum\":%llu,\"assigned_total\":%llu,\"actual_ua\":%llu,\"source_parses\":%llu,\"nodes\":%zu,\"edges\":%zu,\"leaves\":10,\"sites\":2}\n",new_parse?"true":"false",(unsigned long long)minimum,(unsigned long long)literal,(unsigned long long)expected,(unsigned long long)ua,(unsigned long long)source.root_count,family.nodes.size(),family.edges.size());
  return 0;
}
}
int main(int argc,char** argv){
  using namespace grammar_reuse_test;
  if(argc==6&&!strcmp(argv[1],"--check")&&(!strcmp(argv[5],"2")||!strcmp(argv[5],"3")))return check(argv[2],argv[3],argv[4],uint64_t(argv[5][0]-'0'));
  if(argc!=2){fprintf(stderr,"usage: %s NEW_DIRECTORY | --check SOURCE.pb FAMILY.pb CONTEXT.pb 2|3\n",argv[0]);return 2;}
  char source_path[4096]{},witness_path[4096]{};
  const int a=snprintf(source_path,sizeof source_path,"%s/SOURCE.pb",argv[1]);
  const int b=snprintf(witness_path,sizeof witness_path,"%s/WITNESS.pb",argv[1]);
  if(!argv[1][0]||a<0||b<0||size_t(a)>=sizeof source_path||size_t(b)>=sizeof witness_path)return 2;
  if(mkdir(argv[1],0700)!=0){fprintf(stderr,"productive fixture exclusive mkdir errno=%d\n",errno);return 2;}
  stage="productive-caller-fixture-export";const auto f=productive_fixture();
  const auto truth=grammar_donor_test::whole(f);NC_CHECK(truth.count==2&&truth.minimum==3&&f.node_count==27&&f.edge_count==34&&f.sites()==2);
  oracle_controls(f);
  const auto joined=grammar_donor_test::joined(f,grammar_donor_test::donor_request());
  const auto joined_truth=grammar_donor_test::whole(joined);NC_CHECK(joined_truth.count==3&&joined_truth.minimum==2);
  harness h{f};auto& err=h.err;const auto before=fingerprint(h.source);
  NC_CHECK(same_function(grammar_donor_test::function(f,1),cold_function(h.source,f,1,err),f.sites()));
  raw_graph independent{h.source,f};NC_CHECK(independent.root_count==2);
  for(size_t i=0;i<independent.root_count;++i)NC_CHECK(independent.total(independent.roots[i])==3);
  dag_fitch_chart_metrics chart{};GP_CALL(h.inside.inspect(chart,err));NC_CHECK(chart.completed&&chart.optimal&&chart.best_score==3);
  memory_budget selected_memory{32*mib},witness_memory{32*mib},verify_memory{32*mib},writer{mib};graph selected,witness;
  dag_fitch_chart_witness_metrics emitted{};GP_CALL(h.inside.materialize_source_witness(selected,options(selected_memory),h.scratch,emitted,err));
  NC_CHECK(emitted.completed&&!h.scratch.current());exact_leaf_observations(f,selected,err);
  tree_fitch scorer;GP_CALL(scorer.initialize(selected,options(selected_memory),err));fitch_metrics assigned{};
  GP_CALL(scorer.reassign(witness,options(witness_memory),{},assigned,err));NC_CHECK(assigned.score==3&&assigned.ua_score==0);
  fitch_validation_metrics checked{};GP_CALL(scorer.verify(witness,options(verify_memory),{},err,&checked));
  NC_CHECK(checked.score==3&&checked.ua_score==0&&!verify_memory.current());exact_leaf_observations(f,witness,err);
  uint64_t ua{};NC_CHECK(assigned_edges(witness,f,ua,err)==3&&ua==0);
  GP_CALL(validate_semantics(witness,options(verify_memory),err));NC_CHECK(!verify_memory.current());
  native_save_metrics source_saved{},witness_saved{};GP_CALL(save_native(h.source,source_path,writer,err,source_saved));
  GP_CALL(save_native(witness,witness_path,writer,err,witness_saved));
  NC_CHECK(!writer.current()&&source_saved.bytes_written&&witness_saved.bytes_written&&fingerprint(h.source)==before);
  for(size_t n=0;n<h.source.nodes.size();++n){const auto& v=h.source.nodes[n];for(uint64_t i=0;i<v.outgoing_count;++i){const auto& e=h.source.edges[h.source.outgoing[v.outgoing_begin+i]];bool first=true;for(uint64_t j=0;j<i;++j)first&=h.source.edges[h.source.outgoing[v.outgoing_begin+j]].clade!=e.clade;if(first)
    printf("{\"kind\":\"family_group\",\"parent\":%llu,\"clade\":%llu,\"leaf_mask\":%llu}\n",(unsigned long long)n,(unsigned long long)e.clade,(unsigned long long)independent.group_masks[h.source.outgoing[v.outgoing_begin+i]]);}}
  printf("{\"kind\":\"fixture_export\",\"complete\":true,\"source_parses\":2,\"leaves\":10,\"sites\":2,\"source_optimum\":3,\"witness_score\":3,\"witness_ua\":0,\"donor_optimum\":2}\n");return 0;
}
