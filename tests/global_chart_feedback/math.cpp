#include "oracle.hpp"
namespace {
using namespace global_feedback_original;
void distinct_scopes(){stage="full-Source11-broader-than-RF12-and-worse-than-external8";const auto f=local_family_original::joint_fixture();error err{};memory_budget sm{64*mib},rfm{64*mib},bm{64*mib};graph source,rf,best;build_fixture(f,sm,source,err);build_fixture(ordinary_round_original::fixture_for_ports(true,false),rfm,rf,err);build_fixture(global_feedback_original::external_eight(),bm,best,err);grammar_oracle all{f,source},restricted{f,rf};all.run();restricted.run();NC_CHECK(all.count==4&&all.minimum==11&&all.relaxed==10&&restricted.count==2&&restricted.minimum==12);const auto actual=exact_score(f,model_of(f,best));NC_CHECK(actual.total==8&&actual.ua==0&&actual.total<all.minimum);}
void actual_zero(){stage="available-zero-distinct-from-unavailable-partial-feedback";const auto f=global_feedback_original::real_zero_source();error err{};memory_budget memory{64*mib};graph source;build_fixture(f,memory,source,err);grammar_oracle all{f,source};all.run();NC_CHECK(all.count==4&&all.minimum==0&&all.relaxed==0);}
}
int main(){distinct_scopes();actual_zero();puts("independent full-Source feedback scope fixtures passed");return 0;}
