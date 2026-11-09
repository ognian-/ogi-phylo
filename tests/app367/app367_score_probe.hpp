#pragma once
#include <ogi_phylo/rs_fold.hpp>
namespace app367_probe {
struct control {
 bool armed{};uint64_t attempts{},completed{},actual_work{},reject_at{},mismatch_at{},cancel_at{};
 ogi::stop_source* stop{};
};
extern control score;
}
