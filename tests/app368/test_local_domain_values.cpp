#include "app368_oracle.hpp"
#include "rs_local_contributor_internal.hpp"
#include "rs_conditional_chart_internal.hpp"
namespace q=app368;using namespace ogi_phylo;
namespace lc=ogi_phylo::rs_local_contributor_detail;
namespace cc=ogi_phylo::rs_conditional_chart_detail;
namespace {
uint64_t brute_checks{},display_checks{},search_checks{},neutral_values{},worse_values{},ambiguous_rows{},nonzero_ua{},paused_versions{};
void independent_four_state(){
 for(unsigned mode=0;mode<2;++mode){const q::data d{mode};for(unsigned variant=0;variant<3;++variant){const auto t=q::small_tree(variant);const auto visit=[&](const q::tree& tree){for(unsigned p=0;p<q::data::patterns;++p){const auto a=q::states(tree,d,p,tree.root),b=q::brute_states(tree,d,p);unsigned minimizers{};const auto best=q::minimum(a);for(unsigned s=0;s<4;++s){CHECK368(a.state[s]==b.state[s]);minimizers+=a.state[s]==best;}ambiguous_rows+=minimizers>1;nonzero_ua+=a.state[d.reference(p)]!=best;++brute_checks;}};visit(t);const auto moves=q::old::enumerate(t);for(unsigned m=0;m<moves.count;++m){int bridge{};const auto residual=q::old::residual(t,moves.rows[m].cut,bridge);visit(q::old::graft(t,residual,moves.rows[m].cut,moves.rows[m].target));}}}
 CHECK368(brute_checks&&ambiguous_rows&&nonzero_ua);
 const q::data tied{1},strict{2};const auto identity=q::make_tree(0),alternative=q::make_tree(1);
 CHECK368(q::score(identity,tied).total==q::score(alternative,tied).total&&q::score(identity,tied).ua==q::score(alternative,tied).ua);
 CHECK368(q::score(identity,strict).total>q::score(alternative,strict).total);
}
// The same helper is applied to both the paired legacy builder and the
// separately compiled local-value projection. Every full word is emitted and
// compared in order; score/count/hash equality cannot substitute for geometry.
void complete_language(const rs_conditional_chart_builder& builder,const q::language_value& expected,const q::tree& carrier,const q::data& d){
 CHECK368(q::same_language(q::capture(builder),expected));
 const auto words=q::words(expected);CHECK368(!words.empty()&&words.size()<=4096);
 auto optimum=q::score(q::emit(expected,carrier,words[0]),d);const auto seed=q::score(carrier,d);
 for(const auto& word:words){const auto tree=q::emit(expected,carrier,word);const auto answer=q::score(tree,d);neutral_values+=answer.total==seed.total;worse_values+=answer.total>seed.total;if(answer.total<optimum.total)optimum=answer;
  memory_budget output{64*q::mib},query{64*q::mib};{rs_fold f{};rs_conditional_chart_query_metrics m{};error e{};CHECK368(builder.display(word.rows.data(),word.rows.size(),f,{.memory=&output},query,q::calls(),m,e)&&m.completed&&m.verified&&m.total==answer.total&&m.ua==answer.ua);q::verify(f,tree,d);++display_checks;}CHECK368(!output.current()&&!query.current());
 }
 memory_budget primary{64*q::mib},alternate{64*q::mib},domain{64*q::mib},query{64*q::mib};
 {rs_conditional_chart_session session{};rs_conditional_chart_search_metrics begin{};rs_chart_session_limits limits{};limits.family=q::family();limits.max_prefixes=100000;limits.max_extra_witnesses=64;error e{};CHECK368(builder.begin_search(session,{.memory=&primary},alternate,domain,query,limits,begin,e)&&begin.completed&&begin.session.search.witness_verified&&begin.session.search.verification.completed);rs_conditional_chart_session_metrics m{};CHECK368(session.advance(100000,m,e)&&m.search.completed&&m.search.witness_verified&&m.search.verification.completed&&m.search.upper_bound==optimum.total);rs_fold winner{};CHECK368(session.finish(winner,m,e));const auto actual=q::old::read_tree(winner);q::verify(winner,actual,d);const auto actual_value=q::score(actual,d);CHECK368(actual_value.total==optimum.total&&m.search.verification.ua_score==actual_value.ua);++search_checks;}
 CHECK368(!primary.current()&&!alternate.current()&&!domain.current()&&!query.current());
}
uint64_t member_mask(const lc::values& v,lc::range r){CHECK368(lc::valid_range(r,v.members.size()));uint64_t set{};for(uint64_t n=0;n<r.count;++n){const auto leaf=v.members[size_t(r.first+n)];CHECK368(leaf<32&&!(set&(uint64_t{1}<<leaf)));set|=uint64_t{1}<<leaf;}return set;}
q::context_value node_value(const lc::values& v,lc::range r){CHECK368(lc::valid_range(r,v.nodes.size()));q::context_value out{};for(uint64_t n=0;n<r.count;++n){const auto& a=v.nodes[size_t(r.first+n)];uint64_t value=a.value;if(a.kind==rs_conditional_annotation_kind::selected_reference){CHECK368(value<v.ports.size());value=member_mask(v,v.ports[size_t(value)].members);}out.nodes.push_back({a.kind,value,a.left,a.right});}CHECK368(!out.nodes.empty());out.members=q::annotation_members(out,out.nodes.size()-1);return out;}
q::language_value typed_language(const lc::values& v){q::language_value out{};for(size_t p=0;p<v.ports.size();++p){const auto& src=v.ports[p];q::port_value port{};port.members=member_mask(v,src.members);CHECK368(src.parent==q::none||src.parent<v.ports.size());port.parent_members=src.parent==q::none?q::none:member_mask(v,v.ports[size_t(src.parent)].members);port.role=src.role;port.depth=src.depth;port.current_preorder=src.preorder;CHECK368(lc::valid_range(src.partitions,v.partitions.size()));for(uint64_t n=0;n<src.partitions.count;++n){const auto& part=v.partitions[size_t(src.partitions.first+n)];q::partition_value dst{};for(unsigned side=0;side<2;++side){dst.members[side]=member_mask(v,part.members[side]);CHECK368(lc::valid_range(part.contexts[side],v.contexts.size()));for(uint64_t c=0;c<part.contexts[side].count;++c){auto ctx=node_value(v,v.contexts[size_t(part.contexts[side].first+c)].nodes);CHECK368(ctx.members==dst.members[side]);dst.side[side].push_back(ctx);}}port.partitions.push_back(dst);}out.ports.push_back(port);}return out;}
q::context_value typed_outside(const lc::values& v){q::context_value out{};for(size_t n=0;n<v.outside.size();++n){const auto& a=v.outside[n];uint64_t value=a.value;if(a.kind==rs_conditional_annotation_kind::selected_reference){CHECK368(value<v.ports.size());value=member_mask(v,v.ports[size_t(value)].members);}out.nodes.push_back({a.kind,value,a.left,a.right});}CHECK368(!out.nodes.empty());out.members=q::annotation_members(out,out.nodes.size()-1);return out;}
uint64_t annotate_plan(q::context_value& out,const q::language_value& language,const q::tree& t,int id,uint64_t parent){const auto set=q::members(t,id);for(const auto& p:language.ports)if(p.parent_members==parent&&p.members==set){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::selected_reference,set,0,0});return at;}const auto& n=t.nodes[unsigned(id)];if(n.leaf>=0){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::logical_leaf,uint64_t(n.leaf),0,0});return at;}const auto left=annotate_plan(out,language,t,n.left,parent),right=annotate_plan(out,language,t,n.right,parent);const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::binary,0,left,right});return at;}
q::context_value outside_for(const q::language_value& language,const q::tree& t){q::context_value out{};annotate_plan(out,language,t,t.root,q::none);out.members=q::members(t,t.root);return out;}
void check_typed(const lc::values& values,const q::language_value& expected,const q::tree& carrier){CHECK368(q::same_language(typed_language(values),expected));CHECK368(q::same_context(typed_outside(values),outside_for(expected,carrier)));}
void capture_typed(const q::fixture& f,lc::values& out,memory_budget& query){cc::builder_view bridge{};lc::metrics m{};error e{};CHECK368(cc::configuration_access::view(f.builder,bridge,e));const uint64_t protected_cuts[]{q::cut(f.carrier,0xffff),q::cut(f.carrier,0xff),q::cut(f.carrier,0xff00)};CHECK368(lc::capture(bridge,f.carrier,q::cut(f.carrier,0xffff),{protected_cuts,3},out,query,q::calls(),m,e)&&m.completed);}
void project(const lc::values& previous,const rs_fold& carrier,const q::tree& endpoint_tree,uint64_t set,lc::values& out,memory_budget& query){lc::endpoint endpoint{query};q::value_sequence<uint64_t> words{},members{};const int root=q::find(endpoint_tree,set);CHECK368(root>=0);auto encode=[&](auto&& self,int id)->void{const auto& n=endpoint_tree.nodes[unsigned(id)];words.push_back(n.leaf>=0?0:1);words.push_back(n.leaf>=0?uint64_t(n.leaf):0);if(n.leaf<0){self(self,n.left);self(self,n.right);}};encode(encode,root);for(unsigned leaf=0;leaf<32;++leaf)if(set&(uint64_t{1}<<leaf))members.push_back(leaf);uint64_t work{};bool cancelled{};error e{};CHECK368(endpoint.assign({words.data(),words.size()},{members.data(),members.size()},7777777,3333333,q::calls(),work,cancelled,e)&&!cancelled);lc::splice splice{query};CHECK368(splice.initialize(carrier,q::cut(carrier,set),endpoint,q::calls(),work,cancelled,e)&&!cancelled);lc::metrics m{};CHECK368(lc::project(previous,splice,out,query,q::calls(),m,e)&&m.completed);}
// Independent reseeding: identity first, then all surviving OTHER choices in
// their old order. A context referencing a retired optional key is removed;
// an empty side retires its partition. Every required key must remain a clade.
q::language_value rebased_expected(const q::language_value& old,const q::tree& identity){
 q::language_value kept{};for(const auto& port:old.ports){if(q::find(identity,port.members)<0){CHECK368(port.role==rs_conditional_port_role::optional);continue;}kept.ports.push_back(port);}auto live=[&](uint64_t set){for(const auto& p:kept.ports)if(p.members==set)return true;return false;};
 for(auto& port:kept.ports){q::value_sequence<q::partition_value> surviving{};for(const auto& part:port.partitions){q::partition_value next{};next.members[0]=part.members[0];next.members[1]=part.members[1];for(unsigned side=0;side<2;++side)for(const auto& context:part.side[side]){bool valid=true;for(const auto& a:context.nodes)if(a.kind==rs_conditional_annotation_kind::selected_reference&&!live(a.value))valid=false;if(valid)next.side[side].push_back(context);}if(!next.side[0].empty()&&!next.side[1].empty())surviving.push_back(next);}const int root=q::find(identity,port.members);const auto& n=identity.nodes[unsigned(root)];const int children[]{n.left,n.right};q::partition_value seed{};for(unsigned side=0;side<2;++side){seed.members[side]=q::members(identity,children[side]);q::context_value c{};annotate_plan(c,kept,identity,children[side],port.members);c.members=seed.members[side];seed.side[side].push_back(c);}q::value_sequence<q::partition_value> ordered{};for(const auto& part:surviving)if(part.members[0]==seed.members[0]&&part.members[1]==seed.members[1])for(unsigned side=0;side<2;++side)for(const auto& c:part.side[side])if(!q::same_context(c,seed.side[side][0]))seed.side[side].push_back(c);ordered.push_back(seed);for(const auto& part:surviving)if(part.members[0]!=seed.members[0]||part.members[1]!=seed.members[1])ordered.push_back(part);port.partitions=ordered;}
 return kept;
}
void compile_values(const lc::values& values,const rs_fold& carrier,const q::language_value& expected,const q::tree& tree,const q::data& data){memory_budget domain{64*q::mib},query{64*q::mib};{rs_conditional_chart_builder compiled{};rs_conditional_chart_update_metrics m{};error e{};CHECK368(cc::configuration_access::initialize_local(compiled,carrier,values,domain,query,q::calls(),m,e,nullptr)&&m.update.completed);CHECK368(q::same_language(q::capture(compiled),expected));q::check_current_geometry(compiled,carrier,expected.ports.size());complete_language(compiled,expected,tree,data);}CHECK368(!domain.current()&&!query.current());}
q::value_sequence<q::context_value> four_contexts(uint64_t members){
 CHECK368(q::population(members)==4);unsigned names[4]{},used{};for(unsigned l=0;l<32;++l)if(members&(uint64_t{1}<<l))names[used++]=l;
 q::value_sequence<q::context_value> out{};
 auto append=[&](const unsigned (&p)[4],unsigned shape){q::context_value c{};auto leaf=[&](unsigned n){const auto id=c.nodes.size();c.nodes.push_back({rs_conditional_annotation_kind::logical_leaf,p[n],0,0});return uint64_t(id);};auto join=[&](uint64_t left,uint64_t right){const auto id=c.nodes.size();c.nodes.push_back({rs_conditional_annotation_kind::binary,0,left,right});return uint64_t(id);};
  if(shape==0){const auto a=leaf(0),b=leaf(1),c0=leaf(2),d=leaf(3);const auto cd=join(c0,d),bcd=join(b,cd);join(a,bcd);}
  if(shape==1){const auto a=leaf(0),b=leaf(1),c0=leaf(2);const auto bc=join(b,c0),d=leaf(3),bcd=join(bc,d);join(a,bcd);}
  if(shape==2){const auto a=leaf(0),b=leaf(1),ab=join(a,b),c0=leaf(2),d=leaf(3),cd=join(c0,d);join(ab,cd);}
  if(shape==3){const auto a=leaf(0),b=leaf(1),c0=leaf(2),bc=join(b,c0),abc=join(a,bc),d=leaf(3);join(abc,d);}
  if(shape==4){const auto a=leaf(0),b=leaf(1),ab=join(a,b),c0=leaf(2),abc=join(ab,c0),d=leaf(3);join(abc,d);}
  c.members=members;CHECK368(c.nodes.size()==7&&q::annotation_members(c,6)==members);for(const auto& previous:out)if(q::same_context(previous,c))return;out.push_back(c);
 };
 // Identity first. All 4!*Catalan(3)=120 ordered binary trees follow, with
 // exact equality deduplication; the first65 are distinct, not fake copies.
 append(names,2);for(unsigned a=0;a<4;++a)for(unsigned b=0;b<4;++b)if(b!=a)for(unsigned c=0;c<4;++c)if(c!=a&&c!=b)for(unsigned d=0;d<4;++d)if(d!=a&&d!=b&&d!=c){const unsigned p[]{names[a],names[b],names[c],names[d]};for(unsigned shape=0;shape<5;++shape)append(p,shape);}CHECK368(out.size()==120);return out;
}
void context_comparison_controls(){
 const auto original=four_contexts(0xf)[0];CHECK368(q::valid_context(original));
 auto reindexed=original;const auto first=reindexed.nodes[0];reindexed.nodes[0]=reindexed.nodes[1];reindexed.nodes[1]=first;
 for(auto& node:reindexed.nodes)if(node.kind==rs_conditional_annotation_kind::binary){
  if(node.left==0)node.left=1;else if(node.left==1)node.left=0;
  if(node.right==0)node.right=1;else if(node.right==1)node.right=0;
 }
 CHECK368(q::valid_context(reindexed)&&q::same_context(original,reindexed));
 auto reordered=original;auto& root=reordered.nodes[reordered.nodes.size()-1];const auto left=root.left;root.left=root.right;root.right=left;
 CHECK368(q::valid_context(reordered)&&!q::same_context(original,reordered));
 q::context_value references{};references.members=0xff;
 references.nodes.push_back({rs_conditional_annotation_kind::selected_reference,0xf,0,0});
 references.nodes.push_back({rs_conditional_annotation_kind::selected_reference,0xf0,0,0});
 references.nodes.push_back({rs_conditional_annotation_kind::binary,0,0,1});
 CHECK368(q::valid_context(references)&&q::same_context(references,references));
 auto unused=references;unused.nodes.push_back(unused.nodes[unused.nodes.size()-1]);
 CHECK368(!q::valid_context(unused)&&!q::same_context(references,unused));
 auto self_child=references;self_child.nodes[2].left=2;
 CHECK368(!q::valid_context(self_child)&&!q::same_context(references,self_child));
}
lc::range push_members(lc::values& out,uint64_t mask,error& e){const auto first=out.members.size();for(unsigned l=0;l<32;++l)if(mask&(uint64_t{1}<<l))CHECK368(out.members.push(l,e));return {first,out.members.size()-first};}
void push_contexts(lc::values& out,uint64_t members,unsigned count,lc::range& destination,error& e){const auto choices=four_contexts(members);CHECK368(count<=choices.size());destination={out.contexts.size(),count};for(unsigned c=0;c<count;++c){lc::context context{};context.nodes={out.nodes.size(),choices[c].nodes.size()};context.first_origin=0;context.origin_preorder=0;for(const auto& a:choices[c].nodes)CHECK368(out.nodes.push({a.kind,a.value,a.left,a.right},e));CHECK368(out.contexts.push(context,e));}}
// mode0: SIDE65; mode1: per-port100000 exactly; mode2: per-port100001;
// mode3: two individually4096-word ports, global4096^2. Only structural
// admission/compilation runs here; there is no giant derivation enumeration.
void bounded_values(lc::values& out,const rs_fold& carrier,unsigned mode){error e{};out.band={4,8};out.limits=q::family();out.revision=1;out.leaves=32;out.sites=carrier.observations().site_count();out.classes=carrier.observations().class_count();out.legacy_origins=1;out.primary=push_members(out,0xffff,e);q::language_value plan{};const unsigned ports=mode==3?2:1;
 for(unsigned p=0;p<ports;++p){const uint64_t mask=uint64_t{0xff}<<(8*p);lc::port port{};port.members=push_members(out,mask,e);port.parent=q::none;port.depth=1;port.preorder=q::preorder(carrier,q::cut(carrier,mask));port.family_revision=port.compiled_revision=1;port.role=rs_conditional_port_role::mandatory;port.partitions.first=out.partitions.size();const unsigned parts=mode==1?25:mode==2?26:1;unsigned ordinal{};
  for(unsigned subset=1;subset<256&&ordinal<parts;++subset)if(q::population(subset)==4){lc::partition part{};const auto left=uint64_t(subset)<<(8*p),right=mask^left;part.members[0]=push_members(out,left,e);part.members[1]=push_members(out,right,e);unsigned counts[2]{64,64};if(mode==0){counts[0]=65;counts[1]=1;}if((mode==1||mode==2)&&ordinal==24){counts[0]=32;counts[1]=53;}if(mode==2&&ordinal==25)counts[0]=counts[1]=1;for(unsigned side=0;side<2;++side)push_contexts(out,side?right:left,counts[side],part.contexts[side],e);CHECK368(out.partitions.push(part,e));++ordinal;
  }CHECK368(ordinal==parts);port.partitions.count=parts;CHECK368(out.ports.push(port,e));q::port_value value{};value.members=mask;value.parent_members=q::none;value.role=port.role;plan.ports.push_back(value);
 }
 const auto outside=outside_for(plan,q::make_tree());for(const auto& a:outside.nodes){auto value=a.value;if(a.kind==rs_conditional_annotation_kind::selected_reference)value=q::port_at(plan,value);CHECK368(out.outside.push({a.kind,value,a.left,a.right},e));}
}
void finite_boundaries(){memory_budget backing{64*q::mib},store{64*q::mib},query{64*q::mib},compiled_memory{64*q::mib};{rs_fold carrier{};q::initialize(carrier,backing,q::make_tree(),q::data{1});for(unsigned mode=0;mode<4;++mode){lc::values values{store};bounded_values(values,carrier,mode);lc::metrics m{};error e{};const bool admitted=lc::validate(values,query,q::calls(),m,e);CHECK368(admitted==(mode==1||mode==3));if(admitted){rs_conditional_chart_builder compiled{};rs_conditional_chart_update_metrics update{};CHECK368(cc::configuration_access::initialize_local(compiled,carrier,values,compiled_memory,query,q::calls(),update,e,nullptr)&&update.update.completed);rs_conditional_chart_metrics got{};CHECK368(compiled.inspect(got,e)&&got.active_words_available&&got.active_words==(mode==1?100000:uint64_t{4096}*4096));}}}CHECK368(!backing.current()&&!store.current()&&!query.current()&&!compiled_memory.current());}
void donor_boundary(){memory_budget backing{64*q::mib},legacy_memory{64*q::mib},query{64*q::mib};q::memory_roles roles{};{rs_fold carrier{};const auto tree=q::make_tree();const q::data data{1};q::initialize(carrier,backing,tree,data);const rs_fold* donors[65]{};for(auto& donor:donors)donor=&carrier;const rs_conditional_port_spec plan[]{ {q::cut(carrier,0xff),rs_conditional_port_role::mandatory} };rs_conditional_chart_builder accepted{},refused{};rs_conditional_chart_update_metrics update{};error e{};CHECK368(accepted.initialize(carrier,donors,64,plan,1,{4,8},legacy_memory,query,q::family(),update,e)&&update.update.completed);CHECK368(!refused.initialize(carrier,donors,65,plan,1,{4,8},legacy_memory,query,q::family(),update,e));
 q::language_value expected{};q::port_value port{};port.members=0xff;port.parent_members=q::none;port.role=rs_conditional_port_role::mandatory;q::partition_value part{};part.members[0]=0xf;part.members[1]=0xf0;part.side[0].push_back(four_contexts(0xf)[0]);part.side[1].push_back(four_contexts(0xf0)[0]);port.partitions.push_back(part);expected.ports.push_back(port);CHECK368(q::same_language(q::capture(accepted),expected));rs_local_domain domain{};rs_local_domain_metrics m{};CHECK368(domain.initialize(accepted,carrier,q::cut(carrier,0xff),nullptr,0,19,q::policy(1,1),q::allowances(),roles.budgets(),roles.output(),m,e)&&m.ready&&m.legacy_donors==0&&m.carrier_handles==1);accepted.reset();refused.reset();q::retire(carrier);const auto* values=domain.language_view(e);const auto* whole=domain.carrier_view(e);CHECK368(values&&whole&&q::same_language(q::capture(*values),expected));q::check_current_geometry(*values,*whole,1);q::verify(*whole,tree,data);domain.reset();}CHECK368(!backing.current()&&!legacy_memory.current()&&!query.current()&&roles.empty());}
void deterministic_components(){
 for(unsigned mode:{1u,2u}){q::fixture f{};f.setup(q::data{mode},3,2,3);const auto initial=q::literal_language();memory_budget store{64*q::mib},query{64*q::mib},whole{64*q::mib};
  {lc::values original{store};capture_typed(f,original,query);check_typed(original,initial,f.literal);lc::metrics validation{};error e{};CHECK368(lc::validate(original,query,q::calls(),validation,e)&&validation.completed);
   // Exact duplicate and outside-only projection do not add any alternative.
   for(unsigned variant:{0u,4u}){lc::values incoming{store},merged{store};project(original,f.carrier,q::make_tree(variant),variant?0xffff0000:0xffff,incoming,query);buffer<uint64_t> changed{query};bool outside{};lc::metrics m{};CHECK368(lc::merge(original,incoming,merged,query,q::calls(),m,changed,outside,e)&&m.completed&&changed.size()==0&&outside==bool(variant));check_typed(merged,initial,f.literal);}
   // One local endpoint changes represented contexts AND unrepresented outside.
   const auto mixed_tree=q::make_tree(6);auto expected=initial;q::append_literal(expected,mixed_tree);CHECK368(q::words(expected).size()>q::words(initial).size());lc::values incoming{store},merged{store};project(original,f.carrier,mixed_tree,q::range(0,32),incoming,query);buffer<uint64_t> changed{query};bool outside{};lc::metrics m{};CHECK368(lc::merge(original,incoming,merged,query,q::calls(),m,changed,outside,e)&&m.completed&&outside&&changed.size()>0);check_typed(merged,expected,f.literal);for(size_t i=0;i<changed.size();++i){CHECK368(changed[i]<initial.ports.size());for(size_t j=0;j<i;++j)CHECK368(changed[j]!=changed[i]);}
   if(mode==1)CHECK368(q::score(mixed_tree,f.input).total==q::score(f.literal,f.input).total);
   // Compile against the current carrier: bogus endpoint contextual numbers
   // cannot establish a whole score, UA or witness authority.
   compile_values(merged,f.carrier,expected,f.literal,f.input);
   lc::values current_identity{store},reseeded{store};uint64_t retired_ports{},retired_contexts{};
   project(merged,f.carrier,mixed_tree,q::range(0,32),current_identity,query);
   const bool rebase_ok=lc::rebase(merged,current_identity,reseeded,query,q::calls(),m,retired_ports,retired_contexts,e);
   fprintf(stderr,"App368 mixed-rebase diagnostic phase=%s mode=%u ok=%u error=%u offset=%llu message=%s completed=%u retired_ports=%llu retired_contexts=%llu\n",
       q::phase,mode,unsigned(rebase_ok),unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"",
       unsigned(m.completed),(unsigned long long)retired_ports,(unsigned long long)retired_contexts);
   CHECK368(rebase_ok&&m.completed&&!retired_ports);
   const auto promoted=rebased_expected(expected,mixed_tree);check_typed(reseeded,promoted,mixed_tree);rs_fold new_carrier{};q::initialize(new_carrier,whole,mixed_tree,f.input);q::verify(new_carrier,mixed_tree,f.input);compile_values(reseeded,new_carrier,promoted,mixed_tree,f.input);
   // An outside-only identity may rebind without any new represented context.
   lc::values outside_identity{store},outside_rebased{store};const auto outside_tree=q::make_tree(4);project(original,f.carrier,outside_tree,0xffff0000,outside_identity,query);CHECK368(lc::rebase(original,outside_identity,outside_rebased,query,q::calls(),m,retired_ports,retired_contexts,e)&&!retired_ports);check_typed(outside_rebased,initial,outside_tree);rs_fold outside_carrier{};q::initialize(outside_carrier,whole,outside_tree,f.input);compile_values(outside_rebased,outside_carrier,initial,outside_tree,f.input);
   // Actual optional-reference/empty-partition closure, with ordered M/O keys.
   lc::values optional_identity{store},closed{store};const auto absent=q::make_tree(2);project(original,f.carrier,absent,0xffff,optional_identity,query);CHECK368(lc::rebase(original,optional_identity,closed,query,q::calls(),m,retired_ports,retired_contexts,e)&&m.completed&&retired_ports==2&&retired_contexts>0);const auto survivors=rebased_expected(initial,absent);CHECK368(survivors.ports.size()==5);check_typed(closed,survivors,absent);q::survivor_plan(initial,survivors);rs_fold absent_carrier{};q::initialize(absent_carrier,whole,absent,f.input);compile_values(closed,absent_carrier,survivors,absent,f.input);
   // Repeated projection and merge are genuine no-growth after mixed growth.
   lc::values repeated_identity{store},repeated{store};project(merged,f.carrier,mixed_tree,q::range(0,32),repeated_identity,query);buffer<uint64_t> no_change{query};bool outside_again{};CHECK368(lc::merge(merged,repeated_identity,repeated,query,q::calls(),m,no_change,outside_again,e)&&no_change.size()==0&&outside_again);check_typed(repeated,expected,f.literal);
   // A compiled payload retains neither endpoint/splice nor caller donors.
   f.retire_legacy();check_typed(reseeded,promoted,mixed_tree);compile_values(reseeded,new_carrier,promoted,mixed_tree,f.input);
  }
  f.domain.reset();CHECK368(!store.current()&&!query.current()&&!whole.current()&&f.roles.empty()&&!f.legacy_backing.current());
 }
 // Strictly worse structural alternatives remain represented: seed is the
 // independent optimum and the old carrier's distinct partitions still live.
 {q::fixture f{};f.setup(q::data{2},0,2,3,q::allowances(),19,1);memory_budget store{64*q::mib},query{64*q::mib};{lc::values original{store},incoming{store},merged{store};capture_typed(f,original,query);auto expected=q::literal_language(0);for(auto& port:expected.ports)port.partitions=q::value_sequence<q::partition_value>{};q::append_literal(expected,f.literal);check_typed(original,expected,f.literal);const auto better=q::score(f.literal,f.input);const auto worse_tree=q::make_tree(0);CHECK368(q::score(worse_tree,f.input).total>better.total);project(original,f.carrier,worse_tree,0xffff,incoming,query);buffer<uint64_t> changed{query};bool outside{};lc::metrics m{};error e{};CHECK368(lc::merge(original,incoming,merged,query,q::calls(),m,changed,outside,e)&&changed.size()>0&&!outside);q::append_literal(expected,worse_tree);check_typed(merged,expected,f.literal);compile_values(merged,f.carrier,expected,f.literal,f.input);++worse_values;}CHECK368(!store.current()&&!query.current());}
 // The outside change alters the free-root minimizer set and therefore UA.
 // Re-preparation must use this current geometry, even though all PLAN values
 // and their order are unchanged and no represented context was inserted.
 {q::fixture f{};f.setup(q::data{3},3,2,3);const auto expected=q::literal_language();const auto after=q::make_tree(4);CHECK368(q::score(f.literal,f.input).ua==0&&q::score(after,f.input).ua==f.input.sites());memory_budget store{64*q::mib},query{64*q::mib},whole{64*q::mib};{lc::values old{store},identity{store},rebased{store};capture_typed(f,old,query);project(old,f.carrier,after,0xffff0000,identity,query);lc::metrics m{};uint64_t retired{},contexts{};error e{};CHECK368(lc::rebase(old,identity,rebased,query,q::calls(),m,retired,contexts,e)&&!retired);check_typed(rebased,expected,after);rs_fold current{};q::initialize(current,whole,after,f.input);q::verify(current,after,f.input);f.retire_legacy();compile_values(rebased,current,expected,after,f.input);}f.domain.reset();CHECK368(!store.current()&&!query.current()&&!whole.current()&&f.roles.empty()&&!f.legacy_backing.current());}
 finite_boundaries();
 donor_boundary();
}
void values_and_projection(){
 for(unsigned mode=0;mode<3;++mode){q::fixture f{};f.setup(q::data{mode},3,2,3);const auto expected=q::literal_language(3);const auto before=q::capture(f.builder);CHECK368(q::same_language(before,expected));q::check_current_geometry(f.builder,f.carrier,7);complete_language(f.builder,expected,f.literal,f.input);
  error e{};const auto* local=f.domain.language_view(e);const auto* carrier=f.domain.carrier_view(e);CHECK368(local&&carrier);const auto converted=q::capture(*local);CHECK368(q::same_language(before,converted)&&q::same_language(converted,expected));q::check_current_geometry(*local,*carrier,7);
  // Pin a real paused compiled version before acquisition replaces the current
  // view. Its observation/backing owners survive all caller source wrappers.
  memory_budget primary{64*q::mib},alternate{64*q::mib},domain{64*q::mib},query{64*q::mib};
  {rs_conditional_chart_session old{};rs_conditional_chart_search_metrics begun{};rs_chart_session_limits limits{};limits.family=q::family();limits.max_prefixes=100000;limits.max_extra_witnesses=64;CHECK368(local->begin_search(old,{.memory=&primary},alternate,domain,query,limits,begun,e)&&begun.completed);paused_versions+=begun.session.phase==rs_chart_session_phase::paused;
   f.retire_legacy();CHECK368(!f.carrier.usable());local=f.domain.language_view(e);carrier=f.domain.carrier_view(e);CHECK368(local&&carrier&&q::same_language(q::capture(*local),expected));q::check_current_geometry(*local,*carrier,7);complete_language(*local,expected,f.literal,f.input);
   q::native_domain_metrics advanced{};const auto outcome=f.domain.advance(1,advanced,e);CHECK368(outcome!=rs_local_spr_outcome::unavailable&&advanced.ready&&advanced.retained);carrier=f.domain.carrier_view(e);local=f.domain.language_view(e);CHECK368(carrier&&local);q::survivor_plan(expected,q::capture(*local));q::check_current_geometry(*local,*carrier,advanced.ports);q::verify(*carrier,q::old::read_tree(*carrier),f.input);
   auto optimum=q::score(f.literal,f.input);for(const auto& word:q::words(expected)){const auto answer=q::score(q::emit(expected,f.literal,word),f.input);if(answer.total<optimum.total)optimum=answer;}
   rs_conditional_chart_session_metrics completed{};CHECK368(old.advance(100000,completed,e)&&completed.search.completed&&completed.search.upper_bound==optimum.total&&completed.search.verification.completed);rs_fold old_winner{};CHECK368(old.finish(old_winner,completed,e));q::verify(old_winner,q::old::read_tree(old_winner),f.input);CHECK368(q::score(q::old::read_tree(old_winner),f.input).total==optimum.total);
   // finish is a verified current-carrier alias; dropping the domain cannot
   // replace its value with a local context or an obsolete donor whole.
   rs_fold current{};q::native_domain_metrics finished{};CHECK368(f.domain.finish(current,finished,e)&&current.usable());const auto current_tree=q::old::read_tree(current);f.domain.reset();q::verify(current,current_tree,f.input);q::verify(old_winner,q::old::read_tree(old_winner),f.input);
  }
  CHECK368(!primary.current()&&!alternate.current()&&!domain.current()&&!query.current()&&f.roles.empty()&&!f.legacy_backing.current());
 }
 deterministic_components();
}
}
int main(){q::phase="independent-exhaustive-four-state";independent_four_state();q::phase="annotation-record-numbering";context_comparison_controls();q::phase="local-values-projection";values_and_projection();CHECK368(display_checks&&search_checks&&neutral_values&&paused_versions);printf("App368 values PASS brute4state=%llu displays=%llu compiled_search=%llu neutral=%llu worse=%llu ambiguous=%llu nonzero_UA=%llu paused_versions=%llu\n",(unsigned long long)brute_checks,(unsigned long long)display_checks,(unsigned long long)search_checks,(unsigned long long)neutral_values,(unsigned long long)worse_values,(unsigned long long)ambiguous_rows,(unsigned long long)nonzero_ua,(unsigned long long)paused_versions);}
