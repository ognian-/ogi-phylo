// New independent bounded restore original acquired after the08:03:38Z gate.
// Public APIs and CLOSED10d641c helpers only. Root alone compiles and runs.
#include "rs_local_spr_original_fixture.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace l=ogi_phylo::larch3;
namespace r366 {
namespace old=local357;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,work=1000000000;
constexpr unsigned leaves=16,patterns=256,sources=18,name_bytes=2048,identity_bytes=256*1024;
[[noreturn]] void die(const char* x,int line){fprintf(stderr,"App366 restore:%d %s\n",line,x);abort();}
#define RESTORE366(x) do{if(!(x))::r366::die(#x,__LINE__);}while(false)
uint64_t weight(unsigned p){return 1+p%3;}
uint64_t sites(){uint64_t n{};for(unsigned p=0;p<patterns;++p)n+=weight(p);return n;}
unsigned pattern(uint64_t site){for(unsigned p=0;p<patterns;++p){if(site<weight(p))return p;site-=weight(p);}die("site outside literal world",__LINE__);}
uint8_t reference(unsigned p){return uint8_t(p%4);}
uint8_t identity(uint64_t i){return uint8_t('A'+(i*17+(i>>3)*5)%23);}
void name(unsigned leaf,char (&out)[name_bytes+1]){const int n=snprintf(out,sizeof out,"restore366-leaf-%02u-",leaf);RESTORE366(n>0&&unsigned(n)<name_bytes);for(unsigned i=unsigned(n);i<name_bytes;++i)out[i]=char('a'+(i*13+leaf*7+i/11)%26);out[name_bytes]=0;}
uint8_t mask(unsigned leaf,unsigned p){if(leaf<4)return uint8_t(1u<<((p>>(2*leaf))&3));constexpr uint8_t choices[]{1,2,4,8,3,5,10,15,7,11,13,14};return choices[(p+3*leaf)%12];}
uint64_t immutable_literal_bytes(){return identity_bytes+uint64_t(leaves)*name_bytes+sites();}
old::tree literal(unsigned variant){RESTORE366(variant<sources);unsigned chosen[4]{},ordinal{};bool found{};
 for(unsigned a=12;a<16;++a)for(unsigned b=12;b<16;++b)for(unsigned c=12;c<16;++c)for(unsigned d=12;d<16;++d){if(a==b||a==c||a==d||b==c||b==d||c==d)continue;if(ordinal++==variant){chosen[0]=a;chosen[1]=b;chosen[2]=c;chosen[3]=d;found=true;}}
 RESTORE366(found);old::tree t{};t.leaves=t.count=leaves;for(unsigned i=0;i<leaves;++i)t.nodes[i].leaf=int(i);
 const auto primary=old::join(t,0,1);int outside=old::join(t,2,3);for(unsigned i=4;i<12;++i)outside=old::join(t,outside,int(i));
 // Permuted leaves are successive OUTER attachments to a fixed10-leaf core.
 // None is the interchangeable terminal pair of a four-leaf comb.
 for(auto leaf:chosen)outside=old::join(t,outside,int(leaf));t.root=old::join(t,primary,outside);t.part=primary;t.anchor=t.root;RESTORE366(t.count==31);return t;
}
void distinct_literals(){for(unsigned a=0;a<sources;++a)for(unsigned b=0;b<a;++b){const auto x=literal(a),y=literal(b);RESTORE366(!old::same_unordered(x,x.root,y,y.root));unsigned different{};
 for(unsigned i=leaves;i<x.count;++i){const auto set=old::members(x,int(i));bool present{};for(unsigned j=leaves;j<y.count;++j)present=present||set==old::members(y,int(j));different+=!present;}RESTORE366(different);}}
struct states{uint64_t value[4]{};};
states sankoff(const old::tree& t,unsigned p,int id){constexpr uint64_t inf=uint64_t{1}<<48;states out{};const auto& n=t.nodes[unsigned(id)];
 if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.value[s]=(mask(unsigned(n.leaf),p)&(1u<<s))?0:inf;return out;}
 const auto a=sankoff(t,p,n.left),b=sankoff(t,p,n.right);for(unsigned s=0;s<4;++s){uint64_t x=inf,y=inf;for(unsigned k=0;k<4;++k){const auto ax=a.value[k]+uint64_t(k!=s),by=b.value[k]+uint64_t(k!=s);if(ax<x)x=ax;if(by<y)y=by;}out.value[s]=x+y;}return out;
}
struct objective{uint64_t total{},ua{};};
objective score(const old::tree& t){objective out{};for(unsigned p=0;p<patterns;++p){const auto row=sankoff(t,p,t.root);uint64_t inside=none,total=none;for(unsigned s=0;s<4;++s){if(row.value[s]<inside)inside=row.value[s];const auto closed=row.value[s]+uint64_t(s!=reference(p));if(closed<total)total=closed;}const auto ua=uint64_t(row.value[reference(p)]!=inside);RESTORE366(total==inside+ua);out.total+=total*weight(p);out.ua+=ua*weight(p);}return out;}
bool graph_for(graph& g,memory_budget& memory,const old::tree& t,error& e){uint64_t alleles{};for(unsigned leaf=0;leaf<leaves;++leaf)for(unsigned p=0;p<patterns;++p)alleles+=old::population(mask(leaf,p))*weight(p);
 const uint64_t bytes=sites()+identity_bytes+uint64_t(leaves)*name_bytes;load_options o{.memory=&memory};
 if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=leaves*sites(),.alleles=alleles,.strings=bytes,.samples=leaves},o,e))return false;
 uint64_t text{};for(uint64_t s=0;s<sites();++s)g.strings[text++]=uint8_t("ACGT"[reference(pattern(s))]);g.reference_sequence={0,sites()};g.reference_id={text,identity_bytes};for(unsigned i=0;i<identity_bytes;++i)g.strings[text++]=identity(i);
 for(unsigned leaf=0;leaf<leaves;++leaf){char full[name_bytes+1]{};name(leaf,full);g.samples[leaf]={text,name_bytes};for(unsigned i=0;i<name_bytes;++i)g.strings[text++]=uint8_t(full[i]);auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
 uint64_t edge{},mutation{},allele{};const auto add=[&](uint64_t parent,int child,unsigned side){auto& out=g.edges[edge];out={.source_id=int64_t(366000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=1};++edge;const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
  for(uint64_t s=0;s<sites();++s){const auto p=pattern(s);g.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(reference(p)),.reference=int32_t(reference(p)),.has_reference=true,.alleles_begin=allele,.allele_count=old::population(mask(unsigned(leaf),p))};for(unsigned k=0;k<4;++k)if(mask(unsigned(leaf),p)&(1u<<k))g.alleles[allele++]=int32_t(k);++out.mutation_count;}};
 add(0,t.root,0);for(unsigned id=leaves;id<t.count;++id){add(id+1,t.nodes[id].left,0);add(id+1,t.nodes[id].right,1);}RESTORE366(text==bytes&&edge==t.count&&mutation==leaves*sites()&&allele==alleles);return finalize_graph(g,o,e);
}
struct paths{char directory[768]{},source[sources][1024]{},one[1024]{},many[1024]{},direct[1024]{},roundtrip[1024]{},continued[1024]{},tampered[1024]{},point[1024]{};
 explicit paths(const char* root){RESTORE366(snprintf(directory,sizeof directory,"%s",root)>0);for(unsigned i=0;i<sources;++i)RESTORE366(snprintf(source[i],sizeof source[i],"%s/source-%02u.pb",root,i)>0);
  RESTORE366(snprintf(one,sizeof one,"%s/one.bank",root)>0&&snprintf(many,sizeof many,"%s/seventeen.bank",root)>0&&snprintf(direct,sizeof direct,"%s/direct-eighteen.bank",root)>0&&snprintf(roundtrip,sizeof roundtrip,"%s/restored-seventeen.bank",root)>0&&snprintf(continued,sizeof continued,"%s/continued-eighteen.bank",root)>0&&snprintf(tampered,sizeof tampered,"%s/tampered.bank",root)>0&&snprintf(point,sizeof point,"%s/owned.pb",root)>0);}
};
l::workspace_options options(uint64_t working=16*mib){l::workspace_options o{};o.aggregate_bytes=512*mib;o.controller_bytes=16*mib;o.output_bytes=16*mib;o.score_bytes=16*mib;o.working_bytes=working;o.seed_bytes=o.merge_bytes=8*mib;o.max_node_site_work=work;o.tile_sites=16;return o;}
rs_checkpoint_limits persistence(){rs_checkpoint_limits p{};p.work.max_work=work;p.max_output_bytes=64*mib;p.max_record_bytes=4*mib;return p;}
l::rs_fold_handle load(l::workspace& w,const char* label,const char* file){error e{};l::object_handle raw{};l::rs_fold_handle out{};l::resident_rs_fold_report r{};RESTORE366(w.load("raw",file,raw,e)&&w.create_rs_fold(label,raw,rs_normalization::input_order_left_comb,{work},out,r,e)&&r.published&&w.drop_graph(raw,e));return out;}
uint64_t verified{};
void verify(const rs_fold& fold,unsigned variant){const auto expected=literal(variant),got=old::read_tree(fold);RESTORE366(old::same_unordered(got,got.root,expected,expected.root)&&fold.observations().leaf_count()==leaves&&fold.observations().site_count()==sites()&&fold.observations().class_count()==patterns);
 const auto id=fold.observations().reference_identity();RESTORE366(id.size==identity_bytes);for(unsigned i=0;i<identity_bytes;++i)RESTORE366(id.data[i]==identity(i));error e{};
 for(unsigned leaf=0;leaf<leaves;++leaf){char full[name_bytes+1]{};name(leaf,full);const auto actual=fold.name(leaf);RESTORE366(actual.size==name_bytes&&!memcmp(actual.data,full,name_bytes));for(uint64_t s=0;s<sites();++s){uint8_t m{};RESTORE366(fold.mask(leaf,s+1,m,e)&&m==mask(leaf,pattern(s)));}}
 uint64_t at{},class_ids[patterns]{};for(unsigned p=0;p<patterns;++p){const auto c=fold.observations().site_class(at+1);for(unsigned before=0;before<p;++before)RESTORE366(class_ids[before]!=c);class_ids[p]=c;const auto* info=fold.observations().class_info(c);RESTORE366(info&&info->weight==weight(p)&&info->reference==reference(p)&&info->representative_site>=at+1&&info->representative_site<=at+weight(p)&&fold.observations().site_class(info->representative_site)==c);for(uint64_t s=0;s<weight(p);++s)RESTORE366(fold.observations().site_class(at+s+1)==c);at+=weight(p);}RESTORE366(at==sites());
 memory_budget scratch{8*mib};rs_score_metrics r{};const auto truth=score(expected);RESTORE366(fold.score({work},r,e,&scratch)&&r.completed&&r.score==truth.total&&r.ua_score==truth.ua&&!scratch.current());++verified;
}
l::rs_part_bank_stats stats(l::workspace& w,l::rs_part_bank_handle bank){error e{};l::rs_part_bank_stats s{};RESTORE366(w.inspect_rs_part_bank(bank,s,e));return s;}
void checkpoint(l::workspace& w,l::rs_part_bank_handle bank,const char* file){error e{};l::resident_rs_part_bank_checkpoint_report r{};RESTORE366(w.checkpoint_rs_part_bank(bank,file,persistence(),r,e)&&r.completed&&r.published&&r.wire_version==2);}
void emit(const paths& p){for(unsigned i=0;i<sources;++i){memory_budget raw{16*mib};{graph g{};error e{};RESTORE366(graph_for(g,raw,literal(i),e)&&save_native(g,p.source[i],raw,e));}RESTORE366(!raw.current());}}
void make_banks(const paths& p){memory_budget memory{128*mib};{l::workspace w{memory,options()};error e{};const auto carrier=load(w,"carrier",p.source[0]);const auto* f=w.rs_fold_view(carrier,e);RESTORE366(f);verify(*f,0);rs_part_family_limits limits{};limits.kernel.work.max_work=work;l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report r{};
 RESTORE366(w.begin_rs_part_bank("bank",carrier,{f->name(0),2},limits,l::rs_part_bank_mode::partitioned,bank,r,e)&&r.published);checkpoint(w,bank,p.one);
 for(unsigned i=1;i<sources;++i){const auto donor=load(w,"donor",p.source[i]);const auto* d=w.rs_fold_view(donor,e);RESTORE366(d);verify(*d,i);l::resident_rs_part_bank_chart_add_report added{};RESTORE366(w.add_rs_part_bank_chart(bank,donor,leaves,leaves,{},added,e)&&added.source_added&&!added.whole_duplicate&&added.after.donor_count==i&&w.drop_rs_fold(donor,e));if(i==16)checkpoint(w,bank,p.many);}
 RESTORE366(stats(w,bank).donor_count==17);checkpoint(w,bank,p.direct);RESTORE366(w.drop_rs_fold(carrier,e)&&w.retire_rs_part_bank(bank,e)&&w.object_count()==0);}RESTORE366(!memory.current());}
} // namespace r366

namespace r366 {
struct frame{uint64_t offset{},size{},normalization{};};
struct wire_bank{uint64_t header[17]{},count{};frame source[sources]{};};
uint64_t word(FILE* f){uint8_t b[8]{};RESTORE366(fread(b,1,8,f)==8);uint64_t value{};for(unsigned i=0;i<8;++i)value|=uint64_t(b[i])<<(8*i);return value;}
void skip(FILE* f,uint64_t bytes){RESTORE366(bytes<=64*mib&&fseeko(f,off_t(bytes),SEEK_CUR)==0);}
wire_bank inspect_wire(const char* file,unsigned count){FILE* f=fopen(file,"rb");RESTORE366(f);char magic[8]{};RESTORE366(fread(magic,1,8,f)==8&&!memcmp(magic,"L3PBANK\0",8));wire_bank out{};for(auto& h:out.header)h=word(f);
 RESTORE366(out.header[0]==2&&out.header[1]==1&&out.header[3]+1==count&&count<=sources&&out.header[4]==64&&out.header[5]==64&&out.header[6]==100000&&out.header[10]==leaves&&out.header[11]==sites()&&out.header[12]==patterns);const auto truth=score(literal(0));RESTORE366(out.header[15]==truth.total&&out.header[16]==truth.ua);
 RESTORE366(word(f)==1);const auto partitions=word(f),derivations=word(f);RESTORE366(partitions==1&&derivations==1);const uint64_t expected_partition[]{1,1,1,1,0,1};for(auto n:expected_partition)RESTORE366(word(f)==n);
 // Exact primary and child full-name domains are declared by the literal.
 for(unsigned block=0;block<3;++block){RESTORE366(word(f)==(block?1u:2u));for(unsigned j=0;j<(block?1u:2u);++j){const unsigned leaf=block==2?1:j;RESTORE366(word(f)==name_bytes);char actual[name_bytes]{},expected[name_bytes+1]{};name(leaf,expected);RESTORE366(fread(actual,1,name_bytes,f)==name_bytes&&!memcmp(actual,expected,name_bytes));}}
 out.count=count;for(unsigned i=0;i<count;++i){RESTORE366(word(f)==i);out.source[i].normalization=word(f);RESTORE366(out.source[i].normalization==uint64_t(rs_normalization::input_order_left_comb)&&word(f)==1);out.source[i].size=word(f);const auto offset=ftello(f);RESTORE366(offset>=0&&out.source[i].size&&out.source[i].size<=4*mib);out.source[i].offset=uint64_t(offset);skip(f,out.source[i].size);}
 RESTORE366(fread(magic,1,8,f)==8&&!memcmp(magic,"L3PBEND\0",8)&&fgetc(f)==EOF&&!ferror(f)&&fclose(f)==0);return out;
}
void extract(const char* source,frame span,const char* target){RESTORE366(access(target,F_OK)!=0);FILE* in=fopen(source,"rb"),*out=fopen(target,"wb");RESTORE366(in&&out&&fseeko(in,off_t(span.offset),SEEK_SET)==0);uint8_t bytes[4096]{};uint64_t left=span.size;
 while(left){const auto n=left<sizeof bytes?size_t(left):sizeof bytes;RESTORE366(fread(bytes,1,n,in)==n&&fwrite(bytes,1,n,out)==n);left-=n;}RESTORE366(!ferror(in)&&!ferror(out)&&fclose(in)==0&&fclose(out)==0);
}
void verify_bank_file(const paths& p,const char* file,unsigned count,const char* label){const auto wire=inspect_wire(file,count);memory_budget memory{128*mib};{l::workspace w{memory,options()};for(unsigned i=0;i<count;++i){char part[1024]{};RESTORE366(snprintf(part,sizeof part,"%s/frame-%s-%02u.pb",p.directory,label,i)>0);extract(file,wire.source[i],part);const auto handle=load(w,"frame",part);error e{};const auto* fold=w.rs_fold_view(handle,e);RESTORE366(fold);verify(*fold,i);RESTORE366(w.drop_rs_fold(handle,e)&&!unlink(part));}RESTORE366(w.object_count()==0);}RESTORE366(!memory.current());}
uint64_t varint(FILE* f,uint64_t& left){uint64_t value{};for(unsigned shift=0;shift<70;shift+=7){RESTORE366(left);const int c=fgetc(f);RESTORE366(c!=EOF);--left;RESTORE366(shift<63||(c&127)<=1);value|=uint64_t(c&127)<<shift;if(!(c&128))return value;}die("bad varint",__LINE__);}
void copy_file(const char* source,const char* target){FILE* in=fopen(source,"rb"),*out=fopen(target,"wb");RESTORE366(in&&out);uint8_t b[4096]{};for(;;){const auto n=fread(b,1,sizeof b,in);RESTORE366(fwrite(b,1,n,out)==n);if(n<sizeof b)break;}RESTORE366(!ferror(in)&&!ferror(out)&&fclose(in)==0&&fclose(out)==0);}
void tamper_last_identity(const paths& p){const auto bank=inspect_wire(p.many,17);const auto last=bank.source[16];copy_file(p.many,p.tampered);FILE* f=fopen(p.tampered,"r+b");RESTORE366(f&&fseeko(f,off_t(last.offset),SEEK_SET)==0);uint64_t left=last.size;bool changed{};
 while(left&&!changed){const auto tag=varint(f,left),field=tag>>3,kind=tag&7;if(kind==0){varint(f,left);continue;}RESTORE366(kind==2);const auto bytes=varint(f,left);RESTORE366(bytes<=left);if(field==3){RESTORE366(bytes==identity_bytes);const auto offset=ftello(f);RESTORE366(offset>=0);const int original=fgetc(f);RESTORE366(original==identity(0)&&fseeko(f,offset,SEEK_SET)==0&&fputc(original=='A'?'C':'A',f)!=EOF);changed=true;}else skip(f,bytes);left-=bytes;}
 RESTORE366(changed&&fclose(f)==0);
}
void budgets(const l::resident_rs_part_bank_restore_report& r,uint64_t limit){RESTORE366(r.backing.limit_bytes==limit&&r.backing.current_bytes<=r.backing.peak_bytes&&r.backing.peak_bytes<=limit&&r.work<=work);if(r.completed)RESTORE366(r.published&&r.backing.current_bytes&&r.controller.current_bytes&&!r.reload_graph.current_bytes&&!r.query.current_bytes);}
uint64_t baseline(const paths& p){memory_budget memory{128*mib};uint64_t peak{};{l::workspace w{memory,options()};error e{};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report r{};RESTORE366(w.restore_rs_part_bank("one",p.one,persistence(),bank,r,e)&&r.completed&&r.published&&r.after.donor_count==0);budgets(r,options().working_bytes);peak=r.backing.peak_bytes;RESTORE366(peak>=immutable_literal_bytes());l::rs_fold_handle held{};l::resident_rs_bank_carrier_report share{};RESTORE366(w.share_rs_part_bank_carrier("one-held",bank,held,share,e)&&w.retire_rs_part_bank(bank,e));const auto* f=w.rs_fold_view(held,e);RESTORE366(f);verify(*f,0);RESTORE366(w.drop_rs_fold(held,e)&&w.object_count()==0);
 printf("App366 restore one_source_backing_peak=%llu one_source_backing_current=%llu literal_immutable_bytes=%llu\n",(unsigned long long)peak,(unsigned long long)r.backing.current_bytes,(unsigned long long)immutable_literal_bytes());}RESTORE366(!memory.current());return peak;}
uint64_t refused{},occupied{},cancelled{},tampered{},continued{},shared_peak{};
void same_prior(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& b){RESTORE366(a.version==b.version&&a.donor_count==b.donor_count&&a.mode==b.mode&&a.anchor_cut==b.anchor_cut&&a.family.derivations==b.family.derivations&&a.family.seed_score==b.family.seed_score&&a.family.seed_ua_score==b.family.seed_ua_score&&a.cursor_available==b.cursor_available&&a.next_rng_state==b.next_rng_state&&a.lineage_rounds==b.lineage_rounds);}
void rejected(l::workspace& w,l::rs_part_bank_handle prior,l::rs_fold_handle sentinel,rs_checkpoint_limits limits,const char* file,bool stop=false,bool corrupt=false){l::rs_part_bank_stats before{};if(prior.generation)before=stats(w,prior);l::workspace_snapshot inventory{};error e{};RESTORE366(w.list_objects(inventory,e));const auto objects=w.object_count();l::rs_part_bank_handle out{191,nullptr};l::resident_rs_part_bank_restore_report r{};RESTORE366(!w.restore_rs_part_bank("rejected",file,limits,out,r,e)&&out.generation==191&&!out.owner&&!r.completed&&!r.published&&!r.after.version&&!r.controller.current_bytes&&!r.backing.current_bytes&&!r.reload_graph.current_bytes&&!r.query.current_bytes&&e.code!=errc::none&&w.object_count()==objects);const auto cause=e;l::workspace_snapshot after{};RESTORE366(w.list_objects(after,e)&&after.has_part_bank==inventory.has_part_bank&&after.graph_count==inventory.graph_count&&after.fold_count==inventory.fold_count&&after.private_owned_bytes==inventory.private_owned_bytes&&after.private_reserved_bytes==inventory.private_reserved_bytes);if(prior.generation)same_prior(before,stats(w,prior));const auto* f=w.rs_fold_view(sentinel,e);RESTORE366(f);verify(*f,0);
 if(prior.generation)++occupied;else if(stop){RESTORE366(r.cancelled);++cancelled;}else if(corrupt){RESTORE366(r.work&&r.backing.peak_bytes);++tampered;}else ++refused;
 printf("App366 restore refusal kind=%s work=%llu backing_peak=%llu error=%u\n",prior.generation?"occupied-bank":stop?"pre-cancel":corrupt?"last-source-identity":"resource",(unsigned long long)r.work,(unsigned long long)r.backing.peak_bytes,unsigned(cause.code));
}
void restored(const paths& p,uint64_t cap){memory_budget memory{128*mib};{l::workspace w{memory,options(cap)};error e{};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report r{};RESTORE366(w.restore_rs_part_bank("restored",p.many,persistence(),bank,r,e)&&r.completed&&r.published&&r.after.donor_count==16&&r.after.mode==l::rs_part_bank_mode::partitioned&&r.after.family.derivations==1);budgets(r,cap);shared_peak=r.backing.peak_bytes;checkpoint(w,bank,p.roundtrip);
 l::rs_fold_handle sentinel{};l::resident_rs_bank_carrier_report share{};RESTORE366(w.share_rs_part_bank_carrier("sentinel",bank,sentinel,share,e));const auto* original=w.rs_fold_view(sentinel,e);RESTORE366(original);verify(*original,0);
 // The held workspace has one resident BANK. First test its occupied-bank
 // refusal, then retire it while retaining an owned public carrier sentinel,
 // so subsequent WORK/cancel/tamper calls actually enter restoration.
 rejected(w,bank,sentinel,persistence(),p.many);RESTORE366(w.retire_rs_part_bank(bank,e));bank={};
 auto denied=persistence();denied.work.max_work=0;rejected(w,bank,sentinel,denied,p.many);denied=persistence();denied.max_output_bytes=1;rejected(w,bank,sentinel,denied,p.many);ogi::stop_source stop{};RESTORE366(stop.request_stop());denied=persistence();denied.cancellation=stop.get_token();rejected(w,bank,sentinel,denied,p.many,true);rejected(w,bank,sentinel,persistence(),p.tampered,false,true);
 l::resident_rs_part_bank_restore_report fresh{};RESTORE366(w.restore_rs_part_bank("continued",p.many,persistence(),bank,fresh,e)&&fresh.published&&fresh.after.donor_count==16);budgets(fresh,cap);
 const auto donor=load(w,"next",p.source[17]);l::resident_rs_part_bank_chart_add_report add{};RESTORE366(w.add_rs_part_bank_chart(bank,donor,leaves,leaves,{},add,e)&&add.source_added&&!add.whole_duplicate&&add.after.donor_count==17&&w.drop_rs_fold(donor,e));checkpoint(w,bank,p.continued);++continued;
 rs_part_joint_limits query{};query.kernel.work.max_work=work;l::rs_fold_handle owned{};l::resident_rs_part_bank_query_report qr{};RESTORE366(w.create_rs_part_bank_joint("owned",bank,query,owned,qr,e)&&qr.published);const auto* result=w.rs_fold_view(owned,e);RESTORE366(result);verify(*result,0);
 RESTORE366(w.retire_rs_part_bank(bank,e));original=w.rs_fold_view(sentinel,e);result=w.rs_fold_view(owned,e);RESTORE366(original&&result);verify(*original,0);verify(*result,0);RESTORE366(w.drop_rs_fold(sentinel,e));l::resident_rs_checkpoint_report point{};RESTORE366(w.rs_checkpoint(owned,p.point,persistence(),point,e)&&point.checkpoint.verified&&point.checkpoint.published&&w.drop_rs_fold(owned,e)&&w.object_count()==0);
 printf("App366 restore seventeen_sources=17 backing_peak=%llu working_limit=%llu backing_copy_bytes=%llu continuation_sources=18\n",(unsigned long long)r.backing.peak_bytes,(unsigned long long)cap,(unsigned long long)r.backing.tracked_copy_bytes);
 }RESTORE366(!memory.current());}
void tiny_budget(const paths& p){memory_budget memory{128*mib};{l::workspace w{memory,options(1)};error e{};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report r{};RESTORE366(!w.restore_rs_part_bank("denied",p.many,persistence(),bank,r,e)&&!bank.generation&&!bank.owner&&!r.completed&&!r.published&&!r.after.version&&!r.controller.current_bytes&&!r.backing.current_bytes&&!r.reload_graph.current_bytes&&!r.query.current_bytes&&w.object_count()==0);RESTORE366(r.work<=work&&r.backing.peak_bytes<=1&&((!r.backing.limit_bytes&&!r.backing.peak_bytes)||r.backing.limit_bytes==1));++refused;}RESTORE366(!memory.current());}
void reload_owned(const paths& p){memory_budget memory{128*mib};{l::workspace w{memory,options()};const auto owned=load(w,"fresh",p.point);error e{};const auto* fold=w.rs_fold_view(owned,e);RESTORE366(fold);verify(*fold,0);RESTORE366(w.drop_rs_fold(owned,e)&&w.object_count()==0);}RESTORE366(!memory.current());}
} // namespace r366

int main(){using namespace r366;distinct_literals();char directory[]="/tmp/ogi-app366-restore-XXXXXX";RESTORE366(mkdtemp(directory));const paths files{directory};emit(files);make_banks(files);verify_bank_file(files,files.many,17,"before");verify_bank_file(files,files.direct,18,"direct");tamper_last_identity(files);const auto one=baseline(files);RESTORE366(one<=none/4);const uint64_t cap=4*one;
 // One actual measured world plus generous bounded topology/staging overlap.
 // Even the literal identity/name/reference bytes of17 independent copies
 // exceed this allowance; no pimpl size or allocation-count expectation enters.
 RESTORE366(cap<17*immutable_literal_bytes());tiny_budget(files);restored(files,cap);verify_bank_file(files,files.roundtrip,17,"roundtrip");verify_bank_file(files,files.continued,18,"continued");reload_owned(files);
 RESTORE366(shared_peak<=cap&&refused>=3&&occupied==1&&cancelled==1&&tampered==1&&continued==1&&verified>70);printf("App366 restore PASS sources=17 continuation=18 single_peak=%llu shared_peak=%llu derived_working=%llu verified_whole_sources=%llu resource_refusals=%llu occupied_bank_refusals=%llu pre_cancel=%llu late_identity_tamper=%llu artifacts=%s\n",(unsigned long long)one,(unsigned long long)shared_peak,(unsigned long long)cap,(unsigned long long)verified,(unsigned long long)refused,(unsigned long long)occupied,(unsigned long long)cancelled,(unsigned long long)tampered,(char*)directory);}
