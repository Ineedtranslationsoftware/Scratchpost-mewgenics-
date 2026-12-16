namespace REAT {
inline bool PassiveFlag(const void* definition, int level, const char* field) {
    const void* tier = GonFieldNode(definition, level >= 2 ? "2" : "1");
    if (GonNodeType(tier) == 3 && GonNodeType(GonFieldNode(tier, field)) != 0) {
        return ReadGonBool(tier, field, false);
    }
    return ReadGonBool(definition, field, false);
}

inline bool PassiveNumericValue(const void* definition, int level, const char* field, int* output) {
    if (!definition || !field || !output) return false;
    const void* tier = GonFieldNode(definition, level >= 2 ? "2" : "1");
    if (GonNodeType(tier) == 3 && GonNodeType(GonFieldNode(tier, field)) != 0) {
        return ReadGonSignedInt(tier, field, 0, 100, output);
    }
    if (!GonHasField(definition, field)) return false;
    return ReadGonSignedInt(definition, field, 0, 100, output);
}

struct PassivePercents {
    struct Entry { char id[kIdBufSize]; int level; int value; };
    Entry entries[kInheritedSlots]{};
    int count=0;
    int minimum=100;
    bool has(const char* id) const {
        for(int i=0;i<count;++i)
            if(entries[i].value>=0 && TextEquals(entries[i].id,id)) return true;
        return false;
    }
    void collect(void* character, const char* field) {
        const auto* cat=static_cast<const char*>(ShieldUnitCatData(character));
        if(!cat || !IsReadableAddress(cat,kPassiveArrayOffset+kInheritedSlots*kPassiveArrayStride))return;
        for(int i=0;i<kInheritedSlots;++i){
            const auto* p=cat+kPassiveArrayOffset+i*kPassiveArrayStride;
            char id[kIdBufSize]{};
            if(!StdStringReadValue(p,id,sizeof(id)) || !id[0])continue;
            int j=0;
            while(j<count && !TextEquals(entries[j].id,id))++j;
            auto& entry=entries[j];
            if(j==count){lstrcpynA(entry.id,id,sizeof(entry.id)); ++count;}
            const int tier=*reinterpret_cast<const int*>(p+0x20)>=2?2:1;
            if(tier>entry.level) entry.level=tier;
        }
        for(int i=0;i<count;++i){
            auto& entry=entries[i];
            int value=-1;
            entry.value=-1;
            if(PassiveNumericValue(StandPassiveDefinition(entry.id),entry.level,field,&value)){
                entry.value=value;
                if(value<minimum) minimum=value;
            }
        }
    }
};

bool HasPassiveRule(void* character, const char* field, int* level_out) {
    if (!field || (!TextEquals(field, "drag_around") && !TextEquals(field, "intimidate") &&
                   !TextEquals(field, "weeping_angel"))) {
        return false;
    }
    const auto* cat = static_cast<const char*>(ShieldUnitCatData(character));
    if (!cat || !IsReadableAddress(cat, kPassiveArrayOffset + kInheritedSlots * kPassiveArrayStride)) {
        return false;
    }
    int best = 0;
    for (int i = 0; i < kInheritedSlots; ++i) {
        const auto* entry = cat + kPassiveArrayOffset + i * kPassiveArrayStride;
        char id[kIdBufSize] = {};
        if (!StdStringReadValue(entry, id, sizeof(id)) || !id[0]) continue;
        const int level = *reinterpret_cast<const int*>(entry + 0x20) >= 2 ? 2 : 1;
        if (level <= best) continue;
        const void* definition = StandPassiveDefinition(id);
        if (definition && PassiveFlag(definition, level, field)) {
            best = level;
            if (best == 2) break;
        }
    }
    if (best && level_out) *level_out = best;
    return best != 0;
}
}
