# Combat feel rework

**Status:** Approved, 2026-10-22. Inspired by the Pathogenic trailer: enemies reposition, tell briefly, then commit hard and fast at unpredictable moments. Built one item at a time, in this order.

1. **Chain Lightning:** long crackling, branching arcs that jump far (about 700 from the ship, 400 between targets) and linger a beat, instead of a short zap.
2. **Spawns, two tiers:**
   - **Swarm:** today's simple chasers, zigzaggers and biome natives. Lower HP, smaller, more of them, an unlimited stream.
   - **Specials:** dashers, snipers, turrets, bombers, mines and ricochet strafers. Rarer and tougher. At most 2 alive at wave 1, ramping to 6 in the late biomes; each type keeps its own cap (dashers and turret/snipers at 2).
   - Specials are what make the player fight instead of holding one direction.
3. **Special behaviours:** random timing, a short tell (0.3 to 0.5 s), then a very fast commit.
   - **Dasher:** circles at mid range, flashes a line, lunges through the player, chaining 2 or 3 lunges.
   - **Sniper:** repositions, then a thin tracking line locks 0.4 s before the shot; sometimes a double tap.
   - **Turret:** plants itself and fires bursts of rotating spiral or ring patterns, so the gaps move.
   - **Bomber:** dives across the player and drops delayed blasts along its path.
4. **Enemy movement:** turn-rate steering with speed variance; swarmers flow in curving, separated streams instead of beelining.
5. **Boss movement:** bosses glide around the player in sweeping arcs with turn-rate steering; wind-up lunges commit along a curve.

## As built

- Chain Lightning (2026-10-22): reaches 700, jumps 400, 2 + level strikes, never revisits an enemy, ends in a boss in reach; jagged bolts with two forks.
- Tiers (2026-10-22): specials are dashers, turrets and snipers, bombers, mines, spawners and laser fences: 2.5x HP, cap 2 rising by one every 20 waves to 6, 3 s between spawns. Swarm: 0.6x HP, 1.5x spawn count.
- Behaviours (2026-10-22): the Sniper keeps the shot QTE and glides to a new spot 450-600 from the player between shots. Turret, Solar Turret and Husk Sentinel no longer use the QTE: they rest 2.5-4.5 s, show a closing ring for 0.4 s, then fire a 1.4 s burst of either a turning four-armed spiral or gapped rings; their shots fly through other enemies. Dashers circle at 260, then chain 2 or 3 lunges with 0.3 s tells between. The Bomber dives through the player and 320 past after a 0.35 s line tell, dropping a bomb every 70 units (0.7 s fuse, 64 radius, 2 damage), then comes round again; it no longer uses the proximity fuse.
- Swarm movement (2026-10-22): chasers turn at most 3.2 rad/s toward an approach angled 40 degrees off the player (per enemy, either side), straightening inside 500; they push apart within 34 of each other; speed varies 0.85-1.15 per enemy with a 15% surge.
- Boss movement (2026-10-22): bosses steer a heading at a limited turn rate (1.4 rad/s; Wreckworm 2.2, director bosses 2.6 keeping their pattern speed), sweeping round the player at the engage distance with an orbit that slowly reverses. Charge dashes bend toward the player at 0.9 rad/s while the player is still ahead (not Beltbreaker plates).

- Trailer extras (2026-10-22): generic bosses' Barrage is, per use, the aimed stream, a turning five-arm spiral, or 18-shot rings with a 3-shot gap (the Beltbreaker, Wreckworm and Slagmaw keep their own); Beam and Wormhole Beam wind-ups draw a thin tell line from the origin through the player, firming up to the shot; charging bosses (Charge Dash, Dash Rush, Burrow Charge) trail four fading afterimages.
- Flamethrower (2026-10-22): bursts of 1.8 s, then 1 s reheating with a swelling nozzle glow; the two long jets are streams of flame particles that billow wider and redder along the jet.
- Readable boss attacks (2026-11-05): no boss starts a wind-up while its centre is off screen (40 units inside the view); director bosses close in first, except Ambush (which enters at the edge) and strafe runs. Beam and wormhole-beam tells last at least 1.3 s, charge dashes and dash rushes at least 0.9 s. For these the aim follows the player until the last 0.5 s, then freezes. A lane shows the coming shot (beam width plus the ship, or the boss's width for a dash, 2200 long): faint while aiming, solid with blinking edges once locked, so stepping out of it dodges. The wormhole beam's portal is placed when its wind-up starts, not as it fires.
- Radial blasts (2026-11-05): plain boss and turret shots are red plasma orbs (pulsing halo, deep red body, hot core, a short streak behind), drawn 1.25x their hitbox. Each ring barrage, turret ring and nova throws a shock ring out from where it fired (0.55 s; nova 260, rings 140 past the boss, turrets 90). Fixed: director bosses and forced barrages never picked a pattern, so they only ever fired the aimed stream; they now roll stream, spiral or rings like the rest.
- Warnings are filled shapes (2026-12-22): every boss and enemy attack warning is the area it will hit, in flat dim danger red, filling with a stronger shade until the hit (`drawDangerLane`, `drawDangerCircle`, `drawDangerWave` in `src/draw_boss.cpp`); no outlines or tell lines. Sniper lines stay lines: that shot is one. Turrets (2026-12-23) show theirs only in the 0.4 s before a burst; the thin line that always pointed at the ship is gone.
- Red means danger (2026-12-22): nothing of the player's is red. Ranger's shots are slim pale-gold darts, its evolved lances stay pink, homing missiles, turrets, flak and drones are blue. The Ricochet Strafer's slug is red.
- Ricochet Strafers (2026-12-22) hold an oval 90 inside the screen edge, so shooter and catcher are always in view, and glide in from off screen. Fixed 2026-12-23: at 60 FPS or less the pair never counted as in place, so they never fired. The pair now holds still while it passes the bullet, the catcher goes round the oval instead of across the ship, and the shooter's core fills red before it fires.
- Ricochet weapon (2026-12-23): throws its own disc at the cursor (every 1.1 s, 0.8x damage, level + 2 bounces), so it works on every ship; before, it only added bounces to Forward, homing, flak and turret shots, which it still does. A bounced shot steers after its target, picks one within 450 and prefers enemies it hasn't hit; shots also bounce off bosses and rocks. Homing missiles keep their own bounce. Its kills now count for its achievement, and it no longer raises enemy health as if it fired eight shots a second.
- Photon Cannon (2026-12-23): evolved Forward shots hit an enemy 60 times a second while passing through it, whatever the frame rate. It used to be once per frame, so 120 FPS did double damage.
- Wave Bosses (2026-12-22) fly straight back at 2.4x speed when they leave the view (not Ambush or strafe runs). They hold fire off screen, so a ship flying away used to empty the fight.

### Wave Boss hull signatures (M12)

Code: `src/entities/boss_signatures.cpp`. Off in the tutorial and the demo.

- **TwinDome:** two linked hulls. A beaten Twin gets back up after 8 s at 40% health unless the other falls first; the one left standing takes 1.5x damage meanwhile. Their cord becomes a turning beam.
- **Crystal Prism:** plants 3 pylons and takes 0.15x damage while any stands. All broken: 2.2 s daze. From phase 2 a beam runs through the pylons and the ship; breaking one during the warning cancels the shot.
- **HexPlated Fortress:** the front takes 0.25x damage and turns slowly, so flank it. From phase 2 it throws its plates and is open until they return.

### Ascension

Code: `src/update_pickups.cpp`, numbers in `include/update_constants.hpp`. 11 passives, each a trade. Fire rate changes apply after the cooldown floor, because a capped build already sits on that floor.
