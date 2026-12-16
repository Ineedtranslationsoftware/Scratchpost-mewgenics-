void __fastcall Hook_CharacterReceiveDamage(void* character, const void* damage_instance);

struct DriveByPending {
    void* unit;
    std::uint64_t generation;
    const void* ability;
    BoardPosition from;
    BoardPosition to;
    int damage;
    ULONGLONG tick;
};
constexpr int kMaxDriveBys = 4;
constexpr ULONGLONG kDriveByArmMs = 15000;
DriveByPending g_drive_bys[kMaxDriveBys] = {};
int g_drive_by_next = 0;
volatile LONG g_logged_drive_by = 0;

#include "../reat/drive_by.inl"

void DriveByOnTrigger(void* ability, void* caster, const void* turn_action) {
    if (!ability || !caster || !turn_action || !AbilityKeywords(ability)->drive_by ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10, sizeof(std::uint64_t))) {
        return;
    }
    BoardPosition from, to;
    if (!ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(static_cast<const char*>(turn_action) + 0x10),
                           &to) ||
        !ReadTacticsPosition(FindCharacterTacticsObject(caster), &from)) {
        return;
    }
    const void* gon = DukeAbilityGon(ability);
    const int damage = REAT::Pocket::ReadMoveDamage(ability, gon);
    DriveByPending& p = g_drive_bys[g_drive_by_next];
    g_drive_by_next = (g_drive_by_next + 1) % kMaxDriveBys;
    p = {};
    p.unit = caster;
    p.ability = ability;
    p.from = from;
    p.to = to;
    p.damage = REAT::Pocket::MoveDamage(damage);
    p.tick = GetTickCount64();
    if (!ReadCharacterGeneration(caster, &p.generation)) {
        p = {};
    }
}

void DriveByHit(void* caster, const void* ability, void* unit, int damage) {
    void* source_object = FindCharacterTacticsObject(caster);
    if (!source_object) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, kDamageInstanceBytes);
    const char* base = static_cast<const char*>(ability);
    if (base && IsReadableAddress(base + kAbilityDamageInstanceOffset, kDamageInstanceBytes)) {
        MemoryCopyBytes(instance, base + kAbilityDamageInstanceOffset, kDamageInstanceBytes);
        *reinterpret_cast<void**>(instance + 0x08) = nullptr;
        *reinterpret_cast<void**>(instance + 0x18) = nullptr;
        *reinterpret_cast<const void**>(instance + 0x20) = ability;
    }
    *reinterpret_cast<void**>(instance) = source_object;
    *reinterpret_cast<void**>(instance + 0x10) = caster;
    *reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset) = 2;
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = damage;
    *reinterpret_cast<int*>(instance + kDamageInstanceKnockbackOffset) = 0;
    Hook_CharacterReceiveDamage(unit, instance);
}

void DriveByShoot(const DriveByPending& p) {
    BoardPosition end = p.to;
    BoardPosition now;
    int width = 0, height = 0;
    if (!ReadTacticsGridSize(p.unit, &width, &height)) {
        return;
    }
    if (ReadTacticsPosition(FindCharacterTacticsObject(p.unit), &now) &&
        ((now.x == p.from.x) != (now.y == p.from.y))) {
        end = now;
    }
    const int dx = end.x > p.from.x ? 1 : end.x < p.from.x ? -1 : 0;
    const int dy = end.y > p.from.y ? 1 : end.y < p.from.y ? -1 : 0;
    if ((dx != 0) == (dy != 0)) {
        return;
    }
    const int steps = dx ? (end.x - p.from.x) * dx : (end.y - p.from.y) * dy;
    constexpr int kMaxHit = 64;
    void* hit[kMaxHit] = {};
    int hits = 0;
    for (int s = 1; s <= steps; ++s) {
        const BoardPosition tile = {p.from.x + dx * s, p.from.y + dy * s};
        for (int side = -1; side <= 1; side += 2) {
            for (int k = 1; k < 64 && hits < kMaxHit; ++k) {
                const BoardPosition q = {tile.x + dy * side * k, tile.y + dx * side * k};
                if (q.x < 0 || q.y < 0 || q.x >= width || q.y >= height) {
                    break;
                }
                void* unit = FindCharacterAtPosition(p.unit, q);
                int health = 0;
                bool seen = !unit || unit == p.unit || UnitIsDead(unit) ||
                            !ReadAt(unit, kCharacterCurrentHealthOffset, &health) || health <= 0;
                for (int j = 0; j < hits && !seen; ++j) seen = hit[j] == unit;
                if (!seen) hit[hits++] = unit;
            }
        }
    }
    for (int j = 0; j < hits; ++j) {
        int health = 0;
        if (ReadAt(hit[j], kCharacterCurrentHealthOffset, &health) && health > 0) {
            DriveByHit(p.unit, p.ability, hit[j], p.damage);
        }
    }
    LogOnce(&g_logged_drive_by, kOwner, "drive_by: a dash shot the units beside its path");
}

void DriveByEndMove(void* character) {
    const ULONGLONG now = GetTickCount64();
    for (DriveByPending& entry : g_drive_bys) {
        if (!entry.unit || entry.unit != character) {
            continue;
        }
        const DriveByPending p = entry;
        entry = {};
        if (now - p.tick <= kDriveByArmMs && CharacterGenerationIs(p.unit, p.generation) && !UnitIsDead(p.unit)) {
            DriveByShoot(p);
        }
    }
}
