#include "draw_internal.hpp"

#include <numbers>

namespace DrawDetail
{
// What the Banished hurls: a real enemy, a meteor or a lava chunk (kind indexes the enemy kinds,
// then meteor, then lava chunk), wrapped in the energy it was charged with: turning gold plate
// rings and sparks orbiting it.
static void drawBanishedThrowable(Vector2 pos, int32_t kind, float scale, float facingDeg, Vector2 velocity)
{
    if (kind < 0 || scale <= 0.01F)
    {
        return;
    }
    const auto t = static_cast<float>(GetTime());
    const auto enemyCount = static_cast<int32_t>(enemyKinds.size());
    const float seed = static_cast<float>(kind) * 3.7F;
    float radius = 22.0F * scale;
    DrawCircleV(pos, radius * 1.5F, Fade(Palette::Crit, 0.14F));
    if (kind < enemyCount)
    {
        const auto& enemy = enemyKinds.at(static_cast<size_t>(kind));
        radius = std::clamp(enemy.radius, 14.0F, 26.0F) * scale;
        drawEnemyShape(enemy.shape, pos, radius, facingDeg, ColorLerp(enemy.color, Palette::Crit, 0.25F), seed);
    }
    else if (kind == enemyCount)
    {
        drawMeteorBossShape(pos, radius, 7, ColorLerp(Palette::StructMid, Palette::Crit, 0.25F));
    }
    else
    {
        drawLavaChunk(pos, radius, seed, velocity);
    }
    plateRing(pos, radius * 1.25F, radius * 1.42F, 3, t * 260.0F, 40.0F, Palette::Crit);
    plateRing(pos, radius * 1.6F, radius * 1.7F, 2, t * -190.0F, 90.0F, Fade(Palette::Crit, 0.6F));
    for (int32_t k = 0; k < 4; k++)
    {
        const float a = t * 5.0F + static_cast<float>(k) * 1.571F;
        DrawPoly(Vector2Add(pos, Vector2{.x = std::cos(a) * radius * 1.9F, .y = std::sin(a) * radius * 1.9F}), 4, radius * 0.16F,
                 a * RAD2DEG, ColorLerp(Palette::Crit, WHITE, 0.4F));
    }
}

// A hurled, energized throwable in flight: spinning, a wake of fading plates behind it.
void drawBanishedHurled(const BossProjectile& projectile)
{
    const auto t = static_cast<float>(GetTime());
    const float speed = Vector2Length(projectile.velocity);
    const Vector2 back = speed > 0.01F ? Vector2Scale(projectile.velocity, -1.0F / speed) : Vector2{.x = 0, .y = 1};
    for (int32_t k = 1; k <= 6; k++)
    {
        const auto fk = static_cast<float>(k);
        const Vector2 at = Vector2Add(projectile.position, Vector2Scale(back, projectile.radius * (0.9F + fk * 0.8F)));
        DrawPoly(at, 4, projectile.radius * (0.55F - fk * 0.07F), t * 300.0F + fk * 40.0F, Fade(Palette::Crit, 0.5F - fk * 0.07F));
    }
    drawBanishedThrowable(projectile.position, projectile.visualEnemyKind, 1.0F, t * 400.0F, projectile.velocity);
}

// Banished: a matte dark disc. Twelve ash-bone ticks stand round it like a clock face, no two the
// same size or shade; the tentacles come out from behind the disc between them. A tick goes short
// and dark when the tentacle beside it is staggered, so the face counts down to the eye. The eye is eclipsed: a sliver of gold shows past the disc that covers it, and when it
// opens it leaves an empty socket (the eye itself is drawn by drawBanishedEye). The body does not
// turn: only the ticks circle it, and the eye faces `facing` (the ship). `reveal` 0..1
// assembles it, the ticks closing in from outside (entry cutscene, and arriving from a ring hop).
void drawBanishedBody(Vector2 center, float size, float seed, float reveal, uint32_t brokenSeals, float eyeGlow,
                      float flash, float facing)
{
    (void)seed; // ponytail: kept in the signature for the cutscene caller; nothing random in the body now
    const auto t = static_cast<float>(GetTime());
    const float grow = std::clamp(reveal, 0.0F, 1.0F);
    const float spread = 1.0F + (1.0F - grow) * 1.4F;
    const float r = size * banishedFaceScale; // tick tips
    const Color flesh = ColorLerp(banishedFlesh, WHITE, 0.4F * flash);
    const Color bone = ColorLerp(banishedBone, Palette::Crit, 0.6F * eyeGlow);
    const Color dim = ColorLerp(banishedBone, banishedVoid, 0.6F);

    for (int32_t i = 0; i < Boss::banishedTentacleCount; i++)
    {
        // No two ticks alike: each has its own length, width and shade of bone.
        const auto fi = static_cast<float>(i);
        const bool broken = (brokenSeals >> static_cast<uint32_t>(i) & 1U) != 0;
        const float a = (t * banishedTickSpin + (1.0F - grow) * 260.0F + fi * 30.0F) * DEG2RAD;
        const Vector2 d{.x = std::cos(a), .y = std::sin(a)};
        const float length = r * (0.1F + 0.2F * hashNoise(fi * 3.1F + 1.0F)) * (broken ? 0.4F : 1.0F);
        const float width = r * (0.05F + 0.09F * hashNoise(fi * 5.7F + 2.0F));
        const Color shade = ColorLerp(bone, dim, 0.75F * hashNoise(fi * 7.3F + 3.0F));
        DrawLineEx(Vector2Add(center, Vector2Scale(d, r * 0.84F * spread)),
                   Vector2Add(center, Vector2Scale(d, (r * 0.84F + length) * spread)), width,
                   Fade(broken ? ColorLerp(dim, banishedVoid, 0.4F) : shade, grow));
    }
    DrawCircleV(center, r * 0.78F * grow, flesh);
    DrawRing(center, r * 0.6F * grow, r * 0.63F * grow, 0, 360, 48, Fade(dim, grow));
    if (eyeGlow > 0)
    {
        DrawCircleV(center, r * 0.36F * grow, BLACK); // the eye is out
        return;
    }
    // The eclipsed eye faces the ship: the sliver shows on the ship's side.
    const Vector2 toward{.x = std::cos(facing), .y = std::sin(facing)};
    DrawCircleV(center, r * 0.36F * grow, Palette::Crit);
    DrawCircleV(Vector2Subtract(center, Vector2Scale(toward, r * 0.07F)), r * 0.37F * grow, flesh);
}

// A tear the size of a tentacle: black, inside a turning broken ring of ash bone.
void drawBanishedPortal(Vector2 position, float progress)
{
    const float radius = 34.0F * std::clamp(progress, 0.0F, 1.0F);
    if (radius < 1.0F)
    {
        return;
    }
    const auto t = static_cast<float>(GetTime());
    DrawCircleV(position, radius, BLACK);
    plateRing(position, radius, radius + 6.0F, 3, t * -90.0F, 34.0F, banishedBone);
    plateRing(position, radius * 0.5F, radius * 0.5F + 3.0F, 2, t * 140.0F, 70.0F, Fade(Palette::Crit, 0.6F));
}

// A Banished tentacle is always the same seventeen points, from the same root. Resting, they
// wave free; attacking, they take the attack's shape; and between the two they are blended
// point by point, so a tentacle never vanishes or reappears: it wakes, strikes and settles.
using BanishedArm = std::array<Vector2, 17>;

static void drawBanishedArm(const BanishedArm& pts, float rootWidth, float tipWidth, Color color)
{
    drawChain(pts, rootWidth, tipWidth, color, ColorLerp(color, banishedVoid, 0.45F));
}

// `shape` eased toward `rest` by 1 - k (k 1: all shape).
static auto blendBanishedArm(const BanishedArm* rest, BanishedArm shape, float k) -> BanishedArm
{
    if (rest != nullptr && k < 1.0F)
    {
        const float e = k * k * (3.0F - 2.0F * k);
        for (size_t i = 0; i < shape.size(); i++)
        {
            shape.at(i) = Vector2Lerp(rest->at(i), shape.at(i), e);
        }
    }
    return shape;
}

// A free-waving arm: each link turns a little further from `angle`, the sway growing toward the
// tip. No two keep the same time: each has its own tempo and reach of sway, and each drifts
// between moving and hanging almost still, on its own slow clock.
static auto banishedFreeArm(Vector2 root, float angle, float length, float seed) -> BanishedArm
{
    const auto t = static_cast<float>(GetTime());
    const float tempo = 0.5F + 2.0F * hashNoise(seed * 1.3F + 5.0F);
    const float lively = std::clamp(std::sin(t * (0.15F + 0.3F * hashNoise(seed * 2.7F)) + seed) * 2.0F + 0.6F, 0.0F, 1.0F);
    const float sway = 0.05F + (0.25F + 0.5F * hashNoise(seed * 4.1F + 9.0F)) * lively;
    BanishedArm pts{};
    pts.front() = root;
    const auto links = static_cast<float>(pts.size() - 1);
    for (size_t k = 1; k < pts.size(); k++)
    {
        const float u = static_cast<float>(k - 1) / links;
        const float a = angle + sway * std::sin(t * tempo + seed * 1.9F + u * 4.2F) * (0.3F + u);
        pts.at(k) = Vector2Add(pts.at(k - 1), Vector2{.x = std::cos(a) * length / links, .y = std::sin(a) * length / links});
    }
    return pts;
}

// Tentacle `slot` at rest: a long waving chain from under the disc. `reach` scales its length.
static auto banishedRestArm(Vector2 center, float size, float instanceSeed, int32_t slot, float reach) -> BanishedArm
{
    const float angle = banishedArmAngle(slot);
    const float root = size * banishedFaceScale * 0.5F; // under the disc: draw this before the body
    return banishedFreeArm(Vector2Add(center, Vector2{.x = std::cos(angle) * root, .y = std::sin(angle) * root}), angle,
                           size * 0.88F * reach, instanceSeed * 7.0F + static_cast<float>(slot) * 13.0F);
}

// A resting tentacle (the entry cutscene overshoots `reach`). Shared so the cutscene ends on the
// fight's first frame.
void drawBanishedStub(Vector2 center, float size, float instanceSeed, int32_t slot, float reach, Color color)
{
    if (reach * size * 0.88F < size * 0.04F)
    {
        return;
    }
    drawBanishedArm(banishedRestArm(center, size, instanceSeed, slot, reach), size * 0.04F, size * 0.012F, color);
}

// The tip of an attacking tentacle: a spear point, or a claw of three fingers (open 0..1).
static void banishedTip(Vector2 at, float angle, float open, Color color, bool claw, float scale)
{
    scale *= 1.5F; // big enough to read as the business end
    const Vector2 d{.x = std::cos(angle), .y = std::sin(angle)};
    const Vector2 n{.x = -d.y, .y = d.x};
    if (!claw)
    {
        flatTriangle(Vector2Add(at, Vector2Scale(d, 30.0F * scale)), Vector2Add(at, Vector2Scale(n, 9.0F * scale)),
                     Vector2Subtract(at, Vector2Scale(n, 9.0F * scale)), color);
        flatTriangle(Vector2Subtract(at, Vector2Scale(d, 12.0F * scale)), Vector2Add(at, Vector2Scale(n, 9.0F * scale)),
                     Vector2Subtract(at, Vector2Scale(n, 9.0F * scale)), color);
        return;
    }
    for (int32_t k = -1; k <= 1; k++)
    {
        const float fa = angle + static_cast<float>(k) * (0.2F + 0.75F * open);
        const Vector2 fd{.x = std::cos(fa), .y = std::sin(fa)};
        const Vector2 fn{.x = -fd.y, .y = fd.x};
        flatTriangle(Vector2Add(at, Vector2Scale(fn, 6.0F * scale)), Vector2Subtract(at, Vector2Scale(fn, 6.0F * scale)),
                     Vector2Add(at, Vector2Scale(fd, 28.0F * scale)), color);
    }
    DrawPoly(at, 4, 10.0F * scale, angle * RAD2DEG, color);
}

// The points of a tentacle from a to b. `bend` bows it sideways and `wave` ripples it; both
// vanish at the ends, so the tip is exactly where it hits.
static auto banishedReachArm(Vector2 a, Vector2 b, float bend, float wave, float seed) -> BanishedArm
{
    const auto t = static_cast<float>(GetTime());
    const float length = std::max(Vector2Distance(a, b), 0.001F);
    const Vector2 dir = Vector2Scale(Vector2Subtract(b, a), 1.0F / length);
    const Vector2 perp{.x = -dir.y, .y = dir.x};
    BanishedArm pts{};
    for (size_t i = 0; i < pts.size(); i++)
    {
        const float f = static_cast<float>(i) / static_cast<float>(pts.size() - 1);
        const float off = bend * std::sin(std::numbers::pi_v<float> * f) +
                          wave * std::sin(t * 7.0F - f * 9.0F + seed) * 4.0F * f * (1.0F - f);
        pts.at(i) = Vector2Add(Vector2Lerp(a, b, f), Vector2Scale(perp, off));
    }
    return pts;
}

static auto banishedArmHeading(const BanishedArm& pts) -> float
{
    const Vector2 last = Vector2Subtract(pts.back(), pts.at(pts.size() - 2));
    return std::atan2(last.y, last.x);
}

// Draws a tentacle from a to b and returns the heading at its tip (the toss and the bat use this).
static auto banishedArm(Vector2 a, Vector2 b, float bend, float wave, float seed, float scale) -> float
{
    if (Vector2Distance(a, b) < 2.0F)
    {
        return 0.0F;
    }
    const BanishedArm pts = banishedReachArm(a, b, bend, wave, seed);
    drawBanishedArm(pts, 24.0F * scale, 9.0F * scale, banishedTendril);
    return banishedArmHeading(pts);
}

// An attacking tentacle takes a stance and aims, then goes. The pierce draws back in a tight S
// with a spear tip, shows its line once the aim freezes, and thrusts dead straight. The grab sways
// wide with a claw that opens as it readies, and lunges in a curve after the ship. The hurl leans
// back holding an enemy it pulled through, and whips forward to throw. The big grab is a grab at
// 1.7 times the size that aims for as long as it likes and flashes before it lunges.
//
// `rest` is the tentacle's own resting pose. From the body (no portal) the attack is that same
// tentacle: it eases out of `rest` into the stance and back into `rest` afterwards. Through a
// portal, this draws the far end coming out by the ship, growing out of the portal and hauled
// back into it; the near end, plunged into the entry portal, is drawBanishedRestingArms' part.
static void drawBanishedAttack(const Boss& boss, int32_t slot, const BanishedArm* rest)
{
    const auto idx = static_cast<size_t>(slot);
    const int32_t phase = boss.banishedPhase.at(idx);
    const auto t = static_cast<float>(GetTime());
    const float seed = static_cast<float>(boss.instanceId) * 7.0F + static_cast<float>(slot) * 13.0F;
    const bool big = boss.banishedAttackKind.at(idx) == 4;
    const bool hurl = boss.banishedAttackKind.at(idx) == 3;
    const bool grab = boss.banishedAttackKind.at(idx) == 2 || hurl || big; // the hurl holds its enemy in the same claw
    const bool portalled = boss.banishedIsFar.at(idx);
    const float scale = big ? 1.7F : 1.0F;
    const Vector2 anchor = boss.banishedAnchor.at(idx);
    const Vector2 tip = boss.banishedTip.at(idx);
    const float timer = boss.banishedTimer.at(idx);
    const float aim = boss.banishedAimAngle.at(idx);
    const Vector2 aimDir{.x = std::cos(aim), .y = std::sin(aim)};
    // Draws the tentacle and its tip; `k` is how far it has left its resting pose (body attacks).
    const auto show = [&](const BanishedArm& shape, float k, float open, Color tipColor)
    {
        const BanishedArm pts = blendBanishedArm(rest, shape, k);
        drawBanishedArm(pts, 24.0F * scale, 9.0F * scale, banishedTendril);
        banishedTip(pts.back(), banishedArmHeading(pts), open, Fade(tipColor, rest != nullptr ? k : 1.0F), grab, scale);
        return pts.back();
    };

    if (phase == 6)
    {
        // the coil: the tentacle to the ship, rings of ash bone turning tight round it
        drawBanishedPortal(anchor, portalled ? 1.0F : 0.0F);
        drawBanishedArm(banishedReachArm(anchor, tip, 0, 10.0F, seed), 24.0F * scale, 9.0F * scale, banishedTendril);
        plateRing(tip, 22.0F, 28.0F, 3, t * 240.0F, 30.0F, Palette::Crit);
        plateRing(tip, 31.0F, 34.0F, 2, t * -160.0F, 80.0F, banishedBone);
        return;
    }
    if (phase == 5)
    {
        drawBanishedPortal(anchor, 1.0F);
        return;
    }
    if (phase == 1)
    {
        // out: how far it has come out of its portal. wake: how far it has left its resting pose.
        // lock: 0 while aiming, rising to 1 as it is about to go.
        const float progress = std::clamp(1.0F - timer / banishedTentacleWindup, 0.0F, 1.0F);
        const float grown = big ? std::clamp((banishedBigAimMax - timer) / 0.5F, 0.0F, 1.0F)
                                : std::clamp((progress - 0.15F) / 0.3F, 0.0F, 1.0F);
        const float out = portalled ? grown : 1.0F;
        const float wake = std::clamp(progress / 0.3F, 0.0F, 1.0F);
        const float lock = std::clamp(1.0F - timer / (big ? banishedBigTell : banishedAimLock), 0.0F, 1.0F);
        drawBanishedPortal(anchor, portalled ? std::min(1.0F, big ? grown * 2.0F : progress * 5.0F) : 0.0F);
        if (out <= 0)
        {
            return;
        }
        const Vector2 side{.x = -aimDir.y, .y = aimDir.x};
        if (hurl)
        {
            // leaning back, the enemy held out behind; it leans further as the aim freezes
            const float lean = (slot % 2) == 0 ? 1.0F : -1.0F;
            const Vector2 held = Vector2Add(anchor, Vector2Add(Vector2Scale(aimDir, (-50.0F - 50.0F * lock) * out),
                                                                Vector2Scale(side, lean * 100.0F * out)));
            const Vector2 hand = show(banishedReachArm(anchor, held, lean * 45.0F * out, 4.0F, seed), wake, 0.5F, Palette::Crit);
            drawBanishedThrowable(hand, boss.banishedHeldKind.at(idx), out * wake, aim * RAD2DEG, Vector2{});
            if (lock > 0)
            {
                drawDangerLane(anchor, Vector2Add(anchor, Vector2Scale(aimDir, 420.0F)), 14.0F, lock, true, Palette::Accent);
            }
            return;
        }
        const float reach = 150.0F * scale * out * (grab ? 1.0F : 1.0F - 0.3F * lock); // the pierce draws back
        BanishedArm pts{};
        for (size_t i = 0; i < pts.size(); i++)
        {
            const float f = static_cast<float>(i) / static_cast<float>(pts.size() - 1);
            // an S along the aim; the grab also sways from side to side, the pierce holds still and trembles
            const float off =
                grab ? 26.0F * std::sin(2.0F * std::numbers::pi_v<float> * f) +
                           60.0F * (1.0F - lock) * std::sin(t * 3.0F + seed) *
                               std::sin(std::numbers::pi_v<float> * f)
                     : (48.0F + 14.0F * lock) * std::sin(2.0F * std::numbers::pi_v<float> * f) +
                           3.0F * lock * std::sin(t * 55.0F);
            pts.at(i) = Vector2Add(anchor, Vector2Add(Vector2Scale(aimDir, reach * f), Vector2Scale(side, off * out * scale)));
        }
        const Color hot = ColorLerp(Palette::Crit, WHITE, lock * (0.5F + 0.5F * std::sin(t * 40.0F)));
        const Vector2 point = show(pts, wake, grab ? 0.25F + 0.75F * lock : 0.0F, hot);
        if (!grab && lock > 0)
        {
            // the line it will take
            drawDangerLane(point, Vector2Add(anchor, Vector2Scale(aimDir, boss.banishedAimReach.at(idx))), 8.0F, lock, true, Palette::Accent);
        }
        if (big)
        {
            // the big one wears a turning ring; it closes and brightens as it is about to lunge
            const float r = 60.0F - 22.0F * lock;
            plateRing(point, r, r + 6.0F, 3, t * (120.0F + 400.0F * lock), 40.0F, Fade(Palette::Crit, 0.45F + 0.55F * lock));
        }
        return;
    }

    Vector2 end = tip;
    float bend = 0;
    float wave = 0;
    float portal = 1.0F;
    float open = 1.0F;
    float settle = 1.0F; // 1 striking .. 0 back in its resting pose
    const Vector2 thrown = Vector2Add(anchor, Vector2Scale(aimDir, banishedHurlRelease)); // a hurl's follow-through
    if (hurl)
    {
        end = thrown;
        wave = 5.0F;
    }
    if (phase == 2 && grab && !hurl)
    {
        const float progress = std::clamp(1.0F - timer / (big ? banishedBigLunge : banishedTentacleStrike), 0.0F, 1.0F);
        bend = Vector2Distance(anchor, tip) * 0.3F * (1.0F - progress) * ((slot % 2) == 0 ? 1.0F : -1.0F);
        wave = 8.0F;
    }
    else if (phase == 3)
    {
        const float pulled = std::clamp(1.0F - timer / banishedTentacleRetreat, 0.0F, 1.0F);
        wave = 16.0F;
        open = 0.0F;
        if (portalled)
        {
            end = Vector2Lerp(end, anchor, pulled * pulled); // hauled back into its portal
            portal = 1.0F - pulled * pulled;
        }
        else
        {
            settle = 1.0F - pulled; // from the body it does not shrink away: it settles back to rest
        }
    }
    drawBanishedPortal(anchor, portalled ? portal : 0.0F);
    if (Vector2Distance(anchor, end) >= 2.0F)
    {
        show(banishedReachArm(anchor, end, bend, wave, seed), settle, open,
             phase == 2 ? ColorLerp(Palette::Crit, WHITE, 0.5F) : Palette::Crit);
    }
}

// An attacking tentacle, coming out of its portal by the ship.
void drawBanishedTentacle(const Boss& boss, int32_t slot)
{
    const auto idx = static_cast<size_t>(slot);
    if (!boss.banishedStaggered.at(idx) && boss.banishedPhase.at(idx) != 0)
    {
        drawBanishedAttack(boss, slot, nullptr);
    }
}

// The body's tentacles (it only has its body at the start and in the finale), drawn before the
// body so they come out from behind it; paralysed ones hang limp, drained to dull bone.
void drawBanishedRestingArms(Vector2 center, const Boss& boss)
{
    const auto instanceSeed = static_cast<float>(boss.instanceId);
    for (int32_t slot = 0; slot < Boss::banishedTentacleCount; slot++)
    {
        const auto idx = static_cast<size_t>(slot);
        const float hit = std::clamp(boss.banishedTentacleHitFlash.at(idx) / UpdateConstants::hitFlashDuration, 0.0F, 1.0F);
        const bool limp = boss.banishedStaggered.at(idx);
        drawBanishedStub(center, boss.size.x, instanceSeed, slot, (limp ? 0.5F : 1.0F) * boss.banishedReveal,
                         limp ? ColorLerp(ColorLerp(banishedBone, banishedVoid, 0.6F), WHITE, hit) : banishedTendril);
    }
}

// The toss and the bat (Juggled): the tentacle holding the ship leans back with it and throws;
// the thrower follows through while a catcher reaches out at the far end; after the last throw
// three tentacles braid into one fat bat that curls back and swings.
void drawBanishedToss(const Boss& boss, Vector2 ship)
{
    if (boss.banishedTossPhase == 0)
    {
        return;
    }
    const auto t = static_cast<float>(GetTime());
    const Vector2 dir{.x = std::cos(boss.banishedTossAngle), .y = std::sin(boss.banishedTossAngle)};
    const Vector2 anchor = boss.banishedTossAnchor;
    if (boss.banishedTossPhase == 1)
    {
        drawBanishedPortal(anchor, 1.0F);
        const float heading = banishedArm(anchor, ship, 40.0F, 5.0F, 1.0F, 1.7F);
        banishedTip(ship, heading, 0.0F, Palette::Crit, true, 1.7F);
        plateRing(ship, 24.0F, 30.0F, 3, t * 240.0F, 30.0F, Palette::Crit);
        return;
    }
    if (boss.banishedTossPhase == 2)
    {
        const float p = std::clamp(1.0F - boss.banishedTossTimer / banishedTossFlight, 0.0F, 1.0F);
        // the thrower follows through and is drawn back in
        drawBanishedPortal(anchor, 1.0F - p);
        const Vector2 swung = Vector2Add(anchor, Vector2Scale(dir, 280.0F * (1.0F - p)));
        banishedTip(swung, banishedArm(anchor, swung, 0, 8.0F, 1.0F, 1.7F), 1.0F, Palette::Crit, true, 1.7F);
        // the ship's streak
        for (const float off : {-9.0F, 0.0F, 9.0F})
        {
            const Vector2 n{.x = -dir.y * off, .y = dir.x * off};
            DrawLineEx(Vector2Add(ship, n), Vector2Add(Vector2Subtract(ship, Vector2Scale(dir, 110.0F * (1.0F - p))), n), 2.0F,
                       Fade(banishedBone, 0.35F));
        }
        if (boss.banishedTossLeft > 1)
        {
            // the catcher reaches back up the ship's path
            const Vector2 next = boss.banishedTossNextAnchor;
            drawBanishedPortal(next, std::min(1.0F, p * 3.0F));
            const Vector2 hand = Vector2Lerp(next, boss.banishedTossTo, p);
            banishedTip(hand, banishedArm(next, hand, 30.0F * (1.0F - p), 6.0F, 2.0F, 1.7F), 1.0F - 0.6F * p, Palette::Crit, true, 1.7F);
        }
        return;
    }

    // The bat. swing: the heading it bends toward, curled back then whipped through. fold: extra curl.
    float swing = -2.1F;
    float fold = -1.3F;
    if (boss.banishedTossPhase == 3)
    {
        const float w = std::clamp(1.0F - boss.banishedTossTimer / banishedBatWindup, 0.0F, 1.0F);
        const float eased = w * (2.0F - w);
        swing *= eased;
        fold *= eased;
    }
    else if (boss.banishedTossPhase == 4)
    {
        const float through = std::clamp(1.0F - boss.banishedTossTimer / banishedBatSwing, 0.0F, 1.0F);
        swing = -2.1F + 2.6F * through;
        fold = -1.3F * (1.0F - through);
    }
    const bool limp = boss.banishedTossPhase == 5; // paralysed mid-curl, the ship shield-dashing through it
    const float burst = limp ? std::clamp(1.0F - boss.banishedTossTimer / banishedBatBreak, 0.0F, 1.0F) : 0.0F;
    const float aim = std::atan2(ship.y - anchor.y, ship.x - anchor.x);
    const float length = banishedBatLength;
    drawBanishedPortal(anchor, 1.0F);
    Vector2 club = anchor;
    for (int32_t k = 0; k < 3; k++)
    {
        std::array<Vector2, 17> pts{};
        Vector2 at = anchor;
        for (size_t i = 0; i < pts.size(); i++)
        {
            const float f = static_cast<float>(i) / static_cast<float>(pts.size() - 1);
            const float heading = aim + swing * (0.35F + 0.65F * f) + fold * f * f;
            const Vector2 n{.x = -std::sin(heading), .y = std::cos(heading)};
            // three strands wound round one line
            // (struck, the braid bursts apart: each strand is thrown off its own way)
            const float wind = 11.0F * std::sin(f * 9.0F + static_cast<float>(k) * 2.094F + t * (limp ? 30.0F : 4.0F)) * (1.0F - f * 0.5F) +
                               (static_cast<float>(k) - 1.0F) * 130.0F * burst * f;
            pts.at(i) = Vector2Add(at, Vector2Scale(n, wind));
            at = Vector2Add(at, Vector2{.x = std::cos(heading) * length / 16.0F, .y = std::sin(heading) * length / 16.0F});
        }
        const Color strand = limp ? ColorLerp(banishedBone, banishedVoid, 0.5F) : ColorLerp(banishedTendril, banishedBone, 0.12F * static_cast<float>(k));
        drawChain(pts, 30.0F, 16.0F, strand, ColorLerp(strand, banishedVoid, 0.45F));
        club = at;
    }
    if (!limp)
    {
        DrawPoly(club, 4, 24.0F, t * 90.0F, Palette::Crit);
    }
}

// A Doom Gaze in progress, from the finale or from the tentacle stage: charging (track 0..1 while
// the eye follows the ship, then lock 0..1 as the line freezes) or firing (life 0..1).
struct BanishedGaze
{
    bool charging;
    bool firing;
    float track;
    float lock;
    float life;
};
static auto banishedGaze(const Boss& boss) -> BanishedGaze
{
    const bool finale = boss.banishedStage == 1;
    const float timer = finale ? boss.banishedEyeTimer : boss.banishedGazeTimer;
    const bool charging = finale ? boss.banishedFinaleMove == 3 : boss.banishedGazePhase == 1;
    const bool firing = finale ? boss.banishedFinaleMove == 4 : boss.banishedGazePhase == 2;
    return BanishedGaze{.charging = charging,
                        .firing = firing,
                        .track = std::clamp(1.0F - (timer - banishedGazeLock) / banishedGazeCharge, 0.0F, 1.0F),
                        .lock = std::clamp(1.0F - timer / banishedGazeLock, 0.0F, 1.0F),
                        .life = std::clamp(1.0F - timer / banishedGazeFire, 0.0F, 1.0F)};
}

// The eye takes the size of what it is in: its body, or the background ring it looks out of.
static auto banishedEyeRadius(const Boss& boss) -> float
{
    return boss.banishedInBody ? banishedFaceRadius * 0.36F
                               : banishedSeals.at(static_cast<size_t>(std::max(boss.banishedSeal, 0))).radius * 0.3F;
}

// The eye is open for a Doom Gaze, and on the one dash that can be rammed.
static auto banishedEyeOpen(const Boss& boss) -> bool
{
    const BanishedGaze gaze = banishedGaze(boss);
    return gaze.charging || gaze.firing ||
           (boss.banishedStage == 1 && boss.banishedFinaleEyeDash && boss.banishedFinaleMove != 0);
}

// Tentacle stage: no body. The background ring it is in, lit, with twelve marks round it (one per
// tentacle, dark when paralysed), and its open eye looking out through it at the ship.
static void drawBanishedRingEye(Vector2 center, const Boss& boss, Vector2 ship)
{
    const BanishedSeal& seal = banishedSeals.at(static_cast<size_t>(std::max(boss.banishedSeal, 0)));
    const auto t = static_cast<float>(GetTime());
    const float there = std::clamp(boss.banishedReveal, 0.0F, 1.0F);
    const float r = seal.radius;
    plateRing(center, r * 0.88F, r, seal.plates, t * seal.spin, seal.gap, Fade(banishedBone, 0.5F * there));
    plateRing(center, r * 0.66F, r * 0.72F, seal.plates + 1, t * -seal.spin * 1.6F, seal.gap, Fade(banishedBone, 0.32F * there));
    for (int32_t i = 0; i < Boss::banishedTentacleCount; i++)
    {
        const bool live = !boss.banishedStaggered.at(static_cast<size_t>(i));
        const float a = (t * banishedTickSpin + static_cast<float>(i) * 30.0F) * DEG2RAD;
        const Vector2 d{.x = std::cos(a), .y = std::sin(a)};
        DrawLineEx(Vector2Add(center, Vector2Scale(d, r * 1.07F)), Vector2Add(center, Vector2Scale(d, r * (live ? 1.2F : 1.12F))),
                   std::max(2.0F, r * 0.035F), Fade(live ? banishedBone : ColorLerp(banishedBone, banishedVoid, 0.7F), there));
    }
    // Arriving: the inside of the ring goes dark, an eye opens in the darkness, and then the dark
    // takes on its body colour. Leaving runs the same thing backwards.
    const float dark = std::clamp(there / 0.3F, 0.0F, 1.0F);
    const float lid = std::clamp((there - 0.15F) / 0.45F, 0.0F, 1.0F);
    const float tint = std::clamp((there - 0.6F) / 0.4F, 0.0F, 1.0F);
    DrawCircleV(center, r * 0.62F, Fade(ColorLerp(BLACK, banishedFlesh, tint), dark));
    const float eye = banishedEyeRadius(boss);
    if (lid <= 0)
    {
        return;
    }
    const Vector2 toward = Vector2Distance(ship, center) > 1.0F ? Vector2Normalize(Vector2Subtract(ship, center)) : Vector2{.x = 0, .y = 1};
    DrawEllipse(static_cast<int32_t>(center.x), static_cast<int32_t>(center.y), eye, eye * lid,
                ColorLerp(Palette::Crit, Palette::Void, 0.12F));
    if (lid >= 1.0F)
    {
        plateRing(center, eye * 0.64F, eye * 0.84F, 5, t * 60.0F, 16.0F, ColorLerp(Palette::Crit, Palette::Void, 0.45F));
    }
    DrawCircleV(Vector2Add(center, Vector2Scale(toward, eye * 0.3F * lid)), std::min(eye * 0.4F, eye * lid * 0.85F), BLACK);
}

void drawBanishedShape(Vector2 center, const Boss& boss, Vector2 ship)
{
    if (!boss.banishedInBody)
    {
        drawBanishedRingEye(center, boss, ship);
        return;
    }
    drawBanishedRestingArms(center, boss);
    uint32_t broken = 0;
    for (int32_t i = 0; i < Boss::banishedTentacleCount; i++)
    {
        broken |= boss.banishedStaggered.at(static_cast<size_t>(i)) ? 1U << static_cast<uint32_t>(i) : 0U;
    }
    drawBanishedBody(center, boss.size.x, static_cast<float>(boss.instanceId), boss.banishedReveal, broken,
                     banishedEyeOpen(boss) ? 1.0F : 0.0F,
                     std::clamp(boss.hitFlashTimer / UpdateConstants::hitFlashDuration, 0.0F, 1.0F),
                     std::atan2(ship.y - center.y, ship.x - center.x));
}

// The lane a finale dash will take, the Doom Gaze (charging, aiming and firing), and the open
// eye (matte pale gold, a broken iris ring turning in it, the pupil on the ship).
void drawBanishedEye(const Boss& boss, Vector2 lookAt)
{
    const Vector2 pos{.x = boss.position.x + boss.size.x / 2, .y = boss.position.y + boss.size.y / 2};
    const auto t = static_cast<float>(GetTime());
    const int32_t move = boss.banishedStage == 1 ? boss.banishedFinaleMove : 0;
    const BanishedGaze gaze = banishedGaze(boss);
    const float radius = banishedEyeRadius(boss) * std::clamp(boss.banishedReveal, 0.0F, 1.0F);
    if (move == 1 || move == 2)
    {
        const Vector2 dir = Vector2Normalize(boss.chargeVelocity);
        const float left = move == 1 ? banishedDashTravel : std::max(0.0F, boss.banishedEyeTimer) * banishedDashSpeed;
        const Vector2 to = Vector2Add(pos, Vector2Scale(dir, left));
        const float tell = move == 1 ? 1.0F - boss.banishedEyeTimer / banishedDashTell : 1.0F;
        const Color lane = boss.banishedFinaleEyeDash ? Palette::Crit : Palette::Accent; // gold: the one to ram
        drawDangerLane(pos, to, banishedDiscRadius, tell, false, lane);
    }
    if (!banishedEyeOpen(boss))
    {
        return;
    }
    // the eye opens as it starts to charge
    const float opened = gaze.charging ? std::clamp(gaze.track / 0.25F, 0.0F, 1.0F) : 1.0F;
    DrawCircleV(pos, radius * opened, ColorLerp(Palette::Crit, Palette::Void, 0.12F));
    plateRing(pos, radius * 0.64F * opened, radius * 0.84F * opened, 5, t * (90.0F + 300.0F * gaze.lock), 16.0F,
              ColorLerp(Palette::Crit, Palette::Void, 0.45F));
    const Vector2 focus = gaze.charging || gaze.firing ? boss.targetPosition : lookAt;
    const Vector2 pupilDir = Vector2Distance(focus, pos) > 1.0F ? Vector2Normalize(Vector2Subtract(focus, pos)) : Vector2{.x = 0, .y = 1};
    const Vector2 pupil = Vector2Add(pos, Vector2Scale(pupilDir, radius * 0.3F * opened));
    DrawCircleV(pupil, radius * 0.4F * opened, BLACK);
    if (gaze.charging)
    {
        drawDangerLane(pos, Vector2Add(pos, Vector2Scale(pupilDir, 2400.0F)), 9.0F, gaze.track, gaze.lock > 0, Palette::Accent);
        drawBeamCharge(pupil, radius * 1.1F, gaze.track, gaze.lock, Palette::Crit); // the rings close in from outside the eye
    }
    else if (gaze.firing)
    {
        drawBeam(pupil, boss.targetPosition, 18.0F, gaze.life, Palette::Crit);
    }
}

} // namespace DrawDetail
