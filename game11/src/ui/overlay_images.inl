struct OverlayImage {
    char path[96];
    unsigned int texture;
    int width, height;
    bool failed;
};
constexpr int kMaxOverlayImages = 512;
OverlayImage g_overlay_images[kMaxOverlayImages] = {};
int g_overlay_image_count = 0;
constexpr int kOverlayImageHashSize = 1024;
int g_overlay_image_hash[kOverlayImageHashSize] = {};
int g_overlay_hash_count = 0;

unsigned int OverlayImageHash(const char* path) {
    unsigned int hash = 2166136261u;
    for (; *path; ++path) hash = (hash ^ static_cast<unsigned char>(*path))*16777619u;
    return hash & (kOverlayImageHashSize-1);
}

int OverlayImageHashSlot(const char* path) {
    unsigned int slot = OverlayImageHash(path);
    for (int probe = 0; probe < kOverlayImageHashSize; ++probe) {
        const int entry = g_overlay_image_hash[slot];
        if (!entry || TextEquals(g_overlay_images[entry-1].path,path)) return static_cast<int>(slot);
        slot = (slot+1) & (kOverlayImageHashSize-1);
    }
    return -1;
}

unsigned char* DecodePngWith(IWICImagingFactory* factory, const char* path, int* width_out,
                             int* height_out) {
    wchar_t wide[MAX_PATH];
    *width_out = 0;
    *height_out = 0;
    if (!factory || !MultiByteToWideChar(CP_ACP, 0, path, -1, wide, MAX_PATH)) {
        return nullptr;
    }
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;
    unsigned char* pixels = nullptr;
    UINT w = 0;
    UINT h = 0;
    if (SUCCEEDED(factory->CreateDecoderFromFilename(wide, nullptr, GENERIC_READ,
                                                     WICDecodeMetadataCacheOnDemand,
                                                     &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) &&
        SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
        SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
                                        WICBitmapDitherTypeNone, nullptr, 0.0,
                                        WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(converter->GetSize(&w, &h)) && w > 0 && h > 0 && w <= 4096 && h <= 4096) {
        pixels = static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), 0, w * h * 4));
        if (pixels && FAILED(converter->CopyPixels(nullptr, w * 4, w * h * 4, pixels))) {
            HeapFree(GetProcessHeap(), 0, pixels);
            pixels = nullptr;
        }
    }
    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    *width_out = static_cast<int>(w);
    *height_out = static_cast<int>(h);
    return pixels;
}

unsigned char* DecodePng(const char* path, int* width_out, int* height_out) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* factory = nullptr;
    unsigned char* pixels = nullptr;
    *width_out = 0;
    *height_out = 0;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&factory)))) {
        pixels = DecodePngWith(factory, path, width_out, height_out);
        factory->Release();
    }
    if (init == S_OK || init == S_FALSE) {
        CoUninitialize();
    }
    return pixels;
}

struct PreloadedPng {
    char file[96];
    unsigned char* pixels;
    int width;
    int height;
    volatile LONG state;
};
constexpr int kMaxPreloadedPngs = 512;
PreloadedPng* g_preloaded_pngs = nullptr;
int g_preloaded_png_count = 0;
volatile LONG g_png_preload_started = 0;
volatile LONG g_logged_png_preload = 0;

DWORD WINAPI PngPreloadThread(void*) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* factory = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory)))) {
        factory = nullptr;
    }
    for (int i = 0; i < g_preloaded_png_count; ++i) {
        PreloadedPng& png = g_preloaded_pngs[i];
        char full[MAX_PATH];
        int width = 0;
        int height = 0;
        unsigned char* pixels = nullptr;
        if (factory && BuildConfigPath(full, sizeof(full), png.file)) {
            pixels = DecodePngWith(factory, full, &width, &height);
        }
        png.pixels = pixels;
        png.width = width;
        png.height = height;
        InterlockedExchange(&png.state, pixels ? 1 : 2);
    }
    if (factory) factory->Release();
    if (init == S_OK || init == S_FALSE) {
        CoUninitialize();
    }
    return 0;
}

void StartPngPreload() {
    if (InterlockedCompareExchange(&g_png_preload_started, 1, 0) != 0) {
        return;
    }
    char pattern[MAX_PATH];
    if (!BuildConfigPath(pattern, sizeof(pattern), "ui/TaintedNecromancer/*.png")) {
        return;
    }
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    auto* list = static_cast<PreloadedPng*>(
        HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(PreloadedPng) * kMaxPreloadedPngs));
    if (!list) {
        FindClose(search);
        return;
    }
    int count = 0;
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
            StringLength(found.cFileName) + sizeof("ui/TaintedNecromancer/") >= sizeof(list[0].file)) {
            continue;
        }
        const SIZE_T at = AppendText(list[count].file, 0, sizeof(list[count].file), "ui/TaintedNecromancer/");
        AppendText(list[count].file, at, sizeof(list[count].file), found.cFileName);
        ++count;
    } while (count < kMaxPreloadedPngs && FindNextFileA(search, &found));
    FindClose(search);
    g_preloaded_pngs = list;
    g_preloaded_png_count = count;
    HANDLE thread = CreateThread(nullptr, 0, PngPreloadThread, nullptr, 0, nullptr);
    if (thread) {
        CloseHandle(thread);
    } else {
        g_preloaded_png_count = 0;
    }
}

unsigned char* TakePreloadedPng(const char* file, int* width_out, int* height_out) {
    for (int i = 0; i < g_preloaded_png_count; ++i) {
        PreloadedPng& png = g_preloaded_pngs[i];
        if (lstrcmpiA(png.file, file) != 0) {
            continue;
        }
        if (InterlockedCompareExchange(&png.state, 0, 0) != 1) {
            return nullptr;
        }
        const SIZE_T bytes = static_cast<SIZE_T>(png.width) * png.height * 4;
        auto* copy = static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), 0, bytes));
        if (!copy) {
            return nullptr;
        }
        MemoryCopyBytes(copy, png.pixels, bytes);
        *width_out = png.width;
        *height_out = png.height;
        LogOnce(&g_logged_png_preload, kOwner,
                "overlay: card pictures come from the background decoder");
        return copy;
    }
    return nullptr;
}

void StandDressPixels(int look, unsigned char* pixels, int width, int height);

const OverlayImage* FindOverlayImage(const char* relative_path) {
    if (g_overlay_hash_count != g_overlay_image_count) {
        MemoryZeroBytes(g_overlay_image_hash,sizeof(g_overlay_image_hash));
        for (int i = 0; i < g_overlay_image_count; ++i) {
            const int slot = OverlayImageHashSlot(g_overlay_images[i].path);
            if (slot >= 0) g_overlay_image_hash[slot] = i+1;
        }
        g_overlay_hash_count = g_overlay_image_count;
    }
    const int hash_slot = OverlayImageHashSlot(relative_path);
    if (hash_slot < 0) return nullptr;
    const int entry = g_overlay_image_hash[hash_slot];
    if (entry) return g_overlay_images[entry-1].failed ? nullptr : &g_overlay_images[entry-1];
    if (g_overlay_image_count >= kMaxOverlayImages) {
        return nullptr;
    }
    OverlayImage& image = g_overlay_images[g_overlay_image_count++];
    CopyRuleText(image.path, sizeof(image.path), relative_path);
    g_overlay_image_hash[hash_slot] = g_overlay_image_count;
    g_overlay_hash_count = g_overlay_image_count;
    image.failed = true;
    char file[96];
    CopyRuleText(file, sizeof(file), relative_path);
    char* variant = file;
    while (*variant && *variant != '|') ++variant;
    const bool ink = TextEquals(variant, "|ink");
    int stand_look = -1;
    if (variant[0] == '|' && variant[1] == 's' && variant[2] >= '0' && variant[2] <= '9') {
        stand_look = 0;
        for (const char* d = variant + 2; *d >= '0' && *d <= '9'; ++d) stand_look = stand_look * 10 + (*d - '0');
    }
    *variant = 0;
    char full[MAX_PATH];
    StartPngPreload();
    unsigned char* pixels = TakePreloadedPng(file, &image.width, &image.height);
    if (!pixels && BuildConfigPath(full, sizeof(full), file)) {
        pixels = DecodePng(full, &image.width, &image.height);
    }
    if (pixels && ink) {
        for (int i = 0; i < image.width * image.height; ++i) {
            unsigned char* px = pixels + i * 4;
            if (!px[3]) continue;
            if (px[0] >= 191) {
                int t = (px[0] - 191) * 256 / (240 - 191);
                t = t > 256 ? 256 : t;
                px[0] = static_cast<unsigned char>(0x73 + (0x1E - 0x73) * t / 256);
                px[1] = static_cast<unsigned char>(0x5F + (0x15 - 0x5F) * t / 256);
                px[2] = static_cast<unsigned char>(0x5E + (0x15 - 0x5E) * t / 256);
            } else {
                int t = (px[0] - 165) * 256 / (191 - 165);
                t = t < 0 ? 0 : t;
                px[0] = static_cast<unsigned char>(0xA1 + (0x73 - 0xA1) * t / 256);
                px[1] = static_cast<unsigned char>(0x89 + (0x5F - 0x89) * t / 256);
                px[2] = static_cast<unsigned char>(0x83 + (0x5E - 0x83) * t / 256);
            }
        }
    }
    if (pixels && stand_look >= 0) {
        StandDressPixels(stand_look, pixels, image.width, image.height);
    }
    char text[200];
    if (!pixels) {
        wsprintfA(text, "overlay: could not load image %s", relative_path);
        Log(kOwner, text);
        return nullptr;
    }
    if (!PrepareShaderLayer()) {
        HeapFree(GetProcessHeap(), 0, pixels);
        g_overlay_image_count--;
        g_overlay_hash_count = -1;
        return nullptr;
    }
    int saved_texture = 0;
    int saved_alignment = 4;
    int saved_row_length = 0;
    int saved_unpack_buffer = 0;
    g_gl.get_integerv(kGlTextureBinding2D, &saved_texture);
    g_gl.get_integerv(0x0CF5, &saved_alignment);
    g_gl.get_integerv(0x0CF2, &saved_row_length);
    g_gl.get_integerv(0x88EF, &saved_unpack_buffer);
    g_sh.bind_buffer(0x88EC, 0);
    GlStep("image: read + reset unpack state");
    g_sh.pixel_storei(0x0CF5, 4);
    g_sh.pixel_storei(0x0CF2, 0);
    g_sh.gen_textures(1, &image.texture);
    g_sh.bind_texture(kGlTexture2D, image.texture);
    g_sh.tex_image_2d(kGlTexture2D, 0, 0x8058, image.width, image.height, 0, 0x1908, 0x1401,
                      pixels);
    GlStep("image: upload pixels");
    auto starts = [relative_path](const char* prefix) {
        return MemoryEquals(relative_path, prefix, StringLength(prefix));
    };
    const bool pixel_art =
        (starts("ui/TaintedNecromancer/") && !starts("ui/TaintedNecromancer/drop_skull") &&
         !starts("ui/TaintedNecromancer/skull_lantern")) ||
        (starts("ui/TaintedTinkerer/") && !starts("ui/TaintedTinkerer/glass") &&
         !starts("ui/TaintedTinkerer/echo_font") && !starts("ui/TaintedTinkerer/tv_badge")) ||
        starts("ui/TaintedButcher/hunger_stomach_number") || starts("ui/TaintedButcher/kitchen_px_") ||
        starts("ui/TarnishedTank/fuel_") || starts("ui/TarnishedDruid/barometer") ||
        starts("ui/TarnishedFighter/") ||
        (starts("ui/TaintedMonk/") && !starts("ui/TaintedMonk/disc") && !starts("ui/TaintedMonk/piece_") &&
         !starts("ui/TaintedMonk/engrave") && !starts("ui/TaintedMonk/sym_") && !starts("ui/TaintedMonk/pick_"));
    if (pixel_art) {
        g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2600);
        g_sh.tex_parameteri(kGlTexture2D, 0x2800, 0x2600);
    } else if (g_sh.generate_mipmap) {
        g_sh.generate_mipmap(kGlTexture2D);
        GlStep("image: mipmaps");
        g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2703);
    } else {
        g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2601);
    }
    if (!pixel_art) {
        g_sh.tex_parameteri(kGlTexture2D, 0x2800, 0x2601);
    }
    g_sh.tex_parameteri(kGlTexture2D, 0x2802, 0x812F);
    g_sh.tex_parameteri(kGlTexture2D, 0x2803, 0x812F);
    GlStep("image: filters");
    g_sh.bind_texture(kGlTexture2D, static_cast<unsigned int>(saved_texture));
    g_sh.pixel_storei(0x0CF5, saved_alignment);
    g_sh.pixel_storei(0x0CF2, saved_row_length);
    g_sh.bind_buffer(0x88EC, static_cast<unsigned int>(saved_unpack_buffer));
    GlStep("image: restore unpack state");
    HeapFree(GetProcessHeap(), 0, pixels);
    image.failed = false;
    return &image;
}
