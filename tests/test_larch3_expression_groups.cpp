// The compiled consumer recognizes eighteen keywords with bounded descriptions.
#include "../src/larch3_grammar.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace {
namespace g=ckit::grammar;
namespace l=ogi_phylo::larch3::grammar_detail;
[[noreturn]] void failed(const char* s,int line){fprintf(stderr,"expression groups:%d %s\n",line,s);abort();}
#define CHECK(v) do{if(!(v))failed(#v,__LINE__);}while(false)
static_assert(g::max_alternatives==16&&g::max_captures==8);
static_assert(sizeof(ckit::fact_value{}.words)/sizeof(uint64_t)==16);
static_assert(uint64_t(l::object_query::rs_part_joint3)==23&&uint64_t(l::object_query::rs_part_bnb_cached_early3)==24);
static_assert(uint64_t(l::object_query::rs_part_bnb3)==25&&uint64_t(l::object_query::rs_part_bnb_cached3)==26);
struct example{const char* source;const char* roles;uint64_t kind,query,number_word,count_word;uint16_t action;};
constexpr example cases[]{
  {"sample(out,tree,1,2);","NNEE",5,0,6,5,0},
  {"sample_batch(out,tree,1,2,3);","NNEEE",17,0,6,5,2},
  {"extract(out,tree,1);","NNE",20,0,6,5,0},
  {"extract_many(out,tree,1,2,3,4);","NNEEEE",22,0,6,5,1},
  {"rs_context(tree,1);","NE",2,9,6,5,3},
  {"rs_context_envelopes(tree,1,grammar,2,3);","NENEE",2,10,6,5,0},
  {"rs_context_optimize(out,tree,1,grammar,2,3);","NNENEE",2,12,7,10,4},
  {"rs_spr_descent(out,tree,1);","NNE",2,16,6,5,0},
  {"rs_spr_descent_reuse(out,tree,1,2);","NNEE",2,17,6,5,0},
  {"rs_part_display(out,tree,7,s0,s1,1,2);","NNENNEE",2,18,9,12,5},
  {"rs_part_joint(out,tree,7,s0,s1);","NNENN",2,19,9,12,5},
  {"rs_part_bnb(out,tree,7,s0,s1);","NNENN",2,20,9,12,5},
  {"rs_part_bnb_cached(out,tree,7,s0,s1);","NNENN",2,21,9,12,5},
  {"rs_part_bnb_cached_early(out,tree,7,s0,s1);","NNENN",2,22,9,12,5},
  {"rs_part_joint3(out,tree,7,s0,s1,s2);","NNENNN",2,23,11,12,6},
  {"rs_part_bnb_cached_early3(out,tree,7,s0,s1,s2);","NNENNN",2,24,11,12,6},
  {"rs_part_bnb3(out,tree,7,s0,s1,s2);","NNENNN",2,25,11,12,6},
  {"rs_part_bnb_cached3(out,tree,7,s0,s1,s2);","NNENNN",2,26,11,12,6}
};
static_assert(sizeof cases/sizeof *cases==18);
struct fixture{
  bool meaning{},empty_range{},null_names{},base{};size_t capacity{5},extra_reads{},prefill{},actions{7};
  l::expression_command_syntax parsed{};g::token_range names[5]{};g::status outcome{};
  g::native_result result{g::native_result::ready};uint64_t calls{},action{};
};
ckit::region_handle find(const ckit::graph& graph,const char* name){
  for(size_t i=0;i<graph.region_count();++i){const auto owner=graph.region(i).handle;
    if(ckit::equal(graph.token_text(graph.region_token(owner,0)),ckit::literal(name)))return owner;}return {};
}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,
    size_t count,ckit::fact_value& out,ckit::diagnostic& error) noexcept{
  auto& f=*static_cast<fixture*>(opaque);CHECK(count==2&&inputs);++f.calls;f.action=action;
  out.words[14]=inputs[1].words[14]+7;
  if(f.result==g::native_result::error)memcpy(error.message,"expression group selected leaf",31);return f.result;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept{
  auto& f=*static_cast<fixture*>(opaque);
  if(!f.meaning){size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
    f.outcome=l::recognize_expression_command(c,0,f.empty_range?0:end,f.parsed,f.null_names?nullptr:f.names,f.capacity);return;}
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("stable"))){CHECK(d.emit(0x737461626c650018ULL,{}));return;}
  for(size_t i=0;i<f.extra_reads;++i)c.read({},0x6578707267720000ULL+i);
  for(size_t i=0;i<f.prefill;++i)CHECK(d.emit(0x70726566696c0000ULL+i,{}));
  ckit::region_handle prior{};for(size_t i=0;i<c.owner().region_count();++i){const auto owner=c.owner().region(i).handle;
    if(owner==c.subject().handle)break;prior=owner;}
  const g::input_binding bindings[]{{c.subject().handle,true},{prior,bool(prior)}};
  f.outcome=g::apply(f.base?l::expression_command_semantics():l::rs_context_semantics(),{bindings,2,{},leaf,&f,f.actions},c,d);
}
ckit::options options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;
  o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
uint32_t install(ckit::graph& graph,fixture& f,const char* source){uint32_t id{};
  CHECK(graph.valid()&&graph.add_rule({0x6578707267720018ULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(source))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle owner){ckit::delta d;
  CHECK(graph.prepare(id,owner,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);}
size_t count_role(const char* roles,char wanted){size_t n{};for(;*roles;++roles)n+=*roles==wanted;return n;}
ckit::fact_value syntax(const example& e){ckit::fact_value v{};for(size_t i=0;i<16;++i)v.words[i]=100+i;
  v.words[0]=e.kind;v.words[e.count_word]=count_role(e.roles,'E');v.words[13]=e.query;v.words[14]=0;v.words[15]=0;return v;}
void publish(ckit::graph& graph,ckit::region_handle owner,const ckit::fact_value& v){
  CHECK(graph.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);}
void all_whole_roles(){
  for(const auto& e:cases){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,e.source);
    const auto owner=graph.region(0).handle;commit(graph,id,owner);const auto& p=f.parsed;
    CHECK(f.outcome==g::status::matched&&p.kind==e.kind&&uint64_t(p.query)==e.query);
    CHECK(p.candidates==(uint64_t{1}<<(e.kind-1))&&p.name_count==count_role(e.roles,'N')&&
      p.number_count==count_role(e.roles,'E')&&p.number_word==e.number_word&&p.count_word==e.count_word);
    CHECK(p.arguments.count==strlen(e.roles));size_t name{},number{};
    for(size_t arg=0;e.roles[arg];++arg){const auto range=e.roles[arg]=='N'?f.names[name++]:p.expressions[number++];
      CHECK(range.present&&range.begin==2+2*arg&&range.end==3+2*arg&&
        range.begin==p.arguments.ranges[arg].begin&&range.end==p.arguments.ranges[arg].end);}
    const auto wrapper=graph.grammarlet(owner,p.arguments.wrapper.index);
    CHECK(wrapper.handle==p.arguments.wrapper&&wrapper.handle.owner==owner&&wrapper.closed&&
      wrapper.kind==ckit::grammarlet_kind::parentheses&&wrapper.first_token==1&&wrapper.token_count==2*strlen(e.roles)+1);
    CHECK(!graph.fact(owner,l::syntax_key).present&&!graph.fact(owner,l::command_key).present);
    CHECK(strncmp(l::expression_command_signature(e.kind,l::object_query(e.query)),"expected ",9)==0);
  }
  fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,"rs_part_bnb_cached3(out,tree,(1+\n2)*3,s0,s1,s2);");
  const auto owner=graph.region(0).handle;commit(graph,id,owner);
  CHECK(f.outcome==g::status::matched&&f.parsed.expressions[0].begin==6&&f.parsed.expressions[0].end==14);
  CHECK(graph.region_token(owner,9).kind==ckit::token_kind::newline);
  const auto retired=f.parsed.arguments.wrapper.owner;
  CHECK(graph.replace(0,19,ckit::literal("rs_part_bnb3"))==ckit::result::ok&&!graph.contains(retired));
}
void role_errors(){
  for(const auto& e:cases){char keyword[80]{};const auto length=size_t(strchr(e.source,'(')-e.source);
    CHECK(length<sizeof keyword);memcpy(keyword,e.source,length);char command[256]{};
    snprintf(command,sizeof command,"%s();",keyword);fixture f{};ckit::graph graph{options()};
    const auto id=install(graph,f,command);commit(graph,id,graph.region(0).handle);CHECK(f.outcome==g::status::native_error);}
  const char* malformed[]{"rs_part_bnb3(out,tree,7,s0,s1);","rs_part_bnb_cached3(out,tree,7,s0,s1,s2,extra);",
    "rs_part_bnb3(\"out\",tree,7,s0,s1,s2);","rs_part_bnb_cached3(out,tree,7,s0,s1,(s2));",
    "rs_part_bnb3(out,tree,7,s0,s1,s2) junk;"};
  for(auto source:malformed){fixture f{};ckit::graph graph{options()};const auto id=install(graph,f,source);
    commit(graph,id,graph.region(0).handle);CHECK(f.outcome==g::status::native_error);}
  for(unsigned variant=0;variant<4;++variant){fixture f{};f.capacity=variant==0?4:5;f.null_names=variant==1;f.empty_range=variant==2;
    ckit::graph graph{options()};const auto id=install(graph,f,variant==3?"unrelated(out,tree,7,s0,s1,s2);":cases[16].source);
    commit(graph,id,graph.region(0).handle);CHECK(f.outcome==(variant<2?g::status::invalid:variant==2?g::status::need_input:g::status::no_match));}
}
void all_semantics(){
  for(const auto& e:cases){fixture f{};f.meaning=true;f.base=e.query==0;ckit::graph graph{options()};
    const auto id=install(graph,f,"use;");const auto owner=find(graph,"use");const auto input=syntax(e);
    publish(graph,owner,input);commit(graph,id,owner);const auto output=graph.fact(owner,l::command_key);
    CHECK(f.outcome==g::status::matched&&f.calls==1&&f.action==e.action&&output.present);
    for(size_t word=0;word<16;++word)CHECK(output.value.words[word]==(word==14?7:input.words[word]));
    CHECK(graph.counters().live_facts==2);
  }
  for(size_t at=14;at<18;++at)for(unsigned variant=0;variant<5;++variant){fixture f{};f.meaning=true;
    ckit::graph graph{options()};const auto id=install(graph,f,"use;");const auto owner=find(graph,"use");auto input=syntax(cases[at]);
    if(variant<3)input.words[12]=variant==0?0:variant==1?2:__UINT64_MAX__;
    if(variant==3)input.words[15]=1;if(variant==4)input.words[0]=1;
    publish(graph,owner,input);commit(graph,id,owner);CHECK(f.outcome==g::status::no_match&&!f.calls&&!graph.fact(owner,l::command_key).present);}
}
void semantic_failures(){
  for(size_t at=14;at<18;++at)for(unsigned mode=0;mode<4;++mode){fixture f{};f.meaning=true;
    if(mode<2)f.result=mode?g::native_result::error:g::native_result::blocked;
    if(mode==2)f.actions=6;if(mode==3)f.prefill=ckit::delta::max_outputs;
    ckit::graph graph{options()};const auto id=install(graph,f,"use;");const auto owner=find(graph,"use");
    publish(graph,owner,syntax(cases[at]));commit(graph,id,owner);
    CHECK(f.outcome==(mode==0?g::status::blocked:mode==1?g::status::native_error:mode==2?g::status::invalid:g::status::exhausted));
    CHECK(f.calls==(mode==2?0:1)&&!graph.fact(owner,l::command_key).present);
  }
}
void dependencies(uint32_t workers,size_t at){fixture f{};f.meaning=true;ckit::graph graph{options()};
  const auto id=install(graph,f,"prior; use(one); stable;");const auto prior=find(graph,"prior"),owner=find(graph,"use"),stable=find(graph,"stable");
  commit(graph,id,owner);CHECK(f.outcome==g::status::blocked&&!f.calls);publish(graph,owner,syntax(cases[at]));
  commit(graph,id,owner);CHECK(f.outcome==g::status::blocked&&!f.calls);ckit::delta missing;
  CHECK(graph.prepare(id,owner,missing)==ckit::result::ok&&graph.publish_fact(prior,l::command_key,{})==ckit::result::ok);
  CHECK(graph.commit(missing)==ckit::result::stale);commit(graph,id,owner);CHECK(f.calls==1&&graph.fact(owner,l::command_key).value.words[14]==7);
  ckit::delta old;CHECK(graph.prepare(id,owner,old)==ckit::result::ok);ckit::fact_value changed{};changed.words[14]=40;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok&&graph.commit(old)==ckit::result::stale);
  CHECK(!graph.fact(owner,l::command_key).present&&graph.run(workers).status==ckit::result::ok);
  CHECK(graph.fact(owner,l::command_key).value.words[14]==47);
  const auto calls=graph.counters().rule_calls,version=graph.fact(owner,l::command_key).version,stable_version=graph.fact(stable,0x737461626c650018ULL).version;
  CHECK(graph.run(workers).status==ckit::result::ok&&graph.counters().rule_calls==calls&&graph.fact(owner,l::command_key).version==version);
  ckit::delta source;CHECK(graph.prepare(id,owner,source)==ckit::result::ok);const auto spelling=graph.region_token(owner,2).source;
  CHECK(graph.replace(spelling.begin,spelling.end-spelling.begin,ckit::literal("two"))==ckit::result::ok&&graph.commit(source)==ckit::result::stale);
  const auto edited=find(graph,"use");publish(graph,edited,syntax(cases[at]));CHECK(graph.run(workers).status==ckit::result::ok&&graph.fact(edited,l::command_key).present);
  CHECK(graph.contains(stable)&&graph.fact(stable,0x737461626c650018ULL).version==stable_version);
}
void exact_read_budget(){for(size_t extra=22;extra<=23;++extra){fixture f{};f.meaning=true;f.extra_reads=extra;
  ckit::graph graph{options()};const auto id=install(graph,f,"prior; use;");const auto owner=find(graph,"use");publish(graph,owner,syntax(cases[17]));
  CHECK(graph.publish_fact(find(graph,"prior"),l::command_key,{})==ckit::result::ok);ckit::delta d;
  const auto expected=extra==22?ckit::result::ok:ckit::result::exhausted;
  CHECK(graph.prepare(id,owner,d)==expected&&graph.commit(d)==expected&&f.calls==1&&graph.fact(owner,l::command_key).present==(extra==22));}}
void matcher_contract(){
  // The immutable production 9/5/4 groups and unique selector are also reviewed
  // in campaign static evidence. This tests existing matcher limits/statuses.
  const g::atom keyword{g::atom_kind::literal,ckit::literal("keyword")};
  g::production rules[17]{};for(unsigned i=0;i<17;++i)rules[i]={i+1,0,&keyword,1};
  const g::token_view token{ckit::token_kind::identifier,ckit::literal("keyword")};
  const g::token_stream stream{&token,1,[](const void* p,size_t) noexcept{return *static_cast<const g::token_view*>(p);}};
  g::syntax_matches output{};output.count=3;output.matches[0].id=99;
  CHECK(g::match({rules,17,false},stream,0,1,output)==g::status::invalid&&output.count==3&&output.matches[0].id==99);
  CHECK(g::match({rules,1,false},stream,0,1,output,{},0)==g::status::exhausted&&output.count==3&&output.matches[0].id==99);
  CHECK(g::match({rules,1,false},stream,0,0,output)==g::status::need_input&&!output.count);
  CHECK(g::match({rules,16,false},stream,0,1,output)==g::status::matched&&output.count==16);
  CHECK(output.matches[0].id==1&&output.matches[15].id==16);
}
}
int main(){all_whole_roles();role_errors();all_semantics();semantic_failures();matcher_contract();exact_read_budget();
  for(size_t at=14;at<18;++at){dependencies(1,at);dependencies(4,at);}
  puts("eighteen expression keywords, original captures, exact facts/actions and bounded dependency semantics checked");}
