#include "rs_local_line_internal.hpp"
namespace ogi_phylo::rs_local_contributor_detail {
namespace {
namespace conditional=rs_conditional_chart_detail;
bool add(uint64_t& n,uint64_t amount,error& err) noexcept {
  return checked_add(n,amount,n)||fail(err,errc::overflow,amount,"part probe accounting overflows");
}
// Identity is first in every local port. Inside choice coordinates are held.
bool restrict_part(const values& source,uint64_t root,values& out,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  if(root>=source.ports.size())return fail(err,errc::invalid_graph,root,"part probe root is absent");
  out.band=source.band;out.limits=source.limits;out.revision=source.revision;
  out.leaves=source.leaves;out.sites=source.sites;out.classes=source.classes;
  out.legacy_origins=source.legacy_origins;out.primary=source.primary;
  const auto append=[&]<class T>(buffer<T>& into,const buffer<T>& from) noexcept {
    for(const auto& value:from){if(!work.take()||!into.push(value,err))return false;
      out.memory.note_copy(sizeof(T));}return true;
  };
  if(!work.take(9)||!append(out.protected_members,source.protected_members)||
     !append(out.members,source.members)||!append(out.outside,source.outside))return false;
  out.memory.note_copy(9*sizeof(uint64_t));
  for(size_t p=0;p<source.ports.size();++p){
    bool inside{};uint64_t ancestor=p;
    for(size_t steps=0;ancestor!=none&&steps<=source.ports.size();++steps){
      if(!work.take())return false;
      if(ancestor>=source.ports.size())return fail(err,errc::invalid_graph,ancestor,"part probe parent escapes PLAN");
      if(ancestor==root){inside=true;break;}
      ancestor=source.ports[size_t(ancestor)].parent;
    }
    if(!inside&&ancestor!=none)return fail(err,errc::invalid_graph,p,"part probe PLAN hierarchy cycles");
    auto port=source.ports[p];const auto span=port.partitions;
    if(!valid_range(span,source.partitions.size())||!span.count)
      return fail(err,errc::invalid_graph,p,"part probe partition span is invalid");
    port.partitions={out.partitions.size(),inside?span.count:1};
    if(!work.take()||!out.ports.push(port,err))return false;
    out.memory.note_copy(sizeof(port));
    for(uint64_t part=0;part<port.partitions.count;++part){
      auto partition=source.partitions[size_t(span.first+part)];
      for(unsigned side=0;side<2;++side){
        const auto contexts=partition.contexts[side];
        if(!valid_range(contexts,source.contexts.size())||!contexts.count)
          return fail(err,errc::invalid_graph,p,"part probe context span is invalid");
        partition.contexts[side]={out.contexts.size(),inside?contexts.count:1};
        for(uint64_t c=0;c<partition.contexts[side].count;++c){
          auto context=source.contexts[size_t(contexts.first+c)];const auto nodes=context.nodes;
          if(!valid_range(nodes,source.nodes.size())||!nodes.count)
            return fail(err,errc::invalid_graph,p,"part probe annotation span is invalid");
          context.nodes.first=out.nodes.size();
          for(uint64_t n=0;n<nodes.count;++n){
            if(!work.take()||!out.nodes.push(source.nodes[size_t(nodes.first+n)],err))return false;
            out.memory.note_copy(sizeof(rs_conditional_annotation));
          }
          if(!work.take()||!out.contexts.push(context,err))return false;
          out.memory.note_copy(sizeof(context));
        }
      }
      if(!work.take()||!out.partitions.push(partition,err))return false;
      out.memory.note_copy(sizeof(partition));
    }
  }
  report.completed=work.take(0);return report.completed;
}
}
bool line_probe(const values& model,const rs_fold& carrier,uint64_t part,
    rs_local_domain_budgets budgets,const load_options& configured,uint64_t inactive,
    rs_chart_session_limits policy,buffer<rs_conditional_chart_choice>& word,
    line_probe_metrics& report,error& err) noexcept {
  report={};word.clear();report.attempted=true;
  const auto limit=policy.family.kernel.work.max_work;
  const auto remaining=[&]() noexcept {auto out=policy.family.kernel;
    out.work.max_work=report.work<=limit?limit-report.work:0;return out;};
  const auto absorb=[&](uint64_t n,bool cancelled=false) noexcept {
    report.cancelled|=cancelled;
    return n<=remaining().work.max_work?add(report.work,n,err):
      fail(err,errc::overflow,n,"part probe exceeded its WORK allowance");
  };
  auto* canonical=inactive?budgets.alternate:budgets.primary;
  bool okay=[&]() noexcept {
    values restricted{*budgets.domain};metrics copied{};
    const bool ready=restrict_part(model,part,restricted,remaining(),copied,err);
    if(!absorb(copied.work,copied.cancelled)||!ready)return false;
    rs_conditional_chart_builder language;rs_conditional_chart_update_metrics compiled{};
    const bool built=conditional::configuration_access::initialize_local(language,carrier,restricted,
      *budgets.domain,*budgets.scratch,remaining(),compiled,err);
    if(!absorb(compiled.update.work,compiled.update.cancelled)||!built)return false;
    const auto bound=budgets.context->limit()<canonical->limit()?budgets.context->limit():canonical->limit();
    memory_budget secondary{bound};
    struct observe_secondary {memory_budget& memory;uint64_t& copies;~observe_secondary(){copies=memory.tracked_copy_bytes();}} observed_secondary{secondary,report.copy_bytes};
    {
      rs_conditional_chart_session session;auto output=configured;output.memory=canonical;
      policy.family.kernel=remaining();rs_conditional_chart_search_metrics started{};
      const bool began=conditional::configuration_access::begin_search(language,session,output,secondary,
        *budgets.local_owner,*budgets.scratch,policy,started,err,true);
      if(!absorb(started.session.work,started.session.search.cancelled)||!began)return false;
      auto current=started.session;
      if(current.phase==rs_chart_session_phase::paused&&!current.search.completed){
        const auto used=current.work;
        const bool advanced=session.advance(policy.max_prefixes,current,err,policy.family.kernel.cancellation);
        if(current.work<used||!absorb(current.work-used,current.search.cancelled))return false;
        if(!advanced&&err.code!=errc::resource_limit)return false;
      }
      report.prefixes=current.prefixes_completed;
      report.completed=current.search.completed&&current.search.optimal&&!current.search.cancelled;
      report.censored=!report.completed;report.verified=current.search.witness_verified;
      report.total=current.search.upper_bound;report.ua=current.search.verification.ua_score;
      report.improved=current.search.improved;
      if(!report.verified)return err.code!=errc::none?false:
        fail(err,errc::invalid_graph,part,"part probe has no verified retained witness");
      conditional::session_view view{};
      if(!conditional::configuration_access::view(session,view,err))return false;
      uint64_t paid{};bool cancelled{};auto copying=remaining();meter work{copying,paid,cancelled,err};
      bool copied_word=true;
      for(size_t i=0;i<view.incumbent_count;++i){
        if(!work.take()||!word.push(view.incumbent[i],err)){copied_word=false;break;}
        budgets.controller->note_copy(sizeof(rs_conditional_chart_choice));
      }
      // Bounds are a necessary coordinate-lift check. Inside coordinates are
      // copied verbatim; exterior choices are all zero in both languages.
      const bool lifted=[&]() noexcept {bool reached{};for(const auto& choice:word){
        reached|=choice.port==part;
        if(!work.take(3)){copied_word=false;break;}
        if(choice.port>=model.ports.size())return fail(err,errc::invalid_graph,choice.port,"part probe lifted port is absent");
        const auto span=model.ports[size_t(choice.port)].partitions;
        if(choice.partition>=span.count||!valid_range(span,model.partitions.size()))
          return fail(err,errc::invalid_graph,choice.port,"part probe lifted partition is absent");
        const auto& partition=model.partitions[size_t(span.first+choice.partition)];
        if(choice.left>=partition.contexts[0].count||choice.right>=partition.contexts[1].count)
          return fail(err,errc::invalid_graph,choice.port,"part probe lifted context is absent");
      } return reached||fail(err,errc::invalid_graph,part,"part probe identity does not reach requested part");}();
      if(!absorb(paid,cancelled)||!copied_word||!lifted)return false;
    }
    if(secondary.current())return fail(err,errc::invalid_graph,part,"part probe temporary provider did not drain");
    return true;
  }();
  if(!okay){report.completed=report.verified=report.improved=false;report.censored=err.code==errc::resource_limit;
    word.clear();return false;}
  if(report.censored&&err.code==errc::resource_limit)err={};
  return true;
}
}
