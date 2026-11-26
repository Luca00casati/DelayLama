// Renders the audio scenario from tests/helpers/RenderScenario.h with a VST 2.x
// plugin DLL and writes the interleaved stereo float32 samples to a file.
//
// Used to create the fixtures in tests/fixtures from the original Delay Lama:
//   i686-w64-mingw32-g++ -O2 -static -I tests/helpers tools/render_reference.cpp -o render_reference.exe
//   wine render_reference.exe "Delay Lama.dll" tests/fixtures/ReferenceAudio.f32
//   wine render_reference.exe "Delay Lama.dll" tests/fixtures/ReferenceAudio48k.f32 48000
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include "RenderScenario.h"

// Real Windows hosts (built with MSVC) run the x87 at 53-bit precision (control word 0x27f);
// MinGW's startup code selects 64-bit. The original's arithmetic depends on it at some sample
// rates (e.g. its grain envelope's sustain point at 48 kHz), so render like a real host.
static void useWindowsFpuDefaults() {
    unsigned short cw = 0x27f;
    __asm__ volatile("fldcw %0" : : "m"(cw));
}

typedef RenderScenario::Plugin* (*PluginMain)(RenderScenario::HostCallback);

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <plugin.dll> <output.f32> [sampleRate]\n", argv[0]);
        return 1;
    }
    HMODULE dll = LoadLibraryA(argv[1]);
    if (!dll) {
        std::fprintf(stderr, "cannot load %s\n", argv[1]);
        return 1;
    }
    PluginMain entry = (PluginMain)GetProcAddress(dll, "main");
    if (!entry)
        entry = (PluginMain)GetProcAddress(dll, "VSTPluginMain");
    if (!entry) {
        std::fprintf(stderr, "no plugin entry point\n");
        return 1;
    }
    useWindowsFpuDefaults();
    if (argc > 3)
        RenderScenario::sampleRate() = (float)std::atof(argv[3]);
    RenderScenario::Plugin* plugin = entry(&RenderScenario::hostCallback);
    if (!plugin) {
        std::fprintf(stderr, "plugin refused to load\n");
        return 1;
    }

    std::vector<float> samples = RenderScenario::render(plugin);

    FILE* f = std::fopen(argv[2], "wb");
    if (!f)
        return 1;
    std::fwrite(&samples[0], sizeof(float), samples.size(), f);
    std::fclose(f);
    std::printf("wrote %u stereo frames\n", (unsigned)(samples.size() / 2));
    return 0;
}
