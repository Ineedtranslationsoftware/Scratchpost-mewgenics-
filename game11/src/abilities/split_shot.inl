constexpr const char* kSplitOwner = "ClassGimmicks.SplitShot";
constexpr int kMaxSplitFlights = 16;

int CollectBoardUnits(void* reference, void** out, int max);

struct SplitFlight {
    void* projectile;
    void* ability;
    int percent;
    bool split;
    int range;
    bool bounce;
    ULONGLONG seen;
};
SplitFlight g_split_flights[kMaxSplitFlights] = {};
int g_split_hit_percent = 0;
volatile LONG g_logged_split_jump = 0;
volatile LONG g_logged_split_none = 0;
volatile LONG g_logged_split_fail = 0;
volatile LONG g_logged_split_scaled = 0;

int MarkStacks(void* unit, const char* status);

constexpr int kMaxBounceShotRules = 4;
struct BounceShotRule {
    char status[kIdBufSize];
    int range;
};
BounceShotRule g_bounce_shot_rules[kMaxBounceShotRules] = {};
int g_bounce_shot_rule_count = 0;
volatile LONG g_logged_bounce_shot = 0;

void BuildBounceShotRules() {
    g_bounce_shot_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_bounce_shot_rule_count < kMaxBounceShotRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "bounce_shots") || !rule.passive[0]) {
            continue;
        }
        BounceShotRule& r = g_bounce_shot_rules[g_bounce_shot_rule_count++];
        r = {};
        CopyRuleText(r.status, kIdBufSize, rule.passive);
        r.range = RuleArgInt(rule.args, "range", 2);
    }
}

int BounceShotRange(const void* ability) {
    void* caster = g_bounce_shot_rule_count > 0 ? SpiralCaster(ability) : nullptr;
    int range = 0;
    for (int i = 0; caster && i < g_bounce_shot_rule_count; ++i) {
        const BounceShotRule& r = g_bounce_shot_rules[i];
        if (r.range > range && MarkStacks(caster, r.status) > 0) {
            range = r.range;
        }
    }
    return range;
}

SplitFlight* FindSplitFlight(const void* projectile) {
    for (SplitFlight& f : g_split_flights) {
        if (f.projectile && f.projectile == projectile) {
            return &f;
        }
    }
    return nullptr;
}

SplitFlight* NewSplitFlight(void* projectile) {
    const ULONGLONG now = GetTickCount64();
    for (SplitFlight& f : g_split_flights) {
        if (!f.projectile || now - f.seen > 4000) {
            f = {};
            f.projectile = projectile;
            f.seen = now;
            return &f;
        }
    }
    return nullptr;
}

void* SplitNearestUnit(void* caster, void* skip, const BoardPosition& from, int range, bool enemies) {
    constexpr int kMaxUnits = 64;
    void* units[kMaxUnits] = {};
    const int n = CollectBoardUnits(caster, units, kMaxUnits);
    void* best = nullptr;
    int best_d2 = 1 << 30;
    for (int i = 0; i < n; ++i) {
        void* u = units[i];
        BoardPosition at = {};
        void* tactics = u ? FindCharacterTacticsObject(u) : nullptr;
        if (!u || u == caster || u == skip || !tactics || !ReadTacticsPosition(tactics, &at) ||
            !SpiralUnitIsAlive(u)) {
            continue;
        }
        if (enemies && (!g_vanilla_character_is_enemy || !g_vanilla_character_is_enemy(caster, u, 0) ||
                        (IsReadableAddress(static_cast<char*>(u) + kCharacterBounceExcludedOffset, 1) &&
                         static_cast<char*>(u)[kCharacterBounceExcludedOffset] != 0))) {
            continue;
        }
        const int dx = at.x - from.x;
        const int dy = at.y - from.y;
        const int d2 = REAT::Attacks::CloserJump(dx, dy, range, best_d2);
        if (d2 > 0) {
            best_d2 = d2;
            best = u;
        }
    }
    return best;
}

bool SplitBeforeProjectileUpdate(void* projectile) {
    if (!projectile ||
        !IsReadableAddress(static_cast<char*>(projectile) + kProjectileAbilityOffset, sizeof(void*))) {
        return false;
    }
    void* ability = *reinterpret_cast<void**>(static_cast<char*>(projectile) + kProjectileAbilityOffset);
    SplitFlight* f = FindSplitFlight(projectile);
    if (!f) {
        if (!ability) {
            return false;
        }
        int range = 0;
        bool bounce = false;
        if (AbilityKeywords(ability)->split_shot > 0) {
            range = AbilityKeywords(ability)->split_shot_range;
        } else {
            range = BounceShotRange(ability);
            bounce = true;
            if (range <= 0) {
                return false;
            }
        }
        f = NewSplitFlight(projectile);
        if (!f) {
            return false;
        }
        f->ability = ability;
        f->range = range;
        f->bounce = bounce;
    }
    f->seen = GetTickCount64();
    g_split_hit_percent = f->percent;
    return true;
}

void SplitAfterProjectileUpdate(void* projectile) {
    g_split_hit_percent = 0;
    SplitFlight* f = FindSplitFlight(projectile);
    if (!f) {
        return;
    }
    const char* p = static_cast<const char*>(projectile);
    const bool done = IsReadableAddress(p + kProjDoneOffset, sizeof(int)) &&
                      *reinterpret_cast<const int*>(p + kProjDoneOffset) != 0;
    if (!done) {
        return;
    }
    if (f->percent == 0 && !f->split) {
        f->split = true;
        const AbilityKeywordInfo* keywords = AbilityKeywords(f->ability);
        void* caster = SpiralCaster(f->ability);
        BoardPosition landed = {};
        ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(p + kProjDestTileOffset), &landed);
        void* hit = caster ? FindCharacterAtPosition(caster, landed) : nullptr;
        void* next = hit ? SplitNearestUnit(caster, hit, landed, f->range, f->bounce) : nullptr;
        BoardPosition to = {};
        void* tactics = next ? FindCharacterTacticsObject(next) : nullptr;
        if (!next || !tactics || !ReadTacticsPosition(tactics, &to)) {
            LogOnce(&g_logged_split_none, kSplitOwner, "split_shot: a shot landed with no unit to jump to");
        } else {
            void* jump = g_projectile_bounce ? g_projectile_bounce(projectile, PackBoardPosition(to)) : nullptr;
            SplitFlight* j = jump ? NewSplitFlight(jump) : nullptr;
            if (j) {
                j->ability = f->ability;
                j->percent = f->bounce ? 100 : keywords->split_shot;
                j->split = true;
                j->bounce = f->bounce;
                static_cast<char*>(jump)[kProjOutboundOffset] = 0;
                static_cast<char*>(jump)[kProjPiercingOffset] = 0;
                TwinNewAttackId(jump);
                if (f->bounce) {
                    LogOnce(&g_logged_bounce_shot, kSplitOwner, "bounce_shots: a shot landed and bounced on");
                } else {
                    LogOnce(&g_logged_split_jump, kSplitOwner, "split_shot: a shot landed, part of it jumped on");
                }
            } else {
                LogOnce(&g_logged_split_fail, kSplitOwner, "split_shot: the jump could not be made");
            }
        }
        f = FindSplitFlight(projectile);
    }
    if (f) {
        f->projectile = nullptr;
    }
}

bool SplitHitDamage(void* character, int amount, int* out) {
    if (g_split_hit_percent <= 0 || !character || amount <= 0) {
        return false;
    }
    *out = REAT::Attacks::ScaleHit(amount, g_split_hit_percent);
    LogOnce(&g_logged_split_scaled, kSplitOwner, "split_shot: the jump's hit was scaled");
    return true;
}
