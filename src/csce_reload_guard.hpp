#pragma once
#include <cstdint>

namespace csce_reload {
// Called under the bridge data mutex. A HIDE or world reset increments the
// existing world generation. A GET reply from before that reset must not
// repopulate the player cache, even after the HIDE flag has been consumed.
inline bool accept_pose(std::uint64_t requested, std::uint64_t current,
                        bool hide_pending, bool local_pose_present) {
    return requested == current && !hide_pending && local_pose_present;
}
}
