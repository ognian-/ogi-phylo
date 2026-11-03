// Independent literals for the private helper contract; no tool source import.
#include "../tools/anchored_retained_paths.hpp"
#include <stdio.h>

using namespace ogi_phylo;
using namespace ogi_phylo::anchored_retained_path_detail;
namespace {
int failures{};uint64_t successful_calls{},rejected_calls{};
void check(bool value,int line){if(!value){fprintf(stderr,"retained path assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
constexpr uint64_t maximum=__UINT64_MAX__;
struct literal {const char* prefix;uint64_t id;const char* suffix;uint64_t wave;const char* expected;bool global;};
constexpr literal cases[]{
  {"proof",0,"anchor.map",maximum,"proof.0.anchor.map",false},
  {"proof",9,"boundary.tsv",maximum,"proof.9.boundary.tsv",false},
  {"proof",10,"initial.pb",0,"proof.wave-0.10.initial.pb",false},
  {"proof",0,"working.pb",9,"proof.wave-9.0.working.pb",false},
  {"proof",9,"fitch.pb",10,"proof.wave-10.9.fitch.pb",false},
  {"p",maximum,"trials.tsv",maximum,"p.18446744073709551615.trials.tsv",false},
  {"p",maximum,"fitch.pb",maximum-1,"p.wave-18446744073709551614.18446744073709551615.fitch.pb",false},
  {"proof",0,"waves.tsv",maximum,"proof.waves.tsv",true},
  {"proof",0,"merged.pb",maximum,"proof.merged.pb",true},
  {"",0,"",maximum,".0.",false},
  {"",0,"",0,".wave-0.0.",false},
  {"",0,"",maximum,".",true},
  {"a% b\x80",10,"s%\xff",10,"a% b\x80.wave-10.10.s%\xff",false},
  {"a% b\x80",0,"s%\xff",maximum,"a% b\x80.s%\xff",true},
  {"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-long-prefix",10,"initial.pb",0,
   "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-long-prefix.wave-0.10.initial.pb",false},
};
void exact(const buffer<char>& out,const char* expected,size_t planned){
  const auto bytes=strlen(expected)+1;
  CHECK(out.size()==planned&&bytes<=out.size());
  if(bytes<=out.size())CHECK(!memcmp(out.data(),expected,bytes));
}
void reuse(){
  memory_budget memory{4096};error e{};
  {buffer<char> out{memory,true};
    for(const auto& v:cases){
      const auto old_size=out.size(),capacity=out.capacity(),allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes();
      const auto live=memory.current(),scratch=memory.scratch_current();
      const auto planned=strlen(v.prefix)+strlen(v.suffix)+(v.global?2:80);
      const bool good=v.global?global_path(out,v.prefix,v.suffix,e):path(out,v.prefix,v.id,v.suffix,e,v.wave);
      CHECK(good);if(!good)continue;++successful_calls;exact(out,v.expected,planned);
      if(planned<=capacity){CHECK(out.capacity()==capacity&&memory.current()==live&&memory.scratch_current()==scratch);
        CHECK(memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies);}
      else {CHECK(out.capacity()==planned&&memory.allocation_count()==allocations+1);
        CHECK(memory.tracked_copy_bytes()==copies+old_size);}
    }
    // The omitted default argument is independently exercised, not just MAX passed explicitly.
    const auto allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes(),live=memory.current();
    CHECK(path(out,"default",10,"fitch.pb",e));++successful_calls;
    exact(out,"default.10.fitch.pb",7+8+80);
    CHECK(memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies&&memory.current()==live);
  }
  CHECK(!memory.current()&&!memory.scratch_current());
}
void resize_failures(){
  error e{};
  {memory_budget tiny{1};{buffer<char> out{tiny,true};
      CHECK(!path(out,"p",maximum,"initial.pb",e,maximum-1));++rejected_calls;
      CHECK(e.code==errc::resource_limit&&!e.offset&&!strcmp(e.message,"owned-memory budget exceeded"));
      CHECK(!out.size()&&!out.capacity()&&!out.data());}
    CHECK(!tiny.current()&&!tiny.scratch_current());}
  {memory_budget memory{128};{buffer<char> out{memory,true};
      CHECK(global_path(out,"a","b",e));++successful_calls;exact(out,"a.b",4);
      char saved[4]{};memcpy(saved,out.data(),4);const auto live=memory.current(),scratch=memory.scratch_current();
      const auto allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes();
      CHECK(!path(out,"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-long-prefix",10,"initial.pb",e,0));++rejected_calls;
      CHECK(e.code==errc::resource_limit&&!e.offset&&!strcmp(e.message,"owned-memory budget exceeded"));
      CHECK(out.size()==4&&out.capacity()==4&&!memcmp(out.data(),saved,4));
      CHECK(memory.current()==live&&memory.scratch_current()==scratch&&memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies);
      // These are specifically resize-allocation failures. No whole-helper rollback is claimed.
    }CHECK(!memory.current()&&!memory.scratch_current());}
}
}
int main(){reuse();resize_failures();CHECK(successful_calls==17&&rejected_calls==2);
  if(!failures)printf("retained path literals: success=%llu resize_rejections=%llu; exact names/NUL/+80/+2, reuse/growth ledgers and cleanup PASS\n",
    (unsigned long long)successful_calls,(unsigned long long)rejected_calls);
  return failures?1:0;
}
