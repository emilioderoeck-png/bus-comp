#pragma once

#include <cmath>
#include <algorithm>

/*  CompressorEngine
    ================
    A model of the classic console-style stereo VCA bus compressor, built from
    how the hardware is documented to work (manufacturer user guide, DIY clone
    documentation of the circuit, and published measurements):

    1. Feedback loop. The hardware's sidechain has its own VCA that tracks the
       main VCA, so the detector "listens" to the already-compressed signal.
       We solve that loop sample-by-sample without delay (Newton iterations),
       which also gives the characteristic, loop-accelerated fast attack.

    2. "Dominant" true-peak detector. Left and right are full-wave rectified
       separately; the louder one drives a shared gain-reduction voltage, so
       the stereo image never shifts.

    3. Linear rectifier -> dB control. The rectified voltage above threshold
       charges a timing capacitor whose voltage drives the exponential VCA (dB).
       That gives the gently curved ("soft, slightly progressive") static curve
       of the original rather than a hard textbook knee.

    4. Ratio sets the rectifier gain and also shifts the threshold: lowering
       the ratio lowers the effective threshold, as the manual describes.

    5. Attack = charge time constant, Release = discharge time constant.
       AUTO release models the two stacked RC networks of the original
       (a small fast cap and a large slow cap in series): short peaks recover
       fast, sustained compression recovers slowly.

    6. Optional sidechain high-pass filter (12 dB/oct) and an IN switch that
       turns the sidechain off while the VCA and make-up stay in circuit.

    7. "Analog": very gentle VCA even-harmonic colour (grows with gain
       reduction) plus a soft output stage.
*/
class CompressorEngine
{
public:
    // The threshold dial reads -15..+15 dB. At ratio 10, 0 on the dial is
    // this peak level in dBFS (lower ratios sit a little lower, see below).
    static constexpr float thresholdReferenceDb = -10.0f;

    // Release values at or above this mean AUTO.
    static constexpr float autoReleaseValue = 1.3f;

    struct Settings
    {
        float thresholdDb = 0.0f;    // dial value, -15..+15
        float makeupDb    = 0.0f;    // -15..+15
        float attackMs    = 10.0f;   // 0.1..30
        float releaseSec  = autoReleaseValue; // 0.1..1.2, or AUTO
        float ratio       = 4.0f;    // 2..10
        float mix         = 1.0f;    // 0 = dry, 1 = fully compressed
        float hpfHz       = 0.0f;    // sidechain high-pass, 0 = off
        bool  compIn      = true;
        bool  analog      = false;
    };

    void prepare (double newSampleRate)
    {
        sampleRate = (float) newSampleRate;
        settingsValid = false;
        reset();
    }

    void reset()
    {
        vSingle = vFast = vSlow = 0.0f;
        makeupSmoothed = target.makeupLin;
        mixSmoothed    = target.mix;
        analogSmoothed = target.analogAmount;
        for (auto& h : hpf) h.reset();
        for (int ch = 0; ch < 2; ++ch) dcState[ch] = dcPrevIn[ch] = 0.0f;
    }

    void setSettings (const Settings& s)
    {
        const float ratio = std::clamp (s.ratio, 1.1f, 20.0f);

        // ---- ratio -> rectifier gain -------------------------------------------------
        // Static loop:  over_in = over_out + K * (u - 1),  u = 10^(over_out / 20).
        // K is chosen so that a signal 10 dB over threshold comes out 10/ratio dB
        // over, so the dial ratio holds across the typical working range.
        const float overOut = calibrationOverDb / ratio;
        const float u       = std::pow (10.0f, overOut / 20.0f);
        rectifierGain       = (calibrationOverDb - overOut) / (u - 1.0f);

        // ---- ratio shifts the threshold (estimate: up to -3 dB at 2:1) -------------
        const float shiftDb = -maxRatioThresholdShiftDb * std::log (10.0f / std::min (ratio, 10.0f)) / std::log (5.0f);
        thresholdLin = dbToGain (s.thresholdDb + thresholdReferenceDb + shiftDb);
        invThreshold = 1.0f / thresholdLin;

        // ---- time constants ------------------------------------------------------------
        attackCoef  = timeToCoef (std::max (0.05f, s.attackMs) * 0.001f);
        autoRelease = s.releaseSec >= 0.5f * (1.2f + autoReleaseValue);
        releaseCoef = timeToCoef (std::clamp (s.releaseSec, 0.05f, 1.2f));
        fastCoef    = timeToCoef (autoFastTau);
        slowCoef    = timeToCoef (autoSlowTau);
        bypassCoef  = timeToCoef (0.05f);

        compIn = s.compIn;

        // ---- sidechain filter ----------------------------------------------------------
        if (! settingsValid || std::abs (s.hpfHz - currentHpfHz) > 0.01f)
        {
            currentHpfHz = s.hpfHz;
            for (auto& h : hpf) h.setHighPass (s.hpfHz, sampleRate);
        }

        target.makeupLin    = dbToGain (s.makeupDb);
        target.mix          = std::clamp (s.mix, 0.0f, 1.0f);
        target.analogAmount = s.analog ? 1.0f : 0.0f;

        smoothCoef = timeToCoef (0.02f);
        dcCoef     = std::exp (-2.0f * 3.14159265f * 8.0f / sampleRate);

        if (! settingsValid)
        {
            makeupSmoothed = target.makeupLin;
            mixSmoothed    = target.mix;
            analogSmoothed = target.analogAmount;
            settingsValid  = true;
        }
    }

    /** Processes a block in place. Returns the deepest gain reduction in the block (dB, <= 0). */
    float process (float* left, float* right, int numSamples)
    {
        float deepest = 0.0f;
        const float chargeGain = 1.0f - attackCoef;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = right != nullptr ? right[i] : inL;

            // ---- release: the timing capacitors always leak ---------------------------
            if (! compIn)
            {
                vSingle *= bypassCoef; vFast *= bypassCoef; vSlow *= bypassCoef;
            }
            else if (autoRelease)
            {
                vFast *= fastCoef;
                vSlow *= slowCoef;
            }
            else
            {
                vSingle *= releaseCoef;
            }

            float v = autoRelease ? vFast + vSlow : vSingle;

            // ---- detector: dominant channel, true peak, normalised to threshold ------
            if (compIn)
            {
                const float scL = hpf[0].process (inL);
                const float scR = right != nullptr ? hpf[1].process (inR) : scL;
                const float a   = std::max (std::abs (scL), std::abs (scR)) * invThreshold;

                // charge through the "diode" only when the rectifier exceeds the cap voltage
                const float wanted = rectifierGain * (a * std::exp (-ln10Over20 * v) - 1.0f);

                if (wanted > v)
                {
                    const float vNew = solveCharge (v, a, chargeGain);
                    const float dv   = vNew - v;

                    if (autoRelease)
                    {
                        // series capacitors take the same charge: voltage splits by 1/C
                        vFast += dv * fastShare;
                        vSlow += dv * (1.0f - fastShare);
                    }
                    else
                    {
                        vSingle = vNew;
                    }

                    v = vNew;
                }
            }

            v = std::min (v, 40.0f);
            deepest = std::max (deepest, v);

            // ---- VCA + output ------------------------------------------------------------
            makeupSmoothed += (1.0f - smoothCoef) * (target.makeupLin    - makeupSmoothed);
            mixSmoothed    += (1.0f - smoothCoef) * (target.mix          - mixSmoothed);
            analogSmoothed += (1.0f - smoothCoef) * (target.analogAmount - analogSmoothed);

            const float vcaGain = std::exp (-ln10Over20 * v);

            float wetL = inL * vcaGain;
            float wetR = inR * vcaGain;


            // make-up lives on the VCA (wet) path, so in parallel use it sets the
            // level of the squashed signal against the dry one
            wetL *= makeupSmoothed;
            wetR *= makeupSmoothed;

            float outL = inL + mixSmoothed * (wetL - inL);
            float outR = inR + mixSmoothed * (wetR - inR);

            if (analogSmoothed > 1.0e-4f)
            {
                const float vcaColour = vcaColourAmount * std::min (v, 20.0f) / 10.0f;
                outL = analogStage (outL, vcaColour, 0);
                outR = analogStage (outR, vcaColour, 1);
            }

            left[i] = outL;
            if (right != nullptr)
                right[i] = outR;
        }

        return -deepest;
    }

private:
    //==============================================================================
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        bool active = false;

        void reset() { z1 = z2 = 0.0f; }

        void setHighPass (float hz, float fs)
        {
            active = hz > 1.0f;
            if (! active) return;

            const float w0 = 2.0f * 3.14159265f * std::min (hz, 0.45f * fs) / fs;
            const float cw = std::cos (w0), alpha = std::sin (w0) / (2.0f * 0.70710678f);
            const float a0 = 1.0f + alpha;
            b0 = (1.0f + cw) * 0.5f / a0;
            b1 = -(1.0f + cw) / a0;
            b2 = b0;
            a1 = -2.0f * cw / a0;
            a2 = (1.0f - alpha) / a0;
        }

        float process (float x)
        {
            if (! active) return x;
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    struct Targets
    {
        float makeupLin    = 1.0f;
        float mix          = 1.0f;
        float analogAmount = 0.0f;
    };

    static constexpr float ln10Over20 = 0.11512925f;
    static constexpr float calibrationOverDb = 10.0f;
    static constexpr float maxRatioThresholdShiftDb = 3.0f;

    // AUTO release network (DIY-clone documentation of the original):
    // 0.47 uF || 91 k  (fast, ~43 ms) in series with 6.8 uF || 750 k (slow, ~5.1 s)
    static constexpr float autoFastTau = 91.0e3f * 0.47e-6f;
    static constexpr float autoSlowTau = 750.0e3f * 6.8e-6f;
    static constexpr float fastShare   = 6.8f / (6.8f + 0.47f);   // share of each charge landing on the small cap

    static constexpr float vcaColourAmount = 0.012f;

    static float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

    float timeToCoef (float seconds) const { return std::exp (-1.0f / (seconds * sampleRate)); }

    /** Solves v' = v + g * (K * (a * e^(-c v') - 1) - v') for v' (zero-delay feedback). */
    float solveCharge (float v, float a, float g) const
    {
        const float k = rectifierGain;
        float x = v;

        for (int it = 0; it < 4; ++it)
        {
            const float e  = a * std::exp (-ln10Over20 * x);
            const float f  = x - v - g * (k * (e - 1.0f) - x);
            const float df = 1.0f + g * (k * ln10Over20 * e + 1.0f);
            x -= f / df;
        }

        return std::max (x, v);
    }

    /** Analog colour: VCA 2nd harmonic that grows with gain reduction, plus a soft,
        slightly asymmetric output stage. Only the added harmonics are DC-blocked and
        blended in, so the clean signal is never phase-shifted. */
    float analogStage (float x, float vcaColour, int ch)
    {
        constexpr float drive = 0.4f;
        constexpr float bias  = 0.15f;
        static const float tb   = std::tanh (drive * bias);
        static const float norm = 1.0f / (drive * (1.0f - tb * tb));

        const float shaped    = (std::tanh (drive * (x + bias)) - tb) * norm;
        const float harmonics = (shaped - x) + vcaColour * x * x;

        const float blocked = harmonics - dcPrevIn[ch] + dcCoef * dcState[ch];
        dcPrevIn[ch] = harmonics;
        dcState[ch]  = blocked;

        return x + analogSmoothed * blocked;
    }

    //==============================================================================
    float sampleRate    = 44100.0f;
    bool  settingsValid = false;

    float rectifierGain = 20.0f;
    float thresholdLin  = 0.3f, invThreshold = 3.0f;
    float attackCoef = 0, releaseCoef = 0, fastCoef = 0, slowCoef = 0, bypassCoef = 0;
    bool  autoRelease = true, compIn = true;
    float currentHpfHz = 0.0f;
    Biquad hpf[2];

    float vSingle = 0, vFast = 0, vSlow = 0;   // gain reduction "capacitor voltages" in dB

    float smoothCoef = 0, dcCoef = 0.999f;
    float makeupSmoothed = 1, mixSmoothed = 1, analogSmoothed = 0;
    float dcState[2] {}, dcPrevIn[2] {};

    Targets target;
};
