// Requested/effective WORK is copied on both public API dispatch paths.
#include "app361_fixture.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
using namespace app361;
namespace l=ogi_phylo::larch3;
namespace {
void varint(app361::bytes& b,uint64_t v){do{uint8_t c=uint8_t(v&127);v>>=7;b.push_back(uint8_t(c|(v?128:0)));}while(v);}
void integer(app361::bytes& b,unsigned f,uint64_t v){varint(b,f<<3);varint(b,v);}
void message(app361::bytes& b,unsigned f,const app361::bytes& payload){varint(b,(f<<3)|2);varint(b,payload.size());b.insert(b.end(),payload.begin(),payload.end());}
app361::bytes raw_wire(const tree& t,const datum& d){app361::bytes b{};message(b,3,app361::bytes(d.identity.begin(),d.identity.end()));app361::bytes ref{};for(auto r:d.reference)ref.push_back(uint8_t("ACGT"[r]));message(b,4,ref);uint64_t serial{};auto edge=[&](unsigned parent,unsigned child,unsigned side){app361::bytes e{};integer(e,1,serial++);integer(e,2,parent);integer(e,3,side);integer(e,4,child+1);auto& node=t.nodes[child];if(node.leaf>=0)for(unsigned s=0;s<d.reference.size();++s){app361::bytes mutation{};integer(mutation,1,s+1);integer(mutation,2,d.reference[s]);for(unsigned x=0;x<4;++x)if(d.masks[unsigned(node.leaf)][s]&(1u<<x))integer(mutation,3,x);message(e,5,mutation);}message(b,1,e);};edge(0,unsigned(t.root),0);for(unsigned n=t.leaves;n<t.nodes.size();++n){edge(n+1,unsigned(t.nodes[n].left),0);edge(n+1,unsigned(t.nodes[n].right),1);}for(unsigned i=0;i<t.leaves;++i){app361::bytes n{};integer(n,1,i+1);message(n,2,app361::bytes(d.names[i].begin(),d.names[i].end()));message(b,2,n);}return b;}
}
int main(){char file[]="/tmp/app361-score-api-XXXXXX";int fd=mkstemp(file);REQUIRE(fd>=0&&!close(fd));auto d=observations(4);auto t=literal(4);write(file,raw_wire(t,d));auto expected=sankoff(t,d);unsigned calls{};
  const storage_backend storages[]{storage_backend::chain,storage_backend::cdra};for(auto storage:storages){memory_budget main{cap};{
    l::workspace_options options{};options.storage=storage;options.workers=1;options.aggregate_bytes=512*mib;options.controller_bytes=options.seed_bytes=options.working_bytes=options.merge_bytes=32*mib;options.score_bytes=options.output_bytes=32*mib;options.max_node_site_work=1000000;options.tile_sites=4;l::workspace workspace{main,options};error e{};l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report preparation{};REQUIRE(workspace.load("raw",file,raw,e)&&workspace.create_rs_fold("fold",raw,{1000000},fold,preparation,e));
    auto check=[&](auto handle,uint64_t request,bool pass){auto owned=workspace.owned_bytes();l::resident_rs_score_report report{};bool ok=workspace.rs_score(handle,{request},report,e);++calls;REQUIRE(ok==pass&&report.requested_work==request&&report.effective_work==fixture_min(request,uint64_t(1000000))&&!report.score.current_bytes&&workspace.owned_bytes()==owned);if(pass)REQUIRE(report.completed&&report.scoring.completed&&report.scoring.score==expected.total&&report.scoring.ua_score==expected.ua&&report.scoring.classes==classify(d).rep.size());else REQUIRE(!report.completed&&e.code==errc::resource_limit);};
    const uint64_t requests[]{uint64_t(0),uint64_t(1),uint64_t(1000000),uint64_t(5000000),none};for(uint64_t request:requests)check(raw,request,request>=1000000);
    REQUIRE(workspace.drop_graph(raw,e));for(uint64_t request:requests)check(fold,request,request>=1000000);
    l::resident_rs_score_report defaulted{};REQUIRE(workspace.rs_score(fold,{},defaulted,e)&&defaulted.requested_work==100000000&&defaulted.effective_work==1000000&&defaulted.scoring.score==expected.total&&defaulted.scoring.ua_score==expected.ua);++calls;REQUIRE(workspace.drop_rs_fold(fold,e));
  }drained(main);}REQUIRE(calls==22&&!unlink(file));printf("PASS App361 WORK public API calls=%u raw/fold/zero/clipping/default/retirement\n",calls);
}
