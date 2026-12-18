struct PostCreatorState {
    void* battle;
    bool recorded_bosses;

    bool effigy_phase2;
    void* effigy_dmg_unit;
    int effigy_dmg_hp;
    int effigy_dmg_shield;

    bool mother_dropped;
    bool mother_drop_queued;
    void* mother_unit;
    std::uint64_t mother_gen;
    void* mother_trigger_leg;
    std::uint64_t mother_trigger_gen;
    void* mother_lifted_legs[8];
    std::uint64_t mother_lifted_gens[8];
    int mother_lifted_count;
    bool mother_punt_pending;
    void* mother_punt_unit;
    std::uint64_t mother_punt_gen;
    bool mother_counter_pending;
    void* mother_counter_unit;
    std::uint64_t mother_counter_gen;
    void* mother_counter_target;
    std::uint64_t mother_counter_target_gen;

    bool ritual_active;
    void* ritual_prophet;
    std::uint64_t ritual_gen;
    BoardPosition ritual_anchor;
    BoardPosition ritual_corners[4];
    int ritual_corner_count;
    bool ritual_skip_interrupted;

    bool delirium_active;
    void* delirium_unit;
    std::uint64_t delirium_gen;
    int delirium_hp;
    int delirium_shield;
    bool delirium_shifted;
    bool delirium_need_shift;
    int delirium_shift_round;
    char delirium_last_form[kIdBufSize];
    unsigned char delirium_used[160];
    char delirium_tooltip_key[96];
    bool delirium_transforming;
    bool delirium_dying;
    bool delirium_echo_spawned;
    int delirium_last_pattern;
    void* delirium_echo;
    std::uint64_t delirium_echo_gen;
    bool delirium_pending_shift;
    char delirium_pending_id[kIdBufSize];
    int delirium_pending_size;
    bool delirium_pending_shifted;
    ULONGLONG delirium_flash_until;
    void* delirium_dmg_unit;
    int delirium_dmg_before;
};

PostCreatorState g_pc = {};

const char* DeliriumSourceFormId(const char* unit_id);
int DeliriumCandidateIndex(const char* unit_id);
bool IsTrackedDelirium(void* unit);

void PostCreatorResetIfNewBattle(void* unit) {
    void* battle = unit ? ReadBattleKey(unit) : nullptr;
    if (!battle || g_pc.battle == battle) {
        return;
    }
    g_pc = {};
    g_pc.battle = battle;
}

int ReadCharacterShield(void* unit) {
    if (!unit || !IsReadableAddress(static_cast<const char*>(unit) + kCharacterShieldOffset, sizeof(int))) {
        return 0;
    }
    return *reinterpret_cast<const int*>(static_cast<const char*>(unit) + kCharacterShieldOffset);
}

void WriteCharacterShield(void* unit, int shield) {
    if (!unit || !IsWritableAddress(static_cast<char*>(unit) + kCharacterShieldOffset, sizeof(int))) {
        return;
    }
    *reinterpret_cast<int*>(static_cast<char*>(unit) + kCharacterShieldOffset) = shield < 0 ? 0 : shield;
}

void WriteCharacterHealthAndMax(void* unit, int hp, int max_hp) {
    if (!unit) {
        return;
    }
    if (max_hp > 0 && IsWritableAddress(static_cast<char*>(unit) + kCharacterMaxHealthOffset, sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(unit) + kCharacterMaxHealthOffset) = max_hp;
    }
    if (IsWritableAddress(static_cast<char*>(unit) + kCharacterCurrentHealthOffset, sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(unit) + kCharacterCurrentHealthOffset) = hp < 0 ? 0 : hp;
    }
}

bool ReadCharacterFacingVec(void* unit, int* fx, int* fy) {
    if (!unit || !fx || !fy ||
        !IsReadableAddress(static_cast<const char*>(unit) + kCharacterFacingOffset, sizeof(int) * 2)) {
        return false;
    }
    *fx = *reinterpret_cast<const int*>(static_cast<const char*>(unit) + kCharacterFacingOffset);
    *fy = *reinterpret_cast<const int*>(static_cast<const char*>(unit) + kCharacterFacingOffset + sizeof(int));
    return (*fx != 0 || *fy != 0);
}

bool UnitHasMoreTurnsThisRound(void* unit) {
    if (!unit || !g_turn_manager_getter) {
        return false;
    }
    void* manager = g_turn_manager_getter(unit);
    if (!manager || !IsReadableAddress(static_cast<const char*>(manager) + 0x118, 0x18)) {
        return false;
    }
    TurnNode* sentinel = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    TurnNode* current = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x128);
    if (!sentinel || !current || current == sentinel || !IsReadableAddress(current, sizeof(TurnNode))) {
        return false;
    }
    int guard = 0;
    for (TurnNode* node = current->next; node && node != sentinel; node = node->next) {
        if (++guard > 256 || !IsReadableAddress(node, sizeof(TurnNode))) {
            break;
        }
        if (node->kind != 7 && node->character == unit) {
            return true;
        }
    }
    return false;
}

bool ReadUnitDefinitionId(void* unit, char* out, SIZE_T cap) {
    if (!unit || !out || cap == 0) {
        return false;
    }
    out[0] = 0;
    const void* data = BulletUnitData(unit);
    if (!data || !IsReadableAddress(static_cast<const char*>(data) + kBossTableKeyOffset, 32)) {
        return false;
    }
    if (!StdStringReadValue(static_cast<const char*>(data) + kBossTableKeyOffset, out, cap) || !out[0]) {
        return false;
    }
    const char* source = DeliriumSourceFormId(out);
    if (source != out) {
        CopyRuleText(out, cap, source);
    }
    return true;
}

bool UnitDefIdIs(void* unit, const char* want) {
    char uid[kIdBufSize] = {};
    return ReadUnitDefinitionId(unit, uid, sizeof(uid)) && TextEquals(uid, want);
}

void RecordBattleBossesSeen(void* any_unit) {
    if (g_pc.recorded_bosses || !any_unit) {
        return;
    }
    void* units[128];
    const int n = CollectBoardUnits(any_unit, units, 128);
    if (n <= 0) {
        return;
    }
    g_pc.recorded_bosses = true;
    for (int i = 0; i < n; ++i) {
        void* u = units[i];
        if (!u || WhistlePlayerCat(u) || IsTrackedDelirium(u)) {
            continue;
        }
        char uid[kIdBufSize] = {};
        if (!ReadUnitDefinitionId(u, uid, sizeof(uid))) {
            continue;
        }
        const void* data = BulletUnitData(u);
        void* props = data ? GonFieldNode(data, "properties") : nullptr;
        char type_str[32] = {};
        const bool boss_type = props && ReadGonFieldString(props, "type", type_str, sizeof(type_str)) &&
                               TextEquals(type_str, "boss");
        if (!boss_type && DeliriumCandidateIndex(uid) < 0) {
            continue;
        }
        char flag_key[128] = {};
        wsprintfA(flag_key, "reat_seen_%s", uid);
        if (!SaveHasFlag(flag_key)) {
            SaveSetFlag(flag_key);
        }
    }
}

bool EffigyAnyCatFacing(void* effigy) {
    BoardPosition ep{};
    if (!effigy || !ForecastUnitTile(effigy, &ep)) {
        return false;
    }
    void* cats[16];
    const int n = CollectPlayerCats(effigy, cats, 16);
    for (int i = 0; i < n; ++i) {
        if (!FollowUpCharacterAlive(cats[i])) {
            continue;
        }
        BoardPosition cp{};
        int fx = 0, fy = 0;
        if (!ForecastUnitTile(cats[i], &cp) || !ReadCharacterFacingVec(cats[i], &fx, &fy)) {
            continue;
        }
        const int dx = ep.x - cp.x;
        const int dy = ep.y - cp.y;
        if (dx * fx + dy * fy > 0) {
            return true;
        }
    }
    return false;
}

void EffigyBeforeDamage(void* target) {
    if (!target || !UnitDefIdIs(target, "REATEffigy")) {
        return;
    }
    PostCreatorResetIfNewBattle(target);
    g_pc.effigy_dmg_unit = target;
    g_pc.effigy_dmg_hp = ReadCurrentHealth(target);
    g_pc.effigy_dmg_shield = ReadCharacterShield(target);
}

void EffigyAfterDamage(void* target) {
    if (!target || g_pc.effigy_dmg_unit != target) {
        return;
    }
    g_pc.effigy_dmg_unit = nullptr;
    const int old_hp = g_pc.effigy_dmg_hp;
    const int old_sh = g_pc.effigy_dmg_shield;
    int cur_hp = ReadCurrentHealth(target);
    int cur_sh = ReadCharacterShield(target);

    if (old_sh > 0 && cur_sh == old_sh && cur_hp < old_hp) {
        const int pierced = old_hp - cur_hp;
        if (pierced <= cur_sh) {
            cur_sh -= pierced;
            cur_hp = old_hp;
        } else {
            const int overflow = pierced - cur_sh;
            cur_sh = 0;
            cur_hp = old_hp - overflow;
            if (cur_hp < 0) cur_hp = 0;
        }
        WriteCharacterShield(target, cur_sh);
        WriteCharacterHealthAndMax(target, cur_hp, 0);
    }

    if (!g_pc.effigy_phase2 && cur_sh <= 100) {
        g_pc.effigy_phase2 = true;
        Log(kOwner, "The Effigy: Shield <= 100, Phase 2 active");
    }
}

void EffigyFlipTargetToFace(void* effigy, void* turn_action) {
    if (!effigy || !turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10, sizeof(std::uint64_t))) {
        return;
    }
    BoardPosition ep{}, tp{};
    const std::uint64_t packed = *reinterpret_cast<const std::uint64_t*>(static_cast<const char*>(turn_action) + 0x10);
    if (!ForecastUnitTile(effigy, &ep) || !ReadBoardPosition(packed, &tp)) {
        return;
    }
    void* cats[16];
    const int n = CollectPlayerCats(effigy, cats, 16);
    for (int i = 0; i < n; ++i) {
        BoardPosition cp{};
        if (!FollowUpCharacterAlive(cats[i]) || !ForecastUnitTile(cats[i], &cp)) {
            continue;
        }
        if (cp.x == tp.x && cp.y == tp.y) {
            const int dx = ep.x - cp.x;
            const int dy = ep.y - cp.y;
            BoardPosition dir{0, 0};
            if (std::abs(dx) >= std::abs(dy)) {
                dir.x = dx >= 0 ? 1 : -1;
            } else {
                dir.y = dy >= 0 ? 1 : -1;
            }
            BoardRingFace(cats[i], dir);
            break;
        }
    }
}

void EffigyEndOfLastTurnCheck(void* effigy) {
    if (!effigy || !g_pc.effigy_phase2 || !FollowUpCharacterAlive(effigy)) {
        return;
    }
    if (UnitHasMoreTurnsThisRound(effigy)) {
        return;
    }
    BoardPosition ep{};
    if (!ForecastUnitTile(effigy, &ep)) {
        return;
    }
    void* cats[16];
    const int n = CollectPlayerCats(effigy, cats, 16);
    for (int i = 0; i < n; ++i) {
        if (!FollowUpCharacterAlive(cats[i])) {
            continue;
        }
        BoardPosition cp{};
        int fx = 0, fy = 0;
        if (!ForecastUnitTile(cats[i], &cp) || !ReadCharacterFacingVec(cats[i], &fx, &fy)) {
            continue;
        }
        const int dist = std::abs(cp.x - ep.x) + std::abs(cp.y - ep.y);
        if (dist == 1 && cp.x + fx == ep.x && cp.y + fy == ep.y) {
            CastUnitAbilityAt(effigy, "REATEffigyNeckSnap", cp);
        }
    }
}

void* g_mother_remembered_unit = nullptr;
std::uint64_t g_mother_remembered_gen = 0;

void PostCreatorNoteUnit(void* character) {
    if (!character || !UnitDefIdIs(character, "REATMotherLunarian")) {
        return;
    }
    std::uint64_t gen = 0;
    if (!ReadCharacterGeneration(character, &gen)) {
        return;
    }
    g_mother_remembered_unit = character;
    g_mother_remembered_gen = gen;
    void* battle = ReadBattleKey(character);
    if (battle && g_pc.battle == battle) {
        g_pc.mother_unit = character;
        g_pc.mother_gen = gen;
    }
}

void* FindMotherLunarianUnit(void* reference_unit) {
    if (!reference_unit) {
        return nullptr;
    }
    void* units[128];
    const int n = CollectBoardUnits(reference_unit, units, 128);
    for (int i = 0; i < n; ++i) {
        if (UnitDefIdIs(units[i], "REATMotherLunarian")) {
            return units[i];
        }
    }
    void* battle = ReadBattleKey(reference_unit);
    auto valid_mother = [&](void* u, std::uint64_t gen) -> bool {
        if (!u || !CharacterGenerationIs(u, gen) || !UnitDefIdIs(u, "REATMotherLunarian") ||
            !FollowUpCharacterAlive(u)) {
            return false;
        }
        void* mb = ReadBattleKey(u);
        return !battle || !mb || mb == battle;
    };
    if (valid_mother(g_pc.mother_unit, g_pc.mother_gen)) {
        return g_pc.mother_unit;
    }
    if (valid_mother(g_mother_remembered_unit, g_mother_remembered_gen)) {
        g_pc.mother_unit = g_mother_remembered_unit;
        g_pc.mother_gen = g_mother_remembered_gen;
        return g_mother_remembered_unit;
    }
    return nullptr;
}

bool MotherTileFreeForDrop(void* reference_unit, const BoardPosition& p) {
    if (!DukeTileFree(reference_unit, p)) {
        return false;
    }
    void* blocker = FindBlockerAtPosition(reference_unit, p);
    if (!blocker) {
        return true;
    }
    return UnitDefIdIs(blocker, "REATMotherLunarianLeg");
}

bool MotherPickLandingSpot(void* reference_unit, BoardPosition* out) {
    int w = 0, h = 0;
    if (!reference_unit || !out || !ReadTacticsGridSize(reference_unit, &w, &h) || w < 2 || h < 2 ||
        w > 64 || h > 64) {
        return false;
    }
    const BoardPosition anchor{4, 4};
    for (int pass = 0; pass < 2; ++pass) {
        const int max_d = pass == 0 ? 6 : 128;
        int count = 0;
        for (int y = 0; y + 2 <= h; ++y) {
            for (int x = 0; x + 2 <= w; ++x) {
                if (ActTwoDistance({x, y}, anchor) > max_d) {
                    continue;
                }
                bool free = true;
                for (int dy = 0; dy < 2 && free; ++dy) {
                    for (int dx = 0; dx < 2 && free; ++dx) {
                        free = MotherTileFreeForDrop(reference_unit, {x + dx, y + dy});
                    }
                }
                if (free && NextUnitReactionRandom() % static_cast<std::uint64_t>(++count) == 0) {
                    *out = {x, y};
                }
            }
        }
        if (count > 0) {
            return true;
        }
    }
    return false;
}

void RunMotherDropCallback(std::uintptr_t) {
    if (g_pc.mother_dropped) {
        return;
    }
    void* mother = g_pc.mother_unit;
    if (!mother || !CharacterGenerationIs(mother, g_pc.mother_gen) || !FollowUpCharacterAlive(mother)) {
        g_pc.mother_drop_queued = false;
        Log(kOwner, "Mother Lunarian: drop callback aborted (Mother no longer valid/alive)");
        return;
    }
    g_pc.mother_dropped = true;
    BoardPosition spot{4, 3};
    MotherPickLandingSpot(mother, &spot);
    const bool cast_ok = CastUnitAbilityAt(mother, "REATMotherDrop", spot);
    char msg[160];
    wsprintfA(msg, "Mother Lunarian: 2 legs lifted -> dropping into Phase 2 at (%d, %d) (cast=%d)",
              spot.x, spot.y, cast_ok ? 1 : 0);
    Log(kOwner, msg);
}

void RunMotherLegsLeaveCallback(std::uintptr_t) {
    if (g_pc.mother_dropped) {
        return;
    }
    void* ref = g_pc.mother_trigger_leg;
    if (!ref || !CharacterGenerationIs(ref, g_pc.mother_trigger_gen)) {
        g_pc.mother_drop_queued = false;
        return;
    }
    void* mother = FindMotherLunarianUnit(ref);
    if (!mother) {
        g_pc.mother_drop_queued = false;
        Log(kOwner, "Mother Lunarian: 2 legs lifted but Mother unit was not found");
        return;
    }
    std::uint64_t mgen = 0;
    if (!ReadCharacterGeneration(mother, &mgen)) {
        g_pc.mother_drop_queued = false;
        return;
    }
    g_pc.mother_unit = mother;
    g_pc.mother_gen = mgen;
    void* units[128];
    const int n = CollectBoardUnits(ref, units, 128);
    for (int i = 0; i < n; ++i) {
        if (UnitDefIdIs(units[i], "REATMotherLunarianLeg") && FollowUpCharacterAlive(units[i])) {
            BoardPosition lp{};
            if (ForecastUnitTile(units[i], &lp)) {
                CastUnitAbilityAt(units[i], "REATMotherLegLeave", lp);
            }
        }
    }
    if (!QueueGameCallback(ref, &RunMotherDropCallback, 0)) {
        RunMotherDropCallback(0);
    }
}

void MotherNoteLegLifted(void* leg) {
    if (!leg || g_pc.mother_dropped) {
        return;
    }
    PostCreatorResetIfNewBattle(leg);
    std::uint64_t gen = 0;
    if (!ReadCharacterGeneration(leg, &gen)) {
        return;
    }
    for (int i = 0; i < g_pc.mother_lifted_count; ++i) {
        if (g_pc.mother_lifted_legs[i] == leg && g_pc.mother_lifted_gens[i] == gen) {
            return;
        }
    }
    if (g_pc.mother_lifted_count < 8) {
        g_pc.mother_lifted_legs[g_pc.mother_lifted_count] = leg;
        g_pc.mother_lifted_gens[g_pc.mother_lifted_count] = gen;
        ++g_pc.mother_lifted_count;
    }
    if (g_pc.mother_lifted_count >= 2 && !g_pc.mother_drop_queued) {
        g_pc.mother_drop_queued = true;
        g_pc.mother_trigger_leg = leg;
        g_pc.mother_trigger_gen = gen;
        if (!QueueGameCallback(leg, &RunMotherLegsLeaveCallback, 0)) {
            RunMotherLegsLeaveCallback(0);
        }
    }
}

int MotherFootprintDistance(const BoardPosition& mp, const BoardPosition& p) {
    const int dx = p.x < mp.x ? (mp.x - p.x) : (p.x > mp.x + 1 ? (p.x - (mp.x + 1)) : 0);
    const int dy = p.y < mp.y ? (mp.y - p.y) : (p.y > mp.y + 1 ? (p.y - (mp.y + 1)) : 0);
    return dx + dy;
}

void RunMotherPuntCallback(std::uintptr_t) {
    if (!g_pc.mother_punt_pending) {
        return;
    }
    g_pc.mother_punt_pending = false;
    void* mother = g_pc.mother_punt_unit;
    if (!mother || !CharacterGenerationIs(mother, g_pc.mother_punt_gen) || !FollowUpCharacterAlive(mother)) {
        return;
    }
    BoardPosition mp{};
    if (!ForecastUnitTile(mother, &mp) || mp.x < 0 || mp.y < 0) {
        return;
    }
    void* units[128];
    const int n = CollectBoardUnits(mother, units, 128);
    void* alien = nullptr;
    for (int i = 0; i < n; ++i) {
        if (units[i] == mother || !FollowUpCharacterAlive(units[i]) || WhistlePlayerCat(units[i])) {
            continue;
        }
        char uid[kIdBufSize] = {};
        if (!ReadUnitDefinitionId(units[i], uid, sizeof(uid))) {
            continue;
        }
        if (!TextEquals(uid, "GreenProber") && !TextEquals(uid, "YellowBlaster") && !TextEquals(uid, "GreyAlien")) {
            continue;
        }
        BoardPosition ap{};
        if (!ForecastUnitTile(units[i], &ap)) {
            continue;
        }
        if (MotherFootprintDistance(mp, ap) == 1) {
            alien = units[i];
            break;
        }
    }
    if (!alien) {
        return;
    }
    void* cats[16];
    const int nc = CollectPlayerCats(mother, cats, 16);
    void* cat = nullptr;
    BoardPosition cp{};
    int best_cat_d = 999;
    for (int i = 0; i < nc; ++i) {
        BoardPosition p{};
        if (!FollowUpCharacterAlive(cats[i]) || !ForecastUnitTile(cats[i], &p)) {
            continue;
        }
        const int d = MotherFootprintDistance(mp, p);
        if (d < best_cat_d) {
            best_cat_d = d;
            cat = cats[i];
            cp = p;
        }
    }
    if (!cat) {
        return;
    }
    CastUnitAbilityAt(mother, "REATMotherPuntImpact", cp);
}

void RunMotherCounterCallback(std::uintptr_t) {
    if (!g_pc.mother_counter_pending) {
        return;
    }
    g_pc.mother_counter_pending = false;
    void* mother = g_pc.mother_counter_unit;
    void* attacker = g_pc.mother_counter_target;
    if (!mother || !attacker || !CharacterGenerationIs(mother, g_pc.mother_counter_gen) ||
        !CharacterGenerationIs(attacker, g_pc.mother_counter_target_gen) ||
        !FollowUpCharacterAlive(mother) || !FollowUpCharacterAlive(attacker)) {
        return;
    }
    BoardPosition mp{}, ap{};
    if (!ForecastUnitTile(mother, &mp) || !ForecastUnitTile(attacker, &ap) || mp.x < 0 || mp.y < 0) {
        return;
    }
    if (ap.x < mp.x - 1 || ap.x > mp.x + 2 || ap.y < mp.y - 1 || ap.y > mp.y + 2) {
        return;
    }
    BoardPosition kick_dir{0, 0};
    if (ap.x < mp.x) {
        kick_dir.x = -1;
    } else if (ap.x > mp.x + 1) {
        kick_dir.x = 1;
    }
    if (ap.y < mp.y) {
        kick_dir.y = -1;
    } else if (ap.y > mp.y + 1) {
        kick_dir.y = 1;
    }
    if (kick_dir.x != 0 && kick_dir.y != 0) {
        kick_dir.y = 0;
    }
    CastUnitAbilityAt(mother, "REATMotherKickCounter", ap, (kick_dir.x || kick_dir.y) ? &kick_dir : nullptr);
}

void MotherAfterHitCounter(void* mother, void* attacker) {
    if (!mother || !attacker || !FollowUpCharacterAlive(mother) ||
        !WhistlePlayerCat(attacker) || !FollowUpCharacterAlive(attacker)) {
        return;
    }
    BoardPosition mp{}, ap{};
    int fx = 0, fy = 0;
    if (!ForecastUnitTile(mother, &mp) || !ForecastUnitTile(attacker, &ap) ||
        mp.x < 0 || mp.y < 0 || !ReadCharacterFacingVec(mother, &fx, &fy)) {
        return;
    }
    if (ap.x < mp.x - 1 || ap.x > mp.x + 2 || ap.y < mp.y - 1 || ap.y > mp.y + 2) {
        return;
    }
    const bool behind = (fx > 0 && ap.x < mp.x) || (fx < 0 && ap.x > mp.x + 1) ||
                        (fy > 0 && ap.y < mp.y) || (fy < 0 && ap.y > mp.y + 1);
    if (behind) {
        return;
    }
    std::uint64_t mgen = 0, agen = 0;
    if (!ReadCharacterGeneration(mother, &mgen) || !ReadCharacterGeneration(attacker, &agen)) {
        return;
    }
    g_pc.mother_counter_pending = true;
    g_pc.mother_counter_unit = mother;
    g_pc.mother_counter_gen = mgen;
    g_pc.mother_counter_target = attacker;
    g_pc.mother_counter_target_gen = agen;
    if (!QueueGameCallback(mother, &RunMotherCounterCallback, 0)) {
        RunMotherCounterCallback(0);
    }
}

void SkinProphetExecuteHuddle(void* caster) {
    if (!caster || !FollowUpCharacterAlive(caster)) {
        return;
    }
    void* cats[16];
    const int n = CollectPlayerCats(caster, cats, 16);
    BoardPosition pos[16] = {};
    bool alive[16] = {};
    for (int i = 0; i < n; ++i) {
        alive[i] = FollowUpCharacterAlive(cats[i]) && ForecastUnitTile(cats[i], &pos[i]);
    }
    int total_drained = 0;
    for (int i = 0; i < n; ++i) {
        if (!alive[i]) {
            continue;
        }
        bool has_adj = false;
        for (int j = 0; j < n && !has_adj; ++j) {
            if (i != j && alive[j] && (std::abs(pos[i].x - pos[j].x) + std::abs(pos[i].y - pos[j].y) == 1)) {
                has_adj = true;
            }
        }
        if (has_adj) {
            continue;
        }
        const int hp = ReadCurrentHealth(cats[i]);
        const int loss = hp / 2;
        if (loss > 0) {
            WriteCharacterHealthAndMax(cats[i], hp - loss, 0);
            total_drained += loss;
        }
    }
    if (total_drained > 0) {
        const int cur = ReadCurrentHealth(caster);
        const int max_hp = ReadMaxHealth(caster);
        int next = cur + total_drained;
        if (max_hp > 0 && next > max_hp) {
            next = max_hp;
        }
        WriteCharacterHealthAndMax(caster, next, 0);
    }
}

void SkinProphetExecuteLottery(void* prophet) {
    if (!prophet || !g_turn_manager_getter) {
        return;
    }
    void* manager = g_turn_manager_getter(prophet);
    if (!manager || !IsReadableAddress(static_cast<const char*>(manager) + 0x118, 0x18)) {
        return;
    }
    TurnNode* sentinel = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    TurnNode* current = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x128);
    if (!sentinel || !current || current == sentinel) {
        return;
    }
    TurnNode* nodes[64] = {};
    int count = 0;
    int guard = 0;
    for (TurnNode* node = current->next; node && node != sentinel && count < 64; node = node->next) {
        if (++guard > 256 || !IsWritableAddress(node, sizeof(TurnNode) + 8)) {
            break;
        }
        if (node->kind == 7 || node->character == prophet || !node->character) {
            continue;
        }
        nodes[count++] = node;
    }
    for (int i = count - 1; i > 0; --i) {
        const int j = static_cast<int>(NextUnitReactionRandom() % static_cast<std::uint64_t>(i + 1));
        if (i == j) {
            continue;
        }
        void* tmp_ch = nodes[i]->character;
        nodes[i]->character = nodes[j]->character;
        nodes[j]->character = tmp_ch;
        auto* gen_i = reinterpret_cast<std::uint64_t*>(reinterpret_cast<char*>(nodes[i]) + 0x20);
        auto* gen_j = reinterpret_cast<std::uint64_t*>(reinterpret_cast<char*>(nodes[j]) + 0x20);
        const std::uint64_t tmp_g = *gen_i;
        *gen_i = *gen_j;
        *gen_j = tmp_g;
    }
}

void SkinProphetFireCommandment(void* prophet) {
    BoardPosition pp{};
    if (!prophet || !FollowUpCharacterAlive(prophet) || !ForecastUnitTile(prophet, &pp)) {
        return;
    }
    const int pick = static_cast<int>(NextUnitReactionRandom() % 3ULL);
    if (pick == 0) {
        CastUnitAbilityAt(prophet, "REATSkinCmdHuddle", pp);
        SkinProphetExecuteHuddle(prophet);
        Log(kOwner, "Skin Prophet: interrupted -> Commandment: Huddle Up");
    } else if (pick == 1) {
        CastUnitAbilityAt(prophet, "REATSkinCmdLottery", pp);
        SkinProphetExecuteLottery(prophet);
        Log(kOwner, "Skin Prophet: interrupted -> Commandment: Lottery");
    } else {
        static const char* const wills[4] = {
            "REATSkinWillSpread", "REATSkinWillKneel", "REATSkinWillRoulette", "REATSkinWillGoAway"
        };
        const char* will = wills[NextUnitReactionRandom() % 4ULL];
        CastUnitAbilityAt(prophet, will, pp);
        Log(kOwner, "Skin Prophet: interrupted -> Commandment: King's Will");
    }
}

void SkinProphetBeginRitual(void* prophet) {
    BoardPosition pp{};
    if (!prophet || !ForecastUnitTile(prophet, &pp)) {
        return;
    }
    std::uint64_t gen = 0;
    if (!ReadCharacterGeneration(prophet, &gen)) {
        return;
    }
    g_pc.ritual_active = true;
    g_pc.ritual_prophet = prophet;
    g_pc.ritual_gen = gen;
    g_pc.ritual_anchor = pp;
    g_pc.ritual_corner_count = 0;

    static const int kDx[4] = {-1, 1, -1, 1};
    static const int kDy[4] = {-1, -1, 1, 1};
    int w = 10, h = 10;
    ReadTacticsGridSize(prophet, &w, &h);
    for (int i = 0; i < 4; ++i) {
        BoardPosition c{pp.x + kDx[i], pp.y + kDy[i]};
        if (c.x < 0 || c.y < 0 || c.x >= w || c.y >= h || TileHoldsAnyUnit(prophet, c) || !DukeTileFree(prophet, c)) {
            if (!ActTwoSpace(prophet, pp, 1, 3, 1, &c)) {
                continue;
            }
        }
        g_pc.ritual_corners[g_pc.ritual_corner_count++] = c;
        CastUnitAbilityAt(prophet, "REATSkinRitualSpawnCorpse", c);
    }
}

void SkinProphetResolveRitual(void* prophet) {
    if (!g_pc.ritual_active || g_pc.ritual_prophet != prophet ||
        !CharacterGenerationIs(prophet, g_pc.ritual_gen)) {
        return;
    }
    g_pc.ritual_active = false;
    BoardPosition pp{};
    if (!FollowUpCharacterAlive(prophet) || !ForecastUnitTile(prophet, &pp)) {
        return;
    }
    int stun_stacks = 0;
    const bool stunned = ReadLiveStatusStacksByName(prophet, "Stun", &stun_stacks) && stun_stacks > 0;
    bool intact = !stunned && pp.x == g_pc.ritual_anchor.x && pp.y == g_pc.ritual_anchor.y &&
                  g_pc.ritual_corner_count >= 4;

    void* units[128];
    const int n = CollectBoardUnits(prophet, units, 128);
    void* matched[4] = {};
    int matched_count = 0;
    if (intact) {
        for (int c = 0; c < g_pc.ritual_corner_count && intact; ++c) {
            bool found = false;
            for (int i = 0; i < n; ++i) {
                if (!UnitDefIdIs(units[i], "REATDeadServant")) {
                    continue;
                }
                BoardPosition up{};
                if (ForecastUnitTile(units[i], &up) && up.x == g_pc.ritual_corners[c].x &&
                    up.y == g_pc.ritual_corners[c].y) {
                    matched[matched_count++] = units[i];
                    found = true;
                    break;
                }
            }
            if (!found) {
                intact = false;
            }
        }
    }

    if (intact) {
        for (int i = 0; i < matched_count; ++i) {
            DispatchVanillaEffect(matched[i], "Vaporize", 1, prophet);
        }
        BoardPosition spot{};
        if (ActTwoSpace(prophet, pp, 1, 3, 1, &spot)) {
            CastUnitAbilityAt(prophet, "REATSkinRitualFuse", spot);
            Log(kOwner, "Skin Prophet: Cardinal ritual complete -> fused Throbbing Cardinal");
        }
    } else {
        SkinProphetFireCommandment(prophet);
    }
}

void SkinProphetStemSplitCast(void* caster) {
    if (!caster || !FollowUpCharacterAlive(caster)) {
        return;
    }
    void* cats[16];
    const int n = CollectPlayerCats(caster, cats, 16);
    void* living[16];
    int count = 0;
    for (int i = 0; i < n; ++i) {
        if (FollowUpCharacterAlive(cats[i])) {
            living[count++] = cats[i];
        }
    }
    if (count == 0) {
        return;
    }
    for (int shot = 0; shot < 2; ++shot) {
        void* pick = living[NextUnitReactionRandom() % static_cast<std::uint64_t>(count)];
        BoardPosition cp{};
        if (ForecastUnitTile(pick, &cp)) {
            CastUnitAbilityAt(caster, "REATSkinClotLob", cp);
        }
    }
}

void SkinProphetBloodCloneOnDie(void* dying_cat) {
    if (!dying_cat || !WhistlePlayerCat(dying_cat)) {
        return;
    }
    BoardPosition cp{};
    if (!ForecastUnitTile(dying_cat, &cp)) {
        return;
    }
    void* units[128];
    const int n = CollectBoardUnits(dying_cat, units, 128);
    bool near_prophet = false;
    for (int i = 0; i < n && !near_prophet; ++i) {
        if (!FollowUpCharacterAlive(units[i])) {
            continue;
        }
        if (!UnitDefIdIs(units[i], "REATSkinProphet") &&
            !UnitDefIdIs(units[i], "REATThrobbingCardinal")) {
            continue;
        }
        BoardPosition pp{};
        if (ForecastUnitTile(units[i], &pp) && (std::abs(pp.x - cp.x) + std::abs(pp.y - cp.y) <= 3)) {
            near_prophet = true;
        }
    }
    if (near_prophet) {
        const void* gon = AbilityDefinitionGon("REATSkinSpawnBloodClone");
        void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
        if (GonNodeType(node) == 0 || !DispatchEffectNode(dying_cat, "ForceUseAbility", node)) {
            Log(kOwner, "Skin Prophet: the Blood Clone ability has no self_force field; no clone");
            return;
        }
        Log(kOwner, "Skin Prophet: cat downed within 3 tiles -> Blood Clone queued");
    }
}

struct DeliriumCandidate {
    const char* unit_id;
    const char* chapter;
    const char* house_boss;
    const char* unlock_boss;
    int size;
};

static const DeliriumCandidate kDeliriumPool[] = {
    {"BomberRat",       "alley",      nullptr, nullptr,        1},
    {"QueenHippo",      "alley",      nullptr, "queenhippo",   1},
    {"Fatso",           "sewers",     nullptr, nullptr,        2},
    {"Flushmaster",     "sewers",     nullptr, nullptr,        1},
    {"RatKing",         "sewers",     nullptr, "ratking",      2},
    {"BigSlime",        "caves",      nullptr, nullptr,        2},
    {"Chubs",           "junkyard",   nullptr, nullptr,        1},
    {"Nubs",            "junkyard",   nullptr, nullptr,        1},
    {"Trampy",          "junkyard",   nullptr, nullptr,        1},
    {"Dybbuk",          "boneyard",   nullptr, nullptr,        1},
    {"MaggotLord",      "boneyard",   nullptr, nullptr,        2},
    {"ThrobbingKing",   "meatworld",  nullptr, nullptr,        2},
    {"Zodiac",          "desert",     nullptr, nullptr,        1},
    {"Gambit",          "desert",     nullptr, "gambit",       1},
    {"Johnny",          "bunker",     nullptr, nullptr,        2},
    {"Lenny",           "bunker",     nullptr, nullptr,        1},
    {"Bumblefoot",      "bunker",     nullptr, "bumblefoot",   2},
    {"Tormentor",       "core",       nullptr, nullptr,        3},
    {"Cerberubs",       "core",       nullptr, nullptr,        2},
    {"AlienBeast",      "crater",     nullptr, nullptr,        3},
    {"RockyBobo",       "crater",     nullptr, nullptr,        2},

    {"AstroZombie",     "moon",       nullptr, nullptr,        1},
    {"Spewer",          "lab",        nullptr, nullptr,        1},
    {"StacyMutant",     "lab",        nullptr, nullptr,        1},
    {"LordBunga",       "iceage",     nullptr, nullptr,        2},
    {"IceElemental",    "iceage",     nullptr, nullptr,        1},
    {"GirlDino",        "jurassic",   nullptr, nullptr,        2},
    {"BoyDino",         "jurassic",   nullptr, nullptr,        2},
    {"Hitler",          "future",     nullptr, nullptr,        2},
    {"LightningElemental", "future",  nullptr, nullptr,        1},

    {"TheMother",       "theend",     nullptr, nullptr,        3},
    {"TheBloat",        "theend",     nullptr, nullptr,        1},
    {"DustDevil",       nullptr,      nullptr, nullptr,        1},
    {"SpiderQueen",     nullptr,      nullptr, nullptr,        2},
    {"TheCoven",        nullptr,      nullptr, nullptr,        3},
    {"MoonHead",        nullptr,      nullptr, nullptr,        3},
    {"MamaMaggotTina",  nullptr,      nullptr, nullptr,        2},
    {"ColorlessCat_Tutorial", nullptr, nullptr, nullptr,       1},
    {"Guillotina1",     nullptr,      "guillotina_1", nullptr, 2},
    {"Guillotina2Body", nullptr,      "guillotina_2", nullptr, 2},
    {"Guillotina3Body", nullptr,      "guillotina_3", nullptr, 2},
    {"Guillotina3Head", nullptr,      "guillotina_3", nullptr, 1},
    {"Pyrophina",       nullptr,      "pyrophina", nullptr,    2},
    {"Zaratana",        nullptr,      "zaratana", nullptr,     2},
    {"Terminator1",     nullptr,      "terminator_1", nullptr, 1},
    {"Terminator2",     nullptr,      "terminator_2", nullptr, 1},
    {"REATBoonBrown",   nullptr,      nullptr, nullptr,        1},
    {"REATCount",       nullptr,      nullptr, nullptr,        1},
    {"REATDukeOfFlies", nullptr,      nullptr, nullptr,        2},
    {"REATMuertito",    nullptr,      nullptr, nullptr,        1},
    {"REATSkinProphet", nullptr,      nullptr, nullptr,        1},
    {"REATMirage",      nullptr,      nullptr, nullptr,        1},
    {"REATMirageNight", nullptr,      nullptr, nullptr,        1},
    {"REATEffigy",      nullptr,      nullptr, nullptr,        1},
    {"REATDaniel",      nullptr,      nullptr, nullptr,        1},
    {"REATDamnSquirrel",nullptr,      nullptr, nullptr,        1},
    {"REATTherizino",   nullptr,      nullptr, nullptr,        1},
    {"REATDrillSargeant", nullptr,    nullptr, nullptr,        2},
    {"REATWar",         nullptr,      nullptr, nullptr,        1},
    {"REATCentaur",     nullptr,      nullptr, nullptr,        2},
    {"REATWaxKnight",   nullptr,      nullptr, nullptr,        1},
    {"REATLittleHorn",  nullptr,      nullptr, nullptr,        1},
    {"REATAntrax",      nullptr,      nullptr, nullptr,        3},
    {"FighterCat",      "alley",      nullptr, nullptr,        1},
    {"HunterCat",       "alley",      nullptr, nullptr,        1},
    {"MageCat",         "alley",      nullptr, nullptr,        1},
    {"TankCat",         "alley",      nullptr, nullptr,        1},
    {"JesterCat",       "alley",      nullptr, nullptr,        1},
    {"ThiefCat",        "desert",     nullptr, nullptr,        1},
    {"MedicCat",        "desert",     nullptr, nullptr,        1},
    {"ButcherCat",      "desert",     nullptr, nullptr,        1},
    {"NecroCat",        "desert",     nullptr, nullptr,        1},
    {"DruidCat",        "lab",        nullptr, nullptr,        1},
    {"MonkCat",         "lab",        nullptr, nullptr,        1},
    {"PsychicCat",      "lab",        nullptr, nullptr,        1},
    {"TinkererCat",     "lab",        nullptr, nullptr,        1},
    {"CanCreeper",      "junkyard",   nullptr, nullptr,        1},
    {"InfestedDuo",     "crater",     nullptr, nullptr,        1},
    {"CaveCatDad",      "iceage",     nullptr, nullptr,        1},
    {"CaveCatMom",      "iceage",     nullptr, nullptr,        1},
    {"CaveCatBaby",     "iceage",     nullptr, nullptr,        1},
    {"Chupacabra",      nullptr,      nullptr, nullptr,        1},
    {"Hellspawn",       nullptr,      nullptr, nullptr,        1},
    {"WhiteRabbit",     nullptr,      nullptr, nullptr,        1},
    {"GlowingBear",     nullptr,      nullptr, nullptr,        2},
    {"Death",           nullptr,      nullptr, nullptr,        1},
    {"TaintedFighterCat", nullptr,    nullptr, nullptr,        1},
    {"TaintedHunterCat", nullptr,     nullptr, nullptr,        1},
    {"TaintedMageCat",  nullptr,      nullptr, nullptr,        1},
    {"REATGutterman",   nullptr,      nullptr, nullptr,        1},
    {"REATGuttertank",  nullptr,      nullptr, nullptr,        1},
    {"REATRatMatriarch", nullptr,     nullptr, nullptr,        1},
    {"REATPhlegyas",    nullptr,      nullptr, nullptr,        2},
    {"REATKittenBall",  nullptr,      nullptr, nullptr,        2},
    {"REATFleshPillar", nullptr,      nullptr, nullptr,        2},
    {"REATSwarmshal",   nullptr,      nullptr, nullptr,        1},
    {"REATRumbleBee",   nullptr,      nullptr, nullptr,        2},
    {"REATRoyalJelly",  nullptr,      nullptr, nullptr,        1},
    {"REATBroodmama",   nullptr,      nullptr, nullptr,        2},
};

constexpr const char* kDeliriumLookPrefix = "REATDeliriumLook_";
constexpr const char* kDeliriumFormPrefix = "REATDeliriumForm_";

int DeliriumCandidateIndex(const char* unit_id) {
    if (!unit_id || !unit_id[0]) {
        return -1;
    }
    constexpr int kTotal = static_cast<int>(sizeof(kDeliriumPool) / sizeof(kDeliriumPool[0]));
    for (int i = 0; i < kTotal; ++i) {
        if (TextEquals(kDeliriumPool[i].unit_id, unit_id)) {
            return i;
        }
    }
    return -1;
}

const char* DeliriumSourceFormId(const char* unit_id) {
    const char* const prefixes[] = {kDeliriumLookPrefix, kDeliriumFormPrefix};
    for (const char* prefix : prefixes) {
        if (TextStartsWith(unit_id, prefix)) {
            const int index = DeliriumCandidateIndex(unit_id + StringLength(prefix));
            if (index >= 0) {
                return kDeliriumPool[index].unit_id;
            }
        }
    }
    return unit_id;
}

const void* DeliriumCharacterDefinition(const char* unit_id) {
    if (!g_game_base || !unit_id || !unit_id[0]) {
        return nullptr;
    }
    const char* const* table = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(table, sizeof(void*)) || !*table) {
        return nullptr;
    }
    const void* definition = GonFieldNode(*table + 0x38, unit_id);
    return GonNodeType(definition) == 3 ? definition : nullptr;
}

bool DeliriumFindVariant(const char* prefix, const char* source_id, const char* parent_id,
                         bool need_graphics, char* output, SIZE_T capacity) {
    char variant_id[kIdBufSize] = {};
    const SIZE_T length = StringLength(prefix) + StringLength(source_id);
    if (length >= sizeof(variant_id) || length >= capacity) {
        return false;
    }
    wsprintfA(variant_id, "%s%s", prefix, source_id);
    const void* definition = DeliriumCharacterDefinition(variant_id);
    char parent[kIdBufSize] = {};
    if (!definition || !ReadGonFieldString(definition, "variant_of", parent, sizeof(parent)) ||
        !TextEquals(parent, parent_id)) {
        return false;
    }
    if (need_graphics && GonNodeType(GonFieldNode(definition, "graphics")) != 3) {
        return false;
    }
    CopyRuleText(output, capacity, variant_id);
    return true;
}

bool DeliriumResolveLook(const char* source_id, char* output, SIZE_T capacity) {
    if (!source_id || !output || capacity == 0 || StringLength(source_id) >= capacity) {
        return false;
    }
    CopyRuleText(output, capacity, source_id);
    if (DeliriumCandidateIndex(source_id) < 0) {
        return false;
    }
    char form_id[kIdBufSize] = {};
    const bool adapted =
        DeliriumFindVariant(kDeliriumFormPrefix, source_id, source_id, false, form_id, sizeof(form_id)) &&
        StringLength(form_id) < capacity;
    if (adapted) {
        CopyRuleText(output, capacity, form_id);
    }
    return DeliriumFindVariant(kDeliriumLookPrefix, source_id, adapted ? form_id : source_id, true, output,
                               capacity) ||
           adapted;
}

bool IsTrackedDelirium(void* unit) {
    if (!unit) {
        return false;
    }
    if (UnitDefIdIs(unit, "REATDelirium")) {
        return true;
    }
    return g_pc.delirium_active && g_pc.delirium_unit == unit &&
           CharacterGenerationIs(unit, g_pc.delirium_gen);
}

int DeliriumPickCandidate(int* out_size) {
    constexpr int kTotal = static_cast<int>(sizeof(kDeliriumPool) / sizeof(kDeliriumPool[0]));
    int eligible[kTotal];
    int count = 0;
    for (int i = 0; i < kTotal; ++i) {
        const DeliriumCandidate& c = kDeliriumPool[i];
        char seen_flag[128] = {};
        wsprintfA(seen_flag, "reat_seen_%s", c.unit_id);
        bool fought = SaveHasFlag(seen_flag);
        if (!fought && c.chapter && SaveCompletedChapter(c.chapter)) {
            if (!c.unlock_boss || IsBossUnlockedInSave(c.unlock_boss)) {
                fought = true;
            }
        }
        if (!fought && c.house_boss && SaveCompletedHouseBoss(c.house_boss)) {
            fought = true;
        }
        if (fought) {
            eligible[count++] = i;
        }
    }
    if (count == 0) {
        for (int i = 0; i < kTotal; ++i) {
            eligible[count++] = i;
        }
    }
    constexpr int kUsedCap = static_cast<int>(sizeof(g_pc.delirium_used));
    int choices[kTotal];
    int choice_count = 0;
    for (int i = 0; i < count; ++i) {
        const int idx = eligible[i];
        if (idx >= kUsedCap || !g_pc.delirium_used[idx]) {
            choices[choice_count++] = idx;
        }
    }
    if (choice_count == 0) {
        for (int i = 0; i < count; ++i) {
            const int idx = eligible[i];
            if (idx < kUsedCap) {
                g_pc.delirium_used[idx] = 0;
            }
            if (count == 1 || !g_pc.delirium_last_form[0] ||
                !TextEquals(kDeliriumPool[idx].unit_id, g_pc.delirium_last_form)) {
                choices[choice_count++] = idx;
            }
        }
        if (choice_count == 0) {
            for (int i = 0; i < count; ++i) {
                choices[choice_count++] = eligible[i];
            }
        }
    }
    const int pick = choices[NextUnitReactionRandom() % static_cast<std::uint64_t>(choice_count)];
    if (out_size) *out_size = kDeliriumPool[pick].size;
    return pick;
}

void DeliriumWriteExactHealth(void* unit, int hp, int shield) {
    if (!unit) {
        return;
    }
    char* base = static_cast<char*>(unit);
    int con = 0;
    if (IsReadableAddress(base + kCharacterConStatOffset, sizeof(int))) {
        con = *reinterpret_cast<const int*>(base + kCharacterConStatOffset);
    }
    if (IsWritableAddress(base + kCharacterMaxHealthBaseOffset, sizeof(int))) {
        *reinterpret_cast<int*>(base + kCharacterMaxHealthBaseOffset) = 900 - con * 4;
    }
    if (IsWritableAddress(base + kCharacterMaxHealthOffset, sizeof(int))) {
        *reinterpret_cast<int*>(base + kCharacterMaxHealthOffset) = 900;
    }
    if (hp < 0) hp = 0;
    if (hp > 900) hp = 900;
    if (IsWritableAddress(base + kCharacterCurrentHealthOffset, sizeof(int))) {
        *reinterpret_cast<int*>(base + kCharacterCurrentHealthOffset) = hp;
    }
    WriteCharacterShield(unit, shield);
}

void DeliriumSyncHealth(void* unit) {
    if (!unit || !g_pc.delirium_active || g_pc.delirium_transforming || g_pc.delirium_dying ||
        g_pc.delirium_hp <= 0 || UnitIsDead(unit)) {
        return;
    }
    const int raw_max = ReadMaxHealth(unit);
    const int raw_hp = ReadCurrentHealth(unit);
    if (raw_max == 900) {
        if (raw_hp > 0 && raw_hp != g_pc.delirium_hp) {
            char msg[160];
            wsprintfA(msg, "Delirium pool: %d -> %d (its own health changed)", g_pc.delirium_hp, raw_hp);
            Log(kOwner, msg);
            g_pc.delirium_hp = raw_hp;
        }
        g_pc.delirium_shield = ReadCharacterShield(unit);
        return;
    }
    char msg[160];
    wsprintfA(msg, "Delirium pool: max read %d (health %d), put back %d/900", raw_max, raw_hp, g_pc.delirium_hp);
    Log(kOwner, msg);
    DeliriumWriteExactHealth(unit, g_pc.delirium_hp, g_pc.delirium_shield);
}

void RunDeliriumEnforceHealth(std::uintptr_t) {
    if (!g_pc.delirium_active || !g_pc.delirium_unit ||
        !CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen) ||
        UnitIsDead(g_pc.delirium_unit)) {
        return;
    }
    DeliriumSyncHealth(g_pc.delirium_unit);
}

void DeliriumEnforceTrackedHealth() {
    if (!g_pc.delirium_active || g_pc.delirium_transforming || g_pc.delirium_dying ||
        g_pc.delirium_hp <= 0 || !g_pc.delirium_unit ||
        !CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen) ||
        UnitIsDead(g_pc.delirium_unit)) {
        return;
    }
    DeliriumSyncHealth(g_pc.delirium_unit);
}

bool DeliriumRecountBefore(void* unit, int* keep) {
    if (!unit || !keep || !g_pc.delirium_active || g_pc.delirium_transforming || g_pc.delirium_dying ||
        unit != g_pc.delirium_unit || !CharacterGenerationIs(unit, g_pc.delirium_gen)) {
        return false;
    }
    *keep = ReadCurrentHealth(unit);
    return true;
}

void DeliriumRecountAfter(void* unit, int keep) {
    if (ReadMaxHealth(unit) == 900) {
        return;
    }
    WriteMaxHealth(unit, 900);
    if (keep > 900) keep = 900;
    if (keep > 0 && ReadCurrentHealth(unit) != keep) {
        WriteCurrentHealth(unit, keep);
    }
}

void* DeliriumFindEcho(void* any_unit) {
    if (g_pc.delirium_echo && CharacterGenerationIs(g_pc.delirium_echo, g_pc.delirium_echo_gen) &&
        !UnitIsDead(g_pc.delirium_echo)) {
        return g_pc.delirium_echo;
    }
    if (!any_unit) {
        return nullptr;
    }
    void* units[128];
    const int n = CollectBoardUnits(any_unit, units, 128);
    for (int i = 0; i < n; ++i) {
        if (UnitDefIdIs(units[i], "REATDeliriumEcho") && !UnitIsDead(units[i])) {
            std::uint64_t gen = 0;
            ReadCharacterGeneration(units[i], &gen);
            g_pc.delirium_echo = units[i];
            g_pc.delirium_echo_gen = gen;
            return units[i];
        }
    }
    return nullptr;
}

void DeliriumSyncEchoPos(void* any_unit) {
    if (!g_pc.delirium_active || !g_pc.delirium_unit ||
        !CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen)) {
        return;
    }
    void* echo = DeliriumFindEcho(any_unit ? any_unit : g_pc.delirium_unit);
    if (!echo) {
        return;
    }
    BoardPosition dp{}, ep{};
    if (!ForecastUnitTile(g_pc.delirium_unit, &dp)) {
        return;
    }
    if (ForecastUnitTile(echo, &ep) && ep.x == dp.x && ep.y == dp.y) {
        return;
    }
    TacticsObjectMoveFn move_fn = g_original_tactics_move
                                      ? g_original_tactics_move
                                      : (g_game_base ? reinterpret_cast<TacticsObjectMoveFn>(g_game_base + kTacticsObjectMoveRva) : nullptr);
    void* to = FindCharacterTacticsObject(echo);
    if (move_fn && to) {
        const std::uint64_t packed =
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(dp.x)) |
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(dp.y)) << 32);
        move_fn(to, packed, true, false);
    }
}

void DeliriumPrimeNextPattern(void* echo) {
    if (!echo || !g_pc.delirium_active || !g_pc.delirium_unit ||
        !CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen) ||
        UnitIsDead(g_pc.delirium_unit)) {
        return;
    }
    DeliriumSyncEchoPos(echo);
    void* primed = nullptr;
    if (IsReadableAddress(static_cast<const char*>(echo) + kCharacterPrimedAbilityOffset, sizeof(void*))) {
        primed = *reinterpret_cast<void* const*>(static_cast<const char*>(echo) + kCharacterPrimedAbilityOffset);
    }
    if (primed) {
        return;
    }
    static const char* const kPatterns[5] = {
        "REATDeliriumCross",
        "REATDeliriumDiag",
        "REATDeliriumRing",
        "REATDeliriumStar",
        "REATDeliriumOuterRing",
    };
    int pick = static_cast<int>(NextUnitReactionRandom() % 5ULL);
    if (pick == g_pc.delirium_last_pattern) {
        pick = (pick + 1 + static_cast<int>(NextUnitReactionRandom() % 4ULL)) % 5;
    }
    g_pc.delirium_last_pattern = pick;
    BoardPosition dp{};
    if (ForecastUnitTile(g_pc.delirium_unit, &dp)) {
        CastUnitAbilityAt(echo, kPatterns[pick], dp, nullptr, true);
    }
}

void DeliriumKillEcho(void* any_unit) {
    void* echo = DeliriumFindEcho(any_unit);
    if (echo) {
        g_pc.delirium_echo = nullptr;
        DispatchVanillaEffect(echo, "Die", 1, echo);
    }
}

void DeliriumUpdateTooltipKey(void* unit) {
    g_pc.delirium_tooltip_key[0] = 0;
    if (!unit) {
        return;
    }
    const void* data = BulletUnitData(unit);
    void* gfx = data ? GonFieldNode(data, "graphics") : nullptr;
    if (!gfx || !ReadGonFieldString(gfx, "tooltip", g_pc.delirium_tooltip_key, sizeof(g_pc.delirium_tooltip_key))) {
        CopyRuleText(g_pc.delirium_tooltip_key, sizeof(g_pc.delirium_tooltip_key), "ENEMY_REAT_DELIRIUM_DESC");
    }
}

void GarbleDeliriumWideText(void* out_text) {
    unsigned char* s = static_cast<unsigned char*>(out_text);
    if (!s || !IsReadableAddress(s, 0x20)) {
        return;
    }
    const std::uint64_t size = *reinterpret_cast<const std::uint64_t*>(s + 0x10);
    const std::uint64_t cap = *reinterpret_cast<const std::uint64_t*>(s + 0x18);
    if (size == 0 || size > 4096 || cap < size) {
        return;
    }
    wchar_t* text = cap > 7 ? *reinterpret_cast<wchar_t**>(s) : reinterpret_cast<wchar_t*>(s);
    if (!text || !IsWritableAddress(text, size * sizeof(wchar_t))) {
        return;
    }
    static const wchar_t kGlyphs[] = L"#@%?!$*&~^/\\|_=+013579X";
    constexpr unsigned int kGlyphCount = static_cast<unsigned int>(sizeof(kGlyphs) / sizeof(wchar_t)) - 1;
    const unsigned int tick = static_cast<unsigned int>(GetTickCount64() / 90ULL);
    int depth = 0;
    for (std::uint64_t i = 0; i < size; ++i) {
        const wchar_t c = text[i];
        if (c == L'[' || c == L'{') {
            ++depth;
            continue;
        }
        if ((c == L']' || c == L'}') && depth > 0) {
            --depth;
            continue;
        }
        if (depth > 0 || c == L' ' || c == L'\n' || c == L'\r' || c == L'\t') {
            continue;
        }
        unsigned int h = static_cast<unsigned int>(i) * 2654435761u ^ tick * 2246822519u ^ static_cast<unsigned int>(c) * 3266489917u;
        h ^= h >> 15;
        h *= 0x85EBCA6Bu;
        h ^= h >> 13;
        const unsigned int roll = h % 100u;
        if (roll < 58u) {
            text[i] = kGlyphs[(h >> 8) % kGlyphCount];
        } else if (roll < 82u) {
            if (c >= L'a' && c <= L'z') {
                text[i] = static_cast<wchar_t>(c - L'a' + L'A');
            } else if (c >= L'A' && c <= L'Z') {
                text[i] = static_cast<wchar_t>(c - L'A' + L'a');
            }
        }
    }
}

void* DeliriumGarbleLookup(StringsLookupFn original, void* database, void* out_text, void* key) {
    if (!key || !IsReadableAddress(key, sizeof(GameString))) {
        return nullptr;
    }
    const GameString* k = static_cast<const GameString*>(key);
    const char* text = k->capacity >= 16 ? *reinterpret_cast<const char* const*>(k->inline_or_ptr)
                                         : k->inline_or_ptr;
    if (!text || k->size == 0 || k->size >= 96 || k->capacity < k->size || !IsReadableAddress(text, k->size)) {
        return nullptr;
    }
    const bool is_base_desc =
        k->size == 24 && MemoryEquals(text, "ENEMY_REAT_DELIRIUM_DESC", 24);
    bool is_form_desc = false;
    if (!is_base_desc && g_pc.delirium_active && g_pc.delirium_unit &&
        CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen) &&
        !UnitIsDead(g_pc.delirium_unit) && g_pc.delirium_tooltip_key[0]) {
        const SIZE_T want_len = StringLength(g_pc.delirium_tooltip_key);
        if (k->size == want_len && MemoryEquals(text, g_pc.delirium_tooltip_key, want_len)) {
            is_form_desc = true;
        }
    }
    if (!is_base_desc && !is_form_desc) {
        return nullptr;
    }
    void* result = original(database, out_text, key);
    GarbleDeliriumWideText(out_text);
    return result;
}

constexpr int kMaxDeliriumLayerImgs = 64;
struct DeliriumBoisvertBank {
    bool scanned;
    char base[kMaxDeliriumLayerImgs][96];
    int base_count;
    char eyes[kMaxDeliriumLayerImgs][96];
    int eyes_count;
    char icons[kMaxDeliriumLayerImgs][96];
    int icons_count;
};
DeliriumBoisvertBank g_delirium_bank = {};

void ScanDeliriumSubfolder(const char* rel_dir, char (*out)[96], int* count) {
    char pattern[MAX_PATH + 64] = {};
    char rel_pat[128] = {};
    wsprintfA(rel_pat, "%s\\*.png", rel_dir);
    if (!BuildConfigPath(pattern, sizeof(pattern), rel_pat)) {
        return;
    }
    WIN32_FIND_DATAA fd = {};
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || *count >= kMaxDeliriumLayerImgs) {
            continue;
        }
        char rel[96] = {};
        wsprintfA(rel, "%s/%s", rel_dir, fd.cFileName);
        CopyRuleText(out[*count], 96, rel);
        ++(*count);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

void EnsureDeliriumBoisvertBank() {
    if (g_delirium_bank.scanned) {
        return;
    }
    g_delirium_bank.scanned = true;
    ScanDeliriumSubfolder("ui/delirium/base", g_delirium_bank.base, &g_delirium_bank.base_count);
    ScanDeliriumSubfolder("ui/delirium", g_delirium_bank.base, &g_delirium_bank.base_count);
    ScanDeliriumSubfolder("ui/delirium/eyes", g_delirium_bank.eyes, &g_delirium_bank.eyes_count);
    ScanDeliriumSubfolder("ui/delirium/icons", g_delirium_bank.icons, &g_delirium_bank.icons_count);
    char msg[160];
    wsprintfA(msg, "Delirium Boisvert PNGs loaded: base=%d eyes=%d icons=%d",
              g_delirium_bank.base_count, g_delirium_bank.eyes_count, g_delirium_bank.icons_count);
    Log(kOwner, msg);
}

void DeliriumShuffleSwfVariants(void* unit, bool refresh_now) {
    if (!unit || !g_anim_alias || !UnitDefIdIs(unit, "REATDelirium") || UnitIsDead(unit)) {
        return;
    }
    auto pick_label = [](const char* base, int count, char* out, SIZE_T cap) {
        const int v = static_cast<int>(NextUnitReactionRandom() % static_cast<std::uint64_t>(count));
        if (v == 0) {
            CopyRuleText(out, cap, base);
        } else {
            wsprintfA(out, "%s%d", base, v + 1);
        }
    };
    char buf[24];
    pick_label("idle", 8, buf, sizeof(buf));
    AliasAnimation(unit, "idle", buf);
    if ((NextUnitReactionRandom() & 3ULL) == 0) {
        AliasAnimation(unit, "weak", "weak");
    } else {
        pick_label("idle", 8, buf, sizeof(buf));
        AliasAnimation(unit, "weak", buf);
    }
    pick_label("walk", 4, buf, sizeof(buf));
    AliasAnimation(unit, "walk", buf);
    pick_label("attack", 4, buf, sizeof(buf));
    AliasAnimation(unit, "attack", buf);
    pick_label("hit", 2, buf, sizeof(buf));
    AliasAnimation(unit, "hit", buf);
    if (refresh_now) {
        RefreshAnimation(unit);
    }
}

bool DeliriumBoisvertVisible() {
    if (!CombatScreenUp() || !g_pc.delirium_active || !g_pc.delirium_unit ||
        !CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen) ||
        UnitIsDead(g_pc.delirium_unit)) {
        return false;
    }
    if (!g_pc.delirium_shifted) {
        return false;
    }
    EnsureDeliriumBoisvertBank();
    if (g_delirium_bank.base_count == 0 && g_delirium_bank.eyes_count == 0 && g_delirium_bank.icons_count == 0) {
        return false;
    }
    const ULONGLONG now = GetTickCount64();
    if (UnitGlitchVisible() || now < g_pc.delirium_flash_until) {
        return true;
    }
    return (now % 2300ULL) < 130ULL;
}

void DrawDeliriumLayerImg(const char* rel_path, float cx, float cy, float target_size,
                          float jx, float jy, bool flip_x, float alpha, float bright) {
    const OverlayImage* img = FindOverlayImage(rel_path);
    if (!img || img->width <= 0 || img->height <= 0) {
        return;
    }
    float w = target_size;
    float h = target_size;
    if (img->width >= img->height) {
        h = target_size * static_cast<float>(img->height) / static_cast<float>(img->width);
    } else {
        w = target_size * static_cast<float>(img->width) / static_cast<float>(img->height);
    }
    const float draw_w = flip_x ? -w : w;
    const float draw_x = flip_x ? (cx + jx + w * 0.5f) : (cx + jx - w * 0.5f);
    OverlayImageRect(img, draw_x, cy + jy - h * 0.5f, draw_w, h, {bright, bright, bright, alpha});
}

void DrawDeliriumBoisvert(int width, int height) {
    if (!DeliriumBoisvertVisible()) {
        return;
    }
    UnitAnchor at = {};
    if (!(UnitCameraAnchor(g_pc.delirium_unit, width, height, &at) ||
          UnitScreenAnchor(g_pc.delirium_unit, width, height, &at))) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    const bool strobe = g_pc.delirium_shifted;
    const float alpha = strobe ? 0.86f : 1.0f;
    const float size = at.tile_w * (strobe ? 1.85f : 2.15f);
    const float cx = at.x;
    const float cy = at.y - at.tile_h * 0.55f;

    if (g_delirium_bank.icons_count > 0) {
        const unsigned int t_icon = static_cast<unsigned int>(now / 105ULL);
        const unsigned int h1 = t_icon * 2654435761u ^ 0x517CC1B7u;
        const int idx = static_cast<int>(h1 % static_cast<unsigned int>(g_delirium_bank.icons_count));
        const float jx = (GlitchHash(h1 + 1) - 0.5f) * at.tile_w * 0.24f;
        const float jy = (GlitchHash(h1 + 2) - 0.5f) * at.tile_h * 0.24f;
        const bool flip = (h1 & 16u) != 0;
        DrawDeliriumLayerImg(g_delirium_bank.icons[idx], cx, cy - at.tile_h * 0.12f,
                             size * 1.28f, jx, jy, flip, alpha * 0.92f, 1.0f);
    }

    if (g_delirium_bank.base_count > 0) {
        const unsigned int t_base = static_cast<unsigned int>(now / 85ULL);
        const unsigned int h2 = t_base * 2246822519u ^ 0x9E3779B9u;
        const int idx = static_cast<int>(h2 % static_cast<unsigned int>(g_delirium_bank.base_count));
        const float jx = (GlitchHash(h2 + 3) - 0.5f) * at.tile_w * 0.18f;
        const float jy = (GlitchHash(h2 + 4) - 0.5f) * at.tile_h * 0.18f;
        const float pulse = 0.94f + GlitchHash(h2 + 5) * 0.14f;
        const bool flip = (h2 & 8u) != 0;
        DrawDeliriumLayerImg(g_delirium_bank.base[idx], cx, cy, size * pulse, jx, jy, flip, alpha, 1.0f);
    }

    if (g_delirium_bank.eyes_count > 0) {
        const unsigned int t_eye = static_cast<unsigned int>(now / 65ULL);
        const unsigned int h3 = t_eye * 3266489917u ^ 0xA5A5A5A5u;
        const int idx = static_cast<int>(h3 % static_cast<unsigned int>(g_delirium_bank.eyes_count));
        const float jx = (GlitchHash(h3 + 6) - 0.5f) * at.tile_w * 0.35f;
        const float jy = (GlitchHash(h3 + 7) - 0.5f) * at.tile_h * 0.35f - at.tile_h * 0.10f;
        const bool flip = (h3 & 4u) != 0;
        DrawDeliriumLayerImg(g_delirium_bank.eyes[idx], cx, cy, size * 0.58f, jx, jy, flip, alpha, 1.0f);
        if ((h3 % 3u) == 0) {
            const int idx2 = static_cast<int>((h3 >> 5) % static_cast<unsigned int>(g_delirium_bank.eyes_count));
            const float jx2 = (GlitchHash(h3 + 9) - 0.5f) * at.tile_w * 0.75f;
            const float jy2 = (GlitchHash(h3 + 10) - 0.5f) * at.tile_h * 0.60f;
            DrawDeliriumLayerImg(g_delirium_bank.eyes[idx2], cx, cy, size * 0.42f, jx2, jy2, !flip, alpha * 0.9f, 1.0f);
        }
    }
}

bool DeliriumTransformTo(void* unit, const char* target_id, int target_size, bool shifted_flag);
void DeliriumAfterTransform(void* next_unit, const char* form_id, int hp, int shield, bool shifted_flag);

void RunDeliriumPendingShift(std::uintptr_t) {
    if (!g_pc.delirium_pending_shift) {
        return;
    }
    g_pc.delirium_pending_shift = false;
    void* unit = g_pc.delirium_unit;
    if (!unit || !CharacterGenerationIs(unit, g_pc.delirium_gen) || !FollowUpCharacterAlive(unit)) {
        return;
    }
    if (DeliriumTransformTo(unit, g_pc.delirium_pending_id, g_pc.delirium_pending_size,
                            g_pc.delirium_pending_shifted)) {
        g_pc.delirium_flash_until = GetTickCount64() + 280ULL;
        StartUnitGlitch(g_pc.delirium_unit, 200, nullptr, 0);
    }
}

void DeliriumQueueShift(void* unit, const char* target_id, int target_size, bool shifted_flag) {
    if (!unit || !target_id || !target_id[0] || g_pc.delirium_transforming || g_pc.delirium_pending_shift) {
        return;
    }
    CopyRuleText(g_pc.delirium_pending_id, kIdBufSize, target_id);
    g_pc.delirium_pending_size = target_size;
    g_pc.delirium_pending_shifted = shifted_flag;
    g_pc.delirium_pending_shift = true;
    g_pc.delirium_shift_round = g_board_ring_noted_round;
    g_pc.delirium_flash_until = GetTickCount64() + 450ULL;
    if (!StartUnitGlitch(unit, 360, &RunDeliriumPendingShift, 0)) {
        RunDeliriumPendingShift(0);
    }
}

bool DeliriumTransformTo(void* unit, const char* target_id, int target_size, bool shifted_flag) {
    if (!unit || !target_id || !target_id[0] || g_pc.delirium_transforming) {
        return false;
    }
    TransformUnitFn transform = TransformUnitCall();
    if (!transform) {
        return false;
    }
    int cur_hp = (g_pc.delirium_active && g_pc.delirium_hp > 0) ? g_pc.delirium_hp : ReadCurrentHealth(unit);
    if (g_pc.delirium_active && g_pc.delirium_hp > 0 && cur_hp > g_pc.delirium_hp) {
        cur_hp = g_pc.delirium_hp;
    }
    const int cur_sh = g_pc.delirium_active ? g_pc.delirium_shield : ReadCharacterShield(unit);
    if (cur_hp <= 0) {
        return false;
    }
    BoardPosition pos{};
    int w = 10, h = 10;
    TacticsObjectMoveFn move_fn = g_original_tactics_move
                                      ? g_original_tactics_move
                                      : (g_game_base ? reinterpret_cast<TacticsObjectMoveFn>(g_game_base + kTacticsObjectMoveRva) : nullptr);
    if (target_size > 1 && ForecastUnitTile(unit, &pos) && ReadTacticsGridSize(unit, &w, &h) &&
        move_fn) {
        int nx = pos.x;
        int ny = pos.y;
        if (nx + target_size > w) nx = w - target_size;
        if (ny + target_size > h) ny = h - target_size;
        if (nx < 0) nx = 0;
        if (ny < 0) ny = 0;
        if (nx != pos.x || ny != pos.y) {
            void* to = FindCharacterTacticsObject(unit);
            if (to) {
                const std::uint64_t packed =
                    static_cast<std::uint64_t>(static_cast<std::uint32_t>(nx)) |
                    (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ny)) << 32);
                move_fn(to, packed, false, false);
            }
        }
    }

    char transform_id[kIdBufSize] = {};
    CopyRuleText(transform_id, sizeof(transform_id), target_id);
    if (shifted_flag) {
        DeliriumResolveLook(target_id, transform_id, sizeof(transform_id));
    }
    GameString name;
    if (!InitGameString(&name, transform_id)) {
        return false;
    }
    g_pc.delirium_transforming = true;
    void* next_unit = transform(unit, &name, 1, 0, 0);
    g_pc.delirium_transforming = false;
    if (!next_unit) {
        return false;
    }
    DeliriumAfterTransform(next_unit, target_id, cur_hp, cur_sh, shifted_flag);
    g_pc.delirium_shift_round = g_board_ring_noted_round;
    char msg[320];
    wsprintfA(msg, "Delirium: shifted to %s (look %s, %d / 900 HP)", target_id, transform_id, cur_hp);
    Log(kOwner, msg);
    return true;
}

void DeliriumAfterTransform(void* next_unit, const char* form_id, int hp, int shield, bool shifted_flag) {
    std::uint64_t next_gen = 0;
    ReadCharacterGeneration(next_unit, &next_gen);
    g_pc.delirium_active = true;
    g_pc.delirium_unit = next_unit;
    g_pc.delirium_gen = next_gen;
    g_pc.delirium_hp = hp;
    g_pc.delirium_shield = shield;
    g_pc.delirium_shifted = shifted_flag;
    DeliriumWriteExactHealth(next_unit, hp, shield);
    DeliriumUpdateTooltipKey(next_unit);
    if (!shifted_flag) {
        DeliriumShuffleSwfVariants(next_unit, true);
    }
    QueueGameCallback(next_unit, &RunDeliriumEnforceHealth, 0);
    DeliriumSyncEchoPos(next_unit);
    if (shifted_flag && form_id) {
        const char* source = DeliriumSourceFormId(form_id);
        CopyRuleText(g_pc.delirium_last_form, kIdBufSize, source);
        const int idx = DeliriumCandidateIndex(source);
        if (idx >= 0 && idx < static_cast<int>(sizeof(g_pc.delirium_used))) {
            g_pc.delirium_used[idx] = 1;
        }
    }
}

void RunDeliriumFormDeath(std::uintptr_t) {
    void* unit = g_pc.delirium_unit;
    if (!g_pc.delirium_active || !unit || !CharacterGenerationIs(unit, g_pc.delirium_gen) ||
        UnitIsDead(unit)) {
        return;
    }
    g_pc.delirium_hp = 0;
    DeliriumWriteExactHealth(unit, 0, 0);
    DispatchVanillaEffect(unit, "Die", 1, unit);
}

void* DeliriumForeignTransform(TransformUnitFn original, void* unit, GameString* name, char keep_turn,
                               char flag) {
    char new_id[kIdBufSize] = {};
    StdStringReadValue(name, new_id, sizeof(new_id));
    const bool lethal = ReadCurrentHealth(unit) <= 0;
    if (!lethal) {
        DeliriumSyncHealth(unit);
    }
    const int cur_hp = g_pc.delirium_hp > 0 ? g_pc.delirium_hp : 1;
    const int cur_sh = g_pc.delirium_shield;
    g_pc.delirium_transforming = true;
    void* next_unit = original(unit, name, keep_turn, 0, flag);
    g_pc.delirium_transforming = false;
    if (!next_unit) {
        return next_unit;
    }
    const char* source = DeliriumSourceFormId(new_id);
    DeliriumAfterTransform(next_unit, source, lethal ? 1 : cur_hp, lethal ? 0 : cur_sh,
                           !TextEquals(source, "REATDelirium"));
    char msg[256];
    wsprintfA(msg, "Delirium: its form turned itself into %s; pool %d / 900 carried over%s", new_id,
              lethal ? 0 : cur_hp, lethal ? " (a death transform: it dies as Delirium)" : "");
    Log(kOwner, msg);
    if (lethal && !QueueGameCallback(next_unit, &RunDeliriumFormDeath, 0)) {
        RunDeliriumFormDeath(0);
    }
    return next_unit;
}

TransformUnitFn g_original_transform_unit = nullptr;

void* __fastcall Hook_TransformUnit(void* unit, GameString* name, char keep_turn, char keep_health,
                                    char flag) {
    TransformUnitFn original = g_original_transform_unit;
    if (!original) {
        return nullptr;
    }
    if (unit && !g_pc.delirium_transforming && !g_pc.delirium_dying && g_pc.delirium_active &&
        unit == g_pc.delirium_unit && CharacterGenerationIs(unit, g_pc.delirium_gen)) {
        return DeliriumForeignTransform(original, unit, name, keep_turn, flag);
    }
    return original(unit, name, keep_turn, keep_health, flag);
}

bool DeliriumRefusesDeathTransform(void* unit) {
    if (!IsTrackedDelirium(unit)) {
        return false;
    }
    const bool pool_pop = g_shared_health_pop.active && g_shared_health_pop.owner == unit;
    if (g_pc.delirium_transforming) {
        return false;
    }
    if (!g_pc.delirium_dying && !pool_pop && g_pc.delirium_active && unit == g_pc.delirium_unit &&
        g_pc.delirium_hp > 0 && ReadCurrentHealth(unit) > 0) {
        char msg[160];
        wsprintfA(msg, "Delirium: a Die with %d / 900 left was refused; it drops the form",
                  ReadCurrentHealth(unit));
        Log(kOwner, msg);
        if (g_pc.delirium_shifted) {
            DeliriumQueueShift(unit, "REATDelirium", 2, false);
        }
        return true;
    }
    DeliriumKillEcho(unit);
    if (!g_pc.delirium_shifted || g_pc.delirium_dying) {
        return false;
    }
    g_pc.delirium_dying = true;
    g_pc.delirium_hp = 1;
    DeliriumWriteExactHealth(unit, 1, 0);
    if (DeliriumTransformTo(unit, "REATDelirium", 2, false)) {
        void* del = g_pc.delirium_unit;
        DeliriumWriteExactHealth(del, 0, 0);
        DispatchVanillaEffect(del, "Die", 1, del);
        return true;
    }
    g_pc.delirium_dying = false;
    return false;
}

const void* PostCreatorFilterDamage(void* target, const void* damage_instance, unsigned char* copy_buf) {
    if (!target || !damage_instance || !copy_buf || !IsTrackedDelirium(target)) {
        return damage_instance;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (attacker && UnitDefIdIs(attacker, "REATDeliriumEcho")) {
        MemoryCopyBytes(copy_buf, damage_instance, kDamageInstanceBytes);
        *reinterpret_cast<int*>(copy_buf + kDamageInstanceAmountOffset) = 0;
        return copy_buf;
    }
    return damage_instance;
}

void PostCreatorEndMove(void* character) {
    if (character && IsTrackedDelirium(character)) {
        DeliriumSyncEchoPos(character);
    }
}

bool PostCreatorAbilityBlocked(void* ability, void* caster) {
    if (!ability || !caster) {
        return false;
    }
    if (UnitDefIdIs(caster, "REATEffigy")) {
        PostCreatorResetIfNewBattle(caster);
    DeliriumEnforceTrackedHealth();
        if (AbilityHasId(ability, "REATEffigyMove")) {
            return !EffigyAnyCatFacing(caster);
        }
        if (AbilityHasId(ability, "REATEffigyGaze")) {
            return !g_pc.effigy_phase2;
        }
    }
    return false;
}

void PostCreatorTurnBegin(void* character) {
    if (!character) {
        return;
    }
    PostCreatorResetIfNewBattle(character);
    RecordBattleBossesSeen(character);
    DeliriumEnforceTrackedHealth();

    if (UnitDefIdIs(character, "REATDelirium") && !g_pc.delirium_active) {
        std::uint64_t gen = 0;
        ReadCharacterGeneration(character, &gen);
        g_pc.delirium_active = true;
        g_pc.delirium_unit = character;
        g_pc.delirium_gen = gen;
        g_pc.delirium_hp = ReadCurrentHealth(character);
        g_pc.delirium_shield = ReadCharacterShield(character);
        g_pc.delirium_shifted = false;
        g_pc.delirium_shift_round = g_board_ring_noted_round;
        g_pc.delirium_last_pattern = -1;
        DeliriumUpdateTooltipKey(character);
        DeliriumShuffleSwfVariants(character, true);
    }
    if (g_pc.delirium_active && !g_pc.delirium_shifted && g_pc.delirium_unit &&
        CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen)) {
        DeliriumShuffleSwfVariants(g_pc.delirium_unit, character != g_pc.delirium_unit);
    }
    if (UnitDefIdIs(character, "REATDelirium") && !g_pc.delirium_echo_spawned) {
        BoardPosition dp{};
        if (ForecastUnitTile(character, &dp)) {
            g_pc.delirium_echo_spawned = true;
            CastUnitAbilityAt(character, "REATDeliriumSpawnEcho", dp);
        }
    }

    if (UnitDefIdIs(character, "REATDeliriumEcho")) {
        if (!g_pc.delirium_active || !g_pc.delirium_unit ||
            !CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen) ||
            UnitIsDead(g_pc.delirium_unit)) {
            DispatchVanillaEffect(character, "Die", 1, character);
            return;
        }
        DeliriumPrimeNextPattern(character);
        return;
    }

    if (IsTrackedDelirium(character) && !g_pc.delirium_transforming) {
        if (character == g_pc.delirium_unit) {
            DeliriumSyncHealth(character);
        }
        DeliriumSyncEchoPos(character);
        BoardPosition at{};
        const bool off_board = g_pc.delirium_shifted &&
                               (!ForecastUnitTile(character, &at) || at.x < 0 || at.y < 0);
        if (off_board && g_board_ring_noted_round > g_pc.delirium_shift_round) {
            Log(kOwner, "Delirium: its form is off the board; the shift waits until it is back");
        }
        if (g_board_ring_noted_round > g_pc.delirium_shift_round && FollowUpCharacterAlive(character) &&
            !off_board) {
            if (g_pc.delirium_shifted && (NextUnitReactionRandom() % 5ULL) == 0) {
                DeliriumQueueShift(character, "REATDelirium", 2, false);
            } else {
                int target_size = 1;
                const int idx = DeliriumPickCandidate(&target_size);
                DeliriumQueueShift(character, kDeliriumPool[idx].unit_id, target_size, true);
            }
            return;
        }
    }

    if (g_pc.ritual_active && g_pc.ritual_prophet == character &&
        CharacterGenerationIs(character, g_pc.ritual_gen)) {
        SkinProphetResolveRitual(character);
    }
}

void PostCreatorOnTrigger(void* ability, void* caster, void* turn_action) {
    if (!ability || !caster) {
        return;
    }
    PostCreatorResetIfNewBattle(caster);
    DeliriumEnforceTrackedHealth();
    if (g_pc.delirium_active && !g_pc.delirium_shifted && g_pc.delirium_unit &&
        CharacterGenerationIs(g_pc.delirium_unit, g_pc.delirium_gen)) {
        DeliriumShuffleSwfVariants(g_pc.delirium_unit, caster != g_pc.delirium_unit);
    }

    if (AbilityHasId(ability, "REATEffigyGaze")) {
        EffigyFlipTargetToFace(caster, turn_action);
        return;
    }
    if (AbilityHasId(ability, "REATMotherLegLift")) {
        MotherNoteLegLifted(caster);
        return;
    }
    if (AbilityHasId(ability, "REATMotherSummonPunt")) {
        std::uint64_t gen = 0;
        if (ReadCharacterGeneration(caster, &gen)) {
            g_pc.mother_punt_pending = true;
            g_pc.mother_punt_unit = caster;
            g_pc.mother_punt_gen = gen;
            QueueGameCallback(caster, &RunMotherPuntCallback, 0);
        }
        return;
    }
    if (AbilityHasId(ability, "REATSkinStemSplit")) {
        SkinProphetStemSplitCast(caster);
        return;
    }
}

void PostCreatorTurnEnd(void* character) {
    if (!character) {
        return;
    }
    PostCreatorResetIfNewBattle(character);

    if (UnitDefIdIs(character, "REATEffigy")) {
        EffigyEndOfLastTurnCheck(character);
    }

    if (UnitDefIdIs(character, "REATSkinProphet") && !g_pc.ritual_active) {
        void* primed = nullptr;
        if (IsReadableAddress(static_cast<const char*>(character) + kCharacterPrimedAbilityOffset, sizeof(void*))) {
            primed = *reinterpret_cast<void* const*>(static_cast<const char*>(character) + kCharacterPrimedAbilityOffset);
        }
        if (primed && AbilityHasId(primed, "REATSkinRitualStart")) {
            SkinProphetBeginRitual(character);
        }
    }

    if (IsTrackedDelirium(character) && FollowUpCharacterAlive(character)) {
        DeliriumSyncEchoPos(character);
        if (void* echo = DeliriumFindEcho(character)) {
            DeliriumPrimeNextPattern(echo);
        }
        if (!g_pc.delirium_shifted && !UnitHasMoreTurnsThisRound(character)) {
            int target_size = 1;
            const int idx = DeliriumPickCandidate(&target_size);
            DeliriumQueueShift(character, kDeliriumPool[idx].unit_id, target_size, true);
        }
    }
}

void PostCreatorBeforeDamage(void* target) {
    EffigyBeforeDamage(target);
    if (IsTrackedDelirium(target) && !g_pc.delirium_transforming && !g_pc.delirium_dying) {
        if (!g_pc.delirium_active) {
            std::uint64_t gen = 0;
            ReadCharacterGeneration(target, &gen);
            g_pc.delirium_active = true;
            g_pc.delirium_unit = target;
            g_pc.delirium_gen = gen;
            g_pc.delirium_hp = ReadCurrentHealth(target);
            g_pc.delirium_shield = ReadCharacterShield(target);
            g_pc.delirium_shifted = false;
            g_pc.delirium_shift_round = g_board_ring_noted_round;
            g_pc.delirium_last_pattern = -1;
        }
        if (target == g_pc.delirium_unit) {
            DeliriumSyncHealth(target);
        }
        g_pc.delirium_dmg_unit = target;
        g_pc.delirium_dmg_before = g_pc.delirium_hp;
    }
}

void PostCreatorAfterDamage(void* target, void* attacker, bool missed) {
    EffigyAfterDamage(target);
    if (!missed && target && UnitDefIdIs(target, "REATMotherLunarian")) {
        MotherAfterHitCounter(target, attacker);
    }
    if (IsTrackedDelirium(target)) {
        if (g_pc.delirium_dmg_unit == target && !g_pc.delirium_dying && !g_pc.delirium_transforming &&
            target == g_pc.delirium_unit) {
            g_pc.delirium_dmg_unit = nullptr;
            const int prev_hp = g_pc.delirium_hp;
            const int after_max = ReadMaxHealth(target);
            const int after_hp = ReadCurrentHealth(target);
            const int after_sh = ReadCharacterShield(target);
            int dealt = g_pc.delirium_dmg_before - after_hp;
            const bool pulled_down = after_max != 900 && after_hp >= after_max && dealt > 0;
            if (pulled_down) {
                dealt = 0;
            }
            g_pc.delirium_hp -= dealt;
            if (g_pc.delirium_hp < 0) g_pc.delirium_hp = 0;
            if (g_pc.delirium_hp > 900) g_pc.delirium_hp = 900;
            g_pc.delirium_shield = after_sh;
            if (dealt != 0 || after_max != 900) {
                char msg[192];
                wsprintfA(msg, "Delirium hit: %d -> %d (dealt=%d, raw=%d/%d, missed=%d%s)",
                          prev_hp, g_pc.delirium_hp, dealt, after_hp, after_max, missed ? 1 : 0,
                          pulled_down ? ", max moved: not counted" : "");
                Log(kOwner, msg);
            }
            if (g_pc.delirium_hp > 0 &&
                (ReadMaxHealth(target) != 900 || ReadCurrentHealth(target) != g_pc.delirium_hp)) {
                DeliriumWriteExactHealth(target, g_pc.delirium_hp, g_pc.delirium_shield);
            }
        }

        if (!g_pc.delirium_shifted) {
            DeliriumShuffleSwfVariants(target, false);
        }
    }
}

bool DeliriumBeforeDie(void* character) {
    return DeliriumRefusesDeathTransform(character);
}

void PostCreatorOnDie(void* character) {
    SkinProphetBloodCloneOnDie(character);
}
