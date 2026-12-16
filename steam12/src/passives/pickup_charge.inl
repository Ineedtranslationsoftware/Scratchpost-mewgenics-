constexpr int kMaxPickupChargeRules = 4;
constexpr int kMaxPickupChargeStates = 8;
constexpr int kMaxPickupChargePending = 16;

struct PickupChargeRule {
    char passive[kIdBufSize];
    char pickup[2][kIdBufSize];
    char charged[2][kIdBufSize];
    int count;
    int turns;
    int bonus[2];
    char mark[96];
    int spin;
    int spin_ms;
    int corner;
    int hud_x;
    int hud_y;
    int scale;
    int pulse;
};
PickupChargeRule g_pickup_charge_rules[kMaxPickupChargeRules] = {};
int g_pickup_charge_rule_count = 0;

struct PickupChargeState {
    void* character;
    void* battle;
    int picked;
    bool charged_this_turn;
    bool in_turn;
    int charged_left;
};
PickupChargeState g_pickup_charge_states[kMaxPickupChargeStates] = {};

struct PickupChargePending {
    void* unit;
    void* battle;
    void* node;
};
PickupChargePending g_pickup_charge_pending[kMaxPickupChargePending] = {};
int g_pickup_charge_pending_next = 0;

volatile LONG g_logged_pickup_charge_pickup = 0;
volatile LONG g_logged_pickup_charge_charged = 0;
volatile LONG g_logged_pickup_charge_bonus = 0;
volatile LONG g_logged_pickup_charge_missing = 0;

void BuildPickupChargeRules() {
    g_pickup_charge_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_pickup_charge_rule_count < kMaxPickupChargeRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "pickup_charge")) {
            continue;
        }
        PickupChargeRule& out = g_pickup_charge_rules[g_pickup_charge_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "pickup1", out.pickup[0], sizeof(out.pickup[0]));
        if (!GetRuleArg(rule.args, "pickup2", out.pickup[1], sizeof(out.pickup[1]))) {
            CopyRuleText(out.pickup[1], kIdBufSize, out.pickup[0]);
        }
        GetRuleArg(rule.args, "charged1", out.charged[0], sizeof(out.charged[0]));
        if (!GetRuleArg(rule.args, "charged2", out.charged[1], sizeof(out.charged[1]))) {
            CopyRuleText(out.charged[1], kIdBufSize, out.charged[0]);
        }
        out.count = RuleArgInt(rule.args, "count", 2);
        out.count = out.count < 1 ? 1 : out.count;
        out.turns = RuleArgInt(rule.args, "turns", 2);
        out.turns = out.turns < 1 ? 1 : out.turns;
        GetRuleArg(rule.args, "mark", out.mark, sizeof(out.mark));
        out.spin = RuleArgInt(rule.args, "spin", 1);
        out.spin = out.spin < 1 ? 1 : out.spin;
        out.spin_ms = RuleArgInt(rule.args, "spin_ms", 120);
        out.spin_ms = out.spin_ms < 10 ? 10 : out.spin_ms;
        char corner[24] = {};
        GetRuleArg(rule.args, "corner", corner, sizeof(corner));
        out.corner = TextEquals(corner, "top_right")      ? 1
                     : TextEquals(corner, "bottom_left")  ? 2
                     : TextEquals(corner, "bottom_right") ? 3
                                                          : 0;
        out.hud_x = RuleArgInt(rule.args, "x", 30);
        out.hud_y = RuleArgInt(rule.args, "y", 385);
        out.scale = RuleArgInt(rule.args, "scale", 100);
        out.scale = out.scale < 10 ? 10 : out.scale;
        out.pulse = RuleArgInt(rule.args, "pulse", 6);
        out.bonus[0] = RuleArgInt(rule.args, "bonus1", 0);
        out.bonus[1] = RuleArgInt(rule.args, "bonus2", out.bonus[0]);
        ++g_pickup_charge_rule_count;
    }
    for (PickupChargeState& state : g_pickup_charge_states) {
        state = {};
    }
}

int PickupChargeRuleFor(void* character, int* tier) {
    for (int i = 0; character && i < g_pickup_charge_rule_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(character, g_pickup_charge_rules[i].passive, &level)) {
            *tier = level >= 2 ? 1 : 0;
            return i;
        }
    }
    return -1;
}

PickupChargeState* PickupChargeStateFor(void* character) {
    void* battle = ReadBattleKey(character);
    PickupChargeState* free_slot = nullptr;
    for (PickupChargeState& state : g_pickup_charge_states) {
        if (state.character == character) {
            if (state.battle != battle) {
                state = {};
                state.character = character;
                state.battle = battle;
            }
            return &state;
        }
        if (!free_slot && (!state.character || state.battle != battle)) {
            free_slot = &state;
        }
    }
    if (!free_slot) {
        free_slot = &g_pickup_charge_states[0];
    }
    *free_slot = {};
    free_slot->character = character;
    free_slot->battle = battle;
    return free_slot;
}

void RunPickupChargeHelper(std::uintptr_t payload) {
    PickupChargePending& entry = g_pickup_charge_pending[payload % kMaxPickupChargePending];
    void* unit = entry.unit;
    void* node = entry.node;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
        return;
    }
    DispatchEffectNode(unit, "ForceUseAbility", node);
}

void QueuePickupChargeHelper(void* unit, const char* ability) {
    if (!ability || !ability[0]) {
        return;
    }
    const void* gon = AbilityDefinitionGon(ability);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) == 0) {
        LogOnce(&g_logged_pickup_charge_missing, kOwner,
                "pickup_charge: a helper ability is missing or has no self_force field");
        return;
    }
    const int slot = g_pickup_charge_pending_next;
    g_pickup_charge_pending_next = (slot + 1) % kMaxPickupChargePending;
    g_pickup_charge_pending[slot].unit = unit;
    g_pickup_charge_pending[slot].battle = ReadBattleKey(unit);
    g_pickup_charge_pending[slot].node = node;
    if (!QueueGameCallback(unit, &RunPickupChargeHelper, static_cast<std::uintptr_t>(slot))) {
        RunPickupChargeHelper(static_cast<std::uintptr_t>(slot));
    }
}

void PickupChargeAfterCollect(void* collector) {
    int tier = 0;
    const int r = g_pickup_charge_rule_count > 0 ? PickupChargeRuleFor(collector, &tier) : -1;
    if (r < 0) {
        return;
    }
    const PickupChargeRule& rule = g_pickup_charge_rules[r];
    QueuePickupChargeHelper(collector, rule.pickup[tier]);
    LogOnce(&g_logged_pickup_charge_pickup, kOwner, "pickup_charge: a pickup charged its owner");
    PickupChargeState* state = PickupChargeStateFor(collector);
    if (!state || state->charged_this_turn) {
        return;
    }
    if (++state->picked >= rule.count) {
        state->charged_this_turn = true;
        const int left = state->in_turn ? rule.turns : rule.turns - 1;
        state->charged_left = left < 1 ? 1 : left;
        QueuePickupChargeHelper(collector, rule.charged[tier]);
        LogOnce(&g_logged_pickup_charge_charged, kOwner,
                "pickup_charge: enough pickups this turn, the owner is charged");
    }
}

void PickupChargeTurnBegin(void* character) {
    if (g_pickup_charge_rule_count == 0 || !character) {
        return;
    }
    int tier = 0;
    if (PickupChargeRuleFor(character, &tier) < 0) {
        return;
    }
    if (PickupChargeState* state = PickupChargeStateFor(character)) {
        state->picked = 0;
        state->charged_this_turn = false;
        state->in_turn = true;
    }
}

void PickupChargeTurnEnd(void* character) {
    if (g_pickup_charge_rule_count == 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    for (PickupChargeState& state : g_pickup_charge_states) {
        if (state.character == character && state.battle == battle) {
            state.in_turn = false;
            if (state.charged_left > 0) {
                --state.charged_left;
            }
        }
    }
}

bool PickupChargeCharged(void* character) {
    void* battle = character ? ReadBattleKey(character) : nullptr;
    for (const PickupChargeState& state : g_pickup_charge_states) {
        if (state.character == character && state.battle == battle) {
            return state.charged_left > 0;
        }
    }
    return false;
}

int PickupChargeDamageAdjust(void* victim, const void* damage_instance, int amount) {
    if (g_pickup_charge_rule_count == 0 || !victim || amount <= 0 || !damage_instance) {
        return amount;
    }
    void* source = DukeDamageSource(damage_instance);
    int tier = 0;
    const int r = source && source != victim ? PickupChargeRuleFor(source, &tier) : -1;
    if (r < 0) {
        return amount;
    }
    void* ability = g_duke_applying_ability ? g_duke_applying_ability : g_duke_trigger_ability;
    if (!ability || AbilityCaster(ability) != source || !DukeAbilityIsBasicAttack(source, ability)) {
        return amount;
    }
    const PickupChargeRule& rule = g_pickup_charge_rules[r];
    if (!PickupChargeCharged(source) || rule.bonus[tier] <= 0) {
        return amount;
    }
    LogOnce(&g_logged_pickup_charge_bonus, kOwner,
            "pickup_charge: a charged basic attack hit harder");
    return (amount * (100 + rule.bonus[tier]) + 99) / 100;
}

int PickupChargeMarkRule() {
    void* unit = g_panel_turn_unit;
    int tier = 0;
    const int r = unit ? PickupChargeRuleFor(unit, &tier) : -1;
    if (r < 0 || !g_pickup_charge_rules[r].mark[0] || !PickupChargeCharged(unit) ||
        !DukeAlive(unit)) {
        return -1;
    }
    return r;
}

bool PickupChargeMarkVisible() {
    return g_pickup_charge_rule_count > 0 && g_setting_class_ui && CombatScreenUp() &&
           PickupChargeMarkRule() >= 0;
}

void DrawPickupChargeMark(int width, int height) {
    const int r = PickupChargeMarkRule();
    if (r < 0) {
        return;
    }
    const PickupChargeRule& rule = g_pickup_charge_rules[r];
    char file[128];
    wsprintfA(file, "%s.png", rule.mark);
    const OverlayImage* image = FindOverlayImage(file);
    if (!image || image->width <= 0) {
        return;
    }
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const ULONGLONG now = GetTickCount64();
    const float k = HudUnit(v);
    const float px = k * rule.scale / 100.0f;
    const int rows = rule.spin;
    const int angle = static_cast<int>((now / static_cast<ULONGLONG>(rule.spin_ms)) % rows);
    const float frame_w = static_cast<float>(image->width);
    const float frame_h = image->height / static_cast<float>(rows);
    const float w = std::floor(frame_w * px + 0.5f);
    const float h = std::floor(frame_h * px + 0.5f);
    const float off_x = rule.hud_x * k;
    const float off_y = rule.hud_y * k;
    const float left = (rule.corner == 1 || rule.corner == 3) ? v.x + v.w - off_x - w : v.x + off_x;
    const float top = (rule.corner >= 2) ? v.y + v.h - off_y - h : v.y + off_y;
    const float beat = 0.5f + 0.5f * std::sin(static_cast<float>(now % 3142) / 500.0f);
    const float s = 1.0f + rule.pulse / 100.0f * beat;
    const float cx = left + w * 0.5f;
    const float cy = top + h * 0.5f;
    const float v0 = static_cast<float>(angle) / rows;
    OverlayImagePart(image, 0.0f, v0, 1.0f, v0 + 1.0f / rows, cx - w * s * 0.5f, cy - h * s * 0.5f,
                     w * s, h * s, OverlayColor{1.0f, 1.0f, 1.0f, 1.0f});
    EndShaderLayer();
}

constexpr int kMaxPickupCastRules = 4;
struct PickupCastRule {
    char passive[kIdBufSize];
    int tier;
    char match[96];
    char cast[kIdBufSize];
};
PickupCastRule g_pickup_cast_rules[kMaxPickupCastRules] = {};
int g_pickup_cast_rule_count = 0;
volatile LONG g_logged_pickup_cast = 0;

void BuildPickupCastRules() {
    g_pickup_cast_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_pickup_cast_rule_count < kMaxPickupCastRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "pickup_cast")) {
            continue;
        }
        PickupCastRule& out = g_pickup_cast_rules[g_pickup_cast_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        out.tier = RuleArgInt(rule.args, "tier", 0);
        GetRuleArg(rule.args, "match", out.match, sizeof(out.match));
        GetRuleArg(rule.args, "cast", out.cast, sizeof(out.cast));
        if (out.match[0] && out.cast[0]) {
            ++g_pickup_cast_rule_count;
        }
    }
}

void PickupCastAfterCollect(void* pickup, void* collector) {
    if (g_pickup_cast_rule_count == 0 || !pickup || !collector ||
        !IsReadableAddress(static_cast<char*>(pickup) + kPickupOwnerOffset, sizeof(void*))) {
        return;
    }
    void* unit = *reinterpret_cast<void**>(static_cast<char*>(pickup) + kPickupOwnerOffset);
    char name[96] = {};
    if (!unit || !IsReadableAddress(static_cast<char*>(unit) + kCharacterNameKeyOffset, sizeof(GameString)) ||
        !StdStringReadValue(static_cast<char*>(unit) + kCharacterNameKeyOffset, name, sizeof(name))) {
        return;
    }
    for (int r = 0; r < g_pickup_cast_rule_count; ++r) {
        const PickupCastRule& rule = g_pickup_cast_rules[r];
        int level = 0;
        if (!CharacterHasPassive(collector, rule.passive, &level) ||
            (rule.tier != 0 && level != rule.tier)) {
            continue;
        }
        const char* words = rule.match;
        bool hit = false;
        while (*words && !hit) {
            char word[32];
            int n = 0;
            while (*words && *words != ',' && n < 31) {
                word[n++] = *words++;
            }
            word[n] = 0;
            while (*words == ',') {
                ++words;
            }
            hit = n > 0 && PocketNameHasWord(name, word);
        }
        if (hit) {
            QueuePickupChargeHelper(collector, rule.cast);
            LogOnce(&g_logged_pickup_cast, kOwner, "pickup_cast: a matching pickup cast its helper");
        }
    }
}
