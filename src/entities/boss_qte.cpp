#include "boss_internal.hpp"

auto bossQteStunned(const Boss& boss) -> bool
{
    return boss.wreckwormPunishTimer > 0 || boss.slagmawPunishTimer > 0 || boss.qteStunTimer > 0;
}

void tryBeginRushQte(Game& game, Boss& boss, Vector2 bossCenter)
{
    // The Wreckworm's rushes always qualify; any other boss's dash only once it is enraged. The
    // Storm Serpent shares the Wreckworm's moves but Boss QTEs belong to Biome Bosses only.
    const bool wreckworm = boss.isWreckwormHead && !boss.krakenSnakeVariant;
    const bool enragedDash = boss.attack == BossAttack::ChargeDash && !boss.isWreckwormHead &&
                             !boss.isWreckwormSegment && !boss.isBeltbreakerPlate && !boss.isKraken &&
                             !boss.isBanished &&
                             (boss.sandboxForcedRush ||
                              static_cast<float>(boss.health) <= static_cast<float>(boss.maxHealth) * enrageHealthFrac);
    if (!(wreckworm || enragedDash) || bossQteStunned(boss) || !bossQteCanStart(game.run, QteKind::Rush))
    {
        return;
    }
    const Vector2 toPlayer = Vector2Subtract(game.run.player.position, bossCenter);
    if (Vector2Length(toPlayer) > UpdateConstants::rushQteTriggerDist + boss.size.x / 2 ||
        Vector2DotProduct(toPlayer, boss.chargeVelocity) <= 0)
    {
        return;
    }
    bossQteBegin(game.run, boss.instanceId, QteKind::Rush);
    boss.sandboxForcedRush = false;
    game.run.qteThreatDir = Vector2Normalize(boss.chargeVelocity);
    boss.rushPromptsLeft = UpdateConstants::rushQtePrompts;
    playSFX(game, game.resources.sounds.bossWindUp);
    triggerShake(game, 8, 0.3F);
}

void endRushQte(Game& game, Boss& boss, bool clean)
{
    bossQteEnd(game.run);
    boss.rushPromptsLeft = 0;
    if (!clean)
    {
        playSFX(game, game.resources.sounds.nerveFizzle);
        return; // the rush carries on live
    }
    // It ploughs to a stop, stunned: the rush is over.
    float& stun = [&]() -> float&
    {
        if (boss.isWreckwormHead) { return boss.wreckwormPunishTimer; }
        if (boss.isSlagmaw) { return boss.slagmawPunishTimer; }
        return boss.qteStunTimer;
    }();
    stun = UpdateConstants::qteStunWindow;
    boss.chargeVelocity = Vector2{};
    boss.slamHit = false;
    boss.wreckwormRepositioning = false;
    boss.state = BossState::IDLE;
    boss.attackTimer = UpdateConstants::qteStunWindow;
    playSFX(game, game.resources.sounds.critical);
}

void updateRushQte(Game& game, Boss& boss, float deltaTime)
{
    auto& run = game.run;
    const bool rushing = boss.state == BossState::SHOOTING &&
                         (boss.attack == BossAttack::BurrowCharge || boss.attack == BossAttack::DashRush ||
                          boss.attack == BossAttack::ChargeDash);
    if (!rushing)
    {
        endRushQte(game, boss, false);
        return;
    }
    // It keeps coming on real time at a crawl, so it passes the ship during the chain.
    boss.position = Vector2Add(boss.position, Vector2Scale(run.qteThreatDir,
                                                           UpdateConstants::rushQteCrawlSpeed * deltaTime));

    if (run.qtePrompt != QtePrompt::None)
    {
        const int32_t answer = qteReadInput(game, run.qtePrompt);
        if (answer > 0)
        {
            qteStartAction(game, run.qtePrompt, run.qteThreatDir);
            playSFX(game, game.resources.sounds.critical);
            run.qtePrompt = QtePrompt::None;
            run.qteTimer = UpdateConstants::rushQteBeat;
            run.qteTimerMax = 0;
        }
        else if (answer < 0 || run.qteTimer <= 0)
        {
            endRushQte(game, boss, false);
        }
        return;
    }

    if (run.qteTimer > 0)
    {
        return; // beat between prompts
    }
    if (boss.rushPromptsLeft > 0)
    {
        boss.rushPromptsLeft--;
        run.qtePrompt = qtePromptForThreat(game, run.qteThreatDir, UpdateConstants::rushQteParryChance);
        run.qteTimer = UpdateConstants::rushQtePromptWindow;
        run.qteTimerMax = UpdateConstants::rushQtePromptWindow;
        playSFX(game, game.resources.sounds.bossWindUp);
        return;
    }
    qteBeginFinisher(game); // every prompt answered
}

// --- Slagmaw Devour and Swallowed QTE (cutscene) -------------------------------
//
// Devour: after a gold tell the maw inhales along a locked cone, dragging the player
// toward it (a dash rides through the pull). Reaching the maw starts the Swallowed QTE,
// or takes a bite when a QTE can't start. Swallowed: a Mash to brace the jaws, then
// prompts as Slagmaw chews and whips, slag gobs coming from shifting angles; every
// answer strikes it from inside. Clean clear: the ship bursts out and Slagmaw chokes
// for the Punish Window. Fail: spat out with one burn hit.
// --------------------------------------------------------------------------

// Sandbox: forcing a boss move starts that move's QTE at once, ignoring the 20 s gap. Grab
// moves skip their catch; rush moves still run, and their Rush QTE starts as they pass (even
// before enrage). Beltbreaker, Kraken and Banished open their own QTE on any forced move.
void sandboxForceBossQte(Game& game, Boss& boss, BossAttack attack)
{
    if (!qteSlotFree(game.run))
    {
        return;
    }
    game.run.qteCooldowns.fill(0);
    const Vector2 player = game.run.player.position;
    if (boss.isBeltbreaker)
    {
        beginBeltbreakerPlateRush(game, boss);
        detachBeltbreakerPlates(game.run, boss);
    }
    else if (boss.isKraken)
    {
        // Cycles its attacks: Arm Lash, Portal Lash, Spear Rake, Feeding Strike (whose catch
        // starts Dragged Under).
        static int32_t next = 0;
        constexpr std::array<const char*, 4> names{"Arm Lash", "Portal Lash", "Spear Rake", "Feeding Strike"};
        boss.sandboxKrakenKind = next;
        boss.tentacleCheckTimer = 0;
        boss.qteStunTimer = 0;
        game.run.achievementToast = names.at(static_cast<size_t>(next));
        game.run.achievementToastTimer = 2.0F;
        next = (next + 1) % 4;
    }
    else if (boss.isBanished)
    {
        boss.banishedBigTimer = 0; // the big grab, whose catch starts Juggled
    }
    else if (boss.isWreckwormHead && !boss.krakenSnakeVariant && attack == BossAttack::CoilClamp)
    {
        boss.attack = BossAttack::CoilClamp;
        boss.state = BossState::SHOOTING;
        boss.stateTimer = 3.0F;
        boss.targetPosition = player;
        beginWreckwormConstrict(game, boss);
    }
    else if (boss.isSlagmaw && attack == BossAttack::Devour)
    {
        boss.devourDir = Vector2Normalize(Vector2Subtract(player, slagmawMawCenter(boss)));
        beginSlagmawSwallowed(game, boss);
    }
    else if (attack == BossAttack::BurrowCharge || attack == BossAttack::DashRush || attack == BossAttack::ChargeDash)
    {
        boss.sandboxForcedRush = true; // tryBeginRushQte skips the enrage check
    }
}

// After the finisher lands: each Boss QTE's own clean-clear payoff.
void endBossQteClean(Game& game, Boss& boss)
{
    switch (static_cast<QteKind>(game.run.qteKind))
    {
    case QteKind::PlateRush:
        endBeltbreakerPlateRush(game, boss, true);
        return;
    case QteKind::Constrict:
        endWreckwormConstrict(game, boss, true);
        return;
    case QteKind::Rush:
        endRushQte(game, boss, true);
        return;
    case QteKind::Swallowed:
        endSlagmawSwallowed(game, boss, true);
        return;
    case QteKind::DraggedUnder:
        endKrakenDraggedUnder(game, boss, true);
        return;
    case QteKind::Juggled:
        endBanishedJuggled(game.run, boss, true);
        return;
    case QteKind::Chase:
        break; // it has no finisher
    }
    bossQteEnd(game.run);
}
