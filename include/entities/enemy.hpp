#pragma once

#include "palette.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string_view>

enum class EnemyPattern : std::uint8_t
{
    Chase,
    Zigzag,
    Charge,
    Orbit,
    Turret,
    Spawner,
    Stationary
};

enum class Biome : std::uint8_t
{
    ShatteredBelt,
    Rustbloom,
    SolarForge,
    Punctum,
};

constexpr int biomeQuarterLength = 25;

constexpr std::array<std::string_view, 4> biomeNames{"Shattered Belt", "Rustbloom", "Solar Forge",
                                                      "Punctum"};

constexpr auto biomeName(Biome biome) -> std::string_view
{
    return biomeNames.at(static_cast<size_t>(biome));
}

constexpr auto currentBiome(int waveNumber) -> Biome
{
    const int quarter = ((waveNumber - 1) / biomeQuarterLength) % 4;
    return static_cast<Biome>(std::max(quarter, 0));
}

// One silhouette per way of fighting (see draw_enemy_shapes.cpp).
enum class EnemyShape : std::uint8_t
{
    Pod,
    Dart,
    Slab,
    Chevron,
    Lance,
    Orbiter,
    Splitter,
    Turret,
    LongBarrel,
    ShieldDrone,
    Bomb,
    Pincer,
    Hive,
    Wraith,
    Mine,
    Rift,
    Rockhide,
    Shards,
    CrackedRock,
    Golem,
    Comet,
    Strafer,
    Crawler,
    Warden,
    Hacker,
    Pylon,
    // The Rustbloom's own: these grow into each other (updateOrganicMerges)
    Spore,
    Husk,
    HiveNode,
    Boarder,
    Carrion,
    Cluster,
    Prism
};

constexpr auto isBloomShape(EnemyShape shape) -> bool
{
    return shape >= EnemyShape::Spore && shape <= EnemyShape::Carrion;
}

const float eliteChance = 0.06;

class Enemy
{
  public:
    int kind{};
    Vector2 position{};
    Vector2 velocity{};
    int health{};
    bool active{};
    float stateTimer{};
    bool charging{};
    bool telegraphing{};
    bool phased{};
    float orbitAngle{};
    float orbitDist{};
    float ringAngle{};  // Ricochet Strafer: its spot on the oval round the ship
    bool ringPlaced{};  // Ricochet Strafer: ringAngle is set

    Vector2 orbitCenterCurrent{};
    bool isElite{};
    bool hitByDash{};
    float hitFlashTimer{};
    int32_t sniperPhase = 0; // 0 idle, 1 targeting tell, 2 live line shot
    float sniperTimer = 0;
    Vector2 sniperLineStart{};
    Vector2 sniperLineEnd{};
    Vector2 sniperEventPlayerStart{};
    bool sniperLineHitPlayer = false;
    bool orbitContact{};
    float orbitDamageAccum{};
    bool beamContact{};
    float beamDamageAccum{};
    bool droneContact{};
    float droneDamageAccum{};
    bool debuffStatic{};
    bool debuffFreeze{};
    float burnDps{};
    float burnDamageAccum{};

    float organicSeed = 0;

    int32_t mergeCount = 0;

    float organicRadiusMult = 1.0F;

    // Specials' behaviours (see updateEnemies).
    float patternTimer = 0;   // turret: time to the next volley
    float patternAngle = 0;   // turret: the spiral's turning angle
    int32_t patternKind = 0;  // turret: 0 spiral, 1 rings
    int32_t chainLeft = 0;    // dasher: lunges left in this chain
    float dropDist = 0;       // bomber: distance since the last dropped bomb
    Vector2 repositionTarget{}; // sniper, hacker: where it glides to between shots
    bool hackRayOn = false;     // hacker: the ray is out
    Vector2 hackAim{};          // hacker: the point its ray trails the ship with
    float hackExposure = 0;     // hacker: seconds the ship has sat in the ray

    float fadeAlpha = 1.0F;

    // Stable per-run identity (0 = none); vector indices shift on compaction.
    uint32_t id = 0;
};

enum class EliteHazardRole : std::uint8_t
{
    Warlord,
    Suppressor
};

namespace EliteHazardConstants
{
constexpr float radius = 26;
constexpr float auraRadius = 220;
}

class EliteHazard
{
  public:
    Vector2 position{};
    float angle{};
    EliteHazardRole role{};
    int health{};
    int maxHealth{};
    bool active{};
    bool orbitContact{};
    float orbitDamageAccum{};
    bool beamContact{};
    float beamDamageAccum{};
    bool hitByDash = false;
};

struct EnemyKind
{
    std::string_view name;
    float radius;
    int health;
    float speed;
    int contactDamage;
    int score;
    EnemyPattern pattern;
    Color color;
    EnemyShape shape;
    int minWave;
    bool splitsOnDeath = false;
    int splitKind = 0;
    int splitCount = 0;
    bool explodesOnDeath = false;
    int explodeDamage = 0;
    float explodeRadius = 0;
    bool isLeech = false;
    bool phaseCycle = false;
    float fireInterval = 0;
    float projectileSpeed = 0;
    int spawnKind = 0;
    int spawnCount = 0;
    float spawnInterval = 0;
    bool biomeExclusive = false;
    Biome biome = Biome::ShatteredBelt;
    bool orbitsNearestAsteroid = false;
    bool pulseInsteadOfSpawn = false;
    int pulseDamage = 0;
    float pulseRadius = 0;
    bool burnImmune = false;
    bool rollCharge = false; // Chase plus a telegraphed straight roll (Rockhide)
    // Proximity fuse: the player coming this close arms it; it blows fuseTime later
    // (explodeDamage within explodeRadius). Bomber, Mine.
    float fuseRadius = 0;
    float fuseTime = 0;
};

constexpr int enemyKindSwarmling = 1;
constexpr int enemyKindTurret = 7;
constexpr int enemyKindSniper = 8;
constexpr int enemyKindBomber = 10;

constexpr int enemyKindRockDebris = 18;
constexpr int enemyKindRicochetStrafer = 20;
constexpr int enemyKindSporeSwarmling = 22;
constexpr int enemyKindHuskSentinel = 23;
constexpr int enemyKindHiveNode = 24;
constexpr int enemyKindCarrionDrone = 26;

constexpr int enemyKindMeteorChunk = 33;

constexpr int enemyKindHacker = 35;
constexpr int enemyKindPrismPylon = 36; // placed by the Crystal Prism only

constexpr std::array<EnemyKind, 37> enemyKinds{
    EnemyKind{.name = "Drifter",
              .radius = 14,
              .health = 10,
              .speed = 1.0,
              .contactDamage = 1,
              .score = 5,
              .pattern = EnemyPattern::Chase,
              .color = Palette::BossIdle,
              .shape = EnemyShape::Pod,
              .minWave = 1},
    EnemyKind{.name = "Swarmling",
              .radius = 8,
              .health = 4,
              .speed = 2.2,
              .contactDamage = 1,
              .score = 3,
              .pattern = EnemyPattern::Chase,
              .color = Palette::Haze,
              .shape = EnemyShape::Dart,
              .minWave = 1},
    EnemyKind{.name = "Brute",
              .radius = 22,
              .health = 40,
              .speed = 0.6,
              .contactDamage = 3,
              .score = 15,
              .pattern = EnemyPattern::Chase,
              .color = Palette::BruteSteel,
              .shape = EnemyShape::Slab,
              .minWave = 2},
    EnemyKind{.name = "Zigzagger",
              .radius = 12,
              .health = 12,
              .speed = 1.8,
              .contactDamage = 1,
              .score = 8,
              .pattern = EnemyPattern::Zigzag,
              .color = Palette::BossSpread,
              .shape = EnemyShape::Chevron,
              .minWave = 2},
    EnemyKind{.name = "Charger",
              .radius = 14,
              .health = 14,
              .speed = 0.8,
              .contactDamage = 2,
              .score = 10,
              .pattern = EnemyPattern::Charge,
              .color = Palette::AccentDim,
              .shape = EnemyShape::Lance,
              .minWave = 3},
    EnemyKind{.name = "Orbiter",
              .radius = 12,
              .health = 10,
              .speed = 1.2,
              .contactDamage = 1,
              .score = 8,
              .pattern = EnemyPattern::Orbit,
              .color = Palette::Shield,
              .shape = EnemyShape::Orbiter,
              .minWave = 3},
    EnemyKind{.name = "Splitter",
              .radius = 16,
              .health = 16,
              .speed = 1.0,
              .contactDamage = 1,
              .score = 10,
              .pattern = EnemyPattern::Chase,
              .color = Palette::StructMid,
              .shape = EnemyShape::Splitter,
              .minWave = 2,
              .splitsOnDeath = true,
              .splitKind = enemyKindSwarmling,
              .splitCount = 2},
    EnemyKind{.name = "Turret",
              .radius = 16,
              .health = 20,
              .speed = 0,
              .contactDamage = 1,
              .score = 12,
              .pattern = EnemyPattern::Turret,
              .color = Palette::BossHoming,
              .shape = EnemyShape::Turret,
              .minWave = 3,
              .fireInterval = 2.5,
              .projectileSpeed = 6},
    EnemyKind{.name = "Sniper",
              .radius = 14,
              .health = 10,
              .speed = 0,
              .contactDamage = 1,
              .score = 14,
              .pattern = EnemyPattern::Turret,
              .color = Palette::Crit,
              .shape = EnemyShape::LongBarrel,
              .minWave = 5,
              .fireInterval = 3.5,
              .projectileSpeed = 6},
    EnemyKind{.name = "Shielded Drone",
              .radius = 16,
              .health = 35,
              .speed = 0.9,
              .contactDamage = 2,
              .score = 16,
              .pattern = EnemyPattern::Chase,
              .color = Palette::Haze,
              .shape = EnemyShape::ShieldDrone,
              .minWave = 4},
    EnemyKind{.name = "Bomber",
              .radius = 14,
              .health = 8,
              .speed = 1.1,
              .contactDamage = 0,
              .score = 12,
              .pattern = EnemyPattern::Chase,
              .color = Palette::Accent,
              .shape = EnemyShape::Bomb,
              .minWave = 4,
              .explodesOnDeath = true,
              .explodeDamage = 2,
              .explodeRadius = 90,
              .fuseRadius = 110,
              .fuseTime = 1.2F},
    EnemyKind{.name = "Leech",
              .radius = 12,
              .health = 10,
              .speed = 1.3,
              .contactDamage = 0,
              .score = 8,
              .pattern = EnemyPattern::Chase,
              .color = Palette::Charge,
              .shape = EnemyShape::Pincer,
              .minWave = 3,
              .isLeech = true},
    EnemyKind{.name = "Swarm Mother",
              .radius = 20,
              .health = 30,
              .speed = 0.4,
              .contactDamage = 1,
              .score = 20,
              .pattern = EnemyPattern::Spawner,
              .color = Palette::BossSpread,
              .shape = EnemyShape::Hive,
              .minWave = 5,
              .spawnKind = enemyKindSwarmling,
              .spawnCount = 2,
              .spawnInterval = 3.0},
    EnemyKind{.name = "Phase Wraith",
              .radius = 14,
              .health = 18,
              .speed = 1.3,
              .contactDamage = 2,
              .score = 18,
              .pattern = EnemyPattern::Chase,
              .color = Palette::StructLight,
              .shape = EnemyShape::Wraith,
              .minWave = 6,
              .phaseCycle = true},
    EnemyKind{.name = "Mine",
              .radius = 18,
              .health = 5,
              .speed = 0,
              .contactDamage = 0,
              .score = 10,
              .pattern = EnemyPattern::Stationary,
              .color = Color{.r = 190, .g = 225, .b = 245, .a = 255},
              .shape = EnemyShape::Mine,
              .minWave = 3,
              .explodesOnDeath = true,
              .explodeDamage = 4,
              .explodeRadius = 100,
              .fuseRadius = 130,
              .fuseTime = 0.9F},
    EnemyKind{.name = "Laser Fence",
              .radius = 26,
              .health = 30,
              .speed = 0,
              .contactDamage = 3,
              .score = 15,
              .pattern = EnemyPattern::Stationary,
              .color = Palette::Accent,
              .shape = EnemyShape::Pylon,
              .minWave = 6},
    EnemyKind{.name = "Void Rift",
              .radius = 22,
              .health = 25,
              .speed = 0,
              .contactDamage = 1,
              .score = 20,
              .pattern = EnemyPattern::Spawner,
              .color = Palette::BossIdle,
              .shape = EnemyShape::Rift,
              .minWave = 7,
              .spawnKind = enemyKindSwarmling,
              .spawnCount = 3,
              .spawnInterval = 4.0},

    EnemyKind{.name = "Rockhide",
              .radius = 20,
              .health = 36,
              .speed = 0.7,
              .contactDamage = 3,
              .score = 14,
              .pattern = EnemyPattern::Chase,
              .color = Palette::BeltStone,
              .shape = EnemyShape::Rockhide,
              .minWave = 1,
              .biomeExclusive = true,
              .biome = Biome::ShatteredBelt,
              .rollCharge = true},
    EnemyKind{.name = "Rock Debris",
              .radius = 14,
              .health = 6,
              .speed = 0,
              .contactDamage = 1,
              .score = 2,
              .pattern = EnemyPattern::Stationary,
              .color = Palette::BeltStoneDim,
              .shape = EnemyShape::Shards,
              .minWave = 1,
              .biomeExclusive = true,
              .biome = Biome::ShatteredBelt},
    EnemyKind{.name = "Rubble Splitter",
              .radius = 16,
              .health = 18,
              .speed = 0.9,
              .contactDamage = 1,
              .score = 10,
              .pattern = EnemyPattern::Chase,
              .color = Palette::BeltStone,
              .shape = EnemyShape::CrackedRock,
              .minWave = 1,
              .splitsOnDeath = true,
              .splitKind = enemyKindRockDebris,
              .splitCount = 2,
              .biomeExclusive = true,
              .biome = Biome::ShatteredBelt},
    EnemyKind{.name = "Ricochet Strafer",
              .radius = 14,
              .health = 12,
              .speed = 0,
              .contactDamage = 1,
              .score = 16,
              .pattern = EnemyPattern::Stationary, // spawned and fed by updateRicochetRelay
              .color = Palette::BossHoming,
              .shape = EnemyShape::Strafer,
              .minWave = 3,
              .fireInterval = 3.0,
              .projectileSpeed = 6,
              .biomeExclusive = true,
              .biome = Biome::ShatteredBelt},
    EnemyKind{.name = "Beltcrawler",
              .radius = 12,
              .health = 10,
              .speed = 1.2,
              .contactDamage = 1,
              .score = 10,
              .pattern = EnemyPattern::Orbit,
              .color = Palette::ShatteredBeltAccent,
              .shape = EnemyShape::Crawler,
              .minWave = 3,
              .biomeExclusive = true,
              .biome = Biome::ShatteredBelt,
              .orbitsNearestAsteroid = true},

    EnemyKind{.name = "Spore Swarmling",
              .radius = 8,
              .health = 4,
              .speed = 2.0,
              .contactDamage = 1,
              .score = 4,
              .pattern = EnemyPattern::Chase,
              .color = Palette::RustbloomAccent,
              .shape = EnemyShape::Spore,
              .minWave = 26,
              .biomeExclusive = true,
              .biome = Biome::Rustbloom},
    EnemyKind{.name = "Husk Sentinel",
              .radius = 16,
              .health = 22,
              .speed = 0,
              .contactDamage = 1,
              .score = 13,
              .pattern = EnemyPattern::Turret,
              .color = Palette::BloomRust,
              .shape = EnemyShape::Husk,
              .minWave = 26,
              .fireInterval = 2.5,
              .projectileSpeed = 6,
              .biomeExclusive = true,
              .biome = Biome::Rustbloom},
    EnemyKind{.name = "Hive Node",
              .radius = 20,
              .health = 32,
              .speed = 0,
              .contactDamage = 1,
              .score = 20,
              .pattern = EnemyPattern::Spawner,
              .color = Palette::RustbloomAccent,
              .shape = EnemyShape::HiveNode,
              .minWave = 26,
              .spawnKind = enemyKindSporeSwarmling,
              .spawnCount = 2,
              .spawnInterval = 3.0,
              .biomeExclusive = true,
              .biome = Biome::Rustbloom},
    EnemyKind{.name = "Boarder",
              .radius = 14,
              .health = 14,
              .speed = 0.8,
              .contactDamage = 2,
              .score = 10,
              .pattern = EnemyPattern::Charge,
              .color = Palette::BloomRust,
              .shape = EnemyShape::Boarder,
              .minWave = 26,
              .biomeExclusive = true,
              .biome = Biome::Rustbloom},
    EnemyKind{.name = "Carrion Drone",
              .radius = 12,
              .health = 10,
              .speed = 1.3,
              .contactDamage = 0,
              .score = 8,
              .pattern = EnemyPattern::Chase,
              .color = Palette::BloomRust,
              .shape = EnemyShape::Carrion,
              .minWave = 26,
              .isLeech = true,
              .biomeExclusive = true,
              .biome = Biome::Rustbloom},

    EnemyKind{.name = "Cinder Wisp",
              .radius = 14,
              .health = 8,
              .speed = 1.1,
              .contactDamage = 0,
              .score = 12,
              .pattern = EnemyPattern::Chase,
              .color = Palette::SolarForgeHaze,
              .shape = EnemyShape::Bomb,
              .minWave = 51,
              .explodesOnDeath = true,
              .explodeDamage = 2,
              .explodeRadius = 50,
              .biomeExclusive = true,
              .biome = Biome::SolarForge},
    EnemyKind{.name = "Forgeborn",
              .radius = 22,
              .health = 44,
              .speed = 0.6,
              .contactDamage = 3,
              .score = 16,
              .pattern = EnemyPattern::Chase,
              .color = Palette::ForgeCrust,
              .shape = EnemyShape::Golem,
              .minWave = 51,
              .biomeExclusive = true,
              .biome = Biome::SolarForge,
              .burnImmune = true},
    EnemyKind{.name = "Solar Turret",
              .radius = 14,
              .health = 10,
              .speed = 0,
              .contactDamage = 1,
              .score = 14,
              .pattern = EnemyPattern::Turret,
              .color = Palette::SolarForgeHaze,
              .shape = EnemyShape::LongBarrel,
              .minWave = 51,
              .fireInterval = 3.5,
              .projectileSpeed = 6,
              .biomeExclusive = true,
              .biome = Biome::SolarForge},
    EnemyKind{.name = "Vent Crawler",
              .radius = 16,
              .health = 20,
              .speed = 0.5,
              .contactDamage = 4,
              .score = 12,
              .pattern = EnemyPattern::Chase,
              .color = Palette::Accent,
              .shape = EnemyShape::Crawler,
              .minWave = 51,
              .biomeExclusive = true,
              .biome = Biome::SolarForge},

    EnemyKind{.name = "Null Crawler",
              .radius = 14,
              .health = 24,
              .speed = 1.3,
              .contactDamage = 2,
              .score = 22,
              .pattern = EnemyPattern::Chase,
              .color = Palette::PunctumHaze,
              .shape = EnemyShape::Wraith,
              .minWave = 76,
              .phaseCycle = true,
              .biomeExclusive = true,
              .biome = Biome::Punctum},
    EnemyKind{.name = "Anomaly Warden",
              .radius = 26,
              .health = 90,
              .speed = 0,
              .contactDamage = 2,
              .score = 30,
              .pattern = EnemyPattern::Stationary,
              .color = Palette::PunctumAccent,
              .shape = EnemyShape::Warden,
              .minWave = 76,
              .spawnInterval = 4.0,
              .biomeExclusive = true,
              .biome = Biome::Punctum,
              .pulseInsteadOfSpawn = true,
              .pulseDamage = 3,
              .pulseRadius = 200},
    EnemyKind{.name = "Meteor Chunk",
              .radius = 22,
              .health = 26,
              .speed = 0.9,
              .contactDamage = 2,
              .score = 16,
              .pattern = EnemyPattern::Chase,
              .color = Palette::ForgeCrust,
              .shape = EnemyShape::Comet,
              .minWave = 9999},
    EnemyKind{.name = "Fused Wreck",
              .radius = 38,
              .health = 260,
              .speed = 0.35,
              .contactDamage = 4,
              .score = 45,
              .pattern = EnemyPattern::Chase,
              .color = Palette::PunctumAccent,
              .shape = EnemyShape::Cluster,
              .minWave = 76,
              .biomeExclusive = true,
              .biome = Biome::Punctum},
    // Never more than one alive (see spawnEnemyAt). Keeps far out and holds a ray on the ship.
    EnemyKind{.name = "Hacker",
              .radius = 15,
              .health = 18, // x2.5 as a special; it sits off-screen, so reaching it is the cost
              .speed = 0,
              .contactDamage = 1,
              .score = 30,
              .pattern = EnemyPattern::Turret,
              .color = Palette::Heal,
              .shape = EnemyShape::Hacker,
              .minWave = 12},
    EnemyKind{.name = "Prism Pylon",
              .radius = 20,
              .health = 14,
              .speed = 0,
              .contactDamage = 1,
              .score = 10,
              .pattern = EnemyPattern::Stationary,
              .color = Palette::Shield,
              .shape = EnemyShape::Prism,
              .minWave = 9999},
};
