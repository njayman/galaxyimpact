#include "draw_internal.hpp"

#include "rlgl.h"
#include <numbers>

namespace DrawDetail
{
// Wreckworm: flat rust hull plates over a steel spine, with the slime that infected the wreck
// and drives it showing wherever the hull is open.
constexpr Color wormRust{.r = 164, .g = 98, .b = 64, .a = 255};
constexpr Color wormRustDark{.r = 92, .g = 54, .b = 44, .a = 255};
constexpr Color wormRustLite{.r = 200, .g = 138, .b = 92, .a = 255};
constexpr Color wormSteelDark{.r = 44, .g = 46, .b = 50, .a = 255};
constexpr Color wormSlime{.r = 104, .g = 128, .b = 58, .a = 255};
constexpr Color wormSlimeDark{.r = 62, .g = 78, .b = 40, .a = 255};

// The thing inside, drawn round the origin: a lobed, pulsing mass with a roving dark nucleus and
// feelers. size is its radius; out 0..1 is how far the feelers reach.
static void drawWormParasite(float size, float out, float seed)
{
    const auto t = static_cast<float>(GetTime());
    for (int32_t i = 0; i < 6; i++)
    {
        const auto fi = static_cast<float>(i);
        const float a =
            seed + fi * 2.0F * std::numbers::pi_v<float> / 6.0F + 0.3F * std::sin(t * 1.3F + fi);
        Vector2 p{.x = std::cos(a) * size * 0.6F, .y = std::sin(a) * size * 0.6F};
        const float len = size * (0.5F + 1.5F * out) * (0.8F + 0.2F * std::sin(t * 2.0F + fi * 1.7F));
        for (int32_t k = 0; k < 8; k++)
        {
            const float u = static_cast<float>(k) / 8.0F;
            const float bend = a + 0.5F * std::sin(t * 2.4F + fi * 2.1F + u * 4.0F);
            const Vector2 q = Vector2Add(p, Vector2{.x = std::cos(bend) * len / 8.0F, .y = std::sin(bend) * len / 8.0F});
            const float w = size * 0.22F * (1.0F - u) + 1.5F;
            DrawLineEx(p, q, w, wormSlimeDark);
            DrawCircleV(q, w / 2, wormSlimeDark);
            p = q;
        }
    }
    for (int32_t i = 0; i < 7; i++)
    {
        const auto fi = static_cast<float>(i);
        const float a = seed * 1.7F + fi * 2.0F * std::numbers::pi_v<float> / 7.0F;
        const float r = size * (0.42F + 0.1F * std::sin(t * 2.2F + fi * 1.9F));
        DrawCircleV(Vector2{.x = std::cos(a) * size * 0.62F, .y = std::sin(a) * size * 0.62F}, r,
                    (i % 2) != 0 ? wormSlime : wormSlimeDark);
    }
    DrawCircleV(Vector2{}, size * (0.72F + 0.05F * std::sin(t * 3.0F)), Palette::RustbloomAccent);
    const Vector2 look{.x = size * 0.12F * std::sin(t * 0.9F + seed), .y = size * 0.1F * std::cos(t * 1.3F + seed)};
    DrawCircleV(look, size * 0.34F, wormSlimeDark);
    DrawCircleV(look, size * 0.15F, Palette::RustbloomVoid);
}

// The spine between two Wreckworm parts, the infection running down it.
void drawWreckwormGooBridge(Vector2 from, Vector2 to, float fromRadius, float toRadius, float seed)
{
    (void)seed;
    const float dist = Vector2Distance(from, to);
    if (dist < fromRadius * 1.4F || dist > (fromRadius + toRadius) * 2.6F)
    {
        return; // closed up (the plates cover it), or shed and torn apart
    }
    // Stops at the part's steel core: that part may be drawn already, and its core shows its health.
    const Vector2 end = Vector2Lerp(to, from, toRadius * 0.45F / dist);
    DrawLineEx(from, end, fromRadius * 0.42F, wormSteelDark);
    DrawLineEx(from, end, fromRadius * 0.13F, wormSlimeDark);
}

// A gun pushed out of a body segment, aimed at the player. ext 0..1.
void drawWreckwormSegmentGun(Vector2 center, float radius, Vector2 aim, float ext, bool flash)
{
    const float e = 1.0F - (1.0F - ext) * (1.0F - ext) * (1.0F - ext);
    const Vector2 tip = Vector2Add(center, Vector2Scale(aim, radius * wreckwormGunLength * e));
    DrawLineEx(center, tip, radius * 0.34F, wormSteelDark);
    DrawLineEx(Vector2Subtract(tip, Vector2Scale(aim, radius * 0.22F * e)), tip, radius * 0.46F, wormRustLite);
    DrawCircleV(tip, radius * 0.14F * e, Fade(Palette::RustbloomAccent, 0.4F + 0.5F * e));
    if (flash)
    {
        DrawCircleV(tip, radius * 0.26F, Fade(Palette::Crit, 0.85F));
        DrawCircleV(tip, radius * 0.13F, WHITE);
    }
}

// Armoured: a hull chevron pointing up the spine. Bare: the steel core with the slime showing.
// damage 0..1 is its health readout: armour splits open along the spine over a swelling slime core
// and darkens; a bare core withers inside its steel.
void drawWreckwormSegmentShape(Vector2 center, float radius, float seed, Color baseColor,
                               bool armor, float spinDeg, Vector2 spineDir, float damage)
{
    const Vector2 dir = Vector2Length(spineDir) > 0.01F ? spineDir : Vector2{.x = 0, .y = -1};
    const auto tint = [&](Color c) { return ColorLerp(c, baseColor, 0.3F); };
    rlPushMatrix();
    rlTranslatef(center.x, center.y, 0);
    rlRotatef(std::atan2(dir.y, dir.x) * RAD2DEG + spinDeg, 0, 0, 1);
    DrawCircleV(Vector2{}, radius * 0.5F, wormSteelDark);
    if (armor)
    {
        const float r = radius * 1.15F;
        const Color plate = ColorLerp(tint(static_cast<int32_t>(seed) % 2 != 0 ? wormRust : wormRustLite), wormRustDark, damage * 0.55F);
        const float gap = r * 0.5F * damage;
        if (damage > 0)
        {
            DrawCircleV(Vector2{}, r * (0.2F + 0.4F * damage), wormSlimeDark);
            DrawCircleV(Vector2{}, r * (0.1F + 0.36F * damage), Palette::RustbloomAccent);
        }
        for (const float side : {1.0F, -1.0F})
        {
            const Vector2 tip{.x = r * (0.9F - 0.3F * damage), .y = side * gap};
            const Vector2 notch{.x = -r * 0.3F, .y = side * gap};
            const Vector2 shoulder{.x = r * 0.1F, .y = side * r};
            flatTriangle(tip, shoulder, notch, plate);
            flatTriangle(shoulder, Vector2{.x = -r * 0.7F, .y = side * r * 0.85F}, notch, plate);
            const float raised = 1.0F - damage; // the raised middle wears away as the plate splits
            flatTriangle(Vector2{.x = r * (0.5F * raised - 0.05F * damage), .y = side * gap}, Vector2{.x = -r * 0.05F, .y = side * (gap + r * 0.35F * raised)},
                         Vector2{.x = -r * 0.05F, .y = side * gap}, tint(wormRustDark));
        }
    }
    else
    {
        drawWormParasite(radius * (0.34F - 0.2F * damage), 0.25F, seed);
    }
    rlPopMatrix();
}

// Storm Serpent head: stacked hull chevrons pointing where it swims, a ring turning round a dark eye.
void drawStormSerpentHead(Vector2 center, float radius, Color color, Vector2 heading)
{
    const Vector2 f = Vector2Length(heading) > 0.01F ? Vector2Normalize(heading) : Vector2{.x = 0, .y = 1};
    const auto at = [&](float along, float across)
    { return Vector2Add(center, Vector2{.x = (f.x * along - f.y * across) * radius, .y = (f.y * along + f.x * across) * radius}); };
    for (int32_t i = 2; i >= 0; i--)
    {
        const auto fi = static_cast<float>(i);
        const float nose = 1.05F - fi * 0.5F;
        const float w = 0.95F - 0.12F * fi;
        const Color plate = ColorLerp(color, Palette::Void, 0.12F + 0.22F * fi);
        flatTriangle(at(nose, 0), at(nose - 1.1F, w), at(nose - 0.75F, 0), plate);
        flatTriangle(at(nose, 0), at(nose - 1.1F, -w), at(nose - 0.75F, 0), ColorLerp(plate, Palette::Void, 0.18F));
    }
    DrawCircleV(center, radius * 0.4F, ColorLerp(color, Palette::Void, 0.7F));
    plateRing(center, radius * 0.26F, radius * 0.4F, 3, static_cast<float>(GetTime()) * 90.0F, 30.0F, ColorLerp(color, WHITE, 0.35F));
    DrawCircleV(center, radius * 0.16F, Palette::Void);
}

// Head: a salvaged prow in three plates. It opens three ways (nose forward, wings out and back)
// on the slime inside, a strand stretched to each plate. open 0..1.
void drawWreckwormHeadShape(Vector2 center, float radius, float seed, Color color, Vector2 facing, float open)
{
    const Vector2 face = Vector2Length(facing) > 0.01F ? facing : Vector2{.x = 0, .y = -1};
    const float r = radius * 0.85F;
    const auto tint = [&](Color c) { return ColorLerp(c, color, 0.3F); };
    rlPushMatrix();
    rlTranslatef(center.x, center.y, 0);
    rlRotatef(std::atan2(face.y, face.x) * RAD2DEG, 0, 0, 1);
    rlTranslatef(-r * 0.3F, 0, 0);
    const Vector2 c{.x = r * 0.2F, .y = 0};
    rlPushMatrix();
    rlTranslatef(c.x, c.y, 0);
    drawWormParasite(r * (0.34F + 0.3F * open), open, seed);
    rlPopMatrix();
    const Vector2 tip{.x = r * 1.5F, .y = 0};
    const Vector2 rl{.x = -r * 0.8F, .y = -r * 0.9F};
    const Vector2 rr{.x = -r * 0.8F, .y = r * 0.9F};
    const Vector2 notch{.x = -r * 0.45F, .y = 0};
    const Vector2 ml = Vector2Lerp(rl, tip, 0.5F);
    const Vector2 mr = Vector2Lerp(rr, tip, 0.5F);
    const auto piece = [&](Vector2 dir, Vector2 a, Vector2 b, Vector2 d, Color col)
    {
        const Vector2 o = Vector2Scale(dir, r * 0.62F * open);
        const Vector2 pc = Vector2Add(c, o);
        const Vector2 pa = Vector2Add(a, o);
        const Vector2 pb = Vector2Add(b, o);
        const Vector2 pd = Vector2Add(d, o);
        DrawLineEx(c, pc, r * 0.07F * (1.0F - 0.6F * open), wormSlimeDark);
        flatTriangle(pc, pa, pb, col);
        flatTriangle(pc, pb, pd, col);
        const Vector2 g = Vector2Scale(Vector2Add(Vector2Add(pa, pb), Vector2Add(pc, pd)), 0.25F);
        flatTriangle(Vector2Lerp(g, pa, 0.5F), Vector2Lerp(g, pb, 0.55F), Vector2Lerp(g, pd, 0.5F), tint(wormRustDark));
    };
    piece(Vector2{.x = 1, .y = 0}, ml, tip, mr, tint(wormRustLite));
    piece(Vector2Normalize(Vector2{.x = -0.5F, .y = -0.87F}), notch, rl, ml, tint(wormRust));
    piece(Vector2Normalize(Vector2{.x = -0.5F, .y = 0.87F}), mr, rr, notch, tint(wormRust));
    rlPopMatrix();
}

} // namespace DrawDetail
