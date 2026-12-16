constexpr int kTrackedInjuryCount = 16;
constexpr int kStatueGeneInjuryId = 15;
constexpr int kMaxReasonableInjuryStacks = 999;
CatDataBreedFn g_original_breed = nullptr;
volatile LONG g_hook_ready = 0;
volatile LONG g_logged_inheritance = 0;
volatile LONG g_logged_layout_skip = 0;

int ClampInjuryCount(int value) {
    if (value < 0) {
        return 0;
    }
    if (value > kMaxReasonableInjuryStacks) {
        return kMaxReasonableInjuryStacks;
    }
    return value;
}

bool CountsLookSane(const int* counts) {
    if (!counts ||
        !IsReadableAddress(counts, sizeof(int) * kTrackedInjuryCount)) {
        return false;
    }
    for (int i = 0; i < kTrackedInjuryCount; ++i) {
        if (counts[i] < 0 || counts[i] > kMaxReasonableInjuryStacks) {
            return false;
        }
    }
    return true;
}

const int* ReadableInjuryCounts(const void* cat_data) {
    if (!cat_data) {
        return nullptr;
    }
    const auto* counts = reinterpret_cast<const int*>(
        static_cast<const char*>(cat_data) + kCatDataInjuryCountsOffset);
    return CountsLookSane(counts) ? counts : nullptr;
}

int* WritableInjuryCounts(void* cat_data) {
    if (!cat_data) {
        return nullptr;
    }
    auto* counts = reinterpret_cast<int*>(
        static_cast<char*>(cat_data) + kCatDataInjuryCountsOffset);
    if (!IsWritableAddress(counts, sizeof(int) * kTrackedInjuryCount) ||
        !CountsLookSane(counts)) {
        return nullptr;
    }
    return counts;
}

bool IsPufferCatData(const void* cat_data) {
    if (!cat_data) {
        return false;
    }
    const auto* class_string =
        static_cast<const char*>(cat_data) + kCatDataClassStringOffset;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "statue_class") &&
            StdStringEquals(class_string, g_gimmick_rules[i].passive)) {
            return true;
        }
    }
    return false;
}

bool ShouldUseParentForInheritance(const void* parent, const int** counts_out) {
    const int* counts = ReadableInjuryCounts(parent);
    if (!counts) {
        return false;
    }
    const bool should_use =
        IsPufferCatData(parent) || counts[kStatueGeneInjuryId] > 0;
    if (should_use && counts_out) {
        *counts_out = counts;
    }
    return should_use;
}

void InheritPufferInjuries(void* child, const void* parent_a,
                           const void* parent_b) {
    const int* a_counts = nullptr;
    const int* b_counts = nullptr;
    const bool use_a = ShouldUseParentForInheritance(parent_a, &a_counts);
    const bool use_b = ShouldUseParentForInheritance(parent_b, &b_counts);
    if (!use_a && !use_b) {
        return;
    }
    int* child_counts = WritableInjuryCounts(child);
    if (!child_counts) {
        LogOnce(&g_logged_layout_skip, kSculptureOwner,
                "skipped Puffer inheritance because CatData layout was not safe");
        return;
    }
    bool changed = false;
    for (int i = 0; i < kStatueGeneInjuryId; ++i) {
        int inherited = 0;
        if (a_counts) {
            inherited = MaxInt(inherited, ClampInjuryCount(a_counts[i]));
        }
        if (b_counts) {
            inherited = MaxInt(inherited, ClampInjuryCount(b_counts[i]));
        }
        if (inherited > child_counts[i]) {
            child_counts[i] = inherited;
            changed = true;
        }
    }
    if (child_counts[kStatueGeneInjuryId] < 1) {
        child_counts[kStatueGeneInjuryId] = 1;
        changed = true;
    }
    if (changed) {
        LogOnce(&g_logged_inheritance, kSculptureOwner,
                "inherited Statue gene and injury counts into kitten");
    }
}

void QueueCatTalkBirth(void* child, void* parent_a, void* parent_b);
void CatBondsBirth(void* child, void* parent_a, void* parent_b);

bool MoundBirthCandidateActive();
void __fastcall Hook_CatDataBreed(void* child, void* parent_a, void* parent_b,
                                  double inbreeding,
                                  const void* furniture_effects) {
    CatDataBreedFn original = g_original_breed;
    if (original) {
        original(child, parent_a, parent_b, inbreeding, furniture_effects);
    }

    if (InterlockedCompareExchange(&g_hook_ready, 1, 1) == 1) {
        InheritPufferInjuries(child, parent_a, parent_b);
    }
    if (original && !MoundBirthCandidateActive()) {
        QueueCatTalkBirth(child, parent_a, parent_b);
        CatBondsBirth(child, parent_a, parent_b);
    }
}
