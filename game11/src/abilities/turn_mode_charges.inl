volatile LONG g_turn_mode_charge_logs = 0;

GetAbilitiesFn TurnModeGetAbilities() {
    if (g_original_get_abilities) {
        return g_original_get_abilities;
    }
    if (!g_game_base || (!PrologueMatches(g_game_base, kGetAbilitiesRva, kExpectedGetAbilitiesPrologue,
                                          sizeof(kExpectedGetAbilitiesPrologue)) &&
                         !IsMewjectorHookEntry(g_game_base, kGetAbilitiesRva))) {
        return nullptr;
    }
    return reinterpret_cast<GetAbilitiesFn>(g_game_base + kGetAbilitiesRva);
}

struct TurnModeMove {
    void* ability;
    const AbilityKeywordInfo* k;
};

int CollectTurnModeMoves(void* unit, TurnModeMove* out) {
    GetAbilitiesFn get = TurnModeGetAbilities();
    if (!unit || !get) {
        return 0;
    }
    GameAbilityList list = {};
    get(unit, &list, 1);
    int n = 0;
    if (list.data && list.count <= 256 && IsReadableAddress(list.data, list.count * sizeof(void*))) {
        for (std::uint32_t i = 0; i < list.count && n < 16; ++i) {
            void* a = list.data[i];
            if (!a || !IsReadableAddress(static_cast<char*>(a) + kAbilityChargeCounterOffset, sizeof(int))) {
                continue;
            }
            const AbilityKeywordInfo* k = AbilityKeywords(a);
            if (k->turn_cycle > 1 || k->turn_group[0] || k->turn_random[0] || k->forced_only ||
                k->spawn_cap > 0) {
                out[n++] = {a, k};
            }
        }
    }
    return n;
}

void TurnModeHoldCharge(void* ability, int value) {
    char* base = static_cast<char*>(ability);
    if (IsWritableAddress(base + kAbilityChargeCounterOffset, sizeof(int))) {
        *reinterpret_cast<int*>(base + kAbilityChargeCounterOffset) = value;
    }
}

int TurnModeCharge(void* ability) {
    const char* base = static_cast<const char*>(ability);
    const int charge = IsReadableAddress(base + kAbilityChargeOffset, sizeof(int))
                           ? *reinterpret_cast<const int*>(base + kAbilityChargeOffset)
                           : 1;
    return charge > 0 ? charge : 1;
}

void TurnModeChargesTurnBegin(void* unit) {
    TurnModeMove moves[16];
    const int n = CollectTurnModeMoves(unit, moves);
    if (!n) {
        return;
    }
    const int turn = TurnCountOf(unit);
    for (int i = 0; i < n; ++i) {
        const char* name = moves[i].k->turn_random;
        bool first = name[0] != 0;
        for (int j = 0; j < i && first; ++j) {
            first = !TextEquals(moves[j].k->turn_random, name);
        }
        if (!first) {
            continue;
        }
        int open[16];
        int count = 0;
        for (int j = i; j < n; ++j) {
            if (TextEquals(moves[j].k->turn_random, name) && TurnSlotOpen(moves[j].k, turn)) {
                open[count++] = j;
            }
        }
        if (TurnRandomPick* p = FindTurnRandomPick(unit, name, true)) {
            void* primed = nullptr;
            if (ReadAt(unit, kCharacterPrimedAbilityOffset, &primed) && primed) {
                for (int j = i; j < n; ++j) {
                    if (moves[j].ability == primed && TextEquals(moves[j].k->turn_random, name)) {
                        p->last_used = primed;
                    }
                }
            }
            int fresh[16];
            const auto choices = REAT::Restrictions::PreferFresh(open, count, fresh,
                [&](int index) { return moves[index].ability != p->last_used; });
            const int* pool = choices.indices;
            const int pool_count = choices.count;
            p->turn = turn;
            p->ability = pool_count
                             ? moves[pool[NextUnitReactionRandom() % static_cast<std::uint64_t>(pool_count)]].ability
                             : nullptr;
        }
    }
    for (int i = 0; i < n; ++i) {
        const AbilityKeywordInfo* k = moves[i].k;
        bool out = !TurnSlotOpen(k, turn);
        const char* why = out ? "not its turn" : "its turn";
        if (k->forced_only) {
            out = true;
            why = "forced only";
        } else if (k->spawn_cap > 0 && SpawnCapReached(moves[i].ability, unit)) {
            out = true;
            why = "swarm full";
        }
        if (!out && TurnRandomOut(moves[i].ability, unit, k, turn)) {
            out = true;
            why = "not picked";
        }
        if (!out && k->no_repeat && k->turn_group[0]) {
            const TurnGroupState* g = FindTurnGroup(unit, k->turn_group, false);
            if (g && g->last_ability == moves[i].ability && REAT::Restrictions::PreviousSlot(g->last_turn, turn, k->turn_cycle)) {
                for (int j = 0; j < n; ++j) {
                    if (j != i && TextEquals(moves[j].k->turn_group, k->turn_group) &&
                        TurnSlotOpen(moves[j].k, turn)) {
                        out = true;
                        why = "used last time";
                    }
                }
            }
        }
        const int charge = TurnModeCharge(moves[i].ability);
        int* counter = reinterpret_cast<int*>(static_cast<char*>(moves[i].ability) + kAbilityChargeCounterOffset);
        if (out) {
            TurnModeHoldCharge(moves[i].ability, charge - 2);
        } else if (*counter < charge - 1) {
            TurnModeHoldCharge(moves[i].ability, charge - 1);
        }
        if (g_log && InterlockedIncrement(&g_turn_mode_charge_logs) <= 200) {
            char id[kIdBufSize] = {};
            AbilityIdText(moves[i].ability, id, sizeof(id));
            char text[200];
            wsprintfA(text, "turn_mode %s: turn %d starts %s (%s)", id, turn, out ? "greyed out" : "usable", why);
            Log(kOwner, text);
        }
    }
}

void TurnModeChargesAfterUse(void* ability, void* caster, const char* group) {
    TurnModeMove moves[16];
    const int n = CollectTurnModeMoves(caster, moves);
    for (int i = 0; i < n; ++i) {
        if (moves[i].ability != ability && TextEquals(moves[i].k->turn_group, group)) {
            TurnModeHoldCharge(moves[i].ability, TurnModeCharge(moves[i].ability) - 1);
        }
    }
}
