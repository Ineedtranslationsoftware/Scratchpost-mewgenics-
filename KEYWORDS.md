# Keywords

The first six headings match the blocks in your ability. If a move already has a `target` block, for example, add the lines there.

Replace `N` with a number and `X` or `Y` with the appropriate ID, tag or group name.

[Passives](#passive-parts) · [Effects](#effects) · [Adventure & House Rules](#adventure-and-house-rules)

## target

**Bounces**

| Keyword | What it does |
|---|---|
| `max_ricochets N` | The shot bounces up to N times (0 to 4). |
| `ricochet_angle_step 45` | Aim in 45° increments. Use 0 to aim freely. |
| `ricochet_edges false` | The shot won't bounce off the edges of the board. |
| `ricochet_objects false` | The shot won't bounce off objects. |
| `ricochet_stop_on_hit true` | The shot stops on the first hit. |
| `ricochet_max_length N` | Limit the whole path to N tiles, including bounces. |
| `ricochet_length_status LuckUp` + `ricochet_length_per N` | Each stack of Luck Up adds N tiles to the path. |
| `bounce_multiplier N` | A lobbed shot bounces N times on its first impact. |
| `bounce_hits_allies false` | Lobbed shots skip allies when they bounce. |

**Shot shapes**

| Keyword | What it does |
|---|---|
| `shotgun_pellets N` | Fire N pellets. You'll need vanilla `shotgun_mode` for this. |
| `shotgun_spread N` | Set the width of the cone in degrees. |
| `shotgun_scatter N` | Use 0 for evenly spaced pellets or 100 for random spread. |
| `curve_shot N` | The shot curves out to the target and back. Higher values add more loops. |
| `curve_steps [forward 2 left 90]` | Plot the path one step at a time. Here the shot goes forward 2 tiles, then turns left 90°. |
| `curve_twin N` | Two shots curve apart and meet at the target. |
| `curve_piercing false` | The shot stops at the first unit it hits. |
| `curve_wall_mode bounce` | Choose what happens at a wall (`stop`, `bounce` or `skip`). |
| `curve_satellites N` | N extra shots fly out from the target. |
| `curve_satellite_max_range N` | Limit the extra shots to N tiles. |
| `curve_satellite_projectile X` | Use projectile X for the extra shots. |

**Where you can aim**

| Keyword | What it does |
|---|---|
| `must_be_close_to N` | Pick a tile within N tiles of another unit. |
| `must_not_be_close_to N` | Stay at least N tiles away from everyone. |
| `must_not_be_close_to_enemies N` | Stay at least N tiles away from enemies. |
| `must_be_farthest_from_enemies true` | Pick the spot farthest from enemies. |
| `requires_enemy_within N` | You need an enemy within N tiles to use the move. |
| `must_have_character_in_outer_range N` | There has to be a unit somewhere in the last N tiles of the move's range. |
| `must_target_far_half true` | Aim anywhere on the far half of the board. |
| `must_target_far_wall true` | Aim at a far wall. |
| `prioritize_random_enemy true` | Pair this with `must_target_far_wall` to line up the shot with a random enemy. |
| `must_not_be_in_enemy_front_cone N` | You can't aim into the space in front of an enemy. |
| `must_be_in_enemy_front_cone N` | You can only aim into the space in front of an enemy. |
| `must_not_start_in_enemy_front_cone N` | You can't use the move while standing in front of an enemy. |
| `target_requires_status Sleep` | The target has to be asleep. |
| `target_forbids_status Sleep` | You can't target a unit that has the listed status. |
| `target_has_tag X` | Only target units tagged X. |
| `target_exclude_tag X` | Skip units tagged X when aiming. |
| `target_health_plus_shield_below N` | Only target units whose HP plus shield is below N. |
| `cant_target_inanimate true` | You can't target rocks or other objects. |
| `distinct_targets true` | Multi-pick moves can't pick the same target twice. |
| `multi_pick_steps [enemy empty]` | Set what each step of a multi-pick move can aim at (`enemy`, `ally`, `unit`, `empty`, `non_boss_enemy` or `any`). |
| `aoe_must_have_line_of_sight true` | Walls block the area of effect. |
| `prime_fixed true` | The move stays aimed at the original tile while it's primed. |
| `prime_facing x` | Face this direction while primed. Use `x`, `-x`, `y` or `-y`. |

**Throws, dashes, blocks**

| Keyword | What it does |
|---|---|
| `throw_only_tag X` | Only pick up units tagged X. |
| `throw_exclude_tag X` | Skip units tagged X when picking up to throw. |
| `throw_grappled_only true` | Only pick up the unit you're grappling. |
| `throw_requires_status Sleep` | Only pick up units that have the listed status. |
| `throw_toward_tag X` | Throw toward a unit tagged X. |
| `throw_into_tag X` | Land the throw next to a unit tagged X. |
| `must_land_farther_from_enemies true` | The thrown unit has to land farther from enemies. |
| `must_push_farther_from_enemies N` | Pushing a unit N tiles has to move it farther from enemies. |
| `fling_tag X` | Send a unit tagged X to the tile you pick. |
| `fling_enemies_only true` | Only fling enemies. |
| `must_stop_before_units true` | Stop just before walking into another unit. |
| `wrap_dash true` | Dash off one edge of the board and come back on the opposite side. |
| `break_blocks true` | Break any blocks you hit. |
| `break_block_ahead true` | Break the block directly ahead. |

## cost

| Keyword | What it does |
|---|---|
| `round_every N` | The move is available every N rounds, starting on round 1 by default. |
| `round_first N` | Start the schedule on round N. |
| `round_invert true` | Skip the scheduled rounds and allow all the others. |
| `turn_cycle N` + `turn_slot N` | Pick one turn in each cycle. For example, a cycle of 2 with slot 0 gives you turns 1, 3, 5 and so on. |
| `turn_cooldown N` | Wait N turns after use. All moves on the same cat with `turn_cooldown` share the timer. |
| `turn_group X` | Use one move per turn from group X. |
| `turn_random X` | Each turn, the game picks one move at random from group X. |
| `dont_repeat true` | Use with `turn_group` to avoid picking the same move twice in a row. |
| `max_uses_per_turn N` | Use the move up to N times per turn. *(For per-battle limits, use vanilla `uses_per_fight N` or `once_per_fight true`, which pairs with `RestoreUses`.)* |
| `requires_absent X` | The move is available only when no living unit has tag X. |
| `ready_when_absent X` | Ignore `round_every` when no living unit has tag X. |
| `requires_party_size_min N` | Only available while at least N allied cats are alive on the board. |
| `requires_party_size_max N` | Only available while at most N allied cats are alive on the board (use 1 for solo). |
| `status_cost { status X amount N }` | Require and spend N stacks of status X to use this move. Pair with `cost_color` to tint the button's cost number. |
| `cost_color bone` | Tint this move's native HUD cost number (`blood`/`red`, `bone`, `fuel`/`orange`, `hunger`/`pink`, `green`, `purple`, `gold`, `cyan`, `#RRGGBB`, `"r g b"`, or `none`). |
| `forced_only true` | Something else has to trigger the move. The AI won't pick it on its own. |

## damage_instance

| Keyword | What it does |
|---|---|
| `edge_damage N` | Tiles outside the center take N% of the usual damage. |
| `split_shot N` | The shot jumps to one more unit for N% damage. It can hit an ally. |
| `split_shot_max_range N` | The shot can jump up to N tiles. |
| `ricochet_damage_change N` | Add N damage per bounce. Use a negative number to lower it. |
| `bonus_damage_per_debuff N` | Deal N extra damage per debuff stack on the target. |
| `damage_per_injury N` | Deal N extra damage for each injury you have. |
| `percent_max_health_damage N` | Deal N% of the target's max HP as damage. |
| `boss_percent_max_health_damage N` | Deal N% of a boss's max HP instead of the usual amount. |
| `swarm_bonus X` + `swarm_bonus_per N` | Add N extra damage for each unit tagged X adjacent to the target. |
| `heal_on_kill_per_max_health N` | On a kill, heal 1 HP for every N max HP the victim had. |
| `copy_elements true` | Use the elements from both your tile and the target's tile. |
| `edge_bonus N` | Gain Damage Up near the edge of the board. |
| `edge_bonus_status X` | Use status X for `edge_bonus` instead of Damage Up. |
| `launch_blast N` | Trigger an explosion around the caster when the move goes off. |
| `curve_path_damage N` | Deal N damage along the curved part of the shot. |
| `curve_satellite_damage N` | Each extra shot deals N damage. |
| `curve_target_status X` + `curve_target_stacks N` | Apply N stacks of X to the unit you aimed at. |
| `curve_satellite_status X` + `curve_satellite_stacks N` | The extra shots apply N stacks of X. |
| `burst_count N` + `burst_range R` + `burst_damage D` + `burst_projectile X` + `burst_ability Y` + `burst_enemies_only true` | When this projectile lands, burst N child shots at nearby units within R tiles (or cast child ability `burst_ability` on them). |

## spawn

| Keyword | What it does |
|---|---|
| `max_living N` + `max_living_tag X` | Stop summoning while N or more units tagged X are alive. |
| `spawn_cap_side allies` | Choose whose units count toward `max_living` (`allies`, `enemies` or `any`). |
| `spawn_at_x N` + `spawn_at_y N` | Spawn at these coordinates. You can use formulas for both. |

## on_cast

| Keyword | What it does |
|---|---|
| `cast_count N` + `cast_count_ability X` | Every Nth cast also triggers ability X. |
| `ally_cast X` + `ally_cast_tag X` | Allies with the given tag cast the listed ability at a random cat. |
| `eat_consumable true` | Destroy the target's consumable trinket. *(To destroy any equipped slot from an effect or trigger, use `DestroyItem <slot>`.)* |
| `discard_from_hand true` | Discard this spell from the caster's `SpellDeck` hand when cast. |
| `delayed_trigger_max_turns N` | Raise or lower the turn cap for `delayed_trigger_turns` (default 20, up to 250). |
| `temporary_tile_rounds N` | Revert any ground tile changed by this move back to its old tile after N rounds. |

## graphics

| Keyword | What it does |
|---|---|
| `screen_flash N` | Flash the screen white at N% intensity. |
| `screen_flash_time N` | Fade out the flash over N milliseconds. |

## Passive parts

Put these in `passives { }` (or inside vanilla conditional wrappers like `PassiveAtFullHealth`, `PassiveWhileHasStatus`, etc.). In the examples, “you” means the unit with the passive.

If a part makes a unit cast ability `X` through `ForceUseAbility`, add `internal { self_force X }` to `X`.

**Formulas inside passive parts**

Numeric fields on Scratchpost passive parts (and amounts inside open-effect trigger blocks) accept quoted integer formulas:

- Stats and live values: `str`, `dex`, `con`, `int`, `spd`, `cha`, `lck`, `hp`, `max_hp`, `missing_hp`, `shield`, `hp_plus_shield`, `round`, `tier`, `level`, `mana` (base mana cost inside cost passives)
- Functions: `min(a,b)`, `max(a,b)`, `clamp(x,lo,hi)`, `abs(x)`, `stacks(Status)` / `status(Status)`
- Operators: `+`, `-`, `*`, `/`, `%`, unary `-`, and parentheses `(...)`

Example: `StatusTick { status Shield per_turn "max(1, con / 2)" max "max_hp" }` or `OnHitDealt { Shield "2 + int / 3" }`.

### Open-effect triggers (`On*`)

Every `On*` trigger below shares one open effect engine. Any key inside the block that isn't one of the trigger's filter fields runs as an effect on the passive owner, or on the other unit inside `OnTarget { ... }`, `OnVictim { ... }`, `OnAttacker { ... }`, `OnCaster { ... }`, `OnSource { ... }`, or `OnSelf { ... }`:

- **Vanilla statuses & effects**: `Shield 2`, `Bruise "1 + tier"`, `Burn -2` (negative removes stacks), `Die 1`, `TakeExtraTurn 1`, `ShowText TEXT_KEY`, `ForceUseAbility AbilityId`
- **Scratchpost atomic effects**: `PayHealth N`, `RefillStatus "Brace:3"`, `BlockDamage turn` (or `round`), `FleeMove AbilityId`, `DropCarried 1`, `HealSelfCostPercent 50`, `HealVictimMaxHpPercent 20`, `DrawSpell N`, `DiscardSpell N`, `AddSpellToDeck AbilityId`, `RestoreUses AbilityId`, `KeepTempInjury N`, `DestroyItem head`, `RemoveStatusPercent "Burn:50"`, `SwapPositions 1`, `TransformKeepHealth CharId`, `ForceFace away`, `PlaySound SoundId`, `EndTurn 1`

| Trigger | Filter fields | Example |
|---|---|---|
| `OnHitDealt` | `min_damage`, `above`, `ranged_only`, `melee_only`, `basic_only`, `enemies_only` | `OnHitDealt { above 10  OnTarget { Bruise 2 }  Bruise 2 }` |
| `OnHitTaken` | `min_damage`, `above`, `adjacent_only`, `ranged_only`, `exclude_self`, `require_damaged`, `every_hits`, `reset_on_turn`, `abilities` | `OnHitTaken { exclude_self true  Brace 1  Shield 2 }` |
| `OnMiss` | *(none)* | `OnMiss { DamageUp 1  LuckUp 1 }` |
| `OnUnitKill` | `max_victim_hp`, `basic_only`, `enemies_only`, `allies_only`, `summon_only` | `OnUnitKill { max_victim_hp 1  basic_only true  Quivered 1 }` |
| `OnBeforeDeath` | `once_per_battle`, `require_ally_tag`, `require_status` *(plus `PreventDeath`, `KeepHealth`, `RestoreHealthPercent`, `SacrificeAllyTag`, `SwapWithSacrifice`)* | `OnBeforeDeath { once_per_battle true  RestoreHealthPercent 50  Shield 4 }` |
| `OnDamageDealtEvery` | `every` | `OnDamageDealtEvery { every 7  DoubleCast 1  HealSelfCostPercent 50 }` |
| `OnStatusChange` | `status`, `at`, `mode` (`at_least`/`at_most`/`equal`), `when` (`start`/`end`/`change`/`any`), `once_per_battle`, `once_per_turn` | `OnStatusChange { status Madness  at 5  when change  Madness -5  DamageUp 2 }` |
| `OnMoved` | `min_steps`, `once_per_turn` | `OnMoved { min_steps 2  SpeedUp 1 }` |
| `OnFacingChanged` | `once_per_turn` | `OnFacingChanged { once_per_turn true  Shield 1 }` |
| `OnTileTurns` | `tile` (`Water`/`Fire`/`Oil`/`TallGrass`/`Bramble`/`Poison`/`Honey`/`*`), `turns`, `reset_off_tile` | `OnTileTurns { tile Water  turns 2  Die 1 }` |
| `OnPickupCollect` | `match`, `every`, `once_per_turn` | `OnPickupCollect { match "*"  every 3  DamageUp 1 }` |
| `OnTurnTimeout` | *(none; use `EndTurn 1` to pass the turn)* | `OnTurnTimeout { EndTurn 1  Fear 1 }` |
| `OnHealthGateCrossed` | *(pairs with `HealthDamageGate`)* | `OnHealthGateCrossed { BlockDamage turn  DamageUp 2 }` |
| `OnCounterspell` | *(pairs with `CounterspellMark`; use `OnCaster { ... }` for the countered caster)* | `OnCounterspell { Shield 2  OnCaster { Bruise 2 } }` |

**Board-event triggers** (filter by `tag`, `near`, `while`, `limit`; act with `give`, `ability`, `move`, `remove`):

| Part | What it does |
|---|---|
| `PassiveOnCorpsePop { give { DamageUp 1 } }` | Trigger when a corpse pops. |
| `PassiveOnEnemySpell { give { Shield 2 } }` | Trigger when an enemy casts a spell. |
| `PassiveOnElementUsed { element Fire give { Shield 1 } }` | Trigger when an ability with that element is used. |
| `PassiveOnWake { give { DamageUp 2 } }` | Trigger when a hit wakes you from Sleep. |
| `PassiveOnEnemyTurnEnd { near 2 give { SpeedUp 1 } }` | Trigger when an enemy ends its turn. |

### When an ally takes a hit

Put `PassiveOnAllyLethalHit` (lethal hits only) or `PassiveOnAllyHit` (any damaging hit) in `passives`. Supports tier 1 and tier 2 differences automatically.

```gon
PassiveOnAllyLethalHit {
    SwapPositions 1
    RedirectDamageToSource 1
    DamageMultiplier 0.5
}
```

| Action | What it does |
|---|---|
| `SwapPositions 1` | Swap places with the ally. If the swap fails, the rest of the block is skipped. |
| `RedirectDamageToSource 1` | Take the hit in their place, even if you didn't swap. |
| `DamageMultiplier 0.5` | Scale the damage, rounding up. Without a redirect, the ally takes the scaled hit. |
| `Range N` | Only trigger if the ally is within N tiles. |
| `Brace N` | Give the passive holder N Brace before the hit. |
| `Give { Shield 2 }` | Give the passive holder any listed statuses before the hit. |
| `Cast X` | Have the passive holder cast ability X after the hit. |

### Damage, status and defense invariants

| Part | What it does |
|---|---|
| `StatusNonLethal { status Burn }` | Damage ticks from that status (or `*` for any status tick) leave you at 1 HP instead of killing you. |
| `MinStatusStacks { status Burn min 3 }` | Keep a status from dropping below `min` stacks on ticks, removals, or turn start. |
| `StatusDamageMult { status Sleep percent 200 enemies_only false }` | Multiply your damage against targets carrying `status` (also recognizes Oracle dreamers for `Sleep`). |
| `MissingStatusDamageCap { status Sleep cap 1 enemies_only true }` | Cap your damage against targets that do NOT have `status`. |
| `ConsumeStatusOnHit { status Sleep target victim amount 0 enemies_only false }` | Strip `amount` stacks (`0` = all) of `status` on `victim` or `self` when your attack lands (for `Sleep` on `victim`, always wakes sleepers). |
| `MaxDamageTaken { cap 5 }` | Cap single-hit incoming damage using flat `cap`, `percent` of max HP, or `root` (`floor(root * sqrt(damage))`). |
| `DamageGamble { chance 50 double 50 }` | Incoming hits have a chance to either double or deal zero damage. |
| `ImmuneToKillEffects { }` | Ignore instant-kill effects like `Die` and `VaporizeCorpse`. |
| `SelfDamageScale { percent 50 }` | Scale damage you deal to yourself. |
| `StatusCrit { status Blind per 5 }` | Each stack of Blind on you raises the chance of taking a crit by 5%. |
| `RetaliationBonus { percent 25 }` | Deal 25% more damage to anyone who has damaged you. |
| `ReflectDamage { percent 10 }` | Reflect 10% of incoming physical damage. |
| `DebuffRedirect { area 1 }` | Pass incoming debuffs to an adjacent enemy (`area 0` = any enemy). |
| `ProjectileBounce { percent 50 count 1 }` | Allied shots that hit you bounce to the nearest enemy for `percent`% damage. |
| `ExplosiveAttack { per 4 max 4 }` | Basic attacks explode; harder hits grow the radius up to `max`. |
| `Aura { status LuckUp stacks 2 range 1 }` | Units within `range` tiles hold `stacks` of `status` (`reverse true`: you hold it instead). |
| `StatusGain { gained RangeUp grant LuckUp }` | Gain `grant` whenever you gain `gained`. |
| `KeepTemporaryStatus { status Shield }` | Temporary stacks of `status` (or `*` for all) become permanent. |
| `ScaleInflictedStatus { status Poison percent 200 add 0 }` | Scale positive stacks of statuses you inflict (`*` for all). |
| `ScaleReceivedStatus { status Burn percent 50 add 0 }` | Scale positive stacks of statuses you receive (`*` for all). |
| `StatusApplyGate { status Poison counter LuckUp min 2 }` | You can only inflict `status` while holding at least `min` stacks of `counter`. |
| `Uncleansable { status Burn }` | Prevent `status` (or `*` for all) on you from being cleansed or purged. |
| `StatusTick { status Adrenaline per_turn -1 min 0 max 10 when turn_end }` | Tick any status up or down at `turn_start` or `turn_end`, clamped to `[min, max]`. |
| `ShieldOnlyHealth { carry_over true }` | Replace HP with Shield (set starting Shield with vanilla `StatusOnBattleStart { Shield ... }`). |
| `EffectSwap { from X to Y }` | Cancel effect X and run `Y 1` instead (for status swaps, use vanilla `ReceivedStatusReplacement`). |
| `ElementSwap { from Fire to Grass }` | Convert outgoing element `from` to `to`. |
| `StatusToCast { status Burn cast X }` | Applying `status` forces the target to cast `X` instead. |
| `HealMissingBonus { percent 10 }` | Your heals restore an extra `percent`% of the target's missing HP. |
| `HealToRegen { status X reduce 2 }` | Your heals apply `status` instead of restoring HP. |
| `ManaOverflow { }` | Allies hit by your spell gain half the mana you spent. |

### Boss, encounter and minion building blocks

| Part | What it does |
|---|---|
| `HealthDamageGate { lines [66 33] mode percent shield false }` | Stop incoming hits at HP% (or flat HP) lines and optionally Shield break. Pair with `OnHealthGateCrossed { BlockDamage turn  FleeMove X  ... }`. |
| `AiControlled { }` | Hand this unit's turns over to the AI. |
| `HostileToAll { }` | Treat every other unit on the board as an enemy. |
| `SinkVisual { shroud WaterShroud depth 100 }` | Visually sink the unit into a liquid shroud clip on any tile. |
| `UntargetableToEnemies { }` | Hide the unit from enemy targeting during enemy turns (pair with `SinkVisual` for submerge). |
| `DoubleDeath { side self }` | Run death triggers a second time (`self`, `allies`, `enemies` or `any`). |
| `CounterspellMark { status Fear consume 1 }` | Cancel an enemy spell when marked with `status` (or on self), consuming `consume` stacks. Pair with `OnCounterspell { ... }`. |
| `TempPassive { pool disorders turns 2 }` | Grant a random temporary passive from `pool` for `turns` turns, then roll a fresh one (`skip`, `popup`, `hold`). |
| `ReplaceSpellAfterCast { pool Fighter scope self }` | Replace a cast spell with a spell from `pool` (`scope self` or `all`, `keep_upgrade`, `upgrade2`, `class`). |

### Costs, extra HUD slots, Spell Decks and OptionBar

| Part | What it does |
|---|---|
| `HealthManaCost { scale 100 min_cost 1 allow_lethal true use_shield false exclude_tag "" }` | Pay spell mana costs directly in HP instead of mana (non-hit: ignores Brace, Bruise, Hex, Thorns, Sleep-wake; skips SpendMana triggers; lets a lethal spell resolve before dying). Pair with `CostColor`. |
| `CostColor { color blood tag "" }` | Tint the native spell button's mana number for spells on this unit (optionally filtered by `tag`). |
| `FormulaManaCost { formula "mana - stacks(Shield)" tag "" }` | Rewrite spell mana costs using any Scratchpost formula (`mana`, stats, `stacks(X)`, `round`, `tier`). Composes with `ClampManaCost` and `HealthManaCost`. |
| `OscillatingManaCost { min_percent 50 max_percent 150 step 25 tag "" }` | Oscillate spell mana costs up and down each turn between `min_percent`% and `max_percent`%. |
| `ClampManaCost { min 1 max 99 tag "" }` | Clamp effective spell mana cost between `min` and `max`. |
| `GrantExtraSpell { ability X ability2 Y enemies false }` | Grant an extra clickable native HUD spell button (up to 6 total extra HUD buttons; up to 3 stacked `BonusAbility` runner-ups also stay clickable in `bBonusSpell2..4`). |
| `SpellDeck { cards [ A B C ] hand_size 3 reshuffle true label HAND }` | Pure spell-deck/hand storage rendered directly into free extra HUD buttons (overflow hand spells page with `< >`). Compose draws with `StatusOnBattleStart { DrawSpell N }` / `StatusEachTurnBegin { DrawSpell N }`, and discards with `on_cast { discard_from_hand true }` or `DiscardSpell`. |
| `OptionBar { label FORM options [ A B ] statuses [ Shield SpeedUp ] once_per_turn false }` | Minimal clickable `< [Option] >` selector that toggles statuses on the unit. Compose with vanilla `PassiveWhileHasStatus { GrantExtraSpell ... }` or `OnStatusChange` to drive stances, forms, or toolkits with zero hotkeys. |
| `FreeRepeatSpells { }` | Once you've cast a spell, it's free for the rest of the fight. |
| `RandomOtherSpell { chance 30 }` | Each cast has a `chance`% chance to use a different spell instead. |
| `ForceBasicAttack { ability X }` | Keep `X` as your basic attack even if you transform (add `internal { force_basic_attack_id X }` to `X`). |
| `WeaponAsMove { }` | Use your weapon's ability to move. |
| `PickupCast { match CATNIP cast X }` | Cast `X` when you pick up matching pickups. |
| `PickupSwap { from [Food] to X }` | Turn matching drops into `X`. |
| `StepSpawn { ability X }` | Cast `X` on each tile you leave. |
| `EdgeWrap { }` | Walk off one edge of the board and come back on the opposite side. |
| `DragAround { }` | Drag the unit you're grappling along with you. |
| `AiIgnore { percent 49 }` | Enemies have a `percent`% chance to ignore you. |

## Effects

Use these anywhere the game accepts an effect: inside ability `effects {}`, `Conditional_*`, `ApplyToSource`, vanilla passives like `StatusOnBattleStart` / `StatusEachTurnBegin` / `StatusOnKill`, or any Scratchpost `On*` trigger.

| Effect | What it does |
|---|---|
| `Conditional_StatThreshold { }` | Run the effects inside if the target passes the stat check shown below. |
| `Conditional_StatusStacks { status Poison mode greater_or_equal amount 3 ... }` | Run the effects inside if the target's stacks of that status pass the check. |
| `Conditional_HealthPlusShield { mode less_or_equal amount 10 ... }` | Run the effects inside if the target's HP plus shield passes the check. |
| `Conditional_LivingTagCount { tag X side any mode greater_or_equal amount 3 ... }` | Run the effects inside if living units with tag X pass the check. |
| `Conditional_BoardEdge { max_distance 1 ... }` | Run the effects inside if the target is within `max_distance` tiles of the board edge. |
| `PayHealth N` | Direct non-hit HP payment (ignores Brace/Bruise/Hex/Thorns/Sleep-wake; feeds `OnDamageDealtEvery` self-cost tracking). |
| `RefillStatus { status Brace max 3 }` (or `RefillStatus "Brace:3"`) | Top up `status` to at least `max` stacks (compose with `StatusEachTurnBegin` or `On*` triggers). |
| `BlockDamage turn` (or `round`) | Block further incoming damage on this unit for the rest of the current turn or round. |
| `FleeMove MoveAbilityId` | Move the unit away from the source using `MoveAbilityId`. |
| `DropCarried 1` | Drop any unit/object currently being carried (`Consuming`). |
| `CureRandomDisorder 1` | Permanently remove one random disorder from the target. |
| `TakeDebuffs 1` | Take half the target's debuffs yourself. Use 2 to take them all. |
| `GiveDebuffs 1` | Push half of your debuffs onto the target. Use 2 to push them all. |
| `SwapPositions 1` | Swap places with the target anywhere on the board. |
| `TransformKeepHealth X` | Transform the target into unit X while keeping its current HP proportion and shield. |
| `ForceFace away` | Turn the target to face `x`, `-x`, `y`, `-y`, `toward`, `away`, `away_from_wall` or `random`. |
| `RemoveStatusPercent { status X percent 50 }` (or `RemoveStatusPercent "X:50"`) | Remove `percent`% of the stacks of `X` (`50` halves, `100` removes all). |
| `StopWeather Rain` | End the rain. Use `*` to clear all weather. |
| `ReloadSpell X` | Make spell `X` (`requires_reload`) ready to use again. |
| `DoubleRangedNow 1` | Put this after `NextTurnDoubleRangedDamage` to start the bonus this turn. |
| `DestroyItem head` | Destroy an equipped item in that slot (`head`, `face`, `neck`, `weapon`, `trinket`, `consumable` or `any`; skips quest items). |
| `PlaySound X` | Play sound clip `X` through the game's audio engine. |
| `DrawSpell N` | Draw N spells from the unit's `SpellDeck` draw pile into hand (reshuffling discard if empty). |
| `DiscardSpell N` (or `DiscardSpell AbilityId`) | Discard N spells (or a specific spell ID) from the unit's `SpellDeck` hand. |
| `AddSpellToDeck AbilityId` | Shuffle spell `AbilityId` into the unit's `SpellDeck` draw pile. |
| `RestoreUses N` (or `RestoreUses AbilityId` / `"*"`) | Restore uses on vanilla `uses_per_fight` / `once_per_fight` abilities directly. |
| `KeepTempInjury N` (or `KeepTempInjury burned`) | Mark N temporary battle injuries (or a specific injury slot such as `str`, `burned`, `bleeding`) permanent. |

```gon
Conditional_StatThreshold {
    mode less_or_equal
    threshold { int 0 }
    Die 1
    VaporizeCorpse 1
}
```

This kills the target and removes the corpse if the target has 0 Int or less. The check happens after the hit, so the hit itself can push Int low enough to trigger it.

It works like vanilla's `PassiveAtStatThreshold`. Pick a stat (`str`, `dex`, `con`, `int`, `spd`, `cha` or `lck`) and a comparison (`less`, `less_or_equal`, `equal`, `greater` or `greater_or_equal`).

If you're checking several stats and only one needs to pass, use `less_or_equal_any` or `greater_or_equal_any`.

Only effects with numeric values work here. You can't use `Else` or nest another effect block.

## Adventure and House Rules

Put these blocks in `.gon` files inside your mod's `Scratchpost/` folder (they work standalone without ReAbandoned).

| Rule | What it does |
|---|---|
| `node_confirm NodeName { text TEXT_KEY }` (or `node_warning`) | Open a Yes/No confirmation prompt before moving to map node `NodeName`. |
| `miniboss_quotes on { x 1078 y 255 start 140 end 300 }` | Show `boss_cutscene_info.gon` intro quotes for minibosses. |
| `cat_bubble Any { event run_start text "@TEXT_KEY" }` (or `cat_line`) | Add house cat speech bubbles filtered by class, house/cat stats (`comfort`, `int`, `cha`, etc.) or events (`run_start`, `won`, `lost`, `birth`, `kill`, etc.). |
| `shop_override TracyShop { to MyCustomShop }` | Redirect a shop ID to another shop definition when opened (`*` matches any shop). |
| `class_unlock MyClass { from Fighter when run_start chance 100 }` | Define custom class unlock triggers (`run_start`, `corpses`, `code`, `alone`, `turns`, etc.). |
| `class_hint BASE_TEXT_KEY { class MyClass key HINT_KEY }` | Swap a text key with unlock hints while `MyClass` is still locked (omit `class` for a fallback). |
| `run_start_grant Fighter { status Shield amount "2 * con" cast X every_battle false }` | Grant a status or cast an ability on matching cats (`*` for all classes) at the start of a run or every battle. |
| `class_slot ClassId { ability X ability2 Y }` | Give units of `ClassId` an extra native HUD button (`bClassSpell`), switching to `ability2` while their basic attack is upgraded. |
| `class_ui * { icon MyIconsClip medallion MyMedClip combat_bg MyBgClip }` | Mount custom SWF class icon, map medallion, and combat background symbols (loaded from any SWF in `swflist.txt`) without a separate DLL. |
| `levelup_look ClassId { tint "255,80,40" clip MyIconsClip frame 1 }` | Custom level-up spinner background tint (`tint` or `r`/`g`/`b`) and icon overlay (`clip` + `frame`) for a class. |
| `map_art MapClip { clip ReplacementClip }` | Swap a chapter map's SWF clip with `ReplacementClip` (names up to 15 letters; also accepts `to`). |
| `map_music ChapterName { nodes "N1,N2*" music track_id fallback default_track }` | Play a custom music track on matching chapter/node names. |
| `folder_levels FolderName` / `boss_named_only` / `boss_rush` / `map_edges` | Standalone encounter and map rules (load `.lvl` files from a subfolder, restrict named bosses, configure boss-rush nodes, or customize map edge links). |
| `missing_ability` / `passive_levelups` / `stance_look` / `random_text` / `run_random_stats` / `random_roll_skip_class` / `temp_injuries` | Standalone class/text/level-up/injury rules enabled whenever declared in your mod's `Scratchpost/` rules. |
