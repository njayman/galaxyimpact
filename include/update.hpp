#pragma once

#include "entities/boss.hpp"
#include "entities/enemy.hpp"
#include "entities/item.hpp"
#include "game.hpp"
#include "raylib.h"
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace UpdateConstants
{
constexpr float nerveMax = 100;
constexpr float chargeRegenTime = 3.0;
constexpr int32_t maxCharges = 2;
constexpr float slamDuration = 1.6F;
constexpr float bossDeathShockwaveDuration = 3.0F;
constexpr float shipBreakupDuration = 1.3F; // seconds from the hull tearing to the last piece swallowed
constexpr float zoneCloudLife = 6.0F;  // one piece of a Zone wall, warning included
constexpr float zoneCloudTell = 0.6F;  // the warning: it cannot hurt yet
constexpr float zoneCloudClose = 0.4F; // it shrinks away at the end
constexpr float shockFlashDuration = 0.4F;
constexpr float waveEnemyScalePerWave = 0.035F;

constexpr float playerConstantPerLevel = 0.02F;

constexpr float waveEnemyScalePerLevel = 0.03F;
constexpr float pickupExpiryWarning = 2.5F;
constexpr float shockwaveStompRadius = 220;
constexpr float shockwaveStompDuration = 0.5F;
constexpr float shieldCooldownDuration = 2.0F;
constexpr int maxEnemies = 200;
constexpr float enemyChargeDashDuration = 0.4F;
constexpr float enemyChargeDashSpeedMult = 14.0F;
constexpr float enemyChargeOvershoot = 160.0F; // charges this far past where the player was
constexpr float frameScale = 60.0F;
// Whole 1/60 s steps owed this frame, so per-step integer effects run at the same rate at any FPS.
constexpr auto fixedSteps(float& owed, float deltaTime) -> int32_t
{
    owed += deltaTime * frameScale;
    const auto steps = static_cast<int32_t>(owed + 0.001F); // tolerance: a 60 FPS frame is one step
    owed -= static_cast<float>(steps);
    return steps;
}
constexpr auto fixedStepsPerSecond(int32_t fps) -> int32_t
{
    float owed = 0;
    int32_t total = 0;
    for (int32_t i = 0; i < fps; i++)
    {
        total += fixedSteps(owed, 1.0F / static_cast<float>(fps));
    }
    return total;
}
static_assert(fixedStepsPerSecond(20) == 60 && fixedStepsPerSecond(60) == 60 &&
              fixedStepsPerSecond(120) == 60 && fixedStepsPerSecond(240) == 60);
constexpr float hitFlashDuration = 0.12F;
constexpr float nerveBurstWindup = 0.35F;
constexpr float beltbreakerPlateHealthPerTier = 220.0F;
// Boss QTE cutscene (qte.cpp)
constexpr float qteSlowMult = 0.04F;       // world time scale while a QTE cutscene runs
constexpr float qteAimReleaseTime = 0.3F; // the ship turns back to the mouse after a cutscene
constexpr float qteActionDuration = 0.18F; // ship's reaction animation
constexpr float qteDodgeDistance = 150.0F;
constexpr float qteDashDistance = 260.0F;
constexpr float qteParryLunge = 90.0F;
constexpr float qteNerveGain = 10.0F; // nerve per answered prompt
constexpr int32_t qteParryChance = 15;
constexpr int32_t qteDashChance = 15;
constexpr int32_t qteShieldChance = 15;
constexpr float qteMinGap = 20.0F; // shared rule: at least this long between Boss QTEs
constexpr float qteDamageMult = 3.0F; // shared rule: every hit on an enemy or boss during a QTE
constexpr float qteFinisherTurn = 0.22F;
constexpr float qteFinisherCharge = 0.5F;
constexpr float qteFinisherShot = 0.32F;
constexpr float qteFinisherFx = 0.6F; // afterglow once the shot lands
// A clean Boss QTE chain ends in the finisher shot; each answer charges it by this share of the
// boss's max health (then tripled by qteDamageMult): that shot is the QTE's big payoff.
constexpr float qteFinisherChargeAnswer = 0.02F;
constexpr float qteFinisherChargeParry = 0.05F;
constexpr float qteFinisherChargeNerve = 0.10F;
constexpr float qteFinisherChargeMash = 0.03F;
constexpr float qteStunWindow = 3.0F;      // generic boss after a clean Rush: no moves, +50% damage
constexpr float qteStunDamageMult = 1.5F;
// Beltbreaker plate rush
constexpr float beltbreakerPlateRushCueDuration = 0.6F;
constexpr float beltbreakerPlateRushOffscreenMargin = 140.0F;
constexpr float beltbreakerPlateRushOffscreenSpeed = 1800.0F;
constexpr float beltbreakerPlateRushPromptDuration = 0.9F; // plate arrives exactly at timeout
constexpr float beltbreakerPlateRushHitRadius = 44.0F;
constexpr float beltbreakerRushBeat = 0.35F; // pause between attacks
constexpr float beltbreakerRushLooseLingerTime = 0.7F; // missed plate's live dash before returning
constexpr int32_t beltbreakerRushAttacks = 8;
constexpr float beltbreakerRushMinAngleChange = 70.0F; // each attack comes from a new side
constexpr float beltbreakerRushShieldDamageFrac = 0.05F;
constexpr float beltbreakerRushParryDamageFrac = 0.15F;
constexpr float beltbreakerRushNerveDamageFrac = 0.35F;
constexpr float beltbreakerRushStagger = 1.0F;
constexpr float beltbreakerPunishWindow = 3.0F;     // clean clear: exposed core
constexpr float beltbreakerPunishDamageMult = 1.5F; // stacks with the 2.5x dash bonus
// Wreckworm constrict
constexpr float wreckwormConstrictCatchBand = 48.0F; // ring this close outside the player catches them
constexpr float wreckwormConstrictHoldMargin = 0.05F; // keeps the coil shut while the cutscene runs
constexpr float wreckwormConstrictMashDuration = 2.6F;
constexpr int32_t wreckwormConstrictMashPresses = 8; // about 3 a second, leaving room to react
constexpr float wreckwormConstrictMashBeat = 0.6F; // lets a mash settle before the first strike
constexpr int32_t wreckwormConstrictStrikes = 8;
constexpr float wreckwormConstrictStrikeWindow = 0.8F; // segment arrives exactly at timeout
constexpr float wreckwormConstrictBeat = 0.35F;
constexpr int32_t wreckwormConstrictParryChance = 20;
constexpr float wreckwormConstrictLungeRear = 120.0F; // a striking segment rears out this far first
constexpr float wreckwormConstrictLungeRearFrac = 0.4F;
constexpr int32_t wreckwormConstrictCrushDamage = 2; // as heavy as a plate dash or ring crush
constexpr float wreckwormPunishWindow = 3.0F; // clean clear: stunned head
constexpr float wreckwormPunishDamageMult = 1.5F;
// Slagmaw Swallowed: Devour drags the player into the maw
constexpr float slagmawSwallowMashDuration = 2.6F;
constexpr int32_t slagmawSwallowMashPresses = 8;
constexpr float slagmawSwallowMashBeat = 0.5F;
constexpr int32_t slagmawSwallowPrompts = 9;
constexpr float slagmawSwallowPromptWindow = 0.7F;
constexpr float slagmawSwallowBeat = 0.3F;
constexpr int32_t slagmawSwallowParryChance = 25;
constexpr int32_t slagmawSwallowBurnDamage = 2; // fail: spat out with one burn hit
constexpr float slagmawPunishWindow = 3.0F;     // clean clear: Slagmaw chokes
constexpr float slagmawPunishDamageMult = 1.5F;
// Kraken Snatch and Dragged Under
constexpr int32_t krakenSnatchCooldownMin = 8; // seconds, rolled per Snatch
constexpr int32_t krakenSnatchCooldownMax = 10;
constexpr float krakenSnatchHold = 0.8F; // Feeding Strike: plain grab inside the QTE gap
constexpr float krakenDragMashDuration = 2.6F;
constexpr int32_t krakenDragMashPresses = 8;
constexpr float krakenDragMashBeat = 0.5F;
constexpr int32_t krakenDragPrompts = 11;
constexpr int32_t krakenDragPromptsPerPortal = 4; // the ship is hauled through a new portal this often
constexpr float krakenDragPromptWindow = 0.6F;
constexpr float krakenDragBeat = 0.3F;
constexpr int32_t krakenDragParryChance = 30;
// Banished: an ordinary grab's short hold
constexpr float banishedPlainGrabHold = 0.8F;
// Rush QTE: a dodge chain as a charging boss passes (Wreckworm Burrow Charge and Dash Rush, any
// other boss's ChargeDash while enraged)
constexpr float rushQteTriggerDist = 340.0F; // head this close and closing starts it
constexpr float rushQteCrawlSpeed = 420.0F;  // head's real-time crawl, so it passes the ship
constexpr int32_t rushQtePrompts = 3;
constexpr float rushQtePromptWindow = 0.8F;
constexpr float rushQteBeat = 0.3F;
constexpr int32_t rushQteParryChance = 20;

constexpr auto beltbreakerShieldedDuration(int32_t plateCount) -> float
{
    return 12.0F + static_cast<float>(plateCount - 4) * 2.0F;
}
}

struct WaveHitResult
{
    bool resolved;
    bool hit;
};

void triggerShake(Game& game, float intensity, float duration);
void triggerHitPause(Game& game, float duration);
void triggerBossShieldDashShake(Game& game);
void triggerPlayerHitShake(GameplayState& run, float intensity, float duration);
void duckBGM(Game& game);
auto updateTitle(Game& game) -> bool;
auto updateShipSelect(Game& game) -> bool;
auto updatePaused(Game& game) -> bool;
auto updateGameOver(Game& game) -> bool;
auto updateEnding(Game& game, float deltaTime) -> bool;
void tryComboRefund(GameplayState& run);
auto chunkDuration(const GameplayState& run) -> float;
auto dashChunkDuration(const GameplayState& run) -> float;
auto updateLevelUp(Game& game) -> bool;
void playMenuSounds(Game& game, int32_t newIndex, bool confirmed);
void playSFX(Game& game, Sound sound);
auto updateSettings(Game& game) -> bool;
void cycleResolution(Game& game, int32_t dir);
void cycleFPS(Game& game, int32_t dir);
void cycleHudScale(Game& game, int32_t dir);
void gainNerve(GameplayState& run);
void updateNerve(Game& game, float deltaTime);
void updateNerveBurstInput(Game& game);
void fireNerveBurst(Game& game);
void fireNerveLaserStorm(Game& game);
void fireNerveBladeTornado(Game& game);
void fireNerveBall(Game& game);
void sniperLineHit(Game& game, Vector2 start, Vector2 end, int32_t dmg);
void updateDashBlasts(Game& game, float deltaTime);
void updateSniperShots(GameplayState& run, float deltaTime);
auto hackRayEnd(const Enemy& enemy) -> Vector2;
void updateOrbitBladeContact(Game& game, float deltaTime);
void updateOrbitBladeLaunch(Game& game, float deltaTime);
void updatePiercingProjectiles(Game& game, float deltaTime,
                               std::vector<OrbitBladeProjectile>& projectiles, DamageSource source,
                               bool despawnOnCameraExit);
void updateOrbitBladeProjectiles(Game& game, float deltaTime);
void updateNerveBallProjectiles(Game& game, float deltaTime);
void updateNerveSpiralProjectiles(Game& game, float deltaTime);
void updateBeamContact(Game& game, float deltaTime);
void damagePlayer(Game& game, int32_t amount);
void spawnDeathExplosion(GameplayState& run);
void updateDeathParticles(GameplayState& run, float deltaTime);
auto updateBossCutscene(Game& game, float deltaTime) -> bool;
auto updateBanishedEntryCutscene(Game& game, float deltaTime) -> bool;
void updateGameplay(Game& game, float deltaTime);
auto resolveExpandingWaveHit(GameplayState& run, Vector2 from, float radius,
                             bool allowDash) -> WaveHitResult;
void updateBossDeathShockwave(Game& game, float deltaTime);
void updatePlayerMovement(Game& game, float deltaTime);
void updateShieldAndBarrier(GameplayState& run, float deltaTime);
void updateAbilityCharges(Game& game, float deltaTime);

struct TouchLayout
{
    Vector2 moveStickAnchor;
    Vector2 aimStickAnchor;
    float stickRadius;
    Vector2 nerveCenter;
    float nerveRadius;
    Vector2 pauseCenter;
    float pauseRadius;
    // Each cluster is 3 separate chamfered-corner button panels - shield and
    // dash stacked vertically side by side, combo as a full-height bar next
    // to them - real distinct filled buttons rather than one outlined shape.
    // Draw reads these same rects (as chamfered rectangles) so the rendered
    // shape and its hit-test can't drift apart.
    float buttonChamfer;
    Rectangle leftShieldRect;
    Rectangle leftComboRect;
    Rectangle leftDashRect;
    Rectangle rightShieldRect;
    Rectangle rightComboRect;
    Rectangle rightDashRect;
};

auto touchControlLayout(const Game& game) -> TouchLayout;
void updateTouchControls(Game& game);
// True on an Android build, or once any touch has been seen this session -
// use this (not TouchControls::visible, which is gameplay-only) to pick
// touch- vs desktop-flavored hint text on any screen.
auto touchInputActive(const Game& game) -> bool;
auto settingsRows(const Game& game) -> int32_t;
auto settingsRowSetting(const Game& game, int32_t row) -> int32_t;
auto pausePressed(const Game& game) -> bool;
auto dashPressed(const Game& game) -> bool;
auto dashDown(const Game& game) -> bool;
auto shieldPressed(const Game& game) -> bool;
auto shieldDown(const Game& game) -> bool;
auto nerveDown(const Game& game) -> bool;
auto nervePressed(const Game& game) -> bool;
auto nearestEnemy(const GameplayState& run, Vector2 from) -> std::optional<Vector2>;
auto farthestEnemy(const GameplayState& run, Vector2 from) -> std::optional<Vector2>;
auto nearestEnemyExcluding(const GameplayState& run, Vector2 from,
                           Vector2 exclude) -> std::optional<Vector2>;
auto weaponCooldown(const Game& game, WeaponType kind, int32_t level, bool evolved) -> float;
auto weaponDamage(const Game& game, int32_t level) -> int32_t;
auto ricochetLevel(const GameplayState& run) -> int32_t;
auto estimatePlayerDps(const Game& game) -> float;
auto dpsHealthScale(const Game& game) -> float;
auto enemyHealthScale(const Game& game) -> float;
auto followerDroneDamageFraction(int32_t level) -> float;
auto laserDroneDamageFraction(int32_t level) -> float;
void updateFollowerDrones(Game& game, float deltaTime);
void updateLaserDrones(Game& game, float deltaTime);
void updateDroneContact(Game& game, float deltaTime);
void updateTurrets(Game& game, float deltaTime);
void updateFlamethrower(Game& game, float deltaTime);
void updateSolarForgeEnemyFireParticles(GameplayState& run, float deltaTime);
void updateChainLightningBolts(GameplayState& run, float deltaTime);
void fireChainLightning(Game& game, const Weapon& weapon);
auto mineCount(int32_t level, bool evolved) -> int;
auto mineRadius(bool evolved) -> float;
auto mineDamage(const Game& game, int32_t level, bool evolved) -> int32_t;
void spawnMines(Game& game, const Weapon& weapon);
void updateMines(Game& game, float deltaTime);
auto nearestEnemyWithin(const GameplayState& run, Vector2 from, float maxDist) -> std::optional<Vector2>;
auto nearestAsteroidWithin(const GameplayState& run, Vector2 from, float maxDist) -> std::optional<Vector2>;
void updateWeapons(Game& game, float deltaTime);
void recordDamage(GameplayState& run, DamageSource source, int32_t amount);
auto currentBurnDps(const GameplayState& run) -> float;
void applyElementDebuff(Enemy& enemy, ElementType element, float burnDps);
void applyActiveElementalDebuffs(const Game& game, Enemy& enemy);
void applyElementDebuff(Boss& boss, ElementType element, float burnDps);
void applyActiveElementalDebuffs(const Game& game, Boss& boss);
void collectElementalPickup(Game& game, ElementType element, ElementMechanism mechanism);
void updatePlayerBuffs(Game& game, float deltaTime);
void aoePulse(Game& game, Vector2 center, float radius, int32_t dmg, DamageSource source,
              float knockback = 0, float bossSlowMult = 1.0F, float bossSlowDuration = 0,
              float projectileRepelForce = 0);
void updateWaveSpawner(Game& game, float deltaTime);
void updateEliteHazards(Game& game, float deltaTime);
void damageEliteHazard(Game& game, size_t index, int32_t amount, bool applyShake = true);
auto enemyDamage(const GameplayState& run, int32_t base) -> int32_t;
void spawnEnemy(Game& game);
void spawnBossWave(Game& game, float healthMult, float sizeMult, bool isMega);
auto sampleBossMoveset(int count) -> std::vector<BossAttack>;
auto spawnRingPosition(const GameplayState& run) -> Vector2;
void updateBossMovement(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter);
void updateTacticTracker(GameplayState& run, float deltaTime);
auto updateBossDirector(Game& game, Boss& boss, Vector2 bossCenter, float deltaTime) -> bool;
auto bossDirectorMove(const Game& game, const Boss& boss, Vector2 bossCenter) -> Vector2;
auto bossAimPoint(const GameplayState& run, const Boss& boss) -> Vector2;
auto bossDirectorDamageMult(const Boss& boss) -> float;
void forceBossPattern(Game& game, Boss& boss, BossPattern pattern);
constexpr float twinDownTime = 8.0F; // a downed twin is back up after this long
constexpr float shedFanDeg = 26;     // between two thrown Fortress plates
auto livingTwin(GameplayState& run, const Boss& boss) -> Boss*;
void clearSignature(GameplayState& run, Boss& boss);
auto isFortress(const Boss& boss) -> bool;
auto fortressArmourUp(const Boss& boss) -> bool;
void updateBeltbreakerCore(Game& game, Boss& core, float deltaTime);
void updateMagmaDensity(GameplayState& run, float deltaTime);
void updateBeltbreakerRubble(Game& game, float deltaTime);
auto countAttachedAlivePlates(GameplayState& run, const Boss& core) -> int32_t;
auto beltbreakerPlateSlotPosition(const Boss& core, int32_t slotIndex) -> Vector2;
auto findBeltbreakerById(GameplayState& run, int32_t instanceId) -> Boss*;
void updateWreckwormChain(GameplayState& run, Boss& head, float deltaTime);
void updateWreckwormSegmentVolley(Game& game, Boss& segment, float deltaTime);
auto bossQteActive(const GameplayState& run) -> bool;
auto bossQteSlowdown(const GameplayState& run) -> float;
enum class QteKind : std::uint8_t
{
    PlateRush,
    Constrict,
    Rush,
    Swallowed,
    DraggedUnder,
    Juggled,
    Chase
};
void bossQteBegin(GameplayState& run, int32_t bossId, QteKind kind);
void bossQteEnd(GameplayState& run);
void clearQtePlayerPose(Player& player);
auto bossQteCanStart(const GameplayState& run, QteKind kind) -> bool;
auto qteSlotFree(const GameplayState& run) -> bool;
void qteBeginFinisher(Game& game);
auto qteUpdateFinisher(Game& game, Vector2 target, float deltaTime) -> bool;
void sniperQteBegin(Game& game, int32_t enemyId, Vector2 aim);
void updateSniperQte(Game& game, float deltaTime);
auto qtePromptForThreat(const Game& game, Vector2 threatDir,
                        int32_t parryChance = UpdateConstants::qteParryChance) -> QtePrompt;
auto qteReadInput(Game& game, QtePrompt prompt) -> int32_t;
void qteStartAction(Game& game, QtePrompt prompt, Vector2 threatDir);
void updateBossQte(Game& game, float deltaTime);
void beginBeltbreakerPlateRush(Game& game, Boss& core);
void updateBeltbreakerPlateRush(Game& game, Boss& core, float deltaTime);
void sendRushPlateHome(Boss& plate);
auto findWreckwormHeadById(GameplayState& run, int32_t instanceId) -> Boss*;
void updateWreckwormConstrict(Game& game, Boss& head, float deltaTime);
void tryBeginRushQte(Game& game, Boss& boss, Vector2 bossCenter);
void updateRushQte(Game& game, Boss& boss, float deltaTime);
void endBossQteClean(Game& game, Boss& boss);
void sandboxForceBossQte(Game& game, Boss& boss, BossAttack attack);
void updateKrakenSnatch(Game& game, Boss& kraken, float deltaTime);
auto krakenRakeDir(const Boss& boss, int32_t slot, int32_t spear) -> Vector2;
auto krakenRakeExtent(const Boss& boss, int32_t slot, int32_t spear, float elapsed) -> float;
auto krakenRakeStrikeDuration(const Boss& boss, int32_t slot) -> float;
auto krakenLashAngle(const Boss& boss, int32_t slot, float progress) -> float;
void updateKrakenDraggedUnder(Game& game, Boss& kraken, float deltaTime);
void updateBanishedJuggled(Game& game, Boss& boss, float deltaTime);
auto findBossById(GameplayState& run, int32_t instanceId) -> Boss*;
auto findSlagmawById(GameplayState& run, int32_t instanceId) -> Boss*;
void updateSlagmawSwallowed(Game& game, Boss& slagmaw, float deltaTime);
void updateMagmaPools(Game& game, float deltaTime);
auto slagmawMawCenter(const Boss& slagmaw) -> Vector2;
void updateKrakenTentacle(Game& game, Boss& boss, float deltaTime);
void updateKrakenLimbs(GameplayState& run, Boss& boss, float deltaTime);
auto krakenPodPosition(const Boss& boss, int32_t podIndex) -> Vector2;
auto krakenActiveTentacleCount(int32_t encounter) -> int32_t;
void krakenStaggerSwipingTentacle(Boss& boss);
void spawnKrakenSnake(Game& game, Vector2 nearPos);
void updateKrakenSummon(Game& game, Boss& boss, float deltaTime);
void spawnKraken(Game& game, int32_t wave);
void spawnBanished(GameplayState& run);
void updateBanished(Game& game, Boss& boss, float deltaTime);
void damageBanishedEyeBurst(Game& game, Boss& boss, int32_t divisor);
void ramBanishedEye(Game& game, Boss& boss);
// The light-speed chase that ends the game (boss_banished_chase.cpp).
void beginBanishedChase(Game& game, Boss& boss);
void updateBanishedChase(Game& game, Boss& boss, float deltaTime);
void updateChaseCutscene(Game& game, Boss& boss, float deltaTime);
void damageChasedBanished(Game& game, Boss& boss, int32_t amount);
void keepShipInChase(Game& game);
auto chaseRunning(const GameplayState& run) -> bool;
auto cameraCenter(const GameplayState& run) -> Vector2; // the ship, but for the chase
void shiftBanishedRealm(GameplayState& run, Vector2 jump);
// Its body is a disc, much smaller than its box, and there is none while it is an eye in a background ring.
auto banishedBodyTouches(const Boss& boss, Vector2 at, float radius) -> bool;
// The Banished's tentacle attacks as shapes, shared by hits and drawing so the two can't drift.
auto banishedSweepArm(const Boss& boss, int32_t slot) -> std::array<Vector2, 17>;
auto banishedSlamCenter(const Boss& boss, int32_t slot) -> Vector2; // where its wave starts
auto banishedChaseClock(const Boss& boss, int32_t slot) -> float;
auto banishedCageArc(const Boss& boss, int32_t slot) -> Vector2;    // from, to (radians)
void spawnSlagmaw(Game& game, int32_t wave);
void spawnSlagmawDrifterBreak(Game& game, Vector2 position, int32_t generation);
// Plates hit by QTE answers or the finisher keep at least 1 HP: only player shots kill them.
auto beltbreakerPlateQteDamage(const Boss& plate, int32_t amount) -> int32_t;
// Wreckworm head dead: the segment stops being a passive part and attacks on its own.
void freeWreckwormSegment(Boss& segment);
void spawnSlagmawHalfBreak(GameplayState& run, const Boss& original, Vector2 bossCenter,
                           std::vector<Boss>& pendingHalves);
void updateSafePathSegments(Game& game, float deltaTime);
void updateFluidHazardContact(GameplayState& run);
// How far a gas hazard burns from its middle right now: 0 while a Zone wall is still a warning.
auto zoneCloudReach(const GasHazard& cloud) -> float;
void updateGasHazards(Game& game, float deltaTime);
void updateSolarForgeHeat(Game& game, float deltaTime);
void updateRicochetRelay(Game& game, float deltaTime);
void updatePunctumThunder(Game& game, float deltaTime);
void updateDebrisSquall(Game& game, float deltaTime);
void updateRustPatches(Game& game, float deltaTime);
// An enemy or Wreckworm segment died here: blooms or feeds a Rust Patch in Rustbloom.
void bloomRustPatch(GameplayState& run, Vector2 position, bool guaranteed);
struct SquallRock
{
    Vector2 position;
    float radius;
    float seed;
    bool live; // sweeping, on screen and not shot
};
auto debrisSquallRock(const GameplayState& run, int32_t index) -> SquallRock;
// Cheap deterministic 0..1 noise; the Debris Squall uses it in both update and draw so every
// rock sits in the same place for collisions as on screen.
// Rustbloom bloom pods sit on a grid of cellSize (rustbloomPodCellSize) cells in layer
// coordinates; this keys one cell.
inline auto rustbloomPodKey(float cellX, float cellY, float cellSize) -> int64_t
{
    return static_cast<int64_t>(std::floor(cellX / cellSize)) * 1000003LL +
           static_cast<int64_t>(std::floor(cellY / cellSize));
}
void updatePodJiggle(GameplayState& run, float deltaTime);
void updateNerveLaserStorm(Game& game, float deltaTime);

// Backdrop depth, by size: how much of the ship's movement a star or a dust mote follows (0 fixed
// to the screen, 1 moving with the world). Bigger ones are nearer.
inline auto starParallax(float radius) -> float { return 0.06F + 0.24F * (radius - 1.0F); }     // radius 1 .. 2
inline auto dustParallax(float radius) -> float { return 0.4F + 0.16F * (radius - 1.5F); }      // radius 1.5 .. 4

inline auto hashNoise(float seed) -> float
{
    const float v = std::sin(seed) * 43758.5453F;
    return v - std::floor(v);
}
auto findWreckwormSegment(GameplayState& run, int32_t headId, int32_t segmentIndex) -> Boss*;
void triggerWreckwormMolt(GameplayState& run, Boss& head);
void updatePickups(Game& game, float deltaTime);
void applyPickupEffect(Game& game, PickupType type, ElementType element, ElementMechanism mechanism,
                       const Pickup* except = nullptr);
void collectLifeOrb(Game& game);
auto equippedSlotCount(const GameplayState& run) -> int;
auto sampleDistinct(std::vector<SkillType> ids, int count) -> std::vector<SkillType>;
auto rollLevelUpChoices(Game& game) -> std::vector<LevelUpChoice>;
auto rollAscensionChoices(const GameplayState& run) -> std::vector<LevelUpChoice>;
// Ascension passives: weighted stacks (diminishing) and raw stack count.
auto ascension(const GameplayState& run, AscensionType type) -> float;
auto ascensionCount(const GameplayState& run, AscensionType type) -> int;
void applyAscension(Game& game, AscensionType type);
auto ascensionDescription(const GameplayState& run, AscensionType type) -> std::string; // of the next stack
auto chargeCap(const GameplayState& run) -> int32_t;                                     // most dash/shield charges held
auto pickupsHeal(const GameplayState& run) -> bool;                                      // false under Cursed Core
void updateChainBlasts(Game& game, float deltaTime);
auto maxShieldStacks(const Game& game) -> int;
void applySkill(Game& game, SkillType id);
void grantOrLevelWeapon(GameplayState& run, WeaponType kind);
void applyEvolution(Game& game, WeaponType kind);
void updateBullets(Game& game, float deltaTime);
void damageEnemy(Game& game, size_t index, int32_t amount);
void damageBoss(Game& game, Boss& boss, int32_t amount, bool applyShake = true,
                bool piercesTailWrap = false, bool hitsStaggeredKrakenTentacle = false);
void killEnemyForBossAttack(Game& game, size_t index, bool alwaysLoot);
void spawnRareBonusPickup(GameplayState& run, Vector2 position);
void spawnRareDangerPickup(GameplayState& run, Vector2 position);
void updateAsteroids(Game& game, float deltaTime);
void updateEnemies(Game& game, float deltaTime);
void updateProjectiles(Game& game, float deltaTime);
void filterDeadEntities(GameplayState& run);
void updateBgParticles(Game& game);
void updateBlackHole(Game& game, float deltaTime);
// Draws a point in along the hole's spiral; `pull` in px per 1/60 s. True once it is inside the core.
auto blackHoleDrag(const BlackHole& hole, Vector2& position, float pull, float swirl, float deltaTime) -> bool;
void updateBlackHoleCatch(Game& game, float deltaTime); // drags in and swallows everything loose but the ship and rocks
void updateBlackHoleCore(Game& game, float deltaTime); // build-up, pull and destruction in the gravity field
void updateShipBreakup(Game& game, float deltaTime);   // the ship coming apart in the core
auto spawnBlackHoleDustParticle(const GameplayState& run) -> BlackHoleDustParticle;
void updateBlackHoleDust(GameplayState& run, float deltaTime);
void updateWormhole(Game& game, float deltaTime);
auto applyWormholeTransit(const GameplayState& run, Vector2& position, Vector2& velocity,
                          float entityRadius) -> bool;
void updateBoss(Game& game, float deltaTime, Boss& boss, Vector2 bossCenter);
void startBossAttack(Game& game, Boss& boss, Vector2 bossCenter);
void processBeamAttack(Game& game, Boss& boss, Vector2 beamStart, Vector2 beamEnd);
void updateBgmLayers(Game& game, float deltaTime);

auto nerveFrac(const GameplayState& run) -> float;
auto isNerveChargeFeeding(const GameplayState& run) -> bool;
auto chargeRegenDuration(const GameplayState& run) -> float;
auto aimAtMouse(const Game& game) -> Vector2;
auto mouseWorldPos(const Game& game) -> Vector2;
auto orbitRadius(int32_t level) -> float;
auto orbitBladeCount(int32_t level) -> int32_t;
auto orbitBladePosition(const Game& game, Vector2 center, float radius, int32_t index,
                        int32_t count) -> Vector2;
auto shockwaveRadius(int32_t level, bool evolved) -> float;
auto beamAimDirection(const Game& game, bool evolved) -> Vector2;
auto beamLength(const Game& game, int32_t level, bool evolved) -> float;
auto flamethrowerRayDirs(const Game& game) -> std::array<Vector2, 2>;
auto flamethrowerRayHalfWidth(int32_t level) -> float;
auto flamethrowerFiring(const GameplayState& run) -> bool;
auto waveEnemyScale(const GameplayState& run) -> float;
auto playerConstant(const GameplayState& run) -> float;
auto organicVertexRadius(float baseRadius, int32_t vertexIndex, float seed) -> float;
auto enemyCollisionRadius(const Enemy& enemy) -> float;
void updateOrganicMerges(GameplayState& run, float deltaTime);
auto isFusedPassive(const GameplayState& run, SkillType id) -> bool;
auto hasWeapon(const GameplayState& run, WeaponType kind) -> bool;
auto weaponForGrantSkill(SkillType id) -> std::optional<WeaponType>;
auto weaponEvolved(const GameplayState& run, WeaponType kind) -> bool;
auto bossWindupDuration(BossAttack attack) -> float;
auto bossOnScreen(const Game& game, Vector2 bossCenter) -> bool;
void spawnBlastRing(GameplayState& run, Vector2 at, float reach);
auto isAimLockedAttack(BossAttack attack) -> bool;
void beginWindup(const GameplayState& run, Boss& boss);
// A boss beam as it runs now: straight, bent by a wormhole, or passed on by mirrors, arms or portals.
auto bossBeamSegments(const GameplayState& run, const Boss& boss, Vector2 center) -> std::vector<std::pair<Vector2, Vector2>>;
auto wormholeBentBeamSegments(const GameplayState& run, Vector2 start,
                              Vector2 end) -> std::vector<std::pair<Vector2, Vector2>>;

auto isConsumablePickup(PickupType type) -> bool;
auto consumablePickupBiasWeight(int32_t wave) -> float;
auto pickupDurationScale(int32_t wave) -> float;
auto pickWeightedPickupIndex(int32_t wave) -> size_t;
auto damageShakeIntensity(int32_t amount) -> float;
void spawnDamageNumber(GameplayState& run, Vector2 position, int32_t amount);
void updateDamageNumbers(GameplayState& run, float deltaTime);
void updateWeaponDowngrade(GameplayState& run, float deltaTime);
auto updateAchievements(Game& game) -> bool;
auto updateBestiary(Game& game) -> bool;
void spawnKillExplosion(GameplayState& run, Vector2 position, Color color, int32_t particleCount,
                        float speedScale);
void detonateMine(Game& game, size_t index);
auto isOutsideCameraView(const Game& game, Vector2 pos, float margin) -> bool;
void spawnRockCluster(GameplayState& run, Vector2 center);
void spawnBossInstance(Game& game, float healthMult, float sizeMult, bool isMega, bool isSwarm);
auto beltbreakerCoreCenter(const Boss& core) -> Vector2;
auto beltbreakerBare(const GameplayState& run, const Boss& core) -> bool; // every plate dead
auto countContributingPlates(GameplayState& run, const Boss& core) -> int32_t;
void detachBeltbreakerPlates(GameplayState& run, const Boss& core);
void triggerBeltbreakerReturn(GameplayState& run, const Boss& core);
void sendPlateOnExcursion(Boss& plate, float durationSeconds);
auto demoSkillAllowed(const Game& game, SkillType id) -> bool;
auto droneCountForLevel(int32_t level) -> size_t;

auto UpdateGame(Game& game, float deltaTime) -> bool;

void applyBGMState(Game& game);
void startLevelUp(Game& game);
void spawnBoss(Game& game);
void spawnMiniboss(Game& game);
void spawnBeltbreaker(Game& game, int32_t wave);
void spawnWreckworm(Game& game, int32_t wave);
void spawnSwarmBoss(Game& game);
void spawnSurpriseSwarm(Game& game); // G11: a swarm boss that can show up on any non-boss wave after 20
void spawnEnemyAt(Game& game, int kindIndex, Vector2 pos);
void forceBossAttack(Game& game, Boss& boss, BossAttack attack);
void spawnBlackHole(Game& game);
void spawnWormholePair(GameplayState& run);
void spawnEliteHazard(Game& game, EliteHazardRole role);
void spawnPickup(GameplayState& run, Vector2 position, int value, PickupType type,
                 ElementType element = ElementType::Static,
                 ElementMechanism mechanism = ElementMechanism::Infusion);

auto isWeaponTypeUnlocked(const Game& game, WeaponType weapon) -> bool;
auto isEvolutionUnlocked(const Game& game, WeaponType weapon) -> bool;
auto weaponSlotCap(const Game& game) -> int32_t;
void recordWeaponKill(Game& game, WeaponType weapon);
void recordSkillMaxed(Game& game, SkillType id);
void recordDashKill(Game& game, int32_t enemyKindIndex);
void recordEnemyKilled(Game& game, int32_t enemyKindIndex);
void recordBossKilled(Game& game, const Boss& boss);
void recordHazardKilled(Game& game, EliteHazardRole role);
void recordDashOrNerveKill(Game& game);
void recordWaveReached(Game& game, int32_t wave);
