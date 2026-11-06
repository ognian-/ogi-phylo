// Compile the real private session writer in a separate translation unit.
#define main proof_retained_session_tool_main
#include "../tools/anchored_retained_session.cpp"
#undef main

extern "C" void proof_map_arm(const char*,unsigned);
extern "C" void proof_map_disarm();
extern "C" uint64_t proof_map_metric(unsigned);

namespace {
int session_probe_failures{};
void session_probe_check(bool value,int line){
  if(!value){fprintf(stderr,"retained session map adapter:%d\n",line);++session_probe_failures;}
}
#define SESSION_CHECK(value) ::session_probe_check(bool(value),__LINE__)
bool session_probe_path(char* path,size_t capacity,const char* directory,const char* leaf){
  const auto n=snprintf(path,capacity,"%s/session-%s.map",directory,leaf);
  return n>0&&size_t(n)<capacity;
}
bool session_probe_contents(const char* path,const uint8_t* expected,size_t count,bool pattern=false){
  const int descriptor=open(path,O_RDONLY|O_CLOEXEC);if(descriptor<0)return false;
  uint8_t bytes[4096]{};size_t total{};bool valid=true;
  for(;;){const auto got=read(descriptor,bytes,sizeof bytes);
    if(got<0&&errno==EINTR)continue;if(got<0){valid=false;break;}if(!got)break;
    for(ssize_t i=0;i<got;++i){const auto at=total+size_t(i);
      const auto wanted=pattern?uint8_t(at*37u+11u):at<count?expected[at]:uint8_t{};
      if(at>=count||bytes[i]!=wanted)valid=false;
    }
    total+=size_t(got);
  }
  return !close(descriptor)&&valid&&total==count;
}
void session_probe_retired(const memory_budget& memory){
  SESSION_CHECK(!memory.current()&&!memory.scratch_current()&&memory.limit()==65552);
  SESSION_CHECK(memory.peak()==65552&&memory.scratch_peak()==65552&&
    memory.allocation_count()==1&&!memory.tracked_copy_bytes());
}
bool session_probe_source(graph& source,const load_options& options,error& err){
  if(!source.initialize({.nodes=4,.edges=3,.strings=3,.samples=2},options,err))return false;
  source.strings[0]='A';source.strings[1]='x';source.strings[2]='y';
  source.reference_sequence={0,1};source.samples[0]={1,1};source.samples[1]={2,1};
  for(uint64_t i=0;i<4;++i)source.nodes[i].source_id=i%2?-17:991;
  for(uint64_t i=0;i<2;++i){auto& node=source.nodes[i+2];
    node.compat_sample_present=true;node.compat_sample=source.samples[i];
    node.samples_begin=i;node.sample_count=1;
  }
  source.edges[0]={.source_id=-99,.parent=0,.child=1,.clade=0};
  source.edges[1]={.source_id=711,.parent=1,.child=2,.clade=0};
  source.edges[2]={.source_id=-99,.parent=1,.child=3,.clade=1};
  return finalize_graph(source,options,err);
}
void session_probe_wire(const char* directory){
  char path[1024]{};SESSION_CHECK(session_probe_path(path,sizeof path,directory,"wire"));
  memory_budget graphs{2u<<20};graph source{};error err{};
  const load_options options{.memory=&graphs};
  const bool emitted=session_probe_source(source,options,err);SESSION_CHECK(emitted);
  if(!emitted)return;
  anchored_source atlas{};anchor_handle anchor{};
  const bool initialized=atlas.initialize(source,0x8877665544332211ULL,options,err);
  SESSION_CHECK(initialized);if(!initialized)return;
  const bool prepared=atlas.prepare_anchor(1,anchor,err);SESSION_CHECK(prepared);if(!prepared)return;
  SESSION_CHECK(anchor.source_node()==1&&anchor.source_parent()==0&&anchor.source_edge()==0&&
    anchor.preorder_begin()==1&&anchor.preorder_end()==4);
  SESSION_CHECK(atlas.preorder_node(1)==1&&atlas.preorder_node(2)==2&&atlas.preorder_node(3)==3);
  memory_budget memory{65552};proof_map_arm(path,0);
  SESSION_CHECK(save_map(atlas,anchor,0xfedcba9876543210ULL,path,memory,err));
  SESSION_CHECK(err.code==errc::none&&proof_map_metric(0)==1&&proof_map_metric(2)==1&&
    proof_map_metric(3)==1&&proof_map_metric(4)==1&&proof_map_metric(5)==152);
  proof_map_disarm();session_probe_retired(memory);
  // Literal LE64 fields: id,generation,source counts,cut,parent,edge,interval,
  // output counts; then parent/preorder nodes and their incoming edge ordinals.
  // Archival source_id values above deliberately differ from runtime ordinals.
  const uint8_t expected[]{
    'O','G','I','A','M','A','P','1',
    0x10,0x32,0x54,0x76,0x98,0xba,0xdc,0xfe,
    0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,
    4,0,0,0,0,0,0,0, 3,0,0,0,0,0,0,0,
    1,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0, 1,0,0,0,0,0,0,0,
    4,0,0,0,0,0,0,0, 4,0,0,0,0,0,0,0,
    3,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    1,0,0,0,0,0,0,0, 2,0,0,0,0,0,0,0,
    3,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,
    1,0,0,0,0,0,0,0, 2,0,0,0,0,0,0,0,
  };
  static_assert(sizeof expected==152);
  SESSION_CHECK(session_probe_contents(path,expected,sizeof expected)&&!unlink(path));
}
int session_probe_run(const char* directory){
  session_probe_wire(directory);char path[1024]{};
  SESSION_CHECK(session_probe_path(path,sizeof path,directory,"budget"));
  memory_budget denied{65551};error denied_error{};proof_map_arm(path,0);
  {map_writer out{denied,denied_error};SESSION_CHECK(!out.open(path));}
  SESSION_CHECK(denied_error.code==errc::resource_limit&&!denied.current()&&!denied.peak()&&
    !denied.scratch_current()&&!denied.scratch_peak()&&!denied.allocation_count()&&!denied.tracked_copy_bytes());
  SESSION_CHECK(!proof_map_metric(0)&&!proof_map_metric(2)&&!proof_map_metric(3));proof_map_disarm();
  SESSION_CHECK(access(path,F_OK)<0&&errno==ENOENT);
  memory_budget exact{65552};error exact_error{};proof_map_arm(path,0);
  {map_writer out{exact,exact_error};SESSION_CHECK(out.open(path));
    SESSION_CHECK(exact.current()==65552&&exact.scratch_current()==65552&&
      proof_map_metric(0)==1&&proof_map_metric(4)==1);
    const auto descriptor=int(proof_map_metric(1));
    SESSION_CHECK(descriptor>=0&&(fcntl(descriptor,F_GETFD)&FD_CLOEXEC));
    SESSION_CHECK(out.byte('a')&&out.flush()&&!proof_map_metric(3));
    SESSION_CHECK(fcntl(descriptor,F_GETFD)>=0&&out.finish()&&proof_map_metric(2)==1&&proof_map_metric(3)==1);
    SESSION_CHECK(fcntl(descriptor,F_GETFD)<0&&errno==EBADF);
  }
  SESSION_CHECK(proof_map_metric(3)==1);proof_map_disarm();session_probe_retired(exact);
  const uint8_t a[]{'a'};SESSION_CHECK(session_probe_contents(path,a,sizeof a)&&!unlink(path));
  SESSION_CHECK(session_probe_path(path,sizeof path,directory,"exclusive"));
  {const int descriptor=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    SESSION_CHECK(descriptor>=0);if(descriptor>=0)SESSION_CHECK(write(descriptor,"abc",3)==3&&!close(descriptor));}
  memory_budget existing{65552};error existing_error{};proof_map_arm(path,0);
  {map_writer out{existing,existing_error};SESSION_CHECK(!out.open(path));
    SESSION_CHECK(existing.current()==65552&&proof_map_metric(0)==1&&proof_map_metric(4)==1&&!proof_map_metric(3));}
  SESSION_CHECK(existing_error.code==errc::io&&!existing_error.offset&&
    !strcmp(existing_error.message,"cannot exclusively create retained anchor map"));
  proof_map_disarm();session_probe_retired(existing);const uint8_t abc[]{'a','b','c'};
  SESSION_CHECK(session_probe_contents(path,abc,sizeof abc)&&!unlink(path));
  SESSION_CHECK(session_probe_path(path,sizeof path,directory,"boundary"));
  memory_budget boundary{65552};error boundary_error{};proof_map_arm(path,0);
  {map_writer out{boundary,boundary_error};SESSION_CHECK(out.open(path));bool accepted=true;
    for(size_t i=0;i<65545;++i)if(!out.byte(uint8_t(i*37u+11u))){accepted=false;break;}
    SESSION_CHECK(accepted&&out.flush()&&out.flush()&&out.finish()&&
      proof_map_metric(2)==2&&proof_map_metric(5)==65545&&proof_map_metric(3)==1);
  }
  proof_map_disarm();session_probe_retired(boundary);
  SESSION_CHECK(session_probe_contents(path,nullptr,65545,true)&&!unlink(path));
  SESSION_CHECK(session_probe_path(path,sizeof path,directory,"short"));
  memory_budget short_memory{65552};error short_error{};proof_map_arm(path,1);
  {map_writer out{short_memory,short_error};SESSION_CHECK(out.open(path));
    for(unsigned i=0;i<6;++i)SESSION_CHECK(out.byte(uint8_t('a'+i)));
    SESSION_CHECK(out.finish()&&short_error.code==errc::none&&
      proof_map_metric(2)==3&&proof_map_metric(5)==6&&proof_map_metric(3)==1);
  }
  proof_map_disarm();session_probe_retired(short_memory);const uint8_t abcdef[]{'a','b','c','d','e','f'};
  SESSION_CHECK(session_probe_contents(path,abcdef,sizeof abcdef)&&!unlink(path));
  // Existing production aborts on error. Private retries exercise the mature
  // sink's additional sticky contract; the former local helper was nonsticky.
  SESSION_CHECK(session_probe_path(path,sizeof path,directory,"partial"));
  memory_budget partial{65552};error partial_error{};proof_map_arm(path,2);
  {map_writer out{partial,partial_error};SESSION_CHECK(out.open(path));
    for(unsigned i=0;i<6;++i)SESSION_CHECK(out.byte(uint8_t('a'+i)));
    SESSION_CHECK(!out.flush()&&proof_map_metric(2)==2&&proof_map_metric(5)==3);
    SESSION_CHECK(partial_error.code==errc::io&&!partial_error.offset&&
      !strcmp(partial_error.message,"retained anchor map write failed"));
    SESSION_CHECK(!out.byte('g')&&!out.flush()&&proof_map_metric(2)==2&&!proof_map_metric(3));
    SESSION_CHECK(!out.finish()&&proof_map_metric(2)==2&&proof_map_metric(3)==1);
  }
  SESSION_CHECK(proof_map_metric(3)==1);proof_map_disarm();session_probe_retired(partial);
  SESSION_CHECK(session_probe_contents(path,abc,sizeof abc)&&!unlink(path));
  SESSION_CHECK(session_probe_path(path,sizeof path,directory,"zero"));
  memory_budget zero{65552};error zero_error{};proof_map_arm(path,4);
  {map_writer out{zero,zero_error};SESSION_CHECK(out.open(path)&&out.byte('a')&&!out.flush());
    SESSION_CHECK(zero_error.code==errc::io&&!zero_error.offset&&
      !strcmp(zero_error.message,"retained anchor map write failed"));
    SESSION_CHECK(!out.byte('b')&&!out.flush()&&
      proof_map_metric(2)==1&&!proof_map_metric(5)&&!proof_map_metric(3));
    SESSION_CHECK(!out.finish()&&proof_map_metric(2)==1&&!proof_map_metric(5)&&proof_map_metric(3)==1);
  }
  SESSION_CHECK(proof_map_metric(3)==1);proof_map_disarm();session_probe_retired(zero);
  SESSION_CHECK(session_probe_contents(path,nullptr,0)&&!unlink(path));
  SESSION_CHECK(session_probe_path(path,sizeof path,directory,"close"));
  memory_budget closed{65552};error close_error{};proof_map_arm(path,3);
  {map_writer out{closed,close_error};SESSION_CHECK(out.open(path));const auto descriptor=int(proof_map_metric(1));
    SESSION_CHECK(out.byte('a')&&!out.finish());
    SESSION_CHECK(close_error.code==errc::io&&!close_error.offset&&
      !strcmp(close_error.message,"retained anchor map close failed"));
    SESSION_CHECK(proof_map_metric(2)==1&&proof_map_metric(3)==1&&fcntl(descriptor,F_GETFD)<0&&errno==EBADF);
  }
  SESSION_CHECK(proof_map_metric(3)==1);proof_map_disarm();session_probe_retired(closed);
  SESSION_CHECK(session_probe_contents(path,a,sizeof a)&&!unlink(path));
  SESSION_CHECK(session_probe_path(path,sizeof path,directory,"unflushed"));
  memory_budget staged{65552};error staged_error{};proof_map_arm(path,0);
  {map_writer out{staged,staged_error};SESSION_CHECK(out.open(path)&&out.byte('a')&&!proof_map_metric(2));}
  SESSION_CHECK(proof_map_metric(3)==1&&!proof_map_metric(2));proof_map_disarm();session_probe_retired(staged);
  SESSION_CHECK(session_probe_contents(path,nullptr,0)&&!unlink(path));
  return session_probe_failures;
}
#undef SESSION_CHECK
} // namespace

int proof_retained_session_adapter_tests(const char* directory){return session_probe_run(directory);}
