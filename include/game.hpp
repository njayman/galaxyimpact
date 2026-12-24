#pragma once

#include "achievements.hpp"
#include "bestiary.hpp"
#include "entities/boss.hpp"
#include "entities/enemy.hpp"
#include "entities/item.hpp"
#include "entities/player.hpp"
#include "entities/space.hpp"
#include "highscore.hpp"
#include "punctum_infall.hpp"
#include "raylib.h"
#include "rendertarget.hpp"
#include "settings.hpp"
#include "sound.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace GameConstants
{
const float arenaHalf = 20000;
// The arena edge is a wall of gas: past wallInner the player loses wallTickDamage every wallTick.
const float wallInner = arenaHalf - 450;
const float wallTick = 0.3F;
const int32_t wallTickDamage = 1;
const float waveDuration = 25;
const std::string highScoreFile = "highscore.txt";

constexpr int pixelScale = 1;

constexpr int defaultWindowWidth = 1920;
constexpr int defaultWindowHeight = 1080;

}

enum class QtePrompt : std::uint8_t
{
    None,
    Up,
    Left,
    Right,
    Down,
    Shield,
    Dash,
    Parry, // shield + dash
    Nerve,
    Mash // nerve, repeatedly, to fill a bar
};

// First-run tutorial (src/tutorial.cpp): scripted, frozen on a dialog until the player acts.
enum class TutorialStep : std::uint8_t
{
    Welcome,
    Move,
    Rocks,
    Shoot,
    Level,
    Upgrade,
    Pickup,
    Shield,
    Dash,
    Parry,
    Dodge,
    Nerve,
    Qte,
    Boss,
    BossQte, // it rams: the prompts of a Boss QTE
    BossEnd,
    Taken    // cutscene: the tentacle takes the ship, and the run begins
};

// A hole in space the tutorial's enemies come out of.
struct TutorialTear
{
    Vector2 at{};
    float radius = 0;
    float life = 0;
    float age = 0;
};

// The launch, before the tutorial (src/story.cpp).
struct StoryState
{
    float timer = 0;
    Vector2 home{};       // where the tutorial will find the ship
    float shipRadius = 0; // its real size: the scenes draw it bigger
};

struct TutorialState
{
    bool active = false;
    bool dialog = true; // frozen on the step's dialog until the player continues
    TutorialStep step = TutorialStep::Welcome;
    float timer = 0;      // seconds since the step's action began
    Vector2 start{};      // where the Move step measures from, a tear opened, or the ship was taken
    uint32_t targetId = 0; // the enemy the Shoot, Dodge and Qte steps wait on
    int32_t startLevel = 0;
    float spawnCooldown = 0;
    float qteRetry = 0;
    bool droneOut = false; // a Level step drone is alive; its death grants the level
    bool prevShield = false; // edge detection: an action needs a fresh press, not a held one
    bool prevDash = false;
    bool prevCombo = false;
    bool prevLunge = false; // Dodge step: the Charger was mid-lunge last frame
    bool lungeHit = false;  // and touched the ship during it
    bool prevNerveCharge = false;
    bool completed = false; // the action is done; the next dialog waits for the ship to settle
    float settle = 0;
    Vector2 home{};       // where it began: Earth stays behind it
    float arrival = 0;    // something is coming out of a tear: its dialog waits
    float spoken = 0;     // seconds into the dialog
    int32_t startScore = 0;
    float shipRadius = 0; // Taken: its size, while the hole shrinks it
    std::array<TutorialTear, 3> tears{};
    size_t nextTear = 0;
};

enum class GameState : std::uint8_t
{
    TITLE,
    SHIP_SELECT,
    GAMEPLAY,
    PAUSED,
    GAME_OVER,
    LEVEL_UP,
    SETTINGS,
    ACHIEVEMENTS,
    BESTIARY,
    SKILL_TREE,
    WEAPON_GALLERY, // sandbox: every weapon's shots, base and evolved
    SANDBOX_MENU,
    STORY, // the launch from Earth
    ENDING
};

// A normal virtual stick: springs back to center on release.
struct TouchStick
{
    int32_t touchId = -1;
    Vector2 offset{};   // live offset from the fixed anchor, |offset| <= radius
    Vector2 axis{};     // offset scaled to [-1,1], deadzone applied and rescaled
};

// A simple circular press/hold button.
struct TouchButton
{
    int32_t touchId = -1;
    bool down = false;
    bool pressed = false;
};

struct TouchControls
{
    bool hasEverTouched = false;
    bool visible = false;

    TouchStick moveStick;
    TouchStick aimStick;
    Vector2 aimDir{.x = 0, .y = -1};

    // Dash/shield/combo are each a 3-band kite split top=shield,
    // middle=combo, bottom=dash, duplicated on both sides of the screen so
    // either thumb can reach any of the three. Combo is its own dedicated
    // touch (simultaneous two-finger presses on one capsule turned out
    // unreliable to land on separate halves), and just ORs into both
    // dash/shield being pressed, same as any dash+shield overlap.
    TouchButton leftShield;
    TouchButton leftCombo;
    TouchButton leftDash;
    TouchButton rightShield;
    TouchButton rightCombo;
    TouchButton rightDash;
    TouchButton nerve;
    TouchButton pause;
};

// raylib aliases touch to MOUSE_BUTTON_LEFT/GetMousePosition() outside
// gameplay (see TouchControls), which is what makes tapping menu buttons
// already work on touch for free. Menu hover previews (tooltips) don't have
// a touch equivalent though, since touch has no "point without pressing"
// gesture - this tracks press duration/drift so hover-driven UI can treat a
// held press (tap-and-hold) as hover, while a quick tap still acts as a
// click. Works for desktop mouse too: a plain mouse hover (button up) always
// counts, unchanged from before.
struct PointerHold
{
    Vector2 position{};
    Vector2 pressStartPos{};
    float pressStartTime = 0;
    bool isHold = false;
    bool releasedAsTap = false;
};

// Vertical scroll for a screen whose content height isn't known until it's
// actually drawn (Bestiary's section count depends on window width). Draw
// writes maxOffset from what it just measured; update reads/clamps it next
// frame. A 1-frame lag on the clamp bound is imperceptible.
struct ContentScroll
{
    float offset = 0;
    float maxOffset = 0;
};

struct GameResources
{
    int screenWidth{};
    int screenHeight{};
    int windowWidth{};
    int windowHeight{};
    float renderScale{1.0F};
    RenderTarget worldTarget;
    RenderTarget pixelTarget;
    Font font{};
    Sounds sounds{};
    BgmLayers bgm;
    Settings settings;
    std::vector<int32_t> highScores;
    std::shared_ptr<highscore::Repository> highScoreRepo;
    Achievements achievements;
    Bestiary bestiary;
};

// Rustbloom's Biome Hazard: a ground patch that blooms where something died and slowly spreads.
// Slagmaw Magma Ram leaves these along its charge; standing in one burns.
struct MagmaPool
{
    Vector2 position;
    float life;
};

struct RustPatch
{
    Vector2 position;
    float radius;
    float age;      // harmless outline until rustPatchRipenTime
    float budTimer; // counts down while full grown, then buds a neighbour
    float seed;
    bool active;
};

// What the minimal HUD remembers between frames (docs/design/ui.md).
struct HudState
{
    float calmTimer = 0;     // seconds since the vitals last changed; they dim when calm
    float lastHealth = -1;
    float hitFlashTimer = 0; // the segments just lost flash white
    float hitFrom = 0;       // health before the hit
    int32_t lastCharges = -1;
    bool lastNerveReady = false;
    int32_t biome = -1;
    float biomeTimer = 0; // biome name showing under the score
};

// A Rustbloom tendril the ship has hooked: it stretches with the ship, then snaps back on a spring.
struct TendrilPull
{
    Vector2 offset{}; // displacement of the hooked point
    Vector2 vel{};
    float at = 0.5F;  // where along the tendril it was hooked, 0..1
    bool hooked = false;
    float cellX = 0;  // its pod's cell (layer coordinates)
    float cellY = 0;
};

// The ship breaking apart in a black hole's core. Drawn from the progress alone: the hull's own
// triangles tear loose, circle the core and are swallowed (see blackHoleBreakWarp in draw_world.cpp).
struct ShipBreakup
{
    bool active = false;
    float timer = 0;
    float angle = 0; // the ship's facing when it broke
};

// The ending's light-speed chase (boss_banished_chase.cpp).
enum class ChasePhase : std::uint8_t
{
    none,
    jump,      // cutscene: it bolts, the ship follows
    fight,
    lastStand, // cutscene: its biggest beam against the ship's nerve
    answer,    // the beam comes: shield dash
    strike,    // through the beam
    drag       // through everything else
};

struct ChaseBeam
{
    enum Kind : std::uint8_t
    {
        none,
        eye,   // from its eye, straight back
        arm,   // from the tip of a tentacle
        portal // down or up out of a portal
    };
    int32_t kind = none;
    Vector2 from{};
    Vector2 to{};
    float half = 0;
    float tell = 0; // seconds of warning left
    float tellMax = 1;
    float fire = 0; // seconds of beam left
};

// A portal that throws an enemy.
struct ChaseThrow
{
    Vector2 at{};
    Vector2 dir{};
    float timer = -99; // to the throw; below 0 it is shutting
    int32_t enemyKind = 0;
};

// A dead planet or a wreck in the way of the drag.
struct ChaseWreck
{
    bool ship = false;
    float seed = 0;
    float y = 0;
    float size = 0;  // radius, or hull length
    float hitAt = 0; // seconds into the drag
    bool broken = false;
};

struct BanishedChase
{
    ChasePhase phase = ChasePhase::none;
    float timer = 0;    // seconds in this phase
    Vector2 origin{};   // the middle of the view once it has settled; nothing really travels
    Vector2 camera{};
    float zoom = 1;
    Vector2 aim{.x = 1, .y = 0}; // the ship's facing: not the player's to change
    float speed = 0;    // 0 still, 1 light speed, more in the drag
    float scroll = 0;   // how far the backdrop has streamed
    float space = 0;    // 0 the realm .. 1 open space
    float flow = 0;     // 0 its tentacles hang round it .. 1 they stream behind it
    Vector2 shipFrom{};
    Vector2 bossFrom{};
    // the fight
    int32_t attack = -1; // the last one, never repeated
    int32_t repeats = 0;
    float rest = 0;
    float bleed = 0;
    std::array<ChaseBeam, 6> beams{};
    std::array<ChaseThrow, 10> throws{};
    // the end
    float charge = 0;    // 0..1, its last beam
    float beamReach = 0; // 0..1, how near the ship that beam has come
    float beamFade = 0;  // it landed, and dies away
    bool held = false;
    bool ready = false;
    float bend = 0;
    float burn = 0;
    float shed = 0;
    float white = 0;
    std::array<ChaseWreck, 12> wrecks{};
};

struct GameplayState // NOLINT(clang-analyzer-optin.performance.Padding): fields grouped by topic; reordering only saves bytes
{
    Player player;
    std::vector<Boss> bosses;
    std::vector<Bullet> bullets;
    std::vector<Asteroid> asteroids;
    std::vector<BossProjectile> bossProjectiles;
    std::vector<Enemy> enemies;
    uint32_t nextEnemyId = 0;
    std::vector<EliteHazard> eliteHazards;
    float eliteHazardSpawnTimer{};
    std::vector<Pickup> pickups;
    std::vector<Mine> mines;
    std::vector<OrbitBladeProjectile> orbitBladeProjectiles;
    std::vector<OrbitBladeProjectile> nerveBallProjectiles;
    std::vector<NerveSpiralProjectile> nerveSpiralProjectiles;
    std::vector<Weapon> weapons;
    std::array<int, static_cast<size_t>(SkillType::Count)> skillLevels{};
    std::vector<LevelUpChoice> pendingChoices;
    std::array<int, static_cast<size_t>(AscensionType::Count)> ascensionStacks{};
    DamageMeter damageMeter;
    DamageMeter damageMeterDisplay;
    float damageMeterHoldTimer{};
    std::vector<BossDeathShockwave> bossDeathShockwaves;
    std::vector<GasHazard> gasHazards;
    TacticTracker tactics;
    BlackHole blackhole;
    std::vector<BlackHoleDustParticle> blackHoleDust;
    ShipBreakup shipBreakup;
    Wormhole wormhole{};
    std::vector<Star> stars;
    std::vector<BgParticle> bgParticles;
    std::vector<Star> borderStars;
    std::vector<GasCloud> gasClouds;
    std::vector<Particle> deathParticles;
    std::vector<Particle> chainBlasts; // Chain Reaction: killed enemies about to go off; life is the fuse
    std::vector<Particle> dashBlasts; // markers along the dash path; life is the fuse
    std::vector<Particle> enemyBombs; // Bomber drops; life is the fuse
    std::vector<Particle> flameParticles;
    std::vector<Particle> blastRings; // shock rings thrown out by radial bursts; radius is the reach
    PunctumInfall punctumInfall;
    float nerveStormTimer = 0; // Interceptor's Laser Storm: seconds of barrage left
    float nerveStormEmit = 0;  // streaks owed this frame
    std::unordered_map<int64_t, float> podJiggle; // Rustbloom bloom pods the ship has brushed: cell key -> wobble energy
    std::unordered_map<int64_t, TendrilPull> tendrilPull; // pod cell key * 2 + (0 right, 1 down)
    float flamethrowerCycle = 0; // time into the Flamethrower's burst + charge cycle
    float flamethrowerEmit = 0;  // fractional jet particles owed
    float flamethrowerSteps = 0; // fractional damage steps owed (see fixedSteps)
    std::vector<DamageNumber> damageNumbers;
    std::optional<WeaponDowngrade> weaponDowngrade;
    std::vector<FollowerDrone> followerDrones;
    std::vector<LaserDrone> laserDrones;
    std::vector<Turret> turrets;
    std::vector<ChainLightningBolt> chainLightningBolts;
    std::vector<ChainLightningBolt> sniperShots;
    int32_t sniperEventPhase = 0; // 0 idle, 1 dodge tell, 2 live line, 3 counter window
    float sniperEventTimer = 0;
    float sniperEventCooldown = 0;
    int32_t sniperEventEnemyId = -1;
    Vector2 sniperEventStart{};
    Vector2 sniperEventEnd{};
    Vector2 sniperEventPlayerStart{};
    // Boss QTE cutscene (see qte.cpp): while qteBossId >= 0 the player only answers prompts.
    int32_t qteBossId = -1;
    int32_t qteEnemyId = -1; // a Sniper's shot QTE (no 20 s gap, see sniperQteGap)
    bool qteChainLive = false; // false until the first correct answer: wrong presses are ignored
    // QTE finisher: the ship turns on the enemy, charges and fires. 0 none, 1 turn, 2 charge, 3 shot.
    int32_t qteFinisherPhase = 0;
    float qteFinisherCharge = 0; // share of the target boss's max health the finisher deals
    float qteFinisherTimer = 0;
    Vector2 qteAimDir{}; // ship facing while the finisher or a strike runs, or while qteAimHeld
    bool qteAimHeld = false; // a cutscene has the ship: the mouse does not turn it
    float qteAimRelease = 0; // handed back: seconds left of turning to the mouse again
    bool qteStrike = false; // the ship is ramming its target: it faces qteAimDir and the world runs at full speed
    Vector2 qteFinisherTarget{};
    float finisherFxTimer = 0; // after the finisher lands: the beam fades and shockwaves spread
    Vector2 finisherFxFrom{};
    Vector2 finisherFxTo{};
    QtePrompt qtePrompt = QtePrompt::None;
    float qteTimer = 0;    // time left on the current prompt / beat
    float qteTimerMax = 0; // full length of the current prompt, for the HUD timer
    float qteActionTimer = 0;
    Vector2 qteActionVelocity{};
    Vector2 qteThreatDir{}; // incoming threat's travel direction, for the HUD edge marker
    int32_t qteStickDir = 0; // last touch-stick cardinal, for flick edge detection
    int32_t qteMashCount = 0;  // presses landed on the current Mash prompt
    int32_t qteMashTarget = 0; // presses that fill the Mash bar
    // Minimum gap before the same Boss QTE may start again, per kind (QteKind), so one boss's
    // QTEs don't lock out its others.
    std::array<float, 7> qteCooldowns{}; // one per QteKind
    int32_t qteKind = -1; // kind of the running Boss QTE
    float asteroidSpawnTimer{};
    float enemySpawnTimer{};
    float solarForgeHeatMeter{};
    float solarForgeHeatTickTimer{};
    float ricochetSpawnTimer = 0;
    float dasherSpawnCooldown = 0;
    float specialSpawnCooldown = 0;
    float ricochetRelayDelay = 0;
    bool ricochetFired = false;          // a relay bullet is in flight
    uint32_t ricochetShooterId = 0;      // strafer the bullet leaves from
    uint32_t ricochetCatcherId = 0;      // strafer it flies to (glides to the far side of the ship)
    Vector2 solarForgeGelWobble{};    // offset of the gel round the ship (spring)
    Vector2 solarForgeGelWobbleVel{};
    float solarForgeGelPocket = 0;    // 0..1, how far the gel has parted round the ship
    bool solarForgeInGel = false;
    float organicMergeTimer{};
    int xp{};
    int level{};
    int xpToNext{};
    int waveNumber{};
    float waveTimer{};
    int bossSpawnCount{};
    float runTime{};
    int score{};
    bool scoreRecorded{};
    float shakeTimer{};
    float shakeDuration{};
    float shakeIntensity{};
    float hitPauseTimer{};
    std::string achievementToast;
    HudState hud;
    float achievementToastTimer{};
    float punctumThunderTimer{};
    float punctumThunderFlashTimer{};
    Vector2 punctumThunderBoltOrigin{};
    float punctumThunderBoltSeed{};
    float backdropSeed{}; // per-run variety for biome backdrops
    float debrisSquallTimer{};
    int32_t debrisSquallPhase{}; // 0 idle, 1 edge warning, 2 rocks sweeping
    float debrisSquallPhaseTimer{};
    Vector2 debrisSquallCenter{};
    float debrisSquallAngle{}; // direction the squall sweeps, radians, random per squall
    float debrisSquallFront{};
    float debrisSquallEnemyTickTimer{};
    uint64_t debrisSquallBrokenMask{}; // bit per rock shot this sweep
    std::vector<RustPatch> rustPatches;
    std::vector<MagmaPool> magmaPools;
    float magmaPoolTick = 0;
    float rustPatchTickTimer{};
    float shieldDashShakeCooldownTimer{};
    bool punctumTrapActive{};
    bool inBanishedRealm{};

    int32_t bossCutscenePhase{};
    float bossCutsceneTimer{};
    Vector2 krakenFleePos{};

    float endingTimer{};
    float fadeIn{}; // seconds left of a run's opening from black
    BanishedChase chase;

};

struct Game
{
    Game() = default;
    Game(const Game&) = delete;
    auto operator=(const Game&) -> Game& = delete;
    Game(Game&&) = default;
    auto operator=(Game&&) -> Game& = default;
    ~Game() = default;

    GameState state{};
    int menuIndex{};
    // Screen transitions (see updateTransitions in draw.cpp).
    GameState drawnState{}; // the state the last frame was drawn in
    float stateAge = 0;     // seconds since the state changed
    float closeTimer = 0;   // iris closing back into the ship after a menu over gameplay
    Vector2 irisAnchor{};   // window coords the iris grows from
    int menuIndexDrawn = 0; // selector change detection
    float menuIndexAge = 0;
    float qteAge = 0; // seconds since the current Boss QTE began
    GameState settingsReturnState{};
    TutorialState tutorial;
    StoryState story;
    bool resetArmed = false; // Settings: Reset Progress was pressed once
    bool sandbox{};
    bool autoplay = false; // --autoplay: a bot plays the sandbox (see updateAutoplayBot)
    float autoplayTime = 0;
    float autoplaySeconds = 120.0F; // --autoplay-seconds: how long the bot plays
    uint32_t autoplaySeed = 0;      // --seed: RNG seed, echoed when an invariant fails
    int sandboxKindIndex{};
    bool sandboxDeathEnabled{};
    int sandboxBossAttackIndex{};
    int sandboxBossPatternIndex{};
    bool sandboxBossNoDeath{};
    int sandboxPickupIndex{};
    bool sandboxNaturalSpawnEnabled{};
    bool sandboxKillBoxArmed{};
    float sandboxKillBoxTimer{};

    bool sandboxBrowserMode{};
    int browserCategoryIndex{};
    int browserBossTypeIndex{};
    int browserWeaponIndex{};
    int browserShipIndex{};
    int browserParticleIndex{};

    GameResources resources;
    GameplayState run;
    TouchControls touch;
    PointerHold pointerHold;
    ContentScroll achievementsScroll;
    ContentScroll bestiaryScroll;
    int32_t skillTreeSelected = 0;
    int32_t skillTreePopNode = -1; // the node just bought, popping
    float skillTreePopTimer = 0;
    float skillTreeHold = 0; // seconds the unlock has been held
};

auto InitGame() -> Game;

void resetRun(Game& game);

void toggleFullscreen(Game& game);

void syncScreenSize(Game& game);
