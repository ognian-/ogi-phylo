// Isolated helper facts test authored roles/meaning, not the complete frontend.
// Actual CLI regressions separately pin syntax-before-fold and scientific work.
#include "../src/larch3_grammar.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
namespace g=ckit::grammar;
namespace l=ogi_phylo::larch3::grammar_detail;
[[noreturn]] void failed(const char* s,int line){fprintf(stderr,"remaining grammar:%d: %s\n",line,s);abort();}
#define CHECK(v) do {if(!(v))failed(#v,__LINE__);} while(false)
struct fixture {
  bool meaning{};
  l::remaining_command_syntax parsed{};
  g::status outcome{};
  g::native_result result{g::native_result::ready};
  uint64_t calls{},action{};
  size_t extra_reads{};
};
ckit::region_handle find(ckit::graph const& graph,const char* text){
  for(size_t i=0;i<graph.region_count();++i){auto owner=graph.region(i).handle;
    if(ckit::equal(graph.token_text(graph.region_token(owner,0)),ckit::literal(text)))return owner;}
  return {};
}
g::native_result leaf(ckit::context&,void* opaque,uint16_t action,
    ckit::fact_value const* inputs,size_t count,ckit::fact_value& out,ckit::diagnostic& error) noexcept {
  auto& f=*static_cast<fixture*>(opaque);CHECK(inputs && count==2);
  ++f.calls;f.action=action;out.words[14]=inputs[1].words[14]+11;
  if(f.result==g::native_result::error)memcpy(error.message,"remaining selected leaf",24);
  return f.result;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& f=*static_cast<fixture*>(opaque);
  if(!f.meaning){size_t end=c.token_count();
    while(end && c.token_at(end-1).kind==ckit::token_kind::newline)--end;
    if(end && ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
    f.outcome=l::recognize_remaining_command(c,0,end,f.parsed);return;}
  if(ckit::equal(c.text(c.token_at(0)),ckit::literal("prior")))return;
  for(size_t i=0;i<f.extra_reads;++i)c.read({},0x72656d61696e0000ULL+i);
  ckit::region_handle previous{};
  for(size_t i=0;i<c.owner().region_count();++i){auto at=c.owner().region(i).handle;
    if(at==c.subject().handle)break;previous=at;}
  const g::input_binding inputs[]{{c.subject().handle,true},{previous,bool(previous)}};
  f.outcome=g::apply(l::remaining_command_semantics(),{inputs,2,{},leaf,&f,6},c,d);
}
ckit::options options(){ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;
  o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;}
uint32_t install(ckit::graph& graph,fixture& f,const char* text){uint32_t id{};
  CHECK(graph.valid() && graph.add_rule({0x72656d6772616d6dULL,rule,&f},&id)==ckit::result::ok);
  CHECK(graph.set_source(ckit::literal(text))==ckit::result::ok);return id;}
void commit(ckit::graph& graph,uint32_t id,ckit::region_handle owner){ckit::delta d;
  CHECK(graph.prepare(id,owner,d)==ckit::result::ok && graph.commit(d)==ckit::result::ok);}
struct example {const char* text;const char* roles;uint64_t kind,names,numbers,number_word,count_word;};
const example cases[]{
  {"spr(p,1,2,3,a);","NEEEN",18,2,3,11,15},
  {"spr(p,1,2,3,a,b);","NEEENN",18,3,3,11,15},
  {"spr(p,1,2,3,a,b,c);","NEEENNN",18,4,3,11,15},
  {"spr(p,1,2,3,a,b,c,d);","NEEENNNN",18,5,3,11,15},
  {"begin(run,tree,1,2,3,4,1,1,9);","NNEEEEEEE",6,2,7,6,5},
  {"clades(tree,1,2,9,5,4);","NEEEEE",10,1,5,6,5},
  {"merge_clade(o,p,8,f);","NNEN",23,3,1,7,g::no_input},
  {"merge_clades(o,p,8,f);","NNEN",24,3,1,11,15},
  {"merge_clades(o,p,8,f,9,g);","NNENEN",24,4,2,11,15},
  {"merge_clades(o,p,8,f,9,g,10,h);","NNENENEN",24,5,3,11,15},
  {"merge_clades_into(o,b,p,8,f);","NNNEN",25,4,1,11,15},
  {"merge_clades_into(o,b,p,8,f,9,g);","NNNENEN",25,5,2,11,15}
};
void whole_roles(){for(auto const& e:cases){fixture f{};ckit::graph graph{options()};
  const auto id=install(graph,f,e.text);const auto owner=graph.region(0).handle;commit(graph,id,owner);
  const auto& p=f.parsed;const auto count=strlen(e.roles);
  CHECK(f.outcome==g::status::matched && p.kind==e.kind && p.candidates==(uint64_t{1}<<(e.kind-1)));
  CHECK(p.arguments.count==count && p.name_count==e.names && p.number_count==e.numbers &&
    p.number_word==e.number_word && p.count_word==e.count_word && p.first_bad_name==9);
  size_t names{},numbers{};
  for(size_t i=0;i<count;++i){const bool name=e.roles[i]=='N';
    CHECK(p.roles[i]==(name?l::command_role::name:l::command_role::number));
    const auto range=name?p.names[names]:p.expressions[numbers];
    const auto argument=name?p.name_arguments[names++]:p.expression_arguments[numbers++];
    CHECK(argument==i && range.present && range.begin==2+2*i && range.end==3+2*i);}
  const auto wrapper=graph.grammarlet(owner,p.arguments.wrapper.index);
  CHECK(wrapper.handle==p.arguments.wrapper && wrapper.handle.owner==owner && wrapper.closed &&
    wrapper.kind==ckit::grammarlet_kind::parentheses && wrapper.first_token==1 && wrapper.token_count==2*count+1);
  CHECK(!graph.fact(owner,l::syntax_key).present && !graph.fact(owner,l::command_key).present);
}}
void staging(){
  fixture f{};ckit::graph graph{options()};
  const auto id=install(graph,f,"begin(run,tree,(1+\n2),2,3,4,1,1,9);");const auto owner=graph.region(0).handle;
  commit(graph,id,owner);CHECK(f.outcome==g::status::matched && f.parsed.arguments.count==9);
  CHECK(f.parsed.expressions[0].begin==6 && f.parsed.expressions[0].end==12 && f.parsed.expression_arguments[0]==2);
  CHECK(graph.region_token(owner,9).kind==ckit::token_kind::newline);
  const auto wrapper=graph.grammarlet(owner,f.parsed.arguments.wrapper.index);
  CHECK(wrapper.first_token==1 && wrapper.token_count==24 && wrapper.parent);
  const auto retired=f.parsed.arguments.wrapper.owner;
  CHECK(graph.replace(0,5,ckit::literal("other"))==ckit::result::ok && !graph.contains(retired));
  const char* staged[]{"spr(p,1+,0,1,(tree));","merge_clade(out,parent,1+,(frag));"};
  const size_t bad[]{4,3};
  for(size_t i=0;i<2;++i){fixture q{};ckit::graph g2{options()};const auto r=install(g2,q,staged[i]);
    commit(g2,r,g2.region(0).handle);CHECK(q.outcome==g::status::matched && q.parsed.first_bad_name==bad[i]);
    CHECK(q.parsed.expression_arguments[0]<q.parsed.first_bad_name);}
  const char* malformed[]{"spr(p,1,2,3);","begin(r,t,1,2,3,4,1,1);","clades(t,1,2,3,4);",
    "merge_clades(o,p,1,f,2);","merge_clades_into(o,b,p,1,f,2);","merge_clade(o,p,,f);"};
  for(auto text:malformed){fixture q{};ckit::graph g2{options()};const auto r=install(g2,q,text);
    commit(g2,r,g2.region(0).handle);CHECK(q.outcome==g::status::native_error);}
  fixture unrelated{};ckit::graph g2{options()};const auto r=install(g2,unrelated,"sample(a,b,1,2);");
  commit(g2,r,g2.region(0).handle);CHECK(unrelated.outcome==g::status::no_match);
}
ckit::fact_value input(example const& e){ckit::fact_value v{};for(size_t i=0;i<16;++i)v.words[i]=100+i;
  v.words[0]=e.kind;v.words[15]=0; // Reserved unless the real layout stores NAME count here.
  if(e.count_word!=g::no_input)v.words[e.count_word]=e.count_word==15?e.names:e.numbers;return v;}
void publish(ckit::graph& graph,ckit::region_handle owner,ckit::fact_value const& v){
  CHECK(graph.publish_fact(owner,l::syntax_key,v,ckit::fact_domain::syntax)==ckit::result::ok);}
void meanings(){for(auto const& e:cases){fixture f{};f.meaning=true;ckit::graph graph{options()};
  const auto id=install(graph,f,"use;");const auto owner=find(graph,"use");const auto v=input(e);
  publish(graph,owner,v);commit(graph,id,owner);const auto output=graph.fact(owner,l::command_key);
  const auto action=e.kind==18?0:e.kind==6?1:e.kind==10?2:e.kind==23?3:e.kind==24?4:5;
  CHECK(f.outcome==g::status::matched && output.present && f.calls==1 && f.action==uint64_t(action));
  for(size_t i=0;i<16;++i)CHECK(output.value.words[i]==(i==14?11:v.words[i]));}
  const uint64_t rejected[][3]{{18,15,1},{18,15,6},{6,5,6},{10,5,4},{23,15,1},{24,15,2},{24,15,6},{25,15,3},{25,15,6},{1,5,7}};
  for(auto const& e:rejected){fixture f{};f.meaning=true;ckit::graph graph{options()};const auto id=install(graph,f,"use;");
    const auto owner=find(graph,"use");ckit::fact_value v{};v.words[0]=e[0];v.words[e[1]]=e[2];publish(graph,owner,v);commit(graph,id,owner);
    CHECK(f.outcome==g::status::no_match && !f.calls && !graph.fact(owner,l::command_key).present);}
  const l::remaining_policy policies[]{{0,3,11,0,true},{2,7,6,0,false},{1,5,6,0,false},
    {3,1,7,0,false},{0,0,11,2,false},{0,0,11,3,false}};
  for(uint16_t i=0;i<6;++i){auto a=l::remaining_command_policy(i),b=policies[i];
    CHECK(a.names==b.names && a.numbers==b.numbers && a.number_word==b.number_word &&
      a.numbers_from_names==b.numbers_from_names && a.prefix==b.prefix);}
}
void dependencies(size_t workers){fixture f{};f.meaning=true;ckit::graph graph{options()};
  const auto id=install(graph,f,"prior; use;");const auto prior=find(graph,"prior"),owner=find(graph,"use");
  commit(graph,id,owner);CHECK(f.outcome==g::status::blocked && !f.calls);publish(graph,owner,input(cases[4]));
  commit(graph,id,owner);CHECK(f.outcome==g::status::blocked && !f.calls);ckit::delta pending;
  CHECK(graph.prepare(id,owner,pending)==ckit::result::ok && graph.publish_fact(prior,l::command_key,{})==ckit::result::ok);
  CHECK(graph.commit(pending)==ckit::result::stale);commit(graph,id,owner);
  CHECK(f.outcome==g::status::matched && graph.fact(owner,l::command_key).value.words[14]==11);
  ckit::delta old;CHECK(graph.prepare(id,owner,old)==ckit::result::ok);ckit::fact_value changed{};changed.words[14]=20;
  CHECK(graph.publish_fact(prior,l::command_key,changed)==ckit::result::ok && graph.commit(old)==ckit::result::stale);
  CHECK(!graph.fact(owner,l::command_key).present && graph.run(workers).status==ckit::result::ok);
  CHECK(graph.fact(owner,l::command_key).value.words[14]==31);
  const auto calls=graph.counters().rule_calls;CHECK(graph.run(workers).status==ckit::result::ok && graph.counters().rule_calls==calls);
  CHECK(graph.erase_fact(prior,l::command_key)==ckit::result::ok);commit(graph,id,owner);CHECK(f.outcome==g::status::blocked);
  CHECK(graph.publish_fact(prior,l::command_key,{})==ckit::result::ok && graph.run(workers).status==ckit::result::ok);
  const g::native_result modes[]{g::native_result::blocked,g::native_result::error};
  for(auto mode:modes){f.result=mode;CHECK(graph.erase_fact(owner,l::command_key)==ckit::result::ok);commit(graph,id,owner);
    CHECK(f.outcome==(mode==g::native_result::blocked?g::status::blocked:g::status::native_error) && !graph.fact(owner,l::command_key).present);}
}
void constraints(){
  struct expected{uint16_t action;size_t number;l::remaining_guard kind;uint64_t low,high;uint8_t prior;const char* message;};
  const expected rows[]{
    {0,1,l::remaining_guard::start_names,0,0,2,"START + source count - 1 exceeds uint64 range"},
    {0,2,l::remaining_guard::range,1,8,0,"TRIALS must be 1..8"},
    {1,4,l::remaining_guard::range,1,4,0,"WAVES must be 1..4"},
    {1,5,l::remaining_guard::range,1,8,0,"TRIALS must be 1..8"},
    {2,1,l::remaining_guard::range,2,__UINT64_MAX__,0,"MIN_LEAVES must be at least 2"},
    {2,2,l::remaining_guard::at_least_prior,0,0,1,"MAX_LEAVES must be at least MIN_LEAVES"},
    {2,3,l::remaining_guard::range,1,__UINT64_MAX__,0,"SCAN must be positive"},
    {2,4,l::remaining_guard::range,1,64,0,"LIMIT must be 1..64"}
  };
  for(auto const& e:rows){const auto v=l::remaining_numeric_constraint(e.action,e.number);
    CHECK(v.kind==e.kind && v.minimum==e.low && v.maximum==e.high && v.prior==e.prior &&
      v.message && !strcmp(v.message,e.message));}
  CHECK(l::remaining_numeric_constraint(0,0).kind==l::remaining_guard::none &&
    l::remaining_numeric_constraint(5,0).kind==l::remaining_guard::none);
}
void read_budget(){for(size_t extra=22;extra<=23;++extra){fixture f{};f.meaning=true;f.extra_reads=extra;
  ckit::graph graph{options()};const auto id=install(graph,f,"prior; use;");const auto owner=find(graph,"use");
  publish(graph,owner,input(cases[4]));CHECK(graph.publish_fact(find(graph,"prior"),l::command_key,{})==ckit::result::ok);
  ckit::delta d;const auto expected=extra==22?ckit::result::ok:ckit::result::exhausted;
  CHECK(graph.prepare(id,owner,d)==expected && graph.commit(d)==expected && f.calls==1);
  CHECK(graph.fact(owner,l::command_key).present==(extra==22));}}
}
int main(){whole_roles();staging();meanings();constraints();dependencies(1);dependencies(4);read_budget();
  puts("twelve whole command arities, staged nine-role begin and independent meanings checked");}
