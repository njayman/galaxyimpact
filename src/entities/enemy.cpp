#include "update.hpp"

#include "entities/ship.hpp"
#include "raymath.h"
#include "update_constants.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <cstddef>
#include <vector>

auto waveEnemyScale(const GameplayState& run) -> float
{
    return 1 +
           static_cast<float>(run.waveNumber - 1) * UpdateConstants::waveEnemyScalePerWave +
           static_cast<float>(run.level - 1) * UpdateConstants::waveEnemyScalePerLevel;
}

auto enemyDamage(const GameplayState& run, int32_t base) -> int32_t
{
    return static_cast<int32_t>(static_cast<float>(base) * enemyDamageMult * waveEnemyScale(run));
}

auto isDasher(const EnemyKind& kind) -> bool
{
    return kind.pattern == EnemyPattern::Charge || kind.rollCharge;
}

auto activeDasherCount(const GameplayState& run) -> int
{
    return static_cast<int>(std::ranges::count_if(
        run.enemies, [](const Enemy& enemy)
        { return enemy.active && isDasher(enemyKinds.at(static_cast<size_t>(enemy.kind))); }));
}

// Specials: the capped, tough tier. Everything else is swarm.
auto isSpecialEnemy(int kindIndex) -> bool
{
    const auto& kind = enemyKinds.at(static_cast<size_t>(kindIndex));
    if (kindIndex == enemyKindRockDebris)
    {
        return false;
    }
    return isDasher(kind) || kind.pattern == EnemyPattern::Turret || kind.pattern == EnemyPattern::Spawner ||
           kind.pattern == EnemyPattern::Stationary || kind.fuseRadius > 0;
}

auto activeSpecialCount(const GameplayState& run) -> int
{
    return static_cast<int>(std::ranges::count_if(run.enemies, [](const Enemy& enemy)
                                                  { return enemy.active && isSpecialEnemy(enemy.kind); }));
}

auto specialCap(int32_t wave) -> int
{
    return std::min(specialCapMax, specialCapBase + (wave - 1) / specialCapWavesPerStep);
}

auto activeRangedEnemyCount(const GameplayState& run) -> int
{
    int count = 0;
    for (const auto& enemy : run.enemies)
    {
        if (enemy.active && enemyKinds.at(static_cast<size_t>(enemy.kind)).pattern == EnemyPattern::Turret)
        {
            count++;
        }
    }
    return count;
}

// The far end of a Hacker's ray: through its aim point and a little beyond.
auto hackRayEnd(const Enemy& enemy) -> Vector2
{
    const Vector2 toAim = Vector2Subtract(enemy.hackAim, enemy.position);
    const float len = Vector2Length(toAim);
    if (len < 1.0F)
    {
        return Vector2Add(enemy.position, Vector2{.x = 1.0F, .y = 0});
    }
    return Vector2Add(enemy.position, Vector2Scale(toAim, (len + hackRayOvershoot) / len));
}

// Hacker: glides to a spot far from the ship and reaches a ray out to it. The ray's aim point
// trails the ship slower than the ship flies, so moving shakes it off and sitting still does not.
// hackExposureTime inside the ray switches one weapon off for hackDuration.
static void updateHacker(Game& game, Enemy& enemy, float deltaTime)
{
    const Vector2 ship = game.run.player.position;

    const Vector2 toSpot = Vector2Subtract(enemy.repositionTarget, enemy.position);
    const float spotDist = Vector2Length(toSpot);
    const float spotFromShip = Vector2Distance(enemy.repositionTarget, ship);
    if (spotDist < 8.0F || spotFromShip < 480.0F || spotFromShip > 820.0F)
    {
        const float a = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
        const auto d = static_cast<float>(GetRandomValue(560, 740));
        enemy.repositionTarget = Vector2Add(ship, Vector2{.x = std::cos(a) * d, .y = std::sin(a) * d});
    }
    else
    {
        enemy.position = Vector2Add(
            enemy.position,
            Vector2Scale(toSpot, std::min(1.0F, sniperRepositionSpeed * deltaTime * frameScale / spotDist)));
    }

    const bool anyWeaponOn = std::any_of(game.run.weapons.begin(), game.run.weapons.end(),
                                         [](const auto& w) { return !w.disabled; });
    if (game.run.weaponDowngrade.has_value() || !anyWeaponOn ||
        Vector2Distance(enemy.position, ship) > hackRange)
    {
        enemy.hackRayOn = false;
        enemy.hackExposure = 0;
        return;
    }
    if (!enemy.hackRayOn)
    {
        enemy.hackRayOn = true;
        enemy.hackAim = enemy.position; // the ray reaches out from the Hacker: that is its tell
    }

    const Vector2 toShip = Vector2Subtract(ship, enemy.hackAim);
    const float aimDist = Vector2Length(toShip);
    if (aimDist > 0)
    {
        const float speed = hackAimSpeed * (aimDist > 250.0F ? 2.5F : 1.0F); // catch up, then trail
        enemy.hackAim =
            Vector2Add(enemy.hackAim, Vector2Scale(toShip, std::min(1.0F, speed * deltaTime / aimDist)));
    }

    const Vector2 rayEnd = hackRayEnd(enemy);
    const Vector2 ray = Vector2Subtract(rayEnd, enemy.position);
    const float along = std::clamp(
        Vector2DotProduct(Vector2Subtract(ship, enemy.position), ray) / Vector2LengthSqr(ray), 0.0F, 1.0F);
    const bool exposed =
        Vector2Distance(ship, Vector2Add(enemy.position, Vector2Scale(ray, along))) <= hackRayHalfWidth;
    enemy.hackExposure =
        std::max(0.0F, enemy.hackExposure + (exposed ? deltaTime : -hackExposureDecay * deltaTime));
    if (enemy.hackExposure < hackExposureTime)
    {
        return;
    }

    std::vector<Weapon*> live;
    for (auto& w : game.run.weapons)
    {
        if (!w.disabled)
        {
            live.push_back(&w);
        }
    }
    Weapon& weapon = *live.at(static_cast<size_t>(GetRandomValue(0, static_cast<int32_t>(live.size()) - 1)));
    weapon.disabled = true;
    game.run.weaponDowngrade = WeaponDowngrade{.type = weapon.type, .timer = hackDuration};
    game.run.achievementToast = std::string(effectiveWeaponName(weapon)) + " hacked!";
    game.run.achievementToastTimer = 3.0F;
    triggerShake(game, 6, 0.25F);
    playSFX(game, game.resources.sounds.debuff);
    enemy.hackRayOn = false;
    enemy.hackExposure = 0;
}

void spawnEnemy(Game& game)
{

    constexpr int biomeExclusiveWeight = 4;
    const Biome biome = currentBiome(game.run.waveNumber);
    const bool rangedSlotAvailable = activeRangedEnemyCount(game.run) < maxActiveRangedEnemies;
    const bool dasherSlotAvailable =
        game.run.dasherSpawnCooldown <= 0 && activeDasherCount(game.run) < maxActiveDashers;
    const bool specialSlotAvailable =
        game.run.specialSpawnCooldown <= 0 && activeSpecialCount(game.run) < specialCap(game.run.waveNumber);

    std::vector<int> eligible;
    eligible.reserve(enemyKinds.size() * static_cast<size_t>(biomeExclusiveWeight));
    for (size_t i = 0; i < enemyKinds.size(); i++)
    {
        if ((enemyKinds.at(i).pattern == EnemyPattern::Turret && !rangedSlotAvailable) ||
            (isDasher(enemyKinds.at(i)) && !dasherSlotAvailable) || i == enemyKindRicochetStrafer ||
            (isSpecialEnemy(static_cast<int>(i)) && !specialSlotAvailable))
        {
            continue; // Ricochet Strafers come from updateRicochetRelay
        }
        const auto& candidate = enemyKinds.at(i);
        if (candidate.minWave > game.run.waveNumber)
        {
            continue;
        }
        if (!candidate.biomeExclusive)
        {
            eligible.push_back(static_cast<int>(i));
            continue;
        }
        if (candidate.biome == biome)
        {
            for (int w = 0; w < biomeExclusiveWeight; w++)
            {
                eligible.push_back(static_cast<int>(i));
            }
        }
        else if (biome == Biome::Punctum)
        {
            eligible.push_back(static_cast<int>(i));
        }
    }
    if (eligible.empty())
    {
        return;
    }

    const int kindIndex =
        eligible.at(static_cast<size_t>(GetRandomValue(0, static_cast<int>(eligible.size()) - 1)));
    if (isDasher(enemyKinds.at(static_cast<size_t>(kindIndex))))
    {
        game.run.dasherSpawnCooldown = dasherSpawnCooldown;
    }
    if (isSpecialEnemy(kindIndex))
    {
        game.run.specialSpawnCooldown = specialSpawnGap;
    }
    spawnEnemyAt(game, kindIndex, spawnRingPosition(game.run));
}

auto spawnRingPosition(const GameplayState& run) -> Vector2
{
    const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
    const auto dist = static_cast<float>(GetRandomValue(420, 520));
    return Vector2Add(run.player.position,
                      Vector2{.x = std::cos(angle) * dist, .y = std::sin(angle) * dist});
}

void spawnEnemyAt(Game& game, int kindIndex, Vector2 pos)
{
    if (static_cast<int>(game.run.enemies.size()) >= UpdateConstants::maxEnemies)
    {
        return;
    }

    if (kindIndex == enemyKindHacker &&
        std::any_of(game.run.enemies.begin(), game.run.enemies.end(),
                    [](const Enemy& e) { return e.active && e.kind == enemyKindHacker; }))
    {
        return; // one Hacker at a time, whoever asks
    }

    const auto& kind = enemyKinds.at(static_cast<size_t>(kindIndex));
    const bool elite = GetRandomValue(0, 999) < static_cast<int32_t>(eliteChance * 1000);

    auto health = static_cast<int32_t>(static_cast<float>(kind.health) * enemyHealthMult *
                                       enemyHealthScale(game));
    if (currentBiome(game.run.waveNumber) == Biome::Punctum)
    {
        health = static_cast<int32_t>(static_cast<float>(health) * punctumEnemyHealthMult);
    }
    health = static_cast<int32_t>(static_cast<float>(health) *
                                  (isSpecialEnemy(kindIndex) ? specialHealthMult : swarmHealthMult));
    if (elite)
    {
        health *= 2;
    }

    game.run.enemies.push_back(Enemy{.kind = kindIndex,
                                     .position = pos,
                                     .velocity = Vector2{},
                                     .health = health,
                                     .active = true,
                                     .stateTimer = kind.fireInterval + kind.spawnInterval + 1,
                                     .charging = false,
                                     .telegraphing = false,
                                     .phased = false,
                                     .orbitAngle = 0,
                                     .orbitDist = 200,
                                     .orbitCenterCurrent = pos,
                                     .isElite = elite,
                                     .hitByDash = false,
                                     .hitFlashTimer = 0,
                                     .organicSeed =
                                         static_cast<float>(GetRandomValue(0, 6283)) / 1000.0F,
                                     .id = ++game.run.nextEnemyId});
}

auto organicVertexRadius(float baseRadius, int32_t vertexIndex, float seed) -> float
{
    const float t = static_cast<float>(GetTime()) * organicWobbleSpeed + seed;
    const float phase = static_cast<float>(vertexIndex) * 2.399F;
    return baseRadius * (1.0F + organicWobbleAmplitude * std::sin(t + phase));
}

auto enemyCollisionRadius(const Enemy& enemy) -> float
{
    const auto& kind = enemyKinds.at(static_cast<size_t>(enemy.kind));
    if (!isBloomShape(kind.shape))
    {
        return kind.radius;
    }
    const float baseRadius = kind.radius * enemy.organicRadiusMult;
    float sum = 0;
    for (int32_t i = 0; i < organicVertexCount; i++)
    {
        sum += organicVertexRadius(baseRadius, i, enemy.organicSeed);
    }
    return sum / static_cast<float>(organicVertexCount);
}

void updateOrganicMerges(GameplayState& run, float deltaTime)
{
    run.organicMergeTimer -= deltaTime;
    if (run.organicMergeTimer > 0)
    {
        return;
    }
    run.organicMergeTimer = organicMergeCheckInterval;

    std::vector<size_t> candidates;
    for (size_t i = 0; i < run.enemies.size(); i++)
    {
        const auto& e = run.enemies.at(i);
        if (e.active && !e.phased &&
            isBloomShape(enemyKinds.at(static_cast<size_t>(e.kind)).shape) &&
            e.mergeCount < organicMergeMaxCount)
        {
            candidates.push_back(i);
        }
    }
    if (candidates.size() < 2)
    {
        return;
    }

    const size_t pickIdx = candidates.at(
        static_cast<size_t>(GetRandomValue(0, static_cast<int32_t>(candidates.size()) - 1)));

    std::optional<size_t> partner;
    float bestDist = organicMergeRange;
    for (size_t j : candidates)
    {
        if (j == pickIdx)
        {
            continue;
        }
        const float dist = Vector2Distance(run.enemies.at(pickIdx).position,
                                           run.enemies.at(j).position);
        if (dist < bestDist)
        {
            bestDist = dist;
            partner = j;
        }
    }
    if (!partner.has_value() || GetRandomValue(0, 99) >= organicMergeChancePercent)
    {
        return;
    }

    Enemy& a = run.enemies.at(pickIdx);
    Enemy& b = run.enemies.at(*partner);
    Enemy& survivor = a.health >= b.health ? a : b;
    Enemy& absorbed = a.health >= b.health ? b : a;

    survivor.health += absorbed.health;
    survivor.mergeCount++;
    survivor.organicRadiusMult += organicMergeRadiusGrowth;
    absorbed.active = false;

    spawnKillExplosion(run, absorbed.position,
                       enemyKinds.at(static_cast<size_t>(absorbed.kind)).color, 10, 1.1F);
}

void applyElementDebuff(Enemy& enemy, ElementType element, float burnDps)
{
    switch (element)
    {
    case ElementType::Static:
        enemy.debuffStatic = true;
        break;
    case ElementType::Freeze:
        enemy.debuffFreeze = true;
        break;
    case ElementType::Burn:
        if (enemy.burnDps <= 0 && !enemyKinds.at(static_cast<size_t>(enemy.kind)).burnImmune)
        {
            enemy.burnDps = burnDps;
        }
        break;
    case ElementType::Count:
        break;
    }
}

void applyActiveElementalDebuffs(const Game& game, Enemy& enemy)
{
    const float burnDps = currentBurnDps(game.run);
    for (size_t e = 0; e < static_cast<size_t>(ElementType::Count); e++)
    {
        if (game.run.player.elementalBuffTimer.at(e) > 0)
        {
            applyElementDebuff(enemy, static_cast<ElementType>(e), burnDps);
        }
    }
}

void spawnOrganicHitSplash(GameplayState& run, Vector2 position, Color color)
{

    constexpr int32_t splashCount = 6;
    for (int32_t i = 0; i < splashCount; i++)
    {
        const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
        const float speed = static_cast<float>(GetRandomValue(15, 45)) / 10.0F;
        const float life = static_cast<float>(GetRandomValue(15, 30)) / 100.0F;
        run.deathParticles.push_back(
            Particle{.position = position,
                     .velocity = Vector2{.x = std::cos(angle) * speed, .y = std::sin(angle) * speed},
                     .radius = static_cast<float>(GetRandomValue(2, 4)),
                     .life = life,
                     .maxLife = life,
                     .color = color});
    }
}

void damageEnemy(Game& game, size_t index, int32_t amount)
{
    const auto kind = enemyKinds.at(static_cast<size_t>(game.run.enemies.at(index).kind));
    if (bossQteActive(game.run))
    {
        amount = static_cast<int32_t>(std::ceil(static_cast<float>(amount) * UpdateConstants::qteDamageMult));
    }
    const int32_t healthBefore = game.run.enemies.at(index).health;
    game.run.enemies.at(index).health -= amount;
    game.run.enemies.at(index).hitFlashTimer = UpdateConstants::hitFlashDuration;
    applyActiveElementalDebuffs(game, game.run.enemies.at(index));

    if (isBloomShape(kind.shape))
    {
        spawnOrganicHitSplash(game.run, game.run.enemies.at(index).position, kind.color);
    }

    spawnDamageNumber(game.run, game.run.enemies.at(index).position, std::min(amount, healthBefore));

    if (game.run.enemies.at(index).health > 0)
    {
        return;
    }

    game.run.enemies.at(index).active = false;
    tryComboRefund(game.run);
    recordEnemyKilled(game, game.run.enemies.at(index).kind);
    bloomRustPatch(game.run, game.run.enemies.at(index).position, false);

    if (game.run.enemies.at(index).kind == enemyKindHiveNode)
    {
        const Vector2 deathPos = game.run.enemies.at(index).position;
        for (int i = 0; i < hiveNodeDeathSpawnCount; i++)
        {
            const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            const Vector2 offset{.x = std::cos(angle) * 20, .y = std::sin(angle) * 20};
            spawnEnemyAt(game, enemyKindSporeSwarmling, Vector2Add(deathPos, offset));
        }
    }

    int32_t score = kind.score;
    if (game.run.enemies.at(index).isElite)
    {
        score *= 2;
        triggerHitPause(game, UpdateConstants::hitFlashDuration);
        spawnKillExplosion(game.run, game.run.enemies.at(index).position, kind.color, 14, 1.4F);
    }
    else
    {
        spawnKillExplosion(game.run, game.run.enemies.at(index).position, kind.color, 8, 1.0F);
    }
    game.run.score += score;
    gainNerve(game.run);
    if (ascensionCount(game.run, AscensionType::ChainReaction) > 0)
    {
        game.run.chainBlasts.push_back(Particle{.position = game.run.enemies.at(index).position,
                                                .life = chainBlastFuse,
                                                .maxLife = chainBlastFuse,
                                                .color = Palette::Accent});
    }

    spawnPickup(game.run, game.run.enemies.at(index).position, score, PickupType::XP);

    const Vector2 bonusPos =
        Vector2Add(game.run.enemies.at(index).position, Vector2{.x = 8, .y = 8});
    const int32_t roll = GetRandomValue(0, 999);
    if (roll < shieldDropChance)
    {
        spawnPickup(game.run, bonusPos, 0, PickupType::Shield);
    }
    else if (roll < shieldDropChance + lifeOrbDropChance)
    {
        spawnPickup(game.run, bonusPos, 0, PickupType::LifeOrb);
    }
    spawnRareBonusPickup(game.run, bonusPos);
    spawnRareDangerPickup(game.run, bonusPos);

    if (kind.splitsOnDeath)
    {
        for (int i = 0; i < kind.splitCount; i++)
        {
            const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            const Vector2 offset{.x = std::cos(angle) * 10, .y = std::sin(angle) * 10};
            spawnEnemyAt(game, kind.splitKind,
                         Vector2Add(game.run.enemies.at(index).position, offset));
        }
    }

    if (kind.explodesOnDeath &&
        Vector2Distance(game.run.player.position, game.run.enemies.at(index).position) <=
            kind.explodeRadius + game.run.player.radius)
    {
        damagePlayer(game, enemyDamage(game.run, kind.explodeDamage));
    }
}

// A lit fuse runs out: the blast hurts the player inside it; no score or loot.
void detonateFuseEnemy(Game& game, size_t index)
{
    Enemy& enemy = game.run.enemies.at(index);
    const auto& kind = enemyKinds.at(static_cast<size_t>(enemy.kind));
    if (Vector2Distance(game.run.player.position, enemy.position) <=
        kind.explodeRadius + game.run.player.radius)
    {
        damagePlayer(game, enemyDamage(game.run, kind.explodeDamage));
    }
    spawnKillExplosion(game.run, enemy.position, kind.color, 22, 1.4F);
    playSFX(game, game.resources.sounds.rockBreak);
    triggerShake(game, 4, 0.2F);
    enemy.active = false;
}

void killEnemyForBossAttack(Game& game, size_t index, bool alwaysLoot)
{
    if (alwaysLoot)
    {
        damageEnemy(game, index, 999);
    }
    else
    {
        game.run.enemies.at(index).active = false;
    }
}

// --- Sniper shot QTE (cutscene) ---------------------------------------------
//
// A Sniper lining up its shot starts a short QTE: one prompt against the line.
// Answered, the ship slips the line, turns on the Sniper, charges and shoots it dead.
// Wrong or late, the line goes live after a short beat, still dodgeable.
// --------------------------------------------------------------------------

void sniperQteBegin(Game& game, int32_t enemyId, Vector2 aim)
{
    bossQteBegin(game.run, -1, QteKind::Rush); // not a Boss QTE: sets no gap (see bossQteEnd)
    game.run.qteEnemyId = enemyId;
    game.run.qteThreatDir = aim;
    game.run.qtePrompt = qtePromptForThreat(game, aim, sniperQteParryChance);
    game.run.qteTimer = sniperQtePromptWindow;
    game.run.qteTimerMax = sniperQtePromptWindow;
    playSFX(game, game.resources.sounds.bossWindUp);
}

void updateSniperQte(Game& game, float deltaTime)
{
    auto& run = game.run;
    const auto sniper = std::ranges::find_if(run.enemies, [&](const Enemy& enemy)
                                             { return enemy.active && static_cast<int32_t>(enemy.id) == run.qteEnemyId; });
    if (sniper == run.enemies.end())
    {
        bossQteEnd(game.run);
        return;
    }
    if (run.qteFinisherPhase > 0)
    {
        if (qteUpdateFinisher(game, sniper->position, deltaTime))
        {
            spawnKillExplosion(game.run, sniper->position, enemyKinds.at(static_cast<size_t>(sniper->kind)).color, 30,
                               1.6F);
            playSFX(game, game.resources.sounds.explosion);
            damageEnemy(game, static_cast<size_t>(std::distance(run.enemies.begin(), sniper)), sniper->health);
            bossQteEnd(game.run);
        }
        return;
    }

    const int32_t answer = qteReadInput(game, run.qtePrompt);
    if (answer > 0)
    {
        qteStartAction(game, run.qtePrompt, run.qteThreatDir);
        // The shot never fires: its tell fades, and the counter-shot flashes back.
        for (auto& shot : run.sniperShots)
        {
            if (Vector2Equals(shot.from, run.sniperEventStart) != 0)
            {
                shot.timer = 0;
            }
        }
        run.sniperEventPhase = 0;
        run.sniperEventEnemyId = -1;
        run.sniperEventCooldown = sniperQteGap;
        sniper->sniperPhase = 0;
        sniper->sniperLineHitPlayer = false;
        sniper->stateTimer = std::max(enemyKinds.at(static_cast<size_t>(sniper->kind)).fireInterval, sniperQteGap);
        playSFX(game, game.resources.sounds.critical);
        run.qtePrompt = QtePrompt::None;
        run.qteTimerMax = 0;
        qteBeginFinisher(game);
    }
    else if (answer < 0 || run.qteTimer <= 0)
    {
        bossQteEnd(game.run);
        run.sniperEventTimer = std::min(run.sniperEventTimer, sniperQteFailTell);
    }
}

// --- Ricochet Strafers --------------------------------------------------------
//
// Strafers spawn one at a time on a ring round the player, up to ricochetStraferMax.
// With two or more live, a shooter fires a bullet at a catcher. The catcher goes round to
// the far side of the ship (the mirror of the shooter through the player, tracking the
// ship), so the bullet always crosses the player. It fires once the catcher is in
// place. On landing the catcher becomes the shooter and the next catcher is picked. The
// shooter's core glows red while it holds the bullet (drawn in drawEnemy).
// The bullet passes through enemies; hitting the player or losing its catcher ends the
// hop and the relay restarts after a beat.
// --------------------------------------------------------------------------------

auto ricochetFind(GameplayState& run, uint32_t id) -> Enemy*
{
    if (id == 0)
    {
        return nullptr;
    }
    for (auto& enemy : run.enemies)
    {
        if (enemy.active && enemy.id == id && enemy.kind == enemyKindRicochetStrafer)
        {
            return &enemy;
        }
    }
    return nullptr;
}

void ricochetGlide(Enemy& enemy, Vector2 target, float step)
{
    const Vector2 toTarget = Vector2Subtract(target, enemy.position);
    const float dist = Vector2Length(toTarget);
    if (dist <= step)
    {
        enemy.position = target;
    }
    else
    {
        enemy.position = Vector2Add(enemy.position, Vector2Scale(toTarget, step / dist));
    }
}

// The strafers' oval round the ship, just inside the screen edge, so all of them stay in view. `scale`
// > 1 puts the point outside it. Opposite angles are opposite points, so a line between them crosses the ship.
auto ricochetSpot(const Game& game, float angle, float scale = 1.0F) -> Vector2
{
    const float reach = scale * (1.0F - ricochetStraferWobble * (0.5F + 0.5F * std::sin(2.0F * angle)));
    const float halfW = static_cast<float>(game.resources.screenWidth) / 2 - ricochetStraferMargin;
    const float halfH = static_cast<float>(game.resources.screenHeight) / 2 - ricochetStraferMargin;
    return Vector2Add(game.run.player.position,
                      Vector2{.x = std::cos(angle) * halfW * reach, .y = std::sin(angle) * halfH * reach});
}

// How far round (radians, signed) `catcher` still has to go to stand opposite `shooter`.
auto ricochetOffOpposite(const Enemy& shooter, const Enemy& catcher) -> float
{
    return std::remainder(shooter.ringAngle + std::numbers::pi_v<float> - catcher.ringAngle, 2.0F * std::numbers::pi_v<float>);
}

void updateRicochetRelay(Game& game, float deltaTime)
{
    auto& run = game.run;
    const auto& kind = enemyKinds.at(enemyKindRicochetStrafer);
    std::vector<size_t> strafers;
    for (size_t i = 0; i < run.enemies.size(); i++)
    {
        if (run.enemies.at(i).active && run.enemies.at(i).kind == enemyKindRicochetStrafer)
        {
            strafers.push_back(i);
        }
    }

    if ((!game.sandbox || game.sandboxNaturalSpawnEnabled) && currentBiome(run.waveNumber) == kind.biome &&
        run.waveNumber >= kind.minWave &&
        std::ssize(strafers) < ricochetStraferMax(run.waveNumber))
    {
        run.ricochetSpawnTimer -= deltaTime;
        if (run.ricochetSpawnTimer <= 0)
        {
            run.ricochetSpawnTimer = ricochetStraferSpawnInterval;
            const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            spawnEnemyAt(game, enemyKindRicochetStrafer, ricochetSpot(game, angle, 1.6F)); // glides in from off screen
            return; // spawning may have moved the enemy list
        }
    }

    // Every strafer holds its spot on the oval round the ship and follows the ship as it moves. A
    // new one takes the spot nearest to where it spawned. The pair that is passing the bullet stops
    // drifting, and the catcher goes round the oval (never across the ship) to face the shooter.
    const Enemy* passing = run.ricochetCatcherId != 0 ? ricochetFind(run, run.ricochetShooterId) : nullptr;
    const float step = ricochetCatcherGlideSpeed * deltaTime;
    bool facing = false; // the catcher is right opposite the shooter
    for (const size_t i : strafers)
    {
        Enemy& enemy = run.enemies.at(i);
        if (!enemy.ringPlaced)
        {
            const Vector2 fromShip = Vector2Subtract(enemy.position, run.player.position);
            enemy.ringAngle = std::atan2(fromShip.y * static_cast<float>(game.resources.screenWidth),
                                         fromShip.x * static_cast<float>(game.resources.screenHeight));
            enemy.ringPlaced = true;
        }
        if (passing != nullptr && enemy.id == run.ricochetCatcherId)
        {
            const float off = ricochetOffOpposite(*passing, enemy);
            const float turn = ricochetCatcherTurn * deltaTime;
            facing = std::abs(off) <= turn;
            enemy.ringAngle += std::clamp(off, -turn, turn);
        }
        else if (&enemy != passing)
        {
            enemy.ringAngle += (enemy.id % 2 == 0 ? ricochetStraferSpin : -ricochetStraferSpin) * deltaTime;
        }
        ricochetGlide(enemy, ricochetSpot(game, enemy.ringAngle), step);
    }

    const auto aim = [&](BossProjectile& bullet, const Enemy& target)
    {
        bullet.relayTargetId = target.id;
        bullet.velocity =
            Vector2Scale(Vector2Normalize(Vector2Subtract(target.position, bullet.position)), ricochetRelaySpeed);
    };
    const auto endHop = [&](float beat)
    {
        run.ricochetFired = false;
        run.ricochetCatcherId = 0;
        run.ricochetRelayDelay = beat;
    };

    if (run.ricochetFired)
    {
        const auto relay = std::ranges::find_if(run.bossProjectiles, [](const BossProjectile& p)
                                                { return p.active && p.relayTargetId != 0; });
        const Enemy* target = relay == run.bossProjectiles.end() ? nullptr : ricochetFind(run, relay->relayTargetId);
        if (relay == run.bossProjectiles.end() || target == nullptr)
        {
            // Hit the player (or the catcher died): the hop is lost, relaunch after a beat.
            if (relay != run.bossProjectiles.end())
            {
                relay->active = false;
            }
            endHop(ricochetRelayRestart);
            return;
        }
        if (Vector2Distance(relay->position, target->position) <= kind.radius)
        {
            // Landed: the catcher now shoots, and the next catcher is picked.
            relay->active = false;
            run.ricochetShooterId = target->id;
            endHop(ricochetRelayHopBeat);
            return;
        }
        aim(*relay, *target);
        return;
    }

    if (strafers.size() < 2)
    {
        run.ricochetShooterId = 0;
        run.ricochetCatcherId = 0;
        return;
    }

    run.ricochetRelayDelay -= deltaTime;
    if (run.ricochetRelayDelay > 0)
    {
        return;
    }

    Enemy* shooter = ricochetFind(run, run.ricochetShooterId);
    if (shooter == nullptr)
    {
        shooter = &run.enemies.at(strafers.at(static_cast<size_t>(GetRandomValue(0, static_cast<int32_t>(strafers.size()) - 1))));
        run.ricochetShooterId = shooter->id;
        run.ricochetCatcherId = 0;
    }
    Enemy* catcher = ricochetFind(run, run.ricochetCatcherId);
    if (catcher == nullptr || catcher->id == shooter->id)
    {
        // One of the two nearest to the far side, so it is soon in place.
        std::vector<size_t> others;
        std::ranges::copy_if(strafers, std::back_inserter(others),
                             [&](size_t i) { return run.enemies.at(i).id != shooter->id; });
        std::ranges::sort(others, {}, [&](size_t i) { return std::abs(ricochetOffOpposite(*shooter, run.enemies.at(i))); });
        const int32_t last = std::min(1, static_cast<int32_t>(others.size()) - 1);
        run.ricochetCatcherId = run.enemies.at(others.at(static_cast<size_t>(GetRandomValue(0, last)))).id;
        return; // it sets off next frame
    }

    // Both strafers in place (they keep gliding to their spots as the ship moves): fire.
    const auto inPlace = [&](const Enemy& enemy)
    { return Vector2Distance(enemy.position, ricochetSpot(game, enemy.ringAngle)) <= ricochetCatcherFireTolerance; };
    if (!facing || !inPlace(*catcher) || !inPlace(*shooter))
    {
        return;
    }

    BossProjectile bullet{.position = shooter->position,
                          .velocity = Vector2{},
                          .radius = 7,
                          .homing = false,
                          .active = true,
                          .fromPlayer = false,
                          .damage = crossfireProjectileDamage,
                          .health = 1};
    aim(bullet, *catcher);
    bullet.position = Vector2Add(shooter->position, Vector2Scale(Vector2Normalize(bullet.velocity), kind.radius + 8.0F));
    run.bossProjectiles.push_back(bullet);
    run.ricochetFired = true;
    playSFX(game, game.resources.sounds.spreadBurst);
}

// Swarm chaser: steers toward the player at a limited turn rate along its own curve, pushed
// apart from close neighbours, at a speed that varies per enemy and surges a little.
// ponytail: O(n^2) separation over at most maxEnemies; a spatial grid if the cap ever grows.
void steerSwarmEnemy(GameplayState& run, size_t index, float baseSpeed, float deltaTime)
{
    Enemy& enemy = run.enemies.at(index);
    const Vector2 toPlayer = Vector2Subtract(run.player.position, enemy.position);
    const float dist = Vector2Length(toPlayer);
    if (dist < 0.01F)
    {
        return;
    }
    const float side = std::fmod(enemy.organicSeed, 2.0F) < 1.0F ? 1.0F : -1.0F;
    const float curve = side * swarmCurveDeg * DEG2RAD * std::clamp(dist / swarmCurveFadeDist, 0.0F, 1.0F);
    Vector2 desired = Vector2Rotate(Vector2Scale(toPlayer, 1.0F / dist), curve);

    const float myRadius = enemyCollisionRadius(enemy);
    Vector2 push{};
    for (size_t j = 0; j < run.enemies.size(); j++)
    {
        const Enemy& other = run.enemies.at(j);
        if (j == index || !other.active)
        {
            continue;
        }
        const Vector2 away = Vector2Subtract(enemy.position, other.position);
        const float gap = Vector2Length(away) - myRadius - enemyCollisionRadius(other);
        if (gap < swarmSeparationDist && Vector2LengthSqr(away) > 0.01F)
        {
            push = Vector2Add(push, Vector2Scale(Vector2Normalize(away), 1.0F - std::max(0.0F, gap) / swarmSeparationDist));
        }
    }
    desired = Vector2Normalize(Vector2Add(desired, Vector2Scale(push, swarmSeparationWeight)));

    // Turn the heading toward the desired direction, no faster than the turn rate.
    Vector2 heading = Vector2LengthSqr(enemy.velocity) > 0.0001F ? Vector2Normalize(enemy.velocity) : desired;
    const float turn = std::atan2(heading.x * desired.y - heading.y * desired.x, Vector2DotProduct(heading, desired));
    const float maxTurn = swarmTurnRate * deltaTime;
    heading = Vector2Rotate(heading, std::clamp(turn, -maxTurn, maxTurn));

    const float variance = 0.85F + 0.3F * std::fmod(enemy.organicSeed * 7.13F, 1.0F);
    const float surge = 1.0F + 0.15F * std::sin(static_cast<float>(GetTime()) * 2.0F + enemy.organicSeed * 3.0F);
    enemy.velocity = Vector2Scale(heading, baseSpeed * variance * surge);
    enemy.position = Vector2Add(enemy.position, Vector2Scale(enemy.velocity, deltaTime * frameScale));
}

// Turret (not the Sniper): rests a random 2.5-4.5 s, flashes a 0.4 s tell, then fires a burst of
// either a turning four-armed spiral or gapped rings, so the safe lanes keep moving. Its shots fly
// through other enemies. While bursting `charging` is set.
void fireTurretShot(GameplayState& run, Vector2 from, float angle)
{
    const Vector2 dir{.x = std::cos(angle), .y = std::sin(angle)};
    BossProjectile shot{.life = 5.0F,
                        .position = Vector2Add(from, Vector2Scale(dir, 18.0F)),
                        .velocity = Vector2Scale(dir, turretPatternShotSpeed),
                        .radius = 6,
                        .homing = false,
                        .active = true,
                        .fromPlayer = false,
                        .damage = 1,
                        .health = 1};
    shot.passesEnemies = true;
    run.bossProjectiles.push_back(shot);
}

void updateTurretPattern(Game& game, Enemy& enemy, float deltaTime)
{
    enemy.stateTimer -= deltaTime;
    if (!enemy.telegraphing && !enemy.charging)
    {
        if (enemy.stateTimer <= 0 && Vector2Distance(enemy.position, game.run.player.position) < turretFireRange)
        {
            enemy.telegraphing = true;
            enemy.stateTimer = turretPatternTell;
            enemy.patternKind = GetRandomValue(0, 1);
            enemy.patternAngle = std::atan2(game.run.player.position.y - enemy.position.y,
                                            game.run.player.position.x - enemy.position.x);
        }
        return;
    }
    if (enemy.telegraphing)
    {
        if (enemy.stateTimer <= 0)
        {
            enemy.telegraphing = false;
            enemy.charging = true;
            enemy.stateTimer = turretBurstDuration;
            enemy.patternTimer = 0;
            playSFX(game, game.resources.sounds.spreadBurst);
        }
        return;
    }
    enemy.patternTimer -= deltaTime;
    if (enemy.patternTimer <= 0)
    {
        constexpr float tau = 2.0F * std::numbers::pi_v<float>;
        if (enemy.patternKind == 0)
        {
            enemy.patternTimer = turretSpiralInterval;
            enemy.patternAngle += turretSpiralStepDeg * DEG2RAD * (enemy.id % 2 == 0 ? 1.0F : -1.0F);
            for (int32_t arm = 0; arm < turretSpiralArms; arm++)
            {
                fireTurretShot(game.run, enemy.position, enemy.patternAngle + static_cast<float>(arm) * tau / turretSpiralArms);
            }
        }
        else
        {
            // A ring with a two-shot gap that turns a little each ring.
            enemy.patternTimer = turretRingInterval;
            enemy.patternAngle += 20.0F * DEG2RAD;
            spawnBlastRing(game.run, enemy.position, 90.0F);
            for (int32_t shot = 2; shot < turretRingCount; shot++)
            {
                fireTurretShot(game.run, enemy.position, enemy.patternAngle + static_cast<float>(shot) * tau / turretRingCount);
            }
        }
    }
    if (enemy.stateTimer <= 0)
    {
        enemy.charging = false;
        enemy.stateTimer = static_cast<float>(GetRandomValue(turretPatternRestMin, turretPatternRestMax)) / 10.0F;
    }
}

// Bomber: chases; in range it flashes a 0.35 s dive line, then dives straight through where the
// player stood and well past, dropping bombs that blow a beat later, then comes round again.
void updateBomberDive(GameplayState& run, Enemy& enemy, const EnemyKind& kind, float speedMod, float deltaTime)
{
    const Vector2 toPlayer = Vector2Subtract(run.player.position, enemy.position);
    if (enemy.charging)
    {
        const Vector2 step = Vector2Scale(enemy.velocity, deltaTime * frameScale);
        enemy.position = Vector2Add(enemy.position, step);
        enemy.stateTimer -= Vector2Length(step);
        enemy.dropDist += Vector2Length(step);
        if (enemy.dropDist >= bomberDropSpacing)
        {
            enemy.dropDist = 0;
            run.enemyBombs.push_back(
                Particle{.position = enemy.position, .life = bomberBombFuse, .maxLife = bomberBombFuse, .color = Palette::Accent});
        }
        if (enemy.stateTimer <= 0)
        {
            enemy.charging = false;
            enemy.stateTimer = static_cast<float>(GetRandomValue(10, 25)) / 10.0F;
        }
        return;
    }
    enemy.stateTimer -= deltaTime;
    if (enemy.telegraphing)
    {
        enemy.velocity = Vector2Scale(Vector2Normalize(toPlayer), kind.speed * speedMod * bomberDiveSpeedMult);
        if (enemy.stateTimer <= 0)
        {
            enemy.telegraphing = false;
            enemy.charging = true;
            enemy.dropDist = 0;
            enemy.stateTimer = Vector2Length(toPlayer) + bomberDiveOvershoot;
        }
        return;
    }
    if (Vector2Length(toPlayer) > 0)
    {
        enemy.position =
            Vector2Add(enemy.position, Vector2Scale(Vector2Normalize(toPlayer), kind.speed * speedMod * deltaTime * frameScale));
    }
    if (enemy.stateTimer <= 0 && Vector2Length(toPlayer) < bomberDiveTriggerDist)
    {
        enemy.telegraphing = true;
        enemy.stateTimer = bomberDiveTell;
    }
}

void updateEnemyBombs(Game& game, float deltaTime)
{
    for (auto& bomb : game.run.enemyBombs)
    {
        bomb.life -= deltaTime;
        if (bomb.life > 0)
        {
            continue;
        }
        if (game.run.player.health > 0 &&
            Vector2Distance(bomb.position, game.run.player.position) <= bomberBombRadius + game.run.player.radius)
        {
            damagePlayer(game, enemyDamage(game.run, bomberBombDamage));
        }
        spawnKillExplosion(game.run, bomb.position, Palette::Accent, 10, 0.9F);
    }
    std::erase_if(game.run.enemyBombs, [](const Particle& p) { return p.life <= 0; });
}

void updateEnemies(Game& game, float deltaTime)
{
    game.run.dasherSpawnCooldown = std::max(0.0F, game.run.dasherSpawnCooldown - deltaTime);
    game.run.specialSpawnCooldown = std::max(0.0F, game.run.specialSpawnCooldown - deltaTime);
    updateEnemyBombs(game, deltaTime);
    game.run.sniperEventCooldown = std::max(0.0F, game.run.sniperEventCooldown - deltaTime);
    if (game.run.sniperEventPhase != 0 &&
        std::ranges::none_of(game.run.enemies, [&](const Enemy& enemy)
                             { return enemy.active && enemy.id == static_cast<uint32_t>(game.run.sniperEventEnemyId); }))
    {
        game.run.sniperEventPhase = 0;
        game.run.sniperEventEnemyId = -1;
    }
    game.run.enemies.reserve(static_cast<size_t>(UpdateConstants::maxEnemies));

    for (size_t i = 0; i < game.run.enemies.size(); i++)
    {
        auto& enemy = game.run.enemies.at(i);
        if (!enemy.active)
        {
            continue;
        }

        const auto& kind = enemyKinds.at(static_cast<size_t>(enemy.kind));
        float speedMod = enemy.isElite ? 1.2F : 1.0F;

        if (enemy.hitFlashTimer > 0)
        {
            enemy.hitFlashTimer -= deltaTime;
        }

        if (enemy.burnDps > 0)
        {
            enemy.burnDamageAccum += enemy.burnDps * deltaTime;
            if (enemy.burnDamageAccum >= 1.0F)
            {
                const auto tick = static_cast<int32_t>(enemy.burnDamageAccum);
                damageEnemy(game, i, tick);
                recordDamage(game.run, DamageSource::Elemental, tick);
                enemy.burnDamageAccum -= static_cast<float>(tick);
            }
            if (!enemy.active)
            {
                continue;
            }
        }

        for (const auto& hazard : game.run.eliteHazards)
        {
            if (hazard.active && hazard.role == EliteHazardRole::Warlord)
            {
                speedMod *= warlordSpeedBuff;
                break;
            }
        }
        if (game.run.player.frenzyTimer > 0)
        {
            speedMod *= warlordSpeedBuff;
        }
        speedMod *= 1.0F + bountyEnemySpeed * ascension(game.run, AscensionType::Bounty);

        if (enemy.debuffFreeze)
        {
            speedMod *= freezeSlowMult;
        }

        if (enemy.debuffStatic)
        {

        }
        else
        {
            switch (kind.pattern)
            {
            case EnemyPattern::Chase:
            {
                if (enemy.kind == enemyKindBomber)
                {
                    updateBomberDive(game.run, enemy, kind, speedMod, deltaTime);
                    break;
                }
                if (kind.fuseRadius > 0 && enemy.telegraphing)
                {
                    break; // fuse lit: it stops and waits to blow
                }
                // Roll charge: stateTimer counts down the chase gap, then the tell, then (while
                // charging) the distance left to roll.
                if (kind.rollCharge)
                {
                    if (enemy.charging)
                    {
                        const Vector2 step = Vector2Scale(enemy.velocity, deltaTime * frameScale);
                        enemy.position = Vector2Add(enemy.position, step);
                        enemy.stateTimer -= Vector2Length(step);
                        if (enemy.stateTimer <= 0)
                        {
                            enemy.charging = false;
                            enemy.stateTimer = rockhideRollInterval;
                        }
                        break;
                    }
                    enemy.stateTimer -= deltaTime;
                    if (enemy.telegraphing)
                    {
                        // Like the Charger: the aim tracks the player, then it rolls through them.
                        const Vector2 toPlayer = Vector2Subtract(game.run.player.position, enemy.position);
                        enemy.velocity = Vector2Scale(Vector2Normalize(toPlayer),
                                                      kind.speed * speedMod * rockhideRollSpeedMult);
                        if (enemy.stateTimer <= 0)
                        {
                            enemy.telegraphing = false;
                            enemy.charging = true;
                            enemy.stateTimer = Vector2Length(toPlayer) + UpdateConstants::enemyChargeOvershoot;
                        }
                        break;
                    }
                    if (enemy.stateTimer <= 0)
                    {
                        enemy.telegraphing = true;
                        enemy.stateTimer = rockhideRollTell;
                        enemy.velocity = Vector2Scale(
                            Vector2Normalize(Vector2Subtract(game.run.player.position, enemy.position)),
                            kind.speed * speedMod * rockhideRollSpeedMult);
                        break;
                    }
                }
                steerSwarmEnemy(game.run, i, kind.speed * speedMod, deltaTime);
                break;
            }
            case EnemyPattern::Zigzag:
            {
                Vector2 dir = Vector2Subtract(game.run.player.position, enemy.position);
                if (Vector2Length(dir) > 0)
                {
                    dir = Vector2Normalize(dir);
                    const Vector2 perp{.x = -dir.y, .y = dir.x};
                    // Triangle wave: hard, wide cuts side to side.
                    const float wobble =
                        std::asin(std::sin(static_cast<float>(GetTime()) * 4.0F + static_cast<float>(i))) *
                        (2.0F / std::numbers::pi_v<float>) * 4.5F;
                    const Vector2 move = Vector2Add(Vector2Scale(dir, kind.speed * speedMod),
                                                    Vector2Scale(perp, wobble));
                    enemy.position =
                        Vector2Add(enemy.position, Vector2Scale(move, deltaTime * frameScale));
                }
                break;
            }
            case EnemyPattern::Charge:
            {
                // Creep in, aim at the player like a sniper (the line tracks them), lock, then
                // charge through where they stood. While charging stateTimer is distance left.
                const Vector2 toPlayer = Vector2Subtract(game.run.player.position, enemy.position);
                const float chargeSpeed =
                    kind.speed * speedMod * UpdateConstants::enemyChargeDashSpeedMult;
                if (enemy.charging)
                {
                    const Vector2 step = Vector2Scale(enemy.velocity, deltaTime * frameScale);
                    enemy.position = Vector2Add(enemy.position, step);
                    enemy.stateTimer -= Vector2Length(step);
                    if (enemy.stateTimer <= 0)
                    {
                        enemy.charging = false;
                        enemy.velocity = Vector2{};
                        if (enemy.chainLeft > 0)
                        {
                            // Straight into the next lunge, after only a short tell.
                            enemy.chainLeft--;
                            enemy.telegraphing = true;
                            enemy.stateTimer = dasherChainTell;
                        }
                        else
                        {
                            enemy.stateTimer = static_cast<float>(GetRandomValue(12, 30)) / 10.0F;
                        }
                    }
                    break;
                }
                enemy.stateTimer -= deltaTime;
                if (enemy.telegraphing)
                {
                    enemy.velocity = Vector2Scale(Vector2Normalize(toPlayer), chargeSpeed);
                    if (enemy.stateTimer <= 0)
                    {
                        enemy.telegraphing = false;
                        enemy.charging = true;
                        enemy.stateTimer = Vector2Length(toPlayer) + UpdateConstants::enemyChargeOvershoot;
                        spawnKillExplosion(game.run, enemy.position, kind.color, 8, 0.6F);
                    }
                    break;
                }
                if (Vector2Length(toPlayer) > 0)
                {
                    // Circle at mid range: close in or back off to dasherCircleDist while sliding round.
                    const Vector2 dir = Vector2Normalize(toPlayer);
                    const Vector2 around{.x = -dir.y, .y = dir.x};
                    const float radial = std::clamp((Vector2Length(toPlayer) - dasherCircleDist) / 120.0F, -1.0F, 1.0F);
                    const float spin = enemy.id % 2 == 0 ? 1.2F : -1.2F;
                    const Vector2 move = Vector2Add(Vector2Scale(dir, radial), Vector2Scale(around, spin));
                    enemy.position = Vector2Add(enemy.position, Vector2Scale(Vector2Normalize(move),
                                                                             kind.speed * speedMod * deltaTime * frameScale));
                }
                if (enemy.stateTimer <= 0)
                {
                    enemy.telegraphing = true;
                    enemy.stateTimer = chargeTelegraphDuration;
                    enemy.velocity = Vector2Scale(Vector2Normalize(toPlayer), chargeSpeed);
                    enemy.chainLeft = GetRandomValue(1, 2); // 2 or 3 lunges in all
                }
                break;
            }
            case EnemyPattern::Orbit:
            {
                enemy.orbitAngle += 1.5F * speedMod * deltaTime;

                if (enemy.orbitDist > kind.radius + 6)
                {
                    enemy.orbitDist -= 9 * speedMod * deltaTime;
                }

                Vector2 orbitCenter = game.run.player.position;
                if (kind.orbitsNearestAsteroid)
                {
                    Vector2 nearestAsteroid = enemy.orbitCenterCurrent;
                    float bestDist = -1;
                    for (const auto& asteroid : game.run.asteroids)
                    {
                        if (!asteroid.active)
                        {
                            continue;
                        }
                        const float dist =
                            Vector2Distance(enemy.orbitCenterCurrent, asteroid.position);
                        if (bestDist < 0 || dist < bestDist)
                        {
                            bestDist = dist;
                            nearestAsteroid = asteroid.position;
                        }
                    }

                    const Vector2 toTarget =
                        Vector2Subtract(nearestAsteroid, enemy.orbitCenterCurrent);
                    const float retargetDist = Vector2Length(toTarget);
                    if (retargetDist > 1.0F)
                    {
                        const float step =
                            std::min(retargetDist, orbitAsteroidRetargetSpeed * deltaTime);
                        enemy.orbitCenterCurrent = Vector2Add(
                            enemy.orbitCenterCurrent,
                            Vector2Scale(toTarget, step / retargetDist));
                    }
                    else
                    {
                        enemy.orbitCenterCurrent = nearestAsteroid;
                    }
                    orbitCenter = enemy.orbitCenterCurrent;
                }

                enemy.position = Vector2Add(
                    orbitCenter, Vector2{.x = std::cos(enemy.orbitAngle) * enemy.orbitDist,
                                         .y = std::sin(enemy.orbitAngle) * enemy.orbitDist});
                break;
            }
            case EnemyPattern::Turret:
            {
                if (enemy.kind == enemyKindHacker)
                {
                    updateHacker(game, enemy, deltaTime);
                    break;
                }
                if (enemy.kind != enemyKindSniper)
                {
                    updateTurretPattern(game, enemy, deltaTime);
                    break;
                }
                // The Sniper fires the shot QTE (see sniperQteBegin); between shots it glides to a
                // new spot so it never sits still.
                if (game.run.sniperEventEnemyId != static_cast<int32_t>(enemy.id))
                {
                    const Vector2 toSpot = Vector2Subtract(enemy.repositionTarget, enemy.position);
                    const float spotDist = Vector2Length(toSpot);
                    const float fromPlayer = Vector2Distance(enemy.repositionTarget, game.run.player.position);
                    if (spotDist < 8.0F || fromPlayer < 380.0F || fromPlayer > 700.0F)
                    {
                        const float a = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
                        const auto d = static_cast<float>(GetRandomValue(450, 600));
                        enemy.repositionTarget =
                            Vector2Add(game.run.player.position, Vector2{.x = std::cos(a) * d, .y = std::sin(a) * d});
                    }
                    else
                    {
                        enemy.position = Vector2Add(
                            enemy.position,
                            Vector2Scale(toSpot, std::min(1.0F, sniperRepositionSpeed * deltaTime * frameScale / spotDist)));
                    }
                    enemy.stateTimer -= deltaTime;
                    if (enemy.stateTimer <= 0 && game.run.sniperEventPhase == 0 &&
                        game.run.sniperEventCooldown <= 0 && qteSlotFree(game.run) &&
                        Vector2Distance(enemy.position, game.run.player.position) < turretFireRange)
                    {
                        const Vector2 predictedPlayer =
                            Vector2Add(game.run.player.position,
                                       Vector2Scale(game.run.player.velocity, 12.0F));
                        const Vector2 aim =
                            Vector2Normalize(Vector2Subtract(predictedPlayer, enemy.position));
                        game.run.sniperEventStart = enemy.position;
                        game.run.sniperEventEnd =
                            Vector2Add(enemy.position, Vector2Scale(aim, sniperLineLength));
                        game.run.sniperEventPlayerStart = game.run.player.position;
                        game.run.sniperEventEnemyId = static_cast<int32_t>(enemy.id);
                        game.run.sniperEventPhase = 1;
                        game.run.sniperEventTimer = sniperDodgeTellDuration;
                        game.run.sniperEventStart = enemy.position;
                        game.run.sniperEventEnd = Vector2Add(
                            enemy.position, Vector2Scale(aim, sniperLineLength));
                        game.run.sniperShots.push_back(ChainLightningBolt{
                            .from = game.run.sniperEventStart,
                            .to = game.run.sniperEventEnd,
                            .timer = sniperDodgeTellDuration + sniperLiveLineDuration});
                        enemy.sniperLineHitPlayer = false;
                        enemy.sniperPhase = 1;
                        sniperQteBegin(game, static_cast<int32_t>(enemy.id), aim);
                    }
                    break;
                }

                game.run.sniperEventTimer -= deltaTime;
                enemy.sniperPhase = game.run.sniperEventPhase;
                if (game.run.sniperEventPhase == 1 && game.run.sniperEventTimer <= 0)
                {
                    game.run.sniperEventPhase = 2;
                    game.run.sniperEventTimer = sniperLiveLineDuration;
                    enemy.sniperPhase = 2;
                    if (!enemy.sniperLineHitPlayer && game.run.player.health > 0 &&
                        CheckCollisionCircleLine(game.run.player.position,
                                                 game.run.player.radius + sniperLineWidth / 2,
                                                 game.run.sniperEventStart,
                                                 game.run.sniperEventEnd))
                    {
                        enemy.sniperLineHitPlayer = true;
                        damagePlayer(game, enemyDamage(game.run, sniperLineDamage));
                    }
                }
                else if (game.run.sniperEventPhase == 2 && !enemy.sniperLineHitPlayer &&
                         game.run.player.health > 0 && game.run.player.immunityTimer <= 0 &&
                         CheckCollisionCircleLine(game.run.player.position,
                                                  game.run.player.radius + sniperLineWidth / 2,
                                                  game.run.sniperEventStart,
                                                  game.run.sniperEventEnd))
                {
                    enemy.sniperLineHitPlayer = true;
                    damagePlayer(game, enemyDamage(game.run, sniperLineDamage));
                }
                else if (game.run.sniperEventPhase == 2 && game.run.sniperEventTimer <= 0)
                {
                    game.run.sniperEventPhase = 0;
                    game.run.sniperEventEnemyId = -1;
                    game.run.sniperEventCooldown = std::max(kind.fireInterval, sniperQteGap);
                    enemy.sniperPhase = 0;
                    enemy.sniperLineHitPlayer = false;
                    enemy.stateTimer = kind.fireInterval;
                }
                break;
            }
            case EnemyPattern::Spawner:
                enemy.stateTimer -= deltaTime;
                if (enemy.stateTimer <= 0)
                {
                    enemy.stateTimer = kind.spawnInterval / speedMod;

                    const bool spawnFromPod = kind.biomeExclusive && kind.biome == Biome::Rustbloom;
                    const Vector2 spawnOrigin =
                        spawnFromPod ? rustbloomNearestPodCenter(enemy.position) : enemy.position;
                    for (int s = 0; s < kind.spawnCount; s++)
                    {
                        const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
                        const Vector2 offset{.x = std::cos(angle) * 30, .y = std::sin(angle) * 30};
                        spawnEnemyAt(game, kind.spawnKind, Vector2Add(spawnOrigin, offset));
                    }
                }
                break;
            case EnemyPattern::Stationary:
                if (kind.pulseInsteadOfSpawn)
                {
                    enemy.stateTimer -= deltaTime;
                    if (enemy.stateTimer <= 0)
                    {
                        enemy.stateTimer = kind.spawnInterval / speedMod;
                        if (Vector2Distance(enemy.position, game.run.player.position) <=
                            kind.pulseRadius)
                        {
                            damagePlayer(game, enemyDamage(game.run, kind.pulseDamage));
                        }
                    }
                }
                break;
            }
        }

        if (kind.pattern != EnemyPattern::Stationary)
        {
            applyWormholeTransit(game.run, enemy.position, enemy.velocity, kind.radius);
        }

        if (kind.fuseRadius > 0 && enemy.kind != enemyKindBomber) // the Bomber dives instead
        {
            if (!enemy.telegraphing)
            {
                if (Vector2Distance(enemy.position, game.run.player.position) < kind.fuseRadius)
                {
                    enemy.telegraphing = true;
                    enemy.stateTimer = kind.fuseTime;
                    playSFX(game, game.resources.sounds.bossWindUp);
                }
            }
            else
            {
                enemy.stateTimer -= deltaTime;
                if (enemy.stateTimer <= 0)
                {
                    detonateFuseEnemy(game, i);
                    continue;
                }
            }
        }

        if (kind.phaseCycle)
        {
            enemy.stateTimer -= deltaTime;
            if (enemy.stateTimer <= 0)
            {
                enemy.phased = !enemy.phased;
                enemy.stateTimer = 1.5F;
            }
        }

        if (enemy.kind == enemyKindMeteorChunk)
        {

            if (isOutsideCameraView(game, enemy.position, cameraDespawnMargin))
            {
                enemy.position = spawnRingPosition(game.run);
                enemy.fadeAlpha = 0;
            }
            enemy.fadeAlpha = std::min(1.0F, enemy.fadeAlpha + deltaTime / ghostFadeDuration);
        }
        else if (Vector2Distance(enemy.position, game.run.player.position) > entityDespawnRadius)
        {
            enemy.active = false;
            continue;
        }

        if (enemy.phased)
        {
            continue;
        }

        const bool collides =
            game.run.player.health > 0 && enemy.fadeAlpha >= 1.0F &&
            CheckCollisionCircles(game.run.player.position, game.run.player.radius, enemy.position,
                                  kind.radius);

        if (collides && game.run.player.dashing && !enemy.hitByDash)
        {
            enemy.hitByDash = true;

            if (game.run.player.shieldActive)
            {
                damageEnemy(game, i, 999);
                recordDamage(game.run, DamageSource::Dash, 999);
            }
            else
            {
                const auto dmg =
                    static_cast<int32_t>(static_cast<float>(dashDamage) * currentShip(game).damageMult);
                damageEnemy(game, i, dmg);
                recordDamage(game.run, DamageSource::Dash, dmg);
                damagePlayer(game, enemyDamage(game.run, kind.contactDamage));
            }

            if (!enemy.active)
            {
                game.run.player.chargeRegenTimer =
                    std::max(0.0F, game.run.player.chargeRegenTimer - dashKillChargeRefund);
                recordDashKill(game, enemy.kind);
                recordDashOrNerveKill(game);
                if (game.run.player.shieldDashing)
                {
                    game.run.player.shieldDashKill = true;
                }
            }
            continue;
        }

        if (collides && !game.run.player.dashing && game.run.player.immunityTimer <= 0 &&
            !enemy.debuffStatic)
        {
            if (kind.isLeech)
            {
                game.run.player.slowTimer = 2.0F;
                game.run.player.immunityTimer = 1.0F;
                damageEnemy(game, i, 999);
            }
            else if (game.run.player.shieldActive)
            {
                game.run.player.shieldActive = false;
                game.run.player.shieldCooldownTimer = UpdateConstants::shieldCooldownDuration;
                damageEnemy(game, i, 999);

                if (!enemy.active)
                {
                    game.run.player.chargeRegenTimer =
                        std::max(0.0F, game.run.player.chargeRegenTimer - shieldKillChargeRefund);
                }
            }
            else
            {
                damagePlayer(game, enemyDamage(game.run, kind.contactDamage));
            }
        }
    }
}
