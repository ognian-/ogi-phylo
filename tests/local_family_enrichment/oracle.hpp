#pragma once
#include "../warm_context_portfolio/oracle.hpp"
#include <ogi_phylo/native_context_local.hpp>
// Deliberately reused independent literal topology/four-state helpers.
namespace local_family_original {
using namespace warm_original;
inline fixture neutral_whole(){return four_state_star();}
inline fixture neutral_part(){fixture f{"owned-neutral-four-leaf-local","A",6};add(f,0,1,0);const char* names[]{"a","c","g","t"};const char* states[]{"A","C","G","T"};for(size_t k=0;k<4;++k){add(f,1,k+2,k);f.names[k+2]=names[k];f.states[k+2]=states[k];}return f;}
inline region_model leased_model(const region_model& original,const native_context_local_topology& row){native_context_event event{};event.root=row.root;event.nodes=row.nodes;event.node_count=row.node_count;return event_model(original,event);}
inline void no_whole_authority(const native_context_local_report& r){NC_CHECK(!r.search.published&&!r.search.whole_verified&&r.search.ua_score==0&&r.search.publication_work==0&&r.search.assignment.node_site_cells==0&&r.search.verification.node_site_cells==0&&r.search.outcomes.published==0&&r.search.outcomes.sink_calls==0&&r.search.outcomes.publication_work==0);}
}
