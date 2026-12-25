// The demos the title plays when it's left alone, for us.toml's hooks, frame_order.cpp and field_of_view.cpp.
//
// A demo is a level and what its recording's pads and frames were, not where its player went: the struct at 0x800F56B0
// (func_0042EF2C starts one) reads, for each frame, each player's buttons and stick (func_0042F344, over what the pads'
// latch has) and the count of retraces the frame took (func_0027BC68, over the frame's own), and the random numbers
// come from the frame's number (func_0026D128). So a demo goes where it was recorded going only if each update gets
// the frame's length, pads and random numbers that it had as it was recorded, and does the same with them. What these
// hooks change in how a player looks and moves, and in when an update reads its pad, is left out while one plays, and
// so is the Field of View, as in a cinematic.
//
// Which actors are in view counts too. The game goes on only with those that are: each update lists them
// (func_00221210) by the camera's box and planes, and only the listed are drawn, and then think and move
// (func_00226490), which also asks whether the drawing had them in view (0x200 in the word at an actor's +0xD4, set by
// func_0021D39C). The box and planes come from a view pyramid the engine widens (turok_widen_frustum), for a picture
// wider than 4:3 and for the margin the frames drawn between the game's need, so an enemy beside the screen the demo
// was recorded on would go about where it stood still, and the player walk into it. So while a demo plays, the game's
// own pyramid says which actors go on, and those only the widened one takes in are drawn and otherwise left as they are.
//
// The word at +0x8 of the struct is set while a demo plays and +0x1B4 is its count of players: the game's own test
// (func_0027BC34) is of both.

#include <array>
#include <cstring>
#include <vector>

#include "recomp.h"

extern "C" {
    void func_0020F908(uint8_t* rdram, recomp_context* ctx); // a3 points at a1 through the matrix at a0, to a2
    void func_0026F080(uint8_t* rdram, recomp_context* ctx); // a view pyramid's planes, to a0
    void func_0026B9E0(uint8_t* rdram, recomp_context* ctx); // the box of a1 points at a2, to a0
    void func_0026F60C(uint8_t* rdram, recomp_context* ctx); // whether the box at a1 is in the planes at a0
    void func_0026872C(uint8_t* rdram, recomp_context* ctx); // the height of the ground under the actor a0
    void func_0021D39C(uint8_t* rdram, recomp_context* ctx); // draws the actor a0 for the camera a1
}

namespace {
    // A camera's own view, as it last made it: six planes, and the box's low x, y and z, then its high ones.
    struct OwnView {
        uint32_t camera = 0;
        std::array<uint32_t, 6 * 4> planes{};
        std::array<float, 6> box{};
    };
    std::array<OwnView, 4> own_views;
    size_t next_view = 0;

    // The actors of this update that only the widened view has, and whether the one the update is at is such a one.
    std::vector<uint32_t> beside_view;
    bool pending_beside = false;

    // An actor being drawn that the game's own view leaves out, as it was before the draw, and the draw's stack. Its
    // lights, made by the draw for each of two frames, are left as the draw makes them: the display list points at them.
    constexpr uint32_t kActorSize = 0x288;
    constexpr uint32_t kActorLights = 0x110;
    constexpr uint32_t kActorLightsEnd = 0x140;
    struct Kept {
        uint32_t stack;
        uint32_t actor;
        std::array<uint32_t, kActorSize / 4> words;
    };
    std::vector<Kept> kept;

    constexpr uint32_t kActorBox = 0xBC;    // an actor's box, laid out as a camera's
    constexpr uint32_t kActorFlags = 0xD4;
    constexpr uint32_t kInUse = 0x100;      // in an actor's flags: the update lists only these
    constexpr uint32_t kDrawnLater = 0x4;   // and these are drawn after the others, from the level's list at +0x1068
    constexpr uint32_t kAlwaysDrawn = 0x300000;
    constexpr uint32_t kShadowDrawn = 0x10000000; // drawn also when only the ground around it is in view

    // What the hooks keep in the game's memory for the functions they call, under the stack the game is using, and
    // above the one those functions use.
    constexpr uint32_t kStack = 0x200;
    constexpr uint32_t kPoints = 0x40;
    constexpr uint32_t kPlanes = 0x80;
    constexpr uint32_t kBox = 0xE0;

    gpr address(uint32_t value) {
        return (gpr)(int32_t)value;
    }

    uint32_t read_word(uint8_t* rdram, uint32_t at) {
        return (uint32_t)MEM_W(0, address(at));
    }

    void write_word(uint8_t* rdram, uint32_t at, uint32_t value) {
        MEM_W(0, address(at)) = (int32_t)value;
    }

    float read_float(uint8_t* rdram, uint32_t at) {
        const uint32_t word = read_word(rdram, at);
        float value;
        std::memcpy(&value, &word, sizeof(value));
        return value;
    }

    void write_float(uint8_t* rdram, uint32_t at, float value) {
        uint32_t word;
        std::memcpy(&word, &value, sizeof(word));
        write_word(rdram, at, word);
    }

    std::array<float, 6> read_box(uint8_t* rdram, uint32_t at) {
        std::array<float, 6> box;
        for (uint32_t i = 0; i < box.size(); i++) {
            box[i] = read_float(rdram, at + 4 * i);
        }
        return box;
    }

    const OwnView* own_view(uint32_t camera) {
        for (const OwnView& view : own_views) {
            if (view.camera != 0 && view.camera == camera) {
                return &view;
            }
        }
        return nullptr;
    }

    // Whether the game's own view takes in box, by the game's own tests.
    bool in_own_view(uint8_t* rdram, recomp_context* ctx, const OwnView& view, const std::array<float, 6>& box) {
        for (uint32_t i = 0; i < 3; i++) {
            if (!(box[i] < view.box[i + 3] && view.box[i] < box[i + 3])) {
                return false;
            }
        }
        const recomp_context saved = *ctx;
        const uint32_t stack = (uint32_t)ctx->r29 - kStack;
        for (uint32_t i = 0; i < view.planes.size(); i++) {
            write_word(rdram, stack + kPlanes + 4 * i, view.planes[i]);
        }
        for (uint32_t i = 0; i < box.size(); i++) {
            write_float(rdram, stack + kBox + 4 * i, box[i]);
        }
        ctx->r29 = address(stack);
        ctx->r4 = address(stack + kPlanes);
        ctx->r5 = address(stack + kBox);
        func_0026F60C(rdram, ctx);
        const bool in_view = (uint32_t)ctx->r2 != 0;
        *ctx = saved;
        return in_view;
    }
}

extern "C" int t2_demo_playing(uint8_t* rdram) {
    constexpr uint32_t kDemo = 0x800F56B0;
    return MEM_W(0x8, address(kDemo)) != 0 && MEM_W(0x1B4, address(kDemo)) != 0;
}

// The camera (func_0027D160) has made its view pyramid's 5 points, in its own space, and is about to move them into the
// world and take its planes and box from them. While a demo plays, the same is done here with the points as they are,
// by the game's own functions, before the engine widens them.
extern "C" void t2_demo_view(uint8_t* rdram, recomp_context* ctx, uint32_t camera, uint32_t points) {
    if (!t2_demo_playing(rdram)) {
        own_views.fill(OwnView{});
        return;
    }
    OwnView* view = const_cast<OwnView*>(own_view(camera));
    if (view == nullptr) {
        view = &own_views[next_view];
        next_view = (next_view + 1) % own_views.size();
        view->camera = camera;
    }
    const recomp_context saved = *ctx;
    const uint32_t stack = (uint32_t)ctx->r29 - kStack;
    ctx->r29 = address(stack);
    ctx->r4 = address(camera + 0x14C);
    ctx->r5 = address(points);
    ctx->r6 = address(stack + kPoints);
    ctx->r7 = 5;
    func_0020F908(rdram, ctx);
    ctx->r4 = address(stack + kPlanes);
    ctx->r5 = address(stack + kPoints);
    ctx->r6 = address(stack + kPoints + 12);
    ctx->r7 = address(stack + kPoints + 24);
    write_word(rdram, stack + 0x10, stack + kPoints + 36);
    write_word(rdram, stack + 0x14, stack + kPoints + 48);
    func_0026F080(rdram, ctx);
    ctx->r4 = address(stack + kBox);
    ctx->r5 = 5;
    ctx->r6 = address(stack + kPoints);
    func_0026B9E0(rdram, ctx);
    for (uint32_t i = 0; i < view->planes.size(); i++) {
        view->planes[i] = read_word(rdram, stack + kPlanes + 4 * i);
    }
    view->box = read_box(rdram, stack + kBox);
    *ctx = saved;
}

// The update (func_00221210) is about to list the actors in view.
extern "C" void t2_demo_actors_begin(void) {
    beside_view.clear();
    pending_beside = false;
}

// It has tested actor against camera's widened view, with in_view what came out.
extern "C" void t2_demo_actor_tested(uint8_t* rdram, recomp_context* ctx, uint32_t actor, uint32_t camera, int in_view) {
    const OwnView* view = own_view(camera);
    pending_beside = in_view && view != nullptr && t2_demo_playing(rdram) &&
        !in_own_view(rdram, ctx, *view, read_box(rdram, actor + kActorBox));
}

// It is about to list actor, or not (listed): 0 for one that only the widened view has, kept for the drawing.
extern "C" int t2_demo_actor_listed(uint32_t actor, int listed) {
    const bool beside = pending_beside;
    pending_beside = false;
    if (beside && listed) {
        beside_view.push_back(actor);
        return 0;
    }
    return listed;
}

// The listed actors are drawn (func_00223F8C, of the level's struct, for camera), their models queued: so are those
// only the widened view has, as the game draws the others.
extern "C" void t2_demo_draw_beside(uint8_t* rdram, recomp_context* ctx, uint32_t level, uint32_t camera) {
    if (beside_view.empty() || !t2_demo_playing(rdram)) {
        return;
    }
    constexpr uint32_t kLaterCount = 0x1064;
    constexpr uint32_t kLater = 0x1068;
    constexpr uint32_t kMaxLater = 0x40;
    for (uint32_t actor : beside_view) {
        const uint32_t flags = read_word(rdram, actor + kActorFlags);
        if ((flags & kInUse) == 0) {
            continue;
        }
        if (flags & kDrawnLater) {
            const uint32_t count = read_word(rdram, level + kLaterCount);
            if (count < kMaxLater) {
                write_word(rdram, level + kLater + 4 * count, actor);
                write_word(rdram, level + kLaterCount, count + 1);
            }
            continue;
        }
        const recomp_context saved = *ctx;
        ctx->r29 = address((uint32_t)ctx->r29 - kStack);
        ctx->r4 = address(actor);
        ctx->r5 = address(camera);
        func_0021D39C(rdram, ctx);
        *ctx = saved;
    }
}

// An actor's draw (func_0021D39C, for camera) has settled whether it is drawn, by the widened view. While a demo plays,
// one that the game's own view leaves out is kept as it is, until the draw is done with it: the game wouldn't have
// drawn it, and drawing it marks it as in view, and poses it.
extern "C" void t2_demo_draw_begin(uint8_t* rdram, recomp_context* ctx, uint32_t actor, uint32_t camera, int drawn) {
    if (!drawn || !t2_demo_playing(rdram) || MEM_BU(0, address(actor)) != 1) {
        return;
    }
    const OwnView* view = own_view(camera);
    const uint32_t flags = read_word(rdram, actor + kActorFlags);
    if (view == nullptr || (flags & kAlwaysDrawn) != 0) {
        return;
    }
    std::array<float, 6> box = read_box(rdram, actor + kActorBox);
    if (in_own_view(rdram, ctx, *view, box)) {
        return;
    }
    if (read_word(rdram, actor + 0x10) != 0 && (flags & kShadowDrawn) != 0) {
        const recomp_context saved = *ctx;
        ctx->r29 = address((uint32_t)ctx->r29 - kStack);
        ctx->r4 = address(actor);
        ctx->r5 = 0;
        func_0026872C(rdram, ctx);
        const float ground = ctx->f0.fl;
        *ctx = saved;
        const float around = read_float(rdram, 0x800A5C08);
        const float above = read_float(rdram, 0x800A5C0C);
        box = { box[0] - around, ground - above, box[2] - around, box[3] + around, ground + above, box[5] + around };
        if (in_own_view(rdram, ctx, *view, box)) {
            return;
        }
    }
    Kept& actor_kept = kept.emplace_back();
    actor_kept.stack = (uint32_t)ctx->r29;
    actor_kept.actor = actor;
    for (uint32_t i = 0; i < actor_kept.words.size(); i++) {
        actor_kept.words[i] = read_word(rdram, actor + 4 * i);
    }
}

extern "C" void t2_demo_draw_end(uint8_t* rdram, recomp_context* ctx) {
    if (kept.empty() || kept.back().stack != (uint32_t)ctx->r29) {
        return;
    }
    const Kept& actor_kept = kept.back();
    for (uint32_t i = 0; i < actor_kept.words.size(); i++) {
        if (4 * i < kActorLights || 4 * i >= kActorLightsEnd) {
            write_word(rdram, actor_kept.actor + 4 * i, actor_kept.words[i]);
        }
    }
    kept.pop_back();
}
