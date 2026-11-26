#include <gtest/gtest.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#include "core/DelayLamaAudio.h"
#include "damsdk/api/DamPlugin.h"
#include "RenderScenario.h"

// The plugin entry point, as a host would call it.
extern "C" DamSDK::Api::DamPlugin* __cdecl VSTPluginMain(DamSDK::Api::dispatchFunc hostCallback);

// The recreation reproduces the original's output bit for bit: its synthesis tables use the
// original's exact x87 transcendental results (src/core/X87.h) and its arithmetic follows the
// original's rounding points, so every sample must be identical.
// The fixtures are the output of the original Delay Lama for the scenario in
// tests/helpers/RenderScenario.h (rendered with tools/render_reference.cpp, at 44.1 and 48 kHz).
static std::vector<float> loadReference(const char* name) {
    std::vector<float> samples;
    std::string path = std::string(TEST_FIXTURES_DIR) + "/" + name;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f)
        return samples;
    float buffer[4096];
    size_t n;
    while ((n = std::fread(buffer, sizeof(float), 4096, f)) > 0)
        samples.insert(samples.end(), buffer, buffer + n);
    std::fclose(f);
    return samples;
}

// The original never initialises the random generator's state (only getRandomFloat
// touches it), so its vibrato randomness starts from whatever the heap held. A fresh
// allocation is normally zero, as it was when the reference was rendered; a
// Visual Studio Debug build fills new memory with 0xCD instead.
static void resetRandomState(RenderScenario::Plugin* plugin) {
    DamSDK::Api::AudioBase* base = (DamSDK::Api::AudioBase*)((DamSDK::Api::DamPlugin*)plugin)->object;
    static_cast<DelayLama::Core::DelayLamaAudio*>(base)->rngState = 0;
}

static std::vector<float> renderThisBuild() {
    DamSDK::Api::DamPlugin* plugin = VSTPluginMain((DamSDK::Api::dispatchFunc)&RenderScenario::hostCallback);
    if (!plugin)
        return std::vector<float>();
    std::vector<float> samples = RenderScenario::render((RenderScenario::Plugin*)plugin, &resetRandomState);

    // Set DELAYLAMA_RENDER_OUT to keep this build's output for listening or analysis.
    if (const char* path = std::getenv("DELAYLAMA_RENDER_OUT")) {
        if (FILE* f = std::fopen(path, "wb")) {
            std::fwrite(&samples[0], sizeof(float), samples.size(), f);
            std::fclose(f);
        }
    }
    return samples;
}

static void expectMatchesOriginal(const char* fixture, float sampleRate) {
    std::vector<float> expected = loadReference(fixture);
    ASSERT_FALSE(expected.empty()) << "missing fixture " << fixture;

    RenderScenario::sampleRate() = sampleRate;
    std::vector<float> actual = renderThisBuild();
    RenderScenario::sampleRate() = (float)RenderScenario::kSampleRate;
    ASSERT_EQ(actual.size(), expected.size());

    const int channels = 2;
    int failures = 0;
    for (size_t i = 0; i < expected.size(); i++) {
        uint32_t a, b;  // bitwise, so -0 and +0 (and NaNs) count as different
        std::memcpy(&a, &actual[i], 4);
        std::memcpy(&b, &expected[i], 4);
        if (a != b && ++failures <= 10) {
            ADD_FAILURE() << "frame " << i / channels << " (block " << i / channels / RenderScenario::kBlockSize
                          << ") channel " << i % channels << ": expected " << expected[i] << " but got " << actual[i];
        }
    }
    EXPECT_EQ(failures, 0) << "samples differ from the original";
}

TEST(DelayLamaAudioRenderTest, OutputMatchesOriginal) {
    expectMatchesOriginal("ReferenceAudio.f32", 44100.0f);
}

TEST(DelayLamaAudioRenderTest, OutputMatchesOriginalAt48k) {
    expectMatchesOriginal("ReferenceAudio48k.f32", 48000.0f);
}
