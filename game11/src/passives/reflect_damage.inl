constexpr int kMaxReflectRules = 4;
char g_reflect_passive[kMaxReflectRules][kIdBufSize] = {};
int g_reflect_percent[kMaxReflectRules][2] = {};
bool g_reflect_ranged_only[kMaxReflectRules][2] = {};
int g_reflect_count = 0;

volatile LONG g_logged_reflect = 0;

int ReflectRuleFor(void* victim, int* level_out) {
    for (int i = 0; i < g_reflect_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(victim, g_reflect_passive[i], &level)) {
            *level_out = level;
            return i;
        }
    }
    return -1;
}

void DealReflectedDamage(void* attacker, void* victim, int amount) {
    void* source_object = FindCharacterTacticsObject(victim);
    if (!source_object || !g_original_receive_damage || amount <= 0) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, kDamageInstanceBytes);
    *reinterpret_cast<void**>(instance) = source_object;
    *reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset) = 0xB;
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = amount;
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    GatedReceiveDamage(attacker, instance);
}

void ApplyReflect(void* attacker, void* victim, int lost_health) {
    int level = 1;
    const int rule = ReflectRuleFor(victim, &level);
    if (rule < 0 || lost_health <= 0) {
        return;
    }
    const int tier = level >= 2 ? 1 : 0;
    const int percent = g_reflect_percent[rule][tier];
    if (percent <= 0) {
        return;
    }
    if (g_reflect_ranged_only[rule][tier]) {
        void* a = FindCharacterTacticsObject(attacker);
        void* v = FindCharacterTacticsObject(victim);
        BoardPosition pa;
        BoardPosition pv;
        if (!a || !v || !ReadTacticsPosition(a, &pa) ||
            !ReadTacticsPosition(v, &pv)) {
            return;
        }
        const int dx = pa.x > pv.x ? pa.x - pv.x : pv.x - pa.x;
        const int dy = pa.y > pv.y ? pa.y - pv.y : pv.y - pa.y;
        if (dx <= 1 && dy <= 1) {
            return;
        }
    }
    if (!IsReadableAddress(static_cast<const char*>(attacker) +
                               kCharacterCurrentHealthOffset,
                           sizeof(int)) ||
        *reinterpret_cast<const int*>(static_cast<const char*>(attacker) +
                                      kCharacterCurrentHealthOffset) <= 0) {
        return;
    }
    int share = (lost_health * percent + 99) / 100;
    if (share < 1) {
        share = 1;
    }
    LogOnce(&g_logged_reflect, kOwner,
            "reflect_damage: hit the attacker with a reflected share");
    DealReflectedDamage(attacker, victim, share);
}
