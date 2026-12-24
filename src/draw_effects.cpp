#include "draw_internal.hpp"

#include <numbers>
#include <span>

namespace DrawDetail
{
// raylib culls one winding, so order the corners first.
void flatTriangle(Vector2 a, Vector2 b, Vector2 c, Color color)
{
    if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0)
    {
        std::swap(b, c);
    }
    DrawTriangle(a, b, c, color);
}

// A tentacle as one plated limb: a smooth curve through the points, narrowing from rootWidth to
// tipWidth and ending in a point. Flat chevron plates point toward the tip (the mantle's motif), laid
// edge to edge in two shades, no lines between them. `tip`, when given, colours the last plate.
void drawChain(std::span<const Vector2> pts, float rootWidth, float tipWidth, Color light, Color dark, Color tip)
{
    if (pts.size() < 2)
    {
        return;
    }
    // The curve, resampled finely, with the distance walked at each sample.
    constexpr size_t perSpan = 5;
    static std::vector<Vector2> curve; // ponytail: scratch reused between calls, drawing is single-threaded
    static std::vector<float> walked;
    curve.assign(1, pts.front());
    walked.assign(1, 0.0F);
    for (size_t i = 0; i + 1 < pts.size(); i++)
    {
        const Vector2 before = pts[i > 0 ? i - 1 : 0];
        const Vector2 after = pts[std::min(i + 2, pts.size() - 1)];
        for (size_t k = 1; k <= perSpan; k++)
        {
            const Vector2 p = GetSplinePointCatmullRom(before, pts[i], pts[i + 1], after,
                                                       static_cast<float>(k) / static_cast<float>(perSpan));
            const float step = Vector2Distance(curve.back(), p);
            if (step > 0.01F)
            {
                curve.push_back(p);
                walked.push_back(walked.back() + step);
            }
        }
    }
    const float total = walked.back();
    if (total < 1.0F)
    {
        return;
    }
    const float point = std::min(total, tipWidth * 1.6F); // the length that closes to a point
    const auto width = [&](float s) { return std::max(2.0F, std::lerp(rootWidth, tipWidth, s / total)); };
    const auto half = [&](float s) { return width(s) * 0.5F * std::min(1.0F, (total - s) / point); };
    // The point `s` along the limb, `across` half-widths off its centre line.
    const auto at = [&](float s, float across)
    {
        s = std::clamp(s, 0.0F, total);
        const auto next = std::upper_bound(walked.begin() + 1, walked.end() - 1, s);
        const auto i = static_cast<size_t>(next - walked.begin());
        const auto along = [&](size_t k)
        { return Vector2Normalize(Vector2Subtract(curve[std::min(k + 1, curve.size() - 1)], curve[k > 0 ? k - 1 : 0])); };
        const float f = (s - walked[i - 1]) / (walked[i] - walked[i - 1]);
        const Vector2 dir = Vector2Normalize(Vector2Lerp(along(i - 1), along(i), f));
        return Vector2Add(Vector2Lerp(curve[i - 1], curve[i], f), Vector2Scale(Vector2{.x = -dir.y, .y = dir.x}, across * half(s)));
    };
    const auto quad = [](Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color)
    {
        flatTriangle(a, b, c, color);
        flatTriangle(a, c, d, color);
    };

    // Two close shades: `dark` itself is too strong a stripe on a limb this wide.
    const Color shade = ColorLerp(light, dark, 0.5F);
    // Plates are laid edge to edge, never over each other, so a faded limb stays even.
    float s = 0;
    for (int32_t count = 0; s < total && count < 200; count++)
    {
        const float w = width(s);
        const float length = std::max(9.0F, w * 0.95F); // no shorter, or a thin limb turns to beads
        const bool last = s + length * 1.4F >= total;
        const float end = last ? total : s + length;
        const float lead = w * 0.4F; // how far the chevron runs ahead on the centre line
        const Color band = (count % 2) == 0 ? light : shade;
        const Color color = last && tip.a > 0 ? tip : band;
        for (const float side : {-1.0F, 1.0F})
        {
            const float from = count == 0 ? s : s + lead;
            quad(at(from, 0), at(s, side), at(end, side), at(end + width(end) * 0.4F, 0), color);
        }
        s = end;
    }
}

// Flat plates in a ring with `gapDeg` between them: the turning-ring motif.
void plateRing(Vector2 center, float inner, float outer, int32_t plates, float rotDeg, float gapDeg, Color color)
{
    const float step = 360.0F / static_cast<float>(plates);
    const int32_t segments = std::max(4, static_cast<int32_t>(step / 6.0F));
    for (int32_t i = 0; i < plates; i++)
    {
        const float a0 = rotDeg + static_cast<float>(i) * step;
        DrawRing(center, inner, outer, a0 + gapDeg / 2, a0 + step - gapDeg / 2, segments, color);
    }
}

// A shield dash: the shield is pressed into a bow plate ahead of the ship, plates of it slide back
// round both sides of the hull and thin out, and a broken ring spins round it all.
void drawShieldDash(Vector2 center, float radius, Vector2 dir)
{
    const auto t = static_cast<float>(GetTime());
    const float heading = std::atan2(dir.y, dir.x) * RAD2DEG;
    for (int32_t k = 0; k < 3; k++)
    {
        const float u = std::fmod(t * 2.8F + static_cast<float>(k) / 3.0F, 1.0F);
        const float inner = radius * (1.4F + 0.3F * u);
        const float at = 48.0F + 105.0F * u;
        const Color plate = Fade(Palette::Shield, std::min(1.0F, u * 6.0F) * (1.0F - u * u));
        for (const float side : {-1.0F, 1.0F})
        {
            const float mid = heading + side * at;
            DrawRing(center, inner, inner + radius * 0.4F * (1.0F - 0.7F * u), mid - 17.0F, mid + 17.0F, 10, plate);
        }
    }
    const Vector2 bow = Vector2Add(center, Vector2Scale(dir, radius * 0.5F));
    DrawRing(bow, radius * 1.3F, radius * 1.75F, heading - 58.0F, heading + 58.0F, 28, Palette::Shield);
    DrawRing(bow, radius * 1.3F, radius * 1.48F, heading - 40.0F, heading + 40.0F, 24, ColorLerp(Palette::Shield, WHITE, 0.6F));
    plateRing(center, radius * 2.15F, radius * 2.35F, 3, t * 420.0F, 70.0F, Fade(Palette::Crit, 0.7F));
}

// Before a shield-dash strike: broken rings close in on the ship.
void drawShieldGather(Vector2 center, float radius, float progress)
{
    const auto t = static_cast<float>(GetTime());
    const float p = std::clamp(progress, 0.0F, 1.0F);
    for (int32_t k = 0; k < 2; k++)
    {
        const float r = radius * (2.0F + (5.0F + 2.5F * static_cast<float>(k)) * (1.0F - p) * (1.0F - p));
        plateRing(center, r, r + radius * 0.3F, 3 + k, t * (k == 0 ? 260.0F : -200.0F), 40.0F,
                  Fade(k == 0 ? Palette::Shield : Palette::Crit, 0.8F * std::min(1.0F, p * 4.0F)));
    }
}

// A tear in space: a black disc inside broken rings turning against each other.
void drawTearPortal(Vector2 center, float radius, float open)
{
    const float r = radius * std::clamp(open, 0.0F, 1.0F);
    if (r < 1.0F)
    {
        return;
    }
    const auto t = static_cast<float>(GetTime());
    DrawCircleV(center, r * 1.5F, Fade(Palette::PunctumHaze, 0.08F));
    plateRing(center, r * 1.24F, r * 1.36F, 5, t * -35.0F, 22.0F, ColorLerp(Palette::PunctumHaze, Palette::Void, 0.5F));
    plateRing(center, r * 1.05F, r * 1.17F, 3, t * 60.0F, 40.0F, Palette::PunctumHaze);
    DrawCircleV(center, r, BLACK);
    plateRing(center, r * 0.52F, r * 0.6F, 4, t * -90.0F, 50.0F, Fade(Palette::ElementFreeze, 0.45F));
}

// Energy gathering before a beam: broken rings close in on `at`, motes are drawn in along
// spirals, and a core swells. As the aim freezes (`lock`) the rings spin up and the core whitens.
void drawBeamCharge(Vector2 at, float radius, float progress, float lock, Color color)
{
    const auto t = static_cast<float>(GetTime());
    for (int32_t i = 0; i < 3; i++)
    {
        const auto fi = static_cast<float>(i);
        const float r = radius * (3.4F - 2.2F * progress) * (1.0F - 0.24F * fi);
        plateRing(at, r, r + radius * 0.14F, 3 + i, t * (70.0F + 40.0F * fi) * ((i % 2) != 0 ? -1.0F : 1.0F) * (1.0F + 3.0F * lock),
                  40.0F, Fade(color, 0.15F + 0.55F * progress));
    }
    for (int32_t k = 0; k < 14; k++)
    {
        const auto fk = static_cast<float>(k);
        const float u = std::fmod(t * 0.9F + fk / 14.0F + hashNoise(fk * 3.3F), 1.0F); // 0 far .. 1 arrived
        const float a = fk * 0.449F + u * 2.6F;
        const float dist = radius * (4.4F * (1.0F - u) + 0.5F);
        DrawPoly(Vector2Add(at, Vector2{.x = std::cos(a) * dist, .y = std::sin(a) * dist}), 4, radius * 0.12F * (0.4F + u), a * RAD2DEG,
                 Fade(ColorLerp(color, WHITE, 0.3F), u * progress));
    }
    DrawCircleV(at, radius * (0.25F + 0.5F * progress) * (1.0F + 0.08F * lock * std::sin(t * 40.0F)), ColorLerp(color, WHITE, 0.6F * lock));
}

// A polyline from `from` to `to` that bends sideways by `amp` (zero at both ends), so a beam or
// lane reads as energy rather than a ruler.
void drawWavyLine(Vector2 from, Vector2 to, float amp, float phase, float thickness, Color color)
{
    const Vector2 span = Vector2Subtract(to, from);
    const float len = Vector2Length(span);
    if (len < 1.0F)
    {
        return;
    }
    const Vector2 dir = Vector2Scale(span, 1.0F / len);
    const Vector2 side{.x = -dir.y, .y = dir.x};
    constexpr int32_t segments = 28;
    Vector2 prev = from;
    for (int32_t i = 1; i <= segments; i++)
    {
        const float f = static_cast<float>(i) / static_cast<float>(segments);
        const float bend = std::sin(f * 10.0F * std::numbers::pi_v<float> / 2.0F + phase) *
                           std::sin(f * std::numbers::pi_v<float>) * amp;
        const Vector2 point = Vector2Add(Vector2Add(from, Vector2Scale(span, f)), Vector2Scale(side, bend));
        DrawLineEx(prev, point, thickness, color);
        prev = point;
    }
}

// A flat bar with round ends, one even shade.
void flatCapsule(Vector2 from, Vector2 to, float half, Color color)
{
    const Vector2 span = Vector2Subtract(to, from);
    const float heading = std::atan2(span.y, span.x) * RAD2DEG;
    DrawLineEx(from, to, half * 2.0F, color);
    DrawCircleSector(from, half, heading + 90.0F, heading + 270.0F, 20, color);
    DrawCircleSector(to, half, heading - 90.0F, heading + 90.0F, 20, color);
}

// Attack warnings, all in one language: the area that will be hit as a flat dim shape, filled by a
// stronger shade as the hit nears. Full means now. No outlines. `locked` (the aim is frozen) pulses.
void drawDangerLane(Vector2 from, Vector2 to, float half, float progress, bool locked, Color color)
{
    const float pulse = locked ? 0.08F * (0.5F + 0.5F * std::sin(static_cast<float>(GetTime()) * 18.0F)) : 0.0F;
    flatCapsule(from, to, half, Fade(color, 0.17F + pulse));
    flatCapsule(from, Vector2Lerp(from, to, std::clamp(progress, 0.0F, 1.0F)), half, Fade(color, 0.28F));
}

void drawDangerCircle(Vector2 center, float radius, float progress, Color color)
{
    DrawCircleV(center, radius, Fade(color, 0.14F));
    DrawCircleV(center, radius * std::clamp(progress, 0.0F, 1.0F), Fade(color, 0.26F));
}

void drawDangerFan(Vector2 center, float radius, float from, float to, float progress, Color color)
{
    const auto sector = [&](float a, float b, float alpha)
    { DrawCircleSector(center, radius, std::min(a, b) * RAD2DEG, std::max(a, b) * RAD2DEG, 48, Fade(color, alpha)); };
    sector(from, to, 0.14F);
    sector(from, from + (to - from) * std::clamp(progress, 0.0F, 1.0F), 0.26F);
}

// A wave racing outward: a flat band, strongest shade at its edge, where it hits.
void drawDangerWave(Vector2 center, float radius, float fade, Color color)
{
    DrawRing(center, std::max(0.0F, radius - 46.0F), std::max(0.0F, radius - 16.0F), 0, 360, 72, Fade(color, 0.22F * fade));
    DrawRing(center, std::max(0.0F, radius - 16.0F), radius, 0, 360, 72, Fade(color, 0.75F * fade));
}

// A beam from `from` to `to`: three flat bands, plates racing down it, ragged teeth flicking off
// its edges, and rings thrown off where it leaves. It snaps open, holds, and pinches shut.
void drawBeam(Vector2 from, Vector2 to, float width, float life, Color color)
{
    const auto t = static_cast<float>(GetTime());
    const float length = Vector2Distance(from, to);
    if (length < 1.0F)
    {
        return;
    }
    const float shape = life < 0 ? 1.0F : std::min(std::clamp(life / 0.12F, 0.0F, 1.0F), std::clamp((1.0F - life) / 0.25F, 0.0F, 1.0F));
    const float w = width * shape * (1.0F + 0.08F * std::sin(t * 45.0F));
    if (w < 0.5F)
    {
        return;
    }
    const Vector2 dir = Vector2Scale(Vector2Subtract(to, from), 1.0F / length);
    const float heading = std::atan2(dir.y, dir.x) * RAD2DEG;
    const Color hot = ColorLerp(color, WHITE, 0.7F);
    // Round-capped glow, then a wavy core whose ends are round, not cut off.
    const float phase = t * 14.0F;
    drawWavyLine(from, to, w * 0.25F, phase, w * 2.4F, Fade(color, 0.12F));
    drawWavyLine(from, to, w * 0.15F, phase, w * 1.3F, Fade(color, 0.5F));
    drawWavyLine(from, to, w * 0.08F, phase, w * 0.55F, hot);
    DrawCircleV(to, w * 1.2F, Fade(color, 0.12F));
    DrawCircleV(to, w * 0.65F, Fade(color, 0.5F));
    DrawCircleV(to, w * 0.3F, hot);
    // plates racing down the core
    constexpr float spacing = 96.0F;
    const float plateStart = std::fmod(t * 1700.0F, spacing);
    for (int32_t di = 0; plateStart + static_cast<float>(di) * spacing < length; di++)
    {
        const float d = plateStart + static_cast<float>(di) * spacing;
        DrawPoly(Vector2Add(from, Vector2Scale(dir, d)), 4, w * 0.5F, heading, Fade(WHITE, 0.6F));
    }
    // rings thrown off the muzzle
    for (int32_t k = 0; k < 2; k++)
    {
        const float u = std::fmod(t * 2.6F + static_cast<float>(k) * 0.5F, 1.0F);
        const float r = w * (1.0F + 2.6F * u);
        plateRing(from, r, r + w * 0.25F, 4, t * 220.0F + static_cast<float>(k) * 45.0F, 30.0F, Fade(color, 1.0F - u));
    }
    DrawCircleV(from, w * 1.05F, hot);
    DrawCircleV(from, w * 2.4F, Fade(color, 0.12F));
}

void drawFluidBlob(Vector2 center, float radius, Color color, float seed, Vector2 trailDir)
{
    const float dirLen = Vector2Length(trailDir);
    const Vector2 dir =
        dirLen > 0.01F ? Vector2Scale(trailDir, 1.0F / dirLen) : Vector2{.x = 0, .y = -1};
    const Vector2 perp{.x = -dir.y, .y = dir.x};

    DrawCircleV(center, radius, color);

    constexpr int32_t notchCount = 5;
    for (int32_t i = 0; i < notchCount; i++)
    {
        const float frac = static_cast<float>(i) / static_cast<float>(notchCount - 1) - 0.5F;
        const float notchSeed = seed * 9.0F + static_cast<float>(i) * 7.0F;
        const float notchRadius = radius * (0.22F + hashNoise(notchSeed) * 0.3F);
        const Vector2 edge =
            Vector2Add(center, Vector2Add(Vector2Scale(dir, -radius * 0.75F),
                                          Vector2Scale(perp, frac * radius * 1.7F)));
        DrawCircleV(edge, notchRadius, ColorLerp(color, Palette::Void, 0.6F));
    }

    DrawCircleV(Vector2Add(center, Vector2Scale(perp, -radius * 0.3F)), radius * 0.22F,
                Fade(WHITE, 0.55F));
    DrawCircleV(Vector2Add(center, Vector2{.x = radius * 0.15F, .y = -radius * 0.15F}),
                radius * 0.12F, Fade(WHITE, 0.4F));

    constexpr int32_t dripCount = 3;
    for (int32_t i = 0; i < dripCount; i++)
    {
        const float dripSeed = seed * 5.0F + static_cast<float>(i) * 11.0F;
        const float dist =
            radius * (1.3F + static_cast<float>(i) * 0.6F + hashNoise(dripSeed) * 0.3F);
        const float side = (hashNoise(dripSeed + 1.0F) - 0.5F) * radius * 0.8F;
        const Vector2 dripPos =
            Vector2Add(center, Vector2Add(Vector2Scale(dir, -dist), Vector2Scale(perp, side)));
        DrawCircleV(dripPos, radius * (0.14F - static_cast<float>(i) * 0.02F),
                    Fade(color, 0.6F - static_cast<float>(i) * 0.15F));
    }
}

void drawWormholeMouth(Vector2 position, WormholeFacing facing, float radius, Color rim)
{
    DrawCircleV(position, radius, Fade(rim, 0.25F));
    DrawRing(position, radius - 4, radius, static_cast<float>(GetTime()) * 60,
             static_cast<float>(GetTime()) * 60 + 300, 24, rim);
    DrawCircleLines(static_cast<int32_t>(position.x), static_cast<int32_t>(position.y), radius,
                    Fade(Palette::Haze, 0.6F));

    const Vector2 dir = wormholeFacingVector(facing);
    const Vector2 tip = Vector2Add(position, Vector2Scale(dir, radius + 12));
    const Vector2 perp{.x = -dir.y, .y = dir.x};
    const Vector2 base = Vector2Add(position, Vector2Scale(dir, radius - 2));
    DrawTriangle(tip, Vector2Add(base, Vector2Scale(perp, 6)),
                 Vector2Subtract(base, Vector2Scale(perp, 6)), Palette::Crit);
}

} // namespace DrawDetail
