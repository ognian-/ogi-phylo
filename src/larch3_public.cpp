#include "larch3_public.hpp"
#include "larch3_numeric_grammar.hpp"
#include "larch3_topology_certify_combined.hpp"
#include "larch3_topology_certify_response.hpp"
#include "topology_certify_verify.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <larch3/larch3_plateau.hpp>
#include <larch3/larch3_workspace.hpp>
#include <larch3/save_native.hpp>

namespace matsen::larch3::public_cli {
namespace {
namespace g = ckit::grammar;
using g::atom;
using g::atom_kind;
using g::status;
using ckit::token_kind;
constexpr uint64_t syntax_key = 1, command_key = 2;
constexpr uint64_t optimize_thread_limit = uint64_t{1}<<16;
constexpr uint64_t certify_path_identifier = uint64_t{1}<<17;
constexpr size_t argument_limit = 10, number_tokens = 32, constant_limit = 22;
constexpr size_t region_limit = argument_limit * (number_tokens + 1) + 4;

enum class command : uint8_t {
  empty, constant, load, save, load_usher, chart_free, optimize, help, quit, topology_certify, topology_verify
};
enum class role : uint8_t { name, path, number, unpinned };
enum class constant_type : uint8_t { number, path };

struct form {
  const char* keyword{};
  command kind{};
  size_t count{};
  role roles[argument_limit]{};
  bool thread_limit{};
};
constexpr form forms[] {
  {"load", command::load, 2, {role::name,role::path}},
  {"save", command::save, 2, {role::name,role::path}},
  {"load_usher", command::load_usher, 3, {role::name,role::path,role::path}},
  {"chart_free", command::chart_free, 2, {role::name,role::name}},
  {"topology_certify", command::topology_certify, 3, {role::name,role::number,role::number}},
  {"topology_certify", command::topology_certify, 4, {role::name,role::number,role::number,role::number}},
  {"topology_certify", command::topology_certify, 4, {role::name,role::name,role::number,role::number}},
  {"topology_certify", command::topology_certify, 4, {role::name,role::path,role::number,role::number}},
  {"topology_certify", command::topology_certify, 5, {role::name,role::name,role::number,role::number,role::number}},
  {"topology_certify", command::topology_certify, 5, {role::name,role::path,role::number,role::number,role::number}},
  {"topology_certify", command::topology_certify, 5, {role::name,role::name,role::path,role::number,role::number}},
  {"topology_certify", command::topology_certify, 6, {role::name,role::name,role::path,role::number,role::number,role::number}},
  {"topology_verify", command::topology_verify, 4, {role::name,role::path,role::number,role::number}},
  {"topology_verify", command::topology_verify, 5, {role::name,role::path,role::number,role::number,role::number}},
  {"topology_verify", command::topology_verify, 5, {role::name,role::name,role::path,role::number,role::number}},
  {"topology_verify", command::topology_verify, 6, {role::name,role::name,role::path,role::number,role::number,role::number}},
  {"optimize", command::optimize, 2, {role::path,role::path}},
  {"optimize", command::optimize, 3, {role::path,role::path,role::unpinned}},
  {"optimize", command::optimize, 3, {role::path,role::path,role::number},true},
  {"optimize", command::optimize, 6, {role::path,role::path,role::number,role::number,
                                      role::number,role::number}},
  {"optimize", command::optimize, 7, {role::path,role::path,role::number,role::number,
                                      role::number,role::number,role::unpinned}},
  {"optimize", command::optimize, 7, {role::path,role::path,role::number,role::number,
                                      role::number,role::number,role::number},true},
  {"optimize", command::optimize, 10, {role::path,role::path,role::number,role::number,
                                       role::number,role::number,role::number,role::number,
                                       role::number,role::number}}
};
constexpr atom literal(ckit::text_view text) noexcept { return {atom_kind::literal,text}; }
constexpr atom category(token_kind kind) noexcept { return {atom_kind::token_kind,{},kind}; }
constexpr atom name_atom = category(token_kind::identifier), literal_atom = category(token_kind::quoted);
constexpr g::production name_head{1,0,&name_atom,1}, path_heads[]{{1,0,&name_atom,1},{2,0,&literal_atom,1}};
constexpr g::syntax_description name_syntax{&name_head,1,false}, path_syntax{path_heads,2,false};
constexpr atom unpinned_atom = literal({"unpinned",8});
constexpr g::production unpinned_head{1,0,&unpinned_atom,1};
constexpr g::syntax_description unpinned_syntax{&unpinned_head,1,false};
constexpr atom comma_atom = literal({",",1}), close_atom = literal({")",1});
constexpr g::production comma_head{1,0,&comma_atom,1}, close_head{1,0,&close_atom,1};
constexpr g::syntax_description comma_syntax{&comma_head,1,false}, close_syntax{&close_head,1,false};
constexpr g::expression_program numbers{
  &numeric_grammar::numeric,&numeric_grammar::numeric_arithmetic,
  &numeric_grammar::numeric_operand_syntax,&numeric_grammar::numeric_operand_meanings
};

bool is(ckit::text_view text, const char* spelling) noexcept {
  return ckit::equal(text,ckit::literal(spelling));
}
uint64_t pack(ckit::span span) noexcept { return span.begin | (uint64_t(span.end)<<32); }
ckit::span unpack(uint64_t packed) noexcept { return {uint32_t(packed),uint32_t(packed>>32)}; }
uint64_t pack_owner(ckit::region_handle owner) noexcept {
  return owner ? uint64_t(owner.slot) | (uint64_t(owner.generation)<<32) : 0;
}
ckit::region_handle unpack_owner(uint64_t packed) noexcept {
  return packed ? ckit::region_handle{uint32_t(packed),uint32_t(packed>>32)} : ckit::region_handle{};
}
command kind(const ckit::fact_value& value) noexcept { return command(value.words[0]&255); }
size_t count(const ckit::fact_value& value) noexcept { return (value.words[0]>>8)&255; }

// A source region can be reused by Ckit after edits elsewhere. Each path
// therefore carries a source-owner identity and a region-relative extent.
struct path_anchor { uint64_t owner{}, extent{}; };
ckit::text_view spelling(const ckit::graph& graph, uint64_t owner, uint64_t extent) noexcept {
  const auto bytes=graph.bytes(unpack_owner(owner));
  const auto span=unpack(extent);
  if (!bytes.data||span.begin>span.end||span.end>bytes.size) return {};
  return {bytes.data+span.begin,span.end-span.begin};
}
bool decode_path(ckit::text_view text, char* output, error& err) noexcept {
  if (text.size<2||text.data[0]!='"'||text.data[text.size-1]!='"')
    return fail(err,errc::malformed,0,"path must be quoted");
  size_t length{};
  char first{};
  for (size_t i=1;i+1<text.size;++i) {
    auto c=text.data[i];
    if (c=='\\') {
      if (++i+1>=text.size) return fail(err,errc::malformed,i,"unfinished path escape");
      c=text.data[i];
      if(c=='n') c='\n';
      else if(c=='t') c='\t';
      else if(c!='\\'&&c!='"') return fail(err,errc::malformed,i,"invalid path escape");
    }
    if (!c) return fail(err,errc::malformed,i,"NUL is not allowed in paths");
    if (length==4095) return fail(err,errc::resource_limit,i,"path exceeds 4095 bytes");
    if (!length) first=c;
    if (output) output[length]=c;
    ++length;
  }
  if (!length||(length==1&&first=='-')) return fail(err,errc::malformed,0,"expected a file path");
  if (output) output[length]=0;
  return true;
}

struct tokens {
  ckit::context& context;
  size_t index[region_limit]{};
  size_t size{};
  bool collect() noexcept {
    for (size_t i=0;i<context.token_count();++i) {
      if (context.token_at(i).kind==token_kind::newline) continue;
      if (size==region_limit) return false;
      index[size++]=i;
    }
    if (size&&is(at(this,size-1).text,";")) --size;
    return true;
  }
  static g::token_view at(const void* opaque,size_t i) noexcept {
    const auto& input=*static_cast<const tokens*>(opaque);
    const auto token=input.context.token_at(input.index[i]);
    return {token.kind,input.context.text(token)};
  }
  g::token_stream stream() const noexcept { return {this,size,at}; }
  ckit::span extent(size_t first,size_t end) const noexcept {
    return {context.token_at(index[first]).source.begin,context.token_at(index[end-1]).source.end};
  }
  uint64_t relative(size_t first,size_t end) const noexcept {
    const auto span=extent(first,end);
    const auto start=context.subject().source.begin;
    return pack({span.begin-start,span.end-start});
  }
};

struct resolved_constant {
  bool found{};
  constant_type type{};
  uint64_t number{};
  path_anchor path{};
};

struct evaluation {
  tokens& input;
  uint64_t environment{};
  bool run{};
  bool blocked{};
  error problem{};
  g::token_range captured[argument_limit]{};

  resolved_constant find(ckit::text_view name) noexcept {
    auto link=environment;
    for (size_t visited=0;link;++visited) {
      if (visited==constant_limit) {
        fail(problem,errc::resource_limit,0,"constant environment exceeds 22 declarations");
        break;
      }
      const auto binding=input.context.read(unpack_owner(link),command_key);
      if (!binding.present) { blocked=true; break; }
      if (kind(binding.value)!=command::constant) {
        fail(problem,errc::malformed,0,"invalid constant environment");
        break;
      }
      const auto& word=binding.value.words;
      if (ckit::equal(name,spelling(input.context.owner(),link,word[2]))) {
        const auto type=constant_type(word[0]>>16);
        return {true,type,word[8],{word[5],word[4]}};
      }
      link=word[1];
    }
    return {};
  }

  static status leaf(void* opaque,uint16_t action,uint32_t,g::token_range head,
                     uint64_t,uint64_t,uint64_t& value) noexcept {
    auto& e=*static_cast<evaluation*>(opaque);
    value=0;
    if (action>=2) {
      if (size_t(action-2)>=argument_limit||head.end-head.begin>number_tokens) {
        fail(e.problem,errc::resource_limit,0,"argument exceeds 32 tokens");
        return status::native_error;
      }
      e.captured[action-2]=head;
      return status::matched;
    }
    if (!e.run) return status::matched;
    const auto token=tokens::at(&e.input,head.begin);
    const auto offset=e.input.extent(head.begin,head.end).begin;
    if (action==uint16_t(numeric_grammar::numeric_leaf_action::integer)) {
      if (ogi::parse_decimal_u64({token.text.data,token.text.size},value)) return status::matched;
      fail(e.problem,errc::malformed,offset,"expected unsigned decimal integer");
      return status::native_error;
    }
    const auto constant=e.find(token.text);
    if (e.blocked) return status::blocked;
    if (e.problem.code!=errc::none) return status::native_error;
    if (!constant.found||constant.type!=constant_type::number) {
      fail(e.problem,errc::malformed,offset,"numeric expression needs an earlier integer constant");
      return status::native_error;
    }
    value=constant.number;
    return status::matched;
  }
  static status reduce(void* opaque,uint16_t action,uint32_t,g::token_range operation,
                       uint64_t left,uint64_t right,uint64_t& value) noexcept {
    auto& e=*static_cast<evaluation*>(opaque);
    value=0;
    if (!e.run) return status::matched;
    bool valid{};
    switch (numeric_grammar::arithmetic_action(action)) {
      case numeric_grammar::arithmetic_action::add: valid=checked_add(left,right,value); break;
      case numeric_grammar::arithmetic_action::subtract:
        valid=left>=right;if(valid)value=left-right;break;
      case numeric_grammar::arithmetic_action::multiply: valid=checked_mul(left,right,value);break;
    }
    if (valid) return status::matched;
    fail(e.problem,errc::overflow,e.input.extent(operation.begin,operation.end).begin,
         "uint64 arithmetic overflow or underflow");
    return status::native_error;
  }
  g::expression_callbacks callbacks() noexcept {
    g::expression_callbacks out{};
    out.leaf=leaf;out.reduce=reduce;out.user=this;
    out.leaf_action_count=2+argument_limit;out.binary_action_count=3;
    return out;
  }
  bool number(size_t first,size_t end,uint64_t& value) noexcept {
    if (first>=end||end>input.size||end-first>number_tokens) return false;
    auto cursor=first;
    g::binary_budget budget{};
    return g::parse_expression(numeric_grammar::numeric,numeric_grammar::numeric_arithmetic,
      numeric_grammar::numeric_operand_syntax,numeric_grammar::numeric_operand_meanings,
      input.stream(),cursor,end,value,callbacks(),budget,8)==status::matched&&cursor==end;
  }
};

bool recognize_call(tokens& input,const form& rule,ckit::fact_value& value) noexcept {
  const atom opening[]{literal(ckit::literal(rule.keyword)),literal({"(",1})};
  const g::production open_head{1,0,opening,2};
  const g::syntax_description open_syntax{&open_head,1,false};
  g::composition_item items[argument_limit]{};
  uint16_t actions[argument_limit]{};
  for (size_t i=0;i<rule.count;++i) {
    switch (rule.roles[i]) {
      case role::name: items[i]={g::composition_entry::syntax,&name_syntax};break;
      case role::path: items[i]={g::composition_entry::syntax,&path_syntax};break;
      case role::number: items[i]={g::composition_entry::binary};break;
      case role::unpinned: items[i]={g::composition_entry::syntax,&unpinned_syntax};break;
    }
    actions[i]=uint16_t(i+2);
  }
  const g::composition_syntax_description syntax{
    &open_syntax,items,rule.count,rule.count>1?&comma_syntax:nullptr,&close_syntax
  };
  const g::composition_semantic_description meaning{g::no_native,actions,rule.count,g::no_native};
  evaluation e{input};
  size_t cursor{};
  uint64_t unused{};
  g::binary_budget budget{};
  if (g::parse_composition(numbers,syntax,meaning,input.stream(),cursor,input.size,unused,
                           e.callbacks(),budget,8)!=status::matched||cursor!=input.size) return false;
  value.words[0]=uint64_t(rule.kind)|(uint64_t(rule.count)<<8);
  if(rule.thread_limit)value.words[0]|=optimize_thread_limit;
  for (size_t i=0;i<rule.count;++i) value.words[i+1]=pack({e.captured[i].begin,e.captured[i].end});
  return true;
}

bool recognize_constant(tokens& input,ckit::fact_value& value) noexcept {
  static constexpr atom head[]{literal({"const",5}),name_atom,literal({"=",1})};
  static constexpr g::production production{1,0,head,3};
  static constexpr g::syntax_description syntax{&production,1,false};
  g::syntax_matches found{};
  if (input.size<=3||g::match(syntax,input.stream(),0,input.size,found)!=status::matched)
    return false;
  evaluation e{input};
  uint64_t unused{};
  if (!(input.size==4&&tokens::at(&input,3).kind==token_kind::quoted)
      && !e.number(3,input.size,unused)) return false;
  value.words[0]=uint64_t(command::constant);
  value.words[1]=pack({1,2});
  value.words[2]=pack({3,input.size});
  return true;
}

void recognize(ckit::context& context,ckit::delta& output,void*) noexcept {
  tokens input{context};
  if (!input.collect()) { output.fail("command token limit exceeded",context.subject().source); return; }
  ckit::fact_value value{};
  bool recognized=!input.size;
  if (input.size) {
    const auto keyword=tokens::at(&input,0).text;
    if (is(keyword,"const")) recognized=recognize_constant(input,value);
    else if (is(keyword,"help")||is(keyword,"quit")) {
      const auto action=is(keyword,"help")?command::help:command::quit;
      const atom plain[]{literal(keyword)};
      const atom call[]{literal(keyword),literal({"(",1}),close_atom};
      const g::production heads[]{{1,0,plain,1},{2,0,call,3}};
      const g::syntax_description syntax{heads,2,true};
      g::syntax_matches matches{};
      recognized=g::match(syntax,input.stream(),0,input.size,matches)==status::matched;
      value.words[0]=uint64_t(action);
    } else for (const auto& rule:forms) {
      if (is(keyword,rule.keyword)&&recognize_call(input,rule,value)) { recognized=true;break; }
    }
  }
  if (!recognized) { output.fail("invalid public Larch3 command or argument shape",context.subject().source);return; }
  output.narrow(uint64_t{1}<<unsigned(kind(value)));
  if (!output.emit(syntax_key,value,ckit::fact_domain::syntax))
    output.fail("command syntax storage exhausted",context.subject().source);
}

bool path_value(evaluation& e,size_t position,path_anchor& path) noexcept {
  const auto token=tokens::at(&e.input,position);
  const auto offset=e.input.extent(position,position+1).begin;
  if (token.kind==token_kind::quoted) {
    if (!decode_path(token.text,nullptr,e.problem)) {e.problem.offset+=offset;return false;}
    path={pack_owner(e.input.context.subject().handle),e.input.relative(position,position+1)};
    return true;
  }
  const auto constant=e.find(token.text);
  if (constant.found&&constant.type==constant_type::path) { path=constant.path;return true; }
  if (!e.blocked&&e.problem.code==errc::none)
    fail(e.problem,errc::malformed,offset,"path argument needs an earlier path constant or a quoted value");
  return false;
}

plateau_options plateau_arguments(const char* source,const char* out,size_t fields,const uint64_t* numeric,
                                  bool thread_limit) noexcept {
  plateau_options options{.source=source,.out=out};
  if (fields==3||fields==7) {
    if(thread_limit)options.threads=numeric[fields==7?4:0];
    else options.disable_affinity=true;
    --fields;
  }
  if (fields>2) {
    options.spr_seconds=numeric[0];options.seconds=numeric[1];
    options.memory_mib=numeric[2];options.seed=numeric[3];
    if (fields==10) {
      options.explicit_cpu_list=true;
      for(size_t i=0;i<4;++i) options.cpus[i]=unsigned(numeric[i+4]);
    }
  }
  return options;
}

bool resolve_constant(evaluation& e,const ckit::fact_value& syntax,ckit::fact_value& output) noexcept {
  const auto name=unpack(syntax.words[1]).begin;
  const auto declaration=tokens::at(&e.input,name);
  const auto offset=e.input.extent(name,name+1).begin;
  if (declaration.text.size>63)
    return fail(e.problem,errc::malformed,offset,"constant name exceeds 63 bytes");
  size_t constants{};
  for (auto link=e.environment;link;) {
    if (++constants==constant_limit)
      return fail(e.problem,errc::resource_limit,offset,"constant environment exceeds 22 declarations");
    const auto binding=e.input.context.read(unpack_owner(link),command_key);
    if (!binding.present) {e.blocked=true;return false;}
    if (kind(binding.value)!=command::constant)
      return fail(e.problem,errc::malformed,offset,"invalid constant environment");
    if (ckit::equal(declaration.text,spelling(e.input.context.owner(),link,binding.value.words[2])))
      return fail(e.problem,errc::malformed,offset,"constant already declared");
    link=binding.value.words[1];
  }
  output.words[2]=e.input.relative(name,name+1);
  const auto rhs=unpack(syntax.words[2]);
  const auto token=tokens::at(&e.input,rhs.begin);
  path_anchor path{};
  if (rhs.end-rhs.begin==1&&token.kind==token_kind::quoted) {
    if (!path_value(e,rhs.begin,path)) return false;
  } else if (rhs.end-rhs.begin==1&&token.kind==token_kind::identifier) {
    const auto alias=e.find(token.text);
    if (!alias.found) {
      if (e.blocked||e.problem.code!=errc::none) return false;
      return fail(e.problem,errc::malformed,e.input.extent(rhs.begin,rhs.end).begin,"unknown constant");
    }
    if (alias.type==constant_type::number) {output.words[8]=alias.number;return true;}
    path=alias.path;
  } else {
    return e.number(rhs.begin,rhs.end,output.words[8]);
  }
  output.words[0]|=uint64_t(constant_type::path)<<16;
  output.words[4]=path.extent;output.words[5]=path.owner;
  return true;
}

enum class topology_arg_class : uint8_t { quoted_path, const_path, witness, other };

topology_arg_class classify_topology_arg(evaluation& e,uint64_t packed) noexcept {
  const auto range=unpack(packed);
  if (range.end-range.begin!=1) return topology_arg_class::other;
  const auto token=tokens::at(&e.input,range.begin);
  if (token.kind==token_kind::quoted) return topology_arg_class::quoted_path;
  if (token.kind!=token_kind::identifier) return topology_arg_class::other;
  const auto binding=e.find(token.text);
  if (e.blocked||e.problem.code!=errc::none) return topology_arg_class::other;
  if (binding.found)
    return binding.type==constant_type::path ? topology_arg_class::const_path : topology_arg_class::other;
  return topology_arg_class::witness;
}

bool is_path_arg(topology_arg_class kind) noexcept {
  return kind==topology_arg_class::quoted_path || kind==topology_arg_class::const_path;
}

bool matches_topology_form(evaluation& e,const ckit::fact_value& syntax,const form& rule) noexcept {
  // The numeric grammar admits an identifier before its type is known.
  // Resolve the shared-arity forms here, after the constant environment
  // is available. The syntax captures whole arguments for either form.
  if (rule.kind==command::topology_verify && rule.count==5) {
    const auto third=classify_topology_arg(e,syntax.words[3]);
    if (e.blocked||e.problem.code!=errc::none) return false;
    return (rule.roles[1]==role::name)==is_path_arg(third);
  }
  if (rule.kind!=command::topology_certify || (rule.count!=4 && rule.count!=5)) return true;
  const auto second_range=unpack(syntax.words[2]);
  const bool second_identifier=second_range.end-second_range.begin==1 &&
    tokens::at(&e.input,second_range.begin).kind==token_kind::identifier;
  if (rule.count==5) {
    // Check slot 3 before slot 2: a path in slot 3 with an identifier in slot 2
    // uniquely selects topology_certify(SOURCE, WITNESS, PLAN, WORK, BYTES)
    // even when WITNESS shares a name with a path or number constant.
    const auto third=classify_topology_arg(e,syntax.words[3]);
    if (e.blocked||e.problem.code!=errc::none) return false;
    if (second_identifier && is_path_arg(third))
      return rule.roles[1]==role::name && rule.roles[2]==role::path;
    if (rule.roles[2]==role::path) return false;
  }
  const auto second=classify_topology_arg(e,syntax.words[2]);
  if (e.blocked||e.problem.code!=errc::none) return false;
  if (rule.count==4) {
    const auto expected=is_path_arg(second) ? role::path :
      second==topology_arg_class::witness ? role::name : role::number;
    return rule.roles[1]==expected;
  }
  if (is_path_arg(second)) return rule.roles[1]==role::path;
  if (second==topology_arg_class::witness) return rule.roles[1]==role::name;
  return false;
}

bool resolve_call(evaluation& e,const ckit::fact_value& syntax,ckit::fact_value& output) noexcept {
  size_t names{},paths{},values{};
  const bool thread_limit=syntax.words[0]&optimize_thread_limit;
  for (const auto& rule:forms) if (rule.kind==kind(syntax)&&rule.count==count(syntax)&&rule.thread_limit==thread_limit) {
    const bool typed=matches_topology_form(e,syntax,rule);
    if (e.blocked||e.problem.code!=errc::none) return false;
    if (!typed) continue;
    for (size_t i=0;i<rule.count;++i) {
      const auto range=unpack(syntax.words[i+1]);
      switch (rule.roles[i]) {
        case role::name:
          if (tokens::at(&e.input,range.begin).text.size>63)
            return fail(e.problem,errc::malformed,e.input.extent(range.begin,range.end).begin,
                        "object name exceeds 63 bytes");
          output.words[2+names++]=e.input.relative(range.begin,range.end);
          break;
        case role::path: {
          path_anchor anchor{};
          if (!path_value(e,range.begin,anchor)) return false;
          output.words[4+2*paths]=anchor.extent;
          output.words[5+2*paths++]=anchor.owner;
          // Workspace objects and constants occupy separate namespaces. When an
          // identifier bound to a path constant occupies slot 2 of a 4- or
          // 5-argument topology_certify call without a slot-3 plan, retain its
          // object name so dispatch preserves witness semantics if an object
          // with the same name exists in the workspace.
          if (rule.kind==command::topology_certify && i==1 &&
              tokens::at(&e.input,range.begin).kind==token_kind::identifier) {
            if (tokens::at(&e.input,range.begin).text.size>63)
              return fail(e.problem,errc::malformed,e.input.extent(range.begin,range.end).begin,
                          "object name exceeds 63 bytes");
            output.words[2+names++]=e.input.relative(range.begin,range.end);
            output.words[0]|=certify_path_identifier;
          }
          break;
        }
        case role::number:
          if (!e.number(range.begin,range.end,output.words[8+values++])) return false;
          break;
        case role::unpinned: break;
      }
    }
    if (rule.kind==command::optimize) {
      if(rule.count==10)
        for (size_t i=4;i<values;++i) if(output.words[8+i]>__UINT32_MAX__)
          return fail(e.problem,errc::malformed,0,"logical CPU number exceeds uint32");
      const auto options=plateau_arguments("source","out",rule.count,output.words+8,thread_limit);
      if(thread_limit&&!options.threads)
        return fail(e.problem,errc::malformed,0,"thread limit must be positive");
      if (const auto* problem=plateau_options_error(options))
        return fail(e.problem,errc::malformed,0,problem);
    }
    if (rule.kind==command::topology_certify||rule.kind==command::topology_verify)
      for (size_t i=0;i<values;++i) {
        const auto limit=output.words[8+i];
        if (!limit||limit==UINT64_MAX)
          return fail(e.problem,errc::malformed,0,"topology limits must be positive finite integers");
      }
    return true;
  }
  return kind(syntax)==command::empty||kind(syntax)==command::help||kind(syntax)==command::quit;
}

g::native_result resolve_native(ckit::context& context,void* predecessor,uint16_t,
    const ckit::fact_value* inputs,size_t,ckit::fact_value& value,ckit::diagnostic& problem) noexcept {
  tokens input{context};
  if (!input.collect()) return g::native_result::error;
  const auto previous=*static_cast<const ckit::region_handle*>(predecessor);
  const auto environment=kind(inputs[1])==command::constant?pack_owner(previous):inputs[1].words[1];
  value={};value.words[0]=inputs[0].words[0];value.words[1]=environment;
  evaluation e{input,environment,true};
  const bool valid=kind(inputs[0])==command::constant?
    resolve_constant(e,inputs[0],value):resolve_call(e,inputs[0],value);
  if (e.blocked) return g::native_result::blocked;
  if (valid) return g::native_result::ready;
  problem.source=e.problem.offset?ckit::span{size_t(e.problem.offset),size_t(e.problem.offset)}:context.subject().source;
  const ogi::string_view message{e.problem.code!=errc::none?e.problem.message:"invalid typed command argument"};
  (void)ogi::try_build_c_string(problem.message,sizeof(problem.message),&message,1);
  return g::native_result::error;
}

void resolve(ckit::context& context,ckit::delta& output,void*) noexcept {
  static constexpr g::requirement requirements[]{{syntax_key,false},{command_key,true}};
  static constexpr g::clause clauses[]{{nullptr,0,0,g::no_input,{},false,true}};
  static constexpr g::semantic_description semantics{requirements,2,clauses,1,command_key};
  ckit::region_handle previous{};
  for (size_t i=0;i<context.owner().region_count();++i) {
    const auto handle=context.owner().region(i).handle;
    if(handle==context.subject().handle) break;
    previous=handle;
  }
  const g::input_binding inputs[]{{context.subject().handle,true},{previous,bool(previous)}};
  const g::semantic_bindings bindings{inputs,2,{},resolve_native,&previous,1};
  const auto result=g::apply(semantics,bindings,context,output);
  if(result==status::blocked)output.block();
  else if(result!=status::native_error&&result!=status::matched)
    output.fail("command semantic preparation failed",context.subject().source);
}

bool checked_core(ckit::result result,error& err) noexcept {
  return result==ckit::result::ok||fail(err,result==ckit::result::exhausted?
    errc::resource_limit:errc::malformed,0,ckit::result_name(result));
}

bool write_number(ogi::io::byte_sink sink,uint64_t value) noexcept {
  char bytes[20];
  const auto length=ogi::try_format_decimal_u64(bytes,sizeof(bytes),value);
  return length&&sink.write({bytes,*length});
}
bool write_chart(ogi::io::byte_sink output,const char* name,const resident_native_dag_chart_report& r) noexcept {
  const char* outcome{};
  switch(r.outcome) {
    case native_dag_chart_outcome::unavailable:outcome="unavailable";break;
    case native_dag_chart_outcome::exact_score_only:outcome="exact_score_only";break;
    case native_dag_chart_outcome::exact_witness:outcome="exact_witness";break;
    case native_dag_chart_outcome::incomplete_witness:outcome="incomplete_witness";break;
    case native_dag_chart_outcome::incomplete_no_witness:outcome="incomplete_no_witness";break;
    case native_dag_chart_outcome::invalid:outcome="invalid";break;
    case native_dag_chart_outcome::unsupported:outcome="unsupported";break;
  }
  if (!output.write("chart_free ")||!output.write(name)||!output.write(" outcome=")||!output.write(outcome))
    return false;
  if (r.verified) {
    if (!output.write(" total=")||!write_number(output,r.verification.score)
        ||!output.write(" actual_ua=")||!write_number(output,r.verification.ua_score)) return false;
  } else if (r.score_available) {
    if (!output.write(" chart_score=")||!write_number(output,r.chart.best_score)) return false;
  }
  return output.write(" published=")&&write_number(output,r.published)
    &&output.write(" source_verified=")&&write_number(output,r.source_verified)&&output.write("\n");
}

constexpr char help_text[]{
  "load(NAME, PATH); save(NAME, PATH); chart_free(DEST, DAG); load_usher(NAME, MAT, REF);\n"
  "topology_certify(SOURCE [, WITNESS] [, PLAN], WORK, BYTES [, MILLIS]);\n"
  "topology_verify(SOURCE [, WITNESS], RECEIPT, WORK, BYTES [, MILLIS]);\n"
  "optimize(SOURCE, OUT [, SPR_SECONDS, SECONDS, MEMORY_MIB, SEED [, CPU0, CPU1, CPU2, CPU3]]);\n"
  "optimize(SOURCE, OUT [, SPR_SECONDS, SECONDS, MEMORY_MIB, SEED], unpinned);\n"
  "optimize(SOURCE, OUT [, SPR_SECONDS, SECONDS, MEMORY_MIB, SEED], THREADS);\n"
  "const NAME = expression; Earlier path and unsigned integer constants may be used in commands.\n"
  "help; quit;\n"
};
ckit::options parser_options() noexcept {
  ckit::options options{};
  options.budget.source_bytes=source_limit;
  options.budget.rules=2;
  return options;
}
} // namespace

frontend::frontend() noexcept : graph_{parser_options()} {}
bool frontend::begin(error& err) noexcept {
  ready_=false;consumed_=false;
  if (!initialized_) {
    if(!graph_.valid())return fail(err,errc::resource_limit,0,"command graph allocation failed");
    if(!checked_core(graph_.add_rule({1,recognize}),err)||!checked_core(graph_.add_rule({2,resolve}),err))return false;
    initialized_=true;
  }
  return checked_core(graph_.set_source({}),err);
}
bool frontend::append(ogi::string_view bytes,error& err) noexcept {
  ready_=false;
  return !consumed_ ? checked_core(graph_.append({bytes.data(),bytes.size()}),err)
    : fail(err,errc::malformed,0,"start a new submission before appending");
}
submission_status frontend::refine(error& err) noexcept {
  ready_=false;
  if (!checked_core(graph_.run().status,err)) return submission_status::invalid;
  bool incomplete{};
  for(size_t i=0;i<graph_.region_count();++i) {
    const auto r=graph_.region(i);
    if(r.state==ckit::availability::error) {
      diagnostic_=graph_.region_diagnostic(r.handle);
      fail(err,errc::malformed,diagnostic_.source.begin,diagnostic_.message[0]?
        diagnostic_.message:"invalid command");
      return submission_status::invalid;
    }
    if(r.state==ckit::availability::need_input) incomplete=true;
    else if(!graph_.fact(r.handle,command_key).present&&!incomplete) {
      fail(err,errc::malformed,r.source.begin,"unresolved command");
      return submission_status::invalid;
    }
  }
  ready_=!incomplete;
  return ready_?submission_status::ready:submission_status::incomplete;
}
bool frontend::dispatch(workspace& space,ogi::io::byte_sink output,ogi::io::byte_sink diagnostics,
                        dispatch_result& result,error& err) noexcept {
  result={};
  if (!ready_||consumed_) return fail(err,errc::malformed,0,"only a complete unconsumed submission may execute");
  consumed_=true;
  for(size_t i=0;i<graph_.region_count();++i) {
    const auto r=graph_.region(i);
    const auto& value=graph_.fact(r.handle,command_key).value;
    const auto action=kind(value);
    if (action==command::empty||action==command::constant) continue;
    char names[2][64]{};
    char paths[2][4096]{};
    for(size_t n=0;n<2;++n) {
      if (value.words[2+n]) {
        const auto name=spelling(graph_,pack_owner(r.handle),value.words[2+n]);
        const ogi::string_view text{name.data,name.size};
        if(!ogi::try_build_c_string(names[n],sizeof(names[n]),&text,1))
          return fail(err,errc::malformed,r.source.begin,"invalid prepared object name");
      }
      if(value.words[5+2*n]&&!decode_path(spelling(graph_,value.words[5+2*n],value.words[4+2*n]),paths[n],err))
        return false;
    }
    object_handle input{},saved{};
    bool okay{},reported=true;
    switch(action) {
      case command::load:
        okay=space.load(names[0],paths[0],saved,err);
        if(okay)reported=output.write("load ")&&output.write(names[0])&&output.write("\n");
        break;
      case command::load_usher: {
        resident_usher_import_report report{};
        okay=space.load_usher(names[0],paths[0],paths[1],saved,report,err);
        if(okay)reported=output.write("load_usher ")&&output.write(names[0])&&output.write("\n");
        break;
      }
      case command::save: {
        memory_budget writer{64u<<20};
        native_save_metrics report{};
        okay=space.lookup(names[0],input,err)&&space.save_graph(input,paths[0],writer,err,report);
        if(okay)reported=output.write("save ")&&output.write(names[0])&&output.write("\n");
        break;
      }
      case command::chart_free: {
        resident_native_dag_chart_report report{};
        okay=space.lookup(names[1],input,err)&&space.chart_free(names[0],input,saved,report,err);
        reported=write_chart(output,names[0],report);
        break;
      }
      case command::topology_certify: {
        const auto* limits=value.words+8;
        const bool path_identifier=(value.words[0]&certify_path_identifier)!=0;
        const char* witness_name=names[1][0]?names[1]:nullptr;
        const char* plan_path=paths[0][0]?paths[0]:nullptr;
        object_handle witness{};
        if (path_identifier) {
          error probe{};
          if (space.lookup(names[1],witness,probe)||probe.code==errc::unsupported) {
            plan_path=nullptr;
          } else {
            witness={};
            witness_name=nullptr;
          }
        }
        const auto millis=count(value)==(3u+(witness_name!=nullptr)+(plan_path!=nullptr)+1u)?limits[2]:0;
        memory_budget memory{limits[1]};
        topology_bound_meter meter{limits[0]};
        topology_certify_certificate certificate{memory};
        topology_certify_combined combined{memory};
        certificate.combined=&combined;
        topology_certify_report report{};
        report.bracket.work_limit=meter.limit;
        report.bracket.bytes_limit=memory.limit();
        report.millis_limit=millis;
        okay=space.lookup(names[0],input,err)&&(!witness_name||space.lookup(witness_name,witness,err))&&
             space.topology_certify(input,witness,plan_path,millis,memory,meter,certificate,report,err);
        reported=write_topology_certify_response(output,names[0],witness_name,report,certificate,okay,err);
        break;
      }
      case command::topology_verify: {
        const auto* limits=value.words+8;
        const bool with_witness=names[1][0];
        const auto millis=count(value)==(with_witness?6u:5u)?limits[2]:0;
        memory_budget memory{limits[1]};
        topology_bound_meter meter{limits[0]};
        topology_receipt_verification report{};
        object_handle witness{};
        okay=space.lookup(names[0],input,err)&&(!with_witness||space.lookup(names[1],witness,err))&&
             space.topology_verify(input,witness,names[0],paths[0],millis,memory,meter,report,err);
        reported=write_topology_verify_response(output,names[0],report,okay,err);
        break;
      }
      case command::optimize: {
        const auto exit=optimize_plateau(plateau_arguments(paths[0],paths[1],count(value),value.words+8,
                                                         value.words[0]&optimize_thread_limit),
                                         output,diagnostics);
        okay=exit==0||exit==3;
        if(!okay) fail(err,errc::io,r.source.begin,"optimization failed");
        break;
      }
      case command::help: okay=true;reported=output.write(help_text);break;
      case command::quit: okay=true;result.quit=true;break;
      default:return fail(err,errc::malformed,r.source.begin,"invalid prepared command");
    }
    if(okay)++result.committed;
    if(!reported||!output.flush())return fail(err,errc::io,r.source.begin,"command output failed");
    if(!okay)return false;
    if(result.quit)break;
  }
  return true;
}

bool report_failure(ogi::io::byte_sink sink,uint64_t committed,const error& problem) noexcept {
  const auto* message=problem.message&&*problem.message?problem.message:"command failed";
  return sink.write("larch3: stopped after committed_commands=")&&write_number(sink,committed)
    &&sink.write("; ")&&sink.write(message)&&sink.write(" (offset ")
    &&write_number(sink,problem.offset)&&sink.write(")\n")&&sink.flush();
}
} // namespace matsen::larch3::public_cli
