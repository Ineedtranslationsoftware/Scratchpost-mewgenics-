#pragma once
struct FormulaField {
    unsigned offset;
    int low;
    int high;
    const void* node;
};
constexpr int kFormulaFieldsMax = 16;
struct FormulaSet {
    int count;
    FormulaField field[kFormulaFieldsMax];
};
struct FormulaRecorder {
    char* base;
    SIZE_T size;
    FormulaSet* set;
};
FormulaRecorder* g_formula_recorder = nullptr;
bool ReadGonSignedInt(const void* gon, const char* name, int minimum, int maximum, int* output);

void NoteNumberRead(const void* gon, const char* name, int low, int high, int* output, bool ok) {
    FormulaRecorder* recorder = g_formula_recorder;
    if (!recorder || !output || !gon || !name) return;
    char* at = reinterpret_cast<char*>(output);
    if (at < recorder->base || at + sizeof(int) > recorder->base + recorder->size) return;
    const unsigned offset = static_cast<unsigned>(at - recorder->base);
    FormulaSet& set = *recorder->set;
    int i = 0;
    while (i < set.count && set.field[i].offset != offset) ++i;
    if (ok) {
        if (i < set.count) set.field[i] = set.field[--set.count];
        return;
    }
    const void* node = GonFieldNode(gon, name);
    const int type = GonNodeType(node);
    if (!type || type == 3 || type == 4) return;
    if (i == set.count) {
        if (set.count >= kFormulaFieldsMax) return;
        ++set.count;
    }
    set.field[i] = {offset, low, high, node};
}

struct FormulaScope {
    FormulaRecorder recorder;
    FormulaRecorder* previous;
    FormulaScope(void* base, SIZE_T size, FormulaSet* set)
        : recorder{static_cast<char*>(base), size, set}, previous(g_formula_recorder) {
        set->count = 0;
        g_formula_recorder = &recorder;
    }
    ~FormulaScope() { g_formula_recorder = previous; }
    FormulaScope(const FormulaScope&) = delete;
    FormulaScope& operator=(const FormulaScope&) = delete;
};

int EvaluateAbilityFormula(const void* ability, const void* node, int fallback, bool* ok);

inline void ApplyFormulas(const void* ability, const FormulaSet& set, void* record) {
    for (int i = 0; i < set.count; ++i) {
        const FormulaField& field = set.field[i];
        int* value = reinterpret_cast<int*>(static_cast<char*>(record) + field.offset);
        bool ok = false;
        const int result = EvaluateAbilityFormula(ability, field.node, *value, &ok);
        if (ok && result >= field.low && result <= field.high) *value = result;
    }
}

inline bool ReadNumberField(const void* ability, const void* gon, const char* name, int low, int high,
                            int* out) {
    if (ReadGonSignedInt(gon, name, low, high, out)) return true;
    const void* node = gon ? GonFieldNode(gon, name) : nullptr;
    const int type = GonNodeType(node);
    if (!out || !type || type == 3 || type == 4) return false;
    bool ok = false;
    const int value = EvaluateAbilityFormula(ability, node, *out, &ok);
    if (!ok || value < low || value > high) return false;
    *out = value;
    return true;
}

inline bool NumberFieldIsFormula(const void* gon, const char* name) {
    const int type = GonNodeType(gon ? GonFieldNode(gon, name) : nullptr);
    int plain = 0;
    return type && type != 3 && type != 4 && !ReadGonSignedInt(gon, name, -999999, 999999, &plain);
}
