// Independent original-column scalar oracle; current production bodies unread.
#include "fixtures.hpp"
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/save_native.hpp>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>
namespace {
using namespace grammar_fragment_test;
constexpr size_t node_cap=32,edge_cap=64;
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
    NC_CHECK(origin==n);mapped[n]=origin_node(now,origin);const auto& a=old.nodes[n];const auto& b=now.nodes[mapped[n]];NC_CHECK(text_equal(old,a.label,now,b.label));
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


uint64_t through(const fixture& f,size_t root){const auto all=whole(f);uint64_t score=UINT64_MAX;for(size_t i=0;i<all.count;++i)if(has(all.trees[i].nodes,root)&&all.trees[i].total<score)score=all.trees[i].total;NC_CHECK(score!=UINT64_MAX);return score;}
void emit_model(const fixture& f){
 const auto w=whole(f);NC_CHECK(w.count==2&&w.minimum==2&&f.node_count==25&&f.edge_count==32);
 const auto ff=fragmented(f,fragment_request());NC_CHECK(whole(ff).count==3&&whole(ff).minimum==1);
 uint64_t reachable{};reach(f,2,reachable);reach(f,7,reachable);const auto region=leaves(f,2);native_grammar_patch_block groups[max_edges]{};size_t count{};
 for(size_t n=0;n<f.node_count;++n)if(has(reachable,n))for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==n){const auto a=f.edges[e];bool first=true;for(size_t j=0;j<count;++j)first&=groups[j].parent!=n||groups[j].clade!=a.clade;if(!first)continue;groups[count++]={n,a.clade};}
 for(size_t i=0;i<count;++i)printf("{\"kind\":\"family_group\",\"parent\":%llu,\"clade\":%llu,\"leaf_mask\":%llu}\n",(unsigned long long)groups[i].parent,(unsigned long long)groups[i].clade,(unsigned long long)family_leaves(f,groups[i]));
 const size_t roots[]{2,7};for(const size_t root:roots)printf("{\"kind\":\"seed_price\",\"root\":%zu,\"exact_value\":%llu}\n",root,(unsigned long long)through(f,root));
 size_t pairs{},triples{};
 for(size_t i=0;i<count;++i)for(size_t j=i+1;j<count;++j){const auto a=family_leaves(f,groups[i]),b=family_leaves(f,groups[j]);if(a&b)continue;
  if((a|b)==region){auto req=donor(2,groups[i],groups[j]);const auto plus=joined(f,req);const auto q=through(plus,f.node_count);NC_CHECK(q>=2);++pairs;
   printf("{\"kind\":\"donor_price\",\"donors\":[[%llu,%llu],[%llu,%llu]],\"exact_value\":%llu}\n",(unsigned long long)groups[i].parent,(unsigned long long)groups[i].clade,(unsigned long long)groups[j].parent,(unsigned long long)groups[j].clade,(unsigned long long)q);}
  for(size_t k=j+1;k<count;++k){const auto c=family_leaves(f,groups[k]);if((a&c)||(b&c)||(a|b|c)!=region)continue;++triples;
   for(uint64_t form=0;form<3;++form){auto req=fragment_request(form);req.donors[0]=groups[i];req.donors[1]=groups[j];req.donors[2]=groups[k];const auto plus=fragmented(f,req);const auto q=through(plus,f.node_count+1);
    printf("{\"kind\":\"fragment_price\",\"donors\":[[%llu,%llu],[%llu,%llu],[%llu,%llu]],\"topology\":%llu,\"exact_value\":%llu}\n",(unsigned long long)groups[i].parent,(unsigned long long)groups[i].clade,(unsigned long long)groups[j].parent,(unsigned long long)groups[j].clade,(unsigned long long)groups[k].parent,(unsigned long long)groups[k].clade,(unsigned long long)form,(unsigned long long)q);}
  }
 }
 NC_CHECK(pairs&&triples);printf("{\"kind\":\"model_scope\",\"actual_groups\":%zu,\"physical_pair_covers\":%zu,\"physical_triple_covers\":%zu}\n",count,pairs,triples);
}
int check(const char* op,const char* original_path,const char* family_path,const char* context_path,uint64_t expected,uint64_t anchor){
 stage="fragment-owned-output-check";const auto observed=separated();memory_budget om{32*mib},fm{32*mib},cm{32*mib},verify{32*mib};graph old,family,context;error err{};
 load(original_path,om,verify,old,err);load(family_path,fm,verify,family,err);load(context_path,cm,verify,context,err);NC_CHECK(old.nodes.size()==25&&old.edges.size()==32);
 exact_leaf_observations(observed,old,err);exact_leaf_observations(observed,family,err);exact_leaf_observations(observed,context,err);old_span(old,family,observed,err);
 NC_CHECK(text_equal(old,old.reference_id,context,context.reference_id)&&text_equal(old,old.reference_sequence,context,context.reference_sequence));
 const auto a=graph_fixture(observed,old),b=graph_fixture(observed,family),c=graph_fixture(observed,context);const auto at=whole(a),bt=whole(b),ct=whole(c);NC_CHECK(at.count==2&&at.minimum==2&&ct.count==1&&bt.minimum==ct.minimum&&ct.minimum==expected);
 for(size_t n=0;n<context.nodes.size();++n)NC_CHECK(context.nodes[n].incoming_count==(n==context.root?0:1));
 for(size_t i=0;i<at.count;++i){bool found=false;for(size_t j=0;j<bt.count;++j)found|=same_tree(a,at.trees[i].edges,0,b,bt.trees[j].edges,0);NC_CHECK(found);}
 bool member=false;for(size_t j=0;j<bt.count;++j)member|=same_tree(b,bt.trees[j].edges,0,c,ct.trees[0].edges,0);NC_CHECK(member);
 uint64_t ua{};const auto literal=assigned_edges(context,observed,ua,err);NC_CHECK(literal==expected);
 NC_CHECK(anchor==2||anchor==7);const auto origin=origin_node(old,anchor);
 for(size_t n=old.nodes.size();n<family.nodes.size();++n)for(size_t site=0;site<observed.sites();++site){bool ap{},bp{};int32_t av{},bv{};GP_CALL(old.genome_storage.lookup(old.nodes[origin].genome,int32_t(site+1),ap,av,err));GP_CALL(family.genome_storage.lookup(family.nodes[n].genome,int32_t(site+1),bp,bv,err));NC_CHECK((ap?av:base(observed.reference[site]))==(bp?bv:base(observed.reference[site])));}
 bool new_clade=false;
 if(!strcmp(op,"fragment")){NC_CHECK(expected==1&&family.nodes.size()==27&&family.edges.size()==37&&bt.count==3);const auto req=fragment_request();const auto wanted=family_leaves(observed,req.donors[0])|family_leaves(observed,req.donors[1]);
  for(size_t n=0;n<observed.node_count;++n)NC_CHECK(leaves(observed,n)!=wanted);
  uint64_t actual_wanted{};for(size_t n=0;n<b.node_count;++n)if(b.leaf(n))for(size_t k=0;k<observed.node_count;++k)if(observed.leaf(k)&&!strcmp(b.names[n],observed.names[k])&&has(wanted,k))actual_wanted|=uint64_t{1}<<n;
  for(size_t n=old.nodes.size();n<b.node_count;++n)new_clade|=leaves(b,n)==actual_wanted;NC_CHECK(new_clade);
 }else NC_CHECK(!strcmp(op,"join")&&expected==2&&family.nodes.size()<=26);
 printf("{\"kind\":\"owned_check\",\"complete\":true,\"observations_preserved\":true,\"old_span_preserved\":true,\"context_source_member\":true,\"new_proper_clade\":%s,\"source_optimum\":%llu,\"context_optimum\":%llu,\"assigned_total\":%llu,\"actual_ua\":%llu,\"source_parses\":%zu,\"nodes\":%zu,\"edges\":%zu}\n",new_clade?"true":"false",(unsigned long long)bt.minimum,(unsigned long long)ct.minimum,(unsigned long long)literal,(unsigned long long)ua,bt.count,family.nodes.size(),family.edges.size());return 0;
}
}
int main(int argc,char** argv){
 if(argc==8&&!strcmp(argv[1],"--check")&&(!strcmp(argv[5],"1")||!strcmp(argv[5],"2"))&&(!strcmp(argv[7],"2")||!strcmp(argv[7],"7")))return check(argv[6],argv[2],argv[3],argv[4],uint64_t(argv[5][0]-'0'),uint64_t(argv[7][0]-'0'));
 if(argc!=2)return 2;char sp[4096]{},wp[4096]{};const int a=snprintf(sp,sizeof sp,"%s/SOURCE.pb",argv[1]),b=snprintf(wp,sizeof wp,"%s/WITNESS.pb",argv[1]);if(a<0||b<0||size_t(a)>=sizeof sp||size_t(b)>=sizeof wp||mkdir(argv[1],0700)!=0)return 2;
 stage="fragment-fixture-export";const auto f=separated();emit_model(f);harness h{f};auto& err=h.err;const auto before=fingerprint(h.source);dag_fitch_chart_metrics m{};GP_CALL(h.inside.inspect(m,err));NC_CHECK(m.completed&&m.optimal&&m.best_score==2);
 memory_budget sm{32*mib},wm{32*mib},verify{32*mib},writer{mib};graph selected,witness;dag_fitch_chart_witness_metrics emitted{};GP_CALL(h.inside.materialize_source_witness(selected,options(sm),h.scratch,emitted,err));NC_CHECK(emitted.completed&&!h.scratch.current());tree_fitch scorer;GP_CALL(scorer.initialize(selected,options(sm),err));fitch_metrics assigned{};GP_CALL(scorer.reassign(witness,options(wm),{},assigned,err));fitch_validation_metrics checked{};GP_CALL(scorer.verify(witness,options(verify),{},err,&checked));NC_CHECK(checked.score==2&&!verify.current());exact_leaf_observations(f,witness,err);uint64_t ua{};NC_CHECK(assigned_edges(witness,f,ua,err)==2&&ua==checked.ua_score);
 native_save_metrics ss{},ws{};GP_CALL(save_native(h.source,sp,writer,err,ss));GP_CALL(save_native(witness,wp,writer,err,ws));NC_CHECK(!writer.current()&&ss.bytes_written&&ws.bytes_written&&fingerprint(h.source)==before);
 printf("{\"kind\":\"fixture_export\",\"complete\":true,\"source_nodes\":25,\"source_edges\":32,\"source_parses\":2,\"source_optimum\":2,\"fragment_optimum\":1,\"sites\":1,\"patterns\":1,\"leaves\":9,\"witness_score\":2,\"witness_ua\":%llu}\n",(unsigned long long)ua);return 0;
}
