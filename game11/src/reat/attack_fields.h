#pragma once
namespace REAT { namespace Attacks {
struct FieldSource {
    const void* node;
    const char* key;
};

inline bool FieldPresent(const void* node, const char* key) {
    return node && key && GonNodeType(GonFieldNode(node, key)) != 0;
}

inline FieldSource FindField(const void* definition, const char* block, const char* name,
                             const char* old_name, const char* older = nullptr) {
    if (!definition) return {nullptr, nullptr};
    const void* nested = block ? GonFieldNode(definition, block) : nullptr;
    const void* levels[2] = {GonNodeType(nested) == 3 ? nested : nullptr, definition};
    for (const void* level : levels) {
        if (FieldPresent(level, name)) return {level, name};
        if (FieldPresent(level, old_name)) return {level, old_name};
        if (FieldPresent(level, older)) return {level, older};
    }
    return {nullptr, nullptr};
}

inline bool HasField(const void* definition, const char* block, const char* name,
                     const char* old_name, const char* older = nullptr) {
    return FindField(definition, block, name, old_name, older).node != nullptr;
}

inline bool ReadFieldInt(const void* definition, const char* block, const char* name,
                         const char* old_name, int low, int high, int* out,
                         const char* older = nullptr) {
    const FieldSource at = FindField(definition, block, name, old_name, older);
    return at.node && ReadGonSignedInt(at.node, at.key, low, high, out);
}

inline bool ReadFieldBool(const void* definition, const char* block, const char* name,
                          const char* old_name, bool fallback, const char* older = nullptr) {
    const FieldSource at = FindField(definition, block, name, old_name, older);
    return at.node ? ReadGonBool(at.node, at.key, fallback) : fallback;
}

inline bool ReadFieldText(const void* definition, const char* block, const char* name,
                          const char* old_name, char* out, SIZE_T size,
                          const char* older = nullptr) {
    const FieldSource at = FindField(definition, block, name, old_name, older);
    return at.node && ReadGonFieldString(at.node, at.key, out, size);
}
}}
