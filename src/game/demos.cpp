// The demos the title plays when it's left alone, for us.toml's hooks and frame_order.cpp.
//
// A demo is a level and what its recording's pads and frames were, not where its player went: the struct at 0x800F56B0
// (func_0042EF2C starts one) reads, for each frame, each player's buttons and stick (func_0042F344, over what the pads'
// latch has) and the count of retraces the frame took (func_0027BC68, over the frame's own), and the random numbers
// come from the frame's number (func_0026D128). So a demo goes where it was recorded going only if each update gets
// the frame's length, pads and random numbers that it had as it was recorded, and does the same with them. What these
// hooks change in how a player looks and moves, and in when an update reads its pad, is left out while one plays.
//
// The word at +0x8 of the struct is set while a demo plays and +0x1B4 is its count of players: the game's own test
// (func_0027BC34) is of both.

#include "recomp.h"

extern "C" int t2_demo_playing(uint8_t* rdram) {
    constexpr uint32_t kDemo = 0x800F56B0;
    return MEM_W(0x8, (gpr)(int32_t)kDemo) != 0 && MEM_W(0x1B4, (gpr)(int32_t)kDemo) != 0;
}
