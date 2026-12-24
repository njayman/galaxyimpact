#include "draw_internal.hpp"

#include <numbers>

// The light-speed chase (src/entities/boss_banished_chase.cpp): space streaming past, the wounded
// Banished with its tentacles trailing, its last beam, and what is left of it on the ship's bow.

namespace DrawDetail
{
namespace
{
constexpr float discRadius = banishedDiscRadius;

auto smoothStep(float t) -> float
{
    t = std::clamp(t, 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

// How fast things come at the ship when it hits a wreck `at` seconds into the drag.
auto wreckSpeed(float at) -> float
{
    const float whole = at / chaseDragTime;
    return chaseCruise * 0.55F * (1.0F + chaseDragSpeedUp * whole * whole);
}

// One wreck: whole until it meets the bow, then the pieces of it, flung apart and left behind.
void drawWreck(const BanishedChase& chase, const ChaseWreck& wreck, float bowX, bool front)
{
    if (wreck.hitAt <= 0)
    {
        return;
    }
    const float half = wreck.ship ? wreck.size * 0.42F : wreck.size;
    const float speed = wreckSpeed(wreck.hitAt);
    const float y = chase.origin.y + wreck.y;
    const float until = wreck.hitAt - chase.timer;
    if (until > 0)
    {
        if (front || until * speed > 2600.0F)
        {
            return;
        }
        const auto tone = [](Color c, float k) { return ColorLerp(Palette::Void, c, 0.68F * std::min(1.0F, k)); };
        const Vector2 at{.x = bowX + half + until * speed, .y = y};
        if (wreck.ship)
        {
            drawRustbloomDerelict(at, 0.12F * std::sin(wreck.seed), wreck.size, wreck.seed, tone);
        }
        else
        {
            drawBrokenPlanet(wreck.seed, at, wreck.size, tone);
        }
        return;
    }
    const float age = -until;
    if (age > 1.6F)
    {
        return;
    }
    const Color rock = wreck.ship ? ColorLerp(Palette::StructMid, Palette::BloomRust, 0.35F) : brokenPlanetRock(wreck.seed);
    const Color top = ColorLerp(Palette::Void, ColorBrightness(rock, -0.12F), 0.68F);
    const Color side = ColorLerp(Palette::Void, ColorBrightness(rock, -0.5F), 0.68F);
    constexpr int32_t pieces = 26;
    for (int32_t i = 0; i < pieces; i++)
    {
        if (((i % 5) == 0) != front)
        {
            continue;
        }
        // At the hit the pieces lie where the whole thing was; then they fly.
        const auto k = static_cast<float>(i);
        const float out = std::sqrt((k + 0.5F) / pieces);
        const float a = k * 2.4F;
        const Vector2 local{.x = std::cos(a) * out * half, .y = std::sin(a) * out * (wreck.ship ? wreck.size * 0.09F : wreck.size)};
        const float push = 500.0F + 900.0F * hashNoise(wreck.seed + k * 1.7F);
        const Vector2 at{.x = bowX + half + local.x - speed * age * (0.75F + 0.5F * hashNoise(wreck.seed + k)),
                         .y = y + local.y + (local.y >= 0 ? 1.0F : -1.0F) * push * age};
        const float size = (wreck.ship ? wreck.size * 0.07F : wreck.size * 0.3F) * (0.6F + 0.7F * hashNoise(wreck.seed + k * 3.1F));
        const float turn = k * 50.0F + age * (200.0F + 500.0F * hashNoise(k));
        if (wreck.ship)
        {
            drawPanelShape(at, size, 3 + i % 3, turn, top, wreck.seed + k);
        }
        else
        {
            drawRockLump(at, size, turn, wreck.seed + k, side, top);
        }
    }
}

// The body as the drag bends it: swept back round the bow, the more so the farther from its middle.
auto bent(Vector2 local, float bend) -> Vector2
{
    const float v = local.y / discRadius;
    const float near = std::max(0.0F, 1.0F - v * v);
    // the bow dents it from behind (local.x < 0) and its ends trail back past the ship
    return Vector2{.x = local.x * (1.0F - (local.x < 0 ? 0.6F : 0.2F) * bend * near) - bend * discRadius * 1.9F * std::pow(std::abs(v), 1.6F),
                   .y = local.y * (1.0F - 0.1F * bend)};
}

// A disc under that bend. `ragged` tears its edge.
void bentDisc(Vector2 center, float radius, float bend, float ragged, Color color)
{
    if (radius < 1.0F)
    {
        return;
    }
    constexpr int32_t rows = 44;
    Vector2 lastLeft{};
    Vector2 lastRight{};
    for (int32_t i = 0; i <= rows; i++)
    {
        const float v = -1.0F + 2.0F * static_cast<float>(i) / rows;
        const float torn = 1.0F - ragged * 0.45F * hashNoise(static_cast<float>(i) * 9.1F + 3.0F);
        const float wide = std::sqrt(std::max(0.0F, 1.0F - v * v)) * radius;
        const Vector2 left = Vector2Add(center, bent(Vector2{.x = -wide * torn, .y = v * radius}, bend));
        const Vector2 right = Vector2Add(center, bent(Vector2{.x = wide, .y = v * radius}, bend));
        if (i > 0)
        {
            flatTriangle(lastLeft, lastRight, right, color);
            flatTriangle(lastLeft, right, left, color);
        }
        lastLeft = left;
        lastRight = right;
    }
}

// Tentacle `slot`: hanging round the body as in the realm, or streaming out behind it.
void drawChaseArm(const Boss& boss, const BanishedChase& chase, Vector2 center, int32_t slot)
{
    const auto t = static_cast<float>(GetTime());
    const auto own = static_cast<float>(slot);
    const float keep = 0.45F + 0.55F * hashNoise(own * 5.3F + 2.0F); // torn, no two alike
    const float goes = 0.12F + 0.8F * hashNoise(own * 7.9F + 4.0F);  // when the drag tears it off
    const float gone = std::max(0.0F, chase.burn - goes) / (1.0F - goes);
    const float reach = Lerp(banishedLimpReach, keep, chase.flow) * (1.0F - 0.5F * std::min(chase.burn, goes) / goes);
    BanishedArm pts = banishedRestArm(center, boss.size.x, static_cast<float>(boss.instanceId), slot, reach);
    const float a = banishedArmAngle(slot);
    const Vector2 root = Vector2Add(center, bent(Vector2{.x = std::cos(a) * discRadius * 0.7F, .y = std::sin(a) * discRadius * 0.7F}, chase.bend));
    if (chase.flow > 0)
    {
        // It leaves the body where it always did and is swept round to trail straight behind.
        const float step = boss.size.x * 0.88F * reach / static_cast<float>(pts.size() - 1);
        const float turnTo = std::sin(a) >= 0 ? std::numbers::pi_v<float> : -std::numbers::pi_v<float>;
        const float from = std::sin(a) >= 0 ? a : a - 2.0F * std::numbers::pi_v<float>;
        const float shake = 0.1F + 0.1F * chase.bend;
        Vector2 at = root;
        for (size_t k = 0; k < pts.size(); k++)
        {
            const float f = static_cast<float>(k) / static_cast<float>(pts.size() - 1);
            const float heading = Lerp(from, turnTo, smoothStep(f * 3.2F + 0.15F)) +
                                  shake * std::sin(t * (9.0F + 3.0F * hashNoise(own)) - f * 8.0F + own * 1.9F) * f * 2.0F;
            pts.at(k) = Vector2Lerp(pts.at(k), at, chase.flow);
            at = Vector2Add(at, Vector2{.x = std::cos(heading) * step, .y = std::sin(heading) * step});
        }
    }
    if (gone > 0)
    {
        // torn off: left behind, tumbling
        const float age = gone * (1.0F - goes) * chaseDragTime;
        if (age > 0.9F)
        {
            return;
        }
        const Vector2 away{.x = -1500.0F * age - 1500.0F * age * age, .y = std::sin(a) * 420.0F * age};
        for (Vector2& p : pts)
        {
            p = Vector2Add(Vector2Add(root, Vector2Rotate(Vector2Subtract(p, root), std::sin(a) * age * 3.0F)), away);
        }
    }
    const Color limp = ColorLerp(banishedBone, banishedVoid, 0.6F);
    const Color hot = ColorLerp(Palette::ElementBurn, Palette::Crit, 0.4F);
    drawChain(pts, boss.size.x * 0.04F, boss.size.x * 0.014F, ColorLerp(limp, hot, 0.55F * chase.burn),
              ColorLerp(ColorLerp(limp, banishedVoid, 0.45F), Palette::ElementBurn, 0.4F * chase.burn), chase.burn > 0 ? hot : BLANK);
}

// Pieces of the body: each lies where it broke from, then is left behind, burning out.
void drawTornPieces(const BanishedChase& chase, Vector2 center)
{
    constexpr int32_t pieces = 34;
    for (int32_t i = 0; i < pieces; i++)
    {
        const auto k = static_cast<float>(i);
        const float at = 0.5F + (chaseDragTime - 0.7F) * (k + hashNoise(k * 2.3F)) / pieces;
        const float age = chase.timer - at;
        if (age < 0 || age > 0.8F)
        {
            continue;
        }
        const float v = (hashNoise(k * 4.7F + 1.0F) - 0.5F) * 1.9F * (1.0F - 0.5F * chase.burn);
        const Vector2 from = bent(Vector2{.x = 20.0F, .y = v * discRadius}, chase.bend);
        const Vector2 pos = Vector2Add(center, Vector2{.x = from.x - 700.0F * age - 2600.0F * age * age, .y = from.y + v * 520.0F * age});
        const float left = 1.0F - age / 0.8F;
        const float size = (16.0F + 20.0F * hashNoise(k * 8.3F)) * (0.4F + 0.6F * left);
        const float turn = age * 900.0F * (hashNoise(k) - 0.5F);
        const Color hot = ColorLerp(Palette::ElementBurn, Palette::Crit, left);
        drawRockLump(pos, size * 1.3F, turn, k, Fade(hot, 0.7F * left), Fade(hot, left));
        drawRockLump(pos, size * 0.8F, turn, k, ColorLerp(banishedFlesh, hot, 1.0F - left), ColorLerp(banishedTendril, hot, 1.0F - left));
    }
}

// A flat band from x `from` leftward to x `to`; `edges` gives its top and bottom at an x.
void band(float from, float to, Color color, const std::function<Vector2(float)>& edges)
{
    constexpr float step = 24.0F;
    const auto count = static_cast<int32_t>(std::ceil((from - to) / step));
    Vector2 last = edges(from);
    for (int32_t i = 0; i < count; i++)
    {
        const float x = from - step * static_cast<float>(i);
        const float next = std::max(to, x - step);
        const Vector2 now = edges(next);
        flatTriangle(Vector2{.x = next, .y = now.x}, Vector2{.x = next, .y = now.y}, Vector2{.x = x, .y = last.y}, color);
        flatTriangle(Vector2{.x = next, .y = now.x}, Vector2{.x = x, .y = last.y}, Vector2{.x = x, .y = last.x}, color);
        last = now;
    }
}

// Its beams, up to the last and thickest: four flat shades of gold, one inside the other, opening from the eye, their edges
// rippling the way it runs.
void drawHugeBeam(Vector2 eye, float to, float half)
{
    if (half < 0.5F)
    {
        return;
    }
    const auto t = static_cast<float>(GetTime());
    static constexpr std::array<float, 4> shares{1.0F, 0.8F, 0.56F, 0.28F};
    const std::array<Color, 4> shades{Fade(Palette::Charge, 0.35F), ColorLerp(Palette::Charge, Palette::Void, 0.25F), Palette::Crit,
                                      ColorLerp(Palette::Crit, WHITE, 0.75F)};
    for (size_t i = 0; i < shares.size(); i++)
    {
        const auto k = static_cast<float>(i);
        const float h = half * shares.at(i);
        const float tip = to + half * (1.0F - shares.at(i)) * 0.9F;
        band(eye.x, tip, shades.at(i), [&](float x)
             {
                 const float root = 0.25F + 0.75F * smoothStep((eye.x - x) / 170.0F);
                 const float u = std::clamp(1.0F - (x - tip) / (h * 1.3F), 0.0F, 1.0F); // a round head
                 const float ripple = 1.0F + 0.06F * std::sin(x * 0.012F + t * 30.0F + k * 1.7F) + 0.035F * std::sin(x * 0.031F + t * 47.0F + k);
                 const float at = h * root * ripple * std::sqrt(1.0F - u * u);
                 return Vector2{.x = eye.y - at, .y = eye.y + at};
             });
    }
}

void drawChaseBeams(const BanishedChase& chase, Vector2 body)
{
    for (const auto& beam : chase.beams)
    {
        if (beam.kind == ChaseBeam::none)
        {
            continue;
        }
        const float ready = 1.0F - std::clamp(beam.tell / beam.tellMax, 0.0F, 1.0F);
        const float lock = 1.0F - std::clamp(beam.tell / chaseBeamLock, 0.0F, 1.0F);
        if (beam.kind == ChaseBeam::portal)
        {
            drawBanishedPortal(beam.from, beam.tell > 0 ? ready * 4.0F : beam.fire / (chaseBeamFire * 0.3F), 40.0F);
        }
        if (beam.kind == ChaseBeam::arm && std::abs(beam.from.y - body.y) > discRadius)
        {
            // the tentacle that holds it out there, in over the back of the body
            const float out = beam.tell > 0 ? smoothStep(ready * 4.0F) : smoothStep(beam.fire / (chaseBeamFire * 0.3F));
            const Vector2 tip = Vector2Lerp(body, beam.from, out);
            BanishedArm pts{};
            for (size_t k = 0; k < pts.size(); k++)
            {
                const float f = static_cast<float>(k) / static_cast<float>(pts.size() - 1);
                pts.at(k) = Vector2{.x = Lerp(body.x, tip.x, f) + 90.0F * out * std::sin(std::numbers::pi_v<float> * f),
                                    .y = Lerp(body.y, tip.y, f)};
            }
            drawChain(pts, banishedSize * 0.04F, banishedSize * 0.018F, banishedTendril, ColorLerp(banishedTendril, banishedVoid, 0.45F));
        }
        if (beam.tell > 0)
        {
            drawDangerLane(beam.from, beam.to, beam.half, ready, lock > 0, Palette::Accent);
            drawBeamCharge(beam.from, beam.half * 1.1F, ready, lock, Palette::Crit);
        }
        else if (beam.kind != ChaseBeam::portal)
        {
            const float life = 1.0F - beam.fire / chaseBeamFire;
            drawHugeBeam(beam.from, beam.to.x, beam.half * 1.15F * std::min(smoothStep(life / 0.12F), smoothStep((1.0F - life) / 0.25F)));
        }
        else
        {
            drawBeam(beam.from, beam.to, beam.half * 1.5F, 1.0F - beam.fire / chaseBeamFire, Palette::Crit);
        }
    }
    for (const auto& hurl : chase.throws)
    {
        if (hurl.timer <= -chaseThrowShut || hurl.timer > chaseThrowTell)
        {
            continue;
        }
        const bool held = hurl.timer > 0;
        const float ready = 1.0F - std::max(0.0F, hurl.timer) / chaseThrowTell;
        drawBanishedPortal(hurl.at, held ? ready * 3.0F : 1.0F + hurl.timer / chaseThrowShut, 38.0F);
        if (held)
        {
            drawDangerLane(hurl.at, Vector2Add(hurl.at, Vector2Scale(hurl.dir, 420.0F)), 16.0F, ready, ready > 0.6F, Palette::Accent);
            drawBanishedThrowable(hurl.at, hurl.enemyKind, smoothStep((ready - 0.3F) / 0.6F), 180.0F, Vector2Scale(hurl.dir, 0.1F));
        }
    }
}

void drawLastBeam(const GameplayState& run, Vector2 eye)
{
    const auto& chase = run.chase;
    const float far = chase.origin.x - 1600.0F;
    if (chase.beamFade > 0)
    {
        drawHugeBeam(eye, far, chaseLastBeamHalf * smoothStep(chase.beamFade * 1.5F));
        return;
    }
    if (chase.phase == ChasePhase::lastStand && chase.charge > 0)
    {
        const float lock = smoothStep((chase.charge - 0.8F) / 0.2F);
        drawDangerLane(eye, Vector2{.x = far, .y = eye.y}, chaseLastBeamHalf, chase.charge, lock > 0, Palette::Accent);
        drawBeamCharge(eye, 40.0F + 70.0F * chase.charge, chase.charge, lock, Palette::Crit);
        return;
    }
    if (chase.phase != ChasePhase::answer && chase.phase != ChasePhase::strike)
    {
        return;
    }
    const float bow = run.player.position.x + run.player.radius * 2.0F;
    if (chase.phase == ChasePhase::strike && chase.beamReach >= 1.0F)
    {
        // It breaks on the shield and is swept by above and below.
        const auto t = static_cast<float>(GetTime());
        for (const float side : {-1.0F, 1.0F})
        {
            for (int32_t k = 0; k < 3; k++)
            {
                const auto fk = static_cast<float>(k);
                const std::array<Color, 3> shades{Fade(Palette::Charge, 0.35F), ColorLerp(Palette::Charge, Palette::Void, 0.25F), Palette::Crit};
                const Color shade = shades.at(static_cast<size_t>(k));
                band(bow + 40.0F, far, shade, [&](float x)
                     {
                         const float d = bow + 40.0F - x;
                         const float middle = eye.y + side * (34.0F + 120.0F * (1.0F - std::exp(-d / 170.0F)) + d * 0.09F + 5.0F * std::sin(x * 0.014F + t * 31.0F));
                         const float thick = (46.0F - 15.0F * fk) * smoothStep(d / 60.0F) * (1.0F - 0.35F * std::min(1.0F, d / 1400.0F));
                         return Vector2{.x = middle - thick, .y = middle + thick};
                     });
            }
        }
    }
    const float end = run.player.health > 0 ? bow : far; // nothing left to stop it
    drawHugeBeam(eye, Lerp(eye.x - 60.0F, end, smoothStep(chase.beamReach)), chaseLastBeamHalf);
}
} // namespace

// Open space at speed. The stars and dust are the ones every other backdrop is made of; what they
// cross in a moment is drawn as a streak, so they are dots at rest and lines at light speed.
void drawChaseBackdrop(const Game& game)
{
    const auto& chase = game.run.chase;
    const Vector2 camera = chase.camera;
    const auto width = static_cast<float>(game.resources.screenWidth);
    const auto height = static_cast<float>(game.resources.screenHeight);
    DrawRectangleV(Vector2{.x = camera.x - width, .y = camera.y - height}, Vector2{.x = width * 2, .y = height * 2},
                   Fade(Palette::Void, chase.space));

    // now and then a dead world far off
    if (chase.space > 0)
    {
        constexpr float parallax = 0.1F;
        const float span = width * 2.1F;
        const float along = chase.scroll * parallax / span + 0.45F;
        const float lap = std::floor(along);
        const Vector2 at{.x = camera.x + width * 0.95F - (along - lap) * span * 0.9F, .y = camera.y + height * (hashNoise(lap + 3.0F) - 0.5F) * 0.8F};
        drawBrokenPlanet(lap * 17.0F + 5.0F, at, 90.0F + 80.0F * hashNoise(lap + 9.0F),
                         [&](Color c, float k) { return ColorLerp(Palette::Void, c, 0.32F * k * chase.space); });
    }

    const auto streak = [&](Vector2 pos, float radius, float parallax, Color color)
    {
        const float tile = width * 2.0F; // wide enough that a streak wraps out of sight
        const Vector2 seen{.x = camera.x * parallax + chase.scroll * parallax, .y = camera.y * parallax};
        const Vector2 at = Vector2Add(Vector2Subtract(tiledWorldPos(seen, Vector2{.x = pos.x * 2.0F, .y = pos.y}, tile, height * 1.1F), seen), camera);
        const float length = std::min(width * 0.45F, chaseCruise * chase.speed * parallax * 0.19F);
        if (length < radius * 2.0F)
        {
            DrawCircleV(at, radius, color);
            return;
        }
        const float thick = radius * 1.9F;
        DrawRectangleGradientEx(Rectangle{.x = at.x, .y = at.y - thick / 2, .width = length, .height = thick}, color, color, Fade(color, 0), Fade(color, 0));
        DrawCircleV(at, thick / 2, color);
    };
    for (const auto& star : game.run.stars)
    {
        streak(star.position, star.radius, starParallax(star.radius), Fade(Palette::Haze, (0.35F + 0.65F * (star.radius - 1.0F)) * std::max(0.4F, chase.space)));
    }
    for (const auto& mote : game.run.bgParticles)
    {
        streak(mote.position, mote.radius, dustParallax(mote.radius), Fade(mote.color, 0.8F * std::max(0.4F, chase.space)));
    }

    if (chase.phase == ChasePhase::drag)
    {
        for (const auto& wreck : chase.wrecks)
        {
            drawWreck(chase, wreck, game.run.player.position.x + discRadius * 1.6F, false);
        }
    }
}

void drawChaseBanished(const GameplayState& run, const Boss& boss)
{
    const auto& chase = run.chase;
    const auto t = static_cast<float>(GetTime());
    const Vector2 center = Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F));
    drawChaseBeams(chase, center);
    if (chase.phase == ChasePhase::drag && chase.timer > chaseDragTime)
    {
        return; // nothing left of it
    }

    for (int32_t slot = 0; slot < Boss::banishedTentacleCount; slot++)
    {
        drawChaseArm(boss, chase, center, slot);
    }
    if (chase.phase == ChasePhase::drag)
    {
        drawTornPieces(chase, center);
    }

    const float flash = std::clamp(boss.hitFlashTimer / UpdateConstants::hitFlashDuration, 0.0F, 1.0F);
    const float left = 1.0F - 0.55F * chase.burn;
    const float r = discRadius * left;
    const Color dim = ColorLerp(banishedBone, banishedVoid, 0.6F);
    const Color ember = ColorLerp(Palette::ElementBurn, Palette::Crit, 0.35F + 0.25F * std::sin(t * 19.0F));

    // the ticks, broken short, tearing off as it burns
    for (int32_t i = 0; i < Boss::banishedTentacleCount; i++)
    {
        const auto k = static_cast<float>(i);
        if (chase.burn > 0.1F + 0.6F * hashNoise(k * 3.3F))
        {
            continue;
        }
        const float a = (t * banishedTickSpin * (1.0F - chase.bend) + k * 30.0F) * DEG2RAD;
        const Vector2 d{.x = std::cos(a), .y = std::sin(a)};
        const float length = banishedFaceRadius * (0.1F + 0.2F * hashNoise(k * 3.1F + 1.0F)) * ((i % 3) == 0 ? 0.9F : 0.4F);
        DrawLineEx(Vector2Add(center, bent(Vector2Scale(d, r * 1.08F), chase.bend)), Vector2Add(center, bent(Vector2Scale(d, r * 1.08F + length), chase.bend)),
                   banishedFaceRadius * (0.05F + 0.09F * hashNoise(k * 5.7F + 2.0F)), ColorLerp(ColorLerp(dim, banishedVoid, 0.3F), ember, chase.burn));
    }

    // It burns from the edge it is torn at: a hot rim shows past the flesh.
    if (chase.burn > 0)
    {
        bentDisc(center, r + 7.0F + 10.0F * chase.burn, chase.bend, chase.burn, ember);
    }
    const Color flesh = ColorLerp(ColorLerp(banishedFlesh, Palette::ElementBurn, 0.25F * chase.burn), WHITE, 0.4F * flash);
    bentDisc(center, r, chase.bend, chase.burn, flesh);

    // Wounds: gouges of a darker shade with the light inside it showing through.
    for (int32_t i = 0; i < 7; i++)
    {
        const auto k = static_cast<float>(i);
        const float a = k * 2.4F + 0.7F;
        const float out = 0.5F + 0.32F * hashNoise(k * 6.1F);
        const Vector2 at = Vector2Add(center, bent(Vector2{.x = std::cos(a) * out * r, .y = std::sin(a) * out * r}, chase.bend));
        const float size = r * (0.1F + 0.08F * hashNoise(k * 2.9F)) * (1.0F + 1.4F * chase.burn);
        const float glow = 0.5F + 0.3F * std::sin(t * (2.0F + k * 0.4F) + k);
        drawRockLump(at, size * 1.35F, a * RAD2DEG, k + 20.0F, ColorLerp(flesh, banishedVoid, 0.75F), ColorLerp(flesh, banishedVoid, 0.75F));
        drawRockLump(at, size * 0.6F, a * RAD2DEG, k + 20.0F, ColorLerp(banishedVoid, ember, glow), ColorLerp(banishedVoid, ember, std::min(1.0F, glow + 0.2F)));
    }

    // The eye. It is wide open for the last beam, and shut tight in the drag.
    float open = chase.phase == ChasePhase::answer || chase.phase == ChasePhase::strike ? 1.0F : 0.0F;
    if (chase.phase == ChasePhase::lastStand)
    {
        open = std::clamp(chase.charge * 4.0F, 0.0F, 1.0F);
    }
    for (const auto& beam : chase.beams)
    {
        open = beam.kind == ChaseBeam::eye ? std::min(1.0F, 4.0F * (1.0F - beam.tell / beam.tellMax)) : open;
    }
    const float eye = r * 0.46F;
    DrawCircleV(center, eye, ColorLerp(Palette::Crit, Palette::Void, 0.12F));
    DrawCircleV(Vector2Add(center, Vector2{.x = r * 0.09F + eye * 2.0F * open, .y = 0}), open > 0.5F ? 0.0F : eye * 1.02F, flesh);
    if (open > 0)
    {
        plateRing(center, eye * 0.64F, eye * 0.84F, 5, t * 300.0F, 16.0F, ColorLerp(Palette::Crit, Palette::Void, 0.45F));
        DrawCircleV(Vector2Subtract(center, Vector2{.x = eye * 0.25F, .y = 0}), eye * 0.4F * open, BLACK);
    }
    drawLastBeam(run, center);

    // The ship's nerve filling, round the ship itself: the rest of the HUD is gone.
    if (chase.phase == ChasePhase::lastStand && chase.charge > 0)
    {
        const float full = run.player.nerve / UpdateConstants::nerveMax;
        drawShieldGather(run.player.position, run.player.radius * 1.3F, full);
        const float ring = run.player.radius * 4.2F;
        DrawRing(run.player.position, ring, ring + 7.0F, 0, 360, 48, Fade(Palette::StructMid, 0.6F));
        DrawRing(run.player.position, ring, ring + 7.0F, -90.0F, -90.0F + 360.0F * full, 48, Palette::Charge);
    }
}

// Over everything: the pieces that fly past the near side, and the last flash.
void drawChaseFront(const Game& game)
{
    const auto& chase = game.run.chase;
    if (chase.phase != ChasePhase::drag)
    {
        return;
    }
    for (const auto& wreck : chase.wrecks)
    {
        drawWreck(chase, wreck, game.run.player.position.x + discRadius * 1.6F, true);
    }
    const auto width = static_cast<float>(game.resources.screenWidth);
    const auto height = static_cast<float>(game.resources.screenHeight);
    DrawRectangleV(Vector2{.x = chase.camera.x - width, .y = chase.camera.y - height}, Vector2{.x = width * 2, .y = height * 2},
                   Fade(Palette::Crit, chase.white));
}
} // namespace DrawDetail
