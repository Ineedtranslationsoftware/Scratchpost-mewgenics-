constexpr const char* kNativeAuraFallbackComponentId = "AuraBase";
void PostCreatorNoteUnit(void* character);
AttachPassiveFn g_original_attach_passive = nullptr;
AttachPassiveSimpleFn g_original_attach_passive_simple = nullptr;
volatile LONG g_logged_lucky_charm_component = 0;

struct PassiveCacheBump {
    PassiveCacheBump() { InterlockedIncrement(&g_passive_cache_generation); }
    ~PassiveCacheBump() { InterlockedIncrement(&g_passive_cache_generation); }
};

void* __fastcall TimedOriginalAttachPassive(void* passive_name, void* character, void* arg3, bool arg4) {
    ProfileScope profile_scope(kProfAttachPassiveGame);
    return g_original_attach_passive(passive_name, character, arg3, arg4);
}

void* __fastcall Hook_AttachPassive(void* passive_name, void* character,
                                     void* arg3, bool arg4) {
    ProfileScope profile_scope(kProfAttachPassive);
    PassiveCacheBump passive_cache_bump;
    AttachPassiveFn original = g_original_attach_passive ? &TimedOriginalAttachPassive : nullptr;
    if (!original) {
        return nullptr;
    }
    RestoreShieldUnitHealth(character, "passive attach");
    char passive_id[kIdBufSize];
    passive_id[0] = 0;
    const bool readable_id =
        StdStringReadValue(passive_name, passive_id, sizeof(passive_id));
    void* passive = nullptr;
    if (readable_id && AttachGonPart(passive_name, arg3, 1, [&](GameString* carrier) {
            return original(carrier, character, arg3, arg4);
        }, &passive)) {
        return passive;
    }
    if (readable_id && TextEquals(passive_id, kNativeAuraComponentId)) {
        GameString fallback_name;
        if (InitGameString(&fallback_name, kNativeAuraFallbackComponentId)) {
            passive = original(&fallback_name, character, arg3, arg4);
        } else {
            passive = original(passive_name, character, arg3, arg4);
        }
    } else {
        passive = original(passive_name, character, arg3, arg4);
    }
    if (readable_id) {
        ObserveTaintedTwoAttachment("object,bool overload", passive_name,
                                    character, 1, passive_id);
        RegisterNativeAuraHolder(character, passive_id);
        if (TextEquals(passive_id, "StartOffMap") || TextEquals(passive_id, "FormChanger")) {
            PostCreatorNoteUnit(character);
        }
        if (TextEquals(passive_id, kNativeAuraComponentId)) {
            RememberLuckyCharmAuraBinding(passive, nullptr);
            LogOnce(&g_logged_lucky_charm_component, kSculptureOwner,
                    "created LuckyCharmAura through vanilla AuraBase");
        }
    } else {
        Log(kSevenOwner, "passive attach had an unreadable GameString");
    }
    if (kEnableTaintedTwoAttachmentProbe) {
        ProbeTaintedTwoAfterAttachment(character);
    }
    return passive;
}

void* __fastcall Hook_AttachPassiveSimple(void* passive_name, void* character,
                                          int level) {
    PassiveCacheBump passive_cache_bump;
    AttachPassiveSimpleFn original = g_original_attach_passive_simple;
    if (!original) {
        return nullptr;
    }
    RestoreShieldUnitHealth(character, "passive attach");
    char passive_id[kIdBufSize];
    passive_id[0] = 0;
    const bool readable_id =
        StdStringReadValue(passive_name, passive_id, sizeof(passive_id));
    void* passive = nullptr;
    if (readable_id && AttachGonPart(passive_name, nullptr, level, [&](GameString* carrier) {
            return original(carrier, character, level);
        }, &passive)) {
        return passive;
    }
    if (readable_id && TextEquals(passive_id, kNativeAuraComponentId)) {
        GameString fallback_name;
        if (InitGameString(&fallback_name, kNativeAuraFallbackComponentId)) {
            passive = original(&fallback_name, character, level);
        } else {
            passive = original(passive_name, character, level);
        }
    } else {
        passive = original(passive_name, character, level);
    }
    if (readable_id) {
        ObserveTaintedTwoAttachment("int-level overload", passive_name,
                                    character, level, passive_id);
        RegisterNativeAuraHolder(character, passive_id);
        if (TextEquals(passive_id, "StartOffMap") || TextEquals(passive_id, "FormChanger")) {
            PostCreatorNoteUnit(character);
        }
        if (TextEquals(passive_id, kNativeAuraComponentId)) {
            RememberLuckyCharmAuraBinding(passive, nullptr);
            LogOnce(&g_logged_lucky_charm_component, kSculptureOwner,
                    "created LuckyCharmAura through vanilla AuraBase");
        }
    } else {
        Log(kSevenOwner, "passive attach had an unreadable GameString");
    }
    if (kEnableTaintedTwoAttachmentProbe) {
        ProbeTaintedTwoAfterAttachment(character);
    }
    return passive;
}
