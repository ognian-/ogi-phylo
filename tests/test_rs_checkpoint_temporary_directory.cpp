// Independent C319 public workspace original; old literal scientific fixtures.
#include "rs_part_bank_fixture.hpp"
#include "rs_sampled_search_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using namespace ogi_phylo;
namespace l=ogi_phylo::larch3;
namespace bank_fixture=rs_part_bank_test;
namespace sampled_fixture=rs_sampled_search_test;
namespace sample=rs_sampled_round_test;
namespace continuation=rs_part_bank_continuation_test;
constexpr uint64_t mib=uint64_t{1}<<20;
enum class fault {none,create,open,inspect,close,remove,foreign_entry,replace_directory,symlink_directory,replace_payload};
struct observation {
  bool active{},mutated{};fault mode{};int fd{-1};unsigned creates{},opens{},inspects{},closes{},identities{},removes{},child_stats{},child_unlinks{};
  char path[1024]{},held[1100]{};
};
observation seen;
const char* phase="setup";
unsigned successful_saves{},failed_saves{},fresh_restores{},groups{};
#define REQUIRE(x) do {if(!(x)){fprintf(stderr,"checkpoint_directory:%d %s phase=%s errno=%d scratch=%s\n",__LINE__,#x,phase,errno,seen.path);abort();}}while(false)
void reset(fault value=fault::none){seen={};seen.fd=-1;seen.mode=value;}
bool exists(const char* p){struct stat s{};return lstat(p,&s)==0;}
void write_foreign(const char* path,const char* contents){const int fd=open(path,O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);REQUIRE(fd>=0);const auto n=strlen(contents);REQUIRE(write(fd,contents,n)==ssize_t(n)&&close(fd)==0);}
void same_text_file(const char* path,const char* contents){FILE* f=fopen(path,"rb");REQUIRE(f);char bytes[128]{};const auto n=fread(bytes,1,sizeof bytes,f);REQUIRE(!ferror(f)&&!fclose(f)&&n==strlen(contents)&&!memcmp(bytes,contents,n));}
}
extern "C" char* __real_mkdtemp(char*) noexcept;
extern "C" int __real_open(const char*,int,...) noexcept;
extern "C" int __real_fstat(int,struct stat*) noexcept;
extern "C" int __real_lstat(const char*,struct stat*) noexcept;
extern "C" int __real_close(int) noexcept;
extern "C" int __real_rmdir(const char*) noexcept;
extern "C" int __real_fstatat(int,const char*,struct stat*,int) noexcept;
extern "C" int __real_unlinkat(int,const char*,int) noexcept;
extern "C" char* __wrap_mkdtemp(char* path) noexcept {
  if(!seen.active)return __real_mkdtemp(path);++seen.creates;REQUIRE(!seen.path[0]);REQUIRE(strlen(path)<sizeof seen.path);strcpy(seen.path,path);
  if(seen.mode==fault::create){errno=EACCES;return nullptr;}char* result=__real_mkdtemp(path);if(result)strcpy(seen.path,path);return result;
}
extern "C" int __wrap_open(const char* path,int flags,...) noexcept {
  mode_t mode{};if(flags&O_CREAT){va_list args;va_start(args,flags);mode=mode_t(va_arg(args,int));va_end(args);}
  const bool scratch=seen.active&&seen.path[0]&&!strcmp(path,seen.path)&&(flags&O_DIRECTORY);
  if(scratch){++seen.opens;REQUIRE((flags&O_CLOEXEC)&&(flags&O_NOFOLLOW));if(seen.mode==fault::open){errno=EACCES;return -1;}}
  const int result=__real_open(path,flags,mode);if(scratch)seen.fd=result;return result;
}
extern "C" int __wrap_fstat(int fd,struct stat* out) noexcept {
  if(seen.active&&fd==seen.fd&&fd>=0){++seen.inspects;if(seen.mode==fault::inspect){errno=EIO;return -1;}}return __real_fstat(fd,out);
}
extern "C" int __wrap_lstat(const char* path,struct stat* out) noexcept {
  if(seen.active&&seen.path[0]&&!strcmp(path,seen.path))++seen.identities;return __real_lstat(path,out);
}
extern "C" int __wrap_close(int fd) noexcept {
  if(seen.active&&fd==seen.fd&&fd>=0){seen.fd=-1;++seen.closes;const int result=__real_close(fd);if(seen.mode==fault::close){errno=EINTR;return -1;}return result;}return __real_close(fd);
}
extern "C" int __wrap_rmdir(const char* path) noexcept {
  if(seen.active&&seen.path[0]&&!strcmp(path,seen.path)){++seen.removes;if(seen.mode==fault::remove){errno=EACCES;return -1;}}return __real_rmdir(path);
}
extern "C" int __wrap_fstatat(int fd,const char* name,struct stat* out,int flags) noexcept {
  if(seen.active&&fd==seen.fd&&fd>=0&&!strcmp(name,"source.pb")){
    ++seen.child_stats;REQUIRE(flags==AT_SYMLINK_NOFOLLOW);
    if(seen.mode==fault::replace_payload&&!seen.mutated&&seen.child_stats==2){
      seen.mutated=true;REQUIRE(renameat(fd,name,fd,"source.pb.original")==0);const int foreign=openat(fd,name,O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);REQUIRE(foreign>=0);constexpr char text[]="foreign payload preserved";REQUIRE(write(foreign,text,sizeof text-1)==sizeof text-1&&close(foreign)==0);
    }
  }
  return __real_fstatat(fd,name,out,flags);
}
extern "C" int __wrap_unlinkat(int fd,const char* name,int flags) noexcept {
  if(seen.active&&fd==seen.fd&&fd>=0&&!strcmp(name,"source.pb")){
    ++seen.child_unlinks;REQUIRE(flags==0);
    if(!seen.mutated&&(seen.mode==fault::replace_directory||seen.mode==fault::symlink_directory)){
      seen.mutated=true;REQUIRE(snprintf(seen.held,sizeof seen.held,"%s.held",seen.path)>0&&rename(seen.path,seen.held)==0);
      if(seen.mode==fault::replace_directory){REQUIRE(mkdir(seen.path,0700)==0);char foreign[1200]{};REQUIRE(snprintf(foreign,sizeof foreign,"%s/source.pb",seen.path)>0);write_foreign(foreign,"foreign replacement preserved");}
      else REQUIRE(symlink(seen.held,seen.path)==0);
    }
    if(!seen.mutated&&seen.mode==fault::foreign_entry){seen.mutated=true;char foreign[1200]{};REQUIRE(snprintf(foreign,sizeof foreign,"%s/foreign.entry",seen.path)>0);write_foreign(foreign,"foreign child preserved");}
  }
  return __real_unlinkat(fd,name,flags);
}

namespace {
struct fixture_file_bytes {
  uint8_t* data{};size_t count{};
  explicit fixture_file_bytes(const char* path){FILE* f=fopen(path,"rb");REQUIRE(f&&!fseek(f,0,SEEK_END));const long n=ftell(f);REQUIRE(n>0&&n<1024*1024&&!fseek(f,0,SEEK_SET));count=size_t(n);data=static_cast<uint8_t*>(malloc(count));REQUIRE(data&&fread(data,1,count,f)==count&&!fclose(f));}
  ~fixture_file_bytes(){free(data);}fixture_file_bytes(const fixture_file_bytes&)=delete;fixture_file_bytes& operator=(const fixture_file_bytes&)=delete;
};
void same_bytes(const fixture_file_bytes& expected,const char* path){fixture_file_bytes actual{path};REQUIRE(actual.count==expected.count&&!memcmp(actual.data,expected.data,expected.count));}
void filename(char (&out)[1024],const char* directory,const char* leaf){REQUIRE(snprintf(out,sizeof out,"%s/%s",directory,leaf)>0);}
unsigned files(const char* directory){DIR* d=opendir(directory);REQUIRE(d);unsigned n{};while(auto* e=readdir(d))if(strcmp(e->d_name,".")&&strcmp(e->d_name,".."))++n;REQUIRE(!closedir(d));return n;}
void same_snapshot(l::workspace_snapshot const& a,l::workspace_snapshot const& b){REQUIRE(a.fold_count==b.fold_count&&a.graph_count==b.graph_count&&a.has_part_bank==b.has_part_bank&&a.private_owned_bytes==b.private_owned_bytes&&a.private_reserved_bytes==b.private_reserved_bytes);}
template<class Report>void no_private(Report const& r){REQUIRE(!r.writer.current_bytes&&!r.reload_graph.current_bytes&&!r.reload_fold.current_bytes&&!r.query.current_bytes);}
void clean_intentional_scratch(){
  seen.active=false;if(!seen.path[0]||!exists(seen.path))return;
  char child_path[1200]{};
  if(seen.mode==fault::replace_directory){REQUIRE(seen.mutated&&exists(seen.held));REQUIRE(snprintf(child_path,sizeof child_path,"%s/source.pb",seen.path)>0);same_text_file(child_path,"foreign replacement preserved");REQUIRE(unlink(child_path)==0&&rmdir(seen.path)==0&&rmdir(seen.held)==0);return;}
  if(seen.mode==fault::symlink_directory){struct stat info{};REQUIRE(seen.mutated&&lstat(seen.path,&info)==0&&S_ISLNK(info.st_mode)&&exists(seen.held)&&unlink(seen.path)==0&&rmdir(seen.held)==0);return;}
  if(seen.mode==fault::foreign_entry){REQUIRE(snprintf(child_path,sizeof child_path,"%s/foreign.entry",seen.path)>0);same_text_file(child_path,"foreign child preserved");REQUIRE(unlink(child_path)==0);}
  if(seen.mode==fault::replace_payload){REQUIRE(seen.mutated);REQUIRE(snprintf(child_path,sizeof child_path,"%s/source.pb",seen.path)>0);same_text_file(child_path,"foreign payload preserved");REQUIRE(unlink(child_path)==0);REQUIRE(snprintf(child_path,sizeof child_path,"%s/source.pb.original",seen.path)>0&&unlink(child_path)==0);}
  REQUIRE(rmdir(seen.path)==0);
}
void observed_success(){REQUIRE(seen.creates==1&&seen.opens==1&&seen.inspects>=1&&seen.closes==1&&seen.identities>=1&&seen.removes==1&&seen.child_stats>=2&&seen.child_unlinks>=1&&!exists(seen.path));}
void observed_failure(fault f){
  REQUIRE(seen.creates==1);
  if(f==fault::create){REQUIRE(!seen.opens&&!seen.closes&&!exists(seen.path));return;}
  REQUIRE(seen.opens==1);
  if(f==fault::open){REQUIRE(!seen.inspects&&!seen.closes&&!seen.identities&&!seen.removes&&exists(seen.path));return;}
  REQUIRE(seen.inspects>=1&&seen.closes==1);
  if(f==fault::inspect){REQUIRE(!seen.child_stats&&!seen.identities&&!seen.removes&&exists(seen.path));return;}
  if(f==fault::close)REQUIRE(seen.identities>=1&&seen.removes==1&&!exists(seen.path));
  if(f==fault::remove)REQUIRE(seen.removes>=1&&exists(seen.path));
  if(f==fault::replace_payload)REQUIRE(seen.mutated&&!seen.identities&&!seen.removes&&exists(seen.path));
  if(f==fault::foreign_entry)REQUIRE(seen.mutated&&seen.removes>=1&&exists(seen.path));
  if(f==fault::replace_directory||f==fault::symlink_directory)REQUIRE(seen.mutated&&seen.child_unlinks>=1&&seen.identities>=1&&!seen.removes&&exists(seen.path)&&exists(seen.held));
}
l::rs_fold_handle load_bank_fold(l::workspace& w,const char* name,const char* path){error e{};l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report r{};REQUIRE(w.load("raw",path,raw,e)&&w.create_rs_fold(name,raw,rs_normalization::input_order_left_comb,{},fold,r,e)&&w.drop_graph(raw,e));return fold;}
l::rs_part_bank_stats bank_stats(l::workspace& w,l::rs_part_bank_handle bank){error e{};l::rs_part_bank_stats out{};REQUIRE(w.inspect_rs_part_bank(bank,out,e));return out;}
void bank_stable(l::rs_part_bank_stats const& a,l::rs_part_bank_stats const& b){REQUIRE(a.version==b.version&&a.donor_count==b.donor_count&&a.family.derivations==b.family.derivations&&a.family.seed_score==b.family.seed_score&&a.family.seed_ua_score==b.family.seed_ua_score&&a.owned_bytes==b.owned_bytes&&a.reserved_bytes==b.reserved_bytes&&a.controller.current_bytes==b.controller.current_bytes);}
void write_bank_fixture(const char* path,bank_fixture::data const& d,unsigned left,unsigned right,bool donor){memory_budget m{16*mib};{graph g{};error e{};REQUIRE(bank_fixture::fixture(g,{.memory=&m},e,bank_fixture::display(left,right,donor),d)&&save_native(g,path,m,e));}REQUIRE(!m.current());}
void verify_bank(l::workspace& w,l::rs_part_bank_handle bank,bank_fixture::data const& d){
  bank_fixture::objective best{__UINT64_MAX__,0};uint64_t chosen{};for(unsigned a=0;a<2;++a)for(unsigned b=0;b<2;++b){const auto score=bank_fixture::endpoints(bank_fixture::display(a,b),d,0);if(score.total<best.total){best=score;chosen=2*a+b;}}
  l::rs_fold_handle winner{};l::resident_rs_part_bank_query_report r{};rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=1;error e{};REQUIRE(w.create_rs_part_bank_joint("winner",bank,limits,winner,r,e)&&r.published&&r.optimization.completed&&r.optimization.verified&&r.optimization.score==best.total&&r.optimization.ua_score==best.ua&&r.optimization.selected_derivation==chosen&&!r.query.current_bytes);
  const auto* fold=w.rs_fold_view(winner,e);REQUIRE(fold&&fold->observations().leaf_count()==9&&fold->observations().site_count()==1);
  for(unsigned leaf=0;leaf<9;++leaf){uint8_t mask{};REQUIRE(fold->mask(leaf,1,mask,e)&&mask==d.masks[leaf][0]);}REQUIRE(w.drop_rs_fold(winner,e));
}
void bank_workflow(const char* directory,const char* carrier,const char* donor,const bank_fixture::data& d){
  phase="G1_complete_part_bank_workspace_and_failures";++groups;char good[1024]{},copy[1024]{},bad[1024]{};filename(good,directory,"bank.good");filename(copy,directory,"bank.copy");filename(bad,directory,"bank.failed");
  memory_budget memory{64*mib};{
    l::workspace w{memory,sample::options()};error e{};const auto source=load_bank_fold(w,"carrier",carrier);l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report begun{};const char* name="bank-complete-original-leaf-a";const l::rs_part_anchor_selector anchor{{reinterpret_cast<const uint8_t*>(name),strlen(name)},7};REQUIRE(w.begin_rs_part_bank("bank",source,anchor,{},bank,begun,e)&&w.drop_rs_fold(source,e));const auto added=load_bank_fold(w,"donor",donor);l::resident_rs_part_bank_report add{};REQUIRE(w.add_rs_part_bank(bank,added,{},add,e)&&add.changed&&w.drop_rs_fold(added,e));verify_bank(w,bank,d);const auto state=bank_stats(w,bank);const auto snapshot=sample::snapshot(w);
    reset();seen.active=true;l::resident_rs_part_bank_checkpoint_report r{};const bool ok=w.checkpoint_rs_part_bank(bank,good,{},r,e);seen.active=false;REQUIRE(ok&&r.completed&&r.published&&r.temp_created&&r.temp_cleaned&&r.wire_bytes&&r.work);no_private(r);observed_success();++successful_saves;bank_stable(state,bank_stats(w,bank));same_snapshot(snapshot,sample::snapshot(w));const auto work=r.work;const auto wire=r.wire_bytes;fixture_file_bytes original{good};REQUIRE(original.count==wire&&!memcmp(original.data,"L3PBANK\0",8));
    reset();seen.active=true;REQUIRE(w.checkpoint_rs_part_bank(bank,copy,{},r,e));seen.active=false;observed_success();same_bytes(original,copy);REQUIRE(unlink(copy)==0);++successful_saves;
    const fault faults[]{fault::create,fault::open,fault::inspect,fault::close,fault::remove,fault::foreign_entry,fault::replace_directory,fault::symlink_directory,fault::replace_payload};
    for(fault f:faults){const auto count=files(directory);reset(f);seen.active=true;r={};const bool saved=w.checkpoint_rs_part_bank(bank,bad,{},r,e);seen.active=false;REQUIRE(!saved&&e.code==errc::io&&!r.completed&&!r.published&&(!r.temp_created||r.temp_cleaned)&&!exists(bad));no_private(r);observed_failure(f);bank_stable(state,bank_stats(w,bank));same_snapshot(snapshot,sample::snapshot(w));clean_intentional_scratch();REQUIRE(files(directory)==count);++failed_saves;}
    for(unsigned mode=0;mode<3;++mode){const auto count=files(directory);rs_checkpoint_limits limits{};ogi::stop_source stop{};if(!mode)limits.max_output_bytes=wire-1;else if(mode==1)limits.work.max_work=work-1;else{REQUIRE(stop.request_stop());limits.cancellation=stop.get_token();}reset();r={};REQUIRE(!w.checkpoint_rs_part_bank(bank,bad,limits,r,e)&&e.code==errc::resource_limit&&!r.completed&&!r.published&&!exists(bad));no_private(r);same_snapshot(snapshot,sample::snapshot(w));bank_stable(state,bank_stats(w,bank));REQUIRE(files(directory)==count);++failed_saves;}
    rs_checkpoint_limits exact{};exact.work.max_work=work;exact.max_output_bytes=wire;r={};REQUIRE(w.checkpoint_rs_part_bank(bank,copy,exact,r,e)&&r.work==work&&r.wire_bytes==wire);same_bytes(original,copy);REQUIRE(unlink(copy)==0);++successful_saves;
    REQUIRE(w.retire_rs_part_bank(bank,e));sample::empty(w);
  }REQUIRE(!memory.current());
  {l::workspace fresh{memory,sample::options()};error e{};l::rs_part_bank_handle restored{};l::resident_rs_part_bank_restore_report r{};REQUIRE(fresh.restore_rs_part_bank("restored",good,{},restored,r,e)&&r.completed&&r.published&&r.after.donor_count==1&&!r.query.current_bytes&&!r.reload_graph.current_bytes);verify_bank(fresh,restored,d);REQUIRE(fresh.retire_rs_part_bank(restored,e));sample::empty(fresh);++fresh_restores;}REQUIRE(!memory.current()&&unlink(good)==0);
}
void verify_sample(l::workspace& w,l::rs_fold_handle fold,sample::literal const& expected,sample::data const& data){error e{};const auto* view=w.rs_fold_view(fold,e);REQUIRE(view);continuation::same_ids(sample::read(*view),expected);sample::observations(*view,data,18);const auto value=sample::score(expected,data);l::resident_rs_score_report r{};REQUIRE(w.rs_score(fold,{},r,e)&&r.scoring.completed&&r.scoring.score==value.total&&r.scoring.ua_score==value.ua);}
void sampled_workflow(const char* directory,const char* source_path,sampled_fixture::trajectory const& model,sample::data const& data){
  phase="G2_complete_sampled_search_workspace_and_failures";++groups;char good[1024]{},copy[1024]{},bad[1024]{};filename(good,directory,"sample.good");filename(copy,directory,"sample.copy");filename(bad,directory,"sample.failed");
  memory_budget memory{64*mib};{
    l::workspace w{memory,sample::options()};error e{};const auto source=sample::load(w,"source",source_path);l::rs_fold_handle result{};l::resident_rs_sampled_search_report search{};rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;REQUIRE(w.create_rs_sampled_search("result",source,model.seed,1,2,6,6,limits,result,search,e)==l::rs_sampled_search_outcome::retained_incomplete&&search.published&&search.rounds_completed==1&&w.drop_rs_fold(source,e));verify_sample(w,result,model.rows[0].family.winner,data);const auto snapshot=sample::snapshot(w);
    reset();seen.active=true;l::resident_rs_search_checkpoint_report r{};const bool ok=w.checkpoint_rs_sampled_search(result,good,{},r,e);seen.active=false;REQUIRE(ok&&r.completed&&r.published&&r.continuation_saved&&r.checkpoint.verified&&r.temp_cleaned);no_private(r);observed_success();++successful_saves;const auto work=r.work;const auto wire=r.wire_bytes;fixture_file_bytes original{good};REQUIRE(original.count==wire&&!memcmp(original.data,"L3SRCH\0\0",8));same_snapshot(snapshot,sample::snapshot(w));
    reset();seen.active=true;REQUIRE(w.checkpoint_rs_sampled_search(result,copy,{},r,e));seen.active=false;observed_success();same_bytes(original,copy);REQUIRE(unlink(copy)==0);++successful_saves;
    const fault faults[]{fault::create,fault::open,fault::inspect,fault::close,fault::remove,fault::foreign_entry,fault::replace_directory,fault::symlink_directory,fault::replace_payload};
    for(fault f:faults){const auto count=files(directory);reset(f);seen.active=true;r={};const bool saved=w.checkpoint_rs_sampled_search(result,bad,{},r,e);seen.active=false;REQUIRE(!saved&&e.code==errc::io&&!r.completed&&!r.published&&!r.continuation_saved&&(!r.temp_created||r.temp_cleaned)&&!exists(bad));no_private(r);observed_failure(f);same_snapshot(snapshot,sample::snapshot(w));verify_sample(w,result,model.rows[0].family.winner,data);clean_intentional_scratch();REQUIRE(files(directory)==count);++failed_saves;}
    for(unsigned mode=0;mode<3;++mode){const auto count=files(directory);rs_checkpoint_limits cap{};ogi::stop_source stop{};if(!mode)cap.max_output_bytes=wire-1;else if(mode==1)cap.work.max_work=work-1;else{REQUIRE(stop.request_stop());cap.cancellation=stop.get_token();}reset();r={};REQUIRE(!w.checkpoint_rs_sampled_search(result,bad,cap,r,e)&&e.code==errc::resource_limit&&!r.completed&&!r.published&&!r.continuation_saved&&!exists(bad));no_private(r);same_snapshot(snapshot,sample::snapshot(w));REQUIRE(files(directory)==count);++failed_saves;}
    REQUIRE(w.drop_rs_fold(result,e));sample::empty(w);
  }REQUIRE(!memory.current());
  {l::workspace fresh{memory,sample::options()};error e{};l::rs_fold_handle restored{};l::resident_rs_search_restore_report r{};REQUIRE(fresh.restore_rs_sampled_search("restored",good,{},restored,r,e)&&r.completed&&r.published&&r.continuation_restored&&r.cursor.declared_history&&r.cursor.next_rng_state==model.rows[0].family.final_rng_state&&!r.query.current_bytes&&!r.reload_graph.current_bytes);verify_sample(fresh,restored,model.rows[0].family.winner,data);REQUIRE(fresh.drop_rs_fold(restored,e));sample::empty(fresh);++fresh_restores;}REQUIRE(!memory.current()&&unlink(good)==0);
}
}
int main(){
  char directory[]="/tmp/ogi-checkpoint-directory.XXXXXX";REQUIRE(__real_mkdtemp(directory));char carrier[1024]{},donor[1024]{},sample_path[1024]{};filename(carrier,directory,"carrier.pb");filename(donor,directory,"donor.pb");filename(sample_path,directory,"sample.pb");const auto data=bank_fixture::ua_tie();write_bank_fixture(carrier,data,0,0,false);write_bank_fixture(donor,data,1,1,true);const auto sample_data=sampled_fixture::observations();const auto model=sampled_fixture::strict_different_fixture();sample::write_fixture(sample_path,sample::three_loci(),sample_data);
  {fixture_file_bytes a{carrier},b{donor},c{sample_path};bank_workflow(directory,carrier,donor,data);sampled_workflow(directory,sample_path,model,sample_data);same_bytes(a,carrier);same_bytes(b,donor);same_bytes(c,sample_path);}
  REQUIRE(groups==2&&successful_saves==5&&failed_saves==24&&fresh_restores==2&&files(directory)==3&&unlink(carrier)==0&&unlink(donor)==0&&unlink(sample_path)==0&&rmdir(directory)==0);printf("rs_checkpoint_temporary_directory routes2 saves5 failures24 fresh-restores2;actual pinned-child/close/error/foreign-identity/byte-work-cancel/source-and-budget-retirement=checked\n");
}
