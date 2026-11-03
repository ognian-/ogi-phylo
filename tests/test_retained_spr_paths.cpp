// Independent complete literals; new producer implementation is not an oracle.
#include "../tools/retained_spr_paths.hpp"
#include <stdio.h>
using namespace ogi_phylo;
using namespace ogi_phylo::retained_spr_path_detail;
namespace {
int failures{};uint64_t successes{},rejections{};
void check(bool value,int line){if(!value){fprintf(stderr,"retained SPR path assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
constexpr uint64_t maximum=__UINT64_MAX__;
constexpr const char* diagnostics[]{"retained SPR export path overflow","anchored retained export path overflow"};
struct literal{const char* prefix;uint64_t id;const char* suffix;const char* expected;bool global;unsigned diagnostic;};
constexpr literal cases[]{
  {"proof",0,"working.pb","proof.0.working.pb",false,0},
  {"proof",9,"fitch.pb","proof.9.fitch.pb",false,0},
  {"proof",10,"initial.pb","proof.10.initial.pb",false,1},
  {"p",maximum,"working.pb","p.18446744073709551615.working.pb",false,0},
  {"p",maximum,"anchor.map","p.18446744073709551615.anchor.map",false,1},
  {"proof",0,"boundary.tsv","proof.0.boundary.tsv",false,1},
  {"proof",0,"merged.pb","proof.merged.pb",true,0},
  {"proof",0,"trials.tsv","proof.trials.tsv",true,0},
  {"anchor",0,"merged.pb","anchor.merged.pb",true,1},
  {"anchor",0,"trials.tsv","anchor.trials.tsv",true,1},
  {"",0,"",".0.",false,0},
  {"",0,"",".",true,1},
  {"a% b\x80",10,"s%\xff","a% b\x80.10.s%\xff",false,1},
  {"a% b\x80",0,"s%\xff","a% b\x80.s%\xff",true,0},
  {"p",9,"","p.9.",false,1},
  {"",maximum,"fitch.pb",".18446744073709551615.fitch.pb",false,0},
  {"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-long-prefix",0,"initial.pb",
   "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-long-prefix.0.initial.pb",false,1},
};
void exact(const buffer<char>& out,const char* expected,size_t planned){
  const auto bytes=strlen(expected)+1;CHECK(out.size()==planned&&bytes<=out.size());
  if(bytes<=out.size())CHECK(!memcmp(out.data(),expected,bytes));
}
void literals(){
  memory_budget memory{4096};error e{};
  {buffer<char> out{memory,true};for(const auto& v:cases){
      const auto old_size=out.size(),capacity=out.capacity(),allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes();
      const auto live=memory.current(),scratch=memory.scratch_current(),planned=strlen(v.prefix)+strlen(v.suffix)+(v.global?2:32);
      const bool good=v.global?global_path(out,v.prefix,v.suffix,e,diagnostics[v.diagnostic]):numbered_path(out,v.prefix,v.id,v.suffix,e,diagnostics[v.diagnostic]);
      CHECK(good);if(!good)continue;++successes;exact(out,v.expected,planned);
      if(planned<=capacity){CHECK(out.capacity()==capacity&&memory.current()==live&&memory.scratch_current()==scratch);
        CHECK(memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies);}
      else{CHECK(out.capacity()==planned&&memory.allocation_count()==allocations+1&&memory.tracked_copy_bytes()==copies+old_size);}
    }}CHECK(!memory.current()&&!memory.scratch_current());
}
void budgets(){
  error e{};
  {memory_budget tiny{1};{buffer<char> out{tiny,true};
      CHECK(!numbered_path(out,"p",maximum,"working.pb",e,diagnostics[0]));++rejections;
      CHECK(e.code==errc::resource_limit&&!e.offset&&!strcmp(e.message,"owned-memory budget exceeded"));
      CHECK(!out.size()&&!out.capacity()&&!out.data());}
    CHECK(!tiny.current()&&!tiny.scratch_current());}
  {memory_budget memory{128};{buffer<char> out{memory,true};
      CHECK(global_path(out,"a","b",e,diagnostics[1]));++successes;exact(out,"a.b",4);
      char before[4]{};memcpy(before,out.data(),4);const auto live=memory.current(),scratch=memory.scratch_current();
      const auto allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes();
      CHECK(!numbered_path(out,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-long-prefix",10,"initial.pb",e,diagnostics[1]));++rejections;
      CHECK(e.code==errc::resource_limit&&!e.offset&&!strcmp(e.message,"owned-memory budget exceeded"));
      CHECK(out.size()==4&&out.capacity()==4&&!memcmp(out.data(),before,4));
      CHECK(memory.current()==live&&memory.scratch_current()==scratch&&memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies);
      // Specific resize failures; whole-helper rollback and unsafe overflow probes are not asserted.
    }CHECK(!memory.current()&&!memory.scratch_current());}
}
}
int main(){literals();budgets();CHECK(successes==18&&rejections==2);
  if(!failures)printf("retained SPR paths: literals=17 successful_calls=%llu resize_rejections=%llu; exact names/NUL/+32/+2 and held reuse/growth/cleanup PASS\n",
    (unsigned long long)successes,(unsigned long long)rejections);
  return failures?1:0;
}
