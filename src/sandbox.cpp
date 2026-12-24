#include "sandbox.hpp"

#include "achievements.hpp"
#include "entities/enemy.hpp"
#include "entities/item.hpp"
#include "entities/ship.hpp"
#include "menu.hpp"
#include "raylib.h"
#include "raymath.h"
#include "story.hpp"
#include "tutorial.hpp"
#include "update.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <iostream>
#include <string>
#include <utility>

namespace
{

constexpr size_t sandboxPickupCount = pickupCatalog.size() + 2; // XP, the catalog, Danger

auto sandboxPickupOption(int32_t index) -> PickupCatalogEntry
{
    if (index == 0)
    {
        return PickupCatalogEntry{PickupType::XP, ElementType::Static, ElementMechanism::Infusion,
                                  "XP"};
    }
    if (static_cast<size_t>(index) > pickupCatalog.size())
    {
        return PickupCatalogEntry{PickupType::Danger, ElementType::Static, ElementMechanism::Infusion,
                                  "Danger"};
    }
    return pickupCatalog.at(static_cast<size_t>(index) - 1);
}

void sandboxSpawnSelectedEnemy(Game& game)
{
    const float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
    const auto dist = static_cast<float>(GetRandomValue(200, 320));
    const Vector2 pos = Vector2Add(game.run.player.position, Vector2{.x = std::cos(angle) * dist,
                                                                     .y = std::sin(angle) * dist});
    spawnEnemyAt(game, game.sandboxKindIndex, pos);
}

// The Banished in its realm, spawned if it is not there yet.
auto sandboxBanished(Game& game) -> Boss&
{
    for (auto& boss : game.run.bosses)
    {
        if (boss.isBanished)
        {
            return boss;
        }
    }
    game.run.waveNumber = 100;
    game.run.inBanishedRealm = true;
    spawnBanished(game.run);
    game.run.player.position = Vector2{.x = 0, .y = 400};
    return game.run.bosses.back();
}

constexpr std::array<std::string_view, Boss::BanishedAttack::count> banishedAttackNames{
    "Pierce", "Grab", "Hurl", "Big Grab", "Sweep", "Slam", "Chase", "Cage", "Pair Cross"};

// The attack the menu row forces: the one after the last it forced, Sweep first.
auto sandboxBanishedNext(const Game& game) -> int32_t
{
    int32_t last = Boss::BanishedAttack::bigGrab;
    for (const Boss& boss : game.run.bosses)
    {
        if (boss.isBanished && boss.banishedForcedMenu >= 0)
        {
            last = boss.banishedForcedMenu;
        }
    }
    const int32_t next = (last + 1) % Boss::BanishedAttack::count;
    return next == Boss::BanishedAttack::bigGrab ? next + 1 : next; // the big grab has its own row
}

void sandboxSpawnSignatureBoss(Game& game)
{
    if (currentBiome(game.run.waveNumber) == Biome::ShatteredBelt)
    {
        spawnBeltbreaker(game, game.run.waveNumber);
    }
    else if (currentBiome(game.run.waveNumber) == Biome::Rustbloom)
    {
        spawnWreckworm(game, game.run.waveNumber);
    }
    else if (currentBiome(game.run.waveNumber) == Biome::SolarForge)
    {
        spawnSlagmaw(game, game.run.waveNumber);
    }
    else if (currentBiome(game.run.waveNumber) == Biome::Punctum)
    {
        spawnKraken(game, game.run.waveNumber);
    }
}

void sandboxClearBoard(GameplayState& run)
{
    run.enemies.clear();
    run.eliteHazards.clear();
    run.asteroids.clear();
    run.bossProjectiles.clear();
    run.mines.clear();
    run.bosses.clear();
    run.bossDeathShockwaves.clear();
    run.rustPatches.clear();
}

void sandboxFullHeal(Game& game)
{
    game.run.player.health = game.run.player.maxHealth;
    game.run.player.shieldStacks = maxShieldStacks(game);
    game.run.player.nerve = UpdateConstants::nerveMax;
}

void sandboxResetAbilities(Game& game)
{
    const ShipDef& ship = currentShip(game);
    game.run.weapons = {Weapon{.type = ship.defaultWeapon, .level = 1}};
    game.run.skillLevels.fill(0);
    game.run.skillLevels.at(
        static_cast<size_t>(weaponGrantSkill.at(static_cast<size_t>(ship.defaultWeapon)))) = 1;
}

// Ascension cards without having to cap every skill first.
void sandboxOfferAscension(Game& game)
{
    auto choices = rollAscensionChoices(game.run);
    if (choices.empty())
    {
        return;
    }
    game.run.pendingChoices = std::move(choices);
    game.menuIndex = 0;
    game.state = GameState::LEVEL_UP;
}

void sandboxToggleDeath(Game& game) { game.sandboxDeathEnabled = !game.sandboxDeathEnabled; }

void sandboxToggleNaturalSpawn(Game& game)
{
    game.sandboxNaturalSpawnEnabled = !game.sandboxNaturalSpawnEnabled;
}

void sandboxArmKillBox(Game& game)
{
    game.sandboxKillBoxArmed = true;
    game.sandboxKillBoxTimer = 3.0F;
}

void sandboxCycleShip(Game& game, int32_t dir)
{
    const auto count = static_cast<int32_t>(ShipClass::Count);
    game.resources.settings.shipIndex = (game.resources.settings.shipIndex + dir + count) % count;
    resetRun(game);
}

// Swaps only the first weapon slot to the next weapon type, skipping types already equipped in
// another slot. The other slots are left alone; the swapped-in weapon starts unevolved.
void sandboxCycleWeapon(GameplayState& run, int32_t dir)
{
    if (run.weapons.empty())
    {
        return;
    }
    Weapon& first = run.weapons.front();
    const auto count = static_cast<int32_t>(WeaponType::Count);
    auto type = first.type;
    for (int32_t step = 0; step < count; step++)
    {
        type = static_cast<WeaponType>((static_cast<int32_t>(type) + dir + count) % count);
        const bool equippedElsewhere = std::any_of(run.weapons.begin() + 1,
                                                   run.weapons.end(),
                                                   [type](const Weapon& w) { return w.type == type; });
        if (!equippedElsewhere)
        {
            break;
        }
    }
    if (type == first.type)
    {
        return; // every other type is already equipped
    }

    const auto oldGrant = static_cast<size_t>(weaponGrantSkill.at(static_cast<size_t>(first.type)));
    const auto newGrant = static_cast<size_t>(weaponGrantSkill.at(static_cast<size_t>(type)));
    const int32_t level = std::min(first.level, Skills.at(newGrant).maxLevel);
    run.skillLevels.at(oldGrant) = 0;
    run.skillLevels.at(newGrant) = level;
    first = Weapon{.type = type, .level = level};
}

// Steps the first weapon's level within its skill's range, keeping the skill level in step.
void sandboxStepWeaponLevel(GameplayState& run, int32_t dir)
{
    if (run.weapons.empty())
    {
        return;
    }
    Weapon& first = run.weapons.front();
    const auto grant = static_cast<size_t>(weaponGrantSkill.at(static_cast<size_t>(first.type)));
    first.level = std::clamp(first.level + dir, 1, Skills.at(grant).maxLevel);
    run.skillLevels.at(grant) = first.level;
}

void sandboxToggleEvolve(GameplayState& run)
{
    if (!run.weapons.empty() &&
        weaponEvolves.at(static_cast<size_t>(run.weapons.front().type)))
    {
        run.weapons.front().evolved = !run.weapons.front().evolved;
    }
}

void sandboxForceAttackNearestBoss(Game& game)
{
    // Body parts (segments, plates) never count, even with a moveset of their own.
    Boss* nearest = nullptr;
    float bestDist = 0;
    for (auto& boss : game.run.bosses)
    {
        const float dist = Vector2Distance(game.run.player.position, boss.position);
        const bool hasQte = boss.isKraken || boss.isBanished || boss.isBeltbreaker;
        if ((!boss.moveset.empty() || hasQte) && !boss.isBeltbreakerPlate && !boss.isWreckwormSegment &&
            boss.health > 0 && (nearest == nullptr || dist < bestDist))
        {
            bestDist = dist;
            nearest = &boss;
        }
    }
    if (nearest == nullptr)
    {
        return;
    }
    const auto attack = static_cast<BossAttack>(game.sandboxBossAttackIndex);
    if (attack == BossAttack::Beam && (nearest->isBeltbreaker || nearest->isKraken)) // their beams bend; no QTE with it
    {
        if (nearest->beamRelays == 0)
        {
            forceBossAttack(game, *nearest, attack);
            nearest->relayTried = false;
        }
        return;
    }
    if (!nearest->moveset.empty() && !nearest->isBanished && !nearest->isKraken)
    {
        forceBossAttack(game, *nearest, attack);
    }
    sandboxForceBossQte(game, *nearest, attack);
}

auto sandboxNearestDirectorBoss(GameplayState& run) -> Boss*
{
    Boss* nearest = nullptr;
    float bestDist = 0;
    for (auto& boss : run.bosses)
    {
        const float dist = Vector2Distance(run.player.position, boss.position);
        if (boss.usesDirector && boss.health > 0 && (nearest == nullptr || dist < bestDist))
        {
            bestDist = dist;
            nearest = &boss;
        }
    }
    return nearest;
}

void sandboxForcePatternNearestBoss(Game& game)
{
    if (Boss* boss = sandboxNearestDirectorBoss(game.run); boss != nullptr)
    {
        forceBossPattern(game, *boss, static_cast<BossPattern>(game.sandboxBossPatternIndex));
    }
}

// Drops the nearest director boss to just above its next phase threshold (50%, then 20%), then
// back to full, so phase events can be tested without grinding HP.
void sandboxBossNextPhase(Game& game)
{
    Boss* boss = sandboxNearestDirectorBoss(game.run);
    if (boss == nullptr)
    {
        return;
    }
    const float frac = static_cast<float>(boss->health) / static_cast<float>(boss->maxHealth);
    float target = 1.0F;
    if (frac > 0.52F)
    {
        target = 0.52F;
    }
    else if (frac > 0.22F)
    {
        target = 0.22F;
    }
    else
    {
        boss->phase = 0;
    }
    boss->health = std::max(1, static_cast<int32_t>(static_cast<float>(boss->maxHealth) * target));
}

void sandboxCycleWave(GameplayState& run, int32_t dir)
{
    run.waveNumber = std::max(1, run.waveNumber + dir);
}

void sandboxDropSelectedPickup(Game& game)
{
    const auto option = sandboxPickupOption(game.sandboxPickupIndex);
    spawnPickup(game.run, mouseWorldPos(game), 0, option.type, option.element, option.mechanism);
}

namespace SandboxMenuLayout
{
constexpr int32_t stepperCount = 7; // keep in sync with sandboxMenuSteppers()
constexpr int32_t stepperRowWidth = 480;
constexpr int32_t stepperRowHeight = 40;
constexpr int32_t stepperRowGap = 10;
constexpr int32_t stepperTopY = 150;
constexpr int32_t stepperMinusWidth = 44;
constexpr int32_t stepperPlusWidth = 44;

constexpr int32_t buttonWidth = 300;
constexpr int32_t buttonHeight = 42;
constexpr int32_t buttonGapX = 14;
constexpr int32_t buttonGapY = 10;
constexpr int32_t buttonCols = 3;
constexpr int32_t buttonTopY = stepperTopY + stepperCount * (stepperRowHeight + stepperRowGap) + 40;

constexpr int32_t modeToggleWidth = 160;
constexpr int32_t modeToggleHeight = 40;

constexpr int32_t categoryTabWidth = 150;
constexpr int32_t categoryTabHeight = 38;
constexpr int32_t categoryTabGap = 10;
constexpr int32_t categoryTabTopY = 150;

constexpr int32_t previewWidth = 360;
constexpr int32_t previewHeight = 300;
constexpr int32_t previewTopY = 220;

constexpr int32_t arrowButtonWidth = 50;
constexpr int32_t arrowButtonHeight = 50;
}

}

auto sandboxMenuButtons() -> const std::vector<SandboxMenuButton>&
{
    static const std::vector<SandboxMenuButton> buttons{
        {[](const Game&) { return std::string("Spawn Selected Enemy"); },
         sandboxSpawnSelectedEnemy},
        {[](const Game&) { return std::string("Spawn Boss"); }, spawnBoss},
        {[](const Game&) { return std::string("Spawn Miniboss"); }, spawnMiniboss},
        {[](const Game&) { return std::string("Spawn Swarm Boss"); }, spawnSwarmBoss},
        {[](const Game&) { return std::string("Spawn Signature Boss"); },
         sandboxSpawnSignatureBoss},
        {[](const Game&) { return std::string("Play Kraken Outro"); },
         [](Game& game)
         {
             // the wave 100 Kraken at 0 HP: its outro, the tear, then the Banished realm
             sandboxClearBoard(game.run);
             game.run.waveNumber = 100;
             spawnKraken(game, 100);
             game.run.bosses.back().health = 0;
         }},
        {[](const Game&) { return std::string("Banished: Big Grab"); },
         [](Game& game) { sandboxBanished(game).banishedBigTimer = 0; }},
        {[](const Game& game) { return std::format("Banished: Next Attack ({})", banishedAttackNames.at(static_cast<size_t>(sandboxBanishedNext(game)))); },
         [](Game& game)
         {
             const int32_t next = sandboxBanishedNext(game);
             Boss& boss = sandboxBanished(game);
             boss.banishedForcedAttack = next;
             boss.banishedForcedMenu = next;
             boss.banishedAttackGate = 0;
             boss.banishedCooldown.fill(0);
         }},
        {[](const Game&) { return std::string("Banished: Finale"); },
         [](Game& game) { sandboxBanished(game).banishedStaggered.fill(true); }},
        {[](const Game&) { return std::string("Banished: Chase (ending)"); },
         [](Game& game)
         {
             Boss& boss = sandboxBanished(game);
             boss.position = Vector2Add(game.run.player.position, Vector2{.x = 300.0F - boss.size.x / 2, .y = -180.0F - boss.size.y / 2});
             beginBanishedChase(game, boss);
         }},
        {[](const Game&) { return std::string("Banished: Chase, Last Beam"); },
         [](Game& game)
         {
             // from the end of the fight on
             Boss& boss = sandboxBanished(game);
             if (game.run.chase.phase != ChasePhase::fight)
             {
                 beginBanishedChase(game, boss);
                 game.run.chase.timer = 5.0F;
             }
             boss.maxHealth = 1;
             boss.health = 1;
         }},
        {[](const Game&) { return std::string("Story: Launch"); }, beginLaunch},
        {[](const Game&) { return std::string("Story: Boss Lesson"); },
         [](Game& game) { startTutorialAt(game, TutorialStep::Boss); }},
        {[](const Game&) { return std::string("Story: Taken"); },
         [](Game& game) { startTutorialAt(game, TutorialStep::Taken); }},
        {[](const Game&) { return std::string("Story: Ending"); }, beginEnding},
        {[](const Game&) { return std::string("Force Boss Attack"); },
         sandboxForceAttackNearestBoss},
        {[](const Game&) { return std::string("Force Boss Pattern"); },
         sandboxForcePatternNearestBoss},
        {[](const Game&) { return std::string("Boss HP: Next Phase"); }, sandboxBossNextPhase},
        {[](const Game& game)
         { return std::format("Boss Can't Die: {}", game.sandboxBossNoDeath ? "ON" : "OFF"); },
         [](Game& game) { game.sandboxBossNoDeath = !game.sandboxBossNoDeath; }},
        {[](const Game&) { return std::string("Break Beltbreaker Plates"); },
         [](Game& game)
         {
             for (auto& boss : game.run.bosses)
             {
                 if (boss.isBeltbreakerPlate && boss.health > 0)
                 {
                     damageBoss(game, boss, boss.health, false);
                 }
             }
         }},
        {[](const Game&) { return std::string("Reset Tactics"); },
         [](Game& game) { game.run.tactics = TacticTracker{}; }},
        {[](const Game&) { return std::string("Drop Selected Pickup"); },
         sandboxDropSelectedPickup},
        {[](const Game&) { return std::string("Clear Board"); }, [](Game& game) { sandboxClearBoard(game.run); }},
        {[](const Game&) { return std::string("Level-Up Picker"); }, startLevelUp},
        {[](const Game&) { return std::string("Ascension Picker"); }, sandboxOfferAscension},
        {[](const Game&) { return std::string("Full Heal"); }, sandboxFullHeal},
        {[](const Game&) { return std::string("Reset Abilities"); }, sandboxResetAbilities},
        {[](const Game& game)
         {
             if (game.run.weapons.empty() ||
                 !weaponEvolves.at(static_cast<size_t>(game.run.weapons.front().type)))
             {
                 return std::string("Evolve Weapon: n/a");
             }
             return std::format("Evolve Weapon: {}",
                                game.run.weapons.front().evolved ? "ON" : "OFF");
         },
         [](Game& game) { sandboxToggleEvolve(game.run); }},
        {[](const Game&) { return std::string("Spawn Black Hole"); }, spawnBlackHole},
        {[](const Game&) { return std::string("Spawn Wormhole"); }, [](Game& game) { spawnWormholePair(game.run); }},
        {[](const Game&) { return std::string("Spawn Warlord"); },
         [](Game& game) { spawnEliteHazard(game, EliteHazardRole::Warlord); }},
        {[](const Game&) { return std::string("Spawn Suppressor"); },
         [](Game& game) { spawnEliteHazard(game, EliteHazardRole::Suppressor); }},
        {[](const Game& game)
         { return std::format("Death: {}", game.sandboxDeathEnabled ? "ON" : "OFF"); },
         sandboxToggleDeath},
        {[](const Game& game)
         {
             return std::format("Natural Spawn: {}",
                                game.sandboxNaturalSpawnEnabled ? "ON" : "OFF");
         },
         sandboxToggleNaturalSpawn},
        {[](const Game& game)
         { return std::format("Kill Box: {}", game.sandboxKillBoxArmed ? "ARMED" : "OFF"); },
         sandboxArmKillBox},
        {[](const Game&) { return std::string("Skill Tree (free)"); },
         [](Game& game)
         {
             game.settingsReturnState = GameState::SANDBOX_MENU;
             game.state = GameState::SKILL_TREE;
         }},
        {[](const Game&) { return std::string("Reset Progress"); }, resetProgression},
        {[](const Game&) { return std::string("Weapon Gallery"); },
         [](Game& game) { game.state = GameState::WEAPON_GALLERY; }},
    };
    return buttons;
}

auto sandboxMenuSteppers() -> const std::vector<SandboxMenuStepper>&
{
    static const std::vector<SandboxMenuStepper> steppers{
        {"Enemy Kind", [](const Game& game)
         { return std::string(enemyKinds.at(static_cast<size_t>(game.sandboxKindIndex)).name); },
         [](Game& game)
         {
             const auto count = static_cast<int32_t>(enemyKinds.size());
             game.sandboxKindIndex = (game.sandboxKindIndex - 1 + count) % count;
         },
         [](Game& game)
         {
             const auto count = static_cast<int32_t>(enemyKinds.size());
             game.sandboxKindIndex = (game.sandboxKindIndex + 1) % count;
         }},
        {"Boss Attack",
         [](const Game& game)
         {
             return std::string(
                 bossAttackNames.at(static_cast<size_t>(game.sandboxBossAttackIndex)));
         },
         [](Game& game)
         {
             game.sandboxBossAttackIndex =
                 (game.sandboxBossAttackIndex - 1 + bossAttackCount) % bossAttackCount;
         },
         [](Game& game)
         { game.sandboxBossAttackIndex = (game.sandboxBossAttackIndex + 1) % bossAttackCount; }},
        {"Boss Pattern",
         [](const Game& game)
         {
             return std::string(
                 bossPatternNames.at(static_cast<size_t>(game.sandboxBossPatternIndex)));
         },
         [](Game& game)
         {
             game.sandboxBossPatternIndex =
                 (game.sandboxBossPatternIndex - 1 + bossPatternCount) % bossPatternCount;
         },
         [](Game& game)
         { game.sandboxBossPatternIndex = (game.sandboxBossPatternIndex + 1) % bossPatternCount; }},
        {"Wave",
         [](const Game& game)
         {
             return std::format("{} ({})", game.run.waveNumber,
                                biomeName(currentBiome(game.run.waveNumber)));
         },
         [](Game& game) { sandboxCycleWave(game.run, -1); },
         [](Game& game) { sandboxCycleWave(game.run, 1); }},
        {"Ship", [](const Game& game) { return std::string(currentShip(game).name); },
         [](Game& game) { sandboxCycleShip(game, -1); },
         [](Game& game) { sandboxCycleShip(game, 1); }},
        {"Weapon",
         [](const Game& game)
         {
             return game.run.weapons.empty()
                        ? std::string("None")
                        : std::string(effectiveWeaponName(game.run.weapons.front()));
         },
         [](Game& game) { sandboxCycleWeapon(game.run, -1); },
         [](Game& game) { sandboxCycleWeapon(game.run, 1); }},
        {"Weapon Level",
         [](const Game& game)
         {
             if (game.run.weapons.empty())
             {
                 return std::string("-");
             }
             const Weapon& first = game.run.weapons.front();
             return std::format("{} / {}", first.level,
                                Skills.at(static_cast<size_t>(weaponGrantSkill.at(static_cast<size_t>(first.type))))
                                    .maxLevel);
         },
         [](Game& game) { sandboxStepWeaponLevel(game.run, -1); },
         [](Game& game) { sandboxStepWeaponLevel(game.run, 1); }},
        {"Pickup",
         [](const Game& game) { return std::string(sandboxPickupName(game.sandboxPickupIndex)); },
         [](Game& game)
         {
             game.sandboxPickupIndex =
                 (game.sandboxPickupIndex - 1 + static_cast<int32_t>(sandboxPickupCount)) %
                 static_cast<int32_t>(sandboxPickupCount);
         },
         [](Game& game)
         {
             game.sandboxPickupIndex =
                 (game.sandboxPickupIndex + 1) % static_cast<int32_t>(sandboxPickupCount);
         }},
    };
    return steppers;
}

auto sandboxStepperRowRect(const Game& game, int32_t index) -> Rectangle
{
    const float scale = guiUiScale(game);
    return Rectangle{
        .x = static_cast<float>(game.resources.windowWidth) / 2 -
             static_cast<float>(SandboxMenuLayout::stepperRowWidth) * scale / 2,
        .y = (static_cast<float>(SandboxMenuLayout::stepperTopY) +
              static_cast<float>(index) * static_cast<float>(SandboxMenuLayout::stepperRowHeight +
                                                             SandboxMenuLayout::stepperRowGap)) *
             scale,
        .width = static_cast<float>(SandboxMenuLayout::stepperRowWidth) * scale,
        .height = static_cast<float>(SandboxMenuLayout::stepperRowHeight) * scale};
}

auto sandboxStepperMinusRect(const Game& game, int32_t index) -> Rectangle
{
    const Rectangle row = sandboxStepperRowRect(game, index);
    const float scale = guiUiScale(game);
    return Rectangle{.x = row.x,
                     .y = row.y,
                     .width = static_cast<float>(SandboxMenuLayout::stepperMinusWidth) * scale,
                     .height = row.height};
}

auto sandboxStepperPlusRect(const Game& game, int32_t index) -> Rectangle
{
    const Rectangle row = sandboxStepperRowRect(game, index);
    const float scale = guiUiScale(game);
    const float plusW = static_cast<float>(SandboxMenuLayout::stepperPlusWidth) * scale;
    return Rectangle{
        .x = row.x + row.width - plusW, .y = row.y, .width = plusW, .height = row.height};
}

auto sandboxStepperValueRect(const Game& game, int32_t index) -> Rectangle
{
    const Rectangle row = sandboxStepperRowRect(game, index);
    const float scale = guiUiScale(game);
    const float minusW = static_cast<float>(SandboxMenuLayout::stepperMinusWidth) * scale;
    const float plusW = static_cast<float>(SandboxMenuLayout::stepperPlusWidth) * scale;
    return Rectangle{
        .x = row.x + minusW, .y = row.y, .width = row.width - minusW - plusW, .height = row.height};
}

auto sandboxMenuButtonRect(const Game& game, int32_t index) -> Rectangle
{
    const float scale = guiUiScale(game);
    const int32_t col = index % SandboxMenuLayout::buttonCols;
    const int32_t row = index / SandboxMenuLayout::buttonCols;
    const auto totalWidth =
        static_cast<float>(SandboxMenuLayout::buttonCols * SandboxMenuLayout::buttonWidth +
                           (SandboxMenuLayout::buttonCols - 1) * SandboxMenuLayout::buttonGapX);
    const float startX =
        static_cast<float>(game.resources.windowWidth) / 2 - totalWidth * scale / 2;
    return Rectangle{.x = startX + static_cast<float>(col) *
                                       static_cast<float>(SandboxMenuLayout::buttonWidth +
                                                          SandboxMenuLayout::buttonGapX) *
                                       scale,
                     .y = static_cast<float>(SandboxMenuLayout::buttonTopY +
                                             row * (SandboxMenuLayout::buttonHeight +
                                                    SandboxMenuLayout::buttonGapY)) *
                          scale,
                     .width = static_cast<float>(SandboxMenuLayout::buttonWidth) * scale,
                     .height = static_cast<float>(SandboxMenuLayout::buttonHeight) * scale};
}

auto sandboxMenuCloseButtonRect(const Game& game) -> Rectangle
{
    const float scale = guiUiScale(game);
    return Rectangle{.x = static_cast<float>(game.resources.windowWidth) - 160 * scale - 20 * scale,
                     .y = 20 * scale,
                     .width = 160 * scale,
                     .height = 40 * scale};
}

auto sandboxToggleIndicatorRect(const Game& game) -> Rectangle
{
    const float scale = guiUiScale(game);
    // Top centre: the minimal HUD keeps the corners.
    return Rectangle{.x = static_cast<float>(game.resources.windowWidth) / 2 - 100 * scale,
                     .y = 10 * scale,
                     .width = 200 * scale,
                     .height = 34 * scale};
}

auto browserCategoryLabel(int32_t category) -> std::string_view
{
    switch (category)
    {
    case 0:
        return "Enemies";
    case 1:
        return "Bosses";
    case 2:
        return "Player";
    case 3:
        return "Pickups";
    case 4:
        return "Weapons";
    case 5:
        return "Particles";
    default:
        return "";
    }
}

auto browserParticleStyleName(int32_t index) -> std::string_view
{
    switch (index)
    {
    case 0:
        return "Flame";
    case 1:
        return "Death Burst";
    default:
        return "";
    }
}

auto browserItemCount(int32_t category) -> int32_t
{
    switch (category)
    {
    case 0:
        return static_cast<int32_t>(enemyKinds.size());
    case 1:
        return static_cast<int32_t>(bossTypes.size());
    case 2:
        return static_cast<int32_t>(ShipClass::Count);
    case 3:
        return static_cast<int32_t>(sandboxPickupCount);
    case 4:
        return static_cast<int32_t>(WeaponType::Count);
    case 5:
        return browserParticleStyleCount;
    default:
        return 1;
    }
}

auto browserIndexRef(Game& game) -> int&
{
    switch (game.browserCategoryIndex)
    {
    case 0:
        return game.sandboxKindIndex;
    case 1:
        return game.browserBossTypeIndex;
    case 2:
        return game.browserShipIndex;
    case 3:
        return game.sandboxPickupIndex;
    case 4:
        return game.browserWeaponIndex;
    case 5:
    default:
        return game.browserParticleIndex;
    }
}

auto browserCurrentName(const Game& game) -> std::string
{
    switch (game.browserCategoryIndex)
    {
    case 0:
        return std::string(enemyKinds.at(static_cast<size_t>(game.sandboxKindIndex)).name);
    case 1:
        return std::string(bossTypes.at(static_cast<size_t>(game.browserBossTypeIndex)).name);
    case 2:
        return std::string(ships.at(static_cast<size_t>(game.browserShipIndex)).name);
    case 3:
        return std::string(sandboxPickupName(game.sandboxPickupIndex));
    case 4:
        return std::string(weaponDisplayName(static_cast<WeaponType>(game.browserWeaponIndex)));
    case 5:
        return std::string(browserParticleStyleName(game.browserParticleIndex));
    default:
        return "";
    }
}

auto browserCurrentDetails(const Game& game) -> std::string
{
    switch (game.browserCategoryIndex)
    {
    case 0:
    {
        const auto& kind = enemyKinds.at(static_cast<size_t>(game.sandboxKindIndex));
        const std::string biome =
            kind.biomeExclusive ? std::string(biomeName(kind.biome)) : std::string("All Biomes");
        return std::format("Biome: {}   HP: {}   Damage: {}   Speed: {:.1f}", biome, kind.health,
                           kind.contactDamage, kind.speed);
    }
    case 1:
    {
        const auto& type = bossTypes.at(static_cast<size_t>(game.browserBossTypeIndex));
        return std::format("HP Mult: {:.2f}   Size Mult: {:.2f}", type.healthMult, type.sizeMult);
    }
    default:
        return "";
    }
}

void browserCycleItem(Game& game, int32_t dir)
{
    const int32_t count = browserItemCount(game.browserCategoryIndex);
    int& idx = browserIndexRef(game);
    idx = (idx + dir + count) % count;
}

auto sandboxBrowserModeToggleRect(const Game& game) -> Rectangle
{
    const float scale = guiUiScale(game);
    return Rectangle{.x = 20 * scale,
                     .y = 20 * scale,
                     .width = static_cast<float>(SandboxMenuLayout::modeToggleWidth) * scale,
                     .height = static_cast<float>(SandboxMenuLayout::modeToggleHeight) * scale};
}

auto sandboxBrowserCategoryButtonRect(const Game& game, int32_t index) -> Rectangle
{
    const float scale = guiUiScale(game);
    const auto totalWidth =
        static_cast<float>(browserCategoryCount * SandboxMenuLayout::categoryTabWidth +
                           (browserCategoryCount - 1) * SandboxMenuLayout::categoryTabGap);
    const float startX =
        static_cast<float>(game.resources.windowWidth) / 2 - totalWidth * scale / 2;
    return Rectangle{.x = startX + static_cast<float>(index) *
                                       static_cast<float>(SandboxMenuLayout::categoryTabWidth +
                                                          SandboxMenuLayout::categoryTabGap) *
                                       scale,
                     .y = static_cast<float>(SandboxMenuLayout::categoryTabTopY) * scale,
                     .width = static_cast<float>(SandboxMenuLayout::categoryTabWidth) * scale,
                     .height = static_cast<float>(SandboxMenuLayout::categoryTabHeight) * scale};
}

auto sandboxBrowserPreviewRect(const Game& game) -> Rectangle
{
    const float scale = guiUiScale(game);
    return Rectangle{.x = static_cast<float>(game.resources.windowWidth) / 2 -
                          static_cast<float>(SandboxMenuLayout::previewWidth) * scale / 2,
                     .y = static_cast<float>(SandboxMenuLayout::previewTopY) * scale,
                     .width = static_cast<float>(SandboxMenuLayout::previewWidth) * scale,
                     .height = static_cast<float>(SandboxMenuLayout::previewHeight) * scale};
}

auto sandboxBrowserPrevButtonRect(const Game& game) -> Rectangle
{
    const Rectangle preview = sandboxBrowserPreviewRect(game);
    const float scale = guiUiScale(game);
    return Rectangle{.x = preview.x -
                          static_cast<float>(SandboxMenuLayout::arrowButtonWidth) * scale -
                          10 * scale,
                     .y = preview.y + preview.height / 2 -
                          static_cast<float>(SandboxMenuLayout::arrowButtonHeight) * scale / 2,
                     .width = static_cast<float>(SandboxMenuLayout::arrowButtonWidth) * scale,
                     .height = static_cast<float>(SandboxMenuLayout::arrowButtonHeight) * scale};
}

auto sandboxBrowserNextButtonRect(const Game& game) -> Rectangle
{
    const Rectangle preview = sandboxBrowserPreviewRect(game);
    const float scale = guiUiScale(game);
    return Rectangle{.x = preview.x + preview.width + 10 * scale,
                     .y = preview.y + preview.height / 2 -
                          static_cast<float>(SandboxMenuLayout::arrowButtonHeight) * scale / 2,
                     .width = static_cast<float>(SandboxMenuLayout::arrowButtonWidth) * scale,
                     .height = static_cast<float>(SandboxMenuLayout::arrowButtonHeight) * scale};
}

// ponytail: test hook, prints each QTE prompt change so the harness can answer it
void sandboxLogQtePrompt(const GameplayState& run)
{
    static QtePrompt last = QtePrompt::None;
    static int32_t lastBoss = -2;
    if (run.qtePrompt != last || run.qteBossId != lastBoss)
    {
        last = run.qtePrompt;
        lastBoss = run.qteBossId;
        std::cout << std::format("QTE t={:.2f} prompt={} boss={} kind={} live={}\n", GetTime(),
                                 static_cast<int>(last), lastBoss, run.qteKind,
                                 static_cast<int>(run.qteChainLive))
                  << std::flush;
    }
}

void sandboxSpawnBiomeBoss(Game& game)
{
    sandboxSpawnSignatureBoss(game);
}

// ponytail: test hook, spawns a miniboss whose director pattern is Zone (lays Zone walls)
void sandboxSpawnZoneMiniboss(Game& game)
{
    spawnMiniboss(game);
    if (!game.run.bosses.empty())
    {
        forceBossPattern(game, game.run.bosses.back(), BossPattern::Zone);
    }
}

void sandboxDeadlyBlackHole(Game& game)
{
    spawnBlackHole(game);
    game.run.blackhole.position = Vector2Add(game.run.player.position, Vector2{.x = 130, .y = -50});
    game.run.blackhole.timer = 30;
    game.sandboxDeathEnabled = true;
}

// ponytail: test hook, kills the Wreckworm head so its body can be checked
void sandboxKillWreckwormHead(Game& game)
{
    for (auto& boss : game.run.bosses)
    {
        if (boss.isWreckwormHead)
        {
            boss.health = 0;
        }
    }
}

void enterSandbox(Game& game)
{
    resetRun(game);
    game.sandbox = true;
    game.state = GameState::GAMEPLAY;
    game.run.blackhole.active = false;
    game.sandboxDeathEnabled = false;
    game.sandboxBossAttackIndex = 0;
    game.sandboxBossPatternIndex = 0;
    game.sandboxBossNoDeath = false;
    game.sandboxPickupIndex = 0;
    game.sandboxNaturalSpawnEnabled = false;
    game.sandboxKillBoxArmed = false;
    game.sandboxKillBoxTimer = 0;
    game.sandboxBrowserMode = false;
    game.browserCategoryIndex = 0;
    game.browserBossTypeIndex = 0;
    game.browserWeaponIndex = 0;
    game.browserShipIndex = 0;
    game.browserParticleIndex = 0;
}

void updateSandboxInput(Game& game)
{
    if (IsKeyPressed(KEY_TAB))
    {
        game.state = GameState::SANDBOX_MENU;
        return;
    }

    if (IsKeyPressed(KEY_RIGHT_BRACKET))
    {
        game.sandboxKindIndex = (game.sandboxKindIndex + 1) % static_cast<int>(enemyKinds.size());
    }
    if (IsKeyPressed(KEY_LEFT_BRACKET))
    {
        game.sandboxKindIndex = (game.sandboxKindIndex - 1 + static_cast<int>(enemyKinds.size())) %
                                static_cast<int>(enemyKinds.size());
    }

    if (IsKeyPressed(KEY_E))
    {
        sandboxSpawnSelectedEnemy(game);
    }

    if (IsKeyPressed(KEY_B))
    {
        if (IsKeyDown(KEY_LEFT_SHIFT))
        {
            spawnMiniboss(game);
        }
        else
        {
            spawnBoss(game);
        }
    }

    if (IsKeyPressed(KEY_Y))
    {
        spawnSwarmBoss(game);
    }

    if (IsKeyPressed(KEY_V))
    {
        sandboxSpawnSignatureBoss(game);
    }

    if (IsKeyPressed(KEY_K))
    {
        sandboxClearBoard(game.run);
    }

    if (IsKeyPressed(KEY_L))
    {
        startLevelUp(game);
    }

    if (IsKeyPressed(KEY_H))
    {
        sandboxFullHeal(game);
    }

    if (IsKeyPressed(KEY_R))
    {
        sandboxResetAbilities(game);
    }

    if (IsKeyPressed(KEY_G))
    {
        sandboxToggleDeath(game);
    }

    if (IsKeyPressed(KEY_T))
    {
        sandboxToggleNaturalSpawn(game);
    }

    if (IsKeyPressed(KEY_I))
    {
        const int32_t dir = IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1;
        sandboxCycleShip(game, dir);
    }

    if (IsKeyPressed(KEY_J))
    {
        sandboxCycleWeapon(game.run, IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1);
    }

    if (IsKeyPressed(KEY_X))
    {
        sandboxToggleEvolve(game.run);
    }

    if (IsKeyPressed(KEY_PERIOD))
    {
        game.sandboxBossAttackIndex = (game.sandboxBossAttackIndex + 1) % bossAttackCount;
    }
    if (IsKeyPressed(KEY_COMMA))
    {
        game.sandboxBossAttackIndex =
            (game.sandboxBossAttackIndex - 1 + bossAttackCount) % bossAttackCount;
    }

    if (IsKeyPressed(KEY_EQUAL))
    {
        const int32_t step = IsKeyDown(KEY_LEFT_SHIFT) ? 10 : 1;
        sandboxCycleWave(game.run, step);
    }
    if (IsKeyPressed(KEY_MINUS))
    {
        const int32_t step = IsKeyDown(KEY_LEFT_SHIFT) ? 10 : 1;
        sandboxCycleWave(game.run, -step);
    }

    if (IsKeyPressed(KEY_N))
    {
        spawnBlackHole(game);
    }

    if (IsKeyPressed(KEY_M))
    {
        spawnWormholePair(game.run);
    }

    if (IsKeyPressed(KEY_U))
    {
        spawnEliteHazard(game, IsKeyDown(KEY_LEFT_SHIFT) ? EliteHazardRole::Suppressor
                                                         : EliteHazardRole::Warlord);
    }

    if (IsKeyPressed(KEY_APOSTROPHE))
    {
        game.sandboxPickupIndex =
            (game.sandboxPickupIndex + 1) % static_cast<int>(sandboxPickupCount);
    }
    if (IsKeyPressed(KEY_SEMICOLON))
    {
        game.sandboxPickupIndex =
            (game.sandboxPickupIndex - 1 + static_cast<int>(sandboxPickupCount)) %
            static_cast<int>(sandboxPickupCount);
    }

    if (IsKeyPressed(KEY_P))
    {
        sandboxDropSelectedPickup(game);
    }

    if (IsKeyPressed(KEY_O))
    {
        sandboxForceAttackNearestBoss(game);
    }
}

void updateSandboxMenuInput(Game& game)
{
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_TAB))
    {
        game.state = GameState::GAMEPLAY;
        return;
    }

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        return;
    }

    const Vector2 mouse = GetMousePosition();

    if (CheckCollisionPointRec(mouse, sandboxMenuCloseButtonRect(game)))
    {
        game.state = GameState::GAMEPLAY;
        return;
    }

    if (CheckCollisionPointRec(mouse, sandboxBrowserModeToggleRect(game)))
    {
        game.sandboxBrowserMode = !game.sandboxBrowserMode;
        return;
    }

    if (game.sandboxBrowserMode)
    {
        for (int32_t i = 0; i < browserCategoryCount; i++)
        {
            if (CheckCollisionPointRec(mouse, sandboxBrowserCategoryButtonRect(game, i)))
            {
                game.browserCategoryIndex = i;
                return;
            }
        }
        if (CheckCollisionPointRec(mouse, sandboxBrowserPrevButtonRect(game)))
        {
            browserCycleItem(game, -1);
            return;
        }
        if (CheckCollisionPointRec(mouse, sandboxBrowserNextButtonRect(game)))
        {
            browserCycleItem(game, 1);
            return;
        }
        return;
    }

    const auto& steppers = sandboxMenuSteppers();
    for (int32_t i = 0; i < static_cast<int32_t>(steppers.size()); i++)
    {
        if (CheckCollisionPointRec(mouse, sandboxStepperMinusRect(game, i)))
        {
            steppers.at(static_cast<size_t>(i)).decrement(game);
            return;
        }
        if (CheckCollisionPointRec(mouse, sandboxStepperPlusRect(game, i)))
        {
            steppers.at(static_cast<size_t>(i)).increment(game);
            return;
        }
    }

    const auto& buttons = sandboxMenuButtons();
    for (int32_t i = 0; i < static_cast<int32_t>(buttons.size()); i++)
    {
        if (CheckCollisionPointRec(mouse, sandboxMenuButtonRect(game, i)))
        {
            buttons.at(static_cast<size_t>(i)).action(game);
            return;
        }
    }
}

auto sandboxPickupName(int32_t index) -> std::string_view
{
    return sandboxPickupOption(index).name;
}

auto sandboxPickupPreview(int32_t index) -> PickupCatalogEntry
{
    return sandboxPickupOption(index);
}

namespace
{
// --autoplay bot: cycles one habit at a time so the M12 director's counters are visible.
constexpr std::array<const char*, 5> botHabits{"Kite", "Circle", "Camp", "Dash spam", "Turtle"};
constexpr float botHabitDuration = 12.0F;

auto botHabit(const Game& game) -> size_t
{
    return static_cast<size_t>(game.autoplayTime / botHabitDuration) % botHabits.size();
}

// Bug-hunt checks for --autoplay runs. Returns a description of the first broken invariant, or "".
// ponytail: caps are ~10x bot peaks; raise them if a legit run trips one.
auto autoplayInvariantFailure(const GameplayState& run) -> std::string
{
    const auto finite = [](Vector2 v) { return std::isfinite(v.x) && std::isfinite(v.y); };
    const auto& p = run.player;
    if (!finite(p.position) || !finite(p.velocity))
    {
        return "player position or velocity not finite";
    }
    if (!std::isfinite(p.health) || p.health < 0)
    {
        return std::format("player health {}", p.health);
    }
    for (const auto& b : run.bosses)
    {
        if (b.health < 0 || !finite(b.position))
        {
            return std::format("boss health {} or position not finite", b.health);
        }
    }
    for (const auto& e : run.enemies)
    {
        if (!finite(e.position))
        {
            return "enemy position not finite";
        }
    }
    for (const auto& pk : run.pickups)
    {
        if (!finite(pk.position))
        {
            return "pickup position not finite";
        }
    }
    const std::array<std::pair<const char*, size_t>, 5> counts{{
        {"enemies", run.enemies.size()},
        {"bullets", run.bullets.size()},
        {"boss projectiles", run.bossProjectiles.size()},
        {"death particles", run.deathParticles.size()},
        {"damage numbers", run.damageNumbers.size()},
    }};
    // ponytail: caps are ~10x peaks from 90 s bot runs (enemies: no data yet, kept). Re-measure with natural spawns on.
    const std::array<size_t, 5> caps{3000, 140, 940, 510, 110};
    for (size_t i = 0; i < counts.size(); i++)
    {
        if (counts.at(i).second > caps.at(i))
        {
            return std::format("{} runaway: {}", counts.at(i).first, counts.at(i).second);
        }
    }
    return {};
}
} // namespace

auto autoplayHabitName(const Game& game) -> const char* { return botHabits.at(botHabit(game)); }

// Drives the touch-control inputs, so every player system reads it like a real player.
// Returns true when the run is over and the game should exit.
auto updateAutoplayBot(Game& game, float deltaTime) -> bool
{
    game.autoplayTime += deltaTime;
    if (game.autoplayTime > game.autoplaySeconds)
    {
        return true;
    }
    if (const std::string failure = autoplayInvariantFailure(game.run); !failure.empty())
    {
        std::cerr << std::format("autoplay invariant failed: seed {}, t={:.1f}s: {}\n",
                                 game.autoplaySeed, game.autoplayTime, failure);
        std::exit(EXIT_FAILURE);
    }
    if (game.state != GameState::GAMEPLAY)
    {
        game.state = GameState::GAMEPLAY; // skip level-up screens etc.
    }

    const Boss* boss = nullptr;
    for (const auto& b : game.run.bosses)
    {
        if (b.usesDirector && b.health > 0)
        {
            boss = &b;
        }
    }
    if (boss == nullptr)
    {
        spawnBoss(game);
        return false;
    }

    auto& touch = game.touch;
    touch.visible = true;
    touch.leftDash = TouchButton{};
    touch.leftShield = TouchButton{};

    const Vector2 center = Vector2Add(boss->position, Vector2Scale(boss->size, 0.5F));
    const Vector2 toBoss = Vector2Subtract(center, game.run.player.position);
    const float dist = Vector2Length(toBoss);
    const Vector2 dir = dist > 1 ? Vector2Scale(toBoss, 1 / dist) : Vector2{.x = 1, .y = 0};
    const Vector2 tangent{.x = -dir.y, .y = dir.x};
    touch.aimDir = dir;

    const auto orbit = [&](float keep)
    { return Vector2Normalize(Vector2Add(tangent, Vector2Scale(dir, (dist - keep) / keep))); };

    Vector2 move{};
    const float t = game.autoplayTime;
    switch (botHabit(game))
    {
    case 0: // kite: back off to long range, drift sideways
        move = dist < 900 ? Vector2Normalize(Vector2Add(Vector2Scale(dir, -1), Vector2Scale(tangent, 0.4F)))
                          : tangent;
        break;
    case 1: // circle one direction at mid range
        move = orbit(420);
        break;
    case 2: // camp: sit still
        break;
    case 3: // dash spam while circling
        move = orbit(420);
        touch.leftDash.pressed = std::fmod(t, 0.8F) < deltaTime;
        touch.leftDash.down = touch.leftDash.pressed;
        break;
    default: // turtle: hold shield, stand still
        touch.leftShield.down = true;
        touch.leftShield.pressed = std::fmod(t, botHabitDuration) < deltaTime;
        break;
    }
    touch.moveStick.axis = move;
    return false;
}
