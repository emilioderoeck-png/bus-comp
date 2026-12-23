#pragma once

#include <algorithm>
#include <array>
#include <cmath>


/*  BusCompEngine
    =============
    Component-level model of the classic British console VCA bus compressor
    (compressor side chain drawings T82026.71 and T82027.71). It has no JUCE
    dependency. Run it at an oversampled rate; see PluginProcessor.cpp.

    Side chain, in the order the signal meets it:

      input -> (optional HPF) -> side chain VCA -> C18 coupling -> full-wave rectifier
            -> ratio network -> D4/D6 -> attack resistor -> timing capacitor(s)

    The capacitor voltage controls the side chain VCA (which closes the feedback
    loop) and the audio VCAs. The knee, the threshold shift between ratios, the
    very fast real attack and the programme-dependent AUTO release are not
    programmed in. They come out of the component values.

    Values marked "measured" were fitted to control-voltage recordings of a real
    1991 rack unit (Thompson & Heilemann, DAFx 2026, CC BY 4.0,
    doi.org/10.60593/ur.d.31892026) and stay within component tolerance.
*/
namespace buscomp
{

inline constexpr int numAttacks = 6, numReleases = 5, numRatios = 3;
inline constexpr int autoReleaseIndex = 4;

struct Settings
{
    double thresholdDb = 0.0;   // dial, -15..+15
    double makeupDb    = 0.0;
    double mix         = 1.0;   // 0..1
    int    attack      = 4;     // 0.1 / 0.3 / 1 / 3 / 10 / 30 ms
    int    release     = autoReleaseIndex; // 0.1 / 0.3 / 0.6 / 1.2 s / AUTO
    int    ratio       = 1;     // 2 / 4 / 10
    double hpfHz       = 0.0;   // side chain high-pass, 0 = off
    bool   compIn      = true;
    bool   analog      = false;
};

//==============================================================================
/** Turns rectifier current into the voltage the timing capacitor is charged towards. */
class RatioNetwork
{
public:
    explicit RatioNetwork (int ratioIndex)
    {
        constexpr double supply = 12.0, r38 = 1.0e6;
        const auto parallel = [] (double a, double b) { return a * b / (a + b); };

        switch (ratioIndex)
        {
            case 0:  offset = supply / 3.9e6; feedback = parallel (r38, 270.0e3); break;  // 2:1  (R44, R40)
            case 1:  offset = supply / 1.8e6; feedback = parallel (r38, 510.0e3); break;  // 4:1  (R43, R39)
            default: offset = supply / 1.2e6; feedback = r38;                     break;  // 10:1 (R42)
        }

        for (int k = 0; k <= size; ++k)
        {
            const double u = (double) k / size;
            table[(size_t) k] = std::min (railVolts, solve (maxCurrent * u * u, ratioIndex == 0));
        }
    }

    double offsetCurrent() const noexcept { return offset; }

    /** Target voltage for a current above the offset, and its slope (ohms). */
    void lookup (double current, double& volts, double& slope) const noexcept
    {
        if (current <= 0.0) { volts = 0.0; slope = 0.0; return; }

        const double u = std::min (std::sqrt (current / maxCurrent) * size, size - 1.0e-6);
        const auto k   = (size_t) u;
        const double d = table[k + 1] - table[k];
        volts = table[k] + (u - (double) k) * d;
        slope = d * u / (2.0 * current);        // dn/dI through u = sqrt (I)
    }

private:
    double solve (double current, bool hasClampDiode) const
    {
        const double linear = current * feedback;
        if (! hasClampDiode || current <= 0.0)
            return linear;

        // 2:1 only: D7 brings in R41 (68k) as level rises, which lowers the gain and
        // keeps the curve near 2:1. Solve for the diode current by bisection.
        constexpr double r41 = 68.0e3, r45 = 620.0e3, supply = 12.0;
        constexpr double d7Is = 6.9e-8, d7Nvt = 1.6 * 0.02585;      // measured
        double lo = -40.0, hi = std::log (1.0e-2 / d7Is), n = linear;

        for (int it = 0; it < 80; ++it)
        {
            const double y  = 0.5 * (lo + hi);
            const double i7 = d7Is * std::exp (y);
            const double m  = -d7Nvt * std::log1p (i7 / d7Is);
            n = r41 * (i7 + (supply - m) / r45) - m;
            if (n / feedback + i7 > current) hi = y; else lo = y;
        }

        return std::min (n, linear);
    }

    static constexpr int size = 4096;
    static constexpr double maxCurrent = 1.2e-3;
    static constexpr double railVolts  = 16.0;     // op-amps on +/-18 V supplies

    double offset = 0.0, feedback = 1.0;
    std::array<double, size + 1> table {};
};

//==============================================================================
class Engine
{
public:
    /** With the dial at 0 and ratio 10:1, compression starts at this peak level. */
    static constexpr double dialZeroDbfs = -10.0;

    static constexpr double controlDbPerVolt = 8.473;   // measured

    Engine() : networks { RatioNetwork (0), RatioNetwork (1), RatioNetwork (2) } {}

    void prepare (double processingRate)
    {
        fs = processingRate;
        dt = 1.0 / fs;
        poleCoef   = 1.0 - std::exp (-dt / 22.7e-6);              // audio VCA control filter
        coupleCoef = 1.0 - std::exp (-dt / (6.8e-6 * 10.0e3));    // C18 into R34 || R37
        smoothCoef = 1.0 - std::exp (-dt / 0.01);
        dcCoef     = 1.0 - std::exp (-dt * 2.0 * pi * 5.0);
        muteCoef   = std::exp (-dt / 0.003);
        updateFilter();
        updateTiming();
        reset();
    }

    void reset()
    {
        capFast = capSlow = control = 0.0;
        for (auto& c : channels) c = {};
        driveNow = driveTarget; makeupNow = makeupTarget; mixNow = mixTarget;
        analogNow = analogTarget; hpfNow = hpfTarget;
    }

    /** Cheap; safe to call for every block on the audio thread. */
    void setSettings (const Settings& s)
    {
        driveTarget  = drive (s.thresholdDb);
        makeupTarget = dbToGain (s.makeupDb);
        mixTarget    = std::clamp (s.mix, 0.0, 1.0);
        analogTarget = s.analog ? 1.0 : 0.0;
        hpfTarget    = s.hpfHz > 0.0 ? 1.0 : 0.0;
        compIn       = s.compIn;
        network      = std::clamp (s.ratio, 0, numRatios - 1);

        if (s.hpfHz > 0.0 && std::abs (s.hpfHz - hpfHz) > 1.0e-9)
        {
            hpfHz = s.hpfHz;
            updateFilter();
        }

        const int newRelease = std::clamp (s.release, 0, numReleases - 1);
        const int newAttack  = std::clamp (s.attack, 0, numAttacks - 1);

        if (newRelease != release || newAttack != attack)
        {
            // Keep the total voltage when the capacitors are swapped, so the gain never jumps.
            const bool wasAuto = release == autoReleaseIndex, isAuto = newRelease == autoReleaseIndex;
            if (wasAuto && ! isAuto) { capFast += capSlow; capSlow = 0.0; }
            if (isAuto && ! wasAuto) { capSlow = capFast * cSmall / (cSmall + cLarge); capFast -= capSlow; }

            release = newRelease;
            attack  = newAttack;
            updateTiming();
        }
    }

    /** Processes in place. right may be null for mono. Returns the deepest gain reduction in dB (>= 0). */
    template <typename Sample>
    double process (Sample* left, Sample* right, int numSamples) noexcept
    {
        const auto& net = networks[(size_t) network];
        Sample* const io[2] { left, right };
        const int numChannels = right != nullptr ? 2 : 1;
        double deepest = 0.0;

        for (int s = 0; s < numSamples; ++s)
        {
            driveNow  += smoothCoef * (driveTarget  - driveNow);
            makeupNow += smoothCoef * (makeupTarget - makeupNow);
            mixNow    += smoothCoef * (mixTarget    - mixNow);
            analogNow += smoothCoef * (analogTarget - analogNow);
            hpfNow    += smoothCoef * (hpfTarget    - hpfNow);

            // ---- side chain VCA and rectifiers; the louder channel wins -----------------
            const double cap    = capFast + capSlow;
            const double scGain = driveNow * std::exp (-ln10Over20 * controlDbPerVolt * cap);
            double x[2] {}, rectified = 0.0;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& c = channels[(size_t) ch];
                const double in = (double) io[ch][s];
                x[ch] = std::isfinite (in) ? std::clamp (in, -1000.0, 1000.0) : 0.0;

                const double filtered = x[ch] + hpfNow * (c.highPass (x[ch], a1, a2, a3) - x[ch]);
                const double v = std::clamp (scGain * filtered, -railVolts, railVolts);
                c.coupling += coupleCoef * (v - c.coupling);
                rectified = std::max (rectified, std::abs (v - c.coupling));
            }

            // ---- ratio network, diodes, attack resistor, timing capacitors --------------
            const double rectCurrent = rectified / 20.0e3;
            double target = 0.0, slope = 0.0, charge = 0.0;

            if (compIn)
            {
                net.lookup (rectCurrent - net.offsetCurrent(), target, slope);

                if (target > 0.0)
                {
                    // How fast the target falls as the capacitor charges: the loop gain.
                    const double loop = ln10Over20 * controlDbPerVolt * rectCurrent * slope;
                    charge = chargeCurrent (target, target - cap, loop);
                }
            }
            else
            {
                capFast *= muteCoef;
                capSlow *= muteCoef;
            }

            const double load = cap / 3.3e6;                                       // R13
            capFast += dt / cFast * (charge - capFast / rFast - load);
            if (release == autoReleaseIndex)
                capSlow += dt / cLarge * (charge - capSlow / rSlow - load);

            if (! (capFast > 1.0e-12)) capFast = 0.0;
            if (! (capSlow > 1.0e-12)) capSlow = 0.0;

            // ---- audio VCAs --------------------------------------------------------------
            control += poleCoef * (capFast + capSlow - control);
            const double reduction = controlDbPerVolt * control;
            const double gain = makeupNow * std::exp (-ln10Over20 * reduction);
            deepest = std::max (deepest, reduction);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                double wet = x[ch] * gain;
                if (analogNow > 1.0e-5)
                    wet += analogNow * channels[(size_t) ch].colour (wet, dcCoef);

                io[ch][s] = (Sample) (x[ch] + mixNow * (wet - x[ch]));
            }
        }

        return deepest;
    }

private:
    static constexpr double pi = 3.14159265358979323846;
    static constexpr double ln10Over20 = 0.11512925464970229;
    static constexpr double railVolts = 16.0;

    // Attack bank R1-R6 and release bank R12-R9, with the measured unit's tolerances.
    static constexpr double attackOhms[numAttacks]       { 820.0, 2.7e3, 8.2e3, 27.0e3, 82.0e3, 270.0e3 };
    static constexpr double releaseOhms[numReleases - 1] { 180.0e3, 270.0e3, 560.0e3, 1.2e6 };
    static constexpr double cSmall = 0.47e-6 * 1.198, cLarge = 6.8e-6 * 1.081, attackScale = 1.029;

    static double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

    /** Volts at the rectifier for a full-scale input. */
    static double drive (double dialDb)
    {
        constexpr double voltsAtFullScale = 1.7707, onsetDbfs = -18.95;   // measured pair
        return voltsAtFullScale * dbToGain (onsetDbfs - (dialDb + dialZeroDbfs));
    }

    struct Channel
    {
        double coupling = 0.0, s1 = 0.0, s2 = 0.0, dc = 0.0;

        /** 12 dB/oct Butterworth, state-variable form, so cutoff changes don't click. */
        double highPass (double x, double a1_, double a2_, double a3_) noexcept
        {
            const double v3 = x - s2;
            const double v1 = a1_ * s1 + a2_ * v3;
            const double v2 = s2 + a2_ * s1 + a3_ * v3;
            s1 = 2.0 * v1 - s1;
            s2 = 2.0 * v2 - s2;
            return x - std::sqrt (2.0) * v1 - v2;
        }

        /** Added harmonics of an unbalanced VCA: mostly 2nd. The amount is an estimate. */
        double colour (double x, double dcCoef_) noexcept
        {
            const double x2 = x * x;
            const double h  = (0.02 * x2 - 0.004 * x2 * x) / (1.0 + 0.1 * x2);
            dc += dcCoef_ * (h - dc);
            return h - dc;
        }
    };

    void updateFilter()
    {
        g  = std::tan (pi * std::min (hpfHz, 0.4 * fs) / fs);
        a1 = 1.0 / (1.0 + g * (g + std::sqrt (2.0)));
        a2 = g * a1;
        a3 = g * a2;
    }

    void updateTiming()
    {
        const bool isAuto = release == autoReleaseIndex;
        rAttack = attackOhms[attack] * attackScale;
        cFast   = cSmall;
        rFast   = isAuto ? 91.0e3 : releaseOhms[release];
        rSlow   = 750.0e3;
        const double cTotal = isAuto ? 1.0 / (1.0 / cSmall + 1.0 / cLarge) : cSmall;
        capStep = dt / cTotal;
    }

    /** Current through D6 and the attack resistor. D4's drop cancels most of D6's.
        Solves  headroom = i * R + nVt * ln ((i + Is) / (iD4 + Is))  implicitly in the capacitor voltage. */
    double chargeCurrent (double target, double headroom, double loop) const noexcept
    {
        constexpr double is = 2.5e-9, nvt = 1.84 * 0.02585;     // 1N4148
        if (headroom < -0.4) return 0.0;

        const double r    = rAttack + (1.0 + loop) * capStep;
        const double rhs  = headroom + nvt * std::log (9.0e-6 + 3.0e-6 * target + is);
        double y = std::log ((headroom > 1.0e-4 ? headroom / r : 1.0e-8) + is);

        for (int it = 0; it < 12; ++it)
        {
            const double e = std::exp (y);
            const double step = ((e - is) * r + nvt * y - rhs) / (e * r + nvt);
            y -= step;
            if (std::abs (step) < 1.0e-4) break;
        }

        return std::max (0.0, std::exp (y) - is);
    }

    std::array<RatioNetwork, numRatios> networks;
    std::array<Channel, 2> channels {};

    double fs = 176400.0, dt = 1.0 / 176400.0;
    double poleCoef = 0, coupleCoef = 0, smoothCoef = 0, dcCoef = 0, muteCoef = 0;
    double rAttack = 0, rFast = 1, rSlow = 1, cFast = 1, capStep = 0;
    double hpfHz = 30.0, g = 0, a1 = 0, a2 = 0, a3 = 0;

    int  attack = 4, release = autoReleaseIndex, network = 1;
    bool compIn = true;

    double capFast = 0, capSlow = 0, control = 0;
    double driveNow = 1, makeupNow = 1, mixNow = 1, analogNow = 0, hpfNow = 0;
    double driveTarget = 1, makeupTarget = 1, mixTarget = 1, analogTarget = 0, hpfTarget = 0;
};

} // namespace buscomp
