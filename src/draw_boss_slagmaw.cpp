#include "draw_internal.hpp"

#include "rlgl.h"
#include <numbers>

namespace DrawDetail
{
void drawMeteorBossShape(Vector2 center, float radius, int32_t seed, Color baseColor)
{
    const auto t = static_cast<float>(GetTime());
    const auto seedF = static_cast<float>(seed);

    const float glowPulse = 0.85F + 0.15F * std::sin(t * 2.4F + seedF);
    DrawCircleV(center, radius * 1.5F * glowPulse, Fade(Palette::ElementBurn, 0.16F));
    DrawCircleV(center, radius * 1.25F * glowPulse, Fade(Palette::ElementBurn, 0.26F));

    constexpr int32_t vertexCount = 16;
    std::array<Vector2, vertexCount> verts{};
    for (int32_t i = 0; i < vertexCount; i++)
    {
        const float angle = static_cast<float>(i) * (360.0F / vertexCount) * DEG2RAD;
        const float noise = hashNoise(seedF * 7.3F + static_cast<float>(i) * 2.9F);
        const float r = radius * (0.76F + noise * 0.34F);
        verts.at(static_cast<size_t>(i)) =
            Vector2Add(center, Vector2{.x = std::cos(angle) * r, .y = std::sin(angle) * r});
    }
    for (int32_t i = 0; i < vertexCount; i++)
    {
        DrawTriangle(center, verts.at(static_cast<size_t>((i + 1) % vertexCount)),
                     verts.at(static_cast<size_t>(i)), ColorLerp(baseColor, Palette::Void, 0.45F));
    }

    for (int32_t i = 0; i < vertexCount; i++)
    {
        const Vector2 innerA = Vector2Lerp(center, verts.at(static_cast<size_t>(i)), 0.8F);
        const Vector2 innerB =
            Vector2Lerp(center, verts.at(static_cast<size_t>((i + 1) % vertexCount)), 0.8F);
        DrawTriangle(center, innerB, innerA, ColorLerp(baseColor, Palette::Void, 0.22F));
    }

    constexpr int32_t craterCount = 8;
    for (int32_t i = 0; i < craterCount; i++)
    {
        const float cs = seedF * 13.0F + static_cast<float>(i) * 53.0F;
        const float craterAngle = hashNoise(cs) * 2.0F * std::numbers::pi_v<float>;
        const float craterDist = hashNoise(cs + 3.1F) * radius * 0.62F;
        const float craterRadius = radius * (0.07F + hashNoise(cs + 5.0F) * 0.13F);
        const Vector2 craterPos =
            Vector2Add(center, Vector2{.x = std::cos(craterAngle) * craterDist,
                                       .y = std::sin(craterAngle) * craterDist});

        DrawCircleV(craterPos, craterRadius, ColorLerp(baseColor, Palette::Void, 0.55F));
        DrawCircleV(craterPos, craterRadius * 0.42F,
                    Fade(ColorLerp(baseColor, Palette::Void, 0.75F), 0.85F));
    }

    constexpr int32_t flameCount = 30;
    for (int32_t i = 0; i < flameCount; i++)
    {
        const float flameSeed = seedF * 5.1F + static_cast<float>(i) * 17.0F;
        const float angle = hashNoise(flameSeed) * 2.0F * std::numbers::pi_v<float>;
        const float dist = hashNoise(flameSeed + 1.7F) * radius * 0.92F;
        const Vector2 base =
            Vector2Add(center, Vector2{.x = std::cos(angle) * dist, .y = std::sin(angle) * dist});
        const float bob = 0.5F + 0.5F * std::sin(t * 8.0F + flameSeed);
        const Vector2 tip{.x = base.x + std::sin(t * 11.0F + flameSeed) * 3.0F,
                          .y = base.y - (5.0F + bob * 9.0F)};
        const Color flameColor =
            bob > 0.6F ? Palette::ElementBurn : ColorLerp(Palette::ElementBurn, YELLOW, 0.5F);
        DrawTriangle(Vector2{.x = base.x - 3, .y = base.y}, tip,
                     Vector2{.x = base.x + 3, .y = base.y}, Fade(flameColor, 0.8F));
    }
}

void drawComet(const BossProjectile& projectile)
{
    const Color tint = projectile.fromPlayer ? Palette::Shield : Palette::BossHoming;
    const float speed = Vector2Length(projectile.velocity);
    Vector2 tailDir{.x = 0, .y = -1};
    if (speed > 0)
    {
        tailDir = Vector2Scale(projectile.velocity, -1 / speed);
    }

    constexpr int segments = 5;
    for (int i = segments; i >= 1; i--)
    {
        const float frac = static_cast<float>(i) / segments;
        const Vector2 segPos =
            Vector2Add(projectile.position,
                       Vector2Scale(tailDir, projectile.radius * 2 * static_cast<float>(i)));
        DrawCircleV(segPos, projectile.radius * (1 - frac * 0.6F),
                    Fade(tint, 0.5F * (1 - frac)));
    }

    DrawCircleV(projectile.position, projectile.radius, Fade(Palette::Haze, 0.9F));
    DrawCircleV(projectile.position, projectile.radius * 0.6F, tint);
}

void drawMeteorProjectile(const BossProjectile& projectile)
{
    drawSlagGob(projectile.position, projectile.radius, projectile.velocity);
}

// Slag gob: a jagged basalt crust round a molten gold core, a short ember streak behind.
void drawSlagGob(Vector2 position, float radius, Vector2 velocity)
{
    constexpr Color gold{.r = 255, .g = 188, .b = 72, .a = 255};
    const float speed = Vector2Length(velocity);
    const Vector2 back = speed > 0.01F ? Vector2Scale(velocity, -1.0F / speed) : Vector2{.x = 0, .y = 1};
    DrawLineEx(position, Vector2Add(position, Vector2Scale(back, radius * 3.2F)), radius * 1.1F,
               Fade(Palette::ElementBurn, 0.25F));
    DrawLineEx(position, Vector2Add(position, Vector2Scale(back, radius * 1.8F)), radius * 0.6F, Fade(gold, 0.35F));
    constexpr int32_t sides = 6;
    const float spin = static_cast<float>(GetTime()) * 3.0F + position.x * 0.05F;
    std::array<Vector2, sides> verts{};
    for (int32_t i = 0; i < sides; i++)
    {
        const float a = spin + static_cast<float>(i) * 2.0F * std::numbers::pi_v<float> / sides;
        const float r = radius * (0.85F + 0.25F * hashNoise(static_cast<float>(i) * 3.7F + 1.3F));
        verts.at(static_cast<size_t>(i)) = Vector2Add(position, Vector2{.x = std::cos(a) * r, .y = std::sin(a) * r});
    }
    const Color crust = ColorLerp(Palette::SolarForgeAccent, Palette::Void, 0.75F);
    for (int32_t i = 0; i < sides; i++)
    {
        DrawTriangle(position, verts.at(static_cast<size_t>((i + 1) % sides)), verts.at(static_cast<size_t>(i)), crust);
    }
    DrawCircleV(position, radius * 0.55F, gold);
    DrawCircleV(position, radius * 0.25F, ColorLerp(gold, WHITE, 0.6F));
}

// Devour's inhale: a faint gold wedge with streaks flowing down it into the maw.
// Magma Ram pools: a dark crust ring round molten slag, cooling as it fades, bubbling.
void drawMagmaPools(const GameplayState& run)
{
    constexpr Color gold{.r = 255, .g = 188, .b = 72, .a = 255};
    const auto t = static_cast<float>(GetTime());
    for (const auto& pool : run.magmaPools)
    {
        const float f = std::clamp(pool.life / magmaPoolLife, 0.0F, 1.0F);
        const float r = magmaPoolRadius;
        DrawCircleV(pool.position, r, Fade(ColorLerp(Palette::SolarForgeAccent, Palette::Void, 0.8F), 0.75F * f));
        DrawCircleV(pool.position, r * 0.8F, Fade(Palette::ElementBurn, 0.55F * f));
        DrawCircleV(pool.position, r * 0.45F, Fade(gold, 0.5F * f));
        for (int32_t k = 0; k < 3; k++)
        {
            const auto kf = static_cast<float>(k);
            const float phase = std::fmod(t * 1.2F + hashNoise(pool.position.x * 0.01F + kf), 1.0F);
            const float a =
                hashNoise(pool.position.y * 0.01F + kf * 3.0F) * 2.0F * std::numbers::pi_v<float>;
            const Vector2 bubble = Vector2Add(pool.position, Vector2{.x = std::cos(a) * r * 0.5F, .y = std::sin(a) * r * 0.5F});
            DrawCircleLines(static_cast<int32_t>(bubble.x), static_cast<int32_t>(bubble.y), r * 0.08F * (0.5F + phase),
                            Fade(gold, (1.0F - phase) * 0.8F * f));
        }
    }
}

// Solar Forge lava chunk: an angular basalt crust, lit per facet, split by glowing lava seams
// that meet at a molten core, over a faint heat halo, shedding a few embers behind it.
void drawLavaChunk(Vector2 center, float radius, float seed, Vector2 velocity)
{
    const auto t = static_cast<float>(GetTime());
    constexpr int32_t sides = 7;
    const float spin = seed * 3.0F + t * 0.4F;
    std::array<Vector2, sides> verts{};
    for (int32_t i = 0; i < sides; i++)
    {
        const float a = spin + static_cast<float>(i) * 2.0F * std::numbers::pi_v<float> / sides;
        const float r = radius * (0.8F + 0.25F * hashNoise(seed * 7.0F + static_cast<float>(i)));
        verts.at(static_cast<size_t>(i)) = Vector2Add(center, Vector2{.x = std::cos(a) * r, .y = std::sin(a) * r});
    }

    const float pulse = 0.5F + 0.5F * std::sin(t * 2.2F + seed * 5.0F);
    DrawCircleV(center, radius * 1.2F, Fade(Palette::SolarForgeHaze, 0.12F + 0.06F * pulse));

    // Embers: a few small sparks scattered behind the travel direction, flickering.
    const float speed = Vector2Length(velocity);
    const Vector2 back = speed > 0.01F ? Vector2Scale(velocity, -1.0F / speed) : Vector2{.x = 0, .y = 1};
    const Vector2 side{.x = -back.y, .y = back.x};
    for (int32_t i = 0; i < 4; i++)
    {
        const auto k = static_cast<float>(i);
        const float life = std::fmod(t * 1.3F + hashNoise(seed + k) * 4.0F, 1.0F);
        const Vector2 pos = Vector2Add(
            center, Vector2Add(Vector2Scale(back, radius * (1.0F + life * 1.6F)),
                               Vector2Scale(side, (hashNoise(seed * 3.0F + k) - 0.5F) * radius * 1.6F)));
        DrawRectangleV(Vector2Subtract(pos, Vector2{.x = 1.5F, .y = 1.5F}), Vector2{.x = 3, .y = 3},
                       Fade(ColorLerp(Palette::ElementBurn, YELLOW, 0.4F), 1.0F - life));
    }

    // Crust: one flat body with a lighter face raised toward the light (upper left).
    const Color crust = ColorLerp(Palette::SolarForgeAccent, Palette::Void, 0.78F);
    for (int32_t i = 0; i < sides; i++)
    {
        flatTriangle(center, verts.at(static_cast<size_t>(i)), verts.at(static_cast<size_t>((i + 1) % sides)), crust);
    }
    const Vector2 face = Vector2Add(center, Vector2{.x = -radius * 0.07F, .y = -radius * 0.09F});
    for (int32_t i = 0; i < sides; i++)
    {
        const auto inner = [&](int32_t k)
        { return Vector2Add(face, Vector2Scale(Vector2Subtract(verts.at(static_cast<size_t>(k % sides)), center), 0.72F)); };
        flatTriangle(face, inner(i), inner(i + 1), ColorLerp(crust, Palette::StructLight, 0.12F));
    }

    // Lava breaking out of the core toward three corners, each a wedge closing to a point.
    const Color lava = ColorLerp(Palette::ElementBurn, YELLOW, 0.25F * pulse);
    const Vector2 core = Vector2Add(center, Vector2Scale(Vector2Subtract(verts.at(0), center), 0.15F));
    for (const int32_t i : {0, 2, 5})
    {
        const Vector2 end = Vector2Lerp(core, verts.at(static_cast<size_t>(i)), 0.8F);
        const Vector2 out = Vector2Scale(Vector2Normalize(Vector2Subtract(end, core)), radius * 0.13F);
        const Vector2 across{.x = -out.y, .y = out.x};
        flatTriangle(Vector2Add(core, across), Vector2Subtract(core, across), end, ColorLerp(crust, lava, 0.75F));
    }
    DrawCircleV(core, radius * (0.16F + 0.04F * pulse), ColorLerp(lava, YELLOW, 0.4F));
}

// Lava mole Slagmaw: basalt body sections trailing the head, a collar of molten crystal petals
// behind the jaws (folded back while it moves or dives, flared for attacks, locked open once it
// blooms), and a cracked swell in the crust while it is underground. Erupt and Tunnel Run tells.
void drawLavaMole(const GameplayState& run, const Boss& boss, Vector2 center, float flash)
{
    constexpr Color gold{.r = 255, .g = 188, .b = 72, .a = 255};
    // Iron hide: dark brown-grey metal, steel highlights, molten lines between the plates.
    constexpr Color basalt{.r = 36, .g = 29, .b = 29, .a = 255};
    constexpr Color basaltLit{.r = 104, .g = 92, .b = 88, .a = 255};
    constexpr Color molten{.r = 255, .g = 128, .b = 40, .a = 255};
    const auto t = static_cast<float>(GetTime());
    const float radius = boss.size.x / 2;
    const auto seed = static_cast<float>(boss.instanceId);
    const bool winding = boss.state == BossState::WINDING_UP;
    const bool shooting = boss.state == BossState::SHOOTING;
    const float windup = winding && boss.windupTotal > 0 ? std::clamp(1.0F - boss.stateTimer / boss.windupTotal, 0.0F, 1.0F) : 0.0F;
    const float seen = (1.0F - boss.moleUnder) * boss.ghostFadeAlpha;
    const bool swallowing = run.qteBossId == boss.instanceId;
    const Vector2 face = Vector2Length(boss.slagmawFacing) > 0.01F ? Vector2Normalize(boss.slagmawFacing) : Vector2{.x = 0, .y = 1};

    // Tells.
    if (winding && boss.attack == BossAttack::Devour)
    {
        const bool locked = boss.stateTimer <= eruptLockTime;
        const float pulse = 0.5F + 0.5F * std::sin(t * (locked ? 26.0F : 9.0F));
        DrawCircleV(boss.eruptAt, eruptRadius, Fade(locked ? Palette::Accent : gold, 0.07F + 0.1F * windup));
        DrawRing(boss.eruptAt, eruptRadius - 3.0F, eruptRadius, 0, 360, 48,
                 Fade(locked ? Palette::Accent : gold, 0.35F + 0.4F * pulse));
        DrawRing(boss.eruptAt, eruptRadius * (1.0F - windup) - 2.0F, eruptRadius * (1.0F - windup), 0, 360, 48,
                 Fade(gold, 0.5F));
    }
    if ((winding || shooting) && boss.attack == BossAttack::BurrowCharge)
    {
        const Vector2 dir = Vector2Normalize(Vector2Subtract(boss.targetPosition, center));
        const Vector2 from = center;
        const Vector2 to = winding ? Vector2Add(boss.targetPosition, Vector2Scale(dir, tunnelOvershoot))
                                   : Vector2Add(center, Vector2Scale(boss.chargeVelocity, std::max(0.0F, boss.stateTimer)));
        const float a = winding ? 0.15F + 0.45F * windup : 0.4F;
        for (int32_t di = 0; static_cast<float>(di) * 34.0F < Vector2Distance(from, to); di++) // a dashed crack line
        {
            const float d = static_cast<float>(di) * 34.0F;
            const Vector2 p = Vector2Add(from, Vector2Scale(dir, d));
            DrawLineEx(p, Vector2Add(p, Vector2Scale(dir, 18.0F)), 3.0F, Fade(gold, a));
        }
        DrawRing(to, tunnelBreachRadius - 3.0F, tunnelBreachRadius, 0, 360, 40, Fade(gold, a));
    }

    // The swell in the crust while underground.
    if (boss.moleUnder > 0.01F)
    {
        const float u = boss.moleUnder;
        DrawCircleV(center, radius * 0.95F, Fade(ColorLerp(basalt, Palette::Void, 0.3F), 0.8F * u));
        DrawCircleV(center, radius * 0.7F, Fade(basaltLit, 0.35F * u));
        for (int32_t k = 0; k < 7; k++)
        {
            const auto kf = static_cast<float>(k);
            float a = hashNoise(seed + kf * 2.9F) * 2.0F * std::numbers::pi_v<float> + t * 0.3F;
            Vector2 p = Vector2Add(center, Vector2{.x = std::cos(a) * radius * 0.2F, .y = std::sin(a) * radius * 0.2F});
            for (int32_t seg = 0; seg < 3; seg++)
            {
                a += (hashNoise(seed * 1.7F + kf * 4.0F + static_cast<float>(seg)) - 0.5F) * 0.9F;
                const Vector2 q = Vector2Add(p, Vector2{.x = std::cos(a) * radius * 0.28F, .y = std::sin(a) * radius * 0.28F});
                DrawLineEx(p, q, 3.0F, Fade(gold, (0.5F + 0.3F * std::sin(t * 6.0F + kf)) * u));
                p = q;
            }
        }
        for (int32_t k = 0; k < 10; k++) // dust kicked up
        {
            const auto kf = static_cast<float>(k);
            const float phase = std::fmod(t * 1.3F + hashNoise(kf * 5.1F), 1.0F);
            const float a = hashNoise(seed + kf * 7.3F) * 2.0F * std::numbers::pi_v<float>;
            const Vector2 p = Vector2Add(center, Vector2Scale(Vector2{.x = std::cos(a), .y = std::sin(a)}, radius * (0.6F + 0.6F * phase)));
            DrawCircleV(p, radius * 0.06F * (1.0F - phase), Fade(basaltLit, 0.6F * (1.0F - phase) * u));
        }
    }
    // Blob balls thrown out of the pool where it launches and where it dives back in.
    const auto splash = [&](Vector2 where, float age)
    {
        const float u = age / 0.45F;
        if (u < 0 || u > 1)
        {
            return;
        }
        const Color rock = ColorLerp(Palette::SolarForgeAccent, Palette::Void, 0.45F);
        for (int32_t k = 0; k < 10; k++)
        {
            const float a = static_cast<float>(k) / 10.0F * 2.0F * std::numbers::pi_v<float> +
                            hashNoise(seed + static_cast<float>(k));
            const float far = radius * (0.6F + 1.3F * u * (2.0F - u));
            DrawCircleV(Vector2Add(where, Vector2{.x = std::cos(a) * far, .y = std::sin(a) * far}), 22.0F * (1.0F - u),
                        (k % 3) == 0 ? molten : rock);
        }
    };
    if (boss.moleHidden && boss.moleRumble <= 0)
    {
        splash(center, moleHideTime - boss.moleHideTimer);
    }
    if (seen <= 0.01F)
    {
        return;
    }

    // How far the flower head stands open: bloomed for attacks, locked open once it blooms.
    const auto paint = [&](Color c, float a) { return Fade(ColorLerp(c, WHITE, 0.2F * flash), a * seen); };
    float open = 0.0F;
    if (winding && (boss.attack == BossAttack::Spread || boss.attack == BossAttack::Barrage))
    {
        open = windup;
    }
    else if (shooting && (boss.attack == BossAttack::Spread || boss.attack == BossAttack::Barrage ||
                          boss.attack == BossAttack::Devour))
    {
        open = 1.0F;
    }
    if (boss.slagmawBloomed)
    {
        open = 0.9F + 0.1F * std::sin(t * 5.0F);
        DrawCircleV(center, radius * 1.5F, paint(Palette::ElementBurn, 0.1F + 0.05F * std::sin(t * 5.0F)));
    }
    if (swallowing || boss.slagmawPunishTimer > 0)
    {
        open = 1.0F; // jaws wide; choking, the core is bared
    }
    float heat = std::max(boss.slagmawBloomed ? 0.7F : 0.2F, open);
    if (boss.slagmawPunishTimer > 0)
    {
        heat = 0.4F + 0.4F * std::sin(t * 9.0F);
    }

    // Flat matte mole: round body, two digging claws, a shovel rump with a hot edge, and a bud of
    // six iron petals for a head. It grows up out of the magma, the background blobs parting
    // round it, and shrinks back in to dive; a pounce is a leap over its shadow.
    constexpr Color hide{.r = 58, .g = 46, .b = 48, .a = 255};
    constexpr Color hideLite{.r = 92, .g = 76, .b = 76, .a = 255};
    constexpr Color clawBone{.r = 150, .g = 132, .b = 120, .a = 255};
    constexpr Color petalHot{.r = 150, .g = 70, .b = 34, .a = 255};
    const bool flying = shooting && boss.attack == BossAttack::ChargeDash;
    const float R = radius * 0.85F;
    float scale = 1.0F - boss.moleUnder;
    float reach = 0.9F; // claws hooked over the blob's rim
    Vector2 at = center;
    if (swallowing)
    {
        at = Vector2Add(at, Vector2{.x = std::sin(t * 37.0F) * 6.0F, .y = std::cos(t * 29.0F) * 6.0F});
    }
    if (flying && boss.moleLeapTotal > 0)
    {
        // The leap: up and over, larger at the top, its shadow shrinking on the ground below.
        const float p = std::clamp(1.0F - boss.stateTimer / boss.moleLeapTotal, 0.0F, 1.0F);
        const float h = std::sin(std::numbers::pi_v<float> * p);
        scale *= 1.0F + 0.35F * h;
        reach = std::cos(2.0F * std::numbers::pi_v<float> *
                         p); // claws reach, sweep back, reach again to land
        DrawCircleV(center, R * 0.9F * (1.0F - 0.35F * h), Fade(BLACK, 0.5F * seen));
        at.y -= R * 0.9F * h;
        splash(boss.moleLeapFrom, p * boss.moleLeapTotal);
    }
    const Color hot = paint(ColorLerp(molten, gold, heat), 1.0F);
    rlPushMatrix();
    rlTranslatef(at.x, at.y, 0);
    rlRotatef(std::atan2(face.y, face.x) * RAD2DEG, 0, 0, 1);
    rlScalef(scale, scale, 1);
    rlTranslatef(-R * 0.25F, 0, 0); // +x is forward from here on
    for (const float side : {1.0F, -1.0F}) // claws
    {
        const Vector2 shoulder{.x = R * 0.35F, .y = side * R * 0.8F};
        const float a = side * (95.0F - 60.0F * reach) * DEG2RAD;
        const Vector2 dir{.x = std::cos(a), .y = std::sin(a)};
        const Vector2 paw = Vector2Add(shoulder, Vector2Scale(dir, R * 0.7F));
        DrawLineEx(shoulder, paw, R * 0.5F, paint(basalt, 1.0F));
        DrawCircleV(shoulder, R * 0.25F, paint(basalt, 1.0F));
        for (int32_t k = -1; k <= 1; k++)
        {
            const Vector2 d = Vector2Rotate(dir, static_cast<float>(k) * 0.5F);
            const Vector2 n{.x = -d.y, .y = d.x};
            const Vector2 base = Vector2Add(paw, Vector2Scale(d, R * 0.1F));
            flatTriangle(Vector2Add(base, Vector2Scale(n, R * 0.13F)), Vector2Subtract(base, Vector2Scale(n, R * 0.13F)),
                         Vector2Add(paw, Vector2Scale(d, R * 0.8F)), paint(clawBone, 1.0F));
        }
        DrawCircleV(paw, R * 0.34F, paint(hide, 1.0F));
    }
    DrawCircleV(Vector2{.x = -R * 0.05F, .y = 0}, R * 0.95F, paint(hide, 1.0F)); // body
    { // shovel rump, hot at the rear
        const Vector2 a{.x = 0, .y = -R * 0.8F};
        const Vector2 b{.x = 0, .y = R * 0.8F};
        const Vector2 c{.x = -R * 0.9F, .y = R * 1.3F};
        const Vector2 d{.x = -R * 0.9F, .y = -R * 1.3F};
        const Vector2 n{.x = -R * 1.17F, .y = 0};
        flatTriangle(a, b, c, paint(hideLite, 1.0F));
        flatTriangle(a, c, d, paint(hideLite, 1.0F));
        flatTriangle(d, c, n, ColorLerp(paint(hide, 1.0F), hot, 0.45F + 0.55F * open)); // the hot end, a flat part of its own
        flatTriangle(Vector2{.x = -R * 0.15F, .y = -R * 0.45F}, Vector2{.x = -R * 0.15F, .y = R * 0.45F},
                     Vector2{.x = -R * 0.75F, .y = 0}, paint(hide, 1.0F));
    }
    {
        // Flower head: closed, the petals meet in a point over the head; open, they stand out
        // all round a molten core.
        const Vector2 head{.x = R * 0.9F, .y = 0};
        DrawCircleV(head, R * 0.6F, paint(basalt, 1.0F));
        DrawCircleV(head, R * 0.44F * open, hot);
        const Vector2 apex = Vector2Add(head, Vector2{.x = R * 1.35F, .y = 0});
        for (const float deg : {130.0F, -130.0F, 75.0F, -75.0F, 25.0F, -25.0F})
        {
            const Vector2 out{.x = std::cos(deg * DEG2RAD), .y = std::sin(deg * DEG2RAD)};
            const Vector2 root = Vector2Add(head, Vector2Scale(out, R * 0.5F));
            const Vector2 tip = Vector2Lerp(apex, Vector2Add(root, Vector2Scale(out, R)), open);
            const Vector2 d = Vector2Normalize(Vector2Subtract(tip, root));
            const Vector2 n{.x = -d.y, .y = d.x};
            const Vector2 mid = Vector2Lerp(root, tip, 0.4F);
            const Vector2 l = Vector2Add(mid, Vector2Scale(n, R * 0.3F));
            const Vector2 r = Vector2Subtract(mid, Vector2Scale(n, R * 0.3F));
            const Color c = paint(ColorLerp(std::abs(deg) == 75.0F ? hide : hideLite, petalHot, open * 0.75F), 1.0F);
            // each petal in two shades, folded along its middle
            flatTriangle(root, l, tip, c);
            flatTriangle(root, r, tip, ColorLerp(c, paint(basalt, 1.0F), 0.3F * (1.0F - 0.5F * open)));
        }
    }
    rlPopMatrix();
    if (swallowing && run.qtePrompt != QtePrompt::None && run.qtePrompt != QtePrompt::Mash &&
        run.qteTimerMax > 0)
    {
        const float left = std::clamp(run.qteTimer / run.qteTimerMax, 0.0F, 1.0F);
        const Vector2 gob = Vector2Subtract(run.player.position, Vector2Scale(run.qteThreatDir, 240.0F * left));
        drawSlagGob(gob, 13.0F, run.qteThreatDir);
    }
}

} // namespace DrawDetail
