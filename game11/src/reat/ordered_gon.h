#pragma once
namespace REAT { namespace Gon {
enum class State { Missing, Empty, Invalid, Ready };

struct Child {
    const char* node;
    SIZE_T ordinal;
    int Type() const { return GonNodeType(node); }
    bool Key(char* out, SIZE_T capacity) const {
        return StdStringReadValue(node + 0x88, out, capacity);
    }
};

struct Children {
    State state;
    const char* first;
    SIZE_T count;
    struct Cursor {
        const char* first;
        SIZE_T index;
        bool operator!=(const Cursor& other) const { return index != other.index; }
        Cursor& operator++() { ++index; return *this; }
        Child operator*() const { return {first + index * kGonValueStride, index}; }
    };
    Cursor begin() const { return {first, 0}; }
    Cursor end() const { return {first, count}; }
};

inline Children CheckedRange(const void* first, const void* last, SIZE_T limit) {
    const auto a = reinterpret_cast<std::uintptr_t>(first);
    const auto b = reinterpret_cast<std::uintptr_t>(last);
    if (a == b) return {State::Empty, nullptr, 0};
    if (!a || b < a || (b-a) % kGonValueStride != 0 ||
        (b-a) / kGonValueStride > limit || !IsReadableAddress(first, b-a)) {
        return {State::Invalid, nullptr, 0};
    }
    return {State::Ready, static_cast<const char*>(first), (b-a) / kGonValueStride};
}

inline Children ReadChildren(const void* parent, SIZE_T limit) {
    if (!parent || !g_gon_begin || !g_gon_end) return {State::Missing, nullptr, 0};
    const int type = GonNodeType(parent);
    if (!type) return {State::Missing, nullptr, 0};
    if (type != 3 && type != 4) return {State::Invalid, nullptr, 0};
    const void* first = g_gon_begin(parent);
    const void* last = g_gon_end(parent);
    return CheckedRange(first, last, limit);
}

inline bool FixedStacks(const Child& effect, int* amount) {
    const int type = effect.Type();
    if (!amount || !type || type == 4) return false;
    const void* value = effect.node;
    if (type == 3) {
        const Children fields = ReadChildren(value, 1);
        if (fields.state != State::Ready) return false;
        const Child field = *fields.begin();
        char key[16];
        const int kind = field.Type();
        if (!kind || kind == 3 || kind == 4 ||
            !field.Key(key, sizeof(key)) || !TextEquals(key, "stacks")) return false;
        value = field.node;
    }
    GameString text;
    if (!ReadGonValueString(value, &text)) return false;
    char buffer[32];
    const bool ok = StdStringReadValue(&text, buffer, sizeof(buffer));
    if (g_game_string_destroy) g_game_string_destroy(&text);
    const char* cursor = buffer;
    int parsed = 0;
    if (!ok || !ParseSignedInteger(&cursor, &parsed) || !parsed ||
        (type == 3 && *cursor)) return false;
    *amount = parsed;
    return true;
}
}}
