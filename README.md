![Scratchpost](promo/github_social_preview.png)

# Scratchpost

**Honesty note:** A lot of this DLL was written with heavy AI assistance, not going to pretend otherwise. Everything here is open source (MIT) so you can read it, build it yourself, or rip out parts for your own Mewgenics mod.

Scratchpost is a standalone `.gon` keyword, passive-part, open-effect trigger, HUD-slot, and rule library DLL for **Mewgenics** (**Game 1.1** and **Steam 1.2**). It lets mod authors compose mechanics that plain `.gon` cannot do without writing any C++.

Loading Scratchpost on its own with no consumer mods changes nothing in vanilla gameplay.

## Downloads

Grab prebuilt releases from the **[Releases](https://github.com/Ineedtranslationsoftware/Scratchpost-mewgenics-/releases)** page (or Nexus Mods):

- `Scratchpost-Game1.1.zip`: Runtime library for Mewgenics 1.1 (stable)
- `Scratchpost-Steam1.2.zip`: Runtime library for Mewgenics 1.2 (Steam beta)
- `ScratchpostShowoff-Game1.1.zip` / `ScratchpostShowoff-Steam1.2.zip`: Optional tiny demo mod showing modular `.gon` recipes
- `SHA256SUMS.txt`: Checksums for every release archive and `scratchpost.dll`

## Installing (Players)

1. Install and enable **Mewjector** in Mewtator.
2. Extract the `Scratchpost` folder from the zip matching your game build into `Mewtator/mods/`.
3. Enable **Scratchpost** and place it **above** any mod that uses it.

Only keep **one** copy of `scratchpost.dll` installed. Mods depending on Scratchpost should list it as a dependency instead of bundling a second copy of the DLL.

## Using Scratchpost in Your Mod

Drop a 2-line `scratchpost.ini` next to your mod's `description.json`:

```ini
[Scratchpost]
api=1
```

Then write Scratchpost keywords right inside your normal `.gon` files:

### Ability keywords

```gon
cost {
    mana 0
    uses_per_fight 2
    status_cost { status Shield  amount 2 }
    cost_color bone
}

target {
    max_ricochets 3
    ricochet_stop_on_hit true
}
```

### Orthogonal passive parts, formulas & open-effect triggers

```gon
passives {
    HealthManaCost { scale 100  allow_lethal true }
    CostColor { color blood }
    FormulaManaCost { formula "mana - stacks(Shield)" }
    ClampManaCost { min 1 }

    OnHitDealt {
        above 10
        OnTarget { Bruise 2 }
        Shield "2 + int / 3"
    }

    PassiveAtFullHealth {
        Aura { status LuckUp  stacks 2  range 1 }
    }
}
```

### Extra HUD slots, modular `SpellDeck`, and `OptionBar`

```gon
passives {
    SpellDeck {
        cards [ MyCardA MyCardB MyCardC ]
        hand_size 3
        reshuffle true
        label HAND
    }
    StatusOnBattleStart { DrawSpell 2 }
    StatusEachTurnBegin { DrawSpell 1 }

    OptionBar {
        label FORM
        options [ ShieldForm SpeedForm ]
        statuses [ Shield SpeedUp ]
    }
}
```

### Standalone adventure, house, SWF & map rules (`Scratchpost/*.gon`)

Put `.gon` rule files inside a `Scratchpost/` folder in your mod for standalone rules (`class_ui`, `levelup_look`, `map_art`, `map_music`, `miniboss_quotes`, `cat_bubble`, `node_confirm`, `shop_override`, `class_unlock`, `class_hint`, `run_start_grant`, `class_slot`, and more). All rule tables grow dynamically.

See **[KEYWORDS.md](KEYWORDS.md)** for the full keyword, passive-part, effect, and rule reference.

## Repository Layout

This public source release is exported with internal dev comments stripped (third-party MIT notices in `third_party/imgui/` are kept intact):

- `game11/`: Full single-translation-unit C++17 source for Mewgenics Game 1.1 (`class_gimmicks.cpp` + `src/` + `third_party/imgui/`)
- `steam12/`: Full single-translation-unit C++17 source for Mewgenics Steam 1.2 (updated RVAs/offsets in `src/core/game_addresses.inl` and `src/core/game_layout.inl`)
- `showoff/`: Optional `ScratchpostShowoff` example `.gon` mod
- `KEYWORDS.md`: Complete modder keyword reference
- `build.bat` & `CMakeLists.txt`: Portable MSVC x64 build scripts

Each game build compiles `class_gimmicks.cpp` as a single unity build with `/MT /O2 /GS- /GR- /EHs-c- /std:c++17` (static CRT, no VC++ redist required, no exceptions, no RTTI). Every hook checks expected bytes before patching; on a game update mismatch it logs to `chainloader.log` and skips safely.

## Building from Source

Requires **Visual Studio 2022** (or newer / Build Tools) with the **Desktop development with C++** workload (x64).

### Option A: `build.bat` (easiest)

From any terminal (no Developer Prompt required, `build.bat` locates Visual Studio automatically via `vswhere.exe`):

```bat
build.bat game11
build.bat steam12
```

Outputs:
- `build/game11/scratchpost.dll`
- `build/steam12/scratchpost.dll`

### Option B: CMake

```bat
cmake -B build-11 -A x64 -DSCRATCHPOST_TARGET=game11
cmake --build build-11 --config Release

cmake -B build-12 -A x64 -DSCRATCHPOST_TARGET=steam12
cmake --build build-12 --config Release
```

## Troubleshooting

- Restart Mewgenics after editing `.gon` files.
- Search Mewjector's `chainloader.log` for `Scratchpost` to inspect discovered consumer mods, rule counts, and parse warnings.
- Never invent a status ID. Every status must exist in vanilla or be registered by a status-core mod (such as CSF).

## License

- **Scratchpost**: MIT License (see [LICENSE.txt](LICENSE.txt)).
- **Dear ImGui** (`third_party/imgui/`): MIT License (see [LICENSE-ImGui.txt](LICENSE-ImGui.txt)).
