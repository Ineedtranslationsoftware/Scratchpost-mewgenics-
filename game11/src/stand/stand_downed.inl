bool StandDownedCanCommand(void* owner) {
    return owner && StandPowerSum(owner, "downed_basic_attack") > 0;
}

bool StandDownedBlocked(void* ability, void* caster) {
    return caster && AbilityKeywords(ability)->stand_order && UnitIsDead(caster) &&
           !StandDownedCanCommand(caster);
}
