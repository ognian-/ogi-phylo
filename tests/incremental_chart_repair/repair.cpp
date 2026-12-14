#include "oracle.hpp"
#include "fixture_io.hpp"
namespace {
using namespace incremental_original;
void pending(const dag_fitch_chart_metrics& m,uint64_t old_value){NC_CHECK(m.extension.adopted&&m.extension.pending&&m.extension.previous_value_available&&m.extension.previous_value==old_value&&!m.completed&&!m.optimal&&!m.witness_available&&!m.lower_bound_available&&!m.relaxation_complete);}
void complete(const fixture& f,const dag_fitch_chart_metrics& m,bool relaxed){const auto truth=exhaustive(f);NC_CHECK(m.completed&&m.optimal&&m.witness_available&&m.lower_bound_available&&!m.extension.pending&&m.best_score==truth.minimum&&m.lower_bound==truth.minimum&&m.relaxation==relaxed);if(relaxed)NC_CHECK(m.relaxation_complete&&m.relaxed_lower_bound==truth.independent_site_minimum);else NC_CHECK(!m.relaxation_complete);}
void blocked_output(dag_fitch_chart& chart,memory_budget& scratch,error& err){memory_budget out_memory{32*mib};graph output;dag_fitch_chart_witness_metrics emission{};NC_CHECK(!chart.materialize_source_witness(output,options(out_memory),scratch,emission,err)&&!emission.completed&&!scratch.current());}
void compare_cold(dag_fitch_chart& warm,const fixture& f,const graph& source,bool relaxation,memory_budget& scratch,error& err){memory_budget owner{128*mib},cold_scratch{64*mib},output_memory{64*mib};dag_fitch_chart cold;dag_fitch_chart_metrics c{},w{};require(cold.initialize(source,source,owner,cold_scratch,chart_limits(relaxation),c,err),err);require(cold.solve(cold_scratch,c,err),err);require(warm.inspect(w,err),err);complete(f,w,relaxation);complete(f,c,relaxation);NC_CHECK(w.best_score==c.best_score);if(relaxation)NC_CHECK(w.relaxed_lower_bound==c.relaxed_lower_bound);warm_cold_profiles(warm,cold,f,err);graph output;materialize_checked(warm,f,source,scratch,output,output_memory,err);NC_CHECK(checked_tree(f,output,err).total==exhaustive(f).minimum);}
void sequence(bool unary,bool weighted,bool relaxed){stage="sequential-new-and-cheaper-profiles-with-old-Source-retirement";const auto f0=parent_family(0,unary,weighted),f1=parent_family(1,unary,weighted),f2=parent_family(2,unary,weighted);const auto t0=exhaustive(f0),t1=exhaustive(f1),t2=exhaustive(f2);NC_CHECK(t0.minimum==(weighted?10:5)&&t1.minimum==(weighted?9:4)&&t2.minimum==(weighted?8:3));error err{};memory_budget old_memory{32*mib},middle_memory{32*mib},latest_memory{32*mib},owner{128*mib},scratch{64*mib},o0{64*mib},o1{64*mib},o2{64*mib};graph latest,out0,out1,out2;build_fixture(f2,latest_memory,latest,err);dag_fitch_chart warm;dag_fitch_chart_metrics m{};
 {graph middle;build_fixture(f1,middle_memory,middle,err);const auto mid_before=fingerprint(middle);{graph old_source;build_fixture(f0,old_memory,old_source,err);const auto old_before=fingerprint(old_source);require(warm.initialize(old_source,old_source,owner,scratch,chart_limits(relaxed),m,err),err);require(warm.solve(scratch,m,err),err);complete(f0,m,relaxed);materialize_checked(warm,f0,old_source,scratch,out0,o0,err);require(warm.extend_source(middle,scratch,{},m,err),err);pending(m,t0.minimum);NC_CHECK(m.extension.observations_rebound&&warm.is_graph_basis_for(middle,middle)&&!warm.is_graph_basis_for(old_source,old_source)&&fingerprint(old_source)==old_before);blocked_output(warm,scratch,err);}
  NC_CHECK(!old_memory.current());require(warm.solve(scratch,m,err),err);complete(f1,m,relaxed);NC_CHECK(m.extension.reused_nodes>0&&m.extension.applied==1);compare_cold(warm,f1,middle,relaxed,scratch,err);materialize_checked(warm,f1,middle,scratch,out1,o1,err);require(warm.inspect(m,err),err);const auto work=m.work,states=m.states,combinations=m.combinations;require(warm.extend_source(latest,scratch,{},m,err),err);pending(m,t1.minimum);NC_CHECK(m.work>=work&&m.states>=states&&m.combinations>=combinations&&warm.is_graph_basis_for(latest,latest)&&!warm.is_graph_basis_for(middle,middle)&&fingerprint(middle)==mid_before);blocked_output(warm,scratch,err);}
 NC_CHECK(!middle_memory.current());require(warm.solve(scratch,m,err),err);complete(f2,m,relaxed);NC_CHECK(m.extension.applied==2&&m.extension.reused_nodes>0);compare_cold(warm,f2,latest,relaxed,scratch,err);materialize_checked(warm,f2,latest,scratch,out2,o2,err);NC_CHECK(checked_tree(f0,out0,err).total==t0.minimum&&checked_tree(f1,out1,err).total==t1.minimum&&checked_tree(f2,out2,err).total==t2.minimum);warm.reset();NC_CHECK(!owner.current()&&!scratch.current());
}
void pair_case(const fixture& old_f,const fixture& new_f,bool folded){error err{};memory_budget old_memory{32*mib},new_memory{32*mib},owner{128*mib},scratch{64*mib};graph old_source,new_source;build_fixture(old_f,old_memory,old_source,err);build_fixture(new_f,new_memory,new_source,err);const auto old_truth=exhaustive(old_f),new_truth=exhaustive(new_f);dag_fitch_chart warm;dag_fitch_chart_metrics m{};require(warm.initialize(old_source,old_source,owner,scratch,chart_limits(),m,err),err);require(warm.solve(scratch,m,err),err);complete(old_f,m,true);require(warm.extend_source(new_source,scratch,{},m,err),err);pending(m,old_truth.minimum);if(folded)NC_CHECK(m.extension.folded_nodes>0);for(size_t k=0;k<512&&m.extension.pending&&!m.terminal;++k){const auto events=m.events,work=m.work;require(warm.advance(1,scratch,m,err),err);NC_CHECK(m.events-events<=1&&m.work>=work&&(m.current_node==UINT64_MAX||m.current_node<new_source.nodes.size()));}require(warm.solve(scratch,m,err),err);complete(new_f,m,true);NC_CHECK(m.best_score==new_truth.minimum);compare_cold(warm,new_f,new_source,true,scratch,err);}
void batched_and_neutral(){stage="batched-reordered-canonical-fold-and-relaxation-only-repair";pair_case(parent_family(0),parent_family(2),false);pair_case(six_stage(1),permuted(six_stage(2)),false);const auto old=folded_old(),merged=native_chart_test::recombination();NC_CHECK(exhaustive(old).minimum==3&&exhaustive(merged).minimum==2);pair_case(old,merged,true);const auto a=neutral_stage(false),b=neutral_stage(true);const auto x=exhaustive(a),y=exhaustive(b);NC_CHECK(x.minimum==3&&x.independent_site_minimum==3&&y.minimum==3&&y.independent_site_minimum==2);pair_case(a,b,false);}
}
namespace {
void profile_proofs(){stage="independent-new-and-cheaper-profile-parent-tuple-proofs";const auto a=exhaustive(six_stage(0)),b=exhaustive(six_stage(1)),c=exhaustive(six_stage(2));NC_CHECK(a.count==1&&a.minimum==5&&b.count==2&&b.minimum==4&&c.count==3&&c.minimum==3);const auto before=independent_profiles(six_stage(1),b,1),after=independent_profiles(six_stage(2),c,1);bool old5{},new3{};for(size_t k=0;k<before.count;++k)old5|=before.rows[k].baseline==5&&before.rows[k].masks[0]==3&&before.rows[k].masks[1]==3;for(size_t k=0;k<after.count;++k)new3|=after.rows[k].baseline==3&&after.rows[k].masks[0]==3&&after.rows[k].masks[1]==3;NC_CHECK(old5&&new3);const auto parent=parent_family(1);const auto d=independent_profiles(parent,exhaustive(parent),1);NC_CHECK(d.count==1&&d.rows[0].baseline==4&&d.rows[0].masks[0]==1&&d.rows[0].masks[1]==1);}
void unchanged_and_separate_observations(){stage="unchanged-and-separate-original-observation-borrows";const auto f=parent_family(1),next=parent_family(2);error err{};memory_budget om{32*mib},nm{32*mib},cm{32*mib},observed{32*mib},owner{128*mib},scratch{64*mib};graph old_source,new_source,clone,observations;build_fixture(f,om,old_source,err);build_fixture(next,nm,new_source,err);build_fixture(next,cm,clone,err);build_fixture(flat_observer(f),observed,observations,err);dag_fitch_chart chart;dag_fitch_chart_metrics m{};require(chart.initialize(old_source,observations,owner,scratch,chart_limits(),m,err),err);require(chart.solve(scratch,m,err),err);require(chart.extend_source(new_source,scratch,{},m,err),err);pending(m,4);NC_CHECK(!m.extension.observations_rebound&&chart.is_graph_basis_for(new_source,observations)&&!chart.is_graph_basis_for(new_source,new_source));require(chart.solve(scratch,m,err),err);complete(next,m,true);const auto before=chart_profiles(chart,next,1,err);require(chart.extend_source(clone,scratch,{},m,err),err);pending(m,3);require(chart.solve(scratch,m,err),err);complete(next,m,true);NC_CHECK(chart.is_graph_basis_for(clone,observations)&&before.equals(chart_profiles(chart,next,1,err))&&m.extension.applied==2);}
}
namespace {
void sparse_parity(const fixture& f,bool exterior,bool binary){
 error err{};memory_budget sm{32*mib},owners[2]{memory_budget{64*mib},memory_budget{64*mib}},scratch{64*mib};
 graph source;build_fixture(f,sm,source,err);
 const uint8_t outside[]{2,4,8,1,1,1,1,1,2,4,1,1,1,2};
 dag_fitch_chart charts[2];dag_fitch_chart_metrics m[2]{};
 for(size_t i=0;i<2;++i){
  auto limits=chart_limits();limits.sparse_profiles=i!=0;limits.unit_reductions=binary;
  if(exterior){
   NC_CHECK(f.sites()==sizeof(outside));
   require(charts[i].initialize(source,source,owners[i],scratch,limits,{outside,sizeof(outside),23},m[i],err),err);
  }else require(charts[i].initialize(source,source,owners[i],scratch,limits,m[i],err),err);
  require(charts[i].solve(scratch,m[i],err),err);
  NC_CHECK(m[i].completed&&m[i].optimal&&m[i].sparse_profiles==bool(i));
 }
 NC_CHECK(m[1].sparse_join_products&&m[1].sparse_join_patterns&&m[1].sparse_profile_bytes);
 NC_CHECK(m[0].best_score==m[1].best_score&&m[0].closure_gap==m[1].closure_gap&&
          m[0].relaxed_lower_bound==m[1].relaxed_lower_bound&&m[0].states==m[1].states&&
          m[0].combinations==m[1].combinations&&m[0].deduplicated==m[1].deduplicated);
 if(exterior){
  // Four mismatches on invariant columns, plus just one on the four AC
  // columns. Their duplicate pairs have different exterior masks.
  NC_CHECK(m[1].closure_gap==5&&m[1].best_score==40);
 }
 if(f.node_count==11)NC_CHECK(m[1].sparse_to_dense&&m[1].dense_to_sparse);
 const auto truth=exhaustive(f);
 for(uint64_t n=1;n<f.node_count;++n){
  const auto dictionary=chart_profiles(charts[1],f,n,err);
  NC_CHECK(dictionary.equals(chart_profiles(charts[0],f,n,err)));
  NC_CHECK(dictionary.equals(independent_profiles(f,truth,n)));
  for(uint64_t r=0;r<dictionary.count;++r){
   dag_fitch_chart_choice_row choices[2][max_edges]{};size_t count[2]{};
   for(size_t i=0;i<2;++i)require(charts[i].copy_choices(n,r,0,choices[i],max_edges,count[i],err),err);
   NC_CHECK(count[0]==count[1]);
   for(size_t j=0;j<count[0];++j)NC_CHECK(choices[0][j].source_edge==choices[1][j].source_edge&&
      choices[0][j].child_state==choices[1][j].child_state);
  }
 }
 if(!exterior){
  complete(f,m[1],true);uint64_t edges[2]{};
  for(size_t i=0;i<2;++i){
   memory_budget om{32*mib};graph output;
   edges[i]=materialize_checked(charts[i],f,source,scratch,output,om,err);
  }
  NC_CHECK(edges[0]==edges[1]);
 }
}
void sparse_pages(bool typed){
 stage=typed?"weighted-terminal-masks-across-multiple-touch-words":"representatives-across-bitset-boundaries";
 constexpr size_t columns=130;
 auto f=native_chart_test::star();char seq[5][columns+1]{};
 for(auto& row:seq)memset(row,'G',columns);
 f.reference=seq[0];
 for(size_t t=0;t<4;++t)f.states[t+2]=seq[t+1];
 const size_t changed[]{0,31,32,60,63,64,91,95,96,127,128,129};
 for(size_t i=0;i<12;++i)seq[1+i%4][changed[i]]="ACT"[i/4];
 error err{};memory_budget sm{32*mib},owners[2]{memory_budget{64*mib},memory_budget{64*mib}},scratch{64*mib};
 graph source;build_fixture(f,sm,source,err);
 dag_fitch_chart charts[2];dag_fitch_chart_metrics m[2]{};
 const uint64_t terminals[]{2,3,4,5};
 dag_fitch_chart_pattern_descriptor patterns[columns-1]{};uint8_t masks[4*(columns-1)]{};
 for(size_t p=0;p<columns-1;++p){
  patterns[p]={p,p+1,1+uint64_t(p==64),2};
  for(size_t t=0;t<4;++t)masks[4*p+t]=seq[1+t][p]=='G'?4:3;
 }
 // A mixed tie including the reference, a non-reference optimum and a
 // physical disagreement that contributes twice through the class weight.
 masks[0]=6;masks[1]=6;masks[2]=6;masks[4*64]=3;masks[4*64+1]=3;masks[4*64+2]=3;
 uint64_t active[6]{};for(size_t i=0;i<6;++i)active[i]=source.topological[i];
 dag_fitch_chart_profile_basis basis{active,6,
   terminals,4,masks,sizeof(masks),patterns,columns-1,17};
 auto limits=chart_limits();limits.max_patterns=columns;
 for(size_t i=0;i<2;++i){
  limits.sparse_profiles=i!=0;
  if(typed)require(charts[i].initialize_profiles(source,owners[i],scratch,limits,basis,m[i],err),err);
  else require(charts[i].initialize(source,source,owners[i],scratch,limits,m[i],err),err);
  NC_CHECK(m[i].seed_mask_payload_upper_available&&m[i].seed_mask_payload_upper==m[i].patterns*(i?5:1));
  require(charts[i].solve(scratch,m[i],err),err);
  NC_CHECK(m[i].completed&&m[i].optimal);
 }
 NC_CHECK(m[0].best_score==m[1].best_score&&m[0].relaxed_lower_bound==m[1].relaxed_lower_bound);
 NC_CHECK(m[1].sparse_join_products&&m[1].patterns==(typed?columns-1:13));
 for(uint64_t n=1;n<source.nodes.size();++n)for(uint64_t first=0;first<m[1].patterns;first+=3){
  dag_fitch_chart_profile_cell cells[2][3]{};size_t copied[2]{};
  for(size_t i=0;i<2;++i)require(charts[i].copy_profile(n,0,first,cells[i],3,copied[i],err),err);
  NC_CHECK(copied[0]==copied[1]);
  for(size_t i=0;i<copied[0];++i)NC_CHECK(cells[0][i].mask==cells[1][i].mask);
 }
 memory_budget capped_owner{64*mib};dag_fitch_chart capped;dag_fitch_chart_metrics interrupted{};
 limits.max_work=m[1].work-1;
 if(typed)require(capped.initialize_profiles(source,capped_owner,scratch,limits,basis,interrupted,err),err);
 else require(capped.initialize(source,source,capped_owner,scratch,limits,interrupted,err),err);
 require(capped.solve(scratch,interrupted,err),err);
 NC_CHECK(interrupted.stop==dag_fitch_chart_stop::work_limit&&interrupted.work<=limits.max_work&&
          interrupted.witness_available&&!interrupted.completed&&!interrupted.optimal);
}
void sparse_cases(){
 sparse_pages(false);sparse_pages(true);
 stage="mixed-density-weighted-sparse-profiles-and-exterior";
 const auto f=quartet("weighted mixed rows","ACGTAAAAAAAAAA","ACGTCAAACCAACC",
                      "ACGTACAACAAACA","ACGTAACAACGAAC","ACGTAAACAAAGAA");
 sparse_parity(f,false,true);sparse_parity(f,true,true);sparse_parity(f,false,false);
 stage="sparse-twelve-way-star";
 fixture star{"wide star","ACGTACGTACGT",14};
 char seq[12][13]{},names[12][2]{};add(star,0,1,0);
 for(size_t i=0;i<12;++i){
  memcpy(seq[i],star.reference,12);seq[i][i]=star.reference[(i+1)%4];
  names[i][0]=char('a'+i);star.names[2+i]=names[i];star.states[2+i]=seq[i];add(star,1,2+i,i);
 }
 sparse_parity(star,false,true);
 stage="sparse-append-and-cheaper-replacement";
 auto padded=[](unsigned version){
  auto g=six_stage(version);g.reference="AAACGT";
  for(size_t i=1;i<g.node_count;++i)if(g.states[i])
   g.states[i]=g.states[i][0]=='C'?"CCACGT":g.states[i][1]=='C'?"ACACGT":"AAACGT";
  return g;
 };
 const auto old=padded(1),next=padded(2);
 memory_budget sm{32*mib},nm{32*mib},owner{64*mib},scratch{64*mib};
 graph source,enlarged;error err{};build_fixture(old,sm,source,err);build_fixture(next,nm,enlarged,err);
 dag_fitch_chart chart;dag_fitch_chart_metrics m{};auto limits=chart_limits();limits.sparse_profiles=true;
 require(chart.initialize(source,source,owner,scratch,limits,m,err),err);
 require(chart.solve(scratch,m,err),err);compare_cold(chart,old,source,true,scratch,err);
 require(chart.extend_source(enlarged,scratch,{},m,err),err);pending(m,4);
 require(chart.solve(scratch,m,err),err);
 NC_CHECK(m.sparse_join_products&&m.extension.cheaper_rows);
 compare_cold(chart,next,enlarged,true,scratch,err);
}
}
namespace {
// Optional arithmetic audit. One zero-terminated stream of (inside << 4 |
// outside) bytes per distinct histogram. At a 12-way star each allowed
// state can receive exactly 12 / popcount(inside) singleton votes.
uint64_t exterior_toll(const uint8_t* pairs,size_t n){
 constexpr size_t padding=72,capacity=1024;
 NC_CHECK(n<=capacity);
 char letters[13][capacity+padding+1]{},names[12][2]{};
 uint8_t exterior[capacity+padding]{};
 fixture f{"numerical one-port replay",letters[0],14};add(f,0,1,0);
 for(size_t t=0;t<12;++t){
  names[t][0]=char('a'+t);f.names[t+2]=names[t];f.states[t+2]=letters[t+1];add(f,1,t+2,t);
 }
 // Independent singleton changes force sparse storage without changing any
 // variable class. Their known baseline is padding and the first costs one
 // additional exterior mismatch even when there are no changed coordinates.
 constexpr char dna[]="ACGT";
 for(size_t p=0;p<padding;++p){
  const auto ref=1+p/36;
  for(auto& row:letters)row[p]=dna[ref];
  letters[1+p%12][p]=dna[(ref+1+(p/12)%3)%4];
  exterior[p]=p?uint8_t(1u<<ref):1;
 }
 uint64_t baseline=padding;
 for(size_t i=0;i<n;++i){
  const auto p=padding+i;const unsigned mask=pairs[i]>>4;
  exterior[p]=pairs[i]&15;NC_CHECK(mask&&exterior[p]);
  const auto votes=12/unsigned(__builtin_popcount(mask));baseline+=12-votes;
  letters[0][p]='A';size_t next=1;
  for(unsigned k=0;k<4;++k)if(mask&(1u<<k))for(unsigned j=0;j<votes;++j)letters[next++][p]=dna[k];
 }
 memory_budget sm{8*mib},owner{8*mib},scratch{8*mib};
 graph source;error err{};build_fixture(f,sm,source,err);
 dag_fitch_chart chart;dag_fitch_chart_metrics m{};
 auto limits=chart_limits(false);limits.max_patterns=padding+15;limits.sparse_profiles=true;
 require(chart.initialize(source,source,owner,scratch,limits,{exterior,padding+n,0},m,err),err);
 require(chart.solve(scratch,m,err),err);
 NC_CHECK(m.optimal&&m.sparse_join_products&&!m.dense_join_products&&!m.sparse_to_dense&&
          m.closure_gap>=1&&m.best_score==baseline+m.closure_gap);
 return m.closure_gap-1;
}
void exterior_panels(){
 stage="fixed-exterior-histogram-stream";
 uint8_t pairs[1024]{};size_t n{};
 for(int c;(c=getchar())!=EOF;){
  if(c){NC_CHECK(n<sizeof(pairs));pairs[n++]=uint8_t(c);}
  else {printf("%llu\n",static_cast<unsigned long long>(exterior_toll(pairs,n)));n=0;}
 }
 NC_CHECK(!n&&!ferror(stdin));
}
}
namespace {
void dispatch_cases(){
 stage="compressed-terminal-support-and-exterior";
 // Five changed original entries, only three distinct terminal/class pairs.
 // Duplicate columns have different exterior masks. Seven retained classes.
 const auto f=quartet("dispatch","ACGTAAAAAA","ACGTCAAACC","ACGTACAAAA","ACGTAACAAA","ACGTAAAAAA");
 error err{};memory_budget sm{32*mib},scratch{32*mib};
 graph source;build_fixture(f,sm,source,err);
 const uint8_t outside[]{4,4,8,2,2,1,1,1,3,8};
 auto limits=chart_limits();limits.adaptive_profiles=true;
 for(unsigned fixed=0;fixed<2;++fixed){
  memory_budget owners[3]{memory_budget{32*mib},memory_budget{32*mib},memory_budget{32*mib}};
  dag_fitch_chart charts[3];dag_fitch_chart_metrics m[3]{};
  for(unsigned i=0;i<3;++i){
   auto p=limits;p.adaptive_profiles=i!=0;p.sparse_profiles=i==2;
   if(fixed)require(charts[i].initialize(source,source,owners[i],scratch,p,{outside,sizeof(outside),7},m[i],err),err);
   else require(charts[i].initialize(source,source,owners[i],scratch,p,m[i],err),err);
   require(charts[i].solve(scratch,m[i],err),err);
   NC_CHECK(m[i].completed&&m[i].optimal&&m[i].patterns==7&&m[i].observation_entries==5);
   NC_CHECK(m[i].adaptive_profiles==(i==1)&&m[i].sparse_profiles==(i!=0));
   NC_CHECK(m[i].best_score==m[0].best_score&&m[i].closure_gap==m[0].closure_gap);
   if(i)warm_cold_profiles(charts[i],charts[0],f,err);
  }
  NC_CHECK(m[1].work==m[2].work+1&&m[1].owner_peak_bytes==m[2].owner_peak_bytes);
 }
 stage="dispatch-fixed-across-additive-repair";
 auto next=f;next.node_count=12;
 add(next,0,11,0);for(size_t i=0;i<4;++i)add(next,11,7+i,i);
 memory_budget nm{32*mib},warm_memory{32*mib},cold_memory{32*mib};
 graph enlarged;build_fixture(next,nm,enlarged,err);
 dag_fitch_chart warm,cold;dag_fitch_chart_metrics a{},b{};
 require(warm.initialize(source,source,warm_memory,scratch,limits,a,err),err);
 require(warm.solve(scratch,a,err),err);NC_CHECK(a.sparse_profiles);
 require(warm.extend_source(enlarged,scratch,{},a,err),err);
 require(warm.solve(scratch,a,err),err);
 // The new four-way production adds a vote plane to the cold estimate.
 // Retained slices stay valid in the old owner, even across a policy change.
 require(cold.initialize(enlarged,enlarged,cold_memory,scratch,limits,b,err),err);
 require(cold.solve(scratch,b,err),err);
 NC_CHECK(a.adaptive_profiles&&a.sparse_profiles&&b.adaptive_profiles&&!b.sparse_profiles);
 complete(next,a,true);complete(next,b,true);warm_cold_profiles(warm,cold,next,err);
 compare_cold(warm,next,enlarged,true,scratch,err);
 stage="typed-dispatch-density-threshold-and-lifetime-work";
 uint64_t active[11]{};for(size_t i=0;i<11;++i)active[i]=source.topological[i];
 const uint64_t terminals[]{7,8,9,10};
 dag_fitch_chart_pattern_descriptor patterns[8]{};uint8_t masks[8*4]{};
 for(size_t p=0;p<8;++p){
  const auto ref=base(f.reference[p]);patterns[p]={p,p+1,1,ref};
  for(size_t t=0;t<4;++t)masks[4*p+t]=uint8_t(1u<<ref);
 }
 dag_fitch_chart_profile_basis basis{active,11,terminals,4,masks,sizeof(masks),patterns,8,19};
 for(size_t t=0;t<4;++t)masks[4*(t+4)+t]=3;
 for(unsigned extra=0;extra<2;++extra){
  if(extra)masks[4*4+1]=2;
  memory_budget auto_memory{32*mib},forced_memory{32*mib},limited_memory{32*mib};
  dag_fitch_chart adaptive,forced,limited;dag_fitch_chart_metrics x{},y{},z{};
  auto control=limits;control.adaptive_profiles=false;control.sparse_profiles=!extra;
  require(adaptive.initialize_profiles(source,auto_memory,scratch,limits,basis,x,err),err);
  require(forced.initialize_profiles(source,forced_memory,scratch,control,basis,y,err),err);
  NC_CHECK(x.adaptive_profiles&&x.sparse_profiles==!extra&&x.work==y.work+sizeof(masks)+1);
  auto capped=limits;capped.max_work=x.work-1;
  require(limited.initialize_profiles(source,limited_memory,scratch,capped,basis,z,err),err);
  NC_CHECK(!z.initialized&&z.stop==dag_fitch_chart_stop::work_limit&&!z.witness_available);
  require(adaptive.solve(scratch,x,err),err);require(forced.solve(scratch,y,err),err);
  NC_CHECK(x.optimal&&y.optimal&&x.best_score==y.best_score&&x.work==y.work+sizeof(masks)+1);
 }
}
}
int main(int argc,char** argv){if(argc==2&&!strcmp(argv[1],"--exterior-histograms")){exterior_panels();return 0;}if(argc==8&&!strcmp(argv[1],"--write-fixtures")){incremental_original::write_fixtures(argv+2);return 0;}if(argc==5&&!strcmp(argv[1],"--verify")){char* end{};const auto value=strtoull(argv[4],&end,10);NC_CHECK(end&&!*end);incremental_original::verify_output(argv[2],argv[3],value);return 0;}if(argc==4&&!strcmp(argv[1],"--verify-whole")){char* end{};const auto value=strtoull(argv[3],&end,10);NC_CHECK(end&&!*end);incremental_original::verify_output(argv[2],nullptr,value);return 0;}NC_CHECK(argc==1);dispatch_cases();sparse_cases();profile_proofs();sequence(false,false,true);sequence(false,false,false);pair_case(parent_family(1,true,true),parent_family(2,true,true),false);batched_and_neutral();unchanged_and_separate_observations();puts("independent incremental Source profile repair passed");return 0;}
