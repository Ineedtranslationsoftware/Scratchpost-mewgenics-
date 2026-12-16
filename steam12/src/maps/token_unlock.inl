constexpr int kMaxTokenUnlocks = 16;

struct TokenUnlockRule {
    char node[kIdBufSize];
    char token[kIdBufSize];
};

TokenUnlockRule g_token_unlocks[kMaxTokenUnlocks] = {};
int g_token_unlock_count = 0;
bool g_token_unlock_busy = false;

void SetupTokenUnlock() {
    g_token_unlock_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_token_unlock_count < kMaxTokenUnlocks; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "token_unlock") || !rule.passive[0]) {
            continue;
        }
        TokenUnlockRule& r = g_token_unlocks[g_token_unlock_count];
        if (!GetRuleArg(rule.args, "token", r.token, sizeof(r.token)) || !r.token[0]) {
            Log(kOwner, "token_unlock: a rule has no token=; skipped");
            continue;
        }
        CopyRuleText(r.node, kIdBufSize, rule.passive);
        ++g_token_unlock_count;
    }
}

bool RunTokenSet(const char* want) {
    const char* director = BossRushDirector();
    if (!director || !want || !want[0]) {
        return false;
    }
    const char* begin = *reinterpret_cast<const char* const*>(director + kDirectorTokensBegin);
    const char* end = *reinterpret_cast<const char* const*>(director + kDirectorTokensEnd);
    for (const char* token = begin; begin && token < end; token += 0x20) {
        if (StdStringEquals(token, want)) {
            return true;
        }
    }
    return false;
}

char __fastcall Hook_NodeRefresh(void* node);

void TokenUnlockRefresh(void* node) {
    if (g_token_unlock_count == 0 || g_token_unlock_busy || !node ||
        !IsReadableAddress(static_cast<char*>(node) + kMapNodeMapOffset, sizeof(void*))) {
        return;
    }
    char* screen = *reinterpret_cast<char**>(static_cast<char*>(node) + kMapNodeMapOffset);
    if (!screen || !IsReadableAddress(screen + kMapScreenNodeCount, 12)) {
        return;
    }
    const unsigned count = *reinterpret_cast<unsigned*>(screen + kMapScreenNodeCount);
    char** nodes = *reinterpret_cast<char***>(screen + kMapScreenNodes);
    if (!nodes || !IsReadableAddress(nodes, sizeof(char*) * (count < 512 ? count : 512))) {
        return;
    }
    g_token_unlock_busy = true;
    for (unsigned i = 0; i < count && i < 512; ++i) {
        char* m = nodes[i];
        if (!m || !IsReadableAddress(m + kMapNodeNameOffset, 0x20) || !IsWritableAddress(m + kMapNodeLocked, 1) ||
            !m[kMapNodeLocked]) {
            continue;
        }
        for (int r = 0; r < g_token_unlock_count; ++r) {
            const TokenUnlockRule& rule = g_token_unlocks[r];
            if (!StdStringEquals(m + kMapNodeNameOffset, rule.node) || !RunTokenSet(rule.token)) {
                continue;
            }
            m[kMapNodeLocked] = 0;
            char message[2 * kIdBufSize + 40];
            wsprintfA(message, "token_unlock: %s opened (%s)", rule.node, rule.token);
            Log(kOwner, message);
            if (m != node) {
                Hook_NodeRefresh(m);
            }
            break;
        }
    }
    g_token_unlock_busy = false;
}
