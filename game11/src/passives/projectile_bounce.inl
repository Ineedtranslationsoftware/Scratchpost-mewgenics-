constexpr int kMaxBounceRules = 4;
char g_bounce_passive[kMaxBounceRules][kIdBufSize] = {};
char g_bounce_skip_name[kMaxBounceRules][96] = {};
int g_bounce_count = 0;
volatile LONG g_logged_bounce = 0;

int BounceRuleFor(void* owner, int* level_out) {
    for (int i = 0; i < g_bounce_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(owner, g_bounce_passive[i], &level)) {
            *level_out = level;
            return i;
        }
    }
    return -1;
}

void DealCreditedHit(void* target, void* source, int amount, int type) {
    void* source_object = FindCharacterTacticsObject(source);
    if (!source_object || !g_original_receive_damage || amount <= 0) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, kDamageInstanceBytes);
    *reinterpret_cast<void**>(instance) = source_object;
    *reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset) = type;
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = amount;
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    GatedReceiveDamage(target, instance);
}

void ApplyProjectileBounce(void* owner, void* shooter, int rule, int count,
                           int amount, int type) {
    int width = 0;
    int height = 0;
    BoardPosition here;
    void* owner_object = FindCharacterTacticsObject(owner);
    if (count <= 0 || amount <= 0 || !g_vanilla_character_is_enemy ||
        !owner_object || !ReadTacticsPosition(owner_object, &here) ||
        !ReadTacticsGridSize(owner, &width, &height) || width <= 0 ||
        width > 64 || height <= 0 || height > 64) {
        return;
    }
    constexpr int kMaxCandidates = 48;
    void* found[kMaxCandidates] = {};
    int distance[kMaxCandidates] = {};
    int found_count = 0;
    for (int y = 0; y < height && found_count < kMaxCandidates; ++y) {
        for (int x = 0; x < width && found_count < kMaxCandidates; ++x) {
            const BoardPosition position = {x, y};
            void* other = FindCharacterAtPosition(owner, position);
            if (!other || other == owner || other == shooter ||
                !g_vanilla_character_is_enemy(owner, other, 0)) {
                continue;
            }
            if (!IsReadableAddress(static_cast<const char*>(other) +
                                       kCharacterCurrentHealthOffset,
                                   sizeof(int)) ||
                *reinterpret_cast<const int*>(static_cast<const char*>(other) +
                                              kCharacterCurrentHealthOffset) <= 0) {
                continue;
            }
            if (g_bounce_skip_name[rule][0] &&
                StdStringEquals(static_cast<const char*>(other) + 0x248,
                                g_bounce_skip_name[rule])) {
                continue;
            }
            bool duplicate = false;
            for (int k = 0; k < found_count; ++k) {
                if (found[k] == other) duplicate = true;
            }
            if (duplicate) {
                continue;
            }
            const int dx = x - here.x;
            const int dy = y - here.y;
            found[found_count] = other;
            distance[found_count] = dx * dx + dy * dy;
            ++found_count;
        }
    }
    LogOnce(&g_logged_bounce, kOwner,
            "projectile_bounce: an allied projectile bounced to an enemy");
    for (int picked = 0; picked < count; ++picked) {
        int best = -1;
        for (int i = 0; i < found_count; ++i) {
            if (found[i] && (best < 0 || distance[i] < distance[best])) {
                best = i;
            }
        }
        if (best < 0) {
            break;
        }
        DealCreditedHit(found[best], shooter, amount, type);
        found[best] = nullptr;
    }
}
