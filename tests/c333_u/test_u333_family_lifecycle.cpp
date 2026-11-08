#include "u333_common.hpp"
using namespace u333;
namespace {
void displays(const rs_part_family& family,const f::data& d,bool partitioned,bool reversed=false){
  error e{};memory_budget q{cap},out{cap};rs_part_family_metrics m{};U333_CHECK(family.inspect(m,e));
  uint64_t ordinal{},best=none,winning{},ua{};
  for(unsigned pindex=0;pindex<m.partition_count;++pindex){rs_part_partition_metrics row{};U333_CHECK(family.inspect_partition(pindex,row,e)&&row.derivation_offset==ordinal&&row.derivations==row.slot_options[0]*row.slot_options[1]);
    for(unsigned l=0;l<row.slot_options[0];++l)for(unsigned r=0;r<row.slot_options[1];++r,++ordinal){
      const auto tree=partitioned?p::display(pindex,pindex?(l^unsigned(reversed)):0,pindex?(r^unsigned(reversed)):0):f::display(l?(reversed?3-l:l):0,r);
      const auto truth=oracle(tree,d);if(truth.total<best){best=truth.total;winning=ordinal;ua=truth.ua;}
      rs_part_display_metrics scored{},made{};U333_CHECK(family.score_display(pindex,l,r,q,limits().kernel,scored,e)&&scored.completed&&scored.contextual_total==truth.total&&scored.derivation==ordinal&&scored.partition_derivation==l*row.slot_options[1]+r&&!q.current());
      {rs_fold result{};U333_CHECK(family.materialize_display(pindex,l,r,result,{.memory=&out},q,limits().kernel,made,e)&&made.completed&&made.verified&&made.score==truth.total&&made.ua_score==truth.ua&&made.derivation==ordinal);verify(result,tree,d,truth);}U333_CHECK(!q.current()&&!out.current());
    }
  }
  U333_CHECK(ordinal==m.derivations);
  for(unsigned mode=0;mode<3;++mode){rs_part_joint_limits l=search();l.bnb=mode>0;l.cache_right=mode>1;rs_part_joint_metrics selected{};rs_fold result{};U333_CHECK(family.optimize(result,{.memory=&out},q,l,selected,e)&&selected.completed&&selected.verified&&selected.optimal&&selected.selected_derivation==winning&&selected.score==best&&selected.ua_score==ua&&selected.candidates_scored+selected.covered_derivations==ordinal&&selected.identity_verifications==1&&!q.current());}
}
void initialization(bool partitioned,bool reversed){
  stage=partitioned?"partitioned ordered bindings and literal five-display mathematics":"strict late one/two-sided contributors and literal six-display mathematics";
  const auto d=f::observations();memory_budget am{cap},bm{cap},cm{cap},fm{cap},q{cap};
  {rs_fold a{},b{},c{},duplicate{};build(a,am,partitioned?p::display():f::display(0,0),d,true);build(b,bm,partitioned?p::display(1,0,0,true):f::display(1,0,true),d);build(c,cm,partitioned?p::display(1,1,1,true):f::display(2,1,true),d,true);error e{};U333_CHECK(duplicate.share_from(a,e));const auto ar=a.reference_count(),br=b.reference_count(),cr=c.reference_count();
    const rs_fold* first=reversed?&c:&b;const rs_fold* last=reversed?&b:&c;const rs_fold* roster[]{&duplicate,first,first,&duplicate,last,last};
    {rs_part_family family{};rs_part_family_metrics m{};fault::begin(fault::kind::allocation);const bool ok=initialize(family,a,roster,6,partitioned,fm,q,m,e);U333_CHECK(!fault::end());U333_CHECK(ok&&family.usable()&&m.prepared&&m.seed_verified&&m.sources_checked==6&&m.pinned_sources==3&&m.partition_count==(partitioned?2u:1u)&&m.derivations==(partitioned?5u:6u)&&!q.current());
      U333_CHECK(matching_requests(bank_request(6))>=1&&b.reference_count()==br+1&&c.reference_count()==cr+1&&a.reference_count()>ar);
      const auto old00=option(family,0,0,0),old01=option(family,0,1,0);U333_CHECK(old00.source->shares_backing(a)&&old01.source->shares_backing(a));
      if(partitioned){for(unsigned side=0;side<2;++side){const auto zero=option(family,1,side,0),one=option(family,1,side,1);U333_CHECK(zero.source->shares_backing(*first)&&one.source->shares_backing(*last)&&members(*zero.source,zero.node)==(side?52u:11u));}}
      else{U333_CHECK(option(family,0,0,1).source->shares_backing(*first)&&option(family,0,0,2).source->shares_backing(*last)&&option(family,0,1,1).source->shares_backing(c));}
      const auto held=fm.current();displays(family,d,partitioned,reversed);U333_CHECK(fm.current()==held);same_option(old00,option(family,0,0,0));same_option(old01,option(family,0,1,0));
      printf("{\"U333\":\"family\",\"partitioned\":%u,\"reversed\":%u,\"planned_capacity\":6,\"published_contributors\":2,\"bank_charge\":%llu,\"current\":%llu,\"peak\":%llu,\"allocations\":%llu,\"tracked_copies\":%llu,\"explicit_copies\":%llu}\n",unsigned(partitioned),unsigned(reversed),(unsigned long long)bank_request(6),(unsigned long long)held,(unsigned long long)fm.peak(),(unsigned long long)fm.allocation_count(),(unsigned long long)fm.tracked_copy_bytes(),(unsigned long long)m.source_copy_bytes);
    }U333_CHECK(!fm.current()&&!q.current()&&a.reference_count()==ar&&b.reference_count()==br&&c.reference_count()==cr);
  }U333_CHECK(!am.current()&&!bm.current()&&!cm.current());
}
void duplicates(){
  stage="zero, lazy all-duplicate, and configurable unpartitioned source cap above64";
  memory_budget am{cap},fm{cap},q{cap};const auto d=f::observations();
  {rs_fold a{};build(a,am,f::display(0,0),d);const rs_fold* duplicate[70]{};for(auto& p:duplicate)p=&a;uint64_t empty_owned{},empty_allocations{};
    const unsigned counts[]{0,37,70};for(unsigned n:counts){rs_part_family family{};rs_part_family_metrics m{};error e{};auto l=limits();l.max_sources=70;fault::begin(fault::kind::allocation);const bool ok=initialize(family,a,duplicate,n,false,fm,q,m,e,l);U333_CHECK(!fault::end());U333_CHECK(ok&&m.derivations==1&&m.pinned_sources==1&&m.sources_checked==n&&!q.current());if(n)U333_CHECK(!matching_requests(bank_request(n)));else{empty_owned=fm.current();empty_allocations=fm.allocation_count();}U333_CHECK(fm.current()==empty_owned);rs_part_partition_metrics row{};U333_CHECK(family.inspect_partition(0,row,e)&&row.slot_options[0]==1&&row.slot_options[1]==1);U333_CHECK(empty_allocations>0);}
  }U333_CHECK(!am.current()&&!fm.current()&&!q.current());
}
void append_and_retirement(){
  stage="changed append old/new overlap, frozen addresses, fully charged duplicate reuse, result aliases";
  const auto d=f::observations();memory_budget am{cap},bm{cap},cm{cap},fm{cap},q{cap},output{cap};rs_fold kept{},alias{};
  {rs_fold a{},b{},c{};build(a,am,f::display(0,0),d);build(b,bm,f::display(1,0,true),d);build(c,cm,f::display(2,1,true),d);error e{};const rs_fold* donors[]{&b};rs_part_family before{},after{},unchanged{};rs_part_family_metrics old{},fresh{},reused{};rs_part_family_append_metrics changed{},duplicate{};U333_CHECK(initialize(before,a,donors,1,false,fm,q,old,e));const auto anchor=option(before,0,0,0),left=option(before,0,0,1);const auto oldbytes=fm.current(),oldalloc=fm.allocation_count();
    fault::begin(fault::kind::allocation);const bool ok=after.append_from(before,c,fm,q,limits(),fresh,changed,e);U333_CHECK(!fault::end());U333_CHECK(ok&&changed.completed&&!changed.family_reused&&changed.context_reused&&changed.seed_reused&&changed.new_options==2&&changed.new_partitions==0&&fresh.derivations==6&&fm.current()>oldbytes&&fm.peak()>=fm.current()&&fm.allocation_count()>oldalloc&&matching_requests(bank_request(2))>=1&&!q.current());same_option(anchor,option(before,0,0,0));same_option(left,option(before,0,0,1));displays(after,d,false);rs_part_display_metrics old_display{};U333_CHECK(before.score_display(1,0,q,limits().kernel,old_display,e)&&old_display.completed&&old_display.contextual_total==oracle(f::display(1,0),d).total);
    printf("{\"U333\":\"changed-append-overlap\",\"old_current\":%llu,\"both_current\":%llu,\"peak\":%llu,\"allocations_added\":%llu,\"metadata_copies\":%llu,\"tracked_copies\":%llu,\"context_rows_reused\":%llu,\"work\":%llu,\"bank_charge\":%llu}\n",(unsigned long long)oldbytes,(unsigned long long)fm.current(),(unsigned long long)fm.peak(),(unsigned long long)(fm.allocation_count()-oldalloc),(unsigned long long)changed.metadata_copy_bytes,(unsigned long long)fm.tracked_copy_bytes(),(unsigned long long)changed.context_rows_reused,(unsigned long long)changed.work,(unsigned long long)bank_request(2));
    const auto fill=fm.limit()-fm.current();U333_CHECK(fm.charge(fill,e));const auto fully=fm.current(),alloc=fm.allocation_count();fault::begin(fault::kind::allocation);const bool shared=unchanged.append_from(after,b,fm,q,limits(),reused,duplicate,e);U333_CHECK(!fault::end());U333_CHECK(shared&&duplicate.completed&&duplicate.family_reused&&duplicate.context_reused&&duplicate.seed_reused&&!duplicate.new_options&&!duplicate.new_partitions&&fm.current()==fully&&fm.allocation_count()==alloc);same_option(option(after,0,0,2),option(unchanged,0,0,2));fm.uncharge(fill);
    rs_part_display_metrics made{};const auto truth=oracle(f::display(2,1),d);U333_CHECK(after.materialize_display(2,1,kept,{.memory=&output},q,limits().kernel,made,e)&&made.score==truth.total&&made.ua_score==truth.ua&&alias.share_from(kept,e));
    retire(a);retire(b);retire(c);U333_CHECK(am.current()&&bm.current()&&cm.current());retire(before);U333_CHECK(fm.current()>0);displays(after,d,false);retire(after);U333_CHECK(fm.current()>0);displays(unchanged,d,false);retire(unchanged);U333_CHECK(!fm.current()&&!bm.current()&&!cm.current()&&am.current());verify(alias,f::display(2,1),d,truth);retire(kept);U333_CHECK(output.current()&&am.current());verify(alias,f::display(2,1),d,truth);
  }U333_CHECK(!fm.current()&&!q.current()&&!bm.current()&&!cm.current());retire(alias);U333_CHECK(!am.current()&&!output.current());
}
void initialization_refusals(bool part){
  stage=part?"every partitioned initialization allocation/share refusal and retained private prefixes":"every strict initialization allocation/share refusal and retained private prefixes";
  const auto d=f::observations();memory_budget am{cap},bm{cap},cm{cap},q{cap};
  {rs_fold a{},b{},c{};build(a,am,part?p::display():f::display(0,0),d);build(b,bm,part?p::display(1,0,0,true):f::display(1,0,true),d);build(c,cm,part?p::display(1,1,1,true):f::display(2,1,true),d);const rs_fold* roster[]{&a,&b,&b,&c};const auto ar=a.reference_count(),br=b.reference_count(),cr=c.reference_count();
    for(auto kind:fault_kinds){uint64_t total{};{memory_budget fm{cap};rs_part_family complete{};rs_part_family_metrics m{};error e{};fault::begin(kind);const bool ok=initialize(complete,a,roster,4,part,fm,q,m,e);U333_CHECK(!fault::end()&&ok);total=fault::calls();}U333_CHECK(total>0);
      for(uint64_t at=1;at<=total;++at){memory_budget fm{cap};{rs_part_family denied{};rs_part_family_metrics m{};error e{};fault::begin(kind,at);const bool ok=initialize(denied,a,roster,4,part,fm,q,m,e);const auto hit=fault::end();U333_CHECK(hit==1&&!ok&&!denied.usable()&&!m.prepared&&!q.current()&&!q.scratch_current());rs_part_option_view invalid{};rs_part_display_metrics display{};U333_CHECK(!denied.inspect_option(0,0,0,invalid,e)&&!denied.score_display(0,0,q,limits().kernel,display,e)&&!display.completed);/* fm and pin refs may remain private here. */}U333_CHECK(!fm.current()&&a.reference_count()==ar&&b.reference_count()==br&&c.reference_count()==cr);}
      printf("{\"U333\":\"initialize-refusal\",\"partitioned\":%u,\"kind\":%u,\"sites\":%llu}\n",unsigned(part),unsigned(kind),(unsigned long long)total);
    }
    for(unsigned capkind=0;capkind<6;++capkind){memory_budget fm{capkind==5?0:cap};{rs_part_family denied{};rs_part_family_metrics m{};error e{};auto l=limits();ogi::stop_source stop{};if(capkind==0)l.max_sources=3;if(capkind==1)l.max_options=1;if(capkind==2)l.max_derivations=1;if(capkind==3)l.kernel.work.max_work=0;if(capkind==4){U333_CHECK(stop.request_stop());l.kernel.cancellation=stop.get_token();}U333_CHECK(!initialize(denied,a,roster,4,part,fm,q,m,e,l)&&!denied.usable()&&!m.prepared&&!q.current());}U333_CHECK(!fm.current()&&a.reference_count()==ar&&b.reference_count()==br&&c.reference_count()==cr);}
  }U333_CHECK(!am.current()&&!bm.current()&&!cm.current()&&!q.current());
}
void append_refusals(){
  stage="all staged append allocation/share boundaries preserve immutable predecessor";
  const auto d=f::observations();memory_budget am{cap},bm{cap},cm{cap},fm{cap},q{cap};
  {rs_fold a{},b{},c{};build(a,am,f::display(0,0),d);build(b,bm,f::display(1,0,true),d);build(c,cm,f::display(2,1,true),d);const rs_fold* donors[]{&b};rs_part_family prior{};rs_part_family_metrics built{};error e{};U333_CHECK(initialize(prior,a,donors,1,false,fm,q,built,e));const auto old=option(prior,0,0,1);const auto bytes=fm.current(),ar=a.reference_count(),br=b.reference_count(),cr=c.reference_count();
    for(auto kind:fault_kinds){uint64_t total{};{rs_part_family success{};rs_part_family_metrics m{};rs_part_family_append_metrics r{};fault::begin(kind);const bool ok=success.append_from(prior,c,fm,q,limits(),m,r,e);U333_CHECK(!fault::end()&&ok);total=fault::calls();}U333_CHECK(total>0&&fm.current()==bytes);
      for(uint64_t n=1;n<=total;++n){rs_part_family failed{};rs_part_family_metrics m{};rs_part_family_append_metrics r{};fault::begin(kind,n);const bool ok=failed.append_from(prior,c,fm,q,limits(),m,r,e);U333_CHECK(fault::end()==1&&!ok&&!failed.usable()&&!r.completed&&fm.current()==bytes&&!q.current()&&prior.usable()&&a.reference_count()==ar&&b.reference_count()==br&&c.reference_count()==cr);same_option(old,option(prior,0,0,1));rs_part_display_metrics scored{};U333_CHECK(prior.score_display(1,0,q,limits().kernel,scored,e)&&scored.contextual_total==oracle(f::display(1,0),d).total);}
    }
  }U333_CHECK(!am.current()&&!bm.current()&&!cm.current()&&!fm.current()&&!q.current());
}
void topology_chart(){
  stage="real chart consumes topology-only family with carrier plus contributing donors";
  const auto d=f::observations();memory_budget am{cap},bm{cap},cm{cap},domain{cap},q{cap},out{cap};
  {rs_fold a{},b{},c{};build(a,am,f::display(0,0),d);build(b,bm,f::display(1,0,true),d);build(c,cm,f::display(2,1,true),d);const rs_fold* donors[]{&b,&c};rs_scaffold_part port{cut(a,63),0,2,1};rs_chart_metrics m{};error e{};rs_fold result{};fault::begin(fault::kind::allocation);const auto status=rs_part_family::chart_bounds(a,donors,2,&port,1,result,{.memory=&out},domain,q,limits(),m,e);U333_CHECK(!fault::end());U333_CHECK(status==rs_scaffold_outcome::complete&&m.bounds.completed&&m.bounds.witness_verified&&m.bounds.fixed_complete&&m.bounds.fixed_total==oracle(f::display(2,1),d).total&&matching_requests(bank_request(3))>=1&&!domain.current()&&!q.current());verify(result,f::display(2,1),d,oracle(f::display(2,1),d));}
  U333_CHECK(!am.current()&&!bm.current()&&!cm.current()&&!domain.current()&&!q.current()&&!out.current());
}
}
int main(){for(bool part:flags)for(bool reversed:flags)initialization(part,reversed);duplicates();append_and_retirement();initialization_refusals(false);initialization_refusals(true);append_refusals();topology_chart();puts("PASS U333 primary immutable family bank lifecycle");}
