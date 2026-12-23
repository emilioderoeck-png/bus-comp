// Engine tests. No JUCE needed:
//   c++ -std=c++17 -O2 -I Source tests/engine_tests.cpp -o engine_tests && ./engine_tests tests/fixtures
#include "BusCompEngine.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <limits>
#include <string>
#include <vector>

using buscomp::Engine;
using buscomp::Settings;

static int failures = 0;
static constexpr double pi = 3.14159265358979323846;
static constexpr double unitDial = -8.95;   // puts the 10:1 onset at -18.95 dBFS, as on the measured unit

static void check (bool ok, const std::string& name, double value)
{
    std::printf ("%s %-52s %.4f\n", ok ? "ok  " : "FAIL", name.c_str(), value);
    if (! ok) ++failures;
}

static std::vector<double> readColumn (const std::string& path)
{
    std::ifstream f (path);
    if (! f) { std::printf ("FAIL cannot open %s\n", path.c_str()); std::exit (1); }
    std::string line;
    std::vector<double> v;
    std::getline (f, line);
    while (std::getline (f, line))
        v.push_back (std::atof (line.substr (line.find (',') + 1).c_str()));
    return v;
}

/** Runs a mono test signal and returns the gain reduction (dB, negative) averaged over blocks. */
static std::vector<double> reductionTrace (Settings s, double fs, double blockSeconds, int blocks,
                                           const std::function<double (double)>& signal)
{
    Engine e;
    e.prepare (fs);
    e.setSettings (s);
    e.reset();

    std::vector<double> out;
    long n = 0;
    for (int b = 0; b < blocks; ++b)
    {
        const long end = std::lround ((b + 1) * blockSeconds * fs);
        const long start = n;
        double sum = 0.0;
        for (; n < end; ++n)
        {
            double x = signal (n / fs);
            sum += e.process<double> (&x, nullptr, 1);
        }
        out.push_back (-sum / (double) (end - start));
    }
    return out;
}

static double rms (const std::vector<double>& a, const std::vector<double>& b)
{
    double s = 0.0;
    for (size_t i = 0; i < b.size(); ++i) s += (a[i] - b[i]) * (a[i] - b[i]);
    return std::sqrt (s / (double) b.size());
}

static std::function<double (double)> burst (double seconds)
{
    return [seconds] (double t)
    {
        const double u = t - 0.2;
        return (u >= 0.0 && u < seconds) ? 0.50118 * std::sin (2.0 * pi * 1000.0 * u) : 0.0;
    };
}

static void staticCurves (const std::string& dir)
{
    const int ratios[] { 2, 4, 10 };
    for (int r = 0; r < 3; ++r)
    {
        Settings s;
        s.thresholdDb = unitDial; s.attack = 0; s.release = 0; s.ratio = r;
        const auto ref = readColumn (dir + "/ramp_r" + std::to_string (ratios[r]) + ".csv");
        const auto got = reductionTrace (s, 176400.0, 0.1, (int) ref.size(), [] (double t)
        {
            return std::pow (10.0, (-48.0 + 1.6 * t) / 20.0) * std::sin (2.0 * pi * 1000.0 * t);
        });
        const double e = rms (got, ref);
        check (e <= 0.20, "ramp vs recorded unit, ratio " + std::to_string (ratios[r]) + " (rms dB)", e);
    }
}

static void bursts (const std::string& dir)
{
    struct Case { const char* file; int ratio, attack, release; double seconds; };
    const Case cases[] {
        { "burst1sec_r2_a.1_rel.1",  0, 0, 0, 1.0 },  { "burst1sec_r4_a.1_rel.1",  1, 0, 0, 1.0 },
        { "burst1sec_r10_a.1_rel.1", 2, 0, 0, 1.0 },  { "burst1sec_r2_a30_rel.1",  0, 5, 0, 1.0 },
        { "burst1sec_r4_a1_rel.1",   1, 2, 0, 1.0 },  { "burst1sec_r4_a1_rel.6",   1, 2, 2, 1.0 },
        { "burst1sec_r4_a1_rela",    1, 2, 4, 1.0 },  { "burst1sec_r4_a30_rel.1",  1, 5, 0, 1.0 },
        { "burst1sec_r10_a30_rel.1", 2, 5, 0, 1.0 },  { "burst0.1sec_r4_a1_rela",  1, 2, 4, 0.1 },
        { "burst0.01sec_r4_a1_rela", 1, 2, 4, 0.01 } };

    for (const auto& c : cases)
    {
        Settings s;
        s.thresholdDb = unitDial; s.ratio = c.ratio; s.attack = c.attack; s.release = c.release;
        const auto ref = readColumn (dir + "/" + c.file + ".csv");
        const auto got = reductionTrace (s, 176400.0, 0.01, (int) ref.size(), burst (c.seconds));
        const double e = rms (got, ref);
        check (e <= 0.12, std::string (c.file) + " (rms dB)", e);
    }
}

static void sampleRates()
{
    Settings s;
    s.thresholdDb = -8.0; s.attack = 2; s.release = 4; s.ratio = 1;
    const auto ref = reductionTrace (s, 176400.0, 0.01, 200, burst (0.5));
    const double fs = 192000.0;   // 48, 96 and 192 kHz sessions run here; 44.1 and 88.2 kHz at 176.4
    const double e = rms (reductionTrace (s, fs, 0.01, 200, burst (0.5)), ref);
    check (e < 0.15, "same behaviour at both processing rates (rms dB)", e);
}

static void stereoAndBypass()
{
    Engine e;
    e.prepare (176400.0);
    Settings s; s.thresholdDb = -10.0; e.setSettings (s); e.reset();

    double worst = 0.0, peakGr = 0.0;
    for (int n = 0; n < 88200; ++n)
    {
        double l = 0.7 * std::sin (2.0 * pi * 200.0 * n / 176400.0), r = 0.1 * l;
        const double inL = l, inR = r;
        peakGr = std::max (peakGr, e.process<double> (&l, &r, 1));
        if (std::abs (inL) > 0.1) worst = std::max (worst, std::abs (l / inL - r / inR));
    }
    check (peakGr > 3.0 && worst < 1.0e-9, "stereo link: loud channel ducks both equally", worst);

    // Below threshold with Analog off the engine must be transparent; so must Mix 0.
    for (double mix : { 1.0, 0.0 })
    {
        s = {}; s.mix = mix; s.thresholdDb = mix > 0.5 ? 0.0 : -15.0;
        e.setSettings (s); e.reset();
        double err = 0.0;
        for (int n = 0; n < 88200; ++n)
        {
            double x = (mix > 0.5 ? 0.02 : 0.8) * std::sin (2.0 * pi * 997.0 * n / 176400.0);
            const double in = x;
            e.process<double> (&x, nullptr, 1);
            err = std::max (err, std::abs (x - in));
        }
        check (err < 3.0e-5, mix > 0.5 ? "below threshold nulls" : "mix 0 nulls", err);
    }

    // IN off releases the gain reduction but keeps make-up.
    s = {}; s.thresholdDb = -12.0; s.compIn = false; s.makeupDb = 6.0;
    e.setSettings (s); e.reset();
    double x = 0.0, gr = 0.0;
    for (int n = 0; n < 44100; ++n) { x = 0.25; gr = e.process<double> (&x, nullptr, 1); }
    check (gr < 0.01 && std::abs (x - 0.25 * std::pow (10.0, 6.0 / 20.0)) < 1.0e-4, "IN off: no reduction, make-up stays", x);
}

/** 2nd harmonic relative to the fundamental for a sine below threshold. */
static double secondHarmonicPercent (bool analog, double peakDb)
{
    Engine e;
    e.prepare (176400.0);
    Settings s; s.thresholdDb = 15.0; s.analog = analog; e.setSettings (s); e.reset();
    double re1 = 0, im1 = 0, re2 = 0, im2 = 0;
    for (int n = 0; n < 176400 * 2; ++n)
    {
        const double w = 2.0 * pi * 1000.0 * n / 176400.0;
        double x = std::pow (10.0, peakDb / 20.0) * std::sin (w);
        e.process<double> (&x, nullptr, 1);
        if (n >= 176400)
        {
            re1 += x * std::sin (w);       im1 += x * std::cos (w);
            re2 += x * std::sin (2.0 * w); im2 += x * std::cos (2.0 * w);
        }
    }
    return 100.0 * std::hypot (re2, im2) / std::hypot (re1, im1);
}

static void analogStage()
{
    const double clean = secondHarmonicPercent (false, -6.0);
    check (clean < 0.001, "analog off adds no harmonics (% H2)", clean);
    const double low = secondHarmonicPercent (true, -18.0), high = secondHarmonicPercent (true, -6.0);
    check (low > 0.07 && low < 0.15, "analog on, -18 dBFS (% H2)", low);
    check (high > 0.35 && high < 0.65, "analog on, -6 dBFS (% H2)", high);
}

static void robustness()
{
    Engine e;
    e.prepare (176400.0);
    Settings s;
    unsigned seed = 1;
    const auto random = [&seed] { seed = seed * 1103515245u + 12345u; return (int) ((seed >> 16) & 0x7fff); };
    std::vector<float> l, r;
    bool finite = true;
    double worstGr = 0.0;

    for (int block = 0; block < 1500; ++block)
    {
        s.thresholdDb = random() % 31 - 15; s.makeupDb = random() % 31 - 15; s.mix = (random() % 101) / 100.0;
        s.attack = random() % 6; s.release = random() % 5; s.ratio = random() % 3;
        s.hpfHz = random() % 3 == 0 ? 0.0 : 30.0 + random() % 156;
        s.analog = random() % 2; s.compIn = random() % 5 != 0;
        e.setSettings (s);

        const int n = 1 + random() % (block % 10 == 0 ? 4096 : 64);
        l.assign ((size_t) n, 0.0f); r.assign ((size_t) n, 0.0f);
        const int kind = random() % 6;
        for (int i = 0; i < n; ++i)
        {
            l[(size_t) i] = kind == 0 ? 0.0f : kind == 1 ? 1.0e-39f : kind == 2 && i == 0 ? std::numeric_limits<float>::quiet_NaN()
                          : (random() - 16384) / 4096.0f;
            r[(size_t) i] = kind == 3 ? std::numeric_limits<float>::infinity() : -l[(size_t) i];
        }
        worstGr = std::max (worstGr, e.process (l.data(), block % 7 == 0 ? nullptr : r.data(), n));
        for (int i = 0; i < n; ++i)
            finite = finite && std::isfinite (l[(size_t) i]) && (block % 7 == 0 || std::isfinite (r[(size_t) i]));
    }
    check (finite && worstGr < 140.0, "random settings and hostile input stay finite", worstGr);

    // Switching release or attack mid-compression must not jump the gain.
    Engine f;
    f.prepare (176400.0);
    s = {}; s.thresholdDb = -12.0; f.setSettings (s); f.reset();
    double last = 0.0, jump = 0.0;
    for (int n = 0; n < 176400; ++n)
    {
        if (n % 8000 == 0) { s.release = (n / 8000) % 5; s.attack = (n / 8000) % 6; f.setSettings (s); }
        double x = 0.6 * std::sin (2.0 * pi * 1000.0 * n / 176400.0);
        const double gr = f.process<double> (&x, nullptr, 1);
        if (n > 20000) jump = std::max (jump, std::abs (gr - last));
        last = gr;
    }
    check (jump < 0.5, "switching positions never jumps the gain (dB/sample)", jump);
}

static void speed()
{
    Engine e;
    e.prepare (176400.0);
    Settings s; s.thresholdDb = -12.0; s.hpfHz = 60.0; s.analog = true; e.setSettings (s); e.reset();
    std::vector<float> l (176400 * 4), r (l.size());
    for (size_t i = 0; i < l.size(); ++i)
        r[i] = l[i] = (float) (0.6 * std::sin (2.0 * pi * 110.0 * (double) i / 176400.0));
    const auto t0 = std::chrono::steady_clock::now();
    e.process (l.data(), r.data(), (int) l.size());
    const double percent = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4.0 * 100.0;
    check (percent < 5.0, "engine CPU, % of one core (stereo, 4x of 44.1k)", percent);
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "tests/fixtures";
    staticCurves (dir);
    bursts (dir);
    sampleRates();
    stereoAndBypass();
    analogStage();
    robustness();
    speed();
    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
