// Som de proximidade: uma nota curta e macia (parecida com marimba), gerada aqui mesmo.
// Quanto mais perto do item, menor o intervalo e um pouco mais aguda a nota.
#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <vector>
#pragma comment(lib, "winmm.lib")

namespace som
{
constexpr int TAXA = 44100;
constexpr double CHEGOU_M = 2.0; // daqui para perto o ritmo e o maximo (e continua tocando)

// 0 = no limite do alcance, 1 = ao lado do item
inline double perto(double d, double alcance) { return std::clamp(1 - (d - CHEGOU_M) / std::max(1.0, alcance - CHEGOU_M), 0.0, 1.0); }
// segundos entre uma nota e outra
inline double intervalo(double d, double alcance) { return 1.0 - 0.78 * perto(d, alcance); }
// notas de uma escala pentatonica (sol, la, si, re, mi): sempre soam bem juntas
inline double nota(double d, double alcance)
{
    static const double N[] = { 392.00, 440.00, 493.88, 587.33, 659.25 };
    return N[std::min(4, int(perto(d, alcance) * 5))];
}

// ataque suave (sem estalo), poucos harmonicos e queda natural
inline std::vector<short> gerar(double hz, double volume)
{
    const int n = TAXA * 38 / 100;
    std::vector<short> s(n);
    for (int i = 0; i < n; ++i)
    {
        const double t = double(i) / TAXA, w = 6.283185307179586 * hz * t;
        const double corpo = std::sin(w) * std::exp(-t * 11) + .16 * std::sin(2 * w) * std::exp(-t * 20) + .07 * std::sin(4 * w) * std::exp(-t * 45);
        const double ataque = t < .008 ? .5 - .5 * std::cos(3.14159265 * t / .008) : 1;
        const double fim = std::min(1.0, double(n - 1 - i) / (TAXA * .05));
        s[i] = short(std::lround(corpo * ataque * fim * std::clamp(volume, 0.0, 1.0) * 15000));
    }
    return s;
}

// toca sem travar o jogo: o Windows mistura e avisa quando cada trecho termina
class Tocador
{
    struct Trecho { WAVEHDR h{}; std::vector<short> s; };
    HWAVEOUT dev = nullptr;
    Trecho t[4];
    bool falhou = false;
    // gerar uma nota custa perto de 1 ms no quadro: guarda as ja geradas neste volume (sao 5)
    struct Nota { double hz; std::vector<short> s; };
    std::vector<Nota> prontas;
    double volume_prontas = -1;

    const std::vector<short> &pronta(double hz, double volume)
    {
        if (volume != volume_prontas) { prontas.clear(); volume_prontas = volume; }
        for (const Nota &n : prontas) if (n.hz == hz) return n.s;
        prontas.push_back({ hz, gerar(hz, volume) });
        return prontas.back().s;
    }

public:
    bool tocar(double hz, double volume)
    {
        if (!dev)
        {
            if (falhou) return false;
            WAVEFORMATEX f{ WAVE_FORMAT_PCM, 1, TAXA, TAXA * 2, 2, 16, 0 };
            if (waveOutOpen(&dev, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { dev = nullptr; falhou = true; return false; }
        }
        for (Trecho &x : t)
        {
            if (x.h.dwFlags & WHDR_PREPARED)
            {
                if (!(x.h.dwFlags & WHDR_DONE)) continue; // ainda tocando
                waveOutUnprepareHeader(dev, &x.h, sizeof(WAVEHDR));
            }
            x.s = pronta(hz, volume);
            x.h = WAVEHDR{};
            x.h.lpData = reinterpret_cast<LPSTR>(x.s.data());
            x.h.dwBufferLength = DWORD(x.s.size() * 2);
            if (waveOutPrepareHeader(dev, &x.h, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) return false;
            if (waveOutWrite(dev, &x.h, sizeof(WAVEHDR)) == MMSYSERR_NOERROR) return true;
            waveOutUnprepareHeader(dev, &x.h, sizeof(WAVEHDR));
            fechar(); // placa de som trocada ou desconectada: abre de novo na proxima nota
            return false;
        }
        return false;
    }
    void tentar_de_novo() { falhou = false; }
    void fechar()
    {
        if (!dev) return;
        waveOutReset(dev);
        for (Trecho &x : t) { if (x.h.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(dev, &x.h, sizeof(WAVEHDR)); x.h = WAVEHDR{}; }
        waveOutClose(dev);
        dev = nullptr;
    }
};

// decide quando tocar: sem pausas enquanto houver um item dentro do alcance
struct Ritmo
{
    double ultima = -1e9;

    // agora em segundos; d < 0 = nenhum item; raio = silencio a esta distancia ou menos (0 = nunca).
    // true = tocar a nota neste instante
    bool passo(double agora, double d, double alcance, double raio = 0)
    {
        if (d < 0 || d > alcance || (raio > 0 && d <= raio) || agora - ultima < intervalo(d, alcance)) return false;
        ultima = agora;
        return true;
    }
};
} // namespace som
