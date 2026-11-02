#pragma once
#include "rs_part_bank_continuation_fixture.hpp"

// Independent literal input geometry, legal-SPR stream and whole objectives.
// Every generated tree is composed from ORIGINAL carrier, never a prior donor.
namespace rs_part_bank_accumulate_test {
namespace t=rs_sampled_round_test;namespace q=rs_part_bank_continuation_test;namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;constexpr uint64_t none=t::none,mib=t::mib;
[[noreturn]]inline void fail(const char* x,int line){fprintf(stderr,"accumulate fixture:%d %s\n",line,x);abort();}
#define ACC_REQUIRE(x) do{if(!(x))::rs_part_bank_accumulate_test::fail(#x,__LINE__);}while(false)
inline t::tree singleton(){auto x=t::start(8);const auto ab=t::join(x,0,1),left=t::triple(x,2),right=t::triple(x,5);const auto six=t::join(x,left,right);x.root=t::join(x,ab,six);return x;}
inline t::tree two_loci(){auto x=t::start(12);const auto a=t::six(x,0),b=t::six(x,6);x.root=t::join(x,a,b);return x;}
inline t::tree rejection(){auto x=t::start(16);const auto primary=t::join(x,0,1),a=t::six(x,2),xy=t::join(x,8,9),b=t::six(x,10);const auto eight=t::join(x,a,xy),fourteen=t::join(x,eight,b);x.root=t::join(x,primary,fourteen);return x;}
inline t::data observations(unsigned leaves){auto d=t::strict_data();d.identity="accumulation-independent-literal-v1";
 if(leaves==12){d.sites=3;constexpr uint8_t columns[3][3]{{2,2,1},{2,2,2},{1,1,2}};for(unsigned i=0;i<12;++i)for(unsigned s=0;s<3;++s)d.masks[i][s]=columns[i%3][s];}
 else if(leaves==8){d.sites=3;for(unsigned i=0;i<18;++i)for(unsigned s=0;s<3;++s)d.masks[i][s]=1;d.masks[2][0]=d.masks[4][0]=2;d.masks[5][1]=d.masks[7][1]=2;for(unsigned i=0;i<8;++i)d.masks[i][2]=d.masks[i][0];}
 else d=t::weighted_data();return d;
}
inline unsigned pop(uint64_t x){return t::population(x);}
inline uint64_t maybe(const t::literal& x,uint64_t mask){for(unsigned i=0;i<x.count;++i)if(t::members(x,i)==mask)return i;return none;}
inline bool same(const t::literal& a,const t::literal& b){return a.leaves==b.leaves&&t::equal(a,a.root,b,b.root);}
inline void geometry(const t::literal& actual,const t::tree& input){const auto want=q::from_tree(input);ACC_REQUIRE(same(actual,want));}
struct bank {t::literal carrier{},donors[16]{};unsigned count{};uint64_t anchor{};bool strict{};uint64_t cap{64};};
inline const t::literal& source(const bank& x,unsigned n){ACC_REQUIRE(n<=x.count);return n?x.donors[n-1]:x.carrier;}
struct family {uint64_t derivations{},pins{1};unsigned partitions{},left[17]{},right[17]{},owner[17][2][17]{},node[17][2][17]{};uint64_t masks[17][2]{};};
inline family primary(const bank& b){family f{};
 for(unsigned n=0;n<=b.count;++n){const auto& s=source(b,n);const auto cut=maybe(s,b.anchor);ACC_REQUIRE(cut!=none&&s.leaf[cut]==none);const uint64_t child[]{s.left[cut],s.right[cut]},mask[]{t::members(s,child[0]),t::members(s,child[1])};unsigned part{};for(;part<f.partitions;++part)if(f.masks[part][0]==mask[0]&&f.masks[part][1]==mask[1])break;
  if(part==f.partitions){ACC_REQUIRE(f.partitions<17);++f.partitions;f.masks[part][0]=mask[0];f.masks[part][1]=mask[1];}bool fresh{};
  for(unsigned side=0;side<2;++side){auto& count=side?f.right[part]:f.left[part];bool duplicate{};for(unsigned j=0;j<count;++j)if(t::equal(source(b,f.owner[part][side][j]),f.node[part][side][j],s,child[side]))duplicate=true;
   if(!duplicate){ACC_REQUIRE(count<17);f.owner[part][side][count]=n;f.node[part][side][count]=unsigned(child[side]);++count;fresh=true;}}
  if(n&&fresh)++f.pins;
 }for(unsigned p=0;p<f.partitions;++p)f.derivations+=uint64_t(f.left[p])*f.right[p];return f;
}
inline void common_ports(const bank& b,uint64_t id,uint64_t min,uint64_t max,uint64_t (&ids)[t::capacity],unsigned& count){if(b.carrier.leaf[id]!=none)return;const auto members=t::members(b.carrier,id);const auto size=pop(members);if(id!=b.carrier.root&&size>=min&&size<=max){bool all=true;for(unsigned n=1;n<=b.count;++n)all=all&&maybe(source(b,n),members)!=none;if(all){ACC_REQUIRE(count<t::capacity);ids[count++]=id;}}common_ports(b,b.carrier.left[id],min,max,ids,count);common_ports(b,b.carrier.right[id],min,max,ids,count);}
inline uint64_t missing(const bank& b,const t::literal& donor,uint64_t min,uint64_t max,uint64_t& common,uint64_t& preserved){uint64_t ids[t::capacity]{};unsigned count{};common_ports(b,b.carrier.root,min,max,ids,count);common=count;preserved=0;for(unsigned i=0;i<count;++i){if(maybe(donor,t::members(b.carrier,ids[i]))==none)return ids[i];++preserved;}return none;}
struct proposal {uint64_t locus{},draw{},slot{},ordinal{},initial{},final{},rng{},common{},preserved{},missing{none};t::pair selected{};t::literal tree{};bool rejected{},duplicate{},staged{},primary_changed{},completed{};};
struct locus {uint64_t ordinal{},cut{none},selected_ordinal{none},eligible{},initial{},final{},rng{},first{},attempted{},completed_proposals{};bool selected{},completed{},no_eligible{};};
struct model {bank before{},after{};locus loci[8]{};proposal proposals[16]{};unsigned locus_count{},proposal_count{};uint64_t initial{},attempted{},rng{},materialized{},admissible{},rejected{},duplicates{},staged{},primary_changes{},loci_completed{},proposals_completed{};bool completed{},no_eligible{};errc failure{errc::none};};
inline model predict(const bank& original,uint64_t seed,unsigned max_loci,unsigned draws,uint64_t min,uint64_t max){ACC_REQUIRE(max_loci<=8&&draws&&draws<=2);model m{};m.before=m.after=original;m.initial=m.attempted=seed;const auto choices=t::eligible(original.carrier,min,max);
 for(unsigned outer=0;outer<max_loci;++outer){auto& row=m.loci[m.locus_count++];row.ordinal=outer;row.eligible=choices.count;row.initial=m.attempted;row.first=m.proposal_count;
  if(!choices.count){row.final=m.attempted;row.completed=row.no_eligible=m.no_eligible=true;++m.loci_completed;m.completed=true;return m;}
  row.selected_ordinal=t::sample(m.attempted,choices.count,row.rng);m.rng+=row.rng;row.selected=true;row.cut=choices.ids[row.selected_ordinal];
  for(unsigned draw=0;draw<draws;++draw){ACC_REQUIRE(m.proposal_count<16);auto& p=m.proposals[m.proposal_count++];p.locus=outer;p.draw=draw;p.slot=draw%2;p.initial=m.attempted;auto legal=t::legal(original.carrier,p.slot?original.carrier.right[row.cut]:original.carrier.left[row.cut]);if(!legal.count){p.slot=1-p.slot;legal=t::legal(original.carrier,p.slot?original.carrier.right[row.cut]:original.carrier.left[row.cut]);}ACC_REQUIRE(legal.count);
   p.ordinal=t::sample(m.attempted,legal.count,p.rng);p.final=m.attempted;m.rng+=p.rng;row.rng+=p.rng;p.selected=legal.values[p.ordinal];p.tree=q::canonical(t::move(original.carrier,p.selected));++row.attempted;++m.materialized;p.missing=rs_part_bank_accumulate_test::missing(m.after,p.tree,min,max,p.common,p.preserved);
   if(p.missing!=none){p.rejected=true;++m.rejected;}
   else{++m.admissible;for(unsigned n=0;n<=m.after.count;++n)if(same(source(m.after,n),p.tree))p.duplicate=true;
    if(p.duplicate)++m.duplicates;
    else{const auto cut=maybe(p.tree,original.anchor);const auto anchor=maybe(original.carrier,original.anchor);ACC_REQUIRE(anchor!=none);const bool partition=cut!=none&&t::members(p.tree,p.tree.left[cut])==t::members(original.carrier,original.carrier.left[anchor])&&t::members(p.tree,p.tree.right[cut])==t::members(original.carrier,original.carrier.right[anchor]);
     if(m.after.count>=m.after.cap){m.failure=errc::resource_limit;row.final=m.attempted;m.after=original;return m;}
     if(cut==none||(original.strict&&!partition)){m.failure=errc::unsupported;row.final=m.attempted;m.after=original;return m;}
     const auto before=primary(m.after);ACC_REQUIRE(m.after.count<16);m.after.donors[m.after.count++]=p.tree;const auto after=primary(m.after);p.staged=true;++m.staged;p.primary_changed=after.derivations>before.derivations;m.primary_changes+=p.primary_changed;
    }}p.completed=true;++row.completed_proposals;++m.proposals_completed;
  }row.final=m.attempted;row.completed=true;++m.loci_completed;
 }m.completed=true;return m;
}
inline uint64_t two_seed(const bank& b){for(uint64_t seed=0;seed<4096;++seed){const auto m=predict(b,seed,2,1,6,6);if(m.completed&&m.locus_count==2&&t::members(b.carrier,m.loci[0].cut)==uint64_t(0xfc0)&&t::members(b.carrier,m.loci[1].cut)==uint64_t(0x3f)&&m.staged==2)return seed;}ACC_REQUIRE(false);return 0;}
inline uint64_t reject_seed(const bank& b){for(uint64_t seed=0;seed<4096;++seed){const auto m=predict(b,seed,1,2,6,14);if(m.completed&&m.locus_count==1&&pop(t::members(b.carrier,m.loci[0].cut))==14&&m.rejected==1&&m.staged==1&&m.proposals[0].rejected&&m.proposals[1].staged)return seed;}ACC_REQUIRE(false);return 0;}
// Finite disjoint-six language, independently composed from actual source
// child shapes. No optimizer-reported row or bound supplies an expected value.
struct chart {unsigned count{};uint64_t masks[2]{};unsigned choices[2][2]{},owners[2][2][17]{};};
inline chart language(const bank& b){chart c{};for(unsigned id=0;id<b.carrier.count;++id)if(id!=b.carrier.root&&b.carrier.leaf[id]==none&&pop(t::members(b.carrier,id))==6){ACC_REQUIRE(c.count<2);const auto port=c.count++;c.masks[port]=t::members(b.carrier,id);
 for(unsigned side=0;side<2;++side)for(unsigned n=0;n<=b.count;++n){const auto& s=source(b,n);const auto cut=maybe(s,c.masks[port]);ACC_REQUIRE(cut!=none);const auto child=side?s.right[cut]:s.left[cut];ACC_REQUIRE(t::members(s,child)==t::members(b.carrier,side?b.carrier.right[id]:b.carrier.left[id]));bool duplicate{};
  for(unsigned j=0;j<c.choices[port][side];++j){const auto owner=c.owners[port][side][j];const auto& old=source(b,owner);const auto at=maybe(old,c.masks[port]);if(t::equal(s,child,old,side?old.right[at]:old.left[at]))duplicate=true;}
  if(!duplicate){ACC_REQUIRE(c.choices[port][side]<17);c.owners[port][side][c.choices[port][side]++]=n;}}
 }return c;}
inline uint64_t chart_copy(t::literal& out,const bank& b,const chart& c,const unsigned (&digits)[2][2],uint64_t id){for(unsigned p=0;p<c.count;++p)if(t::members(b.carrier,id)==c.masks[p]){uint64_t child[2]{};for(unsigned side=0;side<2;++side){const auto& s=source(b,c.owners[p][side][digits[p][side]]);const auto cut=maybe(s,c.masks[p]);child[side]=q::copy(out,s,side?s.right[cut]:s.left[cut]);}return q::append(out,child[0],child[1]);}
 if(b.carrier.leaf[id]!=none)return b.carrier.leaf[id];const auto a=chart_copy(out,b,c,digits,b.carrier.left[id]),z=chart_copy(out,b,c,digits,b.carrier.right[id]);return q::append(out,a,z);}
struct optimum {t::literal winner{};t::objective value{};uint64_t raw{},lower_bound{};};
inline optimum solve(const bank& b,const t::data& obs){const auto c=language(b);ACC_REQUIRE(c.count&&c.count<=2);optimum o{};o.winner=b.carrier;o.value=t::score(b.carrier,obs);uint64_t minima[t::max_sites]{};for(auto& x:minima)x=none;unsigned digits[2][2]{};
 bool done{};while(!done){auto tree=q::empty_literal(b.carrier.leaves);tree.root=chart_copy(tree,b,c,digits,b.carrier.root);ACC_REQUIRE(tree.count==b.carrier.count);const auto score=t::score(tree,obs);++o.raw;if(score.total<o.value.total){o.winner=tree;o.value=score;}for(unsigned s=0;s<obs.sites;++s)if(score.site_total[s]<minima[s])minima[s]=score.site_total[s];
  done=true;for(unsigned reverse=c.count*2;reverse;--reverse){const auto p=(reverse-1)/2,side=(reverse-1)%2;if(++digits[p][side]<c.choices[p][side]){done=false;break;}digits[p][side]=0;}}
 for(unsigned s=0;s<obs.sites;++s)o.lower_bound+=minima[s];return o;}
inline uint64_t fresh_scores{};
inline void verified(const rs_fold& fold,const t::literal& tree,const t::data& obs){ACC_REQUIRE(same(t::read(fold),tree));t::observations(fold,obs,tree.leaves);const auto expected=t::score(tree,obs);memory_budget scratch{8*mib};rs_score_metrics r{};error e{};++fresh_scores;ACC_REQUIRE(fold.score({},r,e,&scratch)&&r.completed&&r.score==expected.total&&r.ua_score==expected.ua&&!scratch.current()&&!scratch.scratch_current());}
#undef ACC_REQUIRE
}
