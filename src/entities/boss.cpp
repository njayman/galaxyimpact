#include "boss_internal.hpp"
#include "tutorial.hpp"

#include <numbers>

namespace
{
constexpr float twinHealthMult = 0.55F;
constexpr float twinSizeMult = 0.85F;
constexpr float twinSpawnGap = 260;
} // namespace

void spawnBossInstance(Game& game, float healthMult, float sizeMult, bool isMega, bool isSwarm)
{
    const int32_t tier = game.run.waveNumber / megaBossWaveInterval;

    const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
    const auto dist = static_cast<float>(GetRandomValue(1200, 1500));
    const Vector2 spawnPos =
        Vector2Add(game.run.player.position,
                   Vector2{.x = std::cos(angle) * dist, .y = std::sin(angle) * dist});

    auto typeIndex =
        static_cast<size_t>(GetRandomValue(0, static_cast<int32_t>(bossTypes.size()) - 1));
    // Wave Bosses fighting in a biome draw only from that biome's pool.
    constexpr std::array<std::string_view, 5> beltPool{
        "Shatter Prime", "Fracture Queen", "Ashen Sentinel", "Barrier Colossus", "Warbringer"};
    constexpr std::array<std::string_view, 4> rustPool{
        "The Last Signal", "Hollow Idol", "Dim Reaver", "Static Wraith"};
    constexpr auto isBossType = [](std::string_view n)
    { return std::ranges::find(bossTypes, n, &BossType::name) != bossTypes.end(); };
    static_assert(std::ranges::all_of(beltPool, isBossType));
    static_assert(std::ranges::all_of(rustPool, isBossType));
    const Biome biome = currentBiome(game.run.waveNumber);
    std::span<const std::string_view> pool;
    if (biome == Biome::ShatteredBelt)
    {
        pool = beltPool;
    }
    else if (biome == Biome::Rustbloom)
    {
        pool = rustPool;
    }
    if (!pool.empty())
    {
        const auto name =
            pool[static_cast<size_t>(GetRandomValue(0, static_cast<int32_t>(pool.size()) - 1))];
        typeIndex = static_cast<size_t>(
            std::ranges::find(bossTypes, name, &BossType::name) - bossTypes.begin());
    }
    if constexpr (DemoConfig::isDemoBuild)
    {
        typeIndex = DemoConfig::allowedBossTypeIndices.at(static_cast<size_t>(GetRandomValue(
            0, static_cast<int32_t>(DemoConfig::allowedBossTypeIndices.size()) - 1)));
    }
    const auto& type = bossTypes.at(typeIndex);
    Color color = type.color;
    if (biome == Biome::ShatteredBelt)
    {
        color = ColorLerp(type.color, Palette::ShatteredBeltAccent, beltDustTint);
    }
    else if (biome == Biome::Rustbloom)
    {
        color = ColorLerp(type.color, Palette::RustbloomAccent, rustbloomTint);
    }

    const auto health =
        static_cast<int32_t>(static_cast<float>(500 + tier * bossHpPerTier) * healthMult *
                             type.healthMult * enemyHealthMult *
                             enemyHealthScale(game));
    const float size = 100.0F * sizeMult * type.sizeMult;

    auto moveset = sampleBossMoveset(bossMoveCount);
    const BossAttack firstAttack = moveset.front();

    // Its own id, or no Boss QTE can find it. Clear of the Biome Bosses' ids, which are spawn counts.
    const auto nextId = [&] { return 100000 + static_cast<int32_t>(++game.run.nextEnemyId); };
    const bool signature = !DemoConfig::isDemoBuild && !game.tutorial.active; // the tutorial Boss stays plain
    game.run.bosses.push_back(
        Boss{.position = spawnPos,
             .size = Vector2{.x = size, .y = size},
             .color = color,
             .baseColor = color,
             .health = health,
             .maxHealth = health,
             .state = BossState::IDLE,
             .attack = firstAttack,
             .moveset = std::move(moveset),
             .attackTimer = static_cast<float>(GetRandomValue(15, 35)) / 10.0F,
             .stateTimer = 0,
             .targetPosition = Vector2{},
             .slamHit = false,
             .beamShieldLatched = false,
             .wormholeBeamOrigin = Vector2{},
             .chargeVelocity = Vector2{},
             .barrageTimer = 0,
             .hitByDash = false,
             .isMega = isMega,
             .isSwarm = isSwarm,
             .strafePhase = static_cast<float>(GetRandomValue(0, 628)) / 100.0F,
             .hitFlashTimer = 0,
             .shape = type.shape,
             .typeIndex = static_cast<int32_t>(typeIndex),
             // ponytail: demo builds keep the plain loop; the director needs ChargeDash, which
             // the demo's attack allowlist excludes.
             .usesDirector = !DemoConfig::isDemoBuild,
             .patternTimer = 5.0F, // open with a hover so the player sees it before it dashes
             .signature = signature});
    game.run.bosses.back().instanceId = nextId();

    if (signature && type.shape == BossShape::TwinDome && !isSwarm)
    {
        // The Pair: two smaller hulls sharing the health of about one Boss.
        Boss& first = game.run.bosses.back();
        first.size = Vector2Scale(first.size, twinSizeMult);
        first.maxHealth = std::max(1, static_cast<int32_t>(static_cast<float>(health) * twinHealthMult));
        first.health = first.maxHealth;
        first.pairKey = ++game.run.nextEnemyId;
        Boss second = first;
        second.instanceId = nextId();
        second.pairSecond = true;
        second.strafePhase += std::numbers::pi_v<float>;
        second.position = Vector2Add(second.position, Vector2{.x = -std::sin(angle) * twinSpawnGap, .y = std::cos(angle) * twinSpawnGap});
        game.run.bosses.push_back(std::move(second));
    }
}

void spawnBossWave(Game& game, float healthMult, float sizeMult, bool isMega)
{
    game.run.bossSpawnCount++;
    const bool isSwarm = game.run.bossSpawnCount % bossSwarmInterval == 0;
    const int count = isSwarm ? 3 : 1;
    for (int i = 0; i < count; i++)
    {
        spawnBossInstance(game, healthMult, sizeMult, isMega, isSwarm);
    }
    playSFX(game, game.resources.sounds.bossWindUp);
}

void spawnBoss(Game& game) { spawnBossWave(game, megaBossHealthMult, megaBossSizeMult, true); }

void spawnMiniboss(Game& game) { spawnBossWave(game, miniBossHealthMult, miniBossSizeMult, false); }

void spawnSwarmBoss(Game& game)
{
    for (int i = 0; i < 3; i++)
    {
        spawnBossInstance(game, megaBossHealthMult, megaBossSizeMult, true, true);
    }
    playSFX(game, game.resources.sounds.bossWindUp);
}

void spawnSurpriseSwarm(Game& game)
{
    const size_t before = game.run.bosses.size();
    spawnSwarmBoss(game);
    for (size_t i = before; i < game.run.bosses.size(); i++)
    {
        game.run.bosses.at(i).isSurprise = true;
    }
}

// Rush is over for this plate: fly back to its slot with no leftover dash state.
void sendRushPlateHome(Boss& plate)
{
    plate.plateRushPhase = 0;
    plate.plateRushDelay = 0;
    plate.plateReturning = true;
    plate.dashHitPlayer = false;
    plate.state = BossState::IDLE;
    plate.chargeVelocity = Vector2{};
}

// Turns `heading` toward `desired` by at most maxTurn radians; either may be zero length.
auto steerHeading(Vector2 heading, Vector2 desired, float maxTurn) -> Vector2
{
    if (Vector2LengthSqr(desired) < 0.0001F)
    {
        return heading;
    }
    desired = Vector2Normalize(desired);
    if (Vector2LengthSqr(heading) < 0.0001F)
    {
        return desired;
    }
    heading = Vector2Normalize(heading);
    const float turn = std::atan2(heading.x * desired.y - heading.y * desired.x, Vector2DotProduct(heading, desired));
    return Vector2Rotate(heading, std::clamp(turn, -maxTurn, maxTurn));
}

void updateBossMovement(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    if (boss.hitFlashTimer > 0)
    {
        boss.hitFlashTimer -= deltaTime;
    }

    if (boss.recoveryTimer > 0)
    {
        boss.recoveryTimer -= deltaTime;
    }

    if ((boss.isWreckwormHead && boss.wreckwormPunishTimer > 0) ||
        (boss.isSlagmaw && boss.slagmawPunishTimer > 0) || boss.qteStunTimer > 0)
    {
        return; // stunned by a clean Constrict, Rush or Swallowed
    }

    if (!boss.isWreckwormSegment && !(boss.isBeltbreakerPlate && boss.plateAttached) &&
        boss.health > 0 && boss.state == BossState::IDLE && boss.dazedTimer <= 0 &&
        boss.phaseInvulnTimer <= 0 && boss.downedTimer <= 0 && boss.pattern != BossPattern::TetherSweep &&
        Vector2Distance(game.run.player.position, bossCenter) <= UpdateConstants::shockwaveStompRadius)
    {
        boss.meleeStompTimer += deltaTime;
        if (boss.meleeStompTimer >= bossMeleeStompTriggerDuration)
        {
            boss.meleeStompTimer = 0;
            forceBossAttack(game, boss, BossAttack::ShockwaveStomp);
        }
    }
    else
    {
        boss.meleeStompTimer = 0;
    }

    if (boss.isWreckwormSegment && !boss.wreckwormFreed)
    {
        return;
    }

    if (boss.isBeltbreakerPlate)
    {
        if (boss.dazedTimer > 0)
        {
            boss.dazedTimer -= deltaTime;
        }
        if (boss.plateRushPhase != 0 && boss.plateRushPhase != 4)
        {
            // Owned by the plate-rush cutscene state machine.
            return;
        }
        if (boss.plateRushPhase == 4)
        {
            // Broken / timed-out plate: a live charge dash. Contact hurts.
            boss.position = Vector2Add(
                boss.position,
                Vector2Scale(boss.chargeVelocity, deltaTime));
            const Vector2 plateCenter{.x = boss.position.x + boss.size.x / 2,
                                      .y = boss.position.y + boss.size.y / 2};
            if (Vector2Distance(plateCenter, game.run.player.position) <=
                UpdateConstants::beltbreakerPlateRushHitRadius)
            {
                if (!boss.dashHitPlayer && game.run.player.health > 0 &&
                    !game.run.player.shieldActive && !game.run.player.dashing &&
                    game.run.player.immunityTimer <= 0)
                {
                    boss.dashHitPlayer = true;
                    damagePlayer(game, enemyDamage(game.run, 2));
                }
                // One way or another the pass is over: send it home.
                sendRushPlateHome(boss);
                return;
            }
            boss.plateRushDelay -= deltaTime;
            if (boss.plateRushDelay <= -UpdateConstants::beltbreakerRushLooseLingerTime)
            {
                sendRushPlateHome(boss);
            }
            return;
        }
        if (boss.mirror)
        {
            flyMirrorPlate(boss, deltaTime);
            return;
        }
        if (boss.plateAttached)
        {
            if (Boss* core = findBeltbreakerById(game.run, boss.plateOwnerId); core != nullptr)
            {
                const Vector2 slotCenter = beltbreakerPlateSlotPosition(*core, boss.plateSlotIndex);
                boss.position = Vector2Subtract(
                    slotCenter, Vector2{.x = boss.size.x / 2, .y = boss.size.y / 2});
            }

            if (boss.health > 0 && boss.health < boss.maxHealth)
            {
                const float healPerSecond =
                    static_cast<float>(boss.maxHealth) / beltbreakerPlateRegenDuration;
                const int32_t healPerStep = static_cast<int32_t>(healPerSecond / frameScale) + 1;
                boss.health = std::min(
                    boss.maxHealth, boss.health + healPerStep * UpdateConstants::fixedSteps(boss.plateRegenSteps, deltaTime));
            }
            return;
        }
        if (boss.plateReturning)
        {
            if (Boss* core = findBeltbreakerById(game.run, boss.plateOwnerId); core != nullptr)
            {
                const Vector2 targetCenter =
                    beltbreakerPlateSlotPosition(*core, boss.plateSlotIndex);
                const Vector2 dir = Vector2Subtract(targetCenter, bossCenter);
                const float dist = Vector2Length(dir);
                if (dist > beltbreakerReturnArriveDist)
                {
                    boss.position =
                        Vector2Add(boss.position,
                                   Vector2Scale(Vector2Normalize(dir), beltbreakerPlateReturnSpeed *
                                                                           deltaTime * frameScale));
                }
                else
                {

                    boss.plateAttached = true;
                    boss.plateReturning = false;
                    boss.plateExcursionTimer = 0;
                }
            }
            else
            {

                boss.plateReturning = false;
            }
            return;
        }

        if (boss.plateExcursionTimer > 0)
        {
            boss.plateExcursionTimer -= deltaTime;
            if (boss.plateExcursionTimer <= 0)
            {
                boss.plateExcursionTimer = 0;
                boss.plateReturning = true;
                return;
            }
        }

    }

    if (boss.isSlagmaw)
    {
        return; // the lava mole never flies: it moves blob to blob under the magma (updateLavaMole)
    }

    if (boss.state == BossState::SHOOTING || boss.recoveryTimer > 0 || boss.beamRelays > 0) // a bent beam is lined up standing still
    {
        return;
    }

    if (boss.debuffStatic)
    {
        return;
    }

    const Vector2 toPlayer = Vector2Subtract(game.run.player.position, bossCenter);
    const float dist = Vector2Length(toPlayer);
    if (dist <= 1.0F)
    {
        return;
    }

    const Vector2 dirToPlayer = Vector2Scale(toPlayer, 1.0F / dist);
    const Vector2 perp{.x = -dirToPlayer.y, .y = dirToPlayer.x};

    const bool enraged =
        !boss.usesDirector && boss.health > 0 &&
        static_cast<float>(boss.health) <= static_cast<float>(boss.maxHealth) * enrageHealthFrac;

    const float speedMult = (enraged ? 1.25F : 1.0F) * (boss.debuffFreeze ? freezeSlowMult : 1.0F) *
                            (boss.shockwaveSlowTimer > 0 ? boss.shockwaveSlowMult : 1.0F) *
                            (boss.isBeltbreakerPlate ? beltbreakerPlateMoveSpeedMult : 1.0F) *
                            (boss.isWreckwormHead ? boss.wreckwormSpeedMult * wreckwormChaseSpeedMult
                                                  : 1.0F) *
                            (boss.isSlagmaw ? slagmawMoveSpeedMult : 1.0F);

    Vector2 move;
    if (boss.usesDirector)
    {
        // Director bosses scale their own speed per pattern, so keep the magnitude.
        move = bossDirectorMove(game, boss, bossCenter);
        if (Vector2Length(move) > 0)
        {
            // Keep the pattern's speed, but turn toward its direction instead of snapping to it.
            const float magnitude = Vector2Length(move);
            boss.moveHeading = steerHeading(boss.moveHeading, move, directorTurnRate * deltaTime);
            const float chaseSpeed = (game.run.player.speed * 1.15F + 1) * speedMult;
            boss.position = Vector2Add(boss.position,
                                       Vector2Scale(boss.moveHeading, magnitude * chaseSpeed * deltaTime * frameScale));
        }
        return;
    }
    if (boss.isWreckwormHead)
    {
        move = dirToPlayer;
    }
    else
    {
        // Sweep round the player at the engage distance, the orbit slowly reversing.
        const float radialAmount =
            std::clamp((dist - bossEngageDistance) / bossEngageDistance, -1.5F, 1.5F);
        const float orbit = std::sin(static_cast<float>(GetTime()) * 0.35F + boss.strafePhase);
        move = Vector2Add(Vector2Scale(dirToPlayer, radialAmount), Vector2Scale(perp, orbit * 1.4F));
    }

    if (Vector2Length(move) > 0)
    {
        const float chaseSpeed = (game.run.player.speed * 1.15F + 1) * speedMult;
        boss.moveHeading = steerHeading(boss.moveHeading, move,
                                        (boss.isWreckwormHead ? wreckwormTurnRate : bossTurnRate) * deltaTime);
        move = Vector2Scale(boss.moveHeading, chaseSpeed);
        boss.position = Vector2Add(boss.position, Vector2Scale(move, deltaTime * frameScale));

        if (boss.isWreckwormHead && GetRandomValue(0, 3) == 0)
        {
            game.run.flameParticles.push_back(
                Particle{.position = bossCenter,
                        .velocity = Vector2Scale(move, -0.3F),
                        .radius = boss.size.x * 0.05F,
                        .life = 1.2F,
                        .maxLife = 1.2F,
                        .color = Palette::RustbloomAccent});
        }
    }
}

auto findBossById(GameplayState& run, int32_t instanceId) -> Boss*
{
    for (auto& boss : run.bosses)
    {
        if (boss.health > 0 && boss.instanceId == instanceId)
        {
            return &boss;
        }
    }
    return nullptr;
}

void applyElementDebuff(Boss& boss, ElementType element, float burnDps)
{
    switch (element)
    {
    case ElementType::Static:
    case ElementType::Freeze:
        break;
    case ElementType::Burn:
        if (boss.burnDps <= 0)
        {
            boss.burnDps = burnDps;
        }
        break;
    case ElementType::Count:
        break;
    }
}

void applyActiveElementalDebuffs(const Game& game, Boss& boss)
{
    const float burnDps = currentBurnDps(game.run);
    for (size_t e = 0; e < static_cast<size_t>(ElementType::Count); e++)
    {
        if (game.run.player.elementalBuffTimer.at(e) > 0)
        {
            applyElementDebuff(boss, static_cast<ElementType>(e), burnDps);
        }
    }
}

void damageBoss(Game& game, Boss& boss, int32_t amount, bool applyShake, bool piercesTailWrap,
                bool hitsStaggeredKrakenTentacle)
{
    if (boss.isBanished)
    {
        // ponytail: the eye only takes damage from the dedicated shield-dash/nerve burst
        // (damageBanishedEyeBurst) so it can only be hit once per exposure; incidental
        // weapon fire does nothing, until the chase at the end.
        damageChasedBanished(game, boss, amount);
        return;
    }

    if (boss.isKraken && !hitsStaggeredKrakenTentacle && boss.krakenCoreExposedTimer <= 0 &&
        boss.qteStunTimer <= 0)
    {
        // The core only takes weapon damage during the coordinated tentacle-down exposure.
        boss.hitFlashTimer = UpdateConstants::hitFlashDuration;
        return;
    }

    if (boss.downedTimer > 0)
    {
        return; // a downed twin only falls with the other one
    }

    applyActiveElementalDebuffs(game, boss);

    if (boss.isBeltbreaker &&
        (boss.beltbreakerShielded || countAttachedAlivePlates(game.run, boss) > 0))
    {
        boss.hitFlashTimer = UpdateConstants::hitFlashDuration;
        return;
    }
    if (boss.isBeltbreaker && boss.beltbreakerPunishTimer > 0)
    {
        amount = static_cast<int32_t>(std::ceil(static_cast<float>(amount) * UpdateConstants::beltbreakerPunishDamageMult));
    }
    if (boss.isWreckwormHead && boss.wreckwormPunishTimer > 0)
    {
        amount = static_cast<int32_t>(std::ceil(static_cast<float>(amount) * UpdateConstants::wreckwormPunishDamageMult));
    }
    if (boss.isSlagmaw && boss.moleUnder > 0.5F)
    {
        return; // ponytail: underground; shots still stop on the swell
    }
    if (boss.isSlagmaw && boss.slagmawBloomed)
    {
        amount = static_cast<int32_t>(std::ceil(static_cast<float>(amount) * slagmawBloomDamageMult));
    }
    if (boss.isSlagmaw && boss.slagmawPunishTimer > 0)
    {
        amount = static_cast<int32_t>(std::ceil(static_cast<float>(amount) * UpdateConstants::slagmawPunishDamageMult));
    }
    if (boss.qteStunTimer > 0)
    {
        amount = static_cast<int32_t>(std::ceil(static_cast<float>(amount) * UpdateConstants::qteStunDamageMult));
    }
    if (bossQteActive(game.run))
    {
        amount = static_cast<int32_t>(std::ceil(static_cast<float>(amount) * UpdateConstants::qteDamageMult));
    }

    if (boss.isWreckwormHead && boss.state == BossState::SHOOTING &&
        boss.attack == BossAttack::TailWrap && !piercesTailWrap && boss.segmentCount > 0 &&
        boss.plateCount * 2 >= boss.segmentCount)
    {
        boss.hitFlashTimer = UpdateConstants::hitFlashDuration;
        return;
    }

    if (const float mult = bossDirectorDamageMult(boss); mult != 1.0F)
    {
        if (mult <= 0)
        {
            boss.hitFlashTimer = UpdateConstants::hitFlashDuration;
            return;
        }
        amount = std::max(1, static_cast<int32_t>(static_cast<float>(amount) * mult));
    }

    const float signatureMult = signatureDamageMult(game.run, boss);
    if (signatureMult != 1.0F)
    {
        amount = std::max(1, static_cast<int32_t>(static_cast<float>(amount) * signatureMult));
    }

    // During a Constrict Punish Window the armour takes full damage.
    if (boss.isWreckwormSegment && boss.isArmorSegment)
    {
        const Boss* head = findWreckwormHeadById(game.run, boss.segmentOwnerId);
        if (head == nullptr || head->wreckwormPunishTimer <= 0)
        {
            amount = std::max(
                1, static_cast<int32_t>(static_cast<float>(amount) * wreckwormArmorDamageMult));
        }
    }

    // Never below 0: a blast after the frame's death check would leave it negative for a frame.
    boss.health = std::max(tutorialBossFloor(game), boss.health - amount);
    if (game.sandbox && game.sandboxBossNoDeath)
    {
        boss.health = std::max(1, boss.health);
    }
    boss.hitFlashTimer = signatureMult < 1.0F ? 0 : UpdateConstants::hitFlashDuration; // armour: the plates flash
    resolveTwinDeath(game, boss);
    spawnDamageNumber(game.run, boss.position, amount);

    if (applyShake)
    {
        triggerShake(game, damageShakeIntensity(amount), damageShakeDuration);
    }

    constexpr float heavyHitFraction = 0.05F;
    constexpr float heavyHitPause = 0.1F;
    if (boss.maxHealth > 0 &&
        static_cast<float>(amount) / static_cast<float>(boss.maxHealth) >= heavyHitFraction)
    {
        triggerHitPause(game, heavyHitPause);
    }

    if (boss.isWreckwormHead && !boss.moltThresholds.empty() && boss.maxHealth > 0)
    {
        const float frac = static_cast<float>(boss.health) / static_cast<float>(boss.maxHealth);
        if (frac <= boss.moltThresholds.back())
        {
            boss.moltThresholds.pop_back();
            triggerWreckwormMolt(game.run, boss);
        }
    }
}

// Boss state IDLE: one step.
static void updateBossIdle(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter, float rateMult)
{
    boss.attackTimer -= deltaTime;

    if (boss.attackTimer <= 0 && boss.health > 0 && boss.wreckwormPunishTimer <= 0 &&
        boss.slagmawPunishTimer <= 0 && boss.qteStunTimer <= 0 && bossOnScreen(game, bossCenter) &&
        (!boss.isSlagmaw || (!boss.moleHidden && boss.moleUnder <= 0.05F)))
    {
        boss.attack = boss.moveset.at(static_cast<size_t>(
            GetRandomValue(0, static_cast<int32_t>(boss.moveset.size()) - 1)));
        const bool pounceChained = boss.isSlagmaw && boss.rampageDashesLeft > 0;
        if (pounceChained)
        {
            boss.attack = BossAttack::ChargeDash;
            boss.rampageDashesLeft--;
        }
        else if (boss.isSlagmaw && boss.attack == BossAttack::ChargeDash)
        {
            boss.rampageDashesLeft = slagmawPounceCount - 1; // Pounce Frenzy
        }
        // A bare Beltbreaker has no plates for Ring Crush or Plate Hurl: it rampages
        // (chained dashes) or bursts a shard nova, at random.
        bool shardNova = false;
        if (boss.isBeltbreaker && beltbreakerBare(game.run, boss) &&
            (boss.attack == BossAttack::GravityWell || boss.attack == BossAttack::PlateHurl))
        {
            if (GetRandomValue(0, 1) == 0)
            {
                boss.attack = BossAttack::ChargeDash;
                boss.rampageDashesLeft = beltbreakerRampageDashes - 1;
            }
            else
            {
                boss.attack = BossAttack::Barrage;
                shardNova = true;
            }
        }
        boss.state = BossState::WINDING_UP;
        boss.stateTimer = bossWindupDuration(boss.attack) * rateMult;
        boss.beamShieldLatched = false;
        if (boss.isBeltbreaker && boss.attack == BossAttack::Barrage)
        {
            boss.stateTimer = rubbleBarrageTell; // core flashes amber
        }
        else if (boss.isWreckwormHead && !boss.krakenSnakeVariant &&
                 boss.attack == BossAttack::Barrage)
        {
            boss.stateTimer = sporeSpitTell; // head flares green
        }
        else if (boss.isBeltbreaker && boss.attack == BossAttack::GravityWell)
        {
            boss.stateTimer = ringCrushTell; // plates contract round the core
        }
        else if (boss.isSlagmaw && boss.attack == BossAttack::Barrage)
        {
            boss.stateTimer = slagSprayTell; // body flares gold
        }
        else if (boss.isSlagmaw && boss.attack == BossAttack::Devour)
        {
            boss.stateTimer = eruptTell; // dives; the ring hunts the player
            boss.eruptAt = game.run.player.position;
        }
        else if (boss.isSlagmaw && boss.attack == BossAttack::BurrowCharge)
        {
            boss.stateTimer = tunnelTell;
        }
        else if (boss.isSlagmaw && boss.attack == BossAttack::Spread)
        {
            boss.stateTimer = petalTell; // the collar flares
        }
        else if (pounceChained)
        {
            boss.stateTimer = pounceChainTell;
        }

        switch (boss.attack)
        {
        case BossAttack::Spread:
            boss.color = Palette::BossSpread;
            boss.spreadWindupShots = 0;
            break;
        case BossAttack::Slam:
            boss.color = Palette::Accent;
            break;
        case BossAttack::Beam:
            boss.color = Palette::BossBeam;
            break;
        case BossAttack::WormholeBeam:
            boss.color = Palette::Shield;
            break;
        case BossAttack::ChargeDash:
            boss.color = Palette::Crit;
            break;
        case BossAttack::SummonAdds:
            boss.color = Palette::Charge;
            break;
        case BossAttack::ShockwaveStomp:
            boss.color = Palette::Haze;
            break;
        case BossAttack::Barrage:
            boss.barragePattern = [&]() -> int32_t
            {
                if (boss.isBeltbreaker) { return shardNova ? 2 : 0; }
                return GetRandomValue(0, 2);
            }();
            boss.barrageAngle = std::atan2(game.run.player.position.y - bossCenter.y,
                                           game.run.player.position.x - bossCenter.x);
            boss.color = [&]() -> Color
            {
                if (boss.isBeltbreaker) { return Palette::ShatteredBeltAccent; }
                if (boss.isWreckwormHead && !boss.krakenSnakeVariant) { return Palette::RustbloomAccent; }
                return Palette::BossSpread;
            }();
            break;
        case BossAttack::GravityWell:
            boss.color = boss.isBeltbreaker ? Palette::ShatteredBeltAccent : Palette::StructMid;
            break;
        case BossAttack::HomingBarrage:
            boss.color = Palette::BossHoming;
            break;
        case BossAttack::PlateHurl:
            boss.color = Palette::Shield;
            break;
        case BossAttack::BurrowCharge:
        {
            boss.color = Palette::RustbloomHaze;
            if (boss.isSlagmaw)
            {
                break; // dives where it is
            }

            const float burrowAngle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            const auto burrowDist = static_cast<float>(GetRandomValue(550, 700));
            const Vector2 entry = Vector2Add(game.run.player.position,
                                             Vector2{.x = std::cos(burrowAngle) * burrowDist,
                                                     .y = std::sin(burrowAngle) * burrowDist});
            boss.position =
                Vector2Subtract(entry, Vector2{.x = boss.size.x / 2, .y = boss.size.y / 2});
            if (boss.isWreckwormHead)
            {
                const Vector2 entryTrailDir = Vector2Normalize(
                    Vector2Subtract(entry, game.run.player.position));
                seedWreckwormTrail(boss, entry, entryTrailDir);
            }
            break;
        }
        case BossAttack::CoilClamp:
            boss.color = Palette::RustbloomAccent;
            break;
        case BossAttack::MeteorHell:
        case BossAttack::MeteorSwarm:
            boss.color = Palette::SolarForgeAccent;
            break;
        case BossAttack::DashRush:
        case BossAttack::TailWrap:
            boss.color = Palette::Crit;
            break;
        case BossAttack::CloudBreath:
            boss.color = Palette::RustbloomAccent;
            break;
        case BossAttack::Devour:
            boss.color = Palette::Charge;
            break;
        case BossAttack::Count:
            break;
        }

        playSFX(game, game.resources.sounds.bossWindUp);
    }
}

void updateBoss(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter)
{
    if (boss.shockwaveSlowTimer > 0)
    {
        boss.shockwaveSlowTimer -= deltaTime;
    }

    if (boss.debuffStatic)
    {
        return;
    }

    if (boss.isBeltbreakerPlate &&
        (boss.plateAttached || boss.mirror || boss.plateRushPhase != 0))
    {
        return;
    }

    if (boss.isWreckwormSegment && !boss.wreckwormFreed)
    {
        return;
    }

    if (boss.isWreckwormHead && boss.wreckwormPunishTimer > 0)
    {
        boss.wreckwormPunishTimer -= deltaTime; // stunned: starts no attack (IDLE below)
    }
    if (boss.qteStunTimer > 0)
    {
        boss.qteStunTimer -= deltaTime; // stunned after a clean Rush: starts no attack (IDLE below)
    }
    if (boss.isSlagmaw)
    {
        if (boss.slagmawPunishTimer > 0)
        {
            boss.slagmawPunishTimer -= deltaTime; // choking: starts no attack (IDLE below)
        }
        // The maw tracks the player, held while it bites.
        if (boss.state != BossState::SHOOTING || boss.attack != BossAttack::Devour)
        {
            const Vector2 toPlayer = Vector2Normalize(Vector2Subtract(game.run.player.position, bossCenter));
            boss.slagmawFacing = Vector2Normalize(
                Vector2Lerp(boss.slagmawFacing, toPlayer, std::min(1.0F, deltaTime * 2.5F)));
        }
        updateLavaMole(game, boss, bossCenter, deltaTime);
    }

    if (boss.state != BossState::WINDING_UP)
    {
        boss.windupTotal = 0;
    }
    if (boss.usesDirector && updateBossDirector(game, boss, bossCenter, deltaTime))
    {
        return;
    }

    const bool enraged =
        boss.health > 0 &&
        static_cast<float>(boss.health) <= static_cast<float>(boss.maxHealth) * enrageHealthFrac;
    float rateMult = enraged ? enrageSpeedMult : 1.0F;

    if (boss.isSlagmaw && boss.slagmawBloomed)
    {
        rateMult *= slagmawBloomRateMult;
    }
    if (boss.isBeltbreaker && boss.plateCount > 0)
    {
        // No minions left to hide behind: the core attacks faster the fewer plates remain.
        const float plateFrac =
            static_cast<float>(countAttachedAlivePlates(game.run, boss)) / static_cast<float>(boss.plateCount);
        rateMult = std::min(rateMult, Lerp(beltbreakerNoPlatesSpeedMult, 1.0F, plateFrac));
    }

    // The Storm Serpent waits out the Kraken's beam, so two big warnings never cross.
    if (boss.krakenSnakeVariant && boss.isWreckwormHead && boss.state == BossState::IDLE &&
        std::ranges::any_of(game.run.bosses, [](const Boss& b)
                            { return b.isKraken && b.state != BossState::IDLE && b.attack == BossAttack::Beam; }))
    {
        boss.attackTimer = std::max(boss.attackTimer, 0.3F);
    }

    switch (boss.state)
    {
    case BossState::IDLE:
        updateBossIdle(game, deltaTime, boss, bossCenter, rateMult);
        break;
    case BossState::WINDING_UP:
        updateBossWindup(game, deltaTime, boss, bossCenter);
        break;
    case BossState::SHOOTING:
        updateBossShooting(game, deltaTime, boss, bossCenter, rateMult);
        break;
    }
}

auto bossOnScreen(const Game& game, Vector2 bossCenter) -> bool
{
    return !isOutsideCameraView(game, bossCenter, -bossOnScreenInset);
}
