#include <ogi_phylo/record_histogram_exact.hpp>

namespace ogi_phylo {
namespace {
using count_view=record_exact_count_view;
using count_row=record_histogram_detail::row;
struct polynomial_range { size_t begin{},count{}; };
struct polynomial {
  buffer<count_row> rows;
  buffer<uint32_t> limbs;
  explicit polynomial(memory_budget& memory,bool scratch=false) noexcept:rows{memory,scratch},limbs{memory,scratch}{}
  void clear() noexcept { rows.clear();limbs.clear(); }
  count_view count(const count_row& row) const noexcept { return {limbs.data()+row.begin,row.count}; }
};

// Natural arithmetic is deliberately private to this first real consumer.
// All operands borrow stable rows/pools; two distinct temporary buffers keep
// arithmetic independent of a destination pool's relocation or commit.
struct exact_work {
  memory_budget& memory;
  record_exact_histogram_limits limits;
  record_exact_histogram_report& report;
  error& err;
  ogi::stop_token stop;
  buffer<uint32_t> temporary[2];
  exact_work(memory_budget& owner,record_exact_histogram_limits cap,
      record_exact_histogram_report& observed,error& problem,ogi::stop_token token) noexcept
      :memory{owner},limits{cap},report{observed},err{problem},stop{token},
       temporary{buffer<uint32_t>{owner,true},buffer<uint32_t>{owner,true}}{}
  bool cancelled() noexcept {
    if(!stop.stop_requested())return false;
    report.cancelled=true;
    fail(err,errc::unsupported,0,"exact record histogram cancelled at a synchronous boundary");return true;
  }
  bool room(uint64_t amount) noexcept {
    return amount<=limits.max_work-report.work_units||
      fail(err,errc::resource_limit,0,"exact record histogram WORK exhausted");
  }
  bool spend(uint64_t amount,uint64_t& counter) noexcept {
    if(cancelled()||!room(amount))return false;
    report.work_units+=amount;counter+=amount;return true;
  }
  bool limb(uint64_t* subset=nullptr) noexcept {
    if(!spend(1,report.count_limb_work))return false;
    if(subset)++*subset;
    return true;
  }
  bool copy_plan(size_t count,size_t width,uint64_t& bytes,uint64_t& after) noexcept {
    return (checked_mul(count,width,bytes)&&checked_add(report.copied_bytes,bytes,after))||
      fail(err,errc::overflow,0,"exact record histogram copy observation overflows");
  }
  template<class T> bool reserve(buffer<T>& rows,size_t required,size_t limit,bool words) noexcept {
    if(required<=rows.capacity())return true;
    if(required>limit)return fail(err,errc::resource_limit,0,"exact record histogram storage capacity exhausted");
    auto capacity=rows.capacity();if(!capacity)capacity=limit<16?limit:16;
    while(capacity<required){if(capacity>limit/2){capacity=limit;break;}capacity*=2;}
    const auto moved=rows.size();uint64_t bytes{},after{},growth{};
    if(cancelled()||!room(moved)||!copy_plan(moved,sizeof(T),bytes,after)||
       !checked_add(report.growth_copied_bytes,bytes,growth)){
      if(err.code==errc::none)fail(err,errc::overflow,0,"exact record histogram growth copy observation overflows");
      return false;
    }
    if(!rows.reserve(capacity,err))return false;
    // reserve has now really copied the old live range and note_copy'd it.
    // No fallible/cancellation gate may erase this actual observation.
    report.work_units+=moved;
    if(words){report.count_limb_work+=moved;report.count_limb_copies+=moved;}
    else report.row_moves+=moved;
    report.copied_bytes=after;report.growth_copied_bytes=growth;return true;
  }
  bool resize_words(buffer<uint32_t>& words,size_t required,size_t limit) noexcept {
    if(!reserve(words,required,limit,true))return false;
    const auto grown=required>words.size()?required-words.size():0;
    if(!spend(grown,report.count_limb_work))return false;
    if(!words.resize(required,err))return false; // Already reserved, trivial construction.
    report.count_limb_zeroes+=grown;return true;
  }
  buffer<uint32_t>& destination(count_view a,count_view b) noexcept {
    return temporary[0].data()!=a.data&&temporary[0].data()!=b.data?temporary[0]:temporary[1];
  }
  bool normalize(buffer<uint32_t>& value,count_view& result) noexcept {
    auto used=value.size();
    while(used){
      if(!limb(&report.count_limb_normalizations))return false;
      if(value[used-1])break;
      --used;
    }
    if(used>limits.max_count_limbs)
      return fail(err,errc::resource_limit,0,"exact record histogram COUNT_LIMBS exhausted");
    result={value.data(),used};return true;
  }
  bool add(count_view a,count_view b,count_view& result) noexcept {
    const auto length=a.size>b.size?a.size:b.size;
    if(!length){result={};return true;}
    auto& out=destination(a,b);
    if(!resize_words(out,length+1,size_t(limits.max_count_limbs)+1))return false;
    uint64_t carry{};
    for(size_t i=0;i<length;++i){
      if(!limb())return false;
      const auto value=uint64_t(i<a.size?a.data[i]:0)+uint64_t(i<b.size?b.data[i]:0)+carry;
      out[i]=uint32_t(value);carry=value>>32;
    }
    if(!limb())return false;
    out[length]=uint32_t(carry);return normalize(out,result);
  }
  bool multiply(count_view a,count_view b,count_view& result) noexcept {
    // The width lower bound applies only to nonzero normalized operands.
    if(!a.size||!b.size){result={};return true;}
    if(a.size>__SIZE_MAX__-b.size)
      return fail(err,errc::overflow,0,"exact record histogram product extent overflows");
    const auto length=a.size+b.size;
    if(length-1>limits.max_count_limbs)
      return fail(err,errc::resource_limit,0,"exact record histogram COUNT_LIMBS exhausted");
    auto& out=destination(a,b);const auto old_size=out.size();
    if(!resize_words(out,length,size_t(limits.max_count_limbs)+1))return false;
    // Newly constructed words are already zero and have been charged above.
    for(size_t i=0;i<old_size&&i<length;++i){if(!limb(&report.count_limb_zeroes))return false;out[i]=0;}
    for(size_t i=0;i<a.size;++i){
      uint64_t carry{};
      for(size_t j=0;j<b.size;++j){
        if(!limb(&report.count_limb_products))return false;
        // (2^32-1)^2 + two (2^32-1) terms fits exactly in uint64.
        const auto value=uint64_t(a.data[i])*b.data[j]+out[i+j]+carry;
        out[i+j]=uint32_t(value);carry=value>>32;
      }
      if(!limb())return false;
      out[i+b.size]=uint32_t(carry);
    }
    return normalize(out,result); // A zero top carry is not a capacity failure.
  }
  bool append_count(polynomial& output,count_view value,size_t& begin) noexcept {
    if(value.size>limits.max_count_limbs)
      return fail(err,errc::resource_limit,0,"exact record histogram COUNT_LIMBS exhausted");
    const auto limit=__SIZE_MAX__/sizeof(uint32_t);
    if(value.size>limit-output.limbs.size())
      return fail(err,errc::overflow,0,"exact record histogram limb pool extent overflows");
    begin=output.limbs.size();
    if(!resize_words(output.limbs,begin+value.size,limit))return false;
    // No row points at this new slice until every fallible step succeeds.
    for(size_t i=0;i<value.size;++i){
      uint64_t bytes{},after{};
      if(!copy_plan(1,sizeof(uint32_t),bytes,after)||!limb(&report.count_limb_copies))return false;
      output.limbs[begin+i]=value.data[i];memory.note_copy(bytes);report.copied_bytes=after;
    }
    return true;
  }
  bool insert(polynomial& output,uint64_t score,count_view value) noexcept {
    if(cancelled())return false;
    if(!value.size)return true;
    size_t low{},high=output.rows.size();
    while(low<high){
      if(!spend(1,report.key_comparisons))return false;
      const auto middle=low+(high-low)/2;
      if(output.rows[middle].score<score)low=middle+1;else high=middle;
    }
    bool equal{};
    if(low<output.rows.size()){
      if(!spend(1,report.key_comparisons))return false;
      equal=output.rows[low].score==score;
    }
    count_view combined=value;
    if(equal&&!add(output.count(output.rows[low]),value,combined))return false;
    const auto old_size=output.rows.size();
    if(!equal){
      if(old_size>=limits.max_support)
        return fail(err,errc::resource_limit,score,"exact record histogram SUPPORT exhausted");
      if(!reserve(output.rows,old_size+1,size_t(limits.max_support),false))return false;
    }
    size_t begin{};if(!append_count(output,combined,begin))return false;
    const auto moves=equal?size_t{1}:old_size-low+1;uint64_t bytes{},after{};
    if(!copy_plan(moves,sizeof(count_row),bytes,after)||!spend(moves,report.row_moves))return false;
    // All commit work is prepaid. No cancellation or allocation after the
    // first descriptor mutation; prior coefficients survive every failure.
    if(!equal){
      if(!output.rows.resize(old_size+1,err))return false;
      for(auto at=old_size;at>low;--at)output.rows[at]=output.rows[at-1];
    }
    output.rows[low]={score,begin,combined.size};
    memory.note_copy(bytes);report.copied_bytes=after;return true;
  }
  bool append(polynomial& output,const polynomial& input) noexcept {
    const auto limit=__SIZE_MAX__/sizeof(count_row);
    if(input.rows.size()>limit-output.rows.size())
      return fail(err,errc::overflow,0,"exact record histogram retained terms overflow");
    if(!reserve(output.rows,output.rows.size()+input.rows.size(),limit,false))return false;
    for(const auto& row:input.rows){
      size_t begin{};if(!append_count(output,input.count(row),begin))return false;
      uint64_t bytes{},after{};
      if(!copy_plan(1,sizeof(count_row),bytes,after)||!spend(1,report.row_moves))return false;
      const auto at=output.rows.size();
      if(!output.rows.resize(at+1,err))return false;
      output.rows[at]={row.score,begin,row.count};memory.note_copy(bytes);report.copied_bytes=after;
    }
    return true;
  }
};
}

bool mutation_record_plan::score_histogram_exact(record_exact_histogram& output,const load_options& options,
    record_exact_histogram_limits limits,record_exact_histogram_report& report,error& err,ogi::stop_token stop) const noexcept {
  if(!source_||!source_->finalized||!source_->memory||!memory_||source_->root>=source_->nodes.size()||
     costs_.size()!=source_->nodes.size())
    return fail(err,errc::invalid_graph,0,"exact record histogram requires a prepared record plan");
  if(!output.fresh()||!options.memory||options.memory==source_->memory||options.memory==memory_||
     !options.workers||options.workers>256||!limits.max_support||!limits.max_work||!limits.max_count_limbs)
    return fail(err,errc::invalid_graph,0,"exact record histogram needs fresh output, positive SUPPORT/WORK/COUNT_LIMBS and distinct QUERY");
  if(limits.max_support>__SIZE_MAX__/sizeof(count_row)||limits.max_count_limbs>__SIZE_MAX__/sizeof(uint32_t)-1||
     source_->nodes.size()>__SIZE_MAX__/sizeof(polynomial_range))
    return fail(err,errc::overflow,0,"exact record histogram support/count/index plan overflows");
  const auto& source=*source_;
  report={};err={};const auto began=clock_ns();report.attempted=true;report.root_policy=root_policy_;
  report.max_support=limits.max_support;report.max_work=limits.max_work;report.max_count_limbs=limits.max_count_limbs;
  report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();
  const bool complete=[&]() noexcept {
    exact_work work{*options.memory,limits,report,err,stop};
    buffer<polynomial_range> nodes{*options.memory,true};
    polynomial retained{*options.memory,true},current{*options.memory},clade{*options.memory,true},next{*options.memory};
    const auto observe=[&]() noexcept {
      uint64_t bytes{},part{};
      const auto polynomial_bytes=[&](const polynomial& value) noexcept {
        uint64_t row_bytes{},limb_bytes{};
        return checked_mul(value.rows.capacity(),sizeof(count_row),row_bytes)&&
          checked_mul(value.limbs.capacity(),sizeof(uint32_t),limb_bytes)&&
          checked_add(row_bytes,limb_bytes,part)&&checked_add(bytes,part,bytes);
      };
      if(!polynomial_bytes(retained)||!polynomial_bytes(current)||!polynomial_bytes(clade)||!polynomial_bytes(next)||
         !checked_mul(nodes.capacity(),sizeof(polynomial_range),part)||!checked_add(bytes,part,bytes))
        return fail(err,errc::overflow,0,"exact record histogram workspace observation overflows");
      for(const auto& words:work.temporary)
        if(!checked_mul(words.capacity(),sizeof(uint32_t),part)||!checked_add(bytes,part,bytes))
          return fail(err,errc::overflow,0,"exact record histogram scratch observation overflows");
      report.workspace_bytes=bytes;report.stored_terms=retained.rows.size();report.stored_limbs=retained.limbs.size();return true;
    };
    const bool built=[&]() noexcept {
      if(work.cancelled()||!nodes.resize(size_t(source.nodes.size()),err))return false;
      for(uint64_t remaining=source.topological.size();remaining;--remaining){
        if(!work.spend(1,report.dp_nodes))return false;
        const auto id=source.topological[remaining-1];const auto& node=source.nodes[id];
        const uint32_t one=1;current.clear();if(!work.insert(current,0,{&one,1}))return false;
        for(uint64_t begin=0;begin<node.outgoing_count;){
          if(!work.spend(1,report.dp_clades))return false;
          const auto group=source.edges[source.outgoing[node.outgoing_begin+begin]].clade;auto end=begin+1;
          while(end<node.outgoing_count){
            if(!work.spend(1,report.edge_visits))return false;
            if(source.edges[source.outgoing[node.outgoing_begin+end]].clade!=group)break;
            ++end;
          }
          clade.clear();
          for(auto at=begin;at<end;++at){
            if(!work.spend(1,report.edge_visits))return false;
            const auto edge_id=source.outgoing[node.outgoing_begin+at];const auto& edge=source.edges[edge_id];
            const auto child=nodes[size_t(edge.child)];
            if(!child.count||child.begin>retained.rows.size()||child.count>retained.rows.size()-child.begin)
              return fail(err,errc::invalid_graph,edge_id,"exact record histogram child polynomial is unavailable");
            const auto shift=root_policy_==mutation_record_root_policy::exclude_ua&&id==source.root?0:edge.mutation_count;
            for(size_t i=0;i<child.count;++i){
              if(!work.spend(1,report.coefficient_visits))return false;
              const auto row=retained.rows[child.begin+i];uint64_t score{};
              if(!checked_add(shift,row.score,score))
                return fail(err,errc::overflow,edge_id,"exact record histogram edge score overflows");
              if(!work.insert(clade,score,retained.count(row)))return false;
            }
          }
          next.clear();
          for(size_t a=0;a<current.rows.size();++a)for(size_t b=0;b<clade.rows.size();++b){
            if(!work.spend(1,report.coefficient_products))return false;
            const auto left=current.rows[a],right=clade.rows[b];uint64_t score{};count_view count{};
            if(!checked_add(left.score,right.score,score))
              return fail(err,errc::overflow,id,"exact record histogram product score overflows");
            if(!work.multiply(current.count(left),clade.count(right),count)||!work.insert(next,score,count))return false;
          }
          auto previous=static_cast<polynomial&&>(current);
          current=static_cast<polynomial&&>(next);next=static_cast<polynomial&&>(previous);begin=end;
        }
        if(id==source.root){
          if(!current.rows.size())return fail(err,errc::invalid_graph,id,"exact record histogram root support is empty");
          count_view total{};
          for(const auto& row:current.rows){
            if(!work.spend(1,report.coefficient_visits))return false;
            count_view sum{};if(!work.add(total,current.count(row),sum))return false;total=sum;
          }
          size_t total_begin{};if(!work.append_count(current,total,total_begin)||work.cancelled()||!observe())return false;
          uint64_t row_bytes{},limb_bytes{};
          if(!checked_mul(current.rows.capacity(),sizeof(count_row),row_bytes)||
             !checked_mul(current.limbs.capacity(),sizeof(uint32_t),limb_bytes)||
             !checked_add(row_bytes,limb_bytes,report.payload_bytes))
            return fail(err,errc::overflow,id,"exact record histogram output payload overflows");
          report.minimum_score=current.rows[0].score;report.maximum_score=current.rows[current.rows.size()-1].score;
          report.support=current.rows.size();report.total_count_limbs=total.size;
          record_exact_histogram result{};
          result.rows_=static_cast<buffer<count_row>&&>(current.rows);
          result.limbs_=static_cast<buffer<uint32_t>&&>(current.limbs);
          result.total_begin_=total_begin;result.total_count_=total.size;result.ready_=true;
          output=static_cast<record_exact_histogram&&>(result);return true;
        }
        nodes[size_t(id)]={retained.rows.size(),current.rows.size()};
        if(!work.append(retained,current))return false;
      }
      return fail(err,errc::invalid_graph,0,"exact record histogram topological order omits root");
    }();
    if(!built)observe();
    return built;
  }();
  report.complete=complete;report.problem=err.code;report.problem_offset=err.offset;report.total_ns=clock_ns()-began;
  report.budget_current_bytes=options.memory->current();report.budget_peak_bytes=options.memory->peak();return complete;
}
} // namespace ogi_phylo
