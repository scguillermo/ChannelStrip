// =============================================================================
//  DspTests.cpp — pruebas numéricas del núcleo DSP (no requieren JUCE).
//  Compilar:  c++ -std=c++17 -O2 -I../Source Tests/DspTests.cpp -o dsp_tests
//  o con CMake:  cmake -B build -DCS_BUILD_TESTS=ON && cmake --build build --target DspTests
// =============================================================================
#include "dsp/Preamp.h"
#include "dsp/Equalizer.h"
#include "dsp/Compressor.h"
#include "dsp/Saturator.h"
#include "dsp/Loudness.h"
#include "dsp/Utility.h"
#include "dsp/Dynamics.h"
#include "dsp/Limiter.h"
#include "dsp/MatchEq.h"
#include <chrono>

#include <cstdio>
#include <vector>
#include <string>

using namespace cs;

static int failures = 0, checks = 0;

static void expectNear (const std::string& what, double actual, double expected, double tol)
{
    ++checks;
    const bool ok = std::abs (actual - expected) <= tol;
    if (! ok) ++failures;
    std::printf ("[%s] %-58s actual=%9.3f  esperado=%9.3f ±%.3f\n",
                 ok ? " OK " : "FAIL", what.c_str(), actual, expected, tol);
}

static void expectTrue (const std::string& what, bool cond)
{
    ++checks;
    if (! cond) ++failures;
    std::printf ("[%s] %s\n", cond ? " OK " : "FAIL", what.c_str());
}

// Buffer estéreo simple
struct Stereo
{
    std::vector<float> l, r;
    explicit Stereo (int n) : l ((size_t) n, 0.0f), r ((size_t) n, 0.0f) {}
    float* ptrs[2];
    float* const* data() { ptrs[0] = l.data(); ptrs[1] = r.data(); return ptrs; }
    int size() const { return (int) l.size(); }
};

static void fillSine (Stereo& b, double freq, double sr, float amp)
{
    for (int i = 0; i < b.size(); ++i)
        b.l[(size_t) i] = b.r[(size_t) i] = amp * (float) std::sin (2.0 * kPi * freq * i / sr);
}

// Amplitud de un armónico via DFT (Goertzel simple) sobre la segunda mitad del buffer.
static double toneAmplitude (const std::vector<float>& x, double freq, double sr)
{
    const size_t start = x.size() / 2, n = x.size() - start;
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double ph = 2.0 * kPi * freq * (double) (start + i) / sr;
        re += x[start + i] * std::cos (ph);
        im += x[start + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) n;
}

static double toDb (double g) { return 20.0 * std::log10 (std::max (g, 1e-12)); }

// -----------------------------------------------------------------------------
static void testPreamp (double sr)
{
    std::printf ("\n--- Preamp @ %.0f Hz ---\n", sr);

    {   // Ganancia +6 dB
        Preamp p; Preamp::Params pp; pp.gainDb = 6.0f;
        p.setParams (pp); p.prepare (sr);
        Stereo b ((int) sr); fillSine (b, 1000, sr, 0.25f);
        p.process (b.data(), 2, b.size());
        expectNear ("Ganancia +6 dB a 1 kHz (dB)", toDb (toneAmplitude (b.l, 1000, sr) / 0.25), 6.0, 0.05);
    }
    {   // Polaridad invertida
        Preamp p; Preamp::Params pp; pp.invert = true;
        p.setParams (pp); p.prepare (sr);
        Stereo b (1024);
        for (auto& v : b.l) v = 0.5f;
        for (auto& v : b.r) v = 0.5f;
        p.process (b.data(), 2, b.size());
        expectNear ("Polaridad invertida (DC 0.5 -> -0.5)", b.l.back(), -0.5, 1e-4);
    }
    {   // HPF a 100 Hz: -3 dB en el corte, ~-24 dB una octava... a 25 Hz (2 octavas) ~-24 dB
        Preamp p; Preamp::Params pp; pp.hpfHz = 100.0f;
        p.setParams (pp); p.prepare (sr);
        for (double f : { 100.0, 25.0, 1000.0 })
        {
            p.reset();
            Stereo b ((int) sr); fillSine (b, f, sr, 0.5f);
            p.process (b.data(), 2, b.size());
            const double db = toDb (toneAmplitude (b.l, f, sr) / 0.5);
            const double expected = 10.0 * std::log10 (1.0 / (1.0 + std::pow (100.0 / f, 4.0))); // Butterworth 2º orden
            expectNear ("HPF 100 Hz, tono de " + std::to_string ((int) f) + " Hz (dB)", db, expected, 0.15);
        }
    }
    {   // LPF a 5 kHz
        Preamp p; Preamp::Params pp; pp.lpfHz = 5000.0f;
        p.setParams (pp); p.prepare (sr);
        Stereo b ((int) sr); fillSine (b, 5000, sr, 0.5f);
        p.process (b.data(), 2, b.size());
        expectNear ("LPF 5 kHz, tono de 5 kHz (dB)", toDb (toneAmplitude (b.l, 5000, sr) / 0.5), -3.01, 0.25);
    }
}

// -----------------------------------------------------------------------------
static void testEqualizer (double sr)
{
    std::printf ("\n--- Ecualizador @ %.0f Hz ---\n", sr);

    Equalizer::Params ep;
    ep.bands[0] = { 100.0f,   6.0f, 0.7f };   // low shelf +6
    ep.bands[1] = { 400.0f,   0.0f, 1.0f };   // plano
    ep.bands[2] = { 2500.0f, -8.0f, 2.0f };   // campana -8
    ep.bands[3] = { 10000.0f, 0.0f, 0.7f };   // plano

    expectNear ("Respuesta teórica 20 Hz (shelf +6)",    Equalizer::responseDb (ep, 20, sr),   6.0, 0.5);
    expectNear ("Respuesta teórica 2.5 kHz (campana -8)", Equalizer::responseDb (ep, 2500, sr), -8.0, 0.1);
    expectNear ("Respuesta teórica 15 kHz (plano)",      Equalizer::responseDb (ep, 15000, sr), 0.0, 0.1);

    Equalizer eq; eq.setParams (ep); eq.prepare (sr);
    for (double f : { 30.0, 2500.0, 15000.0 })
    {
        eq.reset();
        Stereo b ((int) sr); fillSine (b, f, sr, 0.25f);
        eq.process (b.data(), 2, b.size());
        const double measured = toDb (toneAmplitude (b.r, f, sr) / 0.25);
        expectNear ("Procesado real coincide con curva a " + std::to_string ((int) f) + " Hz",
                    measured, Equalizer::responseDb (ep, f, sr), 0.05);
    }

    {   // Mover la ganancia en tiempo real no debe generar NaN ni picos
        Equalizer e2; e2.setParams (ep); e2.prepare (sr);
        Stereo b (4096); fillSine (b, 2500, sr, 0.25f);
        float peak = 0.0f; bool finite = true;
        for (int blk = 0; blk < 50; ++blk)
        {
            auto p2 = ep; p2.bands[2].gainDb = (blk % 2) ? 12.0f : -12.0f; p2.bands[2].freq = 500.0f + 200.0f * (float) blk;
            e2.setParams (p2);
            fillSine (b, 2500, sr, 0.25f);
            e2.process (b.data(), 2, 512);
            for (int i = 0; i < 512; ++i) { finite &= std::isfinite (b.l[(size_t) i]); peak = std::max (peak, std::abs (b.l[(size_t) i])); }
        }
        expectTrue ("Automatización rápida: salida finita", finite);
        expectTrue ("Automatización rápida: pico razonable (< 1.5)", peak < 1.5f);
    }
}

// -----------------------------------------------------------------------------
static void testCompressor (double sr)
{
    std::printf ("\n--- Compresor @ %.0f Hz ---\n", sr);

    // Curva estática: T=-20, R=4, sin rodilla. Entrada -8 dB (12 dB sobre umbral) -> salida -17 dB.
    expectNear ("Curva estática: -8 dB in, T-20 R4 -> out", Compressor::staticCurve (-8, -20, 4, 0), -17.0, 1e-4);
    expectNear ("Curva estática: bajo umbral sin cambios", Compressor::staticCurve (-30, -20, 4, 0), -30.0, 1e-4);

    // Continuidad de la rodilla en sus bordes
    const float k = 10.0f;
    expectNear ("Rodilla: continuidad borde inferior", Compressor::staticCurve (-25.0f, -20, 4, k), -25.0, 1e-3);
    expectNear ("Rodilla: continuidad borde superior", Compressor::staticCurve (-15.0f, -20, 4, k), -20.0 + 5.0 / 4.0, 1e-3);

    // Proceso en régimen permanente con tono de pico -8 dBFS
    Compressor::Params cp;
    cp.thresholdDb = -20.0f; cp.ratio = 4.0f; cp.kneeDb = 0.0f; cp.attackMs = 1.0f; cp.releaseMs = 50.0f; cp.makeupDb = 0.0f;
    const float amp = dbToGain (-8.0f);
    {   // procesado en bloques de 512, como en un DAW
        Compressor c2; c2.setParams (cp); c2.prepare (sr);
        Stereo b2 ((int) sr); fillSine (b2, 1000, sr, amp);
        for (int s = 0; s < b2.size(); s += 512)
        {
            float* ptr[2] = { b2.l.data() + s, b2.r.data() + s };
            c2.process (ptr, 2, std::min (512, b2.size() - s));
        }
        // Detector de pico con release de 50 ms: el GR oscila poco alrededor de -9 dB
        expectNear ("GR en régimen permanente (dB)", c2.getLastGainReductionDb(), -9.0, 0.6);
        const double outDb = toDb (toneAmplitude (b2.l, 1000, sr));
        expectNear ("Nivel de salida del tono (dBFS)", outDb, -17.0, 0.8);
    }

    {   // Mix 0% = transparente
        Compressor c3; auto p3 = cp; p3.mix = 0.0f;
        c3.setParams (p3); c3.prepare (sr);
        Stereo b3 (8192); fillSine (b3, 1000, sr, amp);
        auto ref = b3.l;
        c3.process (b3.data(), 2, b3.size());
        double maxDiff = 0; for (size_t i = 0; i < ref.size(); ++i) maxDiff = std::max (maxDiff, (double) std::abs (ref[i] - b3.l[i]));
        expectNear ("Mix 0%: señal intacta (dif. máx.)", maxDiff, 0.0, 1e-6);
    }

    {   // Tiempo de ataque: escalón de 0 a -0 dBFS, T=-30, R=inf aprox; tras 1 constante de tiempo ~63%
        Compressor c4; Compressor::Params p4; p4.thresholdDb = -30; p4.ratio = 20; p4.kneeDb = 0; p4.attackMs = 10; p4.releaseMs = 200;
        c4.setParams (p4); c4.prepare (sr);
        const int n = (int) (0.010 * sr);
        Stereo b4 (n);
        for (auto& v : b4.l) v = 1.0f;
        for (auto& v : b4.r) v = 1.0f;
        c4.process (b4.data(), 2, n);
        const double finalTargetDb = Compressor::staticCurve (0, -30, 20, 0); // -28.5 dB de GR
        const double grAfterTau = toDb (b4.l.back());
        expectNear ("Ataque 10 ms: ~63% del GR tras 10 ms (dB)", grAfterTau, finalTargetDb * 0.632, 0.5);
    }
}

// -----------------------------------------------------------------------------
static void testSaturator (double sr)
{
    std::printf ("\n--- Saturador @ %.0f Hz (simula dominio sobremuestreado) ---\n", sr);

    const char* names[] = { "Cinta", "Válvula", "Transistor" };
    for (int t = 0; t < 3; ++t)
    {
        Saturator s; Saturator::Params sp; sp.type = (Saturator::Type) t; sp.driveDb = 18.0f;
        s.setParams (sp); s.prepare (sr);

        // Señal de referencia (-12 dBFS): la compensación mantiene el nivel con drive alto
        Stereo b ((int) sr); fillSine (b, 1000, sr, 0.25f);
        s.process (b.data(), 2, b.size());
        expectNear (std::string ("Nivel a -12 dBFS con drive 18 dB, ") + names[t] + " (dB)",
                    toDb (toneAmplitude (b.l, 1000, sr) / 0.25), 0.0, 1.5);

        // Drive 0 dB: prácticamente transparente para señales bajas
        Saturator s0; Saturator::Params p0 = sp; p0.driveDb = 0.0f;
        s0.setParams (p0); s0.prepare (sr);
        Stereo b0 ((int) sr); fillSine (b0, 1000, sr, 0.01f);
        s0.process (b0.data(), 2, b0.size());
        expectNear (std::string ("Drive 0 dB, señal baja, ") + names[t] + " (dB)",
                    toDb (toneAmplitude (b0.l, 1000, sr) / 0.01), 0.0, 0.3);
    }

    // Armónicos: la cinta es simétrica (sin 2º armónico), la válvula no.
    auto harmonics = [&] (Saturator::Type t, double& h2, double& h3)
    {
        Saturator s; Saturator::Params sp; sp.type = t; sp.driveDb = 12.0f;
        s.setParams (sp); s.prepare (sr);
        Stereo b ((int) sr); fillSine (b, 1000, sr, 0.5f);
        s.process (b.data(), 2, b.size());
        const double h1 = toneAmplitude (b.l, 1000, sr);
        h2 = toDb (toneAmplitude (b.l, 2000, sr) / h1);
        h3 = toDb (toneAmplitude (b.l, 3000, sr) / h1);
    };

    double t2, t3, v2, v3;
    harmonics (Saturator::Type::Tape, t2, t3);
    harmonics (Saturator::Type::Tube, v2, v3);
    std::printf ("       Cinta:   H2 = %7.1f dB   H3 = %7.1f dB\n", t2, t3);
    std::printf ("       Válvula: H2 = %7.1f dB   H3 = %7.1f dB\n", v2, v3);
    expectTrue ("Cinta: 2º armónico despreciable (< -80 dB)", t2 < -80.0);
    expectTrue ("Cinta: 3º armónico presente (> -40 dB)",     t3 > -40.0);
    expectTrue ("Válvula: 2º armónico presente (> -40 dB)",   v2 > -40.0);

    {   // Señal enorme: salida acotada y finita
        Saturator s; Saturator::Params sp; sp.type = Saturator::Type::Transistor; sp.driveDb = 36.0f;
        s.setParams (sp); s.prepare (sr);
        Stereo b (8192); fillSine (b, 100, sr, 4.0f);
        s.process (b.data(), 2, b.size());
        float peak = 0; bool finite = true;
        for (float v : b.l) { peak = std::max (peak, std::abs (v)); finite &= std::isfinite (v); }
        expectTrue ("Transistor drive 36 dB con entrada +12 dBFS: finita y acotada", finite && peak < 1.0f);
    }
}

// -----------------------------------------------------------------------------
static void testFullChainSilence (double sr)
{
    std::printf ("\n--- Cadena completa con silencio / denormales @ %.0f Hz ---\n", sr);
    Preamp p; Equalizer e; Compressor c; Saturator s;
    Equalizer::Params ep;
    ep.bands[0] = { 80, 3, 0.7f }; ep.bands[1] = { 300, -2, 1 }; ep.bands[2] = { 3000, 4, 1.5f }; ep.bands[3] = { 12000, 2, 0.7f };
    p.prepare (sr); e.setParams (ep); e.prepare (sr); c.prepare (sr); s.prepare (sr * 4);
    Stereo b (2048);
    bool allZeroish = true, finite = true;
    for (int k = 0; k < 20; ++k)
    {
        std::fill (b.l.begin(), b.l.end(), 0.0f); std::fill (b.r.begin(), b.r.end(), 0.0f);
        p.process (b.data(), 2, b.size()); e.process (b.data(), 2, b.size());
        c.process (b.data(), 2, b.size()); s.process (b.data(), 2, b.size());
        for (float v : b.l) { finite &= std::isfinite (v); allZeroish &= std::abs (v) < 1e-9f; }
    }
    expectTrue ("Silencio entra -> silencio sale, sin NaN", finite && allZeroish);
}


// -----------------------------------------------------------------------------
static void testLoudness()
{
    std::printf ("\n--- Loudness BS.1770 ---\n");
    LoudnessMeter::KCoeffs sh, hp;
    LoudnessMeter::computeKWeighting (48000.0, sh, hp);
    // Coeficientes publicados en ITU-R BS.1770 para 48 kHz
    expectNear ("K pre-filtro b0 @48k", sh.b[0],  1.53512485958697, 1e-6);
    expectNear ("K pre-filtro b1 @48k", sh.b[1], -2.69169618940638, 1e-6);
    expectNear ("K pre-filtro a1 @48k", sh.a[1], -1.69065929318241, 1e-6);
    expectNear ("K pre-filtro a2 @48k", sh.a[2],  0.73248077421585, 1e-6);
    expectNear ("K RLB a1 @48k",        hp.a[1], -1.99004745483398, 1e-6);
    expectNear ("K RLB a2 @48k",        hp.a[2],  0.99007225036621, 1e-6);

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        LoudnessMeter m; m.prepare (sr);
        const float amp = dbToGain (-23.0f);
        Stereo b (4096); double ph = 0;
        for (int blk = 0; blk < (int) (sr * 10 / 4096); ++blk)
        {
            for (int i = 0; i < 4096; ++i) { b.l[(size_t) i] = b.r[(size_t) i] = amp * (float) std::sin (ph); ph += 2 * kPi * 1000.0 / sr; }
            m.process (b.data(), 2, 4096);
        }
        const std::string s = " @" + std::to_string ((int) sr);
        expectNear ("Seno 1 kHz -23 dBFS estéreo: Momentary (LUFS)" + s, m.getMomentary(), -23.0, 0.1);
        expectNear ("Seno 1 kHz -23 dBFS estéreo: Short-term (LUFS)" + s, m.getShortTerm(), -23.0, 0.1);
        expectNear ("Seno 1 kHz -23 dBFS estéreo: Integrated (LUFS)" + s, m.getIntegrated(), -23.0, 0.1);
    }

    {   // Compuerta: 10 s a -23 + 10 s de silencio -> integrado sigue en -23 (el silencio no cuenta)
        const double sr = 48000; LoudnessMeter m; m.prepare (sr);
        Stereo b (4800); double ph = 0; const float amp = dbToGain (-23.0f);
        for (int blk = 0; blk < 200; ++blk)
        {
            const bool loud = blk < 100;
            for (int i = 0; i < 4800; ++i) { float v = loud ? amp * (float) std::sin (ph) : 0.0f; b.l[(size_t) i] = b.r[(size_t) i] = v; ph += 2 * kPi * 1000.0 / sr; }
            m.process (b.data(), 2, 4800);
        }
        expectNear ("Compuerta absoluta ignora silencio (Integrated)", m.getIntegrated(), -23.0, 0.15);
        m.requestIntegratedReset(); m.process (b.data(), 2, 16);
        expectTrue ("Reinicio del integrado", m.getIntegrated() <= LoudnessMeter::kSilence + 0.1f);
    }
}

// -----------------------------------------------------------------------------
static void testCompressorExtras (double sr)
{
    std::printf ("\n--- Compresor: sidechain, listen, RMS @ %.0f Hz ---\n", sr);
    Compressor::Params cp; cp.thresholdDb = -30; cp.ratio = 10; cp.kneeDb = 0; cp.attackMs = 1; cp.releaseMs = 50;

    {   // Key externo fuerte comprime una señal débil que por sí sola no superaría el umbral
        Compressor c; c.setParams (cp); c.prepare (sr);
        Stereo prog ((int) sr), key ((int) sr);
        fillSine (prog, 1000, sr, dbToGain (-40.0f));
        fillSine (key, 100, sr, dbToGain (-6.0f));
        c.process (prog.data(), 2, prog.size(), key.data(), 2);
        expectTrue ("Sidechain externo provoca reducción de ganancia", c.getLastGainReductionDb() < -15.0f);
        const double out = toDb (toneAmplitude (prog.l, 1000, sr));
        expectTrue ("La señal de programa queda atenuada por el key", out < -55.0);
    }
    {   // Sin key, la misma señal débil no se toca
        Compressor c; c.setParams (cp); c.prepare (sr);
        Stereo prog ((int) sr); fillSine (prog, 1000, sr, dbToGain (-40.0f));
        c.process (prog.data(), 2, prog.size());
        expectNear ("Sin sidechain: señal bajo umbral intacta (dB)", toDb (toneAmplitude (prog.l, 1000, sr)), -40.0, 0.05);
    }
    {   // SC Listen con HPF: se oye el detector filtrado (100 Hz atenuado por HPF de 200 Hz)
        auto p = cp; p.listen = true; p.scHpfHz = 200.0f;
        Compressor c; c.setParams (p); c.prepare (sr);
        Stereo b ((int) sr); fillSine (b, 100, sr, 0.5f);
        c.process (b.data(), 2, b.size());
        const double expected = 10.0 * std::log10 (1.0 / (1.0 + std::pow (200.0 / 100.0, 4.0)));
        expectNear ("SC Listen + HPF 200 Hz: tono de 100 Hz (dB)", toDb (toneAmplitude (b.l, 100, sr) / 0.5), expected, 0.2);
    }
    {   // RMS: seno a -10 dBFS pico = -13 dB RMS. T=-20 R=4 -> GR = -(7)*(3/4) = -5.25 dB
        auto p = cp; p.rms = true; p.thresholdDb = -20; p.ratio = 4; p.attackMs = 5; p.releaseMs = 300;
        Compressor c; c.setParams (p); c.prepare (sr);
        Stereo b ((int) sr); fillSine (b, 1000, sr, dbToGain (-10.0f));
        for (int s = 0; s < b.size(); s += 512) { float* ptr[2] = { b.l.data() + s, b.r.data() + s }; c.process (ptr, 2, std::min (512, b.size() - s)); }
        expectNear ("Detección RMS: GR esperado (dB)", c.getLastGainReductionDb(), -5.25, 0.5);
    }
}

// -----------------------------------------------------------------------------
static void testUtility()
{
    std::printf ("\n--- Utilidades: M/S, retardo, anchura, cola ---\n");
    {
        Stereo b (1000); for (int i = 0; i < 1000; ++i) { b.l[(size_t) i] = std::sin (i * 0.01f); b.r[(size_t) i] = 0.3f * std::cos (i * 0.07f); }
        auto l0 = b.l, r0 = b.r;
        MidSide::encode (b.l.data(), b.r.data(), 1000);
        MidSide::decode (b.l.data(), b.r.data(), 1000);
        double err = 0; for (size_t i = 0; i < 1000; ++i) err = std::max (err, (double) std::abs (b.l[i] - l0[i]) + std::abs (b.r[i] - r0[i]));
        expectNear ("M/S ida y vuelta sin pérdida (error máx.)", err, 0.0, 1e-6);
    }
    {
        DelayLine d; d.prepare (1000, 2);
        Stereo b (512); b.l[0] = 1.0f; b.r[3] = 1.0f;
        d.process (b.data(), 2, 512, 100);
        expectTrue ("Retardo de 100 muestras (L)", b.l[100] == 1.0f && b.l[0] == 0.0f);
        expectTrue ("Retardo de 100 muestras (R)", b.r[103] == 1.0f);
    }
    {
        StereoWidth w; w.setWidth (0.0f); w.prepare (48000);
        Stereo b (256); for (int i = 0; i < 256; ++i) { b.l[(size_t) i] = 1.0f; b.r[(size_t) i] = -0.2f; }
        w.process (b.l.data(), b.r.data(), 256);
        expectNear ("Anchura 0 %: L = R (mono)", b.l[255] - b.r[255], 0.0, 1e-6);
        expectNear ("Anchura 0 %: conserva el canal Mid", b.l[255], 0.4, 1e-5);
    }
    {
        SpscRing<1024> q; float in[700], out[2000];
        for (int i = 0; i < 700; ++i) in[i] = (float) i;
        q.push (in, 700); q.push (in, 700);           // la segunda se recorta a 324
        const int n = q.pop (out, 2000);
        expectTrue ("Cola SPSC: no desborda y conserva orden", n == 1024 && out[699] == 699.0f && out[700] == 0.0f);
    }
}

// -----------------------------------------------------------------------------
// Pico verdadero de referencia: reconstrucción 16x con sinc largo (64 coeficientes).
static double referenceTruePeak (const std::vector<float>& x, size_t from)
{
    double peak = 0.0;
    for (size_t n = from + 32; n + 32 < x.size(); ++n)
        for (int ph = 0; ph < 16; ++ph)
        {
            const double pos = (double) n + ph / 16.0;
            double acc = 0.0;
            for (int k = -32; k < 32; ++k)
            {
                const double d = pos - (double) (n + (size_t) (k + 32) - 32);
                const double s = std::abs (d) < 1e-12 ? 1.0 : std::sin (kPi * d) / (kPi * d);
                const double w = 0.5 * (1.0 + std::cos (kPi * d / 33.0));
                acc += x[(size_t) ((long long) n + k)] * s * w;
            }
            peak = std::max (peak, std::abs (acc));
        }
    return peak;
}

static void testMatchedEq()
{
    std::printf ("\n--- EQ analógico (matched) vs digital ---\n");
    const double sr = 44100;
    struct C { FilterType t; double f, q, g; const char* n; };
    for (auto c : { C { FilterType::Peak, 16000, 1, 6, "Campana 16 kHz +6" }, C { FilterType::HighShelf, 12000, 0.707, 6, "Shelf agudos 12 kHz +6" },
                    C { FilterType::LowPass, 15000, 0.707, 0, "Paso bajo 15 kHz" }, C { FilterType::Peak, 1000, 1.5, -9, "Campana 1 kHz -9" } })
    {
        const auto m = BiquadCoeffs::makeMatched (c.t, sr, c.f, c.q, c.g);
        const auto r = BiquadCoeffs::make (c.t, sr, c.f, c.q, c.g);
        const auto h = BiquadCoeffs::analogPrototype (c.t, 2 * kPi * c.f / sr, c.q, c.g);
        double em = 0, er = 0;
        for (double f = 20; f < 20000; f *= 1.02)
        {
            const double a = 10 * std::log10 (BiquadCoeffs::analogMagSq (h, 2 * kPi * f / sr) + 1e-30);
            if (a < -40) continue;
            em = std::max (em, std::abs (20 * std::log10 (m.magnitudeAt (f, sr)) - a));
            er = std::max (er, std::abs (20 * std::log10 (r.magnitudeAt (f, sr)) - a));
        }
        std::printf ("       %-26s desviación máx.: analógico %.2f dB, digital %.2f dB\n", c.n, em, er);
        expectTrue (std::string (c.n) + ": analógico < 1 dB y nunca peor que digital", em < 1.0 && em <= er + 1e-3);
    }
    Equalizer::Params p; p.mode = 1; p.bands[2] = { 2000.0f, 6.0f, 1.0f };
    expectNear ("Modo analógico: ganancia exacta en el centro (dB)", Equalizer::responseDb (p, 2000, sr), 6.0, 0.05);
}

static void testDynamicEq (double sr)
{
    std::printf ("\n--- EQ dinámico @ %.0f Hz ---\n", sr);
    Equalizer::Params ep;
    ep.bands[2] = { 6000.0f, 0.0f, 2.0f, true, -30.0f, -9.0f };   // de-esser: -9 dB por encima de -30
    for (auto [amp, expected, name] : { std::tuple<float, double, const char*> { dbToGain (-6.0f), -9.0, "Sibilancia fuerte (-6 dBFS): -9 dB" },
                                        std::tuple<float, double, const char*> { dbToGain (-55.0f), 0.0, "Sibilancia débil (-55 dBFS): sin cambio" } })
    {
        Equalizer eq; eq.setParams (ep); eq.prepare (sr);
        Stereo b ((int) sr); fillSine (b, 6000, sr, amp);
        for (int s = 0; s < b.size(); s += 512) { float* ptr[2] = { b.l.data() + s, b.r.data() + s }; eq.process (ptr, 2, std::min (512, b.size() - s)); }
        expectNear (name, toDb (toneAmplitude (b.l, 6000, sr) / amp), expected, 0.6);
    }
    {   // Otra frecuencia no se ve afectada aunque la banda esté actuando
        Equalizer eq; eq.setParams (ep); eq.prepare (sr);
        Stereo b ((int) sr);
        for (int i = 0; i < b.size(); ++i) b.l[(size_t) i] = b.r[(size_t) i] = 0.5f * (float) std::sin (2 * kPi * 6000 * i / sr) + 0.1f * (float) std::sin (2 * kPi * 200 * i / sr);
        for (int s = 0; s < b.size(); s += 512) { float* ptr[2] = { b.l.data() + s, b.r.data() + s }; eq.process (ptr, 2, std::min (512, b.size() - s)); }
        expectNear ("EQ dinámico no toca 200 Hz (dB)", toDb (toneAmplitude (b.l, 200, sr) / 0.1), 0.0, 0.3);
        expectTrue ("Ganancia dinámica visible para la interfaz", eq.getDynamicGainDb (2) < -6.0f);
    }
}

static void testCompressorModels (double sr)
{
    std::printf ("\n--- Modelos de compresor @ %.0f Hz ---\n", sr);
    auto run = [&] (int model, bool autoRel, float amp, int ms, Compressor& c)
    {
        Compressor::Params p; p.thresholdDb = -30; p.ratio = 8; p.attackMs = 2; p.releaseMs = 80; p.model = model; p.autoRelease = autoRel;
        c.setParams (p);
        Stereo b ((int) (sr * ms / 1000)); fillSine (b, 1000, sr, amp);
        for (int s = 0; s < b.size(); s += 256) { float* ptr[2] = { b.l.data() + s, b.r.data() + s }; c.process (ptr, 2, std::min (256, b.size() - s)); }
        return b;
    };
    {
        Compressor clean, fet; clean.prepare (sr); fet.prepare (sr);
        auto bc = run (0, false, 0.5f, 1000, clean), bf = run (1, false, 0.5f, 1000, fet);
        const double h3c = toDb (toneAmplitude (bc.l, 3000, sr) / toneAmplitude (bc.l, 1000, sr));
        const double h3f = toDb (toneAmplitude (bf.l, 3000, sr) / toneAmplitude (bf.l, 1000, sr));
        std::printf ("       3er armónico: Limpio %.1f dB, FET %.1f dB\n", h3c, h3f);
        expectTrue ("FET añade armónicos al comprimir (>= 20 dB más que el Limpio)", h3f > h3c + 20.0);
    }
    {   // Opto: tras compresión larga, la recuperación es más lenta que tras una corta
        auto recoveryDb = [&] (int compressMs)
        {
            Compressor c; c.prepare (sr);
            run (2, false, 0.5f, compressMs, c);
            run (2, false, 0.0f, 400, c);                   // 400 ms de silencio
            return c.getLastGainReductionDb();
        };
        const float shortGr = recoveryDb (150), longGr = recoveryDb (4000);
        std::printf ("       GR restante tras 400 ms: compresión corta %.2f dB, larga %.2f dB\n", shortGr, longGr);
        expectTrue ("Opto: recupera más lento tras comprimir mucho tiempo", longGr < shortGr - 0.5f);
    }
    {
        Compressor c; c.prepare (sr);
        auto b = run (0, true, 0.5f, 1500, c);
        bool fin = true; for (float v : b.l) fin &= std::isfinite (v);
        expectNear ("Auto Release: GR en régimen permanente (dB)", c.getLastGainReductionDb(), Compressor::staticCurve (gainToDb (0.5f), -30, 8, 6) - gainToDb (0.5f), 1.0);
        expectTrue ("Auto Release: salida finita", fin);
    }
}

static void testGateAndTransient (double sr)
{
    std::printf ("\n--- Puerta, expansor y transient shaper @ %.0f Hz ---\n", sr);
    auto runGate = [&] (Gate::Params p, float amp)
    {
        Gate g; g.setParams (p); g.prepare (sr);
        Stereo b ((int) sr); fillSine (b, 1000, sr, amp);
        for (int s = 0; s < b.size(); s += 512) { float* ptr[2] = { b.l.data() + s, b.r.data() + s }; g.process (ptr, 2, std::min (512, b.size() - s)); }
        return toDb (toneAmplitude (b.l, 1000, sr) / amp);
    };
    Gate::Params gp; gp.thresholdDb = -40; gp.rangeDb = 30;
    expectNear ("Puerta: señal sobre el umbral pasa intacta (dB)", runGate (gp, dbToGain (-20)), 0.0, 0.1);
    expectNear ("Puerta: ruido bajo el umbral se atenúa el rango (dB)", runGate (gp, dbToGain (-60)), -30.0, 0.5);
    gp.expander = true;
    expectNear ("Expansor 1:2: 10 dB bajo el umbral -> -10 dB", runGate (gp, dbToGain (-50)), -10.0, 0.7);

    {   // Histéresis: abre a -40, no cierra hasta -44
        Gate::Params h; h.thresholdDb = -40; h.hysteresisDb = 6; h.rangeDb = 30; h.holdMs = 0;
        Gate g; g.setParams (h); g.prepare (sr);
        Stereo b ((int) sr);
        for (int i = 0; i < b.size(); ++i)
        {
            const float a = i < b.size() / 4 ? dbToGain (-30) : dbToGain (-43);   // abre, luego baja a -43
            b.l[(size_t) i] = b.r[(size_t) i] = a * (float) std::sin (2 * kPi * 1000 * i / sr);
        }
        for (int s = 0; s < b.size(); s += 512) { float* ptr[2] = { b.l.data() + s, b.r.data() + s }; g.process (ptr, 2, std::min (512, b.size() - s)); }
        expectNear ("Histéresis: a -43 dBFS sigue abierta (dB)", toDb (toneAmplitude (b.l, 1000, sr) / dbToGain (-43)), 0.0, 0.3);
    }

    // Transient shaper con golpes sintéticos (ataque instantáneo, caída exponencial)
    auto hits = [&] (float attack, float sustain, double& attackEnergy, double& tailEnergy)
    {
        TransientShaper ts; ts.setParams ({ attack, sustain }); ts.prepare (sr);
        Stereo b ((int) sr);
        const int period = (int) (sr * 0.25);
        for (int i = 0; i < b.size(); ++i)
        {
            const int k = i % period;
            const float env = std::exp (-(float) k / (float) (sr * 0.06));
            b.l[(size_t) i] = b.r[(size_t) i] = 0.5f * env * (float) std::sin (2 * kPi * 180 * i / sr);
        }
        ts.process (b.data(), 2, b.size());
        attackEnergy = tailEnergy = 0;
        for (int i = period; i < b.size(); ++i)
        {
            const int k = i % period;
            const double v = (double) b.l[(size_t) i] * b.l[(size_t) i];
            if (k < (int) (sr * 0.008)) attackEnergy += v; else if (k > (int) (sr * 0.08)) tailEnergy += v;
        }
    };
    double a0, t0, a1, t1, a2, t2;
    hits (0, 0, a0, t0); hits (1, 0, a1, t1); hits (0, 1, a2, t2);
    std::printf ("       Ataque +100%%: ataque %+.1f dB, cola %+.1f dB | Sustain +100%%: ataque %+.1f dB, cola %+.1f dB\n",
                 10 * std::log10 (a1 / a0), 10 * std::log10 (t1 / t0), 10 * std::log10 (a2 / a0), 10 * std::log10 (t2 / t0));
    expectTrue ("Transient: Attack +100% realza el ataque más que la cola", 10 * std::log10 (a1 / a0) > 2.0 && 10 * std::log10 (a1 / a0) > 10 * std::log10 (t1 / t0) + 1.5);
    expectTrue ("Transient: Sustain +100% realza la cola más que el ataque", 10 * std::log10 (t2 / t0) > 2.0 && 10 * std::log10 (t2 / t0) > 10 * std::log10 (a2 / a0) + 1.5);
}

static void testLimiter (double sr)
{
    std::printf ("\n--- Limitador True Peak @ %.0f Hz ---\n", sr);
    {   // Música sintética muy fuerte + picos aleatorios: ninguna muestra supera el techo
        Limiter lim; Limiter::Params p; p.ceilingDb = -1.0f; p.inputDb = 12.0f; lim.setParams (p); lim.prepare (sr);
        Stereo b ((int) sr * 2);
        uint32_t seed = 1;
        for (int i = 0; i < b.size(); ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            const float noise = ((float) (seed >> 8) / 16777216.0f) * 2.0f - 1.0f;
            float v = 0.3f * (float) std::sin (2 * kPi * 55 * i / sr) + 0.2f * noise;
            if (i % 9973 == 0) v = 1.0f;
            b.l[(size_t) i] = v; b.r[(size_t) i] = -0.8f * v;
        }
        for (int s = 0; s < b.size(); s += 333) { float* ptr[2] = { b.l.data() + s, b.r.data() + s }; lim.process (ptr, 2, std::min (333, b.size() - s)); }
        float pk = 0; for (size_t i = 0; i < b.l.size(); ++i) pk = std::max ({ pk, std::abs (b.l[i]), std::abs (b.r[i]) });
        expectTrue ("Ninguna muestra supera el techo de -1 dBFS (+12 dB de entrada)", pk <= dbToGain (-1.0f) + 1e-6f);
        expectTrue ("El limitador reporta reducción de ganancia", lim.getLastGainReductionDb() < -3.0f);
    }
    {   // Latencia: un impulso pequeño (no limitado) sale exactamente en getLatencySamples()
        Limiter lim; lim.prepare (sr);
        Stereo b (4096); b.l[100] = b.r[100] = 0.1f;
        lim.process (b.data(), 2, 4096);
        int at = -1; for (int i = 0; i < 4096; ++i) if (std::abs (b.l[(size_t) i] - 0.1f) < 1e-6f) at = i;
        expectNear ("Latencia del limitador (muestras)", at - 100, lim.getLatencySamples(), 0.0);
    }
    {   // Pico entre muestras: seno a fs/4 con fase 45° (muestras a 0.707, pico real 1.0)
        auto tpOut = [&] (bool truePeak)
        {
            Limiter lim; Limiter::Params p; p.ceilingDb = -1.0f; p.truePeak = truePeak; p.inputDb = 3.0f;
            lim.setParams (p); lim.prepare (sr);
            Stereo b (16384);
            for (int i = 0; i < b.size(); ++i) b.l[(size_t) i] = b.r[(size_t) i] = (float) std::sin (kPi * 0.5 * i + kPi * 0.25);
            lim.process (b.data(), 2, b.size());
            return 20.0 * std::log10 (referenceTruePeak (b.l, 8000));
        };
        const double on = tpOut (true), off = tpOut (false);
        std::printf ("       Pico verdadero de salida: True Peak ON %.2f dBTP, OFF %.2f dBTP (techo -1)\n", on, off);
        expectTrue ("True Peak ON mantiene el pico real cerca del techo (<= -0.6 dBTP)", on <= -0.6);
        expectTrue ("Sin True Peak el pico real se pasa (demuestra la diferencia)", off > on + 1.5);
    }
}

static void testBassMonoCorrelation (double sr)
{
    std::printf ("\n--- Bass Mono y correlación @ %.0f Hz ---\n", sr);
    auto sideTone = [&] (double f, float cutoff)
    {
        BassMono bm; bm.prepare (sr); bm.setFrequency (cutoff);
        Stereo b ((int) sr);
        for (int i = 0; i < b.size(); ++i) { const float v = 0.3f * (float) std::sin (2 * kPi * f * i / sr); b.l[(size_t) i] = v; b.r[(size_t) i] = -v; }
        bm.process (b.l.data(), b.r.data(), b.size());
        return toDb (toneAmplitude (b.l, f, sr) / 0.3);
    };
    expectTrue ("Bass Mono 150 Hz: graves estéreo a 40 Hz eliminados (< -20 dB)", sideTone (40, 150) < -20.0);
    expectNear ("Bass Mono 150 Hz: estéreo a 2 kHz intacto (dB)", sideTone (2000, 150), 0.0, 0.1);
    {
        BassMono bm; bm.prepare (sr); bm.setFrequency (150);
        Stereo b ((int) sr); fillSine (b, 40, sr, 0.3f);   // graves mono no se tocan
        bm.process (b.l.data(), b.r.data(), b.size());
        expectNear ("Bass Mono: graves en el centro intactos (dB)", toDb (toneAmplitude (b.l, 40, sr) / 0.3), 0.0, 0.05);
    }
    auto corr = [&] (int mode)
    {
        CorrelationMeter cm; cm.prepare (sr);
        Stereo b ((int) sr); uint32_t s1 = 3, s2 = 99;
        for (int i = 0; i < b.size(); ++i)
        {
            s1 = s1 * 1664525u + 1013904223u; s2 = s2 * 22695477u + 1u;
            const float a = ((float) (s1 >> 8) / 16777216.0f) - 0.5f, c = ((float) (s2 >> 8) / 16777216.0f) - 0.5f;
            b.l[(size_t) i] = a; b.r[(size_t) i] = mode == 0 ? a : mode == 1 ? -a : c;
        }
        cm.process (b.l.data(), b.r.data(), b.size());
        return cm.get();
    };
    expectNear ("Correlación: señal mono = +1", corr (0), 1.0, 0.01);
    expectNear ("Correlación: polaridad invertida = -1", corr (1), -1.0, 0.01);
    expectNear ("Correlación: canales independientes ~ 0", corr (2), 0.0, 0.1);
}

static void testMatchEq()
{
    std::printf ("\n--- Match EQ ---\n");
    const double sr = 48000;
    Equalizer::Params truth; truth.mode = 1;
    truth.bands[0] = { 120.0f, 4.0f, 0.707f };
    truth.bands[1] = { 450.0f, -2.5f, 1.2f };
    truth.bands[2] = { 3200.0f, -3.5f, 1.6f };
    truth.bands[3] = { 9000.0f, 2.5f, 0.707f };

    const auto g = MatchEq::grid();
    std::vector<float> track (g.size()), ref (g.size());
    for (size_t i = 0; i < g.size(); ++i)
    {
        track[i] = -20.0f - 3.0f * (float) std::log2 (g[i] / 1000.0);                         // pista: pendiente rosa
        ref[i] = track[i] + Equalizer::responseDb (truth, g[i], sr) + 5.0f;                   // + 5 dB de volumen
    }
    const auto target = MatchEq::computeTarget (ref, track, 1.0f);
    const auto t0 = std::chrono::steady_clock::now();
    const auto fitted = MatchEq::fit (target, sr, 1);
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();

    double err = 0.0, ref0 = 0.0; int cnt = 0;
    double meanTruth = 0.0;
    for (size_t i = 0; i < g.size(); ++i) if (g[i] >= 100 && g[i] <= 8000) { meanTruth += Equalizer::responseDb (truth, g[i], sr); ++cnt; }
    meanTruth /= cnt; cnt = 0;
    for (size_t i = 0; i < g.size(); ++i)
        if (g[i] >= 40 && g[i] <= 12000)
        {
            const double want = Equalizer::responseDb (truth, g[i], sr) - meanTruth;
            const double got  = Equalizer::responseDb (fitted, g[i], sr);
            err += (got - want) * (got - want); ref0 += want * want; ++cnt;
        }
    const double rms = std::sqrt (err / cnt);
    std::printf ("       Ajuste en %.0f ms. Error RMS %.2f dB (curva objetivo RMS %.2f dB)\n", ms, rms, std::sqrt (ref0 / cnt));
    for (int b = 0; b < 4; ++b)
        std::printf ("       Banda %d: %.0f Hz  %+.1f dB  Q %.2f\n", b + 1, fitted.bands[(size_t) b].freq, fitted.bands[(size_t) b].gainDb, fitted.bands[(size_t) b].q);
    expectTrue ("Match EQ reproduce la curva de diferencia (error RMS < 0.6 dB)", rms < 0.6);
    expectTrue ("Match EQ ignora la diferencia de volumen", std::abs (Equalizer::responseDb (fitted, 1000, sr)) < 3.0f);
    expectTrue ("Match EQ calcula en menos de 1,5 s", ms < 1500.0);
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        testPreamp (sr);
        testEqualizer (sr);
        testCompressor (sr);
        testSaturator (sr * 4.0); // el saturador corre a 4x en el plugin
        testFullChainSilence (sr);
        testCompressorExtras (sr);
        testDynamicEq (sr);
        testCompressorModels (sr);
        testGateAndTransient (sr);
        testLimiter (sr);
        testBassMonoCorrelation (sr);
    }
    testMatchedEq();
    testMatchEq();
    testLoudness();
    testUtility();

    std::printf ("\n==== %d/%d comprobaciones correctas ====\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
