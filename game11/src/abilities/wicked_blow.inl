bool IsTransferableDebuff(const char* status) {
    constexpr const char* kDebuffs[] = {
        "Bleed",         "Blind",       "Bruise",      "Burn",
        "Charmed",       "Confusion",   "DelayedPain", "Drowsy",
        "Fear",          "Hex",         "Immobile",    "Infested",
        "MagicWeakness", "Marked",      "Ostracized",  "Poison",
        "Rot",           "Scrambled",   "Sleep",       "SleepParalysis",
        "Slow",          "SpeedDown",   "Stun",         "Tarred",
        "Weakness",
    };
    for (const char* debuff : kDebuffs) {
        if (TextEquals(status, debuff)) {
            return true;
        }
    }
    return false;
}

bool IsWickedBlowAlwaysDebuffStatus(const char* status) {
    constexpr const char* kDebuffs[] = {
        "Attraction",       "Bleed",         "Blind",        "Bounty",
        "Burn",              "Charmed",       "Confusion",    "DelayedPain",
        "Doomed",            "SafeDoomed",    "Drowsy",       "Tangled",
        "Exhaustion",        "Fear",          "Freeze",       "Grappled",
        "HeatWave",          "Hex",           "Infested",     "Leeches",
        "Madness",           "PermanentMadness", "MagicWeakness", "ManaLeeches",
        "ProbeCharmed",      "Marked",        "Meaty",        "MissChance",
        "Muted",             "NoHealthRegen", "NoManaRegen",  "Ostracized",
        "Petrify",           "Poison",        "Possessed",    "DybbukPossessed",
        "Rot",               "Scrambled",     "ShortCircuit", "Sleep",
        "SleepParalysis",    "Slow",          "SoulLink",     "StatBounty",
        "Stun",              "Tarred",        "Weakness",     "Webbed",
        "Zombie",
    };
    for (const char* debuff : kDebuffs) {
        if (TextEquals(status, debuff)) {
            return true;
        }
    }
    return false;
}

int ComputeWickedBlowBonus(void* target, bool include_buffs, int per_stack,
                           bool ignore_brace) {
    if (!target) {
        return 0;
    }
    int bonus = 0;
    for (const StatusStackState& state : g_status_stack_states) {
        if (!state.character || !BruiseCharactersMatch(state.character, target) ||
            state.stacks == 0) {
            continue;
        }
        if (IsWickedBlowAlwaysDebuffStatus(state.status)) {
            if (state.stacks > 0) {
                bonus += state.stacks;
            }
        } else if (IsSignedStatModifierStatus(state.status)) {
            if (state.stacks < 0) {
                bonus += -state.stacks;
            } else if (include_buffs) {
                bonus += state.stacks;
            }
        }
    }
    bonus *= per_stack;
    if (ignore_brace) {
        bonus += ReadTrackedStatusStacks(target, "Brace");
    }
    return bonus;
}

void TransferDebuffs(void* recipient, void* donor, bool transfer_all,
                     void* damage_instance) {
    if (!recipient || !donor || recipient == donor) {
        return;
    }
    for (StatusStackState& state : g_status_stack_states) {
        if (!state.character || !BruiseCharactersMatch(state.character, donor) ||
            !IsTransferableDebuff(state.status) || state.stacks <= 0) {
            continue;
        }
        const int amount = transfer_all ? state.stacks : (state.stacks + 1) / 2;
        if (amount <= 0 ||
            !DispatchDirectStatus(donor, state.status, -amount, recipient,
                                  damage_instance) ||
            !DispatchDirectStatus(recipient, state.status, amount, recipient,
                                  damage_instance)) {
            continue;
        }
        TrackStatusEffect(donor, state.status, -amount);
        TrackStatusEffect(recipient, state.status, amount);
    }

    for (BruiseState& state : g_bruise_states) {
        if (!state.character || !BruiseCharactersMatch(state.character, donor) ||
            state.stacks <= 0) {
            continue;
        }
        const int amount = transfer_all ? state.stacks : (state.stacks + 1) / 2;
        if (DispatchDirectStatus(donor, "Bruise", -amount, recipient,
                                 damage_instance) &&
            DispatchDirectStatus(recipient, "Bruise", amount, recipient,
                                 damage_instance)) {
            TrackBruiseEffect(donor, -amount);
            TrackBruiseEffect(recipient, amount);
        }
    }
}
