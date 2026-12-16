volatile LONG g_logged_launch_blast = 0;

bool LaunchBlastIsPrimed(void* ability) {
    if (!ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28);
    const void* target = gon ? GetGonFieldValue(gon, "target") : nullptr;
    return target && GonValueIsTrue(GetGonFieldValue(target, "delayed_trigger"));
}

void LaunchBlastNow(void* ability) {
    const AbilityKeywordInfo* keys = ability ? AbilityKeywords(ability) : nullptr;
    void* caster = ability ? AbilityCaster(ability) : nullptr;
    if (!keys || keys->launch_blast <= 0 || !caster || UnitIsDead(caster)) {
        return;
    }
    DispatchDirectStatus(caster, "ExplodeCharacter_NoDie", keys->launch_blast, caster, nullptr);
    LogOnce(&g_logged_launch_blast, kOwner, "launch_blast: the caster blew up in place before its ability");
}

void LaunchBlastOnTrigger(void* ability, void* caster) {
    (void)caster;
    const AbilityKeywordInfo* keys = ability ? AbilityKeywords(ability) : nullptr;
    if (!keys || keys->launch_blast <= 0 || LaunchBlastIsPrimed(ability)) {
        return;
    }
    LaunchBlastNow(ability);
}

void LaunchBlastOnDelayedFire(void* ability) {
    LaunchBlastNow(ability);
}
