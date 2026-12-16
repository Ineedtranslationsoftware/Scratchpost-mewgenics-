struct StreamerRule {
    char passive[kIdBufSize];
    int start, request, sub_per, gain2, loss2;
    int kill, kill_ally, multikill, overkill, hit, hit_ally, boom, self_hit;
    int debuff, buff, heal, heal_self, hurt, carried, downed, funeral, idle, streak;
};
StreamerRule g_streamer = {};
bool g_streamer_on = false;

enum StreamerRequest {
    kStreamNoRequest,
    kStreamWantKill, kStreamWantDoubleKill, kStreamWantAlly, kStreamWantAllyKill, kStreamWantDebuff,
    kStreamWantHits, kStreamWantNoHeal, kStreamWantSelfHit, kStreamWantNoMove, kStreamWantBoom,
    kStreamWantBasicOnly, kStreamWantOverkill, kStreamWantBurn,
    kStreamRequestKinds
};
const char* const kStreamRequestNames[kStreamRequestKinds] = {
    "", "KILL", "DOUBLEKILL", "ALLY", "ALLYKILL", "DEBUFF", "HITS", "NOHEAL", "SELFHIT", "NOMOVE", "BOOM",
    "BASICONLY", "OVERKILL", "BURN"};
const int kStreamRequestTier[kStreamRequestKinds] = {0, 2, 3, 2, 3, 2, 2, 1, 1, 1, 2, 1, 3, 2};

enum StreamerMood { kStreamIdle, kStreamKill, kStreamFriendly, kStreamHeal, kStreamHurt, kStreamBoring,
                    kStreamDowned, kStreamStreak, kStreamMoods };
const char* const kStreamMoodNames[kStreamMoods] = {"IDLE", "KILL", "FRIENDLY", "HEAL", "HURT", "BORING",
                                                    "DOWNED", "STREAK"};
const int kStreamMoodWeight[kStreamMoods] = {0, 6, 7, 5, 3, 1, 8, 4};

struct StreamerUnit {
    void* unit;
    void* battle;
    int level;
    int viewers;
    int subs;
    int request;
    int request_line;
    int kills, ally_kills, ally_hits, debuffs, hits, heals, self_hits, booms, burns, spells, basics,
        overkills, actions;
    BoardPosition start_tile;
    bool has_start_tile;
    int streak;
    int mood;
    int live_mood;
    int live_left;
    int pay_coins, pay_buffs;
    int result;
    bool started;
};
constexpr int kMaxStreamers = 4;
StreamerUnit g_streamers[kMaxStreamers] = {};

constexpr int kStreamLineChars = 120;
constexpr int kStreamPoolLines = 64;
constexpr int kStreamAskLines = 32;
constexpr int kStreamDonoLines = 99;
struct StreamerPool {
    char text[kStreamPoolLines][kStreamLineChars];
    int count;
};
struct StreamerAskPool {
    char text[kStreamAskLines][kStreamLineChars];
    int count;
};
StreamerPool g_stream_pools[kStreamMoods] = {};
StreamerAskPool g_stream_asks[kStreamRequestKinds] = {};
StreamerAskPool g_stream_done = {};
char g_stream_goals[kStreamRequestKinds][96] = {};
StreamerAskPool g_stream_failed = {};
char g_stream_donos[kStreamDonoLines][kStreamLineChars] = {};
int g_stream_dono_count = 0;
char g_stream_viewers_word[32] = {};
char g_stream_subs_word[32] = {};
char g_stream_live_word[32] = {};
bool g_stream_text_loaded = false;

struct StreamerChat {
    char text[kStreamLineChars + 48];
    OverlayColor color;
    ULONGLONG start;
    int lane;
};
constexpr int kMaxStreamChat = 24;
StreamerChat g_stream_chat[kMaxStreamChat] = {};
constexpr ULONGLONG kStreamChatGapMs = 700;
constexpr ULONGLONG kStreamChatCrossMs = 7000;
constexpr int kStreamLanes = 7;
ULONGLONG g_stream_lane_start[kStreamLanes] = {};
ULONGLONG g_stream_next_line = 0;
bool g_stream_top_reserved = false;
ULONGLONG g_stream_top_free = 0;
ULONGLONG g_stream_next_ask = 0;
void* g_stream_live_unit = nullptr;
unsigned int g_stream_seed = 0;
volatile LONG g_logged_streamer = 0;
volatile LONG g_logged_streamer_pay = 0;

int StreamerRandom(int n) {
    if (n <= 0) {
        return 0;
    }
    if (!g_stream_seed) {
        g_stream_seed = static_cast<unsigned int>(GetTickCount64()) | 1u;
    }
    g_stream_seed ^= g_stream_seed << 13;
    g_stream_seed ^= g_stream_seed >> 17;
    g_stream_seed ^= g_stream_seed << 5;
    return static_cast<int>(g_stream_seed % static_cast<unsigned int>(n));
}

void BuildStreamerRules() {
    g_streamer_on = false;
    g_streamer = {};
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "streamer") || !rule.passive[0]) {
            continue;
        }
        StreamerRule& s = g_streamer;
        const char* a = rule.args;
        CopyRuleText(s.passive, kIdBufSize, rule.passive);
        s.start = RuleArgInt(a, "start", 10);
        s.request = RuleArgInt(a, "request", 35);
        s.sub_per = RuleArgInt(a, "sub_per", 25);
        s.gain2 = RuleArgInt(a, "gain2", 150);
        s.loss2 = RuleArgInt(a, "loss2", 50);
        s.kill = RuleArgInt(a, "kill", 30);
        s.kill_ally = RuleArgInt(a, "kill_ally", 60);
        s.multikill = RuleArgInt(a, "multikill", 20);
        s.overkill = RuleArgInt(a, "overkill", 10);
        s.hit = RuleArgInt(a, "hit", 5);
        s.hit_ally = RuleArgInt(a, "hit_ally", 15);
        s.boom = RuleArgInt(a, "boom", 5);
        s.self_hit = RuleArgInt(a, "self_hit", 8);
        s.debuff = RuleArgInt(a, "debuff", 5);
        s.buff = RuleArgInt(a, "buff", 10);
        s.heal = RuleArgInt(a, "heal", 20);
        s.heal_self = RuleArgInt(a, "heal_self", 5);
        s.hurt = RuleArgInt(a, "hurt", 3);
        s.carried = RuleArgInt(a, "carried", 10);
        s.downed = RuleArgInt(a, "downed", 40);
        s.funeral = RuleArgInt(a, "funeral", 10);
        s.idle = RuleArgInt(a, "idle", 15);
        s.streak = RuleArgInt(a, "streak", 10);
        if (s.sub_per <= 0) {
            s.sub_per = 25;
        }
        g_streamer_on = true;
        break;
    }
    for (StreamerUnit& s : g_streamers) {
        s = {};
    }
    for (StreamerChat& c : g_stream_chat) {
        c = {};
    }
}

int StreamerNarrow(const wchar_t* text, unsigned long long length, char* out, int size) {
    int n = 0;
    for (unsigned long long i = 0; text && i < length && n + 1 < size; ++i) {
        wchar_t c = text[i];
        if (c == 0x2019 || c == 0x2018) c = L'\'';
        if (c == 0x201C || c == 0x201D) c = L'"';
        out[n++] = (c >= 32 && c <= 126) ? static_cast<char>(c) : '?';
    }
    out[n] = 0;
    return n;
}

bool StreamerCatNameAt(const wchar_t* text, unsigned long long i, unsigned long long length) {
    static const wchar_t kMark[] = L"{cat_name}";
    for (unsigned long long k = 0; kMark[k]; ++k) {
        if (i + k >= length || text[i + k] != kMark[k]) {
            return false;
        }
    }
    return true;
}

bool StreamerText(const char* key, char* out, int size, bool plain = false) {
    out[0] = 0;
    ForecastWide wide = {};
    if (!GameTextOfKey(key, &wide)) {
        return false;
    }
    const wchar_t* text = wide.capacity > 7 ? wide.heap : wide.inline_text;
    bool same_as_key = text && wide.size == static_cast<unsigned long long>(lstrlenA(key));
    for (unsigned long long i = 0; same_as_key && i < wide.size; ++i) {
        same_as_key = text[i] == static_cast<wchar_t>(key[i]);
    }
    bool shown = text && !same_as_key;
    for (unsigned long long i = 0; shown && plain && i < wide.size; ++i) {
        const wchar_t c = text[i];
        shown = c != L'\n' && c != L'\r' && c != L'[' && (c != L'{' || StreamerCatNameAt(text, i, wide.size));
    }
    const int n = shown ? StreamerNarrow(text, wide.size, out, size) : 0;
    FreeGameWide(&wide);
    return n > 0;
}

template <int Lines>
int StreamerLoadLines(char (*lines)[kStreamLineChars], const char* prefix) {
    int count = 0;
    for (int i = 1; i <= Lines; ++i) {
        char key[80];
        wsprintfA(key, "%s_%02d", prefix, i);
        if (!StreamerText(key, lines[count], kStreamLineChars)) {
            break;
        }
        ++count;
    }
    return count;
}

void StreamerLoadText() {
    if (g_stream_text_loaded) {
        return;
    }
    g_stream_text_loaded = true;
    for (int m = 0; m < kStreamMoods; ++m) {
        char prefix[64];
        wsprintfA(prefix, "REAT_HUNTER_CHAT_%s", kStreamMoodNames[m]);
        g_stream_pools[m].count = StreamerLoadLines<kStreamPoolLines>(g_stream_pools[m].text, prefix);
    }
    for (int r = 1; r < kStreamRequestKinds; ++r) {
        char prefix[64];
        wsprintfA(prefix, "REAT_HUNTER_REQUEST_%s", kStreamRequestNames[r]);
        g_stream_asks[r].count = StreamerLoadLines<kStreamAskLines>(g_stream_asks[r].text, prefix);
        char goal[64];
        wsprintfA(goal, "REAT_HUNTER_GOAL_%s", kStreamRequestNames[r]);
        StreamerText(goal, g_stream_goals[r], sizeof(g_stream_goals[r]));
    }
    g_stream_done.count = StreamerLoadLines<kStreamAskLines>(g_stream_done.text, "REAT_HUNTER_REQUEST_DONE");
    g_stream_failed.count = StreamerLoadLines<kStreamAskLines>(g_stream_failed.text, "REAT_HUNTER_REQUEST_FAILED");
    g_stream_dono_count = 0;
    for (int i = 1; i <= kStreamDonoLines && g_stream_dono_count < kStreamDonoLines; ++i) {
        char key[64];
        wsprintfA(key, "REAT_HUNTER_DONO_%04d", i);
        char* slot = g_stream_donos[g_stream_dono_count];
        if (!StreamerText(key, slot, kStreamLineChars, true)) {
            continue;
        }
        bool repeat = false;
        for (int k = 0; k < g_stream_dono_count && !repeat; ++k) {
            repeat = TextEquals(g_stream_donos[k], slot);
        }
        if (!repeat) {
            ++g_stream_dono_count;
        }
    }
    if (!StreamerText("REAT_HUNTER_STREAM_VIEWERS", g_stream_viewers_word, sizeof(g_stream_viewers_word))) {
        CopyRuleText(g_stream_viewers_word, sizeof(g_stream_viewers_word), "viewers");
    }
    if (!StreamerText("REAT_HUNTER_STREAM_SUBS", g_stream_subs_word, sizeof(g_stream_subs_word))) {
        CopyRuleText(g_stream_subs_word, sizeof(g_stream_subs_word), "subs");
    }
    if (!StreamerText("REAT_HUNTER_STREAM_LIVE", g_stream_live_word, sizeof(g_stream_live_word))) {
        CopyRuleText(g_stream_live_word, sizeof(g_stream_live_word), "LIVE");
    }
}

void StreamerCatName(void* unit, char* out, int size) {
    out[0] = 0;
    const char* data = static_cast<const char*>(ShieldUnitCatData(unit));
    SIZE_T length = 0, cap = 0;
    if (!data || !ReadAt(data + kCatDataNameOffset, 0x10, &length) ||
        !ReadAt(data + kCatDataNameOffset, 0x18, &cap) || length == 0 || length > 60) {
        return;
    }
    const wchar_t* text = cap > 7 ? *reinterpret_cast<const wchar_t* const*>(data + kCatDataNameOffset)
                                  : reinterpret_cast<const wchar_t*>(data + kCatDataNameOffset);
    if (text && IsReadableAddress(text, (length + 1) * sizeof(wchar_t))) {
        StreamerNarrow(text, length, out, size);
    }
}

StreamerUnit* FindStreamer(void* unit, bool create) {
    if (!g_streamer_on || !unit) {
        return nullptr;
    }
    bool known = false;
    for (StreamerUnit& s : g_streamers) {
        known = known || s.unit == unit;
    }
    if (!known && !create) {
        return nullptr;
    }
    void* battle = ReadBattleKey(unit);
    if (!battle) {
        return nullptr;
    }
    for (StreamerUnit& s : g_streamers) {
        if (s.unit == unit && s.battle == battle) {
            return &s;
        }
    }
    if (!create) {
        return nullptr;
    }
    StreamerUnit* free_slot = nullptr;
    for (StreamerUnit& s : g_streamers) {
        if (!s.unit || s.unit == unit || (s.battle != battle && s.battle)) {
            free_slot = &s;
            break;
        }
    }
    if (!free_slot) {
        return nullptr;
    }
    const int level = DukePassiveLevel(unit, g_streamer.passive);
    if (level <= 0) {
        return nullptr;
    }
    *free_slot = {};
    free_slot->unit = unit;
    free_slot->battle = battle;
    free_slot->level = level;
    free_slot->viewers = g_streamer.start;
    return free_slot;
}

void StreamerViewers(StreamerUnit* s, int amount) {
    if (!s || amount == 0) {
        return;
    }
    if (s->level >= 2) {
        amount = amount > 0 ? amount * g_streamer.gain2 / 100 : amount * g_streamer.loss2 / 100;
    }
    s->viewers += amount;
    if (s->viewers < 0) {
        s->viewers = 0;
    }
}

void StreamerSetMood(StreamerUnit* s, int mood) {
    if (!s) {
        return;
    }
    if (kStreamMoodWeight[mood] >= kStreamMoodWeight[s->mood]) {
        s->mood = mood;
    }
    if (s->live_left <= 0 || kStreamMoodWeight[mood] >= kStreamMoodWeight[s->live_mood]) {
        s->live_mood = mood;
        s->live_left = 3;
    }
}

bool StreamerRemovableOk() {
    static int state = 0;
    if (state == 0) {
        const unsigned char* at = g_game_base ? reinterpret_cast<const unsigned char*>(g_game_base +
                                                                                      kStatusRemovableDebuffRva)
                                              : nullptr;
        const bool ours = at && IsReadableAddress(at, 2) && (at[0] == 0xE9 || (at[0] == 0xFF && at[1] == 0x25));
        state = (ours || (g_game_base && PrologueMatches(g_game_base, kStatusRemovableDebuffRva,
                                                         kExpectedStatusRemovableDebuffPrologue,
                                                         sizeof(kExpectedStatusRemovableDebuffPrologue))))
                    ? 1
                    : -1;
    }
    return state > 0;
}

bool StreamerLiveUnit(void* unit) {
    return unit && IsReadableAddress(static_cast<const char*>(unit) + 0x4C2, 1) &&
           *(static_cast<const unsigned char*>(unit) + 0x4C2) == 0;
}

bool StreamerHitCounts(void* victim, const void* damage_instance) {
    if (!g_streamer_on || !victim || !damage_instance || !StreamerLiveUnit(victim) ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return false;
    }
    const unsigned char* bytes = static_cast<const unsigned char*>(victim);
    if (!IsReadableAddress(bytes + kCharacterBounceExcludedOffset, 1) || bytes[kCharacterBounceExcludedOffset] != 0) {
        return false;
    }
    const int kind = *reinterpret_cast<const int*>(static_cast<const char*>(damage_instance) +
                                                   kDamageInstanceTypeOffset);
    return kind != 3 && kind != 5;
}

void StreamerAfterHit(void* victim, const void* damage_instance, int before, int after) {
    if (!g_streamer_on || !victim || !damage_instance || before == after || !CombatScreenUp()) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    const auto* hit = static_cast<const unsigned char*>(damage_instance);
    const int amount = *reinterpret_cast<const int*>(hit + kDamageInstanceAmountOffset);
    const bool boom = (*reinterpret_cast<const std::uint32_t*>(hit + kDamageInstanceElementsOffset) & 0x10000u) != 0;
    const bool killed = before > 0 && after <= 0;

    if (StreamerUnit* v = FindStreamer(victim, false)) {
        if (after > before && attacker && attacker != victim) {
            StreamerViewers(v, -g_streamer.carried);
            StreamerSetMood(v, kStreamHeal);
        } else if (after < before && attacker && attacker != victim && DukeIsEnemy(victim, attacker)) {
            StreamerViewers(v, g_streamer.hurt);
            StreamerSetMood(v, kStreamHurt);
        }
        if (killed) {
            StreamerViewers(v, -g_streamer.downed);
            StreamerSetMood(v, kStreamDowned);
        }
    }
    if (killed) {
        void* battle = ReadBattleKey(victim);
        for (StreamerUnit& s : g_streamers) {
            if (s.unit && s.unit != victim && s.unit != attacker && s.battle == battle &&
                !DukeIsEnemy(s.unit, victim)) {
                StreamerViewers(&s, g_streamer.funeral);
            }
        }
    }
    StreamerUnit* s = attacker ? FindStreamer(attacker, false) : nullptr;
    if (!s) {
        return;
    }
    if (after > before) {
        if (victim == attacker) {
            StreamerViewers(s, -g_streamer.heal_self);
        } else {
            StreamerViewers(s, -g_streamer.heal);
            StreamerSetMood(s, kStreamHeal);
        }
        ++s->heals;
        return;
    }
    if (victim == attacker) {
        StreamerViewers(s, g_streamer.self_hit);
        ++s->self_hits;
        StreamerSetMood(s, kStreamHurt);
        return;
    }
    if (before <= 0) {
        return;
    }
    const bool enemy = DukeIsEnemy(attacker, victim);
    if (boom) {
        StreamerViewers(s, g_streamer.boom);
        ++s->booms;
    }
    if (killed) {
        StreamerViewers(s, enemy ? g_streamer.kill : g_streamer.kill_ally);
        if (s->kills + s->ally_kills > 0) {
            StreamerViewers(s, g_streamer.multikill);
        }
        if (amount - before >= 3) {
            StreamerViewers(s, g_streamer.overkill);
            ++s->overkills;
        }
        if (enemy) {
            ++s->kills;
        } else {
            ++s->ally_kills;
        }
        StreamerSetMood(s, enemy ? kStreamKill : kStreamFriendly);
    } else {
        StreamerViewers(s, enemy ? g_streamer.hit : g_streamer.hit_ally);
        if (!enemy) {
            StreamerSetMood(s, kStreamFriendly);
        }
    }
    if (enemy) {
        ++s->hits;
    } else {
        ++s->ally_hits;
    }
}

void StreamerOnEffect(void* effect_name, void* target, int amount, void* source) {
    if (!g_streamer_on || !source || !target || source == target || amount <= 0 || !effect_name ||
        !g_game_base || !CombatScreenUp() || !StreamerLiveUnit(target)) {
        return;
    }
    StreamerUnit* s = FindStreamer(source, false);
    StreamerUnit* t = FindStreamer(target, false);
    if (!s && !t) {
        return;
    }
    const bool debuff = StatusIsDebuff(effect_name, amount);
    const bool buff = !debuff && StreamerRemovableOk() &&
                      reinterpret_cast<DebuffRemovableFn>(g_game_base + kStatusRemovableDebuffRva)(effect_name);
    if (t && buff) {
        StreamerViewers(t, -g_streamer.carried / 2);
    }
    if (!s) {
        return;
    }
    if (debuff) {
        StreamerViewers(s, g_streamer.debuff);
        ++s->debuffs;
        char name[kIdBufSize] = {};
        if (StdStringReadValue(effect_name, name, sizeof(name)) && TextEquals(name, "Burn")) {
            ++s->burns;
        }
    } else if (buff) {
        StreamerViewers(s, -g_streamer.buff);
        ++s->heals;
        StreamerSetMood(s, kStreamHeal);
    }
}

void StreamerOnTrigger(void* ability, void* caster, void* turn_action) {
    if (!g_streamer_on || !ability || !caster || !turn_action) {
        return;
    }
    StreamerUnit* s = FindStreamer(caster, false);
    if (!s) {
        return;
    }
    if (DukeAbilityIsBasicAttack(caster, ability)) {
        ++s->basics;
        ++s->actions;
        return;
    }
    char id[kIdBufSize] = {};
    if (DukeAbilityId(ability, id, sizeof(id))) {
        for (const char* p = id; *p; ++p) {
            if (p[0] == 'M' && p[1] == 'o' && p[2] == 'v' && p[3] == 'e') {
                return;
            }
        }
    }
    ++s->spells;
    ++s->actions;
}

void StreamerFillName(const char* in, void* unit, char* out, int size) {
    char cat[48] = {};
    StreamerCatName(unit, cat, sizeof(cat));
    if (!cat[0]) {
        CopyRuleText(cat, sizeof(cat), "Hermit");
    }
    const SIZE_T cap = static_cast<SIZE_T>(size);
    SIZE_T at = 0;
    out[0] = 0;
    for (const char* p = in; *p && at + 1 < cap;) {
        if (p[0] == '{' && p[1] == 'c' && p[2] == 'a' && p[3] == 't' && p[4] == '_' && p[5] == 'n' && p[6] == 'a' &&
            p[7] == 'm' && p[8] == 'e' && p[9] == '}') {
            at = AppendText(out, at, cap, cat);
            p += 10;
        } else {
            out[at++] = *p++;
            out[at] = 0;
        }
    }
}

void StreamerSay(const char* text, OverlayColor color, int order) {
    if (!text || !text[0]) {
        return;
    }
    StreamerChat* slot = &g_stream_chat[0];
    for (StreamerChat& c : g_stream_chat) {
        if (!c.text[0]) {
            slot = &c;
            break;
        }
        if (c.start < slot->start) {
            slot = &c;
        }
    }
    StreamerFillName(text, g_stream_live_unit, slot->text, sizeof(slot->text));
    slot->color = color;
    slot->start = GetTickCount64() + static_cast<ULONGLONG>(order) * kStreamChatGapMs;
    const int first = g_stream_top_reserved ? 1 : 0;
    int lane = first;
    for (int i = first + 1; i < kStreamLanes; ++i) {
        if (g_stream_lane_start[i] < g_stream_lane_start[lane]) {
            lane = i;
        }
    }
    g_stream_lane_start[lane] = slot->start;
    slot->lane = lane;
}

void StreamerSayTop(const char* text, OverlayColor color) {
    if (!text || !text[0]) {
        return;
    }
    StreamerChat* slot = &g_stream_chat[0];
    for (StreamerChat& c : g_stream_chat) {
        if (!c.text[0]) {
            slot = &c;
            break;
        }
        if (c.start < slot->start) {
            slot = &c;
        }
    }
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG start = g_stream_top_free > now ? g_stream_top_free : now;
    StreamerFillName(text, g_stream_live_unit, slot->text, sizeof(slot->text));
    slot->color = color;
    slot->start = start;
    slot->lane = 0;
    g_stream_lane_start[0] = start;
    g_stream_top_free = start + static_cast<ULONGLONG>(lstrlenA(slot->text)) * 63ull + 400ull;
}

const char* StreamerPoolLine(int mood) {
    const StreamerPool& pool = g_stream_pools[mood];
    if (pool.count > 0) {
        return pool.text[StreamerRandom(pool.count)];
    }
    const StreamerPool& idle = g_stream_pools[kStreamIdle];
    return idle.count > 0 ? idle.text[StreamerRandom(idle.count)] : nullptr;
}

const char* StreamerAskLine(const StreamerAskPool& pool, int pick) {
    return pool.count > 0 ? pool.text[pick % pool.count] : nullptr;
}

void StreamerDonoLine(StreamerUnit* s, int coins, char* out, int size) {
    out[0] = 0;
    if (g_stream_dono_count <= 0) {
        return;
    }
    const char* line = g_stream_donos[StreamerRandom(g_stream_dono_count)];
    const char* mark = nullptr;
    for (const char* p = line; *p; ++p) {
        if (p[0] == ' ' && p[1] == 'd' && p[2] == 'o' && p[3] == 'n' && p[4] == 'a' && p[5] == 't') {
            mark = p;
            break;
        }
    }
    const char* colon = mark;
    while (colon && *colon && *colon != ':') {
        ++colon;
    }
    char built[kStreamLineChars + 48] = {};
    const SIZE_T cap = sizeof(built);
    if (!mark || !colon || !*colon) {
        CopyRuleText(built, static_cast<int>(cap), line);
    } else {
        char name[64] = {};
        int n = 0;
        for (const char* p = line; p < mark && n + 1 < static_cast<int>(sizeof(name)); ++p) {
            name[n++] = *p;
        }
        SIZE_T at = AppendText(built, 0, cap, name);
        at = AppendText(built, at, cap, " donated ");
        at = AppendDecimal(built, at, cap, coins);
        at = AppendText(built, at, cap, coins == 1 ? " coin" : " coins");
        AppendText(built, at, cap, colon);
    }
    StreamerFillName(built, s->unit, out, size);
}

void StreamerTurnChat(StreamerUnit* s, bool asked) {
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    const OverlayColor gold = {1.0f, 0.82f, 0.3f, 1.0f};
    const OverlayColor green = {0.55f, 1.0f, 0.55f, 1.0f};
    const OverlayColor red = {1.0f, 0.45f, 0.4f, 1.0f};
    int order = 0;
    g_stream_live_unit = s->unit;
    g_stream_top_reserved = asked;
    if (s->result > 0) {
        StreamerSayTop(StreamerAskLine(g_stream_done, StreamerRandom(kStreamAskLines)), gold);
    } else if (s->result < 0) {
        StreamerSayTop(StreamerAskLine(g_stream_failed, StreamerRandom(kStreamAskLines)), red);
    }
    if (s->pay_coins > 0) {
        char dono[kStreamLineChars + 48];
        StreamerDonoLine(s, s->pay_coins, dono, sizeof(dono));
        StreamerSay(dono, green, order++);
    }
    if (asked) {
        const StreamerAskPool& pool = g_stream_asks[s->request];
        for (int i = 0; i < 3 && i < (pool.count > 0 ? pool.count : 1); ++i) {
            StreamerSayTop(StreamerAskLine(pool, s->request_line + i), gold);
        }
        g_stream_next_ask = g_stream_top_free + 800ull;
    }
    if (s->streak >= 2) {
        StreamerSay(StreamerPoolLine(kStreamStreak), white, order++);
    }
    if (order == 0 && s->viewers > 0) {
        StreamerSay(StreamerPoolLine(StreamerRandom(2) == 0 ? s->mood : kStreamIdle), white, order++);
    }
    g_stream_live_unit = s->unit;
    g_stream_next_line = GetTickCount64() + static_cast<ULONGLONG>(order) * kStreamChatGapMs;
}

StreamerUnit* StreamerPanelUnit();

void PollStreamerChat() {
    if (!g_streamer_on || !g_stream_live_unit || !CombatScreenUp()) {
        return;
    }
    ProfileScope profile_scope(kProfStreamer);
    StreamerUnit* s = StreamerPanelUnit();
    if (!s || s->unit != g_stream_live_unit) {
        g_stream_live_unit = nullptr;
        g_stream_top_reserved = false;
        return;
    }
    const ULONGLONG now = GetTickCount64();
    g_stream_top_reserved = s->request != kStreamNoRequest;
    if (g_stream_top_reserved && now >= g_stream_next_ask) {
        StreamerSayTop(StreamerAskLine(g_stream_asks[s->request], StreamerRandom(kStreamAskLines)),
                       {1.0f, 0.82f, 0.3f, 1.0f});
        g_stream_next_ask = g_stream_top_free + 600ull + static_cast<ULONGLONG>(StreamerRandom(900));
    }
    const int rate = s->viewers < 60 ? s->viewers : 60;
    if (rate <= 0 || now < g_stream_next_line) {
        return;
    }
    const ULONGLONG gap = 60000ull / static_cast<ULONGLONG>(rate);
    g_stream_next_line = now + gap * 3 / 4 + static_cast<ULONGLONG>(StreamerRandom(static_cast<int>(gap / 2) + 1));
    int mood = kStreamIdle;
    if (s->live_left > 0) {
        mood = s->live_mood;
        --s->live_left;
    } else if (StreamerRandom(4) == 0) {
        mood = s->mood;
    }
    StreamerSay(StreamerPoolLine(mood), {1.0f, 1.0f, 1.0f, 1.0f}, 0);
}

void StreamerPayout(StreamerUnit* s) {
    void* unit = s->unit;
    int coins = s->pay_coins;
    if (s->result > 0) {
        static const int kStats[4] = {0, 0, 1, 2};
        static const int kCoins[4] = {0, 2, 3, 5};
        const int tier = s->result > 3 ? 3 : s->result;
        const int stats = kStats[tier] + (s->level >= 2 ? 1 : 0);
        if (stats > 0) {
            DispatchVanillaEffect(unit, "AllStatsUp", stats);
        }
        coins += kCoins[tier];
    }
    if (coins > 0) {
        DispatchVanillaEffect(unit, "GainCoins", coins);
    }
    static const char* const kBuffs[] = {"DamageUp", "RangeUp", "Brace", "Shield", "SpeedUp", "LuckUp"};
    for (int i = 0; i < s->pay_buffs; ++i) {
        DispatchVanillaEffect(unit, kBuffs[StreamerRandom(6)], 1);
    }
    if (coins > 0 || s->pay_buffs > 0 || s->result > 0) {
        LogOnce(&g_logged_streamer_pay, kOwner, "streamer: a turn's donos paid out");
    }
}

void StreamerTurnBegin(void* character) {
    if (!g_streamer_on || !character) {
        return;
    }
    StreamerUnit* s = FindStreamer(character, true);
    if (!s) {
        return;
    }
    StreamerLoadText();
    if (s->started) {
        StreamerPayout(s);
    }
    s->started = true;
    s->kills = s->ally_kills = s->ally_hits = s->debuffs = s->hits = s->heals = s->self_hits = 0;
    s->booms = s->burns = s->spells = s->basics = s->overkills = s->actions = 0;
    s->has_start_tile = ReadCharacterTile(character, &s->start_tile);
    s->request = kStreamNoRequest;
    const bool asked = StreamerRandom(100) < g_streamer.request;
    if (asked) {
        s->request = 1 + StreamerRandom(kStreamRequestKinds - 1);
        s->request_line = StreamerRandom(kStreamAskLines);
    }
    StreamerTurnChat(s, asked);
    s->pay_coins = s->pay_buffs = 0;
    s->result = 0;
    s->mood = kStreamIdle;
    LogOnce(&g_logged_streamer, kOwner, "streamer: a streamer's turn started");
}

bool StreamerRequestDone(const StreamerUnit* s, bool moved) {
    switch (s->request) {
        case kStreamWantKill: return s->kills > 0;
        case kStreamWantDoubleKill: return s->kills >= 2;
        case kStreamWantAlly: return s->ally_hits > 0;
        case kStreamWantAllyKill: return s->ally_kills > 0;
        case kStreamWantDebuff: return s->debuffs >= 3;
        case kStreamWantHits: return s->hits >= 3;
        case kStreamWantNoHeal: return s->actions > 0 && s->heals == 0;
        case kStreamWantSelfHit: return s->self_hits > 0;
        case kStreamWantNoMove: return s->actions > 0 && !moved;
        case kStreamWantBoom: return s->booms > 0;
        case kStreamWantBasicOnly: return s->basics > 0 && s->spells == 0;
        case kStreamWantOverkill: return s->overkills > 0;
        case kStreamWantBurn: return s->burns > 0;
        default: return false;
    }
}

void StreamerTurnEnd(void* character) {
    StreamerUnit* s = g_streamer_on ? FindStreamer(character, false) : nullptr;
    if (!s || !s->started) {
        return;
    }
    if (s->actions == 0 && s->hits + s->ally_hits + s->self_hits + s->debuffs + s->heals == 0) {
        StreamerViewers(s, -g_streamer.idle);
        StreamerSetMood(s, kStreamBoring);
    }
    s->streak = s->kills + s->ally_kills > 0 ? s->streak + 1 : 0;
    if (s->streak >= 2) {
        StreamerViewers(s, g_streamer.streak * s->streak);
    }
    s->subs += s->viewers / g_streamer.sub_per;
    int coins = s->viewers / 40 + s->subs / 10;
    s->pay_coins = coins > 8 ? 8 : coins;
    s->pay_buffs = (s->viewers >= 20) + (s->viewers >= 60) + (s->viewers >= 120);
    if (s->request != kStreamNoRequest) {
        BoardPosition now = {};
        const bool moved = s->has_start_tile && ReadCharacterTile(character, &now) &&
                           (now.x != s->start_tile.x || now.y != s->start_tile.y);
        const int tier = kStreamRequestTier[s->request];
        static const int kDone[4] = {0, 25, 40, 70};
        static const int kFailed[4] = {0, 10, 15, 25};
        const bool done = StreamerRequestDone(s, moved);
        s->result = done ? tier : -tier;
        s->viewers += done ? kDone[tier] : -kFailed[tier];
        if (s->viewers < 0) {
            s->viewers = 0;
        }
        s->request = kStreamNoRequest;
    }
}

StreamerUnit* StreamerPanelUnit() {
    void* turn = g_panel_turn_unit;
    if (!turn) {
        return nullptr;
    }
    StreamerUnit* s = FindStreamer(turn, false);
    return s && s->started ? s : nullptr;
}

bool StreamerPanelVisible() {
    return g_streamer_on && g_setting_class_ui && CombatScreenUp() && StreamerPanelUnit() != nullptr;
}

bool StreamerChatVisible() {
    if (!g_streamer_on || !CombatScreenUp()) {
        return false;
    }
    for (const StreamerChat& c : g_stream_chat) {
        if (c.text[0]) {
            return true;
        }
    }
    return false;
}

void StreamerShadowText(float x, float y, float size, const char* text, OverlayColor color) {
    const OverlayColor shadow = {0.0f, 0.0f, 0.0f, color.a * 0.85f};
    const float o = size * 0.07f > 1.0f ? size * 0.07f : 1.0f;
    GameFontText(x + o, y + o, size, text, shadow);
    GameFontText(x, y, size, text, color);
}

void DrawStreamerPanel(int width, int height) {
    ProfileScope profile_scope(kProfStreamer);
    StreamerUnit* s = StreamerPanelUnit();
    if (!s) {
        return;
    }
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float size = v.h * 0.026f;
    const char* ask = s->request != kStreamNoRequest ? g_stream_goals[s->request] : nullptr;
    const bool asking = ask && ask[0];
    float w = v.h * 0.30f;
    if (asking) {
        const float ask_w = GameFontWidth(ask, size * 0.75f) + size * 0.8f;
        w = ask_w > w ? ask_w : w;
    }
    const float h = size * (asking ? 4.1f : 2.6f);
    const float x = v.x + v.w - w - v.h * 0.03f;
    const float y = v.y + v.h * 0.30f;
    const OverlayColor top = {0.10f, 0.10f, 0.13f, 0.88f};
    const OverlayColor bottom = {0.05f, 0.05f, 0.07f, 0.88f};
    GradientRect(x, y, w, h, top, top, bottom, bottom);
    const OverlayColor edge = {0.33f, 0.95f, 0.35f, 0.9f};
    OverlayLine(x, y, x + w, y, 2.0f, edge);
    const float pulse = 0.75f + 0.25f * static_cast<float>(std::sin(GetTickCount64() / 300.0));
    const float pill_w = GameFontWidth(g_stream_live_word, size * 0.8f) + size * 0.6f;
    const OverlayColor pill = {0.85f * pulse, 0.12f, 0.12f, 0.95f};
    GradientRect(x + size * 0.4f, y + size * 0.35f, pill_w, size * 1.0f, pill, pill, pill, pill);
    GameFontText(x + size * 0.7f, y + size * 0.85f, size * 0.8f, g_stream_live_word, {1.0f, 1.0f, 1.0f, 1.0f});
    char line[96];
    wsprintfA(line, "%d %s", s->viewers, g_stream_viewers_word);
    StreamerShadowText(x + size * 0.8f + pill_w, y + size * 0.85f, size, line, {0.95f, 0.95f, 0.95f, 1.0f});
    wsprintfA(line, "%d %s", s->subs, g_stream_subs_word);
    StreamerShadowText(x + size * 0.4f, y + size * 1.95f, size * 0.85f, line, {0.6f, 0.95f, 0.6f, 1.0f});
    if (asking) {
        StreamerShadowText(x + size * 0.4f, y + size * 3.2f, size * 0.75f, ask, {1.0f, 0.82f, 0.3f, 1.0f});
    }
    EndShaderLayer();
}

void DrawStreamerChat(int width, int height) {
    ProfileScope profile_scope(kProfStreamer);
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float size = v.h * 0.032f;
    const ULONGLONG now = GetTickCount64();
    for (StreamerChat& c : g_stream_chat) {
        if (!c.text[0]) {
            continue;
        }
        if (now < c.start) {
            continue;
        }
        const float t = static_cast<float>(now - c.start) / static_cast<float>(kStreamChatCrossMs);
        const float tw = GameFontWidth(c.text, size);
        const float x = v.x + v.w - t * v.w;
        if (x + tw < v.x || now > c.start + 3 * kStreamChatCrossMs) {
            c.text[0] = 0;
            continue;
        }
        const float y = v.y + v.h * (0.07f + 0.045f * static_cast<float>(c.lane));
        StreamerShadowText(x, y, size, c.text, c.color);
    }
    EndShaderLayer();
}
