#include "boss_internal.hpp"

#include <numbers>

// --- The ending: the light-speed chase --------------------------------------------
//
// Beaten, the Banished bolts out of its realm at light speed and the ship goes after it. The view
// follows the Banished and the ship faces right: it moves, it does not turn. The Banished is
// wounded and takes ordinary damage at last. Brought down, it puts everything into one huge beam;
// the ship charges its nerve against it, shield-dashes through the beam and into the Banished, and
// drives it through dead planets and wrecks, faster and faster, until nothing is left of it.
//
// Nothing really travels: the scene stays put round chase.origin and the backdrop streams past.
// ----------------------------------------------------------------------------------

namespace
{
auto centerOf(const Boss& boss) -> Vector2 { return Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F)); }

void placeAt(Boss& boss, Vector2 center) { boss.position = Vector2Subtract(center, Vector2Scale(boss.size, 0.5F)); }

auto smooth(float t) -> float
{
    t = std::clamp(t, 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

// How much of the way to go this frame, the same at any frame rate.
auto ease(float rate, float deltaTime) -> float { return 1.0F - std::exp(-rate * deltaTime); }

// A point of the view, in shares of its size from the middle.
auto viewPoint(const Game& game, float x, float y) -> Vector2
{
    return Vector2Add(game.run.chase.origin, Vector2{.x = x * static_cast<float>(game.resources.screenWidth),
                                                     .y = y * static_cast<float>(game.resources.screenHeight)});
}

void setPhase(BanishedChase& chase, ChasePhase phase)
{
    chase.phase = phase;
    chase.timer = 0;
}

void clearShots(GameplayState& run)
{
    run.bullets.clear();
    run.bossProjectiles.clear();
    run.chase.beams.fill(ChaseBeam{});
    run.chase.throws.fill(ChaseThrow{});
}

// The background particles were left behind outside the realm: space has them again.
void seedSpace(Game& game)
{
    const auto place = [&]() -> Vector2
    {
        return Vector2{.x = static_cast<float>(GetRandomValue(0, game.resources.screenWidth)),
                       .y = static_cast<float>(GetRandomValue(0, game.resources.screenHeight))};
    };
    game.run.stars.resize(260);
    for (auto& star : game.run.stars)
    {
        star = Star{.position = place(), .radius = static_cast<float>(GetRandomValue(10, 20)) / 10.0F};
    }
    game.run.bgParticles.resize(110);
    for (auto& mote : game.run.bgParticles)
    {
        const auto color = static_cast<size_t>(GetRandomValue(0, static_cast<int32_t>(Palette::AmbientDustColors.size()) - 2));
        mote = BgParticle{.position = place(),
                          .velocity = Vector2{},
                          .radius = static_cast<float>(GetRandomValue(15, 40)) / 10.0F,
                          .color = Fade(Palette::AmbientDustColors.at(color), 0.5F)};
    }
}

// The beam that ends the fight goes off at the ship. Not blocked, not dodged: it lands.
void missLastBeam(Game& game, Boss& boss)
{
    auto& run = game.run;
    bossQteEnd(run);
    run.player.immunityTimer = 0;
    // Half its health at the most: a full ship always gets a second try, not the whole run again.
    damagePlayer(game, std::min(enemyDamage(run, chaseLastBeamDamage), static_cast<int32_t>(std::ceil(run.player.maxHealth / 2))));
    if (run.player.health <= 0)
    {
        return;
    }
    // It has to gather itself again, and so does the ship.
    bossQteBegin(run, boss.instanceId, QteKind::Chase);
    run.player.nerve = 0;
    run.chase.shipFrom = run.player.position;
    run.chase.beamFade = 1.0F;
    setPhase(run.chase, ChasePhase::lastStand);
    run.chase.timer = chaseReelTime * 0.4F;
}

// --- The fight ---------------------------------------------------------------------

auto freeBeam(BanishedChase& chase) -> ChaseBeam&
{
    for (auto& beam : chase.beams)
    {
        if (beam.kind == ChaseBeam::none)
        {
            return beam;
        }
    }
    return chase.beams.back();
}

void addBeam(BanishedChase& chase, int32_t kind, Vector2 from, Vector2 to, float half, float tell)
{
    freeBeam(chase) = ChaseBeam{.kind = kind, .from = from, .to = to, .half = half, .tell = tell, .tellMax = tell, .fire = chaseBeamFire};
}

void addThrow(BanishedChase& chase, Vector2 at, Vector2 dir, float delay)
{
    for (auto& hurl : chase.throws)
    {
        if (hurl.timer <= 0)
        {
            hurl = ChaseThrow{.at = at, .dir = dir, .timer = delay + chaseThrowTell,
                              .enemyKind = GetRandomValue(0, static_cast<int32_t>(enemyKinds.size()) + 1)};
            return;
        }
    }
}

// Enemies out of portals: a column ahead, one after another, or from above and below at once.
void hurlColumn(Game& game, int32_t count)
{
    const int32_t skip = GetRandomValue(0, count); // the gap
    for (int32_t i = 0; i <= count; i++)
    {
        const float y = -0.38F + 0.76F * static_cast<float>(i) / static_cast<float>(count);
        if (i != skip)
        {
            addThrow(game.run.chase, viewPoint(game, 0.4F, y), Vector2{.x = -1, .y = 0}, 0.16F * static_cast<float>(i));
        }
    }
}

void hurlFlank(Game& game, int32_t pairs)
{
    const Vector2 ship = game.run.player.position;
    for (int32_t i = 0; i < pairs * 2; i++)
    {
        const float side = (i % 2) == 0 ? -1.0F : 1.0F;
        const int32_t pair = i / 2;
        const Vector2 at{.x = ship.x + 160.0F + 210.0F * static_cast<float>(pair), .y = viewPoint(game, 0, 0.42F * side).y};
        addThrow(game.run.chase, at, Vector2Normalize(Vector2Subtract(ship, at)), 0.28F * static_cast<float>(i));
    }
}

// Never the same thing twice running; past half health the beams come with company.
void startChaseAttack(Game& game, Boss& boss)
{
    auto& chase = game.run.chase;
    const bool desperate = boss.health * 2 < boss.maxHealth;
    int32_t kind = GetRandomValue(0, ChaseAttack::count - 2);
    kind += kind >= chase.attack ? 1 : 0;
    chase.attack = kind;
    chase.repeats = 0;
    const float tell = desperate ? chaseBeamTell * 0.82F : chaseBeamTell;
    const Vector2 ship = game.run.player.position;
    const Vector2 left = viewPoint(game, -0.6F, 0);
    float lasts = tell + chaseBeamFire;
    switch (kind)
    {
    case ChaseAttack::gaze:
        chase.repeats = desperate ? 2 : 1;
        addBeam(chase, ChaseBeam::eye, centerOf(boss), left, chaseEyeBeamHalf, tell);
        break;
    case ChaseAttack::rows:
    {
        constexpr int32_t rows = 6;
        const float step = static_cast<float>(game.resources.screenHeight) * 0.8F / (rows - 1);
        const float top = viewPoint(game, 0, -0.4F).y;
        const int32_t under = std::clamp(static_cast<int32_t>(std::round((ship.y - top) / step)), 0, rows - 1);
        const int32_t stride = GetRandomValue(0, 1) == 0 ? 2 : 3; // coprime enough to spread them out
        for (int32_t i = 0; i < (desperate ? 4 : 3); i++)
        {
            const int32_t row = stride == 2 ? (under + i * 2 + (i * 2 >= rows ? 1 : 0)) % rows : (under + i) % rows;
            const float y = top + step * static_cast<float>(row);
            addBeam(chase, ChaseBeam::arm, Vector2{.x = centerOf(boss).x - 60.0F, .y = y}, Vector2{.x = left.x, .y = y},
                    chaseArmBeamHalf, tell);
        }
        break;
    }
    case ChaseAttack::columns:
    {
        const int32_t count = desperate ? 4 : 3;
        for (int32_t i = 0; i < count; i++)
        {
            // one on the ship, the rest to either side of it, turn about
            const float side = (i % 2) == 0 ? 1.0F : -1.0F;
            const int32_t out = (i + 1) / 2;
            const float x = ship.x + side * 190.0F * static_cast<float>(out);
            const float up = (i % 2) == 0 ? -1.0F : 1.0F;
            addBeam(chase, ChaseBeam::portal, Vector2{.x = x, .y = viewPoint(game, 0, 0.43F * up).y},
                    Vector2{.x = x, .y = viewPoint(game, 0, -0.6F * up).y}, chaseColumnBeamHalf, tell + 0.14F * static_cast<float>(i));
        }
        lasts += 0.14F * static_cast<float>(count);
        break;
    }
    case ChaseAttack::hurlAhead:
        hurlColumn(game, desperate ? 6 : 5);
        lasts = 1.9F;
        break;
    default:
        hurlFlank(game, desperate ? 3 : 2);
        lasts = 1.9F;
        break;
    }
    if (desperate && kind != ChaseAttack::hurlAhead && kind != ChaseAttack::hurlFlank && GetRandomValue(0, 1) == 0)
    {
        hurlFlank(game, 1);
    }
    chase.rest = lasts + static_cast<float>(GetRandomValue(35, 70)) / 100.0F;
    playSFX(game, game.resources.sounds.bossWindUp);
}

void updateChaseShots(Game& game, Boss& boss, float deltaTime)
{
    auto& run = game.run;
    auto& chase = run.chase;
    for (auto& beam : chase.beams)
    {
        if (beam.kind == ChaseBeam::none)
        {
            continue;
        }
        if (beam.kind == ChaseBeam::eye)
        {
            beam.from = centerOf(boss);
            beam.to.y = beam.from.y;
        }
        if (beam.tell > 0)
        {
            beam.tell -= deltaTime;
            if (beam.tell <= 0)
            {
                playSFX(game, game.resources.sounds.beamFire);
            }
            continue;
        }
        beam.fire -= deltaTime;
        const bool open = beam.fire < chaseBeamFire * 0.92F && beam.fire > chaseBeamFire * 0.18F; // while it is drawn wide
        if (open && !run.player.shieldActive && !run.player.dashing &&
            CheckCollisionCircleLine(run.player.position, beam.half + run.player.radius * 0.7F, beam.from, beam.to))
        {
            hitByBanished(game, banishedGazeDamage);
        }
        if (beam.fire <= 0)
        {
            const bool again = beam.kind == ChaseBeam::eye && chase.repeats > 0;
            beam.kind = ChaseBeam::none;
            if (again)
            {
                chase.repeats--;
                addBeam(chase, ChaseBeam::eye, centerOf(boss), viewPoint(game, -0.6F, 0), chaseEyeBeamHalf, chaseBeamTell * 0.75F);
                chase.rest += chaseBeamTell * 0.75F + chaseBeamFire;
            }
        }
    }
    for (auto& hurl : chase.throws)
    {
        if (hurl.timer <= -chaseThrowShut)
        {
            continue;
        }
        const bool held = hurl.timer > 0;
        hurl.timer -= deltaTime;
        if (held && hurl.timer <= 0)
        {
            run.bossProjectiles.push_back(BossProjectile{.position = hurl.at,
                                                         .velocity = Vector2Scale(hurl.dir, chaseThrowSpeed),
                                                         .radius = 22,
                                                         .homing = false,
                                                         .active = true,
                                                         .fromPlayer = false,
                                                         .damage = banishedHurlDamage,
                                                         .health = 2,
                                                         .isMeteor = false,
                                                         .visualEnemyKind = hurl.enemyKind,
                                                         .energized = true});
        }
    }
}

void beginLastStand(Game& game, Boss& boss)
{
    auto& run = game.run;
    clearShots(run);
    bossQteBegin(run, boss.instanceId, QteKind::Chase);
    run.player.nerve = 0;
    run.chase.shipFrom = run.player.position;
    setPhase(run.chase, ChasePhase::lastStand);
    spawnKillExplosion(run, centerOf(boss), Palette::Crit, 50, 2.4F);
    playSFX(game, game.resources.sounds.critical);
}

void updateChaseFight(Game& game, Boss& boss, float deltaTime)
{
    auto& chase = game.run.chase;
    const Vector2 center = centerOf(boss);

    // It weaves; under its own eye beam it lines up with the ship until the aim freezes.
    float y = viewPoint(game, 0, 0.2F * std::sin(chase.timer * 0.9F)).y;
    float rate = 1.8F;
    for (const auto& beam : chase.beams)
    {
        if (beam.kind == ChaseBeam::eye)
        {
            y = beam.tell > chaseBeamLock ? game.run.player.position.y : center.y;
            rate = 4.2F;
        }
        else if (beam.kind == ChaseBeam::arm)
        {
            y = center.y; // its arms hold the beams: it keeps still
        }
    }
    const float x = viewPoint(game, chaseBossX + 0.02F * std::sin(chase.timer * 1.7F), 0).x;
    placeAt(boss, Vector2{.x = Lerp(center.x, x, ease(2.0F, deltaTime)), .y = Lerp(center.y, y, ease(rate, deltaTime))});

    updateChaseShots(game, boss, deltaTime);
    chase.rest -= deltaTime;
    if (chase.rest <= 0)
    {
        startChaseAttack(game, boss);
    }

    // It is bleeding out: a weapon that barely reaches it still gets there.
    chase.bleed += static_cast<float>(boss.maxHealth) * deltaTime / chaseBleedTime;
    if (chase.bleed >= 1.0F)
    {
        boss.health = std::max(1, boss.health - static_cast<int32_t>(chase.bleed));
        chase.bleed -= std::floor(chase.bleed);
    }
    if (boss.health <= 1)
    {
        beginLastStand(game, boss);
    }
}

// --- The cutscenes -----------------------------------------------------------------

// Beaten in its realm: it reels, winds up and is gone; the ship turns, braces and follows.
void updateChaseJump(Game& game, Boss& boss, float deltaTime)
{
    auto& run = game.run;
    auto& chase = run.chase;
    const float t = chase.timer;

    if (t < chaseBolt)
    {
        const float pull = smooth((t - chaseReelTime) / (chaseBolt - chaseReelTime));
        const float shudder = 5.0F * std::sin(t * 47.0F) * (1.0F - pull);
        placeAt(boss, Vector2Add(chase.bossFrom, Vector2{.x = shudder - 90.0F * pull, .y = 0}));
        chase.flow = 0.35F * pull;
    }
    else if (t < chaseLaunch + 0.9F)
    {
        const float d = t - chaseBolt;
        placeAt(boss, Vector2Add(chase.bossFrom, Vector2{.x = -90.0F + 5200.0F * d * d, .y = 0}));
        chase.flow = 1.0F;
    }
    else
    {
        // Caught up with: it slides back into view ahead, and the new bar fills.
        const float in = smooth((t - chaseLaunch - 0.9F) / (chaseJumpTime - chaseLaunch - 0.9F));
        placeAt(boss, viewPoint(game, Lerp(0.8F, chaseBossX, in), 0));
        chase.flow = 1.0F;
        boss.health = std::max(1, static_cast<int32_t>(static_cast<float>(boss.maxHealth) * in));
        boss.trailHealth = static_cast<float>(boss.health);
    }

    // The ship turns after it, braces, and goes.
    if (t > chaseBolt)
    {
        chase.aim = steerHeading(chase.aim, Vector2{.x = 1, .y = 0}, 6.0F * deltaTime);
    }
    const float brace = smooth((t - chaseBolt - 0.2F) / (chaseLaunch - chaseBolt - 0.2F));
    const float go = smooth((t - chaseLaunch) / 0.35F);
    const float settle = smooth((t - chaseLaunch - 0.25F) / 1.1F);
    run.player.position = Vector2Add(chase.shipFrom, Vector2{.x = -70.0F * brace * (1.0F - go) + 200.0F * go * (1.0F - settle), .y = 0});
    run.player.dashing = t > chaseLaunch && t < chaseLaunch + 1.0F;
    run.player.shieldActive = run.player.dashing;
    chase.speed = smooth((t - chaseLaunch) / 0.9F);
    chase.space = smooth((t - chaseLaunch) / 0.7F);
    chase.camera = Vector2Lerp(chase.shipFrom, chase.origin, smooth((t - chaseBolt) / 1.6F));
    chase.zoom = 1.0F + 0.12F * brace * (1.0F - go);

    if (t - deltaTime < chaseBolt && t >= chaseBolt)
    {
        spawnKillExplosion(run, centerOf(boss), Palette::Crit, 46, 2.6F);
        playSFX(game, game.resources.sounds.nerveRelease);
    }
    if (t - deltaTime < chaseLaunch && t >= chaseLaunch)
    {
        playSFX(game, game.resources.sounds.nerveRelease);
    }
    if (t < chaseJumpTime)
    {
        return;
    }
    bossQteEnd(run);
    boss.health = boss.maxHealth;
    run.player.immunityTimer = 1.0F;
    chase.aim = Vector2{.x = 1, .y = 0};
    chase.rest = 1.0F;
    setPhase(chase, ChasePhase::fight);
    run.achievementToast = "It is wounded. Bring it down!";
    run.achievementToastTimer = 3.0F;
}

// The biggest beam it has gathers; the ship's nerve gathers against it while the key is held.
void updateChaseLastStand(Game& game, Boss& boss, float deltaTime)
{
    auto& run = game.run;
    auto& chase = run.chase;
    const float settle = smooth(chase.timer / chaseReelTime);
    const float shudder = 6.0F * std::sin(chase.timer * 47.0F) * (1.0F - settle);
    placeAt(boss, Vector2Lerp(centerOf(boss), Vector2Add(viewPoint(game, chaseBossX, 0), Vector2{.x = shudder, .y = 0}), ease(3.5F, deltaTime)));
    run.player.position = Vector2Lerp(chase.shipFrom, viewPoint(game, chaseShipX, 0), settle);
    const float into = chase.timer - chaseReelTime;
    chase.charge = std::clamp(into / chaseChargeTime, 0.0F, 1.0F);
    if (into < 0)
    {
        return;
    }
    if (into - deltaTime < 0)
    {
        run.qtePrompt = QtePrompt::Nerve;
        run.qteTimer = chaseChargeTime;
        run.qteTimerMax = chaseChargeTime;
        playSFX(game, game.resources.sounds.bossWindUp);
    }
    const bool held = nerveDown(game);
    if (held && !chase.held)
    {
        playSFX(game, game.resources.sounds.nerveCharge);
    }
    chase.held = held;
    run.player.nerve = std::clamp(run.player.nerve + UpdateConstants::nerveMax * deltaTime * (held ? 1.0F / chaseNerveTime : -0.35F), 0.0F,
                                  UpdateConstants::nerveMax);
    if (run.player.nerve < UpdateConstants::nerveMax && into < chaseChargeTime)
    {
        return;
    }
    const bool ready = run.player.nerve >= UpdateConstants::nerveMax;
    chase.charge = 1.0F;
    chase.ready = ready;
    chase.beamReach = 0;
    run.qtePrompt = ready ? QtePrompt::Parry : QtePrompt::None;
    run.qteTimer = ready ? chaseAnswerTime : 0;
    run.qteTimerMax = run.qteTimer;
    playSFX(game, game.resources.sounds.beamFire);
    setPhase(chase, ChasePhase::answer);
}

// The beam comes down the screen at the ship. Charged, it can be met head on.
void updateChaseAnswer(Game& game, Boss& boss)
{
    auto& run = game.run;
    auto& chase = run.chase;
    const float span = chase.ready ? chaseAnswerTime : 0.35F;
    chase.beamReach = std::clamp(chase.timer / span, 0.0F, 1.0F);
    if (chase.ready && qteReadInput(game, QtePrompt::Parry) > 0)
    {
        run.qtePrompt = QtePrompt::None;
        run.qteTimerMax = 0;
        run.player.nerve = 0;
        run.player.shieldActive = true;
        chase.shipFrom = run.player.position;
        playSFX(game, game.resources.sounds.critical);
        setPhase(chase, ChasePhase::strike);
        return;
    }
    if (chase.timer >= span)
    {
        run.qtePrompt = QtePrompt::None;
        missLastBeam(game, boss);
    }
}

// Braced behind the shield, then straight up the middle of the beam.
void updateChaseStrike(Game& game, Boss& boss, float deltaTime)
{
    auto& run = game.run;
    auto& chase = run.chase;
    const Vector2 target = Vector2Subtract(centerOf(boss), Vector2{.x = banishedDiscRadius * 0.95F, .y = 0});
    const Vector2 braced = Vector2Subtract(chase.shipFrom, Vector2{.x = 70.0F, .y = 0});
    chase.beamReach = std::min(1.0F, chase.beamReach + deltaTime / 0.14F);
    if (chase.timer < chaseBraceTime)
    {
        run.player.position = Vector2Lerp(chase.shipFrom, braced, smooth(chase.timer / chaseBraceTime));
        return;
    }
    run.player.dashing = true;
    run.player.shieldDashing = true;
    const float d = std::clamp((chase.timer - chaseBraceTime) / chaseDashTime, 0.0F, 1.0F);
    run.player.position = Vector2Lerp(braced, target, d * d);
    chase.zoom = 1.0F + 0.1F * d * d;
    if (d < 1.0F)
    {
        return;
    }
    chase.charge = 0;
    chase.bossFrom = centerOf(boss);
    boss.hitFlashTimer = UpdateConstants::hitFlashDuration;
    spawnKillExplosion(run, target, Palette::Crit, 70, 3.4F);
    playSFX(game, game.resources.sounds.explosion);
    triggerBossShieldDashShake(game);
    setPhase(chase, ChasePhase::drag);
    chase.wrecks.fill(ChaseWreck{});
    float when = chaseFirstWreck;
    float gap = 1.15F;
    for (size_t i = 0; i < chase.wrecks.size(); i++)
    {
        const bool ship = (i % 3) == 1;
        chase.wrecks.at(i) = ChaseWreck{.ship = ship,
                                        .seed = static_cast<float>(GetRandomValue(1, 900)),
                                        .y = static_cast<float>(GetRandomValue(-60, 60)),
                                        .size = static_cast<float>(ship ? GetRandomValue(620, 820) : GetRandomValue(170, 290)),
                                        .hitAt = when};
        when += gap;
        gap *= 0.84F;
    }
}

void endBanishedChase(Game& game, Boss& boss)
{
    earnBossAchievement(game, BossAchievement::Banished);
    recordBossKilled(game, boss);
    boss.health = -999999;
    game.resources.achievements.infiniteModeUnlocked = true;
    saveAchievements(game.resources.achievements);
    bossQteEnd(game.run);
    game.run.qteAimRelease = 0;
    game.run.deathParticles.clear();
    game.run.chase = BanishedChase{};
    game.state = GameState::ENDING;
    game.run.player.position = Vector2{.x = static_cast<float>(game.resources.windowWidth) * 0.75F,
                                       .y = static_cast<float>(game.resources.windowHeight) * 0.6F};
}

// The ship has it on its shield and does not stop.
void updateChaseDrag(Game& game, Boss& boss, float deltaTime)
{
    auto& run = game.run;
    auto& chase = run.chase;
    const float t = chase.timer;
    const float whole = std::clamp(t / chaseDragTime, 0.0F, 1.0F);
    chase.speed = 1.0F + chaseDragSpeedUp * whole * whole;
    chase.bend = smooth(t / 0.5F) * (0.55F + 0.45F * whole);
    chase.burn = smooth((t - 0.8F) / (chaseDragTime - 0.8F));
    chase.zoom = 1.1F + 0.16F * whole;

    const Vector2 shiver{.x = 3.0F * whole * std::sin(t * 61.0F), .y = 4.0F * whole * std::sin(t * 43.0F)};
    const Vector2 center = Vector2Add(Vector2Lerp(chase.bossFrom, viewPoint(game, chaseDragX, 0), smooth(t / 1.1F)), shiver);
    placeAt(boss, center);
    run.player.dashing = true;
    run.player.shieldActive = true;
    run.player.shieldDashing = true;
    run.player.position = Vector2Subtract(center, Vector2{.x = banishedDiscRadius * Lerp(0.95F, 0.68F, chase.bend) * (1.0F - 0.3F * chase.burn), .y = 0});

    // What burns off it streams away behind.
    chase.shed += deltaTime * (26.0F + 60.0F * whole);
    for (; chase.shed >= 1.0F; chase.shed -= 1.0F)
    {
        const auto across = static_cast<float>(GetRandomValue(-100, 100)) / 100.0F;
        const float life = static_cast<float>(GetRandomValue(30, 60)) / 100.0F;
        run.deathParticles.push_back(Particle{.position = Vector2Add(center, Vector2{.x = 20.0F - 70.0F * across * across, .y = across * banishedDiscRadius}),
                                              .velocity = Vector2{.x = -14.0F * chase.speed, .y = across * 3.0F},
                                              .radius = static_cast<float>(GetRandomValue(2, 6)),
                                              .life = life,
                                              .maxLife = life,
                                              .color = GetRandomValue(0, 2) == 0 ? Palette::Crit : Palette::ElementBurn});
    }

    for (auto& wreck : chase.wrecks)
    {
        if (wreck.hitAt <= 0 || t < wreck.hitAt || wreck.broken)
        {
            continue;
        }
        wreck.broken = true;
        boss.hitFlashTimer = UpdateConstants::hitFlashDuration;
        spawnKillExplosion(run, Vector2Add(center, Vector2{.x = banishedDiscRadius * 0.6F, .y = 0}), wreck.ship ? Palette::BloomRust : Palette::Haze, 26, 3.2F);
        playSFX(game, wreck.ship ? game.resources.sounds.explosion : game.resources.sounds.rockBreak);
    }

    // The last of it goes in one flash, and the flash takes the screen.
    chase.white = smooth((t - chaseDragTime) / chaseWhiteTime);
    if (t - deltaTime < chaseDragTime && t >= chaseDragTime)
    {
        spawnKillExplosion(run, center, Palette::Crit, 120, 5.0F);
        playSFX(game, game.resources.sounds.victory);
    }
    if (t >= chaseDragTime + chaseWhiteTime + 0.35F)
    {
        endBanishedChase(game, boss);
    }
}

// What both the fight and the cutscenes need every frame.
void tickChase(BanishedChase& chase, float deltaTime)
{
    chase.timer += deltaTime;
    chase.scroll += chase.speed * chaseCruise * deltaTime;
    chase.beamFade = std::max(0.0F, chase.beamFade - deltaTime / 0.5F);
}
} // namespace

auto chaseRunning(const GameplayState& run) -> bool { return run.chase.phase != ChasePhase::none; }

auto cameraCenter(const GameplayState& run) -> Vector2 { return chaseRunning(run) ? run.chase.camera : run.player.position; }

// The ship stays in view, and behind the Banished.
void keepShipInChase(Game& game)
{
    auto& ship = game.run.player.position;
    const Vector2 low = viewPoint(game, -0.47F, -0.44F);
    const Vector2 high = viewPoint(game, chaseBossX, 0.44F);
    ship.x = std::clamp(ship.x, low.x, high.x - banishedDiscRadius - 70.0F);
    ship.y = std::clamp(ship.y, low.y, high.y);
}

void beginBanishedChase(Game& game, Boss& boss)
{
    auto& run = game.run;
    const Vector2 facing = aimAtMouse(game);
    bossQteBegin(run, boss.instanceId, QteKind::Chase);
    clearShots(run);
    run.enemies.clear();
    run.eliteHazards.clear();
    run.asteroids.clear();
    run.gasHazards.clear();
    run.mines.clear();
    run.chase = BanishedChase{};
    auto& chase = run.chase;
    setPhase(chase, ChasePhase::jump);
    chase.aim = facing;
    chase.shipFrom = run.player.position;
    chase.camera = run.player.position;
    chase.origin = Vector2Subtract(run.player.position, Vector2{.x = chaseShipX * static_cast<float>(game.resources.screenWidth), .y = 0});
    chase.bossFrom = centerOf(boss);
    seedSpace(game);

    // A new bar, sized to the ship's own firepower so that the fight is short for every build.
    boss.maxHealth = std::max(400, static_cast<int32_t>(estimatePlayerDps(game) * chaseFightTime));
    boss.health = 1;
    boss.banishedStage = 3;
    boss.banishedInBody = true;
    boss.banishedReveal = 1;
    boss.banishedHop = 0;
    boss.banishedTear = 0;
    boss.banishedTossPhase = 0;
    boss.banishedFinaleEyeDash = false;
    boss.beamRelays = 0;
    auto& player = run.player;
    player.grabbed = false;
    player.grabbingTentacle = -1;
    player.launched = false;
    player.launchTargetTentacle = -1;
    player.launchRound = 0;
}

// From updateBanished, on game time: only the fight runs here.
void updateBanishedChase(Game& game, Boss& boss, float deltaTime)
{
    if (game.run.chase.phase == ChasePhase::fight)
    {
        tickChase(game.run.chase, deltaTime);
        updateChaseFight(game, boss, deltaTime);
    }
}

// From updateBossQte, on real time: the cutscenes.
void updateChaseCutscene(Game& game, Boss& boss, float deltaTime)
{
    tickChase(game.run.chase, deltaTime);
    boss.hitFlashTimer = std::max(0.0F, boss.hitFlashTimer - deltaTime);
    game.run.player.immunityTimer = 0; // no blinking: nothing hits it here but the scene itself
    switch (game.run.chase.phase)
    {
    case ChasePhase::jump:
        updateChaseJump(game, boss, deltaTime);
        return;
    case ChasePhase::lastStand:
        updateChaseLastStand(game, boss, deltaTime);
        return;
    case ChasePhase::answer:
        updateChaseAnswer(game, boss);
        return;
    case ChasePhase::strike:
        updateChaseStrike(game, boss, deltaTime);
        return;
    case ChasePhase::drag:
        updateChaseDrag(game, boss, deltaTime);
        return;
    default:
        bossQteEnd(game.run);
        return;
    }
}

// Weapon fire: the only time the Banished feels it.
void damageChasedBanished(Game& game, Boss& boss, int32_t amount)
{
    if (game.run.chase.phase == ChasePhase::fight)
    {
        boss.health = std::max(1, boss.health - amount);
        boss.hitFlashTimer = UpdateConstants::hitFlashDuration;
    }
}
