constexpr const char* kEdgeOwner = "ClassGimmicks.EdgeDamage";

struct EdgeHitContext {
    int percent;
    BoardPosition aimed;
    void* caster;
};
EdgeHitContext g_edge_hit = {};
volatile LONG g_logged_edge_scaled = 0;
volatile LONG g_logged_edge_full = 0;

bool EdgeBeforeProjectileUpdate(void* projectile) {
    if (!projectile ||
        !IsReadableAddress(static_cast<char*>(projectile) + kProjectileAbilityOffset, sizeof(void*)) ||
        !IsReadableAddress(static_cast<char*>(projectile) + kProjDestTileOffset, sizeof(std::uint64_t))) {
        return false;
    }
    void* ability = *reinterpret_cast<void**>(static_cast<char*>(projectile) + kProjectileAbilityOffset);
    const int percent = ability ? AbilityKeywords(ability)->edge_damage : 0;
    if (percent <= 0) {
        return false;
    }
    g_edge_hit.percent = percent;
    g_edge_hit.caster = SpiralCaster(ability);
    ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(static_cast<char*>(projectile) + kProjDestTileOffset),
                      &g_edge_hit.aimed);
    return true;
}

void EdgeAfterProjectileUpdate() {
    g_edge_hit = {};
}

bool EdgeHitDamage(void* character, int amount, int* out) {
    if (g_edge_hit.percent <= 0 || !character || amount <= 0 || character == g_edge_hit.caster) {
        return false;
    }
    BoardPosition at = {};
    void* tactics = FindCharacterTacticsObject(character);
    if (!tactics || !ReadTacticsPosition(tactics, &at)) {
        return false;
    }
    if (at.x == g_edge_hit.aimed.x && at.y == g_edge_hit.aimed.y) {
        LogOnce(&g_logged_edge_full, kEdgeOwner, "edge_damage: the aimed unit took the full hit");
        return false;
    }
    *out = REAT::Attacks::ScaleHit(amount, g_edge_hit.percent);
    LogOnce(&g_logged_edge_scaled, kEdgeOwner, "edge_damage: a unit off the aimed tile took its share");
    return true;
}
