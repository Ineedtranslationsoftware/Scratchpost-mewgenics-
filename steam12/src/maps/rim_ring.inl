constexpr int kRimMaxRing = 24;
constexpr int kRimMaxKinds = 24;
constexpr int kRimMaxDeck = 64;
constexpr int kMapNodeLevel = 0x50;
constexpr int kMapNodeArt = 0xB0;
constexpr int kMapNodeType = 0x158;
constexpr int kMapNodeLit = 0x18C;
constexpr int kMapNodeButton = 0x198;
constexpr int kButtonState = 0x2F0;
constexpr int kButtonLabels[] = {0x300, 0x320, 0x340, 0x380};
constexpr int kMapScreenNodeCount = 0x7C;
constexpr int kMapScreenNodes = 0x80;
constexpr char kRimTokenPrefix[] = "reat_rim_";

struct RimKind {
    int type;
    int weight;
    char level[48];
    char art[48];
};

struct RimRule {
    bool on;
    char prefix[kIdBufSize];
    char boss_node[kIdBufSize];
    int count;
    RimKind deck[kRimMaxKinds];
    int deck_kinds;
    RimKind bonus[kRimMaxKinds];
    int bonus_kinds;
    int bonus_cards;
    int size;
};
RimRule g_rim = {};

struct RimState {
    unsigned seed;
    int steps;
    int kind[kRimMaxRing];
    bool valid;
};
RimState g_rim_sim = {};

struct RimDeckCache {
    unsigned seed;
    int index;
    int cards[kRimMaxDeck];
    bool valid;
};
RimDeckCache g_rim_deck = {};

int RimTypeFromName(const char* name, SIZE_T length) {
    static const char* const kNames[] = {
        "none", "npc", "enter", "exit", "home", "battle", "hard", "miniboss", "boss", "event",
        "optional_event", "special_event", "shop", "treasure", "furniturebox", "foodbox", "bonus",
        "empty"};
    for (int i = 0; i < static_cast<int>(sizeof(kNames) / sizeof(kNames[0])); ++i) {
        if (StringLength(kNames[i]) == length && MemoryEquals(kNames[i], name, length)) {
            return i;
        }
    }
    return -1;
}

bool RimParseKind(const char* text, SIZE_T length, RimKind* out) {
    MemoryZeroBytes(out, sizeof(*out));
    lstrcpyA(out->art, "auto");
    SIZE_T part[3] = {0, 0, 0};
    const char* start[3] = {text, nullptr, nullptr};
    int field = 0;
    for (SIZE_T i = 0; i < length; ++i) {
        if (text[i] == '/' && field < 2) {
            start[++field] = text + i + 1;
        } else {
            ++part[field];
        }
    }
    out->type = RimTypeFromName(start[0], part[0]);
    if (out->type < 0) {
        return false;
    }
    if (start[1]) {
        CopyRuleToken(out->level, sizeof(out->level), start[1], part[1]);
    }
    if (start[2] && part[2]) {
        CopyRuleToken(out->art, sizeof(out->art), start[2], part[2]);
    }
    return true;
}

int RimParseList(const char* text, RimKind* out, int cap) {
    int count = 0;
    const char* entry = text;
    while (*entry && count < cap) {
        const char* stop = entry;
        while (*stop && *stop != ',') {
            ++stop;
        }
        const char* colon = stop;
        while (colon > entry && *colon != ':') {
            --colon;
        }
        RimKind kind;
        const SIZE_T length = static_cast<SIZE_T>((*colon == ':' ? colon : stop) - entry);
        if (RimParseKind(entry, length, &kind)) {
            kind.weight = 1;
            if (*colon == ':') {
                kind.weight = 0;
                for (const char* d = colon + 1; d < stop && *d >= '0' && *d <= '9'; ++d) {
                    kind.weight = kind.weight * 10 + (*d - '0');
                }
            }
            if (kind.weight > 0) {
                out[count++] = kind;
            }
        }
        entry = *stop ? stop + 1 : stop;
    }
    return count;
}

bool RimIsFight(int type) {
    return type >= 5 && type <= 8;
}

const RimKind& RimCardKind(int card) {
    return card >= 100 ? g_rim.bonus[card - 100] : g_rim.deck[card];
}

void SetupRimRing() {
    g_rim = {};
    g_rim_sim = {};
    g_rim_deck = {};
    const GimmickRule* rule = nullptr;
    for (int i = 0; i < g_gimmick_rule_count && !rule; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "rim_ring") && g_gimmick_rules[i].passive[0]) {
            rule = &g_gimmick_rules[i];
        }
    }
    if (!rule) {
        return;
    }
    lstrcpynA(g_rim.prefix, rule->passive, sizeof(g_rim.prefix));
    g_rim.count = RuleArgInt(rule->args, "count", 7);
    GetRuleArg(rule->args, "boss_node", g_rim.boss_node, sizeof(g_rim.boss_node));
    char text[900];
    if (GetRuleArg(rule->args, "deck", text, sizeof(text))) {
        g_rim.deck_kinds = RimParseList(text, g_rim.deck, kRimMaxKinds);
    }
    if (GetRuleArg(rule->args, "bonus_pool", text, sizeof(text))) {
        g_rim.bonus_kinds = RimParseList(text, g_rim.bonus, kRimMaxKinds);
    }
    g_rim.bonus_cards = g_rim.bonus_kinds > 0 ? RuleArgInt(rule->args, "bonus", 0) : 0;
    bool fight = false;
    g_rim.size = g_rim.bonus_cards;
    for (int k = 0; k < g_rim.deck_kinds; ++k) {
        g_rim.size += g_rim.deck[k].weight;
        fight = fight || RimIsFight(g_rim.deck[k].type);
    }
    if (g_rim.count < 3 || g_rim.count > kRimMaxRing || g_rim.size < 1 || g_rim.size > kRimMaxDeck ||
        !fight || !g_rim.boss_node[0]) {
        Log(kOwner, "rim_ring: needs count 3-24, a boss_node and a deck of 1-64 cards with a fight; rim_ring off");
        return;
    }
    g_rim.on = true;
    char message[200];
    wsprintfA(message, "rim_ring: %s1..%d, deck of %d cards ending on node %d, then %s", g_rim.prefix,
              g_rim.count, g_rim.size, (g_rim.size - 1) % g_rim.count + 1, g_rim.boss_node);
    Log(kOwner, message);
}

int RimIndex(const void* node) {
    if (!g_rim.on || !node || !IsReadableAddress(static_cast<const char*>(node) + kMapNodeNameOffset, 0x20)) {
        return -1;
    }
    char name[kIdBufSize];
    if (!StdStringReadValue(static_cast<const char*>(node) + kMapNodeNameOffset, name, sizeof(name)) ||
        !TextStartsWith(name, g_rim.prefix)) {
        return -1;
    }
    int n = 0;
    const char* digits = name + StringLength(g_rim.prefix);
    if (!*digits) {
        return -1;
    }
    for (; *digits; ++digits) {
        if (*digits < '0' || *digits > '9') {
            return -1;
        }
        n = n * 10 + (*digits - '0');
    }
    return n >= 1 && n <= g_rim.count ? n - 1 : -1;
}

bool RimBossNode(const void* node) {
    return g_rim.on && node && IsReadableAddress(static_cast<const char*>(node) + kMapNodeNameOffset, 0x20) &&
           StdStringEquals(static_cast<const char*>(node) + kMapNodeNameOffset, g_rim.boss_node);
}

unsigned RimHash(unsigned seed, int a, int b) {
    unsigned h = seed ^ (static_cast<unsigned>(a) * 0x9E3779B1u) ^ (static_cast<unsigned>(b) * 0x85EBCA77u);
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

const int* RimDeck(unsigned seed, int index) {
    if (g_rim_deck.valid && g_rim_deck.seed == seed && g_rim_deck.index == index) {
        return g_rim_deck.cards;
    }
    int* cards = g_rim_deck.cards;
    int n = 0;
    for (int k = 0; k < g_rim.deck_kinds; ++k) {
        for (int c = 0; c < g_rim.deck[k].weight; ++c) {
            cards[n++] = k;
        }
    }
    int total = 0;
    for (int k = 0; k < g_rim.bonus_kinds; ++k) {
        total += g_rim.bonus[k].weight;
    }
    for (int b = 0; b < g_rim.bonus_cards; ++b) {
        int pick = static_cast<int>(RimHash(seed, 1000 + index, b) % static_cast<unsigned>(total));
        int k = 0;
        while (k < g_rim.bonus_kinds - 1 && pick >= g_rim.bonus[k].weight) {
            pick -= g_rim.bonus[k].weight;
            ++k;
        }
        cards[n++] = 100 + k;
    }
    for (int i = n - 1; i > 0; --i) {
        const int j = static_cast<int>(RimHash(seed, index, i) % static_cast<unsigned>(i + 1));
        const int swap = cards[i];
        cards[i] = cards[j];
        cards[j] = swap;
    }
    if (!RimIsFight(RimCardKind(cards[n - 1]).type)) {
        for (int i = n - 2; i >= 0; --i) {
            if (RimIsFight(RimCardKind(cards[i]).type)) {
                const int swap = cards[i];
                cards[i] = cards[n - 1];
                cards[n - 1] = swap;
                break;
            }
        }
    }
    g_rim_deck.seed = seed;
    g_rim_deck.index = index;
    g_rim_deck.valid = true;
    return cards;
}

int RimCard(unsigned seed, int card) {
    return RimDeck(seed, card / g_rim.size)[card % g_rim.size];
}

void RimSimulate(unsigned seed, int steps) {
    if (g_rim_sim.valid && g_rim_sim.seed == seed && g_rim_sim.steps == steps) {
        return;
    }
    RimState s = {};
    s.seed = seed;
    s.steps = steps;
    for (int i = 0; i < g_rim.count; ++i) {
        int card = i;
        for (int step = i + 1; step <= steps - 1; step += g_rim.count) {
            card = g_rim.count + step - 1;
        }
        s.kind[i] = RimCard(seed, card);
    }
    s.valid = true;
    g_rim_sim = s;
}

char* RimToken() {
    char* director = BossRushDirector();
    if (!director) {
        return nullptr;
    }
    char* begin = *reinterpret_cast<char**>(director + kDirectorTokensBegin);
    char* end = *reinterpret_cast<char**>(director + kDirectorTokensEnd);
    for (char* token = begin; begin && token < end; token += 0x20) {
        char text[64];
        if (StdStringReadValue(token, text, sizeof(text)) && TextStartsWith(text, kRimTokenPrefix)) {
            return token;
        }
    }
    return nullptr;
}

bool RimReadToken(unsigned* seed, int* steps) {
    const char* token = RimToken();
    char text[64];
    if (!token || !StdStringReadValue(token, text, sizeof(text))) {
        return false;
    }
    const char* c = text + StringLength(kRimTokenPrefix);
    unsigned value = 0;
    for (; *c && *c != '_'; ++c) {
        const int digit = *c >= '0' && *c <= '9' ? *c - '0' : *c >= 'a' && *c <= 'f' ? *c - 'a' + 10 : -1;
        if (digit < 0) {
            return false;
        }
        value = value * 16 + static_cast<unsigned>(digit);
    }
    if (*c != '_') {
        return false;
    }
    int count = 0;
    for (++c; *c >= '0' && *c <= '9'; ++c) {
        count = count * 10 + (*c - '0');
    }
    *seed = value;
    *steps = count;
    return true;
}

bool RimWriteToken(unsigned seed, int steps) {
    char text[64];
    wsprintfA(text, "%s%x_%d", kRimTokenPrefix, seed, steps);
    char* token = RimToken();
    if (token) {
        g_string_assign(token, text, StringLength(text));
        return true;
    }
    char* director = BossRushDirector();
    GameString value;
    if (!director || !g_string_copy || !g_token_grow || !InitGameString(&value, text)) {
        return false;
    }
    char* end = *reinterpret_cast<char**>(director + kDirectorTokensEnd);
    if (end && end != *reinterpret_cast<char**>(director + kDirectorTokensCapacity)) {
        g_string_copy(end, &value);
        *reinterpret_cast<char**>(director + kDirectorTokensEnd) = end + 0x20;
    } else {
        g_token_grow(director + kDirectorTokensBegin, end, &value);
    }
    FreeGameString(&value);
    return true;
}

bool RimLoad(unsigned* seed, int* steps) {
    if (RimReadToken(seed, steps)) {
        return true;
    }
    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    *seed = (static_cast<unsigned>(now.QuadPart) ^ GetTickCount() * 2654435761u) & 0xFFFFFFu;
    *steps = 0;
    if (!RimWriteToken(*seed, *steps)) {
        return false;
    }
    char message[96];
    wsprintfA(message, "rim_ring: new ring, seed %x", *seed);
    Log(kOwner, message);
    return true;
}

void RimSetString(char* at, const char* text) {
    if (!StdStringEquals(at, text)) {
        g_string_assign(at, text, StringLength(text));
    }
}

void RimApply(void* map_screen) {
    if (!map_screen || !IsReadableAddress(static_cast<char*>(map_screen) + kMapScreenNodeCount, 12)) {
        return;
    }
    unsigned seed = 0;
    int steps = 0;
    if (!RimLoad(&seed, &steps)) {
        return;
    }
    RimSimulate(seed, steps);
    const bool done = steps >= g_rim.size;
    const int here = steps > 0 ? (steps - 1) % g_rim.count : -1;
    const unsigned count = *reinterpret_cast<unsigned*>(static_cast<char*>(map_screen) + kMapScreenNodeCount);
    char** nodes = *reinterpret_cast<char***>(static_cast<char*>(map_screen) + kMapScreenNodes);
    for (unsigned i = 0; nodes && i < count && i < 512; ++i) {
        char* node = nodes[i];
        if (RimBossNode(node)) {
            node[kMapNodeLocked] = done ? 0 : 1;
            continue;
        }
        const int index = RimIndex(node);
        if (index < 0) {
            continue;
        }
        const RimKind& kind = RimCardKind(g_rim_sim.kind[index]);
        *reinterpret_cast<int*>(node + kMapNodeType) = kind.type;
        RimSetString(node + kMapNodeLevel, kind.level);
        RimSetString(node + kMapNodeArt, kind.art);
        node[kMapNodeLocked] = done && index != here ? 1 : 0;
        if (index != here) {
            node[kMapNodeCleared] = 0;
        }
    }
}

bool RimNodeRefresh(void* node) {
    const int index = RimIndex(node);
    if (index < 0 && !RimBossNode(node)) {
        return false;
    }
    char* n = static_cast<char*>(node);
    RimApply(*reinterpret_cast<char**>(n + kMapNodeMapOffset));
    if (index < 0) {
        return false;
    }
    char* button = *reinterpret_cast<char**>(n + kMapNodeButton);
    if (button && IsReadableAddress(button + kButtonLabels[3], 0x20)) {
        for (int label : kButtonLabels) {
            RimSetString(button + label, "");
        }
    }
    if (!n[kMapNodeCleared]) {
        return false;
    }
    n[kMapNodeCleared] = 0;
    return true;
}

void RimNodeRefreshAfter(void* node, bool uncleared) {
    if (!uncleared) {
        return;
    }
    char* n = static_cast<char*>(node);
    n[kMapNodeCleared] = 1;
    n[kMapNodeLit] = 1;
    char* button = *reinterpret_cast<char**>(n + kMapNodeButton);
    if (button && IsReadableAddress(button + kButtonState, 4)) {
        *reinterpret_cast<int*>(button + kButtonState) = 4;
    }
}

char __fastcall Hook_NodeRefresh(void* node);

void RimRedraw(void* map_screen, bool all, int index) {
    const unsigned count = *reinterpret_cast<unsigned*>(static_cast<char*>(map_screen) + kMapScreenNodeCount);
    char** nodes = *reinterpret_cast<char***>(static_cast<char*>(map_screen) + kMapScreenNodes);
    for (unsigned i = 0; nodes && i < count && i < 512; ++i) {
        const int at = RimIndex(nodes[i]);
        if ((at >= 0 && (all || at == index)) || (all && RimBossNode(nodes[i]))) {
            Hook_NodeRefresh(nodes[i]);
        }
    }
}

void RimEnterNode(void* map_screen, void* node) {
    const int index = RimIndex(node);
    unsigned seed = 0;
    int steps = 0;
    if (index < 0 || !RimLoad(&seed, &steps)) {
        return;
    }
    if (steps > 0 && index == (steps - 1) % g_rim.count) {
        return;
    }
    if (index != steps % g_rim.count) {
        char message[96];
        wsprintfA(message, "rim_ring: node %d entered at step %d (expected %d)", index + 1, steps,
                  steps % g_rim.count + 1);
        Log(kOwner, message);
        while (steps % g_rim.count != index) {
            ++steps;
        }
    }
    ++steps;
    RimWriteToken(seed, steps);
    RimSimulate(seed, steps);
    RimApply(map_screen);
    const bool done = steps >= g_rim.size;
    if (done) {
        RimRedraw(map_screen, true, 0);
    } else if (steps > 1) {
        RimRedraw(map_screen, false, (index + g_rim.count - 1) % g_rim.count);
    }
    char message[200];
    wsprintfA(message, "rim_ring: step %d of %d, node %d (type %d), the node behind -> type %d%s", steps,
              g_rim.size, index + 1, RimCardKind(g_rim_sim.kind[index]).type,
              RimCardKind(g_rim_sim.kind[(index + g_rim.count - 1) % g_rim.count]).type,
              done ? "; deck done: the boss is open" : "");
    Log(kOwner, message);
}
