#include "boss_internal.hpp"

#include <numbers>

void spawnBanished(GameplayState& run)
{
    run.bossSpawnCount++;

    Boss boss{.position = Vector2{.x = -banishedSize / 2, .y = -banishedSize / 2},
              .size = Vector2{.x = banishedSize, .y = banishedSize},
              .color = Palette::Void,
              .baseColor = Palette::Void,
              .health = banishedHealth,
              .maxHealth = banishedHealth,
              .state = BossState::IDLE,
              .attack = BossAttack::Barrage,
              .moveset = {},
              .attackTimer = 999999.0F,
              .stateTimer = 0,
              .targetPosition = Vector2{},
              .slamHit = false,
              .beamShieldLatched = false,
              .wormholeBeamOrigin = Vector2{},
              .chargeVelocity = Vector2{},
              .barrageTimer = 0,
              .hitByDash = false,
              .isMega = true,
              .isSwarm = false,
              .strafePhase = 0,
              .hitFlashTimer = 0,
              .shape = BossShape::HexPlated,
              .isBeltbreaker = false,
              .instanceId = run.bossSpawnCount,
              .isBanished = true};

    boss.banishedAttackGate = banishedOpeningGrace;
    run.bosses.push_back(std::move(boss));
}

auto banishedBodyTouches(const Boss& boss, Vector2 at, float radius) -> bool
{
    return boss.banishedInBody && boss.banishedReveal > 0.5F && // not while it is inside a tear
           Vector2Distance(Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F)), at) < banishedDiscRadius + radius;
}

// Its hits follow the game's rule: none lands while the ship is still immune from the last one.
void hitByBanished(Game& game, int32_t base)
{
    if (game.run.player.immunityTimer <= 0)
    {
        damagePlayer(game, enemyDamage(game.run, base));
    }
}

// The realm wraps: the ship just jumped from one edge to the other. Everything in play jumps with
// it, so the crossing does not shake off an attack or show at all.
void shiftBanishedRealm(GameplayState& run, Vector2 jump)
{
    const auto move = [&](Vector2& at) { at = Vector2Add(at, jump); };
    for (auto& boss : run.bosses)
    {
        move(boss.position);
        move(boss.targetPosition);
        move(boss.banishedBigShipPrev);
        move(boss.banishedPrev);
        move(boss.banishedTossAnchor);
        move(boss.banishedTossNextAnchor);
        move(boss.banishedTossFrom);
        move(boss.banishedTossTo);
        move(boss.banishedShipPrev);
        move(boss.banishedCageCenter);
        for (Vector2& at : boss.beamPath)
        {
            move(at);
        }
        for (Vector2& at : boss.banishedChaseAt)
        {
            move(at);
        }
        for (size_t i = 0; i < boss.banishedAnchor.size(); i++)
        {
            move(boss.banishedAnchor.at(i));
            move(boss.banishedTip.at(i));
        }
    }
    for (auto& projectile : run.bossProjectiles)
    {
        move(projectile.position);
    }
    for (auto& bullet : run.bullets)
    {
        move(bullet.position);
    }
    for (auto& particle : run.deathParticles)
    {
        move(particle.position);
    }
}

// Where background seal `index` shows in the world. The background repeats, so there are many
// copies: this is the one nearest `near`.
static auto banishedSealWorld(int32_t index, Vector2 ship, Vector2 near) -> Vector2
{
    const Vector2 tile{.x = 2.0F * punctumTrapHalfWidth * banishedSealParallax,
                       .y = 2.0F * punctumTrapHalfHeight * banishedSealParallax};
    const Vector2 at = Vector2Add(banishedSeals.at(static_cast<size_t>(index)).at, Vector2Scale(ship, 1.0F - banishedSealParallax));
    return Vector2{.x = at.x - tile.x * std::floor((at.x - near.x) / tile.x + 0.5F),
                   .y = at.y - tile.y * std::floor((at.y - near.y) / tile.y + 0.5F)};
}

// Tentacle stage: the eye rides its background ring (which drifts as the ship moves), and when
// the ship gets away from that ring it shuts and opens again in the ring nearest the ship. A
// body left over from the start or the finale dissolves the same way. Attacks go on throughout.
static void updateBanishedHop(GameplayState& run, Boss& boss, Vector2 center, float deltaTime)
{
    const Vector2 ship = run.player.position;
    const auto place = [&](Vector2 at) { boss.position = Vector2Subtract(at, Vector2Scale(boss.size, 0.5F)); };
    if (boss.banishedHop > 0)
    {
        const float before = boss.banishedHop;
        boss.banishedHop += deltaTime;
        if (before <= banishedHopLeave && boss.banishedHop > banishedHopLeave)
        {
            // Open in the ring nearest the ship (another one than it just left).
            const int32_t left = boss.banishedInBody ? -1 : boss.banishedSeal;
            float best = 0;
            for (int32_t i = 0; i < Boss::banishedSealCount; i++)
            {
                const float dist = Vector2Distance(banishedSealWorld(i, ship, ship), ship);
                if (i != left && (boss.banishedSeal == left || dist < best))
                {
                    boss.banishedSeal = i;
                    best = dist;
                }
            }
            boss.banishedInBody = false;
            place(banishedSealWorld(boss.banishedSeal, ship, ship));
        }
        else if (!boss.banishedInBody)
        {
            place(banishedSealWorld(boss.banishedSeal, ship, center));
        }
        const float arriving = (boss.banishedHop - banishedHopLeave) / banishedHopArrive;
        boss.banishedReveal = boss.banishedHop < banishedHopLeave ? 1.0F - boss.banishedHop / banishedHopLeave
                                                                  : std::min(arriving, 1.0F);
        if (arriving >= 1.0F)
        {
            boss.banishedHop = 0;
        }
        return;
    }
    if (!boss.banishedInBody)
    {
        place(banishedSealWorld(boss.banishedSeal, ship, center));
    }
    const bool away = boss.banishedInBody || Vector2Distance(center, ship) > banishedHopAway;
    boss.banishedAway = away && boss.banishedGazePhase == 0 ? boss.banishedAway + deltaTime : 0;
    if (boss.banishedInBody || boss.banishedAway >= banishedHopDelay)
    {
        boss.banishedAway = 0;
        boss.banishedHop = 0.0001F;
    }
}

void damageBanishedEyeBurst(Game& game, Boss& boss, int32_t divisor)
{
    const auto amount = std::max(1, boss.maxHealth / divisor);
    boss.health -= amount;
    boss.hitFlashTimer = UpdateConstants::hitFlashDuration;
    boss.banishedEyeChargeBurstUsed = true;
    triggerBossShieldDashShake(game);
    playSFX(game, game.resources.sounds.critical);
}

void beginBanishedCoil(Boss& boss, Player& player, int32_t idx, Vector2 contactPoint)
{
    boss.banishedGrabbing.at(static_cast<size_t>(idx)) = true;
    boss.banishedPhase.at(static_cast<size_t>(idx)) = 6;
    boss.banishedTimer.at(static_cast<size_t>(idx)) = UpdateConstants::banishedPlainGrabHold;
    boss.banishedTip.at(static_cast<size_t>(idx)) = contactPoint;
    player.grabbed = true;
    player.grabbingTentacle = idx;
    player.launched = false;
    player.launchTargetTentacle = -1;
    player.position = contactPoint;
}

// A plain grab (Bind inside the QTE gap): the short hold ends with the ship thrown clear.
void resolveBanishedCoil(Game& game, Boss& boss, int32_t idx)
{
    Player& player = game.run.player;
    player.grabbed = false;
    player.grabbingTentacle = -1;
    hitByBanished(game, banishedThrashDamage);
    boss.banishedGrabbing.at(static_cast<size_t>(idx)) = false;
    boss.banishedPhase.at(static_cast<size_t>(idx)) = 3;
    boss.banishedTimer.at(static_cast<size_t>(idx)) = banishedTentacleRetreat;
}

// --- Banished big attack: the grab, the toss and the bat (the Juggled QTE) -------
//
// On a timer one tentacle opens far off and takes its time aiming. When the ship holds still
// or comes near, it flashes and lunges: it cannot be dodged, only blocked (shield up, or a
// shield dash into it, as it lands). Caught, the ship is tossed: a tentacle leans back and
// throws it far out of view, another catches it and throws again, five times. After the last
// throw three tentacles twist into one, curl back and swing like a bat. A shield+dash prompt
// shows before it lands: answered, the ship braces and shield-dashes the club head-on, then
// tears the bat apart from the club to the root, and the three are paralysed; missed, the bat
// knocks it away.
// Paralysing all twelve starts the finale.
// --------------------------------------------------------------------------------

static void restBanishedTentacles(Boss& boss)
{
    for (int32_t t = 0; t < Boss::banishedTentacleCount; t++)
    {
        const auto idx = static_cast<size_t>(t);
        boss.banishedPhase.at(idx) = 0;
        boss.banishedGrabbing.at(idx) = false;
        boss.banishedCooldown.at(idx) = static_cast<float>(GetRandomValue(8, 30)) / 10.0F;
    }
}

static auto randomBigGap() -> float
{
    return static_cast<float>(GetRandomValue(static_cast<int32_t>(banishedBigGapMin), static_cast<int32_t>(banishedBigGapMax)));
}

// A throw: the holder leans back, then lets the ship go along `angle`; a catcher waits at the far end.
static void startBanishedThrow(Boss& boss, Vector2 ship, float angle)
{
    const Vector2 dir{.x = std::cos(angle), .y = std::sin(angle)};
    boss.banishedTossAngle = angle;
    boss.banishedTossFrom = ship;
    boss.banishedTossTo = Vector2Add(ship, Vector2Scale(dir, static_cast<float>(GetRandomValue(
                                                                 static_cast<int32_t>(banishedTossDistMin),
                                                                 static_cast<int32_t>(banishedTossDistMax)))));
    const float side = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
    boss.banishedTossNextAnchor = Vector2Add(boss.banishedTossTo, Vector2{.x = std::cos(side) * 200.0F, .y = std::sin(side) * 200.0F});
    boss.banishedTossPhase = 1;
    boss.banishedTossTimer = banishedTossLean;
}

// The big grab landed: the toss begins. (Also the sandbox's forced QTE.)
void beginBanishedJuggled(Game& game, Boss& boss, int32_t slot)
{
    if (chaseRunning(game.run))
    {
        return; // the sandbox can ask for it at any time
    }
    const Vector2 facing = aimAtMouse(game);
    bossQteBegin(game.run, boss.instanceId, QteKind::Juggled);
    game.run.qteAimDir = facing; // from here to the end it is a cutscene: only the prompt is the player's
    game.run.qteAimHeld = true;
    game.run.player.grabbed = true;
    boss.banishedTossAnchor = boss.banishedIsFar.at(static_cast<size_t>(slot))
                                  ? boss.banishedAnchor.at(static_cast<size_t>(slot))
                                  : Vector2Add(game.run.player.position, Vector2{.x = 0, .y = -200.0F});
    restBanishedTentacles(boss);
    boss.banishedTossLeft = banishedTossThrows;
    startBanishedThrow(boss, game.run.player.position, static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD);
    playSFX(game, game.resources.sounds.slamBoom);
    triggerShake(game, 12, 0.4F);
}

void endBanishedJuggled(GameplayState& run, Boss& boss, bool clean)
{
    bossQteEnd(run);
    run.player.grabbed = false;
    boss.banishedTossPhase = 0;
    boss.banishedBigTimer = clean ? randomBigGap() : banishedBigRetryGap;
}

static void updateBanishedFinaleQte(Game& game, Boss& boss, float deltaTime);

// A prompt answered with shield and dash: the ship rams its target, nose first, at full speed.
static void beginBanishedStrike(Game& game, Boss& boss)
{
    auto& run = game.run;
    run.qteActionTimer = 0; // banishedStrikePosition moves the ship, not the shared reaction
    run.qteAimDir = aimAtMouse(game); // it turns onto the target from wherever it faces
    run.qteStrike = true;
    run.player.dashing = false; // it braces first
    run.player.shieldActive = true;
    boss.banishedTossFrom = run.player.position;
}

// Bracing back with the shield up, then a dash that is fastest as it reaches `target`.
static auto banishedStrikePosition(GameplayState& run, const Boss& boss, Vector2 target, float progress, float deltaTime) -> Vector2
{
    const Vector2 toward = Vector2Normalize(Vector2Subtract(target, boss.banishedTossFrom));
    const Vector2 braced = Vector2Subtract(boss.banishedTossFrom, Vector2Scale(toward, 60.0F));
    run.qteAimDir = steerHeading(run.qteAimDir, toward, banishedStrikeTurn * deltaTime);
    if (progress < banishedStrikeCoil)
    {
        const float c = std::max(0.0F, progress / banishedStrikeCoil);
        return Vector2Lerp(boss.banishedTossFrom, braced, c * c * (3.0F - 2.0F * c));
    }
    run.player.dashing = true;
    run.player.shieldDashing = true;
    const float d = std::clamp((progress - banishedStrikeCoil) / (1.0F - banishedStrikeCoil), 0.0F, 1.0F);
    return Vector2Lerp(braced, target, d * d);
}

void updateBanishedJuggled(Game& game, Boss& boss, float deltaTime)
{
    auto& run = game.run;
    if (boss.banishedStage == 1)
    {
        updateBanishedFinaleQte(game, boss, deltaTime);
        return;
    }
    const Vector2 dir{.x = std::cos(boss.banishedTossAngle), .y = std::sin(boss.banishedTossAngle)};
    const Vector2 leanedBack = Vector2Subtract(boss.banishedTossFrom, Vector2Scale(dir, 90.0F));
    boss.banishedTossTimer -= deltaTime;
    if (!run.qteStrike && boss.banishedTossPhase != 1)
    {
        // Held, it hangs as it was caught; let go, it swings round in flight to face along the
        // throw (and so toward the bat), slowing as it lines up.
        const float off = std::abs(Vector2Angle(run.qteAimDir, dir));
        run.qteAimDir = steerHeading(run.qteAimDir, dir, std::min(banishedTossTurn, off * 10.0F) * deltaTime);
    }

    if (boss.banishedTossPhase == 1)
    {
        const float p = std::clamp(1.0F - boss.banishedTossTimer / banishedTossLean, 0.0F, 1.0F);
        run.player.position = Vector2Lerp(boss.banishedTossFrom, leanedBack, p * (2.0F - p));
        if (boss.banishedTossTimer <= 0)
        {
            boss.banishedTossPhase = 2;
            boss.banishedTossTimer = banishedTossFlight;
            playSFX(game, game.resources.sounds.bossWindUp);
            triggerShake(game, 6, 0.15F);
        }
        return;
    }
    if (boss.banishedTossPhase == 2)
    {
        const float p = std::clamp(1.0F - boss.banishedTossTimer / banishedTossFlight, 0.0F, 1.0F);
        // A caught throw eases to a stop in the catcher's grip; the last one is still travelling when it ends.
        run.player.position =
            Vector2Lerp(leanedBack, boss.banishedTossTo, boss.banishedTossLeft > 1 ? p * (2.0F - p) : p * (1.6F - 0.6F * p));
        if (boss.banishedTossTimer > 0)
        {
            return;
        }
        boss.banishedTossLeft--;
        if (boss.banishedTossLeft > 0)
        {
            // caught, and thrown again in a new direction
            boss.banishedTossAnchor = boss.banishedTossNextAnchor;
            const float turn = static_cast<float>(GetRandomValue(100, 260)) * DEG2RAD;
            startBanishedThrow(boss, run.player.position, boss.banishedTossAngle + turn);
            playSFX(game, game.resources.sounds.slamBoom);
            triggerShake(game, 8, 0.2F);
            return;
        }
        // The last throw is not caught: three tentacles twist into a bat ahead of the ship.
        int32_t found = 0;
        boss.banishedBatSlots.fill(0); // fewer than three may be left: slot 0 is then paralysed or picked already
        for (int32_t t = 0; t < Boss::banishedTentacleCount && found < 3; t++)
        {
            if (!boss.banishedStaggered.at(static_cast<size_t>(t)))
            {
                boss.banishedBatSlots.at(static_cast<size_t>(found++)) = t;
            }
        }
        boss.banishedTossAnchor = Vector2Add(boss.banishedTossTo, Vector2Scale(dir, banishedBatDist));
        boss.banishedTossPhase = 3;
        boss.banishedTossTimer = banishedBatWindup;
        run.player.grabbed = false; // free of the grip: time slows for the prompt
        return;
    }
    if (boss.banishedTossPhase == 3 || boss.banishedTossPhase == 4)
    {
        // Nothing caught it: the ship is still carried toward the bat by the throw, slowing, all
        // through the wind-up and the swing. The prompt comes while it drifts.
        const float elapsed = boss.banishedTossPhase == 3 ? banishedBatWindup - boss.banishedTossTimer
                                                          : banishedBatWindup + banishedBatSwing - boss.banishedTossTimer;
        const float q = std::clamp(elapsed / (banishedBatWindup + banishedBatSwing), 0.0F, 1.0F);
        run.player.position =
            Vector2Add(boss.banishedTossTo, Vector2Scale(dir, (banishedBatDist - banishedBatMiss) * q * (2.0F - q)));
    }
    if (boss.banishedTossPhase == 3)
    {
        run.qteThreatDir = Vector2Normalize(Vector2Subtract(run.player.position, boss.banishedTossAnchor));
        if (run.qtePrompt == QtePrompt::None && boss.banishedTossTimer <= banishedBatPrompt && run.qteActionTimer <= 0)
        {
            run.qtePrompt = QtePrompt::Parry;
            run.qteTimer = banishedBatPrompt;
            run.qteTimerMax = banishedBatPrompt;
            playSFX(game, game.resources.sounds.bossWindUp);
        }
        if (run.qtePrompt == QtePrompt::Parry && qteReadInput(game, QtePrompt::Parry) > 0)
        {
            qteStartAction(game, QtePrompt::Parry, run.qteThreatDir);
            run.qtePrompt = QtePrompt::None;
            beginBanishedStrike(game, boss);
            boss.banishedBatLean = 1.0F - boss.banishedTossTimer / banishedBatWindup;
            boss.banishedTossPhase = 5;
            boss.banishedTossTimer = banishedBatMeet;
            return;
        }
        if (boss.banishedTossTimer <= 0)
        {
            run.qtePrompt = QtePrompt::None;
            boss.banishedTossPhase = 4;
            boss.banishedTossTimer = banishedBatSwing;
        }
        return;
    }
    if (boss.banishedTossPhase == 4 && boss.banishedTossTimer <= 0)
    {
        // The bat connects and knocks the ship away (updateBanishedFling plays it out).
        playSFX(game, game.resources.sounds.slamBoom);
        triggerShake(game, 14, 0.4F);
        endBanishedJuggled(game.run, boss, false); // first: nothing hurts during a cutscene
        boss.banishedTossPhase = 8;
        boss.banishedTossTimer = banishedBatFling;
        hitByBanished(game, banishedBatDamage);
        return;
    }

    // Answered. The bat swings in along the ship's path, so its club and the ship meet head-on.
    const Vector2 club = Vector2Subtract(boss.banishedTossAnchor, Vector2Scale(dir, banishedBatLength));
    if (boss.banishedTossPhase == 5)
    {
        run.player.position = banishedStrikePosition(run, boss, club, 1.0F - boss.banishedTossTimer / banishedBatMeet, deltaTime);
        if (boss.banishedTossTimer <= 0)
        {
            for (const int32_t slot : boss.banishedBatSlots)
            {
                boss.banishedStaggered.at(static_cast<size_t>(slot)) = true;
                boss.banishedTentacleHitFlash.at(static_cast<size_t>(slot)) = UpdateConstants::hitFlashDuration;
            }
            spawnKillExplosion(run, club, Palette::Crit, 40, 2.0F);
            playSFX(game, game.resources.sounds.slamBoom);
            triggerBossShieldDashShake(game); // with its short freeze, on the contact itself
            boss.banishedTossPhase = 6;
            boss.banishedTossTimer = banishedBatCarve;
        }
        return;
    }
    if (boss.banishedTossPhase == 6)
    {
        const float before = 1.0F - (boss.banishedTossTimer + deltaTime) / banishedBatCarve;
        const float p = std::clamp(1.0F - boss.banishedTossTimer / banishedBatCarve, 0.0F, 1.0F);
        const Vector2 beyond = Vector2Add(boss.banishedTossAnchor, Vector2Scale(dir, banishedBatThrough));
        run.player.position = Vector2Lerp(club, beyond, p * (2.0F - p));
        for (const float at : {0.12F, 0.24F, 0.38F})
        {
            if (before < at && p >= at)
            {
                spawnKillExplosion(run, run.player.position, Palette::Haze, 14, 1.3F); // a piece of it goes
            }
        }
        if (boss.banishedTossTimer <= 0)
        {
            boss.banishedTossPhase = 7;
            boss.banishedTossTimer = banishedBatSettle;
            clearQtePlayerPose(run.player);
        }
        return;
    }
    if (boss.banishedTossPhase == 7 && boss.banishedTossTimer <= 0)
    {
        endBanishedJuggled(game.run, boss, true);
    }
}

// The bat's blow, played out after the cutscene: the ship is carried off along the swing.
static void updateBanishedFling(GameplayState& run, Boss& boss, float deltaTime)
{
    if (boss.banishedTossPhase != 8)
    {
        return;
    }
    const auto gone = [&]() -> float
    {
        const float left = std::max(0.0F, boss.banishedTossTimer / banishedBatFling);
        return banishedBatFlingDist * (1.0F - left * left);
    };
    const float before = gone();
    boss.banishedTossTimer -= deltaTime;
    const float a = boss.banishedTossAngle + std::numbers::pi_v<float> + 0.9F; // the way the club was moving, and outward
    if (!run.shipBreakup.active)
    {
        run.player.position =
            Vector2Add(run.player.position, Vector2Scale(Vector2{.x = std::cos(a), .y = std::sin(a)}, gone() - before));
    }
    if (boss.banishedTossTimer <= 0)
    {
        boss.banishedTossPhase = 0;
    }
}

// --- Banished finale ------------------------------------------------------------
//
// With all twelve tentacles paralysed the body tears its way out and comes for the ship itself.
// It is one solid thing: it hovers near the ship, draws back, lunges, overshoots and turns, and
// its dead tentacles trail whatever it does. It never jumps: to come from another side it drops
// into a tear and lunges out of the next one. Nine moves in three acts, never the same twice
// running:
//   lunge   draws back, the lane follows the ship then freezes. Later acts chain two or three.
//   gaze    the eye tracks, the line freezes, it fires. From the second act the beam turns after the ship.
//   tear    in through one tear, out of another beside the ship (second act on, or when the ship is far).
//   thrash  the ship is close: the dead tentacles whirl round.
// The marks round the body light one by one: when all are lit the eye opens, for one last lunge
// that can be rammed. Shield-dashing a plain lunge throws it back and lights an extra mark.
// Every third lunge that is about to hit carries a dodge prompt. Rammed, it reels and the
// tentacles wake: the fight goes round again. Missed, it makes a few more moves and opens again.
// --------------------------------------------------------------------------------

using BanishedMove = Boss::BanishedMove;

static void wakeBanished(Boss& boss)
{
    boss.banishedStage = 0;
    boss.banishedFinaleMove = BanishedMove::hover;
    boss.banishedRammed = false;
    boss.banishedStaggered.fill(false);
    boss.banishedEyeChargeBurstUsed = false;
    boss.banishedBigTimer = 14.0F;
    restBanishedTentacles(boss);
}

static auto banishedAct(const Boss& boss) -> size_t
{
    const int32_t done = banishedFinaleMoves - boss.banishedFinaleLeft;
    return static_cast<size_t>(std::clamp(done * 3 / banishedFinaleMoves, 0, 2));
}

static void setBanishedMove(Boss& boss, int32_t move, float span)
{
    boss.banishedFinaleMove = move;
    boss.banishedFinaleSpan = span;
    boss.banishedEyeTimer = span;
    if (move != BanishedMove::gazeFire)
    {
        boss.beamRelays = 0;
    }
}

// Thrown back along `away`, tentacles flailing, open to nothing and doing nothing for `span`.
static void recoilBanished(Boss& boss, Vector2 away, float speed, float span)
{
    setBanishedMove(boss, BanishedMove::recoil, span);
    boss.chargeVelocity = Vector2Scale(away, speed);
    boss.banishedFinaleChain = 0;
    boss.banishedFinaleEyeDash = false;
    boss.banishedWhirlSpeed = 5.0F;
}

// The ship went into the open eye (the prompt's ram, or a shield dash by hand).
void ramBanishedEye(Game& game, Boss& boss)
{
    const Vector2 center = Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F));
    damageBanishedEyeBurst(game, boss, banishedFinaleEyeDivisor);
    spawnKillExplosion(game.run, center, Palette::Crit, 50, 2.4F);
    boss.banishedFinaleHit = true;
    boss.banishedFinaleLeft = 0;
    boss.banishedRammed = true;
    recoilBanished(boss, game.run.qteStrike ? game.run.qteAimDir : aimAtMouse(game), 900.0F, banishedRammedTime);
}

// The prompts of the finale's lunges.
static void updateBanishedFinaleQte(Game& game, Boss& boss, float deltaTime)
{
    auto& run = game.run;
    const Vector2 center = Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F));
    if (boss.banishedFinaleMove == BanishedMove::rammed)
    {
        // Into the open eye: up to the rim of the pupil, not through it.
        const Vector2 rim = Vector2Subtract(center, Vector2Scale(Vector2Normalize(Vector2Subtract(center, boss.banishedTossFrom)), 40.0F));
        boss.banishedTossTimer -= deltaTime;
        run.player.position = banishedStrikePosition(run, boss, rim, 1.0F - boss.banishedTossTimer / banishedEyeRamTime, deltaTime);
        if (boss.banishedTossTimer <= 0)
        {
            ramBanishedEye(game, boss);
            bossQteEnd(run);
        }
        return;
    }
    if (run.qtePrompt != QtePrompt::None)
    {
        if (qteReadInput(game, run.qtePrompt) > 0)
        {
            const bool ram = run.qtePrompt == QtePrompt::Parry;
            qteStartAction(game, run.qtePrompt, run.qteThreatDir);
            run.qtePrompt = QtePrompt::None;
            boss.banishedFinaleHit = true; // this lunge can no longer hurt
            playSFX(game, game.resources.sounds.critical);
            if (ram)
            {
                beginBanishedStrike(game, boss);
                boss.banishedFinaleMove = BanishedMove::rammed;
                boss.banishedTossTimer = banishedEyeRamTime;
            }
        }
        else if (run.qteTimer <= 0)
        {
            run.qtePrompt = QtePrompt::None; // too late: the lunge lands
        }
        return;
    }
    if (run.qteActionTimer <= 0)
    {
        bossQteEnd(run); // prompt answered or missed: time runs again and the lunge plays out
    }
}

// Where the leg that reaches the ship starts: the eye, or the portal the beam comes out of.
static auto gazeOrigin(const Boss& boss, Vector2 center) -> Vector2 { return boss.beamRelays > 0 ? boss.beamPath.at(2) : center; }

// The Doom Gaze goes into one portal beside the eye and comes out of another on the ship's flank.
static void openGazePortals(const GameplayState& run, Boss& boss, Vector2 center)
{
    const Vector2 toShip = Vector2Normalize(Vector2Subtract(run.player.position, center));
    const float side = GetRandomValue(0, 1) == 0 ? 1.0F : -1.0F;
    boss.beamRelays = 2;
    boss.beamPath.at(1) = Vector2Add(center, Vector2Scale(Vector2Rotate(toShip, side * 75.0F * DEG2RAD), 260.0F));
    boss.beamPath.at(2) = Vector2Add(run.player.position, Vector2Scale(Vector2Rotate(toShip, -side * static_cast<float>(GetRandomValue(50, 110)) * DEG2RAD), 380.0F));
}

// Doom Gaze burning along its frozen line; the shield stops it.
static void burnBanishedGaze(Game& game, const Boss& boss, Vector2 center)
{
    auto& run = game.run;
    if (run.player.shieldActive || run.player.dashing ||
        std::ranges::none_of(bossBeamSegments(run, boss, center), [&](const auto& leg)
                             { return CheckCollisionCircleLine(run.player.position, run.player.radius + 7.0F, leg.first, leg.second); }))
    {
        return;
    }
    hitByBanished(game, banishedGazeDamage);
}

// Tentacle stage: every so often the eye opens, focuses on the ship (tracking, then the line
// freezes) and fires a Doom Gaze down that line.
static void updateBanishedGaze(Game& game, Boss& boss, Vector2 center, float deltaTime)
{
    boss.banishedGazeTimer -= deltaTime;
    if (boss.banishedGazePhase == 0)
    {
        if (boss.banishedGazeTimer <= 0)
        {
            boss.banishedGazePhase = 1;
            boss.banishedGazeTimer = banishedGazeCharge + banishedGazeLock;
            boss.targetPosition = game.run.player.position;
            playSFX(game, game.resources.sounds.bossWindUp);
        }
        return;
    }
    if (boss.banishedGazePhase == 1)
    {
        if (boss.banishedGazeTimer > banishedGazeLock)
        {
            boss.targetPosition = game.run.player.position; // still tracking
        }
        if (boss.banishedGazeTimer <= 0)
        {
            const Vector2 toward = Vector2Normalize(Vector2Subtract(boss.targetPosition, center));
            boss.targetPosition = Vector2Add(center, Vector2Scale(toward, 2400.0F));
            boss.banishedGazePhase = 2;
            boss.banishedGazeTimer = banishedGazeFire;
            playSFX(game, game.resources.sounds.slamBoom);
            triggerShake(game, 8, 0.3F);
        }
        return;
    }
    burnBanishedGaze(game, boss, center);
    if (boss.banishedGazeTimer <= 0)
    {
        boss.banishedGazePhase = 0;
        boss.banishedGazeTimer = static_cast<float>(GetRandomValue(static_cast<int32_t>(banishedGazeGapMin * 10),
                                                                   static_cast<int32_t>(banishedGazeGapMax * 10))) /
                                 10.0F;
    }
}

// Its tentacles trail the body on a spring: they lag, overshoot and settle. `reach` adds to that
// (they stretch toward the ship before a lunge). Runs whenever it is out in its body.
static void swingBanishedArms(Boss& boss, Vector2 reach, float deltaTime)
{
    if (deltaTime <= 0)
    {
        return;
    }
    const Vector2 velocity = Vector2Scale(Vector2Subtract(boss.position, boss.banishedPrev), 1.0F / deltaTime);
    boss.banishedPrev = boss.position;
    const Vector2 target = Vector2ClampValue(Vector2Add(Vector2Scale(velocity, -0.14F), reach), 0.0F, 230.0F);
    // fixed small steps: a stiff spring must not depend on the frame rate
    const int32_t steps = std::max(1, static_cast<int32_t>(std::ceil(deltaTime * 240.0F)));
    const float h = deltaTime / static_cast<float>(steps);
    for (int32_t i = 0; i < steps; i++)
    {
        const Vector2 pull = Vector2Subtract(Vector2Scale(Vector2Subtract(target, boss.banishedLean), 90.0F),
                                             Vector2Scale(boss.banishedLeanVelocity, 9.0F));
        boss.banishedLeanVelocity = Vector2Add(boss.banishedLeanVelocity, Vector2Scale(pull, h));
        boss.banishedLean = Vector2Add(boss.banishedLean, Vector2Scale(boss.banishedLeanVelocity, h));
    }
    boss.banishedWhirl = std::remainder(boss.banishedWhirl + boss.banishedWhirlSpeed * deltaTime, 2.0F * std::numbers::pi_v<float>);
}

// Hovering: it glides to a spot at its distance from the ship, drifting round it.
static void hoverBanished(const GameplayState& run, Boss& boss, Vector2 center, float deltaTime)
{
    const Vector2 out = Vector2Subtract(center, run.player.position);
    const float side = (boss.banishedFinaleLeft % 2) == 0 ? 0.35F : -0.35F;
    const float a = std::atan2(out.y, out.x) + side;
    const Vector2 spot = Vector2Add(run.player.position, Vector2{.x = std::cos(a) * banishedHoverDist, .y = std::sin(a) * banishedHoverDist * 0.85F});
    const Vector2 want = Vector2ClampValue(Vector2Scale(Vector2Subtract(spot, center), 2.6F), 0.0F, banishedHoverSpeed);
    boss.chargeVelocity = Vector2Lerp(boss.chargeVelocity, want, 1.0F - std::exp(-4.5F * deltaTime));
    boss.position = Vector2Add(boss.position, Vector2Scale(boss.chargeVelocity, deltaTime));
}

// Coasting to a stop, whatever it was doing.
static void coastBanished(Boss& boss, float rate, float deltaTime)
{
    const float keep = std::exp(-rate * deltaTime);
    boss.position = Vector2Add(boss.position, Vector2Scale(boss.chargeVelocity, (1.0F - keep) / rate));
    boss.chargeVelocity = Vector2Scale(boss.chargeVelocity, keep);
}

// The lane follows the ship, then freezes; targetPosition is where the lunge will end.
static void aimBanishedLunge(const GameplayState& run, Boss& boss, Vector2 center)
{
    if (boss.banishedEyeTimer <= std::min(banishedDashLock, boss.banishedFinaleSpan * 0.45F))
    {
        return;
    }
    const Vector2 toShip = Vector2Subtract(run.player.position, center);
    const float dist = Vector2Length(toShip);
    const Vector2 dir = dist > 1.0F ? Vector2Scale(toShip, 1.0F / dist) : Vector2{.x = 0, .y = 1};
    boss.targetPosition = Vector2Add(center, Vector2Scale(dir, std::max(dist + banishedDashOvershoot, 700.0F)));
}

static void beginBanishedLungeTell(Game& game, Boss& boss, float tell)
{
    setBanishedMove(boss, BanishedMove::lungeTell, tell);
    aimBanishedLunge(game.run, boss, Vector2Add(boss.position, Vector2Scale(boss.size, 0.5F)));
    boss.banishedFinaleHit = false;
    playSFX(game, game.resources.sounds.bossWindUp);
}

static void nextBanishedMove(Game& game, Boss& boss, Vector2 center)
{
    const size_t act = banishedAct(boss);
    boss.banishedFinaleLeft--;
    boss.banishedFinaleEyeDash = boss.banishedFinaleLeft == 0;
    if (boss.banishedFinaleEyeDash)
    {
        boss.banishedFinaleChain = 0;
        beginBanishedLungeTell(game, boss, banishedDashEyeTell);
        return;
    }
    const float dist = Vector2Distance(center, game.run.player.position);
    struct Choice
    {
        int32_t move;
        int32_t weight;
    };
    std::array<Choice, 4> choices{{{.move = BanishedMove::lungeTell, .weight = 3},
                                   {.move = BanishedMove::gazeCharge, .weight = 2},
                                   {.move = BanishedMove::tearIn, .weight = act > 0 || dist > 800.0F ? 3 : 0},
                                   {.move = BanishedMove::thrashTell, .weight = dist < banishedThrashNear ? 5 : 0}}};
    int32_t total = 0;
    for (Choice& choice : choices)
    {
        choice.weight = choice.move == boss.banishedFinaleLast ? 0 : choice.weight; // never the same twice running
        total += choice.weight;
    }
    int32_t roll = GetRandomValue(1, total); // two of the four always have weight, so one is left
    int32_t move = BanishedMove::lungeTell;
    for (const Choice& choice : choices)
    {
        if (roll > 0 && roll <= choice.weight)
        {
            move = choice.move;
        }
        roll -= choice.weight;
    }
    boss.banishedFinaleLast = move;
    boss.banishedFinaleChain = 0;
    if (move == BanishedMove::lungeTell)
    {
        boss.banishedFinaleChain = GetRandomValue(0, static_cast<int32_t>(act));
        beginBanishedLungeTell(game, boss, banishedDashTell.at(act));
        return;
    }
    if (move == BanishedMove::gazeCharge)
    {
        boss.targetPosition = game.run.player.position;
        const bool portals = GetRandomValue(0, 99) < banishedPortalGazeChance.at(act);
        setBanishedMove(boss, move, banishedGazeCharge + banishedGazeLock + (portals ? banishedPortalGazeCharge : 0.0F));
        if (portals)
        {
            openGazePortals(game.run, boss, center);
        }
    }
    else if (move == BanishedMove::tearIn)
    {
        boss.banishedTossAnchor = center;
        setBanishedMove(boss, move, banishedTearIn);
    }
    else
    {
        setBanishedMove(boss, move, banishedThrashTell);
    }
    playSFX(game, game.resources.sounds.bossWindUp);
}

static void beginBanishedLunge(Game& game, Boss& boss, Vector2 center)
{
    // It bursts off and slows into the overshoot: twice the average speed at the start, none at the end.
    const Vector2 along = Vector2Subtract(boss.targetPosition, center);
    const float length = Vector2Length(along);
    const float span = 0.4F + length / 2800.0F;
    setBanishedMove(boss, BanishedMove::lunge, span);
    boss.chargeVelocity = Vector2Scale(along, 2.0F / span);
    boss.banishedFinaleDashes++;
    boss.banishedFinaleHit = false;
    playSFX(game, game.resources.sounds.slamBoom);
}

static void updateBanishedLunge(Game& game, Boss& boss, Vector2 center, float deltaTime)
{
    auto& run = game.run;
    const float step = std::min(deltaTime, boss.banishedEyeTimer + deltaTime);
    const float slowing = Vector2Length(boss.chargeVelocity) / std::max(boss.banishedEyeTimer + deltaTime, 0.001F);
    const Vector2 dir = Vector2Normalize(boss.chargeVelocity);
    boss.position = Vector2Add(boss.position, Vector2Scale(dir, Vector2Length(boss.chargeVelocity) * step - slowing * step * step / 2));
    boss.chargeVelocity = Vector2Subtract(boss.chargeVelocity, Vector2Scale(dir, slowing * step));
    boss.banishedReveal = std::min(1.0F, boss.banishedReveal + deltaTime / 0.12F); // out of its tear, if it came by one
    boss.banishedTear = std::max(0.0F, boss.banishedTear - deltaTime / 0.35F);

    const Vector2 toShip = Vector2Subtract(run.player.position, center);
    const float ahead = Vector2DotProduct(toShip, dir);
    const float touch = banishedDiscRadius + run.player.radius;
    const bool onCourse = ahead > 0 && std::abs(toShip.x * dir.y - toShip.y * dir.x) < touch;
    const bool busy = run.player.dashing || run.player.shieldActive; // already answering it by hand
    if (!boss.banishedFinaleHit && onCourse && !busy && ahead > touch && ahead < banishedPromptDist &&
        (boss.banishedFinaleEyeDash || boss.banishedFinaleDashes % banishedFinaleQteEvery == 0) && qteSlotFree(run))
    {
        bossQteBegin(run, boss.instanceId, QteKind::Juggled);
        run.qteThreatDir = dir;
        run.qtePrompt = boss.banishedFinaleEyeDash ? QtePrompt::Parry : qtePromptForThreat(game, dir, 0);
        run.qteTimer = banishedFinalePrompt;
        run.qteTimerMax = banishedFinalePrompt;
        return;
    }
    if (!boss.banishedFinaleHit && !bossQteActive(run) && Vector2Length(toShip) < touch)
    {
        boss.banishedFinaleHit = true;
        if (run.player.shieldActive && run.player.dashing && !boss.banishedFinaleEyeDash)
        {
            // Met head-on (a shield alone only stops it): it is thrown back, and its eye comes a move sooner.
            triggerBossShieldDashShake(game);
            boss.banishedFinaleLeft = std::max(1, boss.banishedFinaleLeft - 1);
            recoilBanished(boss, Vector2Negate(dir), 1100.0F, banishedStaggerTime);
            return;
        }
        if (run.player.shieldActive)
        {
            triggerBossShieldDashShake(game); // blocked
        }
        else if (!run.player.dashing)
        {
            hitByBanished(game, banishedDashDamage);
            triggerShake(game, 12, 0.3F);
        }
    }
    if (boss.banishedEyeTimer > 0)
    {
        return;
    }
    boss.chargeVelocity = Vector2{};
    if (boss.banishedFinaleEyeDash)
    {
        boss.banishedFinaleEyeDash = false;
        boss.banishedFinaleLeft = banishedFinaleRetryMoves; // the open eye went by: it will come again
    }
    else if (boss.banishedFinaleChain > 0)
    {
        boss.banishedFinaleChain--;
        beginBanishedLungeTell(game, boss, banishedDashChainTell);
        return;
    }
    setBanishedMove(boss, BanishedMove::hover, banishedFinaleGap.at(banishedAct(boss)));
}

static void updateBanishedFinale(Game& game, Boss& boss, Vector2 center, float deltaTime)
{
    auto& run = game.run;
    const Vector2 ship = run.player.position;
    if (boss.banishedFinaleMove == BanishedMove::rammed)
    {
        return; // the ship is on its way into the eye (updateBanishedFinaleQte)
    }
    boss.banishedEyeTimer -= deltaTime;
    const bool over = boss.banishedEyeTimer <= 0;
    const float progress = std::clamp(1.0F - boss.banishedEyeTimer / boss.banishedFinaleSpan, 0.0F, 1.0F);
    if (boss.banishedFinaleMove != BanishedMove::thrash && boss.banishedFinaleMove != BanishedMove::thrashTell)
    {
        boss.banishedWhirlSpeed *= std::exp(-3.0F * deltaTime); // a whirl dies away
    }
    const auto rest = [&]() { setBanishedMove(boss, BanishedMove::hover, banishedFinaleGap.at(banishedAct(boss))); };

    switch (boss.banishedFinaleMove)
    {
    case BanishedMove::emerge:
        // The tear opens, the body hauls itself out, its tentacles drag after it, and it bursts free.
        boss.banishedTear = std::min(progress / 0.25F, (1.0F - progress) / 0.25F);
        boss.banishedReveal = std::clamp((progress - 0.2F) / 0.5F, 0.0F, 1.0F);
        boss.banishedWhirlSpeed = 2.4F * (1.0F - progress);
        if (over)
        {
            boss.banishedTear = 0;
            boss.banishedReveal = 1;
            spawnKillExplosion(run, center, Palette::Haze, 40, 2.4F);
            playSFX(game, game.resources.sounds.slamBoom);
            triggerShake(game, 10, 0.35F);
            rest();
        }
        return;
    case BanishedMove::hover:
        hoverBanished(run, boss, center, deltaTime);
        if (over)
        {
            nextBanishedMove(game, boss, center);
        }
        return;
    case BanishedMove::lungeTell:
    {
        aimBanishedLunge(run, boss, center);
        const Vector2 back = Vector2Normalize(Vector2Subtract(center, boss.targetPosition));
        boss.chargeVelocity = Vector2Lerp(boss.chargeVelocity, Vector2Scale(back, banishedDashPullback), 1.0F - std::exp(-7.0F * deltaTime));
        boss.position = Vector2Add(boss.position, Vector2Scale(boss.chargeVelocity, deltaTime));
        if (over)
        {
            beginBanishedLunge(game, boss, center);
        }
        return;
    }
    case BanishedMove::lunge:
        updateBanishedLunge(game, boss, center, deltaTime);
        return;
    case BanishedMove::gazeCharge:
        coastBanished(boss, 5.0F, deltaTime);
        if (boss.banishedEyeTimer > banishedGazeLock)
        {
            boss.targetPosition = ship; // still tracking
        }
        boss.beamPath.front() = center;
        boss.beamPath.at(3) = Vector2Add(gazeOrigin(boss, center),
                                         Vector2Scale(Vector2Normalize(Vector2Subtract(boss.targetPosition, gazeOrigin(boss, center))), 2400.0F));
        if (over)
        {
            boss.targetPosition = boss.beamPath.at(3);
            setBanishedMove(boss, BanishedMove::gazeFire, banishedAct(boss) > 0 ? banishedGazeSweepFire : banishedGazeFire);
            boss.chargeVelocity = Vector2{}; // the beam starts where it stands
            playSFX(game, game.resources.sounds.slamBoom);
            triggerShake(game, 8, 0.3F);
        }
        return;
    case BanishedMove::gazeFire:
        if (boss.banishedFinaleSpan > banishedGazeFire)
        {
            // The long beam turns after the ship, slower than the ship can circle.
            const Vector2 beam = Vector2Subtract(boss.targetPosition, gazeOrigin(boss, center));
            const float off = Vector2Angle(beam, Vector2Subtract(ship, gazeOrigin(boss, center)));
            const float turn = banishedGazeSweepRate * deltaTime;
            boss.targetPosition = Vector2Add(gazeOrigin(boss, center), Vector2Rotate(beam, std::clamp(off, -turn, turn)));
            boss.beamPath.at(3) = boss.targetPosition;
        }
        burnBanishedGaze(game, boss, center);
        if (over)
        {
            rest();
        }
        return;
    case BanishedMove::tearIn:
        coastBanished(boss, 6.0F, deltaTime);
        boss.banishedTossAnchor = center;
        boss.banishedTear = std::min(1.0F, progress * 2.5F);
        boss.banishedReveal = 1.0F - progress * progress;
        if (over)
        {
            // Out of the next tear: in view, on another side of the ship.
            const Vector2 was = Vector2Subtract(center, ship);
            const float a = std::atan2(was.y, was.x) + static_cast<float>(GetRandomValue(90, 270)) * DEG2RAD;
            const Vector2 at = Vector2Add(ship, Vector2{.x = std::cos(a) * 680.0F, .y = std::sin(a) * 400.0F});
            boss.position = Vector2Subtract(at, Vector2Scale(boss.size, 0.5F));
            boss.banishedPrev = boss.position;
            boss.banishedTossAnchor = at;
            boss.chargeVelocity = Vector2{};
            boss.banishedReveal = 0;
            boss.banishedTear = 0;
            boss.banishedFinaleChain = GetRandomValue(0, 1);
            setBanishedMove(boss, BanishedMove::tearTell, banishedTearTell);
            aimBanishedLunge(run, boss, at);
            playSFX(game, game.resources.sounds.bossWindUp);
        }
        return;
    case BanishedMove::tearTell:
        boss.banishedTear = std::min(1.0F, progress * 3.0F);
        aimBanishedLunge(run, boss, center);
        if (over)
        {
            beginBanishedLunge(game, boss, center);
        }
        return;
    case BanishedMove::thrashTell:
        coastBanished(boss, 6.0F, deltaTime);
        boss.banishedWhirlSpeed = -3.0F * progress; // wound up the other way first
        if (over)
        {
            setBanishedMove(boss, BanishedMove::thrash, banishedThrashTime);
            playSFX(game, game.resources.sounds.slamBoom);
        }
        return;
    case BanishedMove::thrash:
        boss.banishedWhirlSpeed = 13.0F * (1.0F - 0.5F * progress);
        if (Vector2Distance(center, ship) < banishedThrashRadius + run.player.radius && !run.player.shieldActive && !run.player.dashing)
        {
            hitByBanished(game, banishedDashDamage);
        }
        if (over)
        {
            rest();
        }
        return;
    default: // recoil
        coastBanished(boss, 3.2F, deltaTime);
        boss.banishedTear = std::max(0.0F, boss.banishedTear - deltaTime / 0.35F);
        boss.banishedReveal = std::min(1.0F, boss.banishedReveal + deltaTime / 0.2F);
        if (over)
        {
            if (boss.banishedRammed)
            {
                wakeBanished(boss);
                return;
            }
            rest();
        }
        return;
    }
}

void updateBanished(Game& game, Boss& boss, float deltaTime)
{
    if (!boss.isBanished)
    {
        return;
    }

    const Vector2 bossCenter{.x = boss.position.x + boss.size.x / 2,
                             .y = boss.position.y + boss.size.y / 2};
    boss.hitFlashTimer = std::max(0.0F, boss.hitFlashTimer - deltaTime);

    if (chaseRunning(game.run))
    {
        updateBanishedChase(game, boss, deltaTime);
        return;
    }
    if (boss.health <= 0)
    {
        if (game.state == GameState::GAMEPLAY) // not in the frame the chase ended the game
        {
            beginBanishedChase(game, boss);
        }
        return;
    }

    if (boss.banishedStage == 1)
    {
        updateBanishedFinale(game, boss, bossCenter, deltaTime);
        const bool aiming = boss.banishedFinaleMove == BanishedMove::lungeTell;
        const Vector2 ahead = Vector2Normalize(Vector2Subtract(boss.targetPosition, bossCenter));
        swingBanishedArms(boss, aiming ? Vector2Scale(ahead, 120.0F) : Vector2{}, deltaTime);
        return;
    }
    updateBanishedFling(game.run, boss, deltaTime);

    if (game.run.qteBossId == boss.instanceId)
    {
        return; // Juggled owns the tentacles
    }
    updateBanishedHop(game.run, boss, bossCenter, deltaTime);
    watchBanishedPrey(game.run, boss, deltaTime);
    const bool caged = updateBanishedCage(game, boss, deltaTime);
    if (boss.banishedHop <= 0 && (!caged || boss.banishedGazePhase != 0)) // the eye stays shut while a cage closes
    {
        updateBanishedGaze(game, boss, bossCenter, deltaTime); // it also fires from the background
    }

    const bool bossVisible =
        std::abs(bossCenter.x - game.run.player.position.x) <=
            static_cast<float>(game.resources.screenWidth) / 2.0F + boss.size.x / 2.0F &&
        std::abs(bossCenter.y - game.run.player.position.y) <=
            static_cast<float>(game.resources.screenHeight) / 2.0F + boss.size.y / 2.0F;
    const float tentacleDeltaTime =
        bossVisible ? deltaTime : deltaTime * banishedOffscreenAggressionMult;

    // Attacks come one at a time from anywhere in view: a shared gate spaces the starts out, only
    // a few tentacles are out at once, and the slot order is shuffled so no tentacle goes first.
    boss.banishedAttackGate -= tentacleDeltaTime;
    int32_t active = 0;
    for (const int32_t phase : boss.banishedPhase)
    {
        active += phase != 0 ? 1 : 0;
    }
    const int32_t firstSlot = GetRandomValue(0, Boss::banishedTentacleCount - 1);

    // The big grab, on its own timer: everything else pulls back and one tentacle opens far off.
    bool bigOut = false;
    for (int32_t t = 0; t < Boss::banishedTentacleCount; t++)
    {
        bigOut = bigOut || (boss.banishedAttackKind.at(static_cast<size_t>(t)) == Boss::BanishedAttack::bigGrab && boss.banishedPhase.at(static_cast<size_t>(t)) != 0);
    }
    if (!bigOut)
    {
        boss.banishedBigTimer -= deltaTime;
    }
    if (!bigOut && !caged && boss.banishedBigTimer <= 0 && qteSlotFree(game.run))
    {
        int32_t slot = -1;
        for (int32_t order = 0; order < Boss::banishedTentacleCount && slot < 0; order++)
        {
            const int32_t t = (firstSlot + order) % Boss::banishedTentacleCount;
            slot = !boss.banishedStaggered.at(static_cast<size_t>(t)) ? t : -1;
        }
        if (slot >= 0)
        {
            recallBanishedTentacles(boss);
            boss.banishedSlamSticks = true;
            const auto sdx = static_cast<size_t>(slot);
            const Vector2 ship = game.run.player.position;
            const float a = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            const Vector2 at = Vector2Add(ship, Vector2{.x = std::cos(a) * banishedBigPortalDist, .y = std::sin(a) * banishedBigPortalDist});
            boss.banishedAttackKind.at(sdx) = Boss::BanishedAttack::bigGrab;
            boss.banishedIsFar.at(sdx) = true;
            boss.banishedAnchor.at(sdx) = at;
            boss.banishedTip.at(sdx) = at;
            boss.banishedAimAngle.at(sdx) = std::atan2(ship.y - at.y, ship.x - at.x);
            boss.banishedPhase.at(sdx) = 1;
            boss.banishedTimer.at(sdx) = banishedBigAimMax;
            boss.banishedBigStill = 0;
            boss.banishedBigShipPrev = ship;
            bigOut = true;
            playSFX(game, game.resources.sounds.bossWindUp);
        }
    }

    bool allStaggered = true;
    for (int32_t order = 0; order < Boss::banishedTentacleCount; order++)
    {
        const int32_t i = (firstSlot + order) % Boss::banishedTentacleCount;
        const auto idx = static_cast<size_t>(i);
        if (boss.banishedTentacleHitFlash.at(idx) > 0)
        {
            boss.banishedTentacleHitFlash.at(idx) -= deltaTime;
        }
        if (!boss.banishedStaggered.at(idx))
        {
            allStaggered = false;
        }
        if (boss.banishedStaggered.at(idx))
        {
            continue;
        }

        if (boss.banishedPhase.at(idx) == 0)
        {
            boss.banishedCooldown.at(idx) -= tentacleDeltaTime;
            if (boss.banishedCooldown.at(idx) > 0)
            {
                continue;
            }

            if (boss.banishedAttackGate > 0 || active >= banishedMaxActive || bigOut || caged)
            {
                continue;
            }
            boss.banishedAttackGate = static_cast<float>(GetRandomValue(static_cast<int32_t>(banishedAttackGapMin * 100),
                                                                        static_cast<int32_t>(banishedAttackGapMax * 100))) /
                                      100.0F;
            const int32_t kind = pickBanishedAttack(game.run, boss, active);
            if (kind < 0)
            {
                continue; // a pause
            }
            if (startBanishedAttack(game, boss, i, kind))
            {
                continue; // it set itself up; a cage or a pair takes other tentacles too
            }
            active++;

            const Vector2 ship = game.run.player.position;
            // Every attack comes through a portal torn open anywhere in view, never right on the ship.
            Vector2 at = ship;
            for (int32_t attempt = 0; attempt < 8 && Vector2Distance(at, ship) < banishedPortalClearance; attempt++)
            {
                at = Vector2Add(ship, Vector2{.x = static_cast<float>(GetRandomValue(-560, 560)),
                                              .y = static_cast<float>(GetRandomValue(-310, 310))});
            }
            boss.banishedAttackKind.at(idx) = kind;
            // What a hurl pulls through: an enemy (most often), a meteor, or a lava chunk.
            const int32_t pulled = GetRandomValue(0, 99);
            const auto enemyCount = static_cast<int32_t>(enemyKinds.size());
            boss.banishedHeldKind.at(idx) = [&]() -> int32_t
            {
                if (pulled < 60) { return GetRandomValue(0, enemyCount - 1); }
                if (pulled < 85) { return enemyCount; }
                return enemyCount + 1;
            }();
            boss.banishedIsFar.at(idx) = true;
            boss.banishedAnchor.at(idx) = at;
            boss.banishedTip.at(idx) = at;
            boss.banishedAimAngle.at(idx) = std::atan2(ship.y - at.y, ship.x - at.x);
            boss.banishedAimReach.at(idx) = 0;
            boss.banishedPhase.at(idx) = 1;
            boss.banishedTimer.at(idx) = banishedTentacleWindup;
            continue;
        }

        if (updateBanishedShapedAttack(game, boss, i, deltaTime))
        {
            continue;
        }

        if (boss.banishedPhase.at(idx) == 1 && boss.banishedAttackKind.at(idx) == Boss::BanishedAttack::bigGrab)
        {
            // The big grab aims for as long as the ship keeps moving and keeps away.
            const Vector2 ship = game.run.player.position;
            boss.banishedTimer.at(idx) -= deltaTime;
            if (boss.banishedTimer.at(idx) > banishedBigTell)
            {
                boss.banishedAimAngle.at(idx) = std::atan2(ship.y - boss.banishedAnchor.at(idx).y, ship.x - boss.banishedAnchor.at(idx).x);
                const float speed = deltaTime > 0 ? Vector2Distance(ship, boss.banishedBigShipPrev) / deltaTime : 0.0F;
                boss.banishedBigStill = speed < banishedBigStillSpeed ? boss.banishedBigStill + deltaTime : 0.0F;
                if (boss.banishedBigStill >= banishedBigStillTime || Vector2Distance(ship, boss.banishedAnchor.at(idx)) < banishedBigNear)
                {
                    boss.banishedTimer.at(idx) = banishedBigTell; // it flashes: block now
                    playSFX(game, game.resources.sounds.bossWindUp);
                }
            }
            boss.banishedBigShipPrev = ship;
            if (boss.banishedTimer.at(idx) <= 0)
            {
                boss.banishedPhase.at(idx) = 2;
                boss.banishedTimer.at(idx) = banishedBigLunge;
            }
            continue;
        }

        if (boss.banishedPhase.at(idx) == 1)
        {
            // The stance: it tracks the ship until the last moment, then the aim freezes.
            boss.banishedTimer.at(idx) -= tentacleDeltaTime;
            if (boss.banishedTimer.at(idx) > banishedAimLock)
            {
                const Vector2 toShip = Vector2Subtract(game.run.player.position, boss.banishedAnchor.at(idx));
                boss.banishedAimAngle.at(idx) = std::atan2(toShip.y, toShip.x);
                boss.banishedAimReach.at(idx) = std::min(Vector2Length(toShip) + banishedPierceOvershoot, banishedPierceReach);
            }
            if (boss.banishedTimer.at(idx) <= 0)
            {
                boss.banishedPhase.at(idx) = 2;
                boss.banishedTimer.at(idx) = boss.banishedAttackKind.at(idx) == Boss::BanishedAttack::grab ? banishedTentacleStrike : banishedPierceStrike;
                if (boss.banishedAttackKind.at(idx) == Boss::BanishedAttack::hurl)
                {
                    // Hurl: the enemy it pulled through leaves the tip down the frozen aim.
                    const Vector2 dir{.x = std::cos(boss.banishedAimAngle.at(idx)), .y = std::sin(boss.banishedAimAngle.at(idx))};
                    game.run.bossProjectiles.push_back(
                        BossProjectile{.position = Vector2Add(boss.banishedAnchor.at(idx), Vector2Scale(dir, banishedHurlRelease)),
                                       .velocity = Vector2Scale(dir, krakenLimbHurlSpeed),
                                       .radius = 22,
                                       .homing = false,
                                       .active = true,
                                       .fromPlayer = false,
                                       .damage = banishedHurlDamage,
                                       .health = 0,
                                       .isMeteor = false,
                                       .visualEnemyKind = boss.banishedHeldKind.at(idx),
                                       .energized = true});
                }
            }
            continue;
        }

        if (boss.banishedPhase.at(idx) == 2 && boss.banishedAttackKind.at(idx) == Boss::BanishedAttack::hurl)
        {
            boss.banishedTimer.at(idx) -= tentacleDeltaTime; // the throw's follow-through; the tip hits nothing
            if (boss.banishedTimer.at(idx) <= 0)
            {
                boss.banishedPhase.at(idx) = 3;
                boss.banishedTimer.at(idx) = banishedTentacleRetreat;
            }
            continue;
        }

        if (boss.banishedPhase.at(idx) == 2)
        {
            const bool big = boss.banishedAttackKind.at(idx) == Boss::BanishedAttack::bigGrab;
            const bool grab = boss.banishedAttackKind.at(idx) == Boss::BanishedAttack::grab || big;
            const float strike = [&]() -> float
            {
                if (big) { return banishedBigLunge; }
                if (grab) { return banishedTentacleStrike; }
                return banishedPierceStrike;
            }();
            const float progress = std::clamp(1.0F - boss.banishedTimer.at(idx) / strike, 0.0F, 1.0F);
            const Vector2 prevTip = boss.banishedTip.at(idx);
            if (grab)
            {
                // The grab lunges after the ship wherever it goes.
                const Vector2 toPlayer = Vector2Subtract(game.run.player.position, boss.banishedAnchor.at(idx));
                const float dist = big ? Vector2Length(toPlayer) : std::min(Vector2Length(toPlayer), banishedPierceReach);
                const Vector2 dir = Vector2Length(toPlayer) > 0.01F ? Vector2Normalize(toPlayer) : Vector2{.x = 0, .y = 1};
                boss.banishedTip.at(idx) =
                    Vector2Add(boss.banishedAnchor.at(idx), Vector2Scale(dir, dist * std::min(1.0F, progress / 0.7F))); // on the ship by 70%
            }
            else
            {
                // The pierce thrusts straight down its frozen aim: step off the line to dodge it.
                const float a = boss.banishedAimAngle.at(idx);
                const float out = boss.banishedAimReach.at(idx) * (1.0F - (1.0F - progress) * (1.0F - progress));
                boss.banishedTip.at(idx) =
                    Vector2Add(boss.banishedAnchor.at(idx), Vector2{.x = std::cos(a) * out, .y = std::sin(a) * out});
            }

            boss.banishedTimer.at(idx) -= tentacleDeltaTime;

            // The tip moves far in a frame, so test the stretch it just covered. A dash slips past all but the big grab.
            if ((big || !game.run.player.dashing || game.run.player.shieldActive) &&
                CheckCollisionCircleLine(game.run.player.position, banishedTentacleHitRadius + game.run.player.radius,
                                         prevTip, boss.banishedTip.at(idx)))
            {
                if (game.run.player.shieldActive)
                {
                    // Blocked: it recoils. Blocking the big grab paralyses that one tentacle (the bat, three).
                    boss.banishedPhase.at(idx) = 3;
                    boss.banishedTimer.at(idx) = banishedTentacleRetreat;
                    boss.banishedTentacleHitFlash.at(idx) = UpdateConstants::hitFlashDuration;
                    triggerBossShieldDashShake(game);
                    if (big)
                    {
                        boss.banishedBigTimer = banishedBigRetryGap;
                        boss.banishedStaggered.at(idx) = true;
                        boss.banishedPhase.at(idx) = 0;
                        spawnKillExplosion(game.run, boss.banishedTip.at(idx), Palette::Crit, 20, 1.2F);
                        playSFX(game, game.resources.sounds.critical);
                    }
                }
                else if (big)
                {
                    beginBanishedJuggled(game, boss, i);
                }
                else if (grab)
                {
                    beginBanishedCoil(boss, game.run.player, i, boss.banishedTip.at(idx));
                }
                else
                {
                    hitByBanished(game, banishedTentacleDamage);
                    boss.banishedPhase.at(idx) = 3;
                    boss.banishedTimer.at(idx) = banishedTentacleRetreat;
                }
                continue;
            }

            if (boss.banishedTimer.at(idx) <= 0)
            {
                boss.banishedPhase.at(idx) = 3;
                boss.banishedTimer.at(idx) = banishedTentacleRetreat;
                if (big)
                {
                    boss.banishedBigTimer = banishedBigRetryGap;
                }
            }
            continue;
        }

        if (boss.banishedPhase.at(idx) == 3)
        {
            boss.banishedTimer.at(idx) -= tentacleDeltaTime;
            if (boss.banishedTimer.at(idx) <= 0)
            {
                boss.banishedPhase.at(idx) = 0;
                boss.banishedCooldown.at(idx) =
                    static_cast<float>(GetRandomValue(
                        static_cast<int32_t>(banishedTentacleCooldownMin * 10),
                        static_cast<int32_t>(banishedTentacleCooldownMax * 10))) /
                    10.0F;
            }
            continue;
        }

        if (boss.banishedPhase.at(idx) == 5)
        {
            const float easeLerp = std::clamp(3.0F * deltaTime, 0.0F, 1.0F);
            boss.banishedTip.at(idx) = Vector2Lerp(boss.banishedTip.at(idx), game.run.player.position, easeLerp);
            boss.banishedAnchor.at(idx) = boss.banishedTip.at(idx);
            continue;
        }

        if (boss.banishedPhase.at(idx) == 6)
        {
            game.run.player.position = boss.banishedTip.at(idx);
            game.run.player.dashing = false;
            boss.banishedTimer.at(idx) -= deltaTime;
            if (boss.banishedTimer.at(idx) <= 0)
            {
                resolveBanishedCoil(game, boss, i);
            }
        }
    }

    if (allStaggered)
    {
        boss.banishedStage = 1;
        boss.banishedInBody = true; // it comes out of the background, in its body, beside the ship
        const Vector2 ship = game.run.player.position;
        const Vector2 out = Vector2Subtract(bossCenter, ship);
        const Vector2 side = Vector2Length(out) > 1.0F ? Vector2Normalize(out) : Vector2{.x = 0, .y = -1};
        const Vector2 at = Vector2Add(ship, Vector2{.x = side.x * 420.0F, .y = side.y * 340.0F});
        boss.position = Vector2Subtract(at, Vector2Scale(boss.size, 0.5F));
        boss.banishedPrev = boss.position;
        boss.banishedLean = Vector2{};
        boss.banishedLeanVelocity = Vector2{};
        boss.banishedWhirl = 0;
        boss.banishedTossAnchor = at;
        boss.chargeVelocity = Vector2{};
        boss.banishedReveal = 0;
        boss.banishedHop = 0;
        boss.banishedGazePhase = 0;
        boss.banishedGazeTimer = banishedGazeGapMin;
        boss.banishedFinaleLeft = banishedFinaleMoves;
        boss.banishedFinaleLast = BanishedMove::hover;
        boss.banishedFinaleChain = 0;
        boss.banishedFinaleDashes = 0;
        boss.banishedFinaleEyeDash = false;
        boss.banishedRammed = false;
        setBanishedMove(boss, BanishedMove::emerge, banishedEmergeTime);
        playSFX(game, game.resources.sounds.bossWindUp);
        boss.banishedEyeChargeBurstUsed = false;
        restBanishedTentacles(boss);
    }
}
