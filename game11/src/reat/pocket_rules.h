#pragma once
namespace REAT { namespace Pocket {
inline bool PocketNameHasWord(const char* name, const char* word) {
    for (const char* at = name; *at; ++at) {
        int k = 0;
        while (word[k] && at[k] == word[k]) {
            ++k;
        }
        if (!word[k]) {
            return true;
        }
    }
    return false;
}
inline int PowerForName(const char* words, const char* name) {
    while (*words) {
        char word[32];
        int n = 0;
        while (*words && *words != '=' && *words != ',' && n < 31) {
            word[n++] = *words++;
        }
        word[n] = 0;
        int value = 1;
        if (*words == '=') {
            ++words;
            value = 0;
            while (*words >= '0' && *words <= '9') {
                value = value * 10 + (*words++ - '0');
            }
        }
        while (*words && *words != ',') {
            ++words;
        }
        while (*words == ',') {
            ++words;
        }
        if (n > 0 && PocketNameHasWord(name, word)) {
            return value < 1 ? 1 : (value > 9 ? 9 : value);
        }
    }
    return 1;
}
inline void Consider(const char* words, const char* name, int a, int& best, int& best_length) {
    while (*words) {
        char word[32];
        int n = 0;
        while (*words && *words != ',' && *words != '|' && n < 31) {
            word[n++] = *words++;
        }
        word[n] = 0;
        while (*words == ',' || *words == '|') {
            ++words;
        }
        if (n > best_length && PocketNameHasWord(name, word)) {
            best = a + 1;
            best_length = n;
        }
    }
}
constexpr int MoveDamage(int damage) {
    return damage < 1 ? 1 : damage > 999 ? 999 : damage;
}
}}
