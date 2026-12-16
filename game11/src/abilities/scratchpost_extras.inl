enum MultiPickStepKind : unsigned char {
    kStepAny = 0,
    kStepEnemy = 1,
    kStepAlly = 2,
    kStepUnit = 3,
    kStepEmpty = 4,
    kStepNonBossEnemy = 5,
};

struct ScratchpostAbilityExtra {
    const void* gon;
    char throw_requires_status[kIdBufSize];
    char throw_exclude_tag[kIdBufSize];
    char target_forbids_status[kIdBufSize];
    char target_has_tag[kIdBufSize];
    char target_exclude_tag[kIdBufSize];
    int target_health_plus_shield_below;
    int must_be_in_enemy_front_cone;
    bool distinct_targets;
    int multi_pick_step_count;
    MultiPickStepKind multi_pick_steps[8];
    int percent_max_health_damage;
    int boss_percent_max_health_damage;
    int requires_party_size_min;
    int requires_party_size_max;
    int temporary_tile_rounds;
    int spawn_cap_side;
    char status_cost_id[kIdBufSize];
    int status_cost_amount;
    float cost_color[3];
    bool has_cost_color;
    bool cost_color_none;
    bool discard_from_hand;
    int burst_count;
    int burst_range;
    int burst_damage;
    char burst_clip[16];
    char burst_ability[kIdBufSize];
    bool burst_enemies_only;
};

ScratchpostStableList<ScratchpostAbilityExtra, 64> g_scratchpost_extras = {};
int& g_scratchpost_extra_count = g_scratchpost_extras.count;

bool ParseColorSpec(const char* spec, float rgb[3]) {
    if (!spec || !spec[0] || !rgb) return false;
    if (TextEquals(spec, "red") || TextEquals(spec, "blood") || TextEquals(spec, "health")) {
        rgb[0] = 0.96f; rgb[1] = 0.22f; rgb[2] = 0.22f; return true;
    }
    if (TextEquals(spec, "bone") || TextEquals(spec, "ivory") || TextEquals(spec, "white")) {
        rgb[0] = 0.94f; rgb[1] = 0.90f; rgb[2] = 0.78f; return true;
    }
    if (TextEquals(spec, "fuel") || TextEquals(spec, "orange") || TextEquals(spec, "fire")) {
        rgb[0] = 1.00f; rgb[1] = 0.56f; rgb[2] = 0.16f; return true;
    }
    if (TextEquals(spec, "hunger") || TextEquals(spec, "pink")) {
        rgb[0] = 0.98f; rgb[1] = 0.42f; rgb[2] = 0.72f; return true;
    }
    if (TextEquals(spec, "green") || TextEquals(spec, "poison")) {
        rgb[0] = 0.30f; rgb[1] = 0.92f; rgb[2] = 0.36f; return true;
    }
    if (TextEquals(spec, "purple") || TextEquals(spec, "void")) {
        rgb[0] = 0.76f; rgb[1] = 0.36f; rgb[2] = 1.00f; return true;
    }
    if (TextEquals(spec, "gold") || TextEquals(spec, "yellow")) {
        rgb[0] = 1.00f; rgb[1] = 0.84f; rgb[2] = 0.22f; return true;
    }
    if (TextEquals(spec, "cyan") || TextEquals(spec, "ice")) {
        rgb[0] = 0.28f; rgb[1] = 0.92f; rgb[2] = 0.98f; return true;
    }
    auto hex_nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    };
    if (spec[0] == '#' && StringLength(spec) == 7) {
        int h[6];
        for (int i = 0; i < 6; ++i) { h[i] = hex_nibble(spec[1 + i]); if (h[i] < 0) return false; }
        rgb[0] = static_cast<float>(h[0] * 16 + h[1]) / 255.0f;
        rgb[1] = static_cast<float>(h[2] * 16 + h[3]) / 255.0f;
        rgb[2] = static_cast<float>(h[4] * 16 + h[5]) / 255.0f;
        return true;
    }
    float vals[3] = {};
    int got = 0;
    const char* p = spec;
    while (*p && got < 3) {
        while (*p == ' ' || *p == ',' || *p == '_') ++p;
        if (!*p) break;
        char* end = nullptr;
        const double v = std::strtod(p, &end);
        if (end == p) break;
        vals[got++] = static_cast<float>(v);
        p = end;
    }
    if (got == 3) {
        const float div = (vals[0] > 1.0f || vals[1] > 1.0f || vals[2] > 1.0f) ? 255.0f : 1.0f;
        for (int i = 0; i < 3; ++i) {
            float c = vals[i] / div;
            if (c < 0.0f) c = 0.0f;
            if (c > 1.0f) c = 1.0f;
            rgb[i] = c;
        }
        return true;
    }
    return false;
}

MultiPickStepKind ParseMultiPickStepKind(const char* name) {
    if (!name || !name[0]) return kStepAny;
    if (TextEquals(name, "enemy")) return kStepEnemy;
    if (TextEquals(name, "ally")) return kStepAlly;
    if (TextEquals(name, "unit")) return kStepUnit;
    if (TextEquals(name, "empty")) return kStepEmpty;
    if (TextEquals(name, "non_boss_enemy")) return kStepNonBossEnemy;
    return kStepAny;
}

const ScratchpostAbilityExtra* ScratchpostExtrasForGon(const void* gon) {
    static const ScratchpostAbilityExtra kEmpty = {};
    if (!gon) return &kEmpty;
    for (int i = 0; i < g_scratchpost_extra_count; ++i) {
        if (g_scratchpost_extras[i].gon == gon) return &g_scratchpost_extras[i];
    }
    ScratchpostAbilityExtra info = {};
    info.gon = gon;
    ReadGonFieldString(gon, "throw_requires_status", info.throw_requires_status, sizeof(info.throw_requires_status));
    ReadGonFieldString(gon, "throw_exclude_tag", info.throw_exclude_tag, sizeof(info.throw_exclude_tag));
    ReadGonFieldString(gon, "target_forbids_status", info.target_forbids_status, sizeof(info.target_forbids_status));
    ReadGonFieldString(gon, "target_has_tag", info.target_has_tag, sizeof(info.target_has_tag));
    ReadGonFieldString(gon, "target_exclude_tag", info.target_exclude_tag, sizeof(info.target_exclude_tag));
    ReadGonSignedInt(gon, "target_health_plus_shield_below", 1, 100000, &info.target_health_plus_shield_below);
    ReadGonSignedInt(gon, "must_be_in_enemy_front_cone", 1, 64, &info.must_be_in_enemy_front_cone);
    info.distinct_targets = ReadGonBool(gon, "distinct_targets", false);
    if (const void* steps = GonFieldNode(gon, "multi_pick_steps")) {
        if (GonNodeType(steps) == 4) {
            for (const auto child : REAT::Gon::ReadChildren(steps, 8)) {
                if (info.multi_pick_step_count >= 8) break;
                GameString gs;
                char buf[32] = {};
                if (ReadGonValueString(child.node, &gs)) {
                    StdStringReadValue(&gs, buf, sizeof(buf));
                    if (g_game_string_destroy) g_game_string_destroy(&gs);
                }
                if (buf[0]) info.multi_pick_steps[info.multi_pick_step_count++] = ParseMultiPickStepKind(buf);
            }
        }
    }
    ReadGonSignedInt(gon, "percent_max_health_damage", 1, 100, &info.percent_max_health_damage);
    ReadGonSignedInt(gon, "boss_percent_max_health_damage", 1, 100, &info.boss_percent_max_health_damage);
    ReadGonSignedInt(gon, "requires_party_size_min", 1, 16, &info.requires_party_size_min);
    ReadGonSignedInt(gon, "requires_party_size_max", 1, 16, &info.requires_party_size_max);
    ReadGonSignedInt(gon, "temporary_tile_rounds", 1, 99, &info.temporary_tile_rounds);
    char side[16] = {};
    if (ReadGonFieldString(gon, "spawn_cap_side", side, sizeof(side))) {
        if (TextEquals(side, "enemies")) info.spawn_cap_side = 1;
        else if (TextEquals(side, "any")) info.spawn_cap_side = 2;
        else info.spawn_cap_side = 0;
    }
    if (const void* sc = GonFieldNode(gon, "status_cost")) {
        if (GonNodeType(sc) == 3) {
            ReadGonFieldString(sc, "status", info.status_cost_id, sizeof(info.status_cost_id));
            ReadGonSignedInt(sc, "amount", 1, 99999, &info.status_cost_amount);
            if (info.status_cost_id[0] && info.status_cost_amount <= 0) info.status_cost_amount = 1;
        }
    }
    char col[48] = {};
    if (ReadGonFieldString(gon, "cost_color", col, sizeof(col)) && col[0]) {
        info.has_cost_color = true;
        if (TextEquals(col, "none") || TextEquals(col, "default")) info.cost_color_none = true;
        else if (!ParseColorSpec(col, info.cost_color)) info.has_cost_color = false;
    }
    info.discard_from_hand = ReadGonBool(gon, "discard_from_hand", false);

    info.burst_damage = -1;
    info.burst_enemies_only = ReadGonBool(gon, "burst_enemies_only", true);
    ReadGonSignedInt(gon, "burst_count", 1, 8, &info.burst_count);
    ReadGonSignedInt(gon, "burst_range", 0, 32, &info.burst_range);
    if (!ReadGonSignedInt(gon, "burst_damage", 0, 99999, &info.burst_damage)) info.burst_damage = -1;
    ReadGonFieldString(gon, "burst_projectile", info.burst_clip, sizeof(info.burst_clip));
    ReadGonFieldString(gon, "burst_ability", info.burst_ability, sizeof(info.burst_ability));

    if (ScratchpostAbilityExtra* slot = g_scratchpost_extras.Emplace()) {
        *slot = info;
        return slot;
    }
    static ScratchpostAbilityExtra overflow = {};
    overflow = info;
    return &overflow;
}

const ScratchpostAbilityExtra* ScratchpostExtras(const void* ability) {
    return ScratchpostExtrasForGon(AbilityDefinitionKey(ability));
}

bool ScratchpostFilterThrowTargets(void* ability, std::uint32_t* result) {
    const ScratchpostAbilityExtra* ex = ScratchpostExtras(ability);
    if (!ex || (!ex->throw_requires_status[0] && !ex->throw_exclude_tag[0])) return false;
    if (!result || result[1] > 128 || !IsReadableAddress(result + 2, sizeof(void*)) ||
        (result[1] != 0 && (!*reinterpret_cast<void**>(result + 2) ||
                            !IsReadableAddress(*reinterpret_cast<void**>(result + 2), result[1] * sizeof(void*))))) {
        return false;
    }
    void** candidates = *reinterpret_cast<void***>(result + 2);
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < result[1]; ++i) {
        void* unit = candidates[i];
        bool ok = true;
        if (ex->throw_requires_status[0]) {
            bool has = ReadUnitStatusStacksAny(unit, ex->throw_requires_status) > 0;
            if (!has && TextEquals(ex->throw_requires_status, "Grappled") &&
                g_native_status_component_query && g_native_game_free) {
                has = NativeCharacterHasStatus(unit, kGrappledStatusComponentId);
            }
            if (!has) ok = false;
        }
        if (ok && ex->throw_exclude_tag[0] && UnitHasRingTag(unit, ex->throw_exclude_tag)) ok = false;
        if (ok) candidates[kept++] = unit;
    }
    result[1] = kept;
    return true;
}

bool ScratchpostTargetAllowed(void* ability, std::uint64_t target, std::uint64_t reference) {
    const ScratchpostAbilityExtra* ex = ScratchpostExtras(ability);
    if (!ex) return true;
    const bool any_filter = ex->target_forbids_status[0] || ex->target_has_tag[0] || ex->target_exclude_tag[0] ||
                            ex->target_health_plus_shield_below > 0 || ex->must_be_in_enemy_front_cone > 0 ||
                            ex->distinct_targets || ex->multi_pick_step_count > 0;
    if (!any_filter) return true;
    void* caster = AbilityCaster(ability);
    BoardPosition pos = {};
    if (!caster || !ReadBoardPosition(target, &pos)) return false;
    void* occupant = FindCharacterAtPosition(caster, pos);

    if (ex->target_forbids_status[0] && occupant && ReadUnitStatusStacksAny(occupant, ex->target_forbids_status) > 0) return false;
    if (ex->target_has_tag[0] && (!occupant || !UnitHasRingTag(occupant, ex->target_has_tag))) return false;
    if (ex->target_exclude_tag[0] && occupant && UnitHasRingTag(occupant, ex->target_exclude_tag)) return false;
    if (ex->target_health_plus_shield_below > 0) {
        if (!occupant || ReadHealthPlusShield(occupant) >= ex->target_health_plus_shield_below) return false;
    }
    if (ex->must_be_in_enemy_front_cone > 0) {
        if (ConeRestrictionAllows(ability, caster, pos, reference, ex->must_be_in_enemy_front_cone)) return false;
    }
    if (ex->distinct_targets) {
        if (MultiPickState* mp = FindMultiPick(caster, false)) {
            for (int i = 0; i < mp->count && i < 8; ++i) {
                if (mp->targets[i] == target) return false;
                if (occupant) {
                    BoardPosition prev = {};
                    if (ReadBoardPosition(mp->targets[i], &prev) && FindCharacterAtPosition(caster, prev) == occupant) return false;
                }
            }
        }
    }
    if (ex->multi_pick_step_count > 0) {
        MultiPickState* mp = FindMultiPick(caster, false);
        const int step_idx = mp ? mp->count : 0;
        if (step_idx >= 0 && step_idx < ex->multi_pick_step_count) {
            const MultiPickStepKind kind = ex->multi_pick_steps[step_idx];
            if (kind == kStepEmpty && occupant != nullptr) return false;
            if (kind == kStepUnit && occupant == nullptr) return false;
            if (kind == kStepEnemy && (!occupant || !g_vanilla_character_is_enemy || !g_vanilla_character_is_enemy(caster, occupant, 0))) return false;
            if (kind == kStepNonBossEnemy && (!occupant || !g_vanilla_character_is_enemy || !g_vanilla_character_is_enemy(caster, occupant, 0) || ClairUnitIsBoss(occupant))) return false;
            if (kind == kStepAlly && (!occupant || (g_vanilla_character_is_enemy && g_vanilla_character_is_enemy(caster, occupant, 0)))) return false;
        }
    }
    return true;
}

bool ScratchpostPercentMaxHealthDamage(void* victim, const void* damage_instance, int* amount_out) {
    if (!victim || !damage_instance || !amount_out) return false;
    const void* ability = nullptr;
    if (!ReadAt(damage_instance, kDamageInstanceAbilityOffset, &ability) || !ability) return false;
    const ScratchpostAbilityExtra* ex = ScratchpostExtras(ability);
    if (!ex || (ex->percent_max_health_damage <= 0 && ex->boss_percent_max_health_damage <= 0)) return false;
    int pct = 0;
    if (ex->boss_percent_max_health_damage > 0 && ClairUnitIsBoss(victim)) pct = ex->boss_percent_max_health_damage;
    else if (ex->percent_max_health_damage > 0) pct = ex->percent_max_health_damage;
    if (pct <= 0) return false;
    int max_hp = 0;
    if (!ReadAt(victim, kCharacterMaxHealthOffset, &max_hp) || max_hp <= 0) return false;
    int dmg = (max_hp * pct + 99) / 100;
    if (dmg < 1) dmg = 1;
    *amount_out = dmg;
    return true;
}

int CountLivingAlliedCats(void* caster) {
    if (!caster) return 0;
    int w = 0, h = 0;
    if (!ReadTacticsGridSize(caster, &w, &h) || w <= 0 || h <= 0 || w > 64 || h > 64) return 0;
    void* seen[32] = {};
    int count = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            void* u = FindCharacterAtPosition(caster, BoardPosition{x, y});
            if (!u || UnitIsDead(u) || !ShieldUnitCatData(u) || GearPreviewUnit(u)) continue;
            if (u != caster && StandUnitIsFoe(caster, u)) continue;
            bool dup = false;
            for (int k = 0; k < count; ++k) if (seen[k] == u) { dup = true; break; }
            if (!dup && count < 32) seen[count++] = u;
        }
    }
    return count;
}

bool ScratchpostPartySizeBlocked(const void* ability, void* caster) {
    if (!ability || !caster) return false;
    const ScratchpostAbilityExtra* ex = ScratchpostExtras(ability);
    if (!ex) return false;
    if (ex->status_cost_id[0] && ex->status_cost_amount > 0) {
        if (ReadUnitStatusStacksAny(caster, ex->status_cost_id) < ex->status_cost_amount) return true;
    }
    if (ex->requires_party_size_min <= 0 && ex->requires_party_size_max <= 0) return false;
    const int cats = CountLivingAlliedCats(caster);
    if (ex->requires_party_size_min > 0 && cats < ex->requires_party_size_min) return true;
    if (ex->requires_party_size_max > 0 && cats > ex->requires_party_size_max) return true;
    return false;
}

void ScratchpostOnAbilityCast(const void* ability, void* caster) {
    if (!ability || !caster || UnitIsDead(caster)) return;
    const ScratchpostAbilityExtra* ex = ScratchpostExtras(ability);
    if (!ex) return;
    if (ex->status_cost_id[0] && ex->status_cost_amount > 0) {
        const int have = ReadUnitStatusStacksAny(caster, ex->status_cost_id);
        const int take = ex->status_cost_amount < have ? ex->status_cost_amount : have;
        if (take > 0 && DispatchVanillaEffect(caster, ex->status_cost_id, -take)) {
            TrackStatusEffect(caster, ex->status_cost_id, -take);
        }
    }
}

struct TempTileRoundsScope {
    int prev;
    explicit TempTileRoundsScope(const void* ability) : prev(g_active_temp_tile_rounds) {
        const ScratchpostAbilityExtra* ex = ability ? ScratchpostExtras(ability) : nullptr;
        if (ex && ex->temporary_tile_rounds > 0) g_active_temp_tile_rounds = ex->temporary_tile_rounds;
    }
    ~TempTileRoundsScope() { g_active_temp_tile_rounds = prev; }
};
