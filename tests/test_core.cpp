// Pruebas del núcleo de audio de TAPDAW (sin JUCE).  Compilar:
//   g++ -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined -I../Source/Core test_core.cpp -o test_core
#include "EngineCore.h"
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace tap;

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf("  FALLO: %s  (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } } while (0)

static bool finiteAndBounded (const std::vector<float>& v, float limit)
{
    for (float x : v) if (!(x == x) || std::abs (x) > limit) return false;
    return true;
}
static double energy (const std::vector<float>& v, size_t a, size_t b)
{
    double e = 0; for (size_t i = a; i < b && i < v.size(); ++i) e += (double) v[i] * v[i]; return e;
}

static void testEffects()
{
    std::printf("[efectos]\n");
    const double sr = 44100.0;

    for (int k = 1; k < (int) EffectKind::Count; ++k)
    {
        auto fx = createEffect ((EffectKind) k, sr);
        CHECK (fx != nullptr, "createEffect");
        const auto& info = effectInfo ((EffectKind) k);

        // Con distintos valores de parámetros (mínimo, defecto, máximo)
        for (int variant = 0; variant < 3; ++variant)
        {
            for (int p = 0; p < info.numParams; ++p)
                fx->set (p, variant == 0 ? 0.0f : (variant == 1 ? info.defaults[p] : 1.0f));

            fx->prepare (sr);
            std::vector<float> l (4410), r (4410);
            double phase = 0;
            float maxOut = 0; bool ok = true; double e = 0;

            for (int block = 0; block < 40; ++block)
            {
                for (size_t i = 0; i < l.size(); ++i) { l[i] = r[i] = (block < 20) ? 0.5f * (float) std::sin (phase) : 0.0f; phase += 2 * 3.14159265 * 440.0 / sr; }
                fx->process (l.data(), r.data(), (int) l.size(), 120.0);
                for (size_t i = 0; i < l.size(); ++i)
                {
                    if (!(l[i] == l[i]) || !(r[i] == r[i])) ok = false;
                    maxOut = std::max ({ maxOut, std::abs (l[i]), std::abs (r[i]) });
                    e += l[i] * l[i];
                }
            }
            char msg[160];
            std::snprintf (msg, sizeof msg, "%s variante %d: valores no finitos", info.name, variant);
            CHECK (ok, msg);
            std::snprintf (msg, sizeof msg, "%s variante %d: nivel excesivo (%.2f)", info.name, variant, maxOut);
            CHECK (maxOut < 40.0f, msg);
            if (variant == 1) { std::snprintf (msg, sizeof msg, "%s: sin señal con valores por defecto", info.name); CHECK (e > 1.0e-3, msg); }
            if (variant == 1) std::printf("  %-12s nivel max con valores por defecto: %.3f\n", info.name, maxOut);
        }
    }

    // El delay debe repetir la señal tras el tiempo configurado (1/8 de nota a 120 bpm = 0.25 s)
    auto d = createEffect (EffectKind::Delay, sr);
    d->set (0, 0.3f);   // índice 2 -> 0.375 beats  (0.3*7.999 = 2.39 -> 2)
    d->set (1, 0.0f); d->set (2, 1.0f); d->set (3, 1.0f);
    std::vector<float> l (44100, 0.0f), r (44100, 0.0f);
    l[0] = r[0] = 1.0f;
    d->process (l.data(), r.data(), (int) l.size(), 120.0);
    const double expect = 0.375 * 0.5 * sr;     // beats * (60/120) * sr
    size_t peakIdx = 1; for (size_t i = 1; i < l.size(); ++i) if (std::abs (l[i]) > std::abs (l[peakIdx])) peakIdx = i;
    std::printf("  delay: eco en la muestra %zu (esperado ~%.0f)\n", peakIdx, expect);
    CHECK (std::abs ((double) peakIdx - expect) < 40.0, "posición del eco del delay");
}

static void testInstrument()
{
    std::printf("[instrumentos]\n");
    const double sr = 44100.0;
    Instrument ins; ins.prepare (sr);
    InstrumentState st;

    for (int wave = 0; wave < 4; ++wave)
    {
        st.wave.store (wave);
        ins.prepare (sr);
        ins.noteOn (69, 100, (int) (0.2 * sr), 0, false);
        std::vector<float> l (44100, 0.0f), r (44100, 0.0f);
        ins.render (l.data(), r.data(), (int) l.size(), st);
        CHECK (finiteAndBounded (l, 2.0f), "sintetizador finito");
        const double e1 = energy (l, 0, 8000), e2 = energy (l, 40000, 44100);
        std::printf("  onda %d: energía inicial %.3f, final %.6f\n", wave, e1, e2);
        CHECK (e1 > 0.01, "el sintetizador suena");
        CHECK (e2 < e1 * 0.001, "el sintetizador se apaga tras soltar la nota");
    }

    for (int p : { 36, 38, 42, 46, 39, 41, 45, 37 })
    {
        ins.prepare (sr);
        ins.noteOn (p, 110, 1, 0, true);
        std::vector<float> l (44100, 0.0f), r (44100, 0.0f);
        ins.render (l.data(), r.data(), (int) l.size(), st);
        const double e = energy (l, 0, 20000);
        std::printf("  batería nota %d: energía %.3f\n", p, e);
        CHECK (finiteAndBounded (l, 3.0f), "batería finita");
        CHECK (e > 0.001, "la batería suena");
    }

    // 40 notas simultáneas no deben romper nada (robo de voces)
    ins.prepare (sr);
    for (int i = 0; i < 40; ++i) ins.noteOn (40 + i, 127, 10000, i, false);
    std::vector<float> l (2048, 0.0f), r (2048, 0.0f);
    ins.render (l.data(), r.data(), 2048, st);
    CHECK (finiteAndBounded (l, 20.0f), "polifonía extrema finita");
}

static std::unique_ptr<SampleCore> makeSample (double rate, double seconds, double freq)
{
    auto s = std::make_unique<SampleCore>();
    s->rate = rate; s->frames = (int64_t) (rate * seconds);
    s->pcm.resize ((size_t) s->frames * 2);
    for (int64_t i = 0; i < s->frames; ++i)
    {
        const auto v = (int16_t) (16000.0 * std::sin (2.0 * 3.14159265 * freq * (double) i / rate));
        s->pcm[(size_t) i * 2] = v; s->pcm[(size_t) i * 2 + 1] = v;
    }
    return s;
}

static std::vector<float> render (EngineCore& e, int totalSamples, int block)
{
    std::vector<float> out ((size_t) totalSamples * 2);
    std::vector<float> l ((size_t) block), r ((size_t) block);
    int done = 0;
    while (done < totalSamples)
    {
        const int n = std::min (block, totalSamples - done);
        e.renderBlock (l.data(), r.data(), n);
        for (int i = 0; i < n; ++i) { out[(size_t) (done + i) * 2] = l[(size_t) i]; out[(size_t) (done + i) * 2 + 1] = r[(size_t) i]; }
        done += n;
    }
    return out;
}
static std::vector<float> left (const std::vector<float>& st) { std::vector<float> v (st.size() / 2); for (size_t i = 0; i < v.size(); ++i) v[i] = st[i * 2]; return v; }

static void testEngine()
{
    std::printf("[motor]\n");
    const double sr = 44100.0;

    // 1) Patrón: una nota en el pulso 1, patrón de 4 pulsos, clip de 8 pulsos (se repite) a 120 bpm.
    {
        EngineCore e; e.setSampleRate (sr); e.bpm.store (120.0);
        Arrangement a; PatternRT p; p.lengthBeats = 4.0; p.notes.push_back ({ 1.0, 0.5, 69, 100 });
        a.patterns.push_back (p);
        ClipRT c; c.track = 1; c.startBeat = 0.0; c.lengthBeats = 8.0; c.pattern = 0; a.clips.push_back (c);
        e.publish (a);
        e.playing.store (true);
        const int total = (int) (5.0 * sr);
        auto out = left (render (e, total, 333));      // bloques de tamaño raro a propósito
        CHECK (finiteAndBounded (out, 1.0f), "salida finita y limitada");
        size_t first = 0; while (first < out.size() && std::abs (out[first]) < 1.0e-6f) ++first;
        const double expectFirst = 1.0 * 0.5 * sr;   // 22050
        std::printf("  primera nota en la muestra %zu (esperada %.0f)\n", first, expectFirst);
        CHECK (std::abs ((double) first - expectFirst) <= 3.0, "la nota empieza en su sitio exacto");
        const double eLoop = energy (out, (size_t) (5 * 22050), (size_t) (5 * 22050 + 8000));
        const double eGap  = energy (out, (size_t) (3 * 22050), (size_t) (3 * 22050 + 8000));
        std::printf("  energía en la repetición (pulso 5): %.3f, en un hueco (pulso 3): %.6f\n", eLoop, eGap);
        CHECK (eLoop > 0.01, "el patrón se repite dentro del clip");
        CHECK (eGap < 1.0e-6, "silencio entre notas");
        // El clip termina en el pulso 8: no debe haber nota en el pulso 9 (muestra 9*22050 > total, comprobamos pulso 8..)
    }

    // 2) Clip de audio + mute/solo/pan
    {
        EngineCore e; e.setSampleRate (sr);
        auto s = makeSample (22050.0, 1.0, 440.0);       // frecuencia de muestreo distinta a propósito
        Arrangement a; ClipRT c; c.track = 0; c.startBeat = 0.0; c.sample = s.get(); a.clips.push_back (c);
        e.publish (a);
        e.playing.store (true);
        auto st = render (e, (int) sr, 512);
        auto lft = left (st);
        CHECK (energy (lft, 1000, 20000) > 1.0, "el clip de audio suena (remuestreado)");

        e.tracks[0].pan.store (1.0f);       // todo a la derecha
        e.seekBeats (0.0);
        auto st2 = render (e, 20000, 512);
        double eL = 0, eR = 0; for (size_t i = 0; i < st2.size() / 2; ++i) { eL += st2[i*2]*st2[i*2]; eR += st2[i*2+1]*st2[i*2+1]; }
        std::printf("  pan derecha: energía L=%.4f R=%.4f\n", eL, eR);
        CHECK (eL < eR * 1.0e-3, "pan a la derecha silencia la izquierda");

        e.tracks[0].mute.store (true); e.seekBeats (0.0);
        auto st3 = render (e, 20000, 512);
        CHECK (energy (left (st3), 0, 20000) < 1.0e-9, "mute silencia la pista");
        e.tracks[0].mute.store (false); e.tracks[1].solo.store (true); e.seekBeats (0.0);
        auto st4 = render (e, 20000, 512);
        CHECK (energy (left (st4), 0, 20000) < 1.0e-9, "solo en otra pista silencia esta");
    }

    // 3) Efectos en la pista: reverb deja cola tras parar el transporte; el master no rompe nada
    {
        EngineCore e; e.setSampleRate (sr);
        Arrangement a; PatternRT p; p.lengthBeats = 4.0; p.notes.push_back ({ 0.0, 1.0, 60, 127 });
        a.patterns.push_back (p); ClipRT c; c.track = 2; c.lengthBeats = 4.0; c.pattern = 0; a.clips.push_back (c); e.publish (a);
        Effect* rv = e.setEffect (2, 0, EffectKind::Reverb);
        CHECK (rv != nullptr, "setEffect devuelve el efecto");
        rv->set (0, 1.0f); rv->set (3, 0.6f);
        e.setEffect (-1, 0, EffectKind::Compressor);
        e.setEffect (-1, 1, EffectKind::EQ);
        e.playing.store (true);
        auto st = render (e, (int) (0.6 * sr), 512);      // ~1.2 pulsos
        e.playing.store (false);
        auto tail = left (render (e, (int) (1.5 * sr), 512));
        CHECK (finiteAndBounded (tail, 1.0f), "cola finita");
        const double eTail = energy (tail, (size_t) (0.5 * sr), (size_t) (1.0 * sr));
        std::printf("  energía de la cola de reverb 0.5-1.0 s tras parar: %.5f\n", eTail);
        CHECK (eTail > 1.0e-5, "la reverb deja cola después de parar");

        // cambiar y quitar efectos mientras suena
        for (int k = 0; k < 30; ++k)
        {
            e.setEffect (2, 1, (EffectKind) (1 + k % 7));
            e.setEffect (2, 0, k % 2 ? EffectKind::None : EffectKind::Delay);
            auto o = render (e, 700, 256);
            CHECK (finiteAndBounded (o, 1.0f), "cambiar efectos en caliente");
        }
    }

    // 4) audition con el transporte parado, batería
    {
        EngineCore e; e.setSampleRate (sr);
        e.tracks[3].inst.type.store (1);
        e.audition (3, 36, 120);
        auto out = left (render (e, 8000, 256));
        CHECK (energy (out, 0, 8000) > 0.01, "audition suena con el transporte parado");
        for (int i = 0; i < 200; ++i) e.audition (3, 36 + i % 10, 100);   // cola llena: no debe fallar
        auto out2 = left (render (e, 8000, 256));
        CHECK (finiteAndBounded (out2, 1.0f), "cola de audition saturada");
    }

    // 5) seek, final de la playlist y parámetros extremos
    {
        EngineCore e; e.setSampleRate (96000.0);
        e.bpm.store (300.0);
        Arrangement a; PatternRT p; for (int i = 0; i < 64; ++i) p.notes.push_back ({ i * 0.0625, 0.0625, 36 + i % 30, 127 });
        a.patterns.push_back (p); ClipRT c; c.track = 5; c.lengthBeats = 64.0; c.pattern = 0; a.clips.push_back (c); e.publish (a);
        e.tracks[5].inst.type.store (1);
        e.playing.store (true);
        bool ok = true;
        for (int k = 0; k < 40; ++k) { e.seekBeats ((double) (k * 7 % 250)); auto o = render (e, 4096, 1000); ok = ok && finiteAndBounded (o, 1.0f); }
        CHECK (ok, "saltos de posición con batería a 300 bpm");
        e.seekBeats (kTotalBars * kBeatsPerBar - 1.0); render (e, 200000, 512);
        CHECK (! e.playing.load(), "se detiene al llegar al final de la playlist");
    }
}

int main()
{
    testEffects();
    testInstrument();
    testEngine();
    std::printf(failures == 0 ? "\nTODO CORRECTO\n" : "\n%d FALLOS\n", failures);
    return failures == 0 ? 0 : 1;
}
