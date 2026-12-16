#pragma once
namespace REAT {
inline const char* FieldName(const void* node, const char* name, const char* old_name) {
    return node && old_name && GonNodeType(GonFieldNode(node, name)) == 0 &&
                   GonNodeType(GonFieldNode(node, old_name)) != 0
               ? old_name
               : name;
}

inline const void* FieldHome(const void* definition, const char* block, const char* name,
                             const char* old_name = nullptr) {
    const void* nested = definition ? GonFieldNode(definition, block) : nullptr;
    if (GonNodeType(nested) != 3) return definition;
    const bool here = GonNodeType(GonFieldNode(nested, name)) != 0 ||
                      (old_name && GonNodeType(GonFieldNode(nested, old_name)) != 0);
    return here ? nested : definition;
}
}
