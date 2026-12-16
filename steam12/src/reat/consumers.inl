void ScratchpostFinishPack(int start) {
    int next = start;
    for (int i=start; i<g_gimmick_rule_count; ++i) {
        const GimmickRule& entry = g_gimmick_rules[i];
        bool repeat = false;
        for (int j=0; j<start; ++j) {
            const GimmickRule& prev = g_gimmick_rules[j];
            if (TextEquals(prev.type,entry.type) && TextEquals(prev.passive,entry.passive) &&
                TextEquals(prev.args,entry.args)) { repeat = true; break; }
        }
        if (repeat) continue;
        if (next != i) g_gimmick_rules[next] = entry;
        ++next;
    }
    g_gimmick_rule_count = next;
}

void ScratchpostReadConsumers() {
    for (int i = 0; i < g_scratchpost_count; ++i) {
        g_scratchpost_packs[i].part_rules = 0;
        g_scratchpost_packs[i].mech_rules = 0;
    }
    for (int pass=0;pass<2;++pass) {
        for (int i=0;i<g_scratchpost_count;++i) {
            auto& pack = g_scratchpost_packs[i];
            char folder[MAX_PATH];
            const char* child = !pass ? "data" : (pack.reabandoned ? "Dll\\Scratchpost" : "Scratchpost");
            if (!ScratchpostPath(folder,sizeof(folder),pack.root,child)) {
                Log(kOwner,"Consumer folder exceeds the loader path limit");
                continue;
            }
            if (!pass) Log(kOwner,pack.root);
            DWORD attr = GetFileAttributesA(folder);
            if (attr==INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY) ||
                (attr & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            const int before = g_gimmick_rule_count;
            if (!pass) LoadGonParts(folder);
            else if (!LoadMechanicsFolder(folder)) Log(kOwner,"Check Scratchpost definitions in the consumer folder");
            ScratchpostFinishPack(before);
            const int added = g_gimmick_rule_count - before;
            if (!pass) pack.part_rules += added;
            else pack.mech_rules += added;
        }
    }
    if (g_log) {
        for (int i = 0; i < g_scratchpost_count; ++i) {
            const char* base = std::strrchr(g_scratchpost_packs[i].root, '\\');
            const char* name = base ? base + 1 : g_scratchpost_packs[i].root;
            char msg[256];
            wsprintfA(msg, "Scratchpost: loaded %d passive-part rules and %d mechanic rules from %s",
                      g_scratchpost_packs[i].part_rules, g_scratchpost_packs[i].mech_rules, name);
            Log(kOwner, msg);
        }
    }
}
