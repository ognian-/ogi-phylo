#pragma once
#include "c332_u_common.hpp"
namespace u332::chart_detail {
inline data ordinary_data() {
  data d{};d.leaves=12;d.sites=24;d.identity="c332-chart-17class-explicit";
  constexpr unsigned pairs[8][2]{{2,1},{2,0},{1,3},{1,2},{1,0},{0,3},{0,2},{0,1}};
  for(unsigned k=0;k<8;++k)for(unsigned j=0;j<3;++j) {
    const auto site=3*k+j;const auto a=pairs[k][0],z=pairs[k][1];d.reference[site]=uint8_t(a);
    for(unsigned l=0;l<12;++l)d.masks[l][site]=uint8_t(1u<<(j<2?(l%3<2?z:a):(l%3?z:a)));
  }
  d.masks[0][0]|=uint8_t(1u<<d.reference[0]);U332_CHECK(classes(d)==17);return d;
}
struct row {uint64_t depth{},ordinal{},rank{},lower{},upper{},ua{};};
struct ordinary_oracle {
  p::finite domain{};data observations{ordinary_data()};score values[256]{};
  row rows[512]{};unsigned digits[6]{};uint64_t count{},upper{},ua{},winner{};
  ordinary_oracle() {
    domain=p::six(true);domain.swapped=true;const auto seed=mathematics(b::display(15),observations);
    upper=seed.total;ua=seed.ua;
    for(unsigned rank=0;rank<256;++rank){unsigned word[6]{};p::decode(domain,6,rank,word);values[rank]=mathematics(g::whole(domain,word),observations);}
    visit(0,0,true);uint64_t best=seed.total,best_rank{};
    for(unsigned rank=0;rank<256;++rank)if(values[rank].total<best){best=values[rank].total;best_rank=rank;}
    U332_CHECK(upper==best&&winner==best_rank&&count&&upper<seed.total);
  }
  uint64_t bound(unsigned depth) const {
    uint64_t minima[32]{};for(unsigned s=0;s<observations.sites;++s)minima[s]=all;
    for(unsigned rank=0;rank<256;++rank) {
      unsigned word[6]{};p::decode(domain,6,rank,word);bool matches=true;
      for(unsigned j=0;j<depth;++j)matches=matches&&digits[j]==word[j];if(!matches)continue;
      for(unsigned s=0;s<observations.sites;++s)if(values[rank].site[s]<minima[s])minima[s]=values[rank].site[s];
    }
    uint64_t result{};for(unsigned s=0;s<observations.sites;++s){U332_CHECK(minima[s]!=all);result+=minima[s];}return result;
  }
  void visit(unsigned depth,uint64_t rank,bool identity) {
    for(unsigned digit=0;digit<domain.radix[depth];++digit) {
      digits[depth]=digit;const bool same=identity&&!digit,leaf=depth==5;if(same&&leaf)continue;
      const auto lower=bound(depth+1),current_rank=rank*domain.radix[depth]+digit;
      const bool prune=lower>=upper;U332_CHECK(count<512);auto& r=rows[count++];
      r.depth=depth+1;r.ordinal=digit;r.rank=current_rank;r.lower=lower;
      if(!prune&&leaf){U332_CHECK(values[current_rank].total==lower);upper=lower;ua=values[current_rank].ua;winner=current_rank;}
      r.upper=upper;r.ua=ua;if(!prune&&!leaf)visit(depth+1,current_rank,same);
    }
  }
  b::tree selected() const {unsigned word[6]{};p::decode(domain,6,winner,word);return g::whole(domain,word);}
  void progress(const rs_chart_session_metrics& m) const {
    const auto n=m.prefixes_completed;U332_CHECK(n<=count&&m.search.prefix_transactions==n&&m.search.dp_attempts==n&&m.search.bounds_completed==n);
    const auto seed=mathematics(b::display(15),observations);
    U332_CHECK(m.search.upper_bound==(n?rows[n-1].upper:seed.total));
    U332_CHECK(m.search.verification.ua_score==(n?rows[n-1].ua:seed.ua));
    if(n<count)U332_CHECK(m.phase==rs_chart_session_phase::paused&&m.next_depth==rows[n].depth&&m.next_ordinal==rows[n].ordinal);
    else U332_CHECK(m.phase==rs_chart_session_phase::complete&&m.search.completed&&m.search.optimal&&m.search.lower_bound==upper);
  }
};
inline rs_chart_session_metrics inspect(const rs_chart_session& s){rs_chart_session_metrics m{};error e{};U332_CHECK(s.inspect(m,e));return m;}
inline void ordinary_lifecycle(unsigned workers,unsigned tile,bool durable) {
  phase="ordinary public lane context and independent prefix/rank mathematics";ordinary_oracle oracle;
  memory_budget source{cap},primary{cap},alternate{cap},domain{cap},query{cap},io{cap};
  rs_fold carrier{},donor{};initialize(carrier,source,b::display(15),oracle.observations);initialize(donor,source,b::display(),oracle.observations);
  const rs_fold* inputs[]{&donor};rs_chart_session session{};rs_chart_session_metrics m{};rs_chart_execution_metrics x{};error e{};
  uint64_t parallel{},serial{},kernels{};
  {
    pool runtime(workers);
    U332_CHECK(session.begin_parallel(carrier,inputs,1,{3,6},output(primary),alternate,domain,query,
      limits(tile),runtime.executor,{workers,cap},m,x,e));
    chart_execution(x,workers);parallel+=x.parallel_tiles;serial+=x.serial_tiles;kernels+=x.kernel_work;
    oracle.progress(m);U332_CHECK(m.search.initial.bounds.classes==17);
    U332_CHECK(m.search.initial.bounds.lower_bound==oracle.bound(0)&&m.search.initial.bounds.upper_bound==mathematics(b::display(15),oracle.observations).total);
    const auto before=m;const auto current=query.current(),domain_current=domain.current();
    U332_CHECK(session.advance_parallel(0,runtime.executor,{workers,cap},m,x,e));
    U332_CHECK(m.work==before.work&&m.prefixes_completed==before.prefixes_completed&&!x.submitted&&!x.kernel_work);
    U332_CHECK(query.current()==current&&domain.current()==domain_current);
    retire(carrier);retire(donor);U332_CHECK(source.current());
    U332_CHECK(session.advance_parallel(1,runtime.executor,{workers,cap},m,x,e));
    chart_execution(x,workers);parallel+=x.parallel_tiles;serial+=x.serial_tiles;kernels+=x.kernel_work;oracle.progress(m);
  }
  if(durable) {
    phase="ordinary durable retirement and cross-worker continuation";
    char path[]="/tmp/c332-chart-search-XXXXXX";int fd=mkstemp(path);U332_CHECK(fd>=0&&!close(fd)&&!unlink(path));
    rs_chart_persistence_metrics pm{};const auto prefix=m;
    U332_CHECK(session.checkpoint(path,io,{},pm,e)&&pm.completed&&pm.published);session.reset();
    U332_CHECK(!source.current()&&!primary.current()&&!alternate.current()&&!domain.current()&&!query.current()&&!io.current());
    initialize(carrier,source,b::display(15),oracle.observations);initialize(donor,source,b::display(),oracle.observations);
    U332_CHECK(session.restore(carrier,inputs,1,path,output(primary),alternate,domain,query,io,{},pm,e));
    U332_CHECK(pm.restored&&pm.completed&&pm.snapshot_matched&&pm.integrity_checked&&pm.session.work==prefix.work&&pm.session.prefixes_completed==prefix.prefixes_completed);
    m=inspect(session);oracle.progress(m);retire(carrier);retire(donor);U332_CHECK(!unlink(path)&&!io.current());
  }
  {
    const unsigned final_workers=durable?(workers==4?1:4):workers;pool runtime(final_workers);
    for(unsigned i=0;m.phase==rs_chart_session_phase::paused&&i<512;++i) {
      const auto n=m.prefixes_completed;U332_CHECK(session.advance_parallel(i%2?7:1,runtime.executor,{final_workers,cap},m,x,e));
      U332_CHECK(m.prefixes_completed>=n&&m.prefixes_completed-n<=(i%2?7u:1u));chart_execution(x,final_workers);
      parallel+=x.parallel_tiles;serial+=x.serial_tiles;kernels+=x.kernel_work;oracle.progress(m);
    }
    U332_CHECK(m.phase==rs_chart_session_phase::complete&&m.search.selected_derivation_available&&m.search.selected_derivation==oracle.winner);
  }
  U332_CHECK(kernels);if(workers==1||tile==4)U332_CHECK(serial);if(workers==4)U332_CHECK(parallel);
  rs_fold result{},alias{};U332_CHECK(session.finish(result,m,e)&&alias.share_from(result,e));session.reset();
  U332_CHECK(!domain.current()&&!query.current()&&!query.scratch_current());
  verify(result,oracle.selected(),oracle.observations);checkpoint(result,oracle.values[oracle.winner]);retire(result);
  verify(alias,oracle.selected(),oracle.observations);retire(alias);
  U332_CHECK(!source.current()&&!primary.current()&&!alternate.current()&&!domain.current()&&!query.current());
  printf("C332 ordinary workers=%u tile=%u durable=%u rank=%llu total=%llu ua=%llu prefixes=%llu parallel=%llu serial=%llu kernel=%llu CURRENT=0\n",
    workers,tile,unsigned(durable),(unsigned long long)oracle.winner,(unsigned long long)oracle.upper,(unsigned long long)oracle.ua,
    (unsigned long long)oracle.count,(unsigned long long)parallel,(unsigned long long)serial,(unsigned long long)kernels);
}
} // namespace u332::chart_detail
namespace u332::chart_detail {
inline int triple(b::tree& t,int a,unsigned k) {
  return k==0?b::join(t,a,b::join(t,a+1,a+2)):k==1?b::join(t,a+1,b::join(t,a,a+2)):b::join(t,a+2,b::join(t,a,a+1));
}
inline int half(b::tree& t,int a,bool absent,unsigned x,unsigned y) {
  return absent?b::join(t,b::join(t,a,a+3),b::join(t,b::join(t,a+1,a+4),b::join(t,a+2,a+5))):b::join(t,triple(t,a,x),triple(t,a+3,y));
}
inline b::tree conditional_tree(unsigned n,unsigned rank) {
  b::tree t{};t.leaves=t.count=14;t.ports=7;for(unsigned i=0;i<14;++i)t.nodes[i].leaf=int(i);
  const unsigned width=n*n+1,left=rank/width,right=rank%width;U332_CHECK(rank<width*width);
  const int a=half(t,0,left==n*n,left/n,left%n),z=half(t,6,right==n*n,right/n,right%n);
  t.root=b::join(t,b::join(t,a,z),b::join(t,12,13));return t;
}
inline b::tree conditional_source(unsigned index) {
  if(index<2)return conditional_tree(1,index?3:0);
  const unsigned n=index,index_word=(n-1)*n+n-1,width=n*n+1;return conditional_tree(n,index_word*width+index_word);
}
inline data conditional_data() {
  data d{};d.leaves=14;d.sites=19;d.identity="c332-conditional17-weighted";
  constexpr unsigned pairs[14][2]{{0,1},{3,4},{6,7},{9,10},{0,2},{3,5},{6,8},{0,3},{1,4},{2,5},{6,9},{7,10},{8,11},{1,2}};
  for(unsigned s=0;s<14;++s)for(unsigned l=0;l<14;++l)d.masks[l][s]=uint8_t(l==pairs[s][0]||l==pairs[s][1]?2:1);
  for(unsigned l=0;l<14;++l){d.masks[l][14]=2;d.masks[l][15]=uint8_t(l==0?3:1);d.masks[l][16]=uint8_t(l==7?5:1);d.masks[l][17]=d.masks[l][0];d.masks[l][18]=d.masks[l][7];}
  U332_CHECK(classes(d)==17);return d;
}
inline void conditional_plan(const rs_fold& carrier,rs_conditional_port_spec* rows) {
  constexpr unsigned starts[7]{0,0,0,3,6,6,9},lengths[7]{12,6,3,3,6,3,3};
  for(unsigned port=0;port<7;++port)rows[port]={b::cut(carrier,starts[port],lengths[port]),port==0||port==1||port==4?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional};
}
struct word {rs_conditional_chart_choice rows[7]{};unsigned count{};};
inline word choices(unsigned n,unsigned rank) {
  word out{};const unsigned width=n*n+1,left=rank/width,right=rank%width;
  auto add=[&](unsigned port,unsigned partition){out.rows[out.count++]={port,partition,0,0};};
  add(0,0);add(1,left==n*n);if(left!=n*n){add(2,left/n);add(3,left%n);}
  add(4,right==n*n);if(right!=n*n){add(5,right/n);add(6,right%n);}return out;
}
inline rs_conditional_chart_session_metrics inspect(const rs_conditional_chart_session& s){rs_conditional_chart_session_metrics m{};error e{};U332_CHECK(s.inspect(m,e));return m;}
inline void conditional_lifecycle(unsigned workers,unsigned n) {
  phase="conditional explicit100-word oracle, grammar/shape retirement";const auto observations=conditional_data();
  score table[100]{};const unsigned width=n*n+1,count=width*width;unsigned best{};
  for(unsigned r=0;r<count;++r){table[r]=mathematics(conditional_tree(n,r),observations);if(table[r].total<table[best].total)best=r;}
  memory_budget source{cap},builder_domain{cap},builder_query{cap},primary{cap},alternate{cap},domain{cap},query{cap};
  rs_fold sources[4]{};for(unsigned i=0;i<=n;++i)initialize(sources[i],source,conditional_source(i),observations);
  rs_conditional_port_spec rows[7]{};conditional_plan(sources[0],rows);const rs_fold* donors[]{&sources[1]};
  auto family=limits().family;rs_conditional_chart_builder builder{};rs_conditional_chart_update_metrics update{};error e{};
  U332_CHECK(builder.initialize(sources[0],donors,1,rows,7,{3,12},builder_domain,builder_query,family,update,e));
  for(unsigned i=2;i<=n;++i)U332_CHECK(builder.add(sources[i],builder_query,family.kernel,update,e));
  U332_CHECK(!builder_query.current());
  for(unsigned rank=0;rank<count;++rank) {
    const auto w=choices(n,rank);memory_budget display_memory{cap};rs_fold shown{};rs_conditional_chart_query_metrics report{};
    U332_CHECK(builder.display(w.rows,w.count,shown,output(display_memory),builder_query,family.kernel,report,e));
    U332_CHECK(report.completed&&report.verified&&report.rank_available&&report.rank==rank&&report.total==table[rank].total&&report.ua==table[rank].ua);
    verify(shown,conditional_tree(n,rank),observations);retire(shown);U332_CHECK(!display_memory.current()&&!builder_query.current());
    if(rank==0||rank==count-1)for(unsigned depth=0;depth<=w.count;++depth) {
      uint64_t lower=all,first=all,words{};
      for(unsigned r=0;r<count;++r){const auto other=choices(n,r);bool matches=depth<=other.count;
        for(unsigned j=0;j<depth&&matches;++j)matches=w.rows[j].port==other.rows[j].port&&w.rows[j].partition==other.rows[j].partition;
        if(matches){if(first==all)first=r;++words;if(table[r].total<lower)lower=table[r].total;}}
      U332_CHECK(builder.bound_prefix(depth?w.rows:nullptr,depth,builder_query,family.kernel,report,e));
      U332_CHECK(report.completed&&report.prefix.first_available&&report.prefix.first==first&&report.prefix.words_available&&report.prefix.words==words&&report.prefix.lower_bound<=lower&&!builder_query.current());
    }
  }
  rs_conditional_chart_session session{};rs_conditional_chart_search_metrics start{};
  U332_CHECK(builder.begin_search(session,output(primary),alternate,domain,query,limits(),start,e));
  auto m=inspect(session);U332_CHECK(m.version==n&&m.active_words_available&&m.active_words==count);
  const auto held=m;U332_CHECK(builder.add(sources[n],builder_query,family.kernel,update,e));
  U332_CHECK(update.update.whole_duplicate);m=inspect(session);U332_CHECK(m.version==held.version&&m.work==held.work);
  builder.reset();for(auto& s:sources)retire(s);
  U332_CHECK(builder_domain.current()&&source.current()&&!builder_query.current());
  uint64_t submitted{},parallel{},serial{};
  {pool runtime(workers);
    for(unsigned i=0;m.phase==rs_chart_session_phase::paused&&i<2048;++i) {
      const auto before=m;rs_chart_execution_metrics x{};
      U332_CHECK(session.advance_parallel(i%3?7:1,runtime.executor,{workers,cap},m,x,e));chart_execution(x,workers);
      submitted+=x.submitted;parallel+=x.parallel_tiles;serial+=x.serial_tiles;
      U332_CHECK(m.prefixes_completed>=before.prefixes_completed&&m.prefixes_completed-before.prefixes_completed<=(i%3?7u:1u));
      U332_CHECK(m.search.witness_verified&&m.search.verification.completed&&m.search.upper_bound>=table[best].total);
    }
  }
  U332_CHECK(m.phase==rs_chart_session_phase::complete&&m.search.completed&&m.search.optimal&&m.search.lower_bound==table[best].total&&m.search.upper_bound==table[best].total&&m.search.verification.ua_score==table[best].ua);
  U332_CHECK(m.search.selected_derivation_available&&m.search.selected_derivation==best&&serial);
  if(workers==4&&m.prefixes_completed)U332_CHECK(parallel&&submitted);
  const auto selected=choices(n,best);
  for(unsigned port=0;port<7;++port) {
    rs_conditional_chart_assignment actual{};U332_CHECK(session.inspect_assignment(rs_conditional_assignment_set::incumbent,port,actual,e));
    const rs_conditional_chart_choice* expected{};for(unsigned j=0;j<selected.count;++j)if(selected.rows[j].port==port)expected=&selected.rows[j];
    if(expected)U332_CHECK(actual.state==rs_conditional_assignment_state::fixed&&actual.choice.partition==expected->partition);
    else U332_CHECK(actual.state==rs_conditional_assignment_state::inactive);
  }
  rs_fold result{},alias{};U332_CHECK(session.finish(result,m,e)&&alias.share_from(result,e));session.reset();
  U332_CHECK(!domain.current()&&!query.current()&&!builder_domain.current());
  verify(result,conditional_tree(n,best),observations);checkpoint(result,table[best]);retire(result);
  verify(alias,conditional_tree(n,best),observations);retire(alias);
  U332_CHECK(!source.current()&&!primary.current()&&!alternate.current()&&!builder_query.current());
  printf("C332 conditional workers=%u grammar=%u words=%u rank=%u total=%llu ua=%llu jobs=%llu parallel=%llu serial=%llu CURRENT=0\n",
    workers,n,count,best,(unsigned long long)table[best].total,(unsigned long long)table[best].ua,
    (unsigned long long)submitted,(unsigned long long)parallel,(unsigned long long)serial);
}
} // namespace u332::chart_detail
namespace u332 {
inline void chart_serial_compatibility() {
  phase="ordinary serial compatibility and frozen WORK clipping";chart_detail::ordinary_oracle truth;
  memory_budget source{cap},a{cap},z{cap},d{cap},q{cap},aa{cap},zz{cap},dd{cap},qq{cap};
  rs_fold carrier{},donor{};initialize(carrier,source,b::display(15),truth.observations);initialize(donor,source,b::display(),truth.observations);
  const rs_fold* roster[]{&donor};error e{};rs_chart_session ordinary{},one{};rs_chart_session_metrics m{},n{};rs_chart_execution_metrics x{};sampling_executor unused{};
  U332_CHECK(ordinary.begin(carrier,roster,1,{3,6},output(a),z,d,q,limits(),m,e));
  const auto admission=m.work;
  U332_CHECK(one.begin_parallel(carrier,roster,1,{3,6},output(aa),zz,dd,qq,limits(),unused,{1,cap},n,x,e));
  U332_CHECK(m.work==n.work&&m.search.work==n.search.work&&!x.submitted&&!x.planning_work);
  while(m.phase==rs_chart_session_phase::paused) {
    U332_CHECK(ordinary.advance(1,m,e)&&one.advance_parallel(1,unused,{1,cap},n,x,e));
    U332_CHECK(m.work==n.work&&m.search.work==n.search.work&&m.prefixes_completed==n.prefixes_completed&&m.next_depth==n.next_depth&&m.next_ordinal==n.next_ordinal);
    U332_CHECK(m.search.upper_bound==n.search.upper_bound&&m.search.bound_work==n.search.bound_work&&m.search.witness_work==n.search.witness_work&&!x.planning_work&&!x.submitted);
    truth.progress(m);truth.progress(n);
  }
  ordinary.reset();one.reset();U332_CHECK(!a.current()&&!z.current()&&!d.current()&&!q.current()&&!aa.current()&&!zz.current()&&!dd.current()&&!qq.current());
  auto clipped=limits();clipped.family.kernel.work.max_work=admission+1;
  U332_CHECK(ordinary.begin(carrier,roster,1,{3,6},output(a),z,d,q,clipped,m,e));
  {pool runtime(4);U332_CHECK(ordinary.advance_parallel(all,runtime.executor,{4,cap},m,x,e));
    U332_CHECK(m.phase==rs_chart_session_phase::stopped&&m.search.stop==rs_chart_optimize_stop::resource_limit&&!m.search.completed&&!m.search.optimal&&!m.prefixes_completed&&m.work<=admission+1);
    if(x.submitted)U332_CHECK(x.joined&&x.drained);
  }
  rs_fold retained{};U332_CHECK(ordinary.finish(retained,m,e));ordinary.reset();retire(carrier);retire(donor);
  verify(retained,b::display(15),truth.observations);retire(retained);
  U332_CHECK(!source.current()&&!a.current()&&!z.current()&&!d.current()&&!q.current());
}
inline bool chart_lifecycle_cases() {
  chart_detail::ordinary_lifecycle(1,4,false);chart_detail::ordinary_lifecycle(4,4,false);
  chart_detail::ordinary_lifecycle(4,3,true);chart_detail::ordinary_lifecycle(1,5,true);
  chart_detail::conditional_lifecycle(1,2);chart_detail::conditional_lifecycle(1,3);
  chart_detail::conditional_lifecycle(4,3);chart_serial_compatibility();return true;
}
}
namespace u332 {
inline bool conditional_durable_compatibility() {
  phase="conditional durable grammar retirement and serial continuation";
  const auto observations=chart_detail::conditional_data();score table[100]{};unsigned best{};
  for(unsigned r=0;r<100;++r){table[r]=mathematics(chart_detail::conditional_tree(3,r),observations);if(table[r].total<table[best].total)best=r;}
  memory_budget source{cap},bd{cap},bq{cap},a{cap},z{cap},d{cap},q{cap},io{cap};rs_fold sources[4]{};
  for(unsigned i=0;i<4;++i)initialize(sources[i],source,chart_detail::conditional_source(i),observations);
  rs_conditional_port_spec rows[7]{};chart_detail::conditional_plan(sources[0],rows);
  const rs_fold* donors[]{&sources[1],&sources[2],&sources[3]};auto family=limits().family;error e{};
  rs_conditional_chart_builder builder{};rs_conditional_chart_update_metrics u{};
  U332_CHECK(builder.initialize(sources[0],donors,3,rows,7,{3,12},bd,bq,family,u,e));
  rs_conditional_chart_session session{};rs_conditional_chart_search_metrics start{};
  U332_CHECK(builder.begin_search(session,output(a),z,d,q,limits(),start,e));auto m=chart_detail::inspect(session);
  {pool runtime(4);rs_chart_execution_metrics x{};U332_CHECK(session.advance_parallel(1,runtime.executor,{4,cap},m,x,e));chart_execution(x,4);U332_CHECK(x.submitted&&m.phase==rs_chart_session_phase::paused);}
  const auto prefix=m;char path[]="/tmp/c332-conditional-durable-XXXXXX";int fd=mkstemp(path);U332_CHECK(fd>=0&&!close(fd)&&!unlink(path));
  rs_conditional_chart_persistence_metrics saved{};U332_CHECK(session.checkpoint(path,io,{},saved,e)&&saved.completed&&saved.published);
  builder.reset();for(auto& value:sources)retire(value);session.reset();
  U332_CHECK(!source.current()&&!bd.current()&&!bq.current()&&!a.current()&&!z.current()&&!d.current()&&!q.current()&&!io.current());
  for(unsigned i=0;i<4;++i)initialize(sources[i],source,chart_detail::conditional_source(i),observations);
  chart_detail::conditional_plan(sources[0],rows);
  U332_CHECK(session.restore(sources[0],donors,3,rows,7,{3,12},path,output(a),z,d,q,io,{},saved,e));
  U332_CHECK(saved.restored&&saved.completed&&saved.snapshot_matched&&saved.integrity_checked&&!io.current());
  m=chart_detail::inspect(session);U332_CHECK(m.work==prefix.work&&m.prefixes_completed==prefix.prefixes_completed&&m.next_port==prefix.next_port&&m.next_local_selector==prefix.next_local_selector);
  for(auto& value:sources)retire(value);
  while(m.phase==rs_chart_session_phase::paused)U332_CHECK(session.advance(7,m,e));
  U332_CHECK(m.search.completed&&m.search.optimal&&m.search.upper_bound==table[best].total&&m.search.verification.ua_score==table[best].ua&&m.search.selected_derivation_available&&m.search.selected_derivation==best);
  rs_fold result{};U332_CHECK(session.finish(result,m,e));session.reset();verify(result,chart_detail::conditional_tree(3,best),observations);retire(result);
  U332_CHECK(!source.current()&&!a.current()&&!z.current()&&!d.current()&&!q.current()&&!io.current()&&!unlink(path));return true;
}
}
