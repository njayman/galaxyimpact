#include "draw_internal.hpp"

#include <span>

// Enemy silhouettes. Each one is a unit-space outline (+x is forward), filled flat and matte with
// no outline, plus a few parts that say what the Enemy does: a barrel on what shoots, pods on what
// spawns, spikes on what blows up. Only ring plates and spikes carry light and shade.

namespace DrawDetail
{

namespace
{

constexpr float tau = 2.0F * std::numbers::pi_v<float>;

struct Frame
{
    Vector2 center;
    float radius;
    float cosA;
    float sinA;

    [[nodiscard]] auto at(Vector2 unit) const -> Vector2
    {
        return Vector2{.x = center.x + (unit.x * cosA - unit.y * sinA) * radius,
                       .y = center.y + (unit.x * sinA + unit.y * cosA) * radius};
    }
};

auto frameAt(Vector2 center, float radius, float angleRad) -> Frame
{
    return Frame{.center = center, .radius = radius, .cosA = std::cos(angleRad), .sinA = std::sin(angleRad)};
}

// `amount` in -1..1: toward white when lit, toward the void when not. Alpha is kept.
auto shade(Color color, float amount) -> Color
{
    Color out = amount >= 0 ? ColorLerp(color, WHITE, 0.30F * amount) : ColorLerp(color, Palette::Void, -0.50F * amount);
    out.a = color.a;
    return out;
}

void triangle(Vector2 a, Vector2 b, Vector2 c, Color color)
{
    // raylib culls one winding
    if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0)
    {
        std::swap(b, c);
    }
    DrawTriangle(a, b, c, color);
}

// The outline must be star-shaped about `hub` (every edge visible from it). `relief` 0 fills it
// flat; 1 lights each facet, which shows the fan's seams, so only spikes use it.
void facets(const Frame& f, std::span<const Vector2> unit, Color color, Vector2 hub = Vector2{}, float relief = 0)
{
    constexpr Vector2 light{.x = -0.6F, .y = -0.8F};
    const Vector2 c = f.at(hub);
    const size_t n = unit.size();
    for (size_t i = 0; i < n; i++)
    {
        const Vector2 a = f.at(unit[i]);
        const Vector2 b = f.at(unit[(i + 1) % n]);
        const Vector2 out = Vector2Normalize(
            Vector2{.x = (a.x + b.x) / 2 - c.x, .y = (a.y + b.y) / 2 - c.y});
        triangle(c, a, b, relief > 0 ? shade(color, relief * Vector2DotProduct(out, light)) : color);
    }
}

// A ring of lit plates; `gapEvery` > 0 leaves every gapEvery-th plate out, `count` >= 0 draws only the first few.
void facetRing(Vector2 center, float inner, float outer, int32_t plates, float rotDeg, Color color, int32_t gapEvery = 0, int32_t count = -1)
{
    const float step = 360.0F / static_cast<float>(plates);
    for (int32_t i = 0; i < (count >= 0 ? count : plates); i++)
    {
        if (gapEvery > 0 && i % gapEvery == 0)
        {
            continue;
        }
        const float a0 = rotDeg + static_cast<float>(i) * step;
        const float mid = (a0 + step / 2) * DEG2RAD;
        const float lit = std::cos(mid) * -0.6F + std::sin(mid) * -0.8F;
        DrawRing(center, inner, outer, a0 + 1.5F, a0 + step - 1.5F, 3, shade(color, lit));
    }
}

void regular(const Frame& f, int32_t sides, float scale, Color color, float turn = 0)
{
    std::array<Vector2, 12> pts{};
    for (int32_t i = 0; i < sides; i++)
    {
        const float a = turn + static_cast<float>(i) * tau / static_cast<float>(sides);
        pts.at(static_cast<size_t>(i)) = Vector2{.x = std::cos(a) * scale, .y = std::sin(a) * scale};
    }
    facets(f, std::span(pts.data(), static_cast<size_t>(sides)), color);
}

void spikes(const Frame& f, int32_t points, float inner, Color color)
{
    std::array<Vector2, 16> pts{};
    for (int32_t i = 0; i < points * 2; i++)
    {
        const float a = static_cast<float>(i) * tau / static_cast<float>(points * 2);
        const float r = i % 2 == 0 ? 1.15F : inner;
        pts.at(static_cast<size_t>(i)) = Vector2{.x = std::cos(a) * r, .y = std::sin(a) * r};
    }
    facets(f, std::span(pts.data(), static_cast<size_t>(points * 2)), color, Vector2{}, 1.0F);
}

// A lump of rock: eight corners at seeded distances.
void rock(const Frame& f, float seed, Color color)
{
    std::array<Vector2, 8> pts{};
    for (size_t i = 0; i < pts.size(); i++)
    {
        const float a = static_cast<float>(i) * tau / 8.0F;
        const float r = 0.78F + 0.27F * (0.5F + 0.5F * std::sin(seed * 12.9898F + static_cast<float>(i) * 4.37F));
        pts.at(i) = Vector2{.x = std::cos(a) * r, .y = std::sin(a) * r};
    }
    facets(f, pts, color);
}

void barrel(const Frame& f, float length, float halfWidth, Color color)
{
    const std::array<Vector2, 4> pts{Vector2{.x = 0.2F, .y = -halfWidth}, Vector2{.x = length, .y = -halfWidth},
                                     Vector2{.x = length, .y = halfWidth}, Vector2{.x = 0.2F, .y = halfWidth}};
    facets(f, pts, shade(color, -0.5F), Vector2{.x = (0.2F + length) / 2, .y = 0});
}

// A flat dot: a fuse, a core.
void dot(const Frame& f, Vector2 unit, float size, Color color, float alpha)
{
    DrawCircleV(f.at(unit), f.radius * size, Fade(color, alpha));
}

} // namespace

void drawEnemyShape(EnemyShape shape, Vector2 center, float radius, float facingDeg, Color color, float seed)
{
    const auto t = static_cast<float>(GetTime());
    const float alpha = static_cast<float>(color.a) / 255.0F;
    const Frame face = frameAt(center, radius, facingDeg * DEG2RAD);
    const Frame still = frameAt(center, radius, seed);
    const float pulse = 0.5F + 0.5F * std::sin(t * 6.0F + seed);

    switch (shape)
    {
    case EnemyShape::Pod: // Drifter: a disc with a crescent cut toward where it is going
    {
        DrawCircleV(center, radius, color);
        DrawCircleV(face.at(Vector2{.x = -0.3F, .y = 0}), radius * 0.62F, shade(color, -0.55F));
        break;
    }
    case EnemyShape::Dart: // Swarmling: small and sharp
    {
        constexpr std::array<Vector2, 4> hull{Vector2{1.25F, 0}, Vector2{-0.75F, 0.8F}, Vector2{-0.3F, 0},
                                              Vector2{-0.75F, -0.8F}};
        facets(face, hull, color);
        break;
    }
    case EnemyShape::Slab: // Brute: a hard core behind a thick shield, two plates at its back
    {
        regular(face, 6, 0.6F, shade(color, -0.5F));
        DrawRing(center, radius * 0.7F, radius * 1.08F, facingDeg - 58.0F, facingDeg + 58.0F, 14, shade(color, 0.5F));
        for (const float side : {-1.0F, 1.0F})
        {
            const float mid = facingDeg + side * 118.0F;
            DrawRing(center, radius * 0.7F, radius * 0.98F, mid - 46.0F, mid + 46.0F, 12, color);
        }
        dot(face, Vector2{.x = 0.12F, .y = 0}, 0.2F, Palette::Accent, alpha);
        break;
    }
    case EnemyShape::Chevron: // Zigzagger: a swept wing
    {
        constexpr std::array<Vector2, 6> hull{Vector2{0.9F, 0},      Vector2{0.1F, 0.5F},  Vector2{-0.8F, 1.15F},
                                              Vector2{-0.25F, 0},    Vector2{-0.8F, -1.15F}, Vector2{0.1F, -0.5F}};
        facets(face, hull, color);
        break;
    }
    case EnemyShape::Lance: // Charger: three blades in a row, bunching up and springing apart
    {
        const float spread = 0.5F + 0.12F * pulse;
        for (int32_t i = 2; i >= 0; i--)
        {
            const auto fi = static_cast<float>(i);
            const float nose = 1.4F - spread * fi;
            const float width = 0.5F + 0.2F * fi;
            const Color blade = shade(color, 0.7F - 0.65F * fi);
            for (const float side : {-1.0F, 1.0F})
            {
                triangle(face.at(Vector2{.x = nose, .y = 0}), face.at(Vector2{.x = nose - 1.15F, .y = side * width}),
                         face.at(Vector2{.x = nose - 0.75F, .y = 0}), blade);
            }
        }
        break;
    }
    case EnemyShape::Orbiter: // a ring with its own moon
    {
        facetRing(center, radius * 0.55F, radius, 10, t * 40.0F, color);
        DrawCircleV(center, radius * 0.22F, shade(color, 0.6F));
        const float a = t * 3.0F + seed;
        DrawCircleV(Vector2{.x = center.x + std::cos(a) * radius * 1.35F, .y = center.y + std::sin(a) * radius * 1.35F},
                    radius * 0.18F, shade(color, 0.8F));
        break;
    }
    case EnemyShape::Splitter: // two halves, already coming apart
    {
        const float gap = 0.08F + 0.05F * pulse;
        for (const float side : {-1.0F, 1.0F})
        {
            const std::array<Vector2, 4> half{
                Vector2{.x = -0.9F, .y = side * gap}, Vector2{.x = 0.9F, .y = side * gap},
                Vector2{.x = 0.75F, .y = side * 0.95F}, Vector2{.x = -0.75F, .y = side * 0.95F}};
            facets(face, half, color, Vector2{.x = 0, .y = side * 0.5F});
        }
        break;
    }
    case EnemyShape::Turret: // a plinth and a gun
    {
        regular(still, 8, 1.0F, color, tau / 16.0F);
        barrel(face, 1.5F, 0.2F, color);
        regular(face, 6, 0.42F, shade(color, 0.7F));
        break;
    }
    case EnemyShape::LongBarrel: // Sniper, Solar Turret: a needle inside a turning reticle
    {
        constexpr std::array<Vector2, 4> needle{Vector2{1.7F, 0}, Vector2{-0.2F, 0.32F}, Vector2{-0.9F, 0},
                                                Vector2{-0.2F, -0.32F}};
        facets(face, needle, color);
        facetRing(center, radius * 0.72F, radius * 0.9F, 4, t * 35.0F + seed, shade(color, -0.2F), 2);
        break;
    }
    case EnemyShape::ShieldDrone: // a core behind plates
    {
        regular(face, 6, 0.6F, color);
        facetRing(center, radius * 0.82F, radius * 1.05F, 6, t * -30.0F, shade(color, 0.5F));
        break;
    }
    case EnemyShape::Bomb: // Bomber, Cinder Wisp: spikes round a fuse
    {
        spikes(frameAt(center, radius, t * 1.2F + seed), 6, 0.55F, color);
        const float fuse = 0.5F + 0.5F * std::sin(t * 14.0F + seed);
        DrawCircleV(center, radius * 0.3F, Fade(ColorLerp(Palette::Crit, WHITE, fuse), alpha));
        break;
    }
    case EnemyShape::Pincer: // Leech: a ring that is all mouth, snapping
    {
        const float open = 24.0F + 24.0F * pulse;
        DrawRing(center, radius * 0.56F, radius, facingDeg + open, facingDeg + 360.0F - open, 30, color);
        for (const float side : {-1.0F, 1.0F})
        {
            const Frame jaw = frameAt(center, radius, (facingDeg + side * open) * DEG2RAD);
            triangle(jaw.at(Vector2{.x = 0.56F, .y = 0}), jaw.at(Vector2{.x = 1.0F, .y = side * 0.1F}),
                     jaw.at(Vector2{.x = 1.2F, .y = side * -0.55F}), shade(color, 0.7F));
        }
        DrawCircleV(center, radius * 0.3F, shade(color, -0.5F));
        break;
    }
    case EnemyShape::Hive: // Swarm Mother: a body carrying its brood
    {
        regular(still, 8, 0.78F, color);
        for (int32_t i = 0; i < 4; i++)
        {
            const float a = t * 0.6F + seed + static_cast<float>(i) * tau / 4.0F;
            const Frame pod = frameAt(
                Vector2{.x = center.x + std::cos(a) * radius * 0.95F, .y = center.y + std::sin(a) * radius * 0.95F},
                radius * 0.3F, a);
            regular(pod, 5, 1.0F, shade(color, 0.7F));
        }
        break;
    }
    case EnemyShape::Wraith: // Phase Wraith, Null Crawler: never quite all there
    {
        facetRing(center, radius * 0.7F, radius, 8, t * 50.0F, color, 2);
        facetRing(center, radius * 0.3F, radius * 0.55F, 6, t * -70.0F, shade(color, 0.6F), 3);
        break;
    }
    case EnemyShape::Mine: // four spikes and a blinking light
    {
        spikes(frameAt(center, radius, t * 0.5F + seed), 4, 0.6F, color);
        const float blink = std::fmod(t * 1.5F + seed, 1.0F) < 0.25F ? 1.0F : 0.25F;
        dot(still, Vector2{}, 0.2F, Palette::Accent, alpha * blink);
        break;
    }
    case EnemyShape::Rift: // Void Rift: a hole with rings turning round it
    {
        DrawCircleV(center, radius * 0.5F, Fade(Palette::Void, alpha));
        facetRing(center, radius * 0.85F, radius, 9, t * 30.0F, color, 3);
        facetRing(center, radius * 0.6F, radius * 0.75F, 7, t * -55.0F, shade(color, 0.5F), 2);
        facetRing(center, radius * 0.4F, radius * 0.5F, 5, t * 90.0F, shade(color, 0.9F), 2);
        break;
    }
    case EnemyShape::Rockhide: // a stone tortoise: heavy shell plates round a boss of rock, head and feet out
    {
        const Color under = shade(color, -0.95F);
        const Color skin = shade(color, -0.6F);
        DrawCircleV(face.at(Vector2{.x = 1.02F, .y = 0}), radius * 0.26F, skin);
        for (const float side : {-1.0F, 1.0F})
        {
            DrawCircleV(face.at(Vector2{.x = 0.62F, .y = side * 0.78F}), radius * 0.2F, skin);
            DrawCircleV(face.at(Vector2{.x = -0.62F, .y = side * 0.78F}), radius * 0.2F, skin);
        }
        DrawCircleV(center, radius * 0.94F, under);
        for (int32_t i = 0; i < 6; i++)
        {
            const float mid = facingDeg + static_cast<float>(i) * 60.0F;
            DrawRing(center, radius * 0.5F, radius * 0.96F, mid - 26.0F, mid + 26.0F, 2, shade(color, i % 2 == 0 ? 0.1F : -0.25F));
        }
        regular(face, 6, 0.42F, shade(color, 0.5F), tau / 12.0F);
        break;
    }
    case EnemyShape::Shards: // Rock Debris: three broken pieces turning round each other
    {
        for (int32_t i = 0; i < 3; i++)
        {
            const auto fi = static_cast<float>(i);
            const float a = seed + t * 0.35F + fi * tau / 3.0F;
            const float size = radius * (0.56F - 0.09F * fi);
            const Vector2 at{.x = center.x + std::cos(a) * radius * 0.56F, .y = center.y + std::sin(a) * radius * 0.56F};
            const float turn = a * 1.7F + fi;
            regular(frameAt(at, size, turn), 5 - i % 2, 1.0F, shade(color, -0.6F));
            regular(frameAt(Vector2{.x = at.x - size * 0.12F, .y = at.y - size * 0.14F}, size, turn), 5 - i % 2, 0.72F, color);
        }
        break;
    }
    case EnemyShape::CrackedRock: // Rubble Splitter: three pieces held round a hot core, straining apart
    {
        dot(still, Vector2{}, 0.36F, Palette::ShatteredBeltAccent, alpha * (0.6F + 0.4F * pulse));
        const float gap = 0.08F + 0.08F * pulse;
        for (int32_t i = 0; i < 3; i++)
        {
            const auto fi = static_cast<float>(i);
            const Frame piece = frameAt(center, radius, seed + fi * tau / 3.0F);
            const std::array<Vector2, 5> wedge{Vector2{.x = 0.16F + gap, .y = 0}, Vector2{.x = 0.4F + gap, .y = -0.76F},
                                               Vector2{.x = 0.82F + gap, .y = -0.38F}, Vector2{.x = 0.86F + gap, .y = 0.3F},
                                               Vector2{.x = 0.44F + gap, .y = 0.76F}};
            facets(piece, wedge, shade(color, -0.4F + 0.35F * fi), Vector2{.x = 0.55F + gap, .y = 0});
        }
        break;
    }
    case EnemyShape::Golem: // Forgeborn: thick crust plates turning round molten rock
    {
        DrawCircleV(center, radius * 0.84F, Fade(ColorLerp(Palette::SolarForgeHaze, Palette::ElementBurn, 0.35F + 0.65F * pulse), alpha));
        for (int32_t i = 0; i < 5; i++)
        {
            const float mid = seed * RAD2DEG + t * 14.0F + static_cast<float>(i) * 72.0F;
            DrawRing(center, radius * 0.56F, radius * (i % 2 == 0 ? 1.06F : 0.96F), mid - 29.0F, mid + 29.0F, 8, shade(color, i % 2 == 0 ? 0.0F : -0.35F));
        }
        regular(frameAt(center, radius, t * -0.4F), 6, 0.38F, shade(color, -0.6F));
        break;
    }
    case EnemyShape::Comet: // Meteor Chunk: a rock with its fire streaming behind
    {
        const float lick = 0.12F * std::sin(t * 17.0F + seed);
        triangle(face.at(Vector2{.x = 0.1F, .y = 0.82F}), face.at(Vector2{.x = 0.1F, .y = -0.82F}), face.at(Vector2{.x = -1.75F + lick, .y = 0}),
                 Fade(Palette::SolarForgeHaze, alpha));
        triangle(face.at(Vector2{.x = 0.1F, .y = 0.58F}), face.at(Vector2{.x = 0.1F, .y = -0.58F}), face.at(Vector2{.x = -1.3F - lick, .y = 0}),
                 Fade(Palette::ElementBurn, alpha));
        rock(frameAt(center, radius * 0.92F, facingDeg * DEG2RAD), seed, shade(color, -0.55F));
        rock(frameAt(face.at(Vector2{.x = 0.12F, .y = 0}), radius * 0.68F, facingDeg * DEG2RAD), seed, color);
        dot(face, Vector2{.x = 0.32F, .y = 0.18F}, 0.17F, shade(color, -0.7F), 1.0F * alpha);
        dot(face, Vector2{.x = -0.08F, .y = -0.24F}, 0.11F, shade(color, -0.7F), 1.0F * alpha);
        break;
    }
    case EnemyShape::Strafer: // Ricochet Strafer: a ring with fins
    {
        constexpr std::array<Vector2, 3> finA{Vector2{0.2F, 0.85F}, Vector2{-1.1F, 1.3F}, Vector2{-0.5F, 0.7F}};
        constexpr std::array<Vector2, 3> finB{Vector2{0.2F, -0.85F}, Vector2{-0.5F, -0.7F}, Vector2{-1.1F, -1.3F}};
        facets(face, finA, color, Vector2{.x = -0.45F, .y = 0.95F});
        facets(face, finB, color, Vector2{.x = -0.45F, .y = -0.95F});
        facetRing(center, radius * 0.5F, radius * 0.95F, 8, facingDeg, color);
        break;
    }
    case EnemyShape::Crawler: // Vent Crawler: a body on legs
    {
        const Color leg = shade(color, -0.45F);
        for (int32_t i = 0; i < 3; i++)
        {
            const float x = 0.5F - static_cast<float>(i) * 0.5F;
            const float kick = 0.2F * std::sin(t * 12.0F + static_cast<float>(i) * 2.0F + seed);
            for (const float side : {-1.0F, 1.0F})
            {
                DrawLineEx(face.at(Vector2{.x = x, .y = side * 0.3F}),
                           face.at(Vector2{.x = x + kick * side, .y = side * 1.2F}), 1.6F, leg);
            }
        }
        constexpr std::array<Vector2, 4> hull{Vector2{1.1F, 0}, Vector2{0, 0.55F}, Vector2{-1.0F, 0},
                                              Vector2{0, -0.55F}};
        facets(face, hull, color);
        break;
    }
    case EnemyShape::Warden: // Anomaly Warden: a keep with its wards turning
    {
        regular(still, 8, 0.85F, color);
        regular(frameAt(center, radius, t * -0.8F), 4, 0.5F, shade(color, 0.7F));
        facetRing(center, radius * 1.05F, radius * 1.18F, 12, t * 25.0F, color, 3);
        break;
    }
    case EnemyShape::Hacker: // a small core in a turning ring, sending
    {
        regular(still, 6, 0.42F, color);
        facetRing(center, radius * 0.66F, radius * 0.82F, 6, t * -45.0F, color, 3);
        for (int32_t i = 0; i < 2; i++)
        {
            // two arcs leave toward the target, one after the other
            const float phase = std::fmod(t * 0.9F + static_cast<float>(i) * 0.5F, 1.0F);
            const float r = radius * (1.05F + 0.7F * phase);
            DrawRing(center, r, r + radius * 0.1F, facingDeg - 32.0F, facingDeg + 32.0F, 8,
                     Fade(color, alpha * (1.0F - phase)));
        }
        break;
    }
    case EnemyShape::Pylon: // Laser Fence: a post with live emitters
    {
        regular(still, 4, 0.8F, color, tau / 8.0F);
        regular(still, 4, 0.45F, shade(color, -0.6F));
        for (int32_t i = 0; i < 4; i++)
        {
            const float a = seed + static_cast<float>(i) * tau / 4.0F;
            dot(still, Vector2{.x = std::cos(a - seed) * 0.95F, .y = std::sin(a - seed) * 0.95F}, 0.13F, Palette::Crit,
                 alpha * (0.4F + 0.6F * pulse));
        }
        break;
    }
    case EnemyShape::Spore: // Spore Swarmling: a seed in a turning ring of buds
    {
        for (int32_t i = 0; i < 6; i++)
        {
            const float a = t * 1.6F + seed + static_cast<float>(i) * tau / 6.0F;
            DrawCircleV(Vector2{.x = center.x + std::cos(a) * radius, .y = center.y + std::sin(a) * radius}, radius * 0.2F, shade(color, -0.45F));
        }
        DrawCircleV(center, radius * 0.7F, color);
        DrawCircleV(face.at(Vector2{.x = 0.18F, .y = 0}), radius * 0.3F, shade(color, -0.75F));
        break;
    }
    case EnemyShape::Husk: // Husk Sentinel: a wrecked turret, the bloom filling in its missing plates
    {
        const float turn = seed * 40.0F;
        barrel(face, 1.55F, 0.19F, color);
        regular(still, 6, 0.6F, shade(color, -0.55F));
        facetRing(center, radius * 0.68F, radius, 6, turn, color, 3);
        for (const float a : {turn + 30.0F, turn + 210.0F})
        {
            const Vector2 at{.x = center.x + std::cos(a * DEG2RAD) * radius * 0.8F, .y = center.y + std::sin(a * DEG2RAD) * radius * 0.8F};
            DrawCircleV(at, radius * (0.27F + 0.04F * pulse), Fade(Palette::RustbloomAccent, alpha));
        }
        dot(still, Vector2{}, 0.28F, Palette::RustbloomAccent, alpha);
        break;
    }
    case EnemyShape::HiveNode: // a honeycomb whose cells swell in turn
    {
        for (int32_t i = 0; i < 6; i++)
        {
            const float a = seed + static_cast<float>(i) * tau / 6.0F;
            const float swell = 0.5F + 0.5F * std::sin(t * 2.4F - static_cast<float>(i) * tau / 6.0F);
            const Vector2 at{.x = center.x + std::cos(a) * radius * 0.68F, .y = center.y + std::sin(a) * radius * 0.68F};
            regular(frameAt(at, radius, seed), 6, 0.29F + 0.07F * swell, shade(color, -0.6F + 0.7F * swell), tau / 12.0F);
        }
        regular(still, 6, 0.32F, shade(color, -0.75F), tau / 12.0F);
        dot(still, Vector2{}, 0.16F, Palette::Heal, alpha);
        break;
    }
    case EnemyShape::Boarder: // a rust ram split down the middle, green life in the seam
    {
        DrawLineEx(face.at(Vector2{.x = -0.72F, .y = 0}), face.at(Vector2{.x = 0.85F, .y = 0}), radius * 0.34F,
                   Fade(ColorLerp(Palette::RustbloomAccent, WHITE, 0.25F * pulse), alpha));
        const float gap = 0.06F + 0.07F * pulse;
        for (const float side : {-1.0F, 1.0F})
        {
            const std::array<Vector2, 4> half{Vector2{.x = 1.3F, .y = side * gap}, Vector2{.x = -0.35F, .y = side * (0.86F + gap)},
                                              Vector2{.x = -1.0F, .y = side * (0.62F + gap)}, Vector2{.x = -0.6F, .y = side * gap}};
            facets(face, half, color, Vector2{.x = -0.2F, .y = side * (0.4F + gap)});
            triangle(face.at(half.at(1)), face.at(half.at(2)), face.at(half.at(3)), shade(color, -0.55F));
        }
        break;
    }
    case EnemyShape::Carrion: // Carrion Drone: two blades of wing beating round a green eye
    {
        const float beat = 0.5F + 0.5F * std::sin(t * 9.0F + seed);
        for (const float side : {-1.0F, 1.0F})
        {
            const Vector2 shoulder = face.at(Vector2{.x = 0.55F, .y = side * 0.1F});
            const Vector2 elbow = face.at(Vector2{.x = 0.35F, .y = side * 0.85F});
            const Vector2 inner = face.at(Vector2{.x = -0.25F, .y = side * 0.4F});
            triangle(shoulder, elbow, inner, color);
            triangle(elbow, face.at(Vector2{.x = -0.95F, .y = side * (1.25F - 0.45F * beat)}), inner, shade(color, -0.45F));
        }
        DrawCircleV(center, radius * 0.4F, shade(color, -0.75F));
        dot(face, Vector2{.x = 0.06F, .y = 0}, 0.22F, Palette::RustbloomAccent, alpha);
        break;
    }
    case EnemyShape::Cluster:
        break; // drawn by drawClusterEnemyShape
    case EnemyShape::Prism: // Prism Pylon: a cut crystal standing in a turning cradle
        facetRing(center, radius * 0.95F, radius * 1.15F, 6, t * 40.0F, shade(color, -0.35F), 2);
        regular(frameAt(center, radius, t * 0.5F), 4, 0.8F, color);
        regular(frameAt(center, radius, t * -0.8F), 4, 0.4F, shade(color, 0.6F));
        break;
    }
}

// Roaming Boss hulls (the Biome Bosses have their own drawing), in the same matte parts as the
// Enemies, at Boss size: turning rings and plates round a still core.
// damage 0..1 is the HexPlated health readout: its outer plates are shot off one by one and the hex
// under them wears down and darkens.
void drawBossHull(BossShape shape, Vector2 center, Vector2 size, Color color, float damage)
{
    const auto t = static_cast<float>(GetTime());
    const float radius = size.x / 2;
    const float alpha = static_cast<float>(color.a) / 255.0F;
    const Frame still = frameAt(center, radius, 0);
    // A hull as dark as the void would not read: lift it, and give its moving parts a lighter tone.
    const int32_t luma = (color.r * 3 + color.g * 6 + color.b) / 10;
    Color body = luma < 40 ? ColorLerp(color, Palette::StructMid, 0.55F) : color;
    body.a = color.a;
    Color part = luma < 70 ? ColorLerp(body, Palette::StructLight, 0.5F) : shade(color, 0.7F);
    part.a = color.a;
    const Color dark = shade(body, -0.55F);

    switch (shape)
    {
    case BossShape::Saucer: // a hollow disc, something turning in the hole
        regular(still, 12, 1.0F, body);
        DrawCircleV(center, radius * 0.58F, Fade(Palette::Void, alpha));
        facetRing(center, radius * 0.36F, radius * 0.5F, 6, t * -40.0F, part, 2);
        facetRing(center, radius * 1.08F, radius * 1.18F, 16, t * 12.0F, part, 4);
        DrawCircleV(center, radius * 0.14F, part);
        break;
    case BossShape::SpikedRing: // a crown of spikes turning round a plated core
        spikes(frameAt(center, radius * 1.05F, t * 0.5F), 8, 0.74F, part);
        regular(still, 8, 0.8F, body);
        facetRing(center, radius * 0.42F, radius * 0.58F, 8, t * -30.0F, dark, 2);
        regular(frameAt(center, radius, t * 0.8F), 4, 0.26F, part);
        break;
    case BossShape::TwinDome: // two cores on a spar, each in its own ring
    {
        const std::array<Vector2, 4> spar{Vector2{.x = -0.5F, .y = -0.14F}, Vector2{.x = 0.5F, .y = -0.14F},
                                          Vector2{.x = 0.5F, .y = 0.14F}, Vector2{.x = -0.5F, .y = 0.14F}};
        facets(still, spar, dark);
        for (const float side : {-1.0F, 1.0F})
        {
            const Vector2 lobe{.x = center.x + side * radius * 0.5F, .y = center.y};
            regular(frameAt(lobe, radius, 0), 8, 0.4F, body);
            facetRing(lobe, radius * 0.46F, radius * 0.56F, 6, side * t * 45.0F, part, 2);
            DrawCircleV(lobe, radius * 0.14F, part);
        }
        break;
    }
    case BossShape::Crystal: // a shard, with shards circling it
        regular(frameAt(center, radius, t * 0.14F), 6, 0.72F, body);
        regular(frameAt(center, radius, t * -0.3F), 4, 0.34F, part);
        facetRing(center, radius * 0.86F, radius * 1.04F, 6, t * -22.0F, part, 2);
        break;
    case BossShape::HexPlated: // armour: six plates bolted round a hex
    {
        regular(still, 6, 0.74F - 0.12F * damage, ColorLerp(body, dark, 0.6F * damage));
        facetRing(center, radius * 0.84F, radius * 1.0F, 6, -30.0F, part, 0, static_cast<int32_t>(std::ceil(6.0F * (1.0F - damage))));
        regular(still, 6, 0.4F, dark);
        DrawCircleV(center, radius * 0.14F, part);
        break;
    }
    case BossShape::Segment:
        DrawCircleV(center, radius, body);
        DrawCircleV(center, radius * 0.55F, Fade(Palette::StructLight, 0.3F * alpha));
        break;
    }
}

// The Fortress: a hex core behind three thick front plates turned to `facingDeg`. The back is bare,
// with a lit vent: that is where to hit it. `flash` lights the plates when they stop a shot.
void drawFortressHull(Vector2 center, Vector2 size, Color color, float facingDeg, bool armoured, float flash)
{
    const float radius = size.x / 2;
    const auto t = static_cast<float>(GetTime());
    const Frame still = frameAt(center, radius, facingDeg * DEG2RAD);
    const int32_t luma = (color.r * 3 + color.g * 6 + color.b) / 10;
    Color body = luma < 40 ? ColorLerp(color, Palette::StructMid, 0.55F) : color;
    body.a = color.a;
    const Color plate = ColorLerp(ColorLerp(body, Palette::StructLight, 0.45F), WHITE, flash);
    regular(still, 6, 0.8F, body);
    regular(still, 6, 0.46F, shade(body, -0.55F));
    for (const float side : {-1.0F, 1.0F}) // shoulder blocks the plates ride on
    {
        DrawRing(center, radius * 0.62F, radius * 0.84F, facingDeg + side * 62.0F - 16.0F, facingDeg + side * 62.0F + 16.0F, 6, shade(body, -0.3F));
    }
    dot(still, Vector2{.x = -0.62F, .y = 0}, 0.2F + 0.03F * std::sin(t * 4.0F), Palette::Charge, static_cast<float>(color.a) / 255.0F);
    if (!armoured)
    {
        return;
    }
    for (int32_t i = -1; i <= 1; i++)
    {
        const float a = facingDeg + static_cast<float>(i) * 50.0F;
        DrawRing(center, radius * 0.92F, radius * 1.24F, a - 23.0F, a + 23.0F, 8, plate);
        DrawRing(center, radius * 0.92F, radius * 1.0F, a - 23.0F, a + 23.0F, 8, shade(plate, -0.4F));
    }
}

// Elite Hazards, in the same matte parts as the Enemies. The Warlord drives the swarm on: a
// crown of spikes turning fast round a hard core. The Suppressor damps the ship's weapons: two
// broken rings turning against each other, closing on a still core. `body` is the biome-tinted
// hull colour, `signal` the role's colour.
void drawEliteHazardShape(EliteHazardRole role, Vector2 center, float radius, Color body, Color signal)
{
    const auto t = static_cast<float>(GetTime());
    const Frame still = frameAt(center, radius, 0);
    if (role == EliteHazardRole::Warlord)
    {
        spikes(frameAt(center, radius * 1.05F, t * 1.6F), 8, 0.78F, signal);
        regular(still, 6, 0.74F, body);
        regular(frameAt(center, radius, t * -0.9F), 4, 0.4F, signal);
        return;
    }
    facetRing(center, radius * 1.08F, radius * 1.28F, 8, t * 40.0F, signal, 2);
    facetRing(center, radius * 0.8F, radius * 0.98F, 6, t * -60.0F, shade(signal, -0.3F), 3);
    regular(still, 8, 0.7F, body);
    DrawCircleV(center, radius * 0.26F, signal);
}

// The reach of a Hazard's aura: a slow ring of dashes, not a hard line.
void drawEliteHazardAura(Vector2 center, float radius, Color signal, float turn)
{
    const auto t = static_cast<float>(GetTime());
    constexpr int32_t dashes = 36;
    for (int32_t i = 0; i < dashes; i += 2)
    {
        const float a0 = t * turn + static_cast<float>(i) * 360.0F / dashes;
        DrawRing(center, radius - 1.5F, radius + 1.5F, a0, a0 + 360.0F / dashes, 4, Fade(signal, 0.22F));
    }
}

} // namespace DrawDetail
