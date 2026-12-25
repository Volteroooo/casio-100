// Test silnika (dla programistów). Budowanie:
//   cmake -S . -B build -DPOCKETKEYS_BUILD_TESTS=ON && cmake --build build --target PocketKeysTests
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <thread>

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << std::endl; } else std::cout << "  ok:   " << msg << std::endl; } while (0)

static const double sr = 44100.0;
static const int bs = 512;

static long rssMB()
{
    std::ifstream f ("/proc/self/status");
    std::string line;
    while (std::getline (f, line))
        if (line.rfind ("VmRSS:", 0) == 0)
            return std::stol (line.substr (6)) / 1024;
    return -1;
}

static double nowMs()
{
    return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now().time_since_epoch()).count();
}

struct Result { double peak = 0; double freq = 0; };

static double detectFrequency (const std::vector<float>& x, int start, int len)
{
    const int minLag = (int) (sr / 3000.0), maxLag = (int) (sr / 40.0);
    std::vector<double> ac (maxLag + 1, 0.0);
    double e0 = 0;
    for (int i = 0; i < len; ++i) e0 += (double) x[start + i] * x[start + i];
    if (e0 <= 0) return 0;
    double best = 0;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double s = 0;
        for (int i = 0; i + lag < len; ++i) s += (double) x[start + i] * x[start + i + lag];
        ac[lag] = s / e0;
        best = std::max (best, ac[lag]);
    }
    for (int lag = minLag + 1; lag < maxLag; ++lag)
        if (ac[lag] >= 0.85 * best && ac[lag] > ac[lag - 1] && ac[lag] >= ac[lag + 1])
        {
            double a = ac[lag - 1], b = ac[lag], c = ac[lag + 1];
            return sr / (lag + 0.5 * (a - c) / (a - 2 * b + c));
        }
    return 0;
}

static Result playNote (PocketKeysProcessor& p, int note)
{
    std::vector<float> out;
    juce::AudioBuffer<float> buf (2, bs);
    for (int b = 0; b < (int) (0.6 * sr / bs); ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 127), 0);
        buf.clear();
        p.processBlock (buf, midi);
        for (int i = 0; i < bs; ++i) out.push_back (buf.getSample (0, i));
    }
    juce::MidiBuffer off;
    off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    juce::MidiBuffer empty;
    for (int b = 0; b < 200; ++b)   // wycisz
    {
        buf.clear();
        if (b == 0) p.processBlock (buf, off); else p.processBlock (buf, empty);
    }
    Result r;
    for (auto v : out) r.peak = std::max (r.peak, (double) std::abs (v));
    r.freq = detectFrequency (out, (int) (0.1 * sr), 4096);
    return r;
}

static bool waitForLoad (PocketKeysProcessor& p, double& maxBlockMs, double& totalMs)
{
    juce::AudioBuffer<float> buf (2, bs);
    juce::MidiBuffer midi;
    const double t0 = nowMs();
    maxBlockMs = 0;
    while (p.isLoadingPatch() && nowMs() - t0 < 20000)
    {
        const double b0 = nowMs();
        buf.clear();
        p.processBlock (buf, midi);       // "wątek audio" gra dalej podczas wczytywania
        maxBlockMs = std::max (maxBlockMs, nowMs() - b0);
        std::this_thread::sleep_for (std::chrono::milliseconds (5));
    }
    totalMs = nowMs() - t0;
    return ! p.isLoadingPatch();
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    std::cout << "RSS at start: " << rssMB() << " MB" << std::endl;
    const double t0 = nowMs();
    PocketKeysProcessor p;
    std::cout << "Constructor (scan + first patch, synchronous): " << (nowMs() - t0) << " ms, RSS " << rssMB() << " MB" << std::endl;

    p.setPlayConfigDetails (0, 2, sr, bs);
    p.prepareToPlay (sr, bs);

    std::cout << "Patch list:" << std::endl;
    const auto list = p.getPatchList();
    for (auto& e : list) std::cout << "   " << e.name << (e.isUserPatch ? "  [user]" : "") << std::endl;

    CHECK (list.size() == 5, "5 patches found (4 embedded + 1 user)");
    CHECK (list.size() == 5 && list[0].name == "Default" && list[1].name == "FM Piano" && list[2].name == "Pad 2" && list[3].name == "Saw Organ", "embedded patches sorted by name");
    CHECK (list.size() == 5 && list[4].name == "Ext Strings" && list[4].isUserPatch, "user patch listed last and marked");
    CHECK (p.getCurrentPatchName() == "Default", "first patch loaded at start");

    std::cout << "Switching (synchronous), pitch + level per patch:" << std::endl;
    struct Expect { const char* name; double peak; };
    for (auto e : { Expect { "FM Piano", 0.30 }, Expect { "Saw Organ", 0.15 }, Expect { "Pad 2", 0.50 }, Expect { "Ext Strings", 0.60 }, Expect { "Default", 0.40 } })
    {
        const double t1 = nowMs();
        CHECK (p.requestPatch (e.name, true), juce::String ("select ") + e.name);
        const double loadMs = nowMs() - t1;
        for (int note : { 45, 60, 71 })
        {
            auto r = playNote (p, note);
            const double expected = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            const double cents = 1200.0 * std::log2 (r.freq / expected);
            std::cout << "     " << e.name << " note " << note << ": peak " << r.peak << ", " << r.freq << " Hz (" << cents << " cents)" << std::endl;
            CHECK (std::abs (cents) < 20.0 && std::abs (r.peak - e.peak) < 0.04, juce::String (e.name) + " note " + juce::String (note) + " pitch and level");
        }
        std::cout << "     load time " << loadMs << " ms, RSS " << rssMB() << " MB, samples " << p.getNumLoadedSamples()
                  << " (" << p.getLowestSampleNote() << ".." << p.getHighestSampleNote() << ")" << std::endl;
    }

    std::cout << "Async switching while the audio thread keeps running:" << std::endl;
    {
        CHECK (p.requestPatch ("Saw Organ"), "async request accepted");
        double maxBlock = 0, total = 0;
        CHECK (waitForLoad (p, maxBlock, total), "async load finished");
        std::cout << "     load " << total << " ms, slowest audio block meanwhile " << maxBlock << " ms" << std::endl;
        CHECK (maxBlock < 30.0, "audio blocks stay fast during loading (< 30 ms)");
        CHECK (p.getCurrentPatchName() == "Saw Organ", "async switch applied");
        auto r = playNote (p, 60);
        CHECK (std::abs (r.peak - 0.15) < 0.04, "sound is the new patch");
    }

    std::cout << "Rapid clicks (only the last one wins):" << std::endl;
    {
        p.requestPatch ("FM Piano");
        p.requestPatch ("Pad 2");
        p.requestPatch ("Ext Strings");
        double m, t;
        waitForLoad (p, m, t);
        CHECK (p.getCurrentPatchName() == "Ext Strings", "last request wins");
    }

    std::cout << "Project state round-trip:" << std::endl;
    {
        p.requestPatch ("Pad 2", true);
        juce::MemoryBlock state;
        p.getStateInformation (state);
        p.requestPatch ("FM Piano", true);
        CHECK (p.getCurrentPatchName() == "FM Piano", "switched away");
        p.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (p.getCurrentPatchName() == "Pad 2", "patch restored from saved project");
        PocketKeysProcessor q;                 // druga instancja = nowy projekt
        q.setPlayConfigDetails (0, 2, sr, bs); q.prepareToPlay (sr, bs);
        q.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (q.getCurrentPatchName() == "Pad 2", "second instance restores the same patch");
        CHECK (! q.requestPatch ("Nie istnieje", true) && q.getCurrentPatchName() == "Pad 2", "unknown patch name is ignored safely");
    }

    std::cout << "Adding a sound at runtime (no rebuild):" << std::endl;
    {
        auto folder = PocketKeysProcessor::getUserSoundsFolder().getChildFile ("Late Add");
        folder.createDirectory();
        for (int n : { 48, 60, 72 })
        {
            juce::File src = juce::File ("/home/claude/scratch/multi_samples").getChildFile ("KEYS_" + juce::String (n).paddedLeft ('0', 3) + ".wav");
            CHECK (src.copyFileTo (folder.getChildFile (src.getFileName())), "copy " + src.getFileName());
        }
        folder.getChildFile ("notes.txt").replaceWithText ("nie jest próbką");
        CHECK (p.rescanUserPatches(), "rescan detects the new folder");
        CHECK (! p.rescanUserPatches(), "second rescan reports no change");
        bool found = false;
        for (auto& e : p.getPatchList()) if (e.name == "Late Add" && e.isUserPatch) found = true;
        CHECK (found, "new sound appears in the list");
        p.requestPatch ("Late Add", true);
        auto r = playNote (p, 60);
        CHECK (std::abs (r.peak - 0.40) < 0.04, "new sound plays");
    }

    std::cout << "Editor:" << std::endl;
    {
        PocketKeysEditor editor (p);
        editor.setVisible (true);
        auto image = editor.createComponentSnapshot (editor.getLocalBounds());   // uruchamia paint() i resized()
        CHECK (editor.getWidth() == 580 && image.isValid(), "editor constructs and paints");
    }

    p.releaseResources();
    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED") << "  (final RSS " << rssMB() << " MB)" << std::endl;
    return failures;
}
