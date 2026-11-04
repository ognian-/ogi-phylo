#include <ogi_phylo/fasta_newick.hpp>
#include <ogi_phylo/newick.hpp>
#include <ogi/ranges.hpp>
#include <ogi/sort.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t absent = __UINT64_MAX__;
struct phase_timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  bool active{true};
  void finish() noexcept {if (active) {elapsed=clock_ns()-start;active=false;}}
  ~phase_timer() {finish();}
};
struct record {
  wire::slice name{};
  size_t begin{}, sequence_begin{}, sequence_end{};
  uint64_t width{}, differences{};
};
struct line { size_t begin{}, end{}, next{}; };
line next_line(byte_view input, size_t& position) noexcept {
  line result{position,position,position};
  while (position < input.size && input.data[position] != '\r' && input.data[position] != '\n') ++position;
  result.end = position;
  if (position < input.size) {
    const auto first = input.data[position++];
    if (first == '\r' && position < input.size && input.data[position] == '\n') ++position;
  }
  result.next = position; return result;
}
bool sequence_space(uint8_t ch) noexcept { return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'; }
int base(uint8_t ch) noexcept {
  switch (ch) {
    case 'A': case 'a': return 0;
    case 'C': case 'c': return 1;
    case 'G': case 'g': return 2;
    case 'T': case 't': return 3;
    default: return -1;
  }
}
uint8_t letter(int value) noexcept { return uint8_t("ACGT"[value]); }
bool input_valid(byte_view input, error& err) noexcept {
  if (input.size && !input.data) return fail(err, errc::malformed, input.offset, "null FASTA/Newick input");
  uint64_t end{};
  return checked_add(input.offset,input.size,end) || fail(err,errc::overflow,input.offset,"FASTA/Newick input offset overflow");
}
bool name_valid(wire::slice name, bool empty, error& err) noexcept {
  if (!empty && !name.size) return fail(err,errc::malformed,name.offset,"FASTA/Newick leaf name must be nonempty");
  for (size_t i = 0; i < name.size; ++i)
    if (name.data[i] < 0x20 || name.data[i] == 0x7f)
      return fail(err,errc::malformed,name.offset+i,"FASTA/Newick name contains an ASCII control byte");
  return true;
}
int compare(wire::slice left, wire::slice right) noexcept {
  const auto count = left.size < right.size ? left.size : right.size;
  for (size_t i = 0; i < count; ++i) {
    if (left.data[i] < right.data[i]) return -1;
    if (left.data[i] > right.data[i]) return 1;
  }
  return left.size < right.size ? -1 : left.size != right.size;
}
int compare(const newick_entry& left, wire::slice right) noexcept {
  size_t i{}, j{};
  while (i < left.label.size && j < right.size) {
    const auto ch = left.label.data[i++];
    if (ch < right.data[j]) return -1;
    if (ch > right.data[j]) return 1;
    ++j;
    if (left.quoted && ch == '\'') ++i;
  }
  return i < left.label.size ? 1 : j < right.size ? -1 : 0;
}
void sort_records(buffer<record>& records) noexcept {
  const auto sift = [&](size_t root, size_t count) {
    while (root < count / 2) {
      size_t child = root * 2 + 1;
      if (child + 1 < count && compare(records[child].name,records[child+1].name) < 0) ++child;
      if (compare(records[root].name,records[child].name) >= 0) break;
      const auto temporary = records[root]; records[root] = records[child]; records[child] = temporary;
      root = child;
    }
  };
  for (size_t i = records.size()/2; i-- > 0;) sift(i,records.size());
  for (size_t end = records.size(); end > 1; --end) {
    const auto temporary = records[0]; records[0] = records[end-1]; records[end-1] = temporary;
    sift(0,end-1);
  }
}

bool parse_records(byte_view input, uint64_t max_record, uint64_t max_records,
                   bool reference, buffer<record>& records, error& err) noexcept {
  records.clear(); size_t position{};
  const auto finish = [&](record& current, size_t end) {
    current.sequence_end = end;
    if (end-current.begin > max_record)
      return fail(err,errc::resource_limit,input.offset+current.begin,"FASTA record exceeds max_record_bytes");
    return current.width || fail(err,errc::malformed,input.offset+current.sequence_begin,
      reference ? "empty reference FASTA sequence" : "empty alignment FASTA sequence");
  };
  while (position < input.size) {
    const auto current = next_line(input,position);
    if (current.begin < current.end && input.data[current.begin] == '>') {
      if (!records.empty() && !finish(records[records.size()-1],current.begin)) return false;
      if (records.size() == max_records)
        return fail(err,errc::invalid_graph,input.offset+current.begin,
          reference ? "reference FASTA must contain exactly one record" : "alignment has more records than Newick leaves");
      auto begin = current.begin+1, end = current.end;
      while (begin < end && (input.data[begin] == ' ' || input.data[begin] == '\t')) ++begin;
      while (end > begin && (input.data[end-1] == ' ' || input.data[end-1] == '\t')) --end;
      const wire::slice name{input.data+begin,end-begin,size_t(input.offset+begin)};
      if (!name_valid(name,false,err) || !records.push({name,current.begin,current.next,input.size,0,0},err)) return false;
      continue;
    }
    for (size_t i = current.begin; i < current.end; ++i) {
      const auto ch = input.data[i];
      if (ch == ' ' || ch == '\t') continue;
      if (records.empty()) return fail(err,errc::malformed,input.offset+i,
        reference ? "reference FASTA sequence precedes its header" : "alignment FASTA sequence precedes its header");
      if (base(ch) < 0) return fail(err,errc::unsupported,input.offset+i,
        reference ? "reference accepts concrete A/C/G/T only; ambiguity and gaps are unsupported" :
                    "alignment accepts concrete A/C/G/T only; ambiguity and gaps are unsupported");
      if (records[records.size()-1].width == uint64_t(__INT32_MAX__))
        return fail(err,errc::overflow,input.offset+i,"FASTA sequence exceeds INT32_MAX coordinates");
      ++records[records.size()-1].width;
    }
    if (!records.empty() && current.next-records[records.size()-1].begin > max_record)
      return fail(err,errc::resource_limit,input.offset+current.begin,"FASTA record exceeds max_record_bytes");
  }
  if (records.empty()) return fail(err,errc::malformed,input.offset,
    reference ? "empty reference FASTA" : "alignment requires FASTA records");
  return finish(records[records.size()-1],input.size);
}
struct sequence_cursor {
  byte_view input{}; size_t position{}, end{};
  bool next(int& out) noexcept {
    while (position < end) {
      const auto ch = input.data[position++];
      if (sequence_space(ch)) continue;
      out = base(ch); return true;
    }
    return false;
  }
};
struct scratch {
  fasta_newick_metrics& observed;
  buffer<record> records;
  buffer<newick_entry> nodes;
  buffer<newick_frame> frames;
  buffer<uint64_t> record_for_node;
  buffer<uint8_t> reference;
  explicit scratch(memory_budget& memory, fasta_newick_metrics& metrics) noexcept
    : observed{metrics},records{memory,true},nodes{memory,true},frames{memory,true},record_for_node{memory,true},reference{memory,true} {}
  ~scratch() {observe();}
  void observe() const noexcept {
    uint64_t bytes{}, next{};
    const uint64_t counts[]{records.capacity(),nodes.capacity(),frames.capacity(),record_for_node.capacity(),reference.capacity()};
    const uint64_t widths[]{sizeof(record),sizeof(newick_entry),sizeof(newick_frame),sizeof(uint64_t),1};
    for (unsigned i = 0; i < 5; ++i)
      if (!checked_mul(counts[i],widths[i],next) || !checked_add(bytes,next,bytes))
        {bytes=__UINT64_MAX__;break;}
    if (bytes > observed.workspace_bytes) observed.workspace_bytes = bytes;
  }
  void release(memory_budget& memory) noexcept {
    records=buffer<record>{memory,true}; nodes=buffer<newick_entry>{memory,true};
    frames=buffer<newick_frame>{memory,true}; record_for_node=buffer<uint64_t>{memory,true};
    reference=buffer<uint8_t>{memory,true};
  }
};
bool parse_reference(byte_view input, uint64_t max_record, scratch& work,
                     wire::slice& name, error& err) noexcept {
  size_t first{}; while (first < input.size && sequence_space(input.data[first])) ++first;
  if (first == input.size) return fail(err,errc::malformed,input.offset,"empty reference sequence");
  size_t begin{}, end=input.size;
  if (input.data[first] == '>') {
    if (!parse_records(input,max_record,1,true,work.records,err)) return false;
    const auto& record=work.records[0]; name=record.name; begin=record.sequence_begin; end=record.sequence_end;
  } else if (input.size > max_record)
    return fail(err,errc::resource_limit,input.offset,"raw reference exceeds max_record_bytes");
  for (size_t i=begin; i<end; ++i) {
    const auto ch=input.data[i]; if (sequence_space(ch)) continue;
    const auto value=base(ch);
    if (value<0) return fail(err,errc::unsupported,input.offset+i,
      "reference accepts concrete A/C/G/T only; ambiguity and gaps are unsupported");
    if (work.reference.size()==uint64_t(__INT32_MAX__))
      return fail(err,errc::overflow,input.offset+i,"reference exceeds INT32_MAX coordinates");
    if (!work.reference.push(letter(value),err)) return false;
  }
  work.records.clear();
  return !work.reference.empty() || fail(err,errc::malformed,input.offset,"empty reference sequence");
}
text_ref copy_text(graph& out, uint64_t& position, wire::slice value) noexcept {
  const text_ref result{position,value.size};
  if (value.size) {
    ogi::copy(ogi::span<const uint8_t>{value.data,value.size},out.strings.iter_at(position));
    position+=value.size;
  }
  return result;
}
text_ref copy_label(graph& out, uint64_t& position, const newick_entry& entry) noexcept {
  const text_ref result{position,entry.label_size};
  auto destination=out.strings.iter_at(position);
  for (size_t i=0;i<entry.label.size;++i) {
    const auto ch=entry.label.data[i]; *destination=ch; ++destination; ++position;
    if (entry.quoted && ch=='\'') ++i;
  }
  return result;
}

bool load_impl(byte_view alignment, byte_view newick, byte_view reference,
               const load_options& options, graph& out, error& err, fasta_newick_metrics& metrics) noexcept {
  if (out.memory || out.finalized || out.nodes.size() || out.edges.size())
    return fail(err,errc::invalid_graph,0,"FASTA/Newick loader requires a fresh destination");
  if (!options.memory || !options.workers || options.workers>256)
    return fail(err,errc::resource_limit,0,"FASTA/Newick loader requires valid memory and workers");
  if (options.root_boundary.storage || options.root_boundary.genome.id || options.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"FASTA/Newick loader requires ordinary reference UA options");
  if (!input_valid(alignment,err) || !input_valid(newick,err) || !input_valid(reference,err)) return false;
  if (newick.size>options.max_record_bytes)
    return fail(err,errc::resource_limit,newick.offset,"Newick input exceeds max_record_bytes");
  phase_timer parsing{metrics.parse_ns}; scratch work{*options.memory,metrics}; wire::slice reference_name{};
  if (!parse_reference(reference,options.max_record_bytes,work,reference_name,err)) return false;
  newick_result topology{};
  if (!scan_newick({newick.data,newick.size,size_t(newick.offset)},nullptr,0,nullptr,0,topology))
    return fail(err,errc::malformed,topology.offset,topology.message);
  uint64_t node_count{};
  if (!checked_add(topology.count,1,node_count) || topology.count>uint64_t(__INT64_MAX__))
    return fail(err,errc::overflow,newick.offset,"FASTA/Newick topology count overflow");
  if (node_count>options.max_nodes || topology.count>options.max_edges)
    return fail(err,errc::resource_limit,newick.offset,"FASTA/Newick node or edge limit exceeded");
  if (!work.nodes.resize(topology.count,err) || !work.frames.resize(topology.depth,err) ||
      !work.record_for_node.resize(topology.count,err)) return false;
  work.observe();
  if (!scan_newick({newick.data,newick.size,size_t(newick.offset)},work.nodes.data(),work.nodes.size(),
      work.frames.data(),work.frames.size(),topology)) return fail(err,errc::malformed,topology.offset,topology.message);
  for (size_t i=0;i<work.nodes.size();++i) {
    work.record_for_node[i]=absent;
    const auto& n=work.nodes[i];
    if (!name_valid(n.label,n.internal,err)) return false;
    if (!n.internal) ++metrics.leaves;
  }
  // Filled entries retain parent/clade information; parsing frames are dead.
  work.frames=buffer<newick_frame>{*options.memory,true};
  if (!parse_records(alignment,options.max_record_bytes,metrics.leaves,false,work.records,err)) return false;
  work.observe();
  metrics.records=work.records.size(); metrics.sites=work.reference.size();
  metrics.nodes=node_count; metrics.edges=topology.count;
  sort_records(work.records);
  for (size_t i=0;i<work.records.size();++i) {
    const auto& record=work.records[i];
    if (i && !compare(work.records[i-1].name,record.name))
      return fail(err,errc::invalid_graph,record.name.offset,"duplicate alignment FASTA name");
    if (record.width!=metrics.sites)
      return fail(err,errc::invalid_graph,record.name.offset,"alignment FASTA width differs from reference");
  }
  uint64_t matched{};
  for (size_t i=0;i<work.nodes.size();++i) {
    const auto& node=work.nodes[i]; if (node.internal) continue;
    const auto found=ogi::lower_bound(work.records.begin(),work.records.end(),node,
      [](const record& candidate,const newick_entry& query) noexcept {return compare(query,candidate.name)>0;});
    if (found==work.records.end() || compare(node,found->name))
      return fail(err,errc::invalid_graph,node.label.offset,"Newick leaf has no exact alignment FASTA record");
    const auto lo=size_t(found-work.records.begin());
    // Before difference counting, reuse its field as an exact-once name marker.
    if (work.records[lo].differences==absent)
      return fail(err,errc::invalid_graph,node.label.offset,"duplicate Newick leaf name");
    work.records[lo].differences=absent; work.record_for_node[i]=lo; ++matched;
  }
  if (matched!=work.records.size()) return fail(err,errc::invalid_graph,alignment.offset,"alignment has extra FASTA records");
  for (auto& record:work.records) {
    record.differences=0; sequence_cursor cursor{alignment,record.sequence_begin,record.sequence_end}; int value{}; size_t position{};
    while (cursor.next(value)) if (value!=base(work.reference[position++])) ++record.differences;
    if (!checked_add(metrics.mutations,record.differences,metrics.mutations))
      return fail(err,errc::overflow,record.name.offset,"FASTA mutation count overflow");
  }
  graph_plan plan{.nodes=node_count,.edges=topology.count,.mutations=metrics.mutations,
                  .alleles=metrics.mutations,.samples=metrics.leaves};
  if (!checked_add(work.reference.size(),reference_name.size,plan.strings) ||
      !checked_add(plan.strings,topology.label_bytes,plan.strings))
    return fail(err,errc::overflow,newick.offset,"FASTA/Newick string plan overflow");
  parsing.finish(); phase_timer building{metrics.build_ns};
  if (!out.initialize(plan,options,err)) return false;
  out.format=source_format::fasta_newick; out.root=topology.count;
  uint64_t string{},sample{},mutation{};
  out.reference_id=copy_text(out,string,reference_name);
  out.reference_sequence=copy_text(out,string,{work.reference.data(),work.reference.size(),0});
  for (size_t i=0;i<work.nodes.size();++i) {
    const auto& parsed=work.nodes[i]; auto& node=out.nodes[i];
    node.source_id=int64_t(i); node.label=copy_label(out,string,parsed);
    if (!parsed.internal) {
      node.compat_sample_present=true; node.compat_sample=node.label;
      node.samples_begin=sample; node.sample_count=1; out.samples[sample++]=node.label;
    }
    auto& edge=out.edges[i]; edge.source_id=int64_t(i); edge.child=i;
    edge.parent=parsed.parent==size_t(-1) ? out.root : parsed.parent;
    edge.clade=parsed.clade; edge.mutation_begin=mutation;
    if (parsed.internal) continue;
    const auto& record=work.records[size_t(work.record_for_node[i])];
    sequence_cursor cursor{alignment,record.sequence_begin,record.sequence_end}; int value{}; size_t position{};
    while (cursor.next(value)) {
      const auto ref=base(work.reference[position]); ++position;
      if (value==ref) continue;
      out.mutations[mutation]={.position=int32_t(position),.parent=ref,.reference=ref,.has_reference=true,
        .alleles_begin=mutation,.allele_count=1}; out.alleles[mutation++]=value;
    }
    edge.mutation_count=mutation-edge.mutation_begin;
  }
  out.nodes[out.root].source_id=-1;
  if (string!=plan.strings || sample!=plan.samples || mutation!=plan.mutations)
    return fail(err,errc::invalid_graph,0,"FASTA/Newick fill differs from its checked plan");
  out.metrics.source_records=metrics.records; out.metrics.copied_bytes=plan.strings;
  out.metrics.scan_ns=metrics.parse_ns;
  building.finish(); out.metrics.materialize_ns=metrics.build_ns;
  // The graph now owns all names/reference/edge states. No input/index/ref
  // borrows survive, and parsing storage does not overlap finalizer scratch.
  work.release(*options.memory);
  const auto finalize_start=clock_ns();
  const auto complete=finalize_graph(out,options,err) && validate_semantics(out,options,err);
  metrics.finalize_ns=clock_ns()-finalize_start;
  return complete;
}
}  // namespace

bool load_fasta_newick(byte_view alignment, byte_view newick, byte_view reference,
                      const load_options& options, graph& out, error& err, fasta_newick_metrics& metrics) noexcept {
  metrics={}; const auto start=clock_ns();
  const auto loaded=load_impl(alignment,newick,reference,options,out,err,metrics);
  metrics.total_ns=clock_ns()-start; return loaded;
}
bool load_fasta_newick(byte_view alignment, byte_view newick, byte_view reference,
                      const load_options& options, graph& out, error& err) noexcept {
  fasta_newick_metrics metrics{}; return load_fasta_newick(alignment,newick,reference,options,out,err,metrics);
}

}  // namespace ogi_phylo
