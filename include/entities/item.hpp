#pragma once

#include "palette.hpp"
#include "raylib.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace ItemConstants
{
constexpr int maxAbilitySlots = 6;
}

enum class PickupType : std::uint8_t
{
    XP,
    LifeOrb,
    Shield,
    Elemental,
    Regen,
    MagnetPulse,
    Overcharge,
    SecondWind,

    Overdrive,

    Danger,

    Count
};

enum class ElementType : std::uint8_t
{
    Static,
    Freeze,
    Burn,

    Count
};

enum class ElementMechanism : std::uint8_t
{
    Infusion,
    Nova,

    Count
};

class Pickup
{
  public:
    Vector2 position{};
    int value{};
    PickupType type{};
    ElementType element{};
    ElementMechanism mechanism{};
    bool active{};
    float lifetime{};
    float maxLifetime{};
    float pull = 0;      // 0..1 magnet ramp: eases the flight in and out
    bool homing = false; // Magnet Pulse: flies to the ship from anywhere
};

constexpr std::array<std::string_view, static_cast<size_t>(ElementType::Count)> elementNames{
    "Static", "Freeze", "Burn"};

constexpr std::array<Color, static_cast<size_t>(ElementType::Count)> elementColors{
    Palette::ElementStatic, Palette::ElementFreeze, Palette::ElementBurn};

constexpr std::array<std::string_view, static_cast<size_t>(ElementMechanism::Count)>
    elementMechanismNames{"Infusion", "Nova"};

struct PickupCatalogEntry
{
    PickupType type;
    ElementType element;
    ElementMechanism mechanism;
    std::string_view name;
};

constexpr std::array<PickupCatalogEntry, 13> pickupCatalog{
    PickupCatalogEntry{PickupType::LifeOrb, ElementType::Static, ElementMechanism::Infusion,
                       "Life Orb"},
    PickupCatalogEntry{PickupType::Shield, ElementType::Static, ElementMechanism::Infusion,
                       "Shield"},
    PickupCatalogEntry{PickupType::Regen, ElementType::Static, ElementMechanism::Infusion, "Regen"},
    PickupCatalogEntry{PickupType::MagnetPulse, ElementType::Static, ElementMechanism::Infusion,
                       "Magnet Pulse"},
    PickupCatalogEntry{PickupType::Overcharge, ElementType::Static, ElementMechanism::Infusion,
                       "Overcharge"},
    PickupCatalogEntry{PickupType::SecondWind, ElementType::Static, ElementMechanism::Infusion,
                       "Second Wind"},
    PickupCatalogEntry{PickupType::Overdrive, ElementType::Static, ElementMechanism::Infusion,
                       "Overdrive"},
    PickupCatalogEntry{PickupType::Elemental, ElementType::Static, ElementMechanism::Infusion,
                       "Static Infusion"},
    PickupCatalogEntry{PickupType::Elemental, ElementType::Static, ElementMechanism::Nova,
                       "Static Nova"},
    PickupCatalogEntry{PickupType::Elemental, ElementType::Freeze, ElementMechanism::Infusion,
                       "Freeze Infusion"},
    PickupCatalogEntry{PickupType::Elemental, ElementType::Freeze, ElementMechanism::Nova,
                       "Freeze Nova"},
    PickupCatalogEntry{PickupType::Elemental, ElementType::Burn, ElementMechanism::Infusion,
                       "Burn Infusion"},
    PickupCatalogEntry{PickupType::Elemental, ElementType::Burn, ElementMechanism::Nova,
                       "Burn Nova"},
};

enum class WeaponType : std::uint8_t
{
    Forward,
    Orbit,
    Homing,
    Mine,
    Beam,
    Shock,
    Ricochet,
    FollowerDrone,
    LaserDrone,
    FlakCannon,
    Railgun,
    ChainLightning,
    TurretDeploy,
    Flamethrower,
    Sniper,
    LaserShots,

    Count
};

class Weapon
{
  public:
    WeaponType type{};
    int level{};
    float timer{};
    bool evolved{};
    float flashTimer{};

    bool disabled = false;
};

// A weapon the Hacker switched off; it comes back when the timer runs out.
class WeaponDowngrade
{
  public:
    WeaponType type;
    float timer;
};

enum class SkillType : std::uint8_t
{
    ForwardShot,
    OrbitBlades,
    HomingMissiles,
    MineLayers,
    BeamSweep,
    ShockWave,
    Ricochet,
    FollowerDrone,
    LaserDrone,
    FlakCannon,
    Railgun,
    ChainLightning,
    TurretDeploy,
    Flamethrower,
    Sniper,
    LaserShots,
    Damage,
    Barrier,
    Cooldown,
    PickupRadius,
    MoveSpeed,
    MaxHp,

    Count
};

struct Skill
{
    std::string_view name;
    std::string_view description;
    int maxLevel;
};

constexpr std::array<Skill, static_cast<size_t>(SkillType::Count)> Skills{
    Skill{.name = "Forward Shot",
          .description = "Fires toward your cursor. Levels add damage.",
          .maxLevel = 8},
    Skill{.name = "Orbit Blades",
          .description = "Pulses damage to anything circling you.",
          .maxLevel = 8},
    Skill{.name = "Homing Missiles",
          .description = "Auto-fires at the nearest enemy.",
          .maxLevel = 8},
    Skill{.name = "Mine Layer", .description = "Drops a scattering blast pulse.", .maxLevel = 8},
    Skill{.name = "Beam Sweep",
          .description = "Fires a piercing beam toward your cursor.",
          .maxLevel = 8},
    Skill{.name = "Shockwave",
          .description = "A slow, heavy-hitting pulse around you.",
          .maxLevel = 8},
    Skill{.name = "Ricochet",
          .description = "Single-hit projectiles bounce to extra enemies.",
          .maxLevel = 3},
    Skill{.name = "Follower Drone",
          .description = "A melee drone that orbits and auto-attacks.",
          .maxLevel = 4},
    Skill{.name = "Laser Drone",
          .description = "A ranged drone that beams the nearest enemy.",
          .maxLevel = 4},
    Skill{.name = "Flak Cannon",
          .description = "Forward cone burst with splash on impact.",
          .maxLevel = 3},
    Skill{
        .name = "Railgun", .description = "Slow, high-damage, fully-piercing bolt.", .maxLevel = 3},
    Skill{.name = "Chain Lightning",
          .description = "Arcs between nearby enemies on hit.",
          .maxLevel = 3},
    Skill{.name = "Turret Deploy",
          .description = "Deploys a stationary auto-firing turret.",
          .maxLevel = 3},
    Skill{.name = "Flamethrower", .description = "Continuous forward damage cone.", .maxLevel = 3},
    Skill{.name = "Sniper",
          .description = "Auto-fires a piercing bolt at the farthest enemy.",
          .maxLevel = 3},
    Skill{.name = "Laser Shots",
          .description = "Rapid thin laser bolts toward your cursor. Phase through enemies.",
          .maxLevel = 8},
    Skill{.name = "Warhead Tuning", .description = "+15% damage on all weapons.", .maxLevel = 5},
    Skill{.name = "Barrier Mastery",
          .description = "+shield duration, faster charge regen.",
          .maxLevel = 3},
    Skill{.name = "Overclock", .description = "-10% weapon cooldowns.", .maxLevel = 5},
    Skill{.name = "Tractor Beam", .description = "+20% pickup magnet radius.", .maxLevel = 5},
    Skill{.name = "Thrusters", .description = "+10% move speed.", .maxLevel = 5},
    Skill{.name = "Hull Plating", .description = "+1 max health, fully healed.", .maxLevel = 5},
};

constexpr std::array<SkillType, static_cast<size_t>(WeaponType::Count)> weaponGrantSkill{
    SkillType::ForwardShot,  SkillType::OrbitBlades,   SkillType::HomingMissiles,
    SkillType::MineLayers,   SkillType::BeamSweep,     SkillType::ShockWave,
    SkillType::Ricochet,     SkillType::FollowerDrone, SkillType::LaserDrone,
    SkillType::FlakCannon,   SkillType::Railgun,       SkillType::ChainLightning,
    SkillType::TurretDeploy, SkillType::Flamethrower,  SkillType::Sniper,
    SkillType::LaserShots};

constexpr std::array<SkillType, static_cast<size_t>(WeaponType::Count)> skillLinkedPassive{
    SkillType::Damage,    SkillType::Barrier, SkillType::Cooldown, SkillType::PickupRadius,
    SkillType::MoveSpeed, SkillType::MaxHp,   SkillType::Damage,   SkillType::Damage,
    SkillType::Damage,    SkillType::Damage,  SkillType::Damage,   SkillType::Damage,
    SkillType::Damage,    SkillType::Damage,  SkillType::Damage,   SkillType::MoveSpeed};

constexpr std::array<std::string_view, static_cast<size_t>(WeaponType::Count)> evolvedWeaponName{
    "Photon Cannon", "Aegis Ring",      "Seeker Swarm",   "Cluster Charges", "Beam Sweep",
    "Bulwark Pulse", "Ricochet",        "Follower Drone", "Laser Drone",     "Flak Cannon",
    "Railgun",       "Chain Lightning", "Turret Deploy",  "Flamethrower",    "Sniper",
    "Heavy Lance"};

// A weapon's own colour, a darker tone (its shots and HUD icon), and once evolved a lighter tone,
// used for its shots, its HUD icon and its ship's Nerve burst: Ranger pale gold to pink, Interceptor amber
// to light yellow, Bastion deep teal to light teal, the other weapons deep to pale blue.
constexpr auto weaponColor(WeaponType type) -> Color
{
    switch (type)
    {
    case WeaponType::Forward:
        return Palette::RangerGold;
    case WeaponType::LaserShots:
        return Palette::Amber;
    case WeaponType::Orbit:
        return Palette::Teal;
    default:
        return Palette::ShieldDeep;
    }
}

constexpr auto evolvedWeaponColor(WeaponType type) -> Color
{
    switch (type)
    {
    case WeaponType::Forward:
        return Palette::Pink;
    case WeaponType::LaserShots:
        return Palette::YellowLight;
    case WeaponType::Orbit:
        return Palette::TealLight;
    default:
        return Palette::ShieldLight;
    }
}

// Which weapons have an evolution at all. Beam lost its (Lance Sweep) when Laser Shots replaced it
// as the Interceptor's default; the amplifier weapons never had one.
constexpr std::array<bool, static_cast<size_t>(WeaponType::Count)> weaponEvolves{
    true,  true,  true,  true,  false, true,  false, false,
    false, false, false, false, false, false, false, true};

// Ascension passives: offered at level-up once every skill is capped. Tied to no weapon; each
// one is a trade. Stacks have diminishing weight (see ascension() in update_pickups.cpp).
enum class AscensionType : std::uint8_t
{
    GlassCore,
    HeavyRounds,
    Thrusters,
    Hoarder,
    Bulwark,
    NerveJunkie,
    Bounty,

    Count
};

struct Ascension
{
    std::string_view name;
    std::string_view description;
    int maxStacks; // 0 = endless
};

constexpr std::array<Ascension, static_cast<size_t>(AscensionType::Count)> ascensions{
    Ascension{.name = "Glass Core", .description = "+15% damage.  Cost: -1 max health.", .maxStacks = 0},
    Ascension{.name = "Heavy Rounds", .description = "+20% damage.  Cost: weapons fire 10% slower.", .maxStacks = 0},
    Ascension{.name = "Overclocked Thrusters",
              .description = "+10% move speed.  Cost: charges refill 15% slower.",
              .maxStacks = 0},
    Ascension{.name = "Hoarder",
              .description = "+25% magnet radius, pickups last longer.  Cost: -5% damage.",
              .maxStacks = 0},
    Ascension{.name = "Bulwark", .description = "+1 shield slot, filled.  Cost: -10% move speed.", .maxStacks = 3},
    Ascension{.name = "Nerve Junkie",
              .description = "Kills fill Nerve 50% faster.  Cost: every hit hurts 1 more.",
              .maxStacks = 1}, // +1 on a 1-damage hit already doubles it
    Ascension{.name = "Bounty", .description = "+20% XP.  Cost: enemies move 10% faster.", .maxStacks = 0},
};

enum class ChoiceType : std::uint8_t
{
    Skill,
    Evolve,
    Pickup,
    Ascension
};

struct LevelUpChoice
{
    ChoiceType type = ChoiceType::Skill;
    SkillType skill = SkillType::ForwardShot;
    std::optional<WeaponType> weapon = std::nullopt;
    PickupType pickupType = PickupType::Regen;
    ElementType element = ElementType::Static;
    ElementMechanism mechanism = ElementMechanism::Infusion;
    AscensionType ascension = AscensionType::GlassCore;
};

enum class DamageSource : std::uint8_t
{
    Forward,
    Orbit,
    Homing,
    Mine,
    Beam,
    Shock,
    Dash,
    Nerve,
    Elemental,
    FollowerDrone,
    LaserDrone,
    FlakCannon,
    Railgun,
    ChainLightning,
    TurretDeploy,
    Flamethrower,
    Sniper,
    LaserShots,

    Count
};

constexpr std::array<std::string_view, static_cast<size_t>(DamageSource::Count)> damageSourceNames{
    "Forward", "Orbit",           "Homing",        "Mine",           "Beam",        "Shock",
    "Dash",    "Nerve",           "Elemental",     "Follower Drone", "Laser Drone", "Flak Cannon",
    "Railgun", "Chain Lightning", "Turret Deploy", "Flamethrower",   "Sniper",      "Laser Shots"};

struct DamageMeter
{
    std::array<int32_t, static_cast<size_t>(DamageSource::Count)> bySource{};
    int32_t total = 0;
};
