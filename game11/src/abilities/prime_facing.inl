volatile LONG g_prime_facing_logs = 0;

void SetupPrimeFacing(std::uintptr_t game_base) {
    if (!g_character_face &&
        PrologueMatches(game_base, kCharacterFaceRva, kExpectedCharacterFacePrologue,
                        sizeof(kExpectedCharacterFacePrologue))) {
        g_character_face = reinterpret_cast<CharacterFaceFn>(game_base + kCharacterFaceRva);
    }
}

BoardPosition PrimeFacingDirection(int code) {
    switch (code) {
        case 1: return BoardPosition{1, 0};
        case 2: return BoardPosition{-1, 0};
        case 3: return BoardPosition{0, 1};
        case 4: return BoardPosition{0, -1};
        default: return BoardPosition{0, 0};
    }
}

void PrimeFacingApply(void* character) {
    void* primed = nullptr;
    if (!character || !ReadAt(character, kCharacterPrimedAbilityOffset, &primed) || !primed ||
        !IsReadableAddress(primed, 0x30)) {
        return;
    }
    const int code = AbilityKeywords(primed)->prime_facing;
    if (code == 0) {
        return;
    }
    const BoardPosition facing = PrimeFacingDirection(code);
    const std::uint64_t packed = PackBoardPosition(facing);
    char* lock = static_cast<char*>(character) + kCharacterLockOrientationOffset;
    if (!IsWritableAddress(lock, sizeof(std::uint64_t))) {
        return;
    }
    *reinterpret_cast<std::uint64_t*>(lock) = packed;
    if (g_character_face) {
        g_character_face(character, packed, 0, 0);
    }
    if (g_log && InterlockedIncrement(&g_prime_facing_logs) <= 40) {
        char text[96];
        wsprintfA(text, "prime_facing: primed ability turns its caster to %d,%d", facing.x, facing.y);
        Log(kOwner, text);
    }
}
