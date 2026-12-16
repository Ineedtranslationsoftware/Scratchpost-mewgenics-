constexpr int kBlockTakesTurnsOffset = 0xCD7;
constexpr int kMaxBlockBreaks = 32;

struct BlockBreak {
    void* caster;
    int x;
    int y;
    bool ahead;
};
BlockBreak g_block_breaks[kMaxBlockBreaks] = {};
int g_block_break_next = 0;
volatile LONG g_logged_block_break = 0;

bool BreakableBlock(void* unit, void* caster) {
    const char* p = static_cast<const char*>(unit);
    if (!unit || unit == caster || !IsReadableAddress(p + kBlockTakesTurnsOffset, 4) ||
        p[kBlockTakesTurnsOffset] != 0) {
        return false;
    }
    return UnitDataHasTag(unit, "pickup") <= 0 && UnitDataHasTag(unit, "bomb") <= 0;
}

void RunBlockBreak(std::uintptr_t payload) {
    const BlockBreak b = g_block_breaks[payload % kMaxBlockBreaks];
    if (!b.caster) {
        return;
    }
    BoardPosition at = {b.x, b.y};
    if (b.ahead) {
        void* tactics = FindCharacterTacticsObject(b.caster);
        BoardPosition here{};
        int fx = 0;
        int fy = 0;
        if (!tactics || !ReadTacticsPosition(tactics, &here) || !ReadTacticsObjectFacingVector(tactics, &fx, &fy)) {
            return;
        }
        at = {here.x + fx, here.y + fy};
    }
    void* unit = FindCharacterAtPosition(b.caster, at);
    if (!BreakableBlock(unit, b.caster)) {
        return;
    }
    const char* p = static_cast<const char*>(unit);
    const bool inanimate = IsReadableAddress(p + kCharacterBounceExcludedOffset, 1) && p[kCharacterBounceExcludedOffset];
    DispatchVanillaEffect(unit, inanimate ? "VaporizeInanimate" : "Vaporize", 1, b.caster);
    LogOnce(&g_logged_block_break, kOwner, "break_blocks: a block was smashed");
}

void QueueBlockBreak(void* caster, int x, int y, bool ahead) {
    const int slot = g_block_break_next;
    g_block_break_next = (g_block_break_next + 1) % kMaxBlockBreaks;
    g_block_breaks[slot] = {caster, x, y, ahead};
    QueueGameCallback(caster, &RunBlockBreak, static_cast<std::uintptr_t>(slot));
}

void BreakBlocksAfterApply(void* ability, std::uint64_t tile) {
    const AbilityKeywordInfo* k = ability ? AbilityKeywords(ability) : nullptr;
    void* caster = k && k->break_blocks ? AbilityCaster(ability) : nullptr;
    BoardPosition at{};
    if (!caster || !ReadBoardPosition(tile, &at) || !BreakableBlock(FindCharacterAtPosition(caster, at), caster)) {
        return;
    }
    QueueBlockBreak(caster, at.x, at.y, false);
}

void BreakBlockAheadAfterTrigger(void* ability, void* caster) {
    const AbilityKeywordInfo* k = ability ? AbilityKeywords(ability) : nullptr;
    if (k && k->break_block_ahead && caster) {
        QueueBlockBreak(caster, 0, 0, true);
    }
}
