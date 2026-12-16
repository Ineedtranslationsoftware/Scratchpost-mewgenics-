struct CardDamageVars {
    double str = 5, dex = 5, con = 5, intelligence = 5, spd = 5, cha = 5, lck = 5;
    double health = 0, shield = 0, x = NAN;
    int damage_up = 0;
};
struct CardDamageExpr { const char* p; const CardDamageVars* vars; bool ok; int depth; };

void CardDamageSpace(CardDamageExpr& e) { while (*e.p == ' ' || *e.p == '\t') ++e.p; }

double CardDamageSum(CardDamageExpr& e);

double CardDamageAtom(CardDamageExpr& e) {
    CardDamageSpace(e);
    if (++e.depth > 32) { e.ok = false; --e.depth; return 0; }
    double value = 0;
    if (*e.p == '+' || *e.p == '-') {
        const bool neg = *e.p++ == '-'; value = CardDamageAtom(e); if (neg) value = -value;
    } else if (*e.p == '(') {
        ++e.p; value = CardDamageSum(e); CardDamageSpace(e);
        if (*e.p == ')') ++e.p; else e.ok = false;
    } else if ((*e.p >= '0' && *e.p <= '9') || *e.p == '.') {
        char* end = nullptr; value = std::strtod(e.p,&end);
        if (end == e.p) e.ok = false; else e.p = end;
    } else {
        char name[64]; int n = 0;
        while ((*e.p >= 'a' && *e.p <= 'z') || (*e.p >= 'A' && *e.p <= 'Z') || *e.p == '_') {
            if (n < 63) name[n++] = *e.p; else e.ok = false;
            ++e.p;
        }
        name[n] = 0; CardDamageSpace(e);
        if (*e.p == '(') {
            ++e.p; const double a = CardDamageSum(e); CardDamageSpace(e);
            double b = 0, c = 0; int count = 1;
            if (*e.p == ',') { ++e.p; b = CardDamageSum(e); count = 2; CardDamageSpace(e); }
            if (*e.p == ',') { ++e.p; c = CardDamageSum(e); count = 3; CardDamageSpace(e); }
            if (*e.p == ')') ++e.p; else e.ok = false;
            if (TextEquals(name,"max") && count == 2) value = a > b ? a : b;
            else if (TextEquals(name,"min") && count == 2) value = a < b ? a : b;
            else if (TextEquals(name,"clamp") && count == 3) value = a < b ? b : a > c ? c : a;
            else if (TextEquals(name,"floor") && count == 1) value = std::floor(a);
            else if (TextEquals(name,"ceil") && count == 1) value = std::ceil(a);
            else if (TextEquals(name,"abs") && count == 1) value = std::fabs(a);
            else e.ok = false;
        } else {
            const CardDamageVars& v = *e.vars;
            if (TextEquals(name,"str")) value = v.str;
            else if (TextEquals(name,"dex")) value = v.dex;
            else if (TextEquals(name,"con")) value = v.con;
            else if (TextEquals(name,"int")) value = v.intelligence;
            else if (TextEquals(name,"spd")) value = v.spd;
            else if (TextEquals(name,"cha")) value = v.cha;
            else if (TextEquals(name,"lck")) value = v.lck;
            else if (TextEquals(name,"X")) value = v.x;
            else if (TextEquals(name,"bonus_melee_damage")) value = v.str-5;
            else if (TextEquals(name,"bonus_ranged_damage")) value = v.dex-5;
            else if (TextEquals(name,"bonus_melee_ability_damage")) value = std::trunc((v.str-5)*.5);
            else if (TextEquals(name,"bonus_ranged_ability_damage")) value = std::trunc((v.dex-5)*.5);
            else if (TextEquals(name,"bonus_basic_spell_damage")) value = 0;
            else e.ok = false;
            if (!std::isfinite(value)) e.ok = false;
        }
    }
    --e.depth;
    return value;
}
double CardDamageProduct(CardDamageExpr& e) {
    double value = CardDamageAtom(e);
    for (;;) {
        CardDamageSpace(e); const char op = *e.p;
        if (op != '*' && op != '/' && op != '%') return value;
        ++e.p; const double right = CardDamageAtom(e);
        if (op == '*') value *= right;
        else if (right == 0) { e.ok = false; return 0; }
        else value = op == '/' ? value/right : std::fmod(value,right);
    }
}
double CardDamageSum(CardDamageExpr& e) {
    double value = CardDamageProduct(e);
    for (;;) {
        CardDamageSpace(e); const char op = *e.p;
        if (op != '+' && op != '-') return value;
        ++e.p; const double right = CardDamageProduct(e);
        value = op == '+' ? value+right : value-right;
    }
}
bool EvaluateCardDamage(const char* text, const CardDamageVars& vars, int* result) {
    char unquoted[192];
    while (*text == ' ') ++text;
    const SIZE_T length = lstrlenA(text);
    if (length >= 2 && length < sizeof(unquoted) && text[0] == '"' && text[length-1] == '"') {
        MemoryCopyBytes(unquoted,text+1,length-2); unquoted[length-2] = 0; text = unquoted;
    }
    CardDamageExpr e = {text,&vars,true,0};
    const double value = CardDamageSum(e); CardDamageSpace(e);
    if (!e.ok || *e.p || !std::isfinite(value) || value > 9999 || value < -9999) return false;
    const int base = static_cast<int>(value);
    const int damage = base > 0 ? base+vars.damage_up : 0;
    *result = damage > 0 ? damage : 0;
    return true;
}

CardDamageVars CreatureDamageVars(const void* unit) {
    CardDamageVars vars;
    const void* stats = GonFieldNode(unit,"stats");
    const struct { const char* key; double* out; } fields[] = {
        {"strength",&vars.str},{"dexterity",&vars.dex},{"constitution",&vars.con},
        {"intelligence",&vars.intelligence},{"speed",&vars.spd},{"charisma",&vars.cha},{"luck",&vars.lck}
    };
    for (const auto& field : fields) {
        if (GonNodeType(stats) != 3) break;
        int value = 5;
        if (ReadGonSignedInt(stats,field.key,-999,999,&value)) *field.out = value;
        else if (GonNodeType(GonFieldNode(stats,field.key)) != 0) *field.out = NAN;
    }
    const void* properties = GonFieldNode(unit,"properties");
    vars.health = CardGonInt(properties,"health",0,9999,0);
    vars.shield = CardGonInt(properties,"shield",0,9999,0);
    const void* passives = GonFieldNode(unit,"passives");
    if (GonNodeType(passives) != 3) return vars;
    const int all_stats = CardGonInt(passives,"AllStatsUp",-99,99,0);
    vars.str += all_stats + CardGonInt(passives,"StrengthUp",-99,99,0);
    vars.dex += all_stats; vars.con += all_stats; vars.intelligence += all_stats;
    vars.spd += all_stats; vars.cha += all_stats; vars.lck += all_stats;
    vars.damage_up = CardGonInt(passives,"DamageUp",-99,99,0);
    return vars;
}

int AbilityBaseDamage(const char* id, CardDamageVars vars, int* maximum) {
    *maximum = 0;
    if (!id[0] || TextEquals(id,"None")) return 0;
    const void* gon = AbilityDefinitionGon(id);
    if (GonNodeType(gon) != 3) { *maximum = -1; return -1; }
    const void* instance = GonFieldNode(gon,"damage_instance");
    if (GonNodeType(instance) != 3) return 0;
    const void* target = GonFieldNode(gon,"target");
    char binding[48] = {};
    if (ReadGonFieldString(target,"X_is",binding,sizeof(binding))) {
        if (TextEquals(binding,"current_health") || TextEquals(binding,"max_health")) vars.x = vars.health;
        else if (TextEquals(binding,"current_shield")) vars.x = vars.shield;
    }
    char formula[160] = {};
    int minimum = 0;
    const void* damage = GetGonFieldValue(instance,"damage");
    if (GonNodeType(damage) == 4 && g_gon_begin && g_gon_end) {
        const std::uintptr_t first = reinterpret_cast<std::uintptr_t>(g_gon_begin(damage));
        const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(damage));
        if (!first || end-first != kGonValueStride*2) { *maximum=-1; return -1; }
        int values[2] = {};
        for (int i = 0; i < 2; ++i) {
            GameString text;
            if (!ReadGonValueString(reinterpret_cast<const void*>(first+i*kGonValueStride),&text)) { *maximum=-1; return -1; }
            const bool read = StdStringReadValue(&text,formula,sizeof(formula));
            if (g_game_string_destroy) g_game_string_destroy(&text);
            if (!read || !EvaluateCardDamage(formula,vars,&values[i])) { *maximum=-1; return -1; }
        }
        minimum = values[0] < values[1] ? values[0] : values[1];
        *maximum = values[0] > values[1] ? values[0] : values[1];
    } else if (ReadGonFieldString(instance,"damage",formula,sizeof(formula))) {
        if (!EvaluateCardDamage(formula,vars,&minimum)) { *maximum=-1; return -1; }
        *maximum = minimum;
    }
    return minimum;
}
