// What a frame of a level does first, from us.toml's hooks: the update, then the camera, then the drawing.
//
// The game's frame (func_00287248) moves the camera (func_0027ECF0) and then runs the game mode's tick, in which the
// levels' modes run func_00220530: it chooses the rooms and objects in the camera's view (func_00221210, func_002216DC,
// func_00221A24), draws them with the weapon in Turok's hands (func_0027F2C4), updates the world (func_00226490), and
// lets go of the rooms it chose (func_00226724). So the picture shows the world as the update of the frame before left
// it, a frame after the stick (lib/turok-engine's docs/input_lag.md).
//
// These frames go through the same cycle from the update on: func_00220530 starts with the update the drawing before
// it owes, lets go of that drawing's rooms, moves the camera, and then chooses and draws. Every part still comes after
// the one it came after, once each, and all of the picture is the frame's own.
//
// Moving only the camera, to after the update (v0.2.16 to v0.2.44), chose the frame's rooms and objects, and turned
// the weapon, with the camera of the frame before, while the display list's matrix was the frame's own. Nobody sees it
// in a turn of a few degrees a frame, but in one of 70 degrees and more, a fast flick of the mouse, nothing was drawn on
// the side the view turned to but the fog's colour, and Turok's hand was culled as out of view.
//
// The update needs the lists the drawing chose from, and the rooms on them in memory, so both wait for it from one
// frame to the next. What empties the memory in between (func_002053A8, at a level's load and in the menus that need
// the room) finds the rooms let go, as in the game's own order, and the update that waited isn't run: a level's first
// frame draws it as it was loaded. A mode that doesn't run func_00220530 drops the update in the same way.
//
// One of the title's demos keeps the game's own order (demos.cpp): the update that waited would run with the next
// frame's length, pads and random numbers, and the demo's player would leave the recorded route.

#include "recomp.h"

#include "turok2.h"

extern "C" void func_0027ECF0(uint8_t* rdram, recomp_context* ctx);
extern "C" void func_00226724(uint8_t* rdram, recomp_context* ctx);
extern "C" int t2_demo_playing(uint8_t* rdram);
extern "C" void t2_frame_move_camera(uint8_t* rdram, recomp_context* ctx);

namespace {
    // The struct the frame runs on, and in it the cameras' and the level's.
    constexpr uint32_t kFrame = 0x800F6CB0;
    constexpr uint32_t kCameras = kFrame + 0x22C00;
    constexpr uint32_t kLevel = kFrame + 0x3C8;

    // All on the game's thread. A drawing's update hasn't run yet; the frame's camera has been moved.
    bool update_owed = false;
    bool camera_moved = false;
    // This frame moves the camera, draws and then updates, as the game's own.
    bool draws_first = false;

    // Calls a function of the game's from a hook, leaving the registers as they were.
    void call(uint8_t* rdram, recomp_context* ctx, recomp_func_t* func, uint32_t a0) {
        const recomp_context saved = *ctx;
        ctx->r4 = (gpr)(int32_t)a0;
        func(rdram, ctx);
        *ctx = saved;
    }

    void drop_update(uint8_t* rdram, recomp_context* ctx) {
        if (update_owed) {
            update_owed = false;
            call(rdram, ctx, func_00226724, kLevel);
        }
    }
}

// The frame has begun, where the game moved the camera and before the pads are latched: a demo's frame moves it here.
extern "C" void t2_frame_begun(uint8_t* rdram, recomp_context* ctx) {
    draws_first = t2_demo_playing(rdram) != 0;
    if (draws_first) {
        drop_update(rdram, ctx);
        t2_frame_move_camera(rdram, ctx);
    }
}

extern "C" int t2_frame_draws_first(void) {
    return draws_first;
}

// func_00220530 has drawn: the next one starts with this drawing's update.
extern "C" void t2_frame_drawn(void) {
    update_owed = true;
}

// Whether func_00220530 has an update to start with, which it then runs.
extern "C" int t2_frame_take_update(void) {
    const bool owed = update_owed;
    update_owed = false;
    return owed;
}

// func_00220530 has updated the world and hasn't chosen what to draw.
extern "C" void t2_frame_move_camera(uint8_t* rdram, recomp_context* ctx) {
    camera_moved = true;
    call(rdram, ctx, func_0027ECF0, kCameras);
}

// The mode's tick is over. One that doesn't run func_00220530 has the camera moved after it.
extern "C" void t2_frame_ticked(uint8_t* rdram, recomp_context* ctx) {
    if (!camera_moved) {
        drop_update(rdram, ctx);
        call(rdram, ctx, func_0027ECF0, kCameras);
    }
    camera_moved = false;
}

// The game is about to empty its memory of what nothing holds.
extern "C" void t2_frame_memory_emptied(uint8_t* rdram, recomp_context* ctx) {
    drop_update(rdram, ctx);
}
