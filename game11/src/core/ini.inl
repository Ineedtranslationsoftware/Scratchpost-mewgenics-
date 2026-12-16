int ReadSettingInt2(const char* path, const char* sec1, const char* key,
                    const char* sec2, int fallback) {
    char buf[32] = {};
    GetPrivateProfileStringA(sec1, key, "", buf, sizeof(buf), path);
    if (buf[0]) {
        return std::atoi(buf);
    }
    if (sec2 && sec2[0]) {
        GetPrivateProfileStringA(sec2, key, "", buf, sizeof(buf), path);
        if (buf[0]) {
            return std::atoi(buf);
        }
    }
    return fallback;
}
