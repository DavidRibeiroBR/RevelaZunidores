// Icones dos coletaveis, desenhados com formas simples (sem arquivos de imagem).
// As formas sao proprias, inspiradas em como cada item aparece no jogo.
//
// Coordenadas de -1 a 1 (x para a direita, y para baixo), multiplicadas pelo raio em pixels.
// Cada icone desenha primeiro a silhueta escura (contorno), depois as cores e, se houver
// tamanho para isso, os detalhes.
#pragma once
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace icones
{
using Pts = std::vector<ImVec2>;
// pontos de uma forma, guardados ou escritos na propria chamada (sem alocar memoria)
struct Vista
{
    const ImVec2 *i, *f;
    Vista(const Pts &p) : i(p.data()), f(p.data() + p.size()) {}
    Vista(std::initializer_list<ImVec2> p) : i(p.begin()), f(p.end()) {}
    const ImVec2 *begin() const { return i; }
    const ImVec2 *end() const { return f; }
};

// superficie de desenho: ImDrawList no jogo, arquivo de texto na previa dos testes
struct Pincel
{
    virtual ~Pincel() = default;
    virtual void poligono(const ImVec2 *p, int n, ImU32 c) = 0; // sentido horario; pode ser concavo
    virtual void linha(const ImVec2 *p, int n, ImU32 c, float esp, bool fechada) = 0;
    virtual void circulo(ImVec2 c0, float r, ImU32 c) = 0;
    Pts movidos; // rascunho de Icone::mover, reaproveitado de uma forma para outra
};

inline ImU32 misturar(ImU32 a, ImU32 b, float k)
{
    ImU32 s = 0;
    for (int i = 0; i < 32; i += 8) s |= ImU32(((a >> i) & 0xFF) * (1 - k) + ((b >> i) & 0xFF) * k + 0.5f) << i;
    return s;
}

// uma cor por categoria (indice de config.lua, a partir de 1)
constexpr ImU32 CORES[] = {
    IM_COL32(255, 200, 60, 255),  // 1 zunidores: ouro do relogio
    IM_COL32(240, 237, 222, 255), // 2 corpos falantes: osso
    IM_COL32(255, 92, 160, 255),  // 3 animais: rosa
    IM_COL32(255, 140, 66, 255),  // 4 baus Lootyagin: laranja
    IM_COL32(46, 210, 190, 255),  // 5 projetos: verde-agua dos paineis
    IM_COL32(179, 136, 255, 255), // 6 Alionka: lilas
    IM_COL32(255, 78, 84, 255),   // 7 macas: vermelho
    IM_COL32(255, 234, 90, 255),  // 8 moedas: amarelo
    IM_COL32(196, 236, 84, 255),  // 9 reservado (nao usado)
    IM_COL32(104, 196, 112, 255), // 10 cacador: verde
    IM_COL32(90, 205, 255, 255),  // 11 estatuetas: azul-cristal
    IM_COL32(196, 236, 84, 255) }; // 12 macas da campanha: verde-maca
constexpr int N_ICONES = 12;

// tom apagado dos itens ja coletados: cinza-azulado, mantendo claro e escuro do desenho
inline ImU32 apagar(ImU32 c)
{
    const float luz = ((c & 0xFF) * .30f + ((c >> 8) & 0xFF) * .59f + ((c >> 16) & 0xFF) * .11f) / 255.f;
    return misturar(IM_COL32(28, 32, 46, 255), IM_COL32(176, 190, 214, 255), luz);
}

// caminho com curvas de Bezier, convertido em pontos uma unica vez
struct Caminho
{
    Pts p;
    explicit Caminho(float x, float y) { p.push_back({ x, y }); }
    Caminho &r(float x, float y) { p.push_back({ x, y }); return *this; }
    Caminho &c(float x1, float y1, float x2, float y2, float x3, float y3, int n = 7)
    {
        const ImVec2 a = p.back();
        for (int i = 1; i <= n; ++i)
        {
            const float t = float(i) / n, u = 1 - t, k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t;
            p.push_back({ k0 * a.x + k1 * x1 + k2 * x2 + k3 * x3, k0 * a.y + k1 * y1 + k2 * y2 + k3 * y3 });
        }
        return *this;
    }
};

struct Icone
{
    Pincel &g;
    ImVec2 o;
    float r;
    ImU32 cor, claro, escuro, tinta;

    Icone(Pincel &pincel, ImVec2 centro, float raio, ImU32 c)
        : g(pincel), o(centro), r(raio), cor(c), claro(misturar(c, IM_COL32_WHITE, .55f)),
          escuro(misturar(c, IM_COL32(20, 14, 24, 255), .45f)), tinta(IM_COL32(18, 14, 20, 255)) {}

    bool detalhes() const { return r >= 9; }
    float borda() const { return std::max(1.4f, r * .13f); } // espessura do contorno para fora da forma
    ImVec2 em(float x, float y) const { return { o.x + x * r, o.y + y * r }; }
    const Pts &mover(Vista p) const { Pts &q = g.movidos; q.clear(); for (const ImVec2 &v : p) q.push_back(em(v.x, v.y)); return q; }

    void cheio(Vista p, ImU32 c) const { const Pts &q = mover(p); g.poligono(q.data(), int(q.size()), c); }
    void traco(Vista p, ImU32 c, float esp, bool fechada = false) const { const Pts &q = mover(p); g.linha(q.data(), int(q.size()), c, std::max(1.f, esp * r), fechada); }
    void bola(float x, float y, float raio, ImU32 c) const { g.circulo(em(x, y), raio * r, c); }
    // silhuetas (contorno)
    void sombra(Vista p) const
    {
        const Pts &q = mover(p);
        g.linha(q.data(), int(q.size()), tinta, borda() * 2, true);
        // arredonda so os cantos de verdade (nas curvas nao precisa, e sao muitos pontos)
        for (size_t i = 0, n = q.size(); i < n; ++i)
        {
            const ImVec2 a = q[(i + n - 1) % n], b = q[i], c = q[(i + 1) % n];
            const float ux = b.x - a.x, uy = b.y - a.y, vx = c.x - b.x, vy = c.y - b.y;
            if (ux * vx + uy * vy < .8f * std::sqrt((ux * ux + uy * uy) * (vx * vx + vy * vy))) g.circulo(b, borda(), tinta);
        }
    }
    void sombra_bola(float x, float y, float raio) const { g.circulo(em(x, y), raio * r + borda(), tinta); }
    void sombra_traco(Vista p, float esp) const { const Pts &q = mover(p); g.linha(q.data(), int(q.size()), tinta, std::max(1.f, esp * r) + borda() * 2, false); }
};

// 1: relogio de bolso com a estrela na tampa
inline void zunidor(const Icone &i)
{
    static const Pts coroa{ { -.15f, -.80f }, { .15f, -.80f }, { .15f, -.52f }, { -.15f, -.52f } };
    static const Pts estrela = [] { Pts p; for (int k = 0; k < 10; ++k) { const float a = -1.5708f + k * .62832f, q = k % 2 ? .17f : .42f; p.push_back({ cosf(a) * q, .24f + sinf(a) * q }); } return p; }();
    i.sombra_bola(0, -.84f, .24f); i.sombra(coroa); i.sombra_bola(0, .24f, .74f);
    i.bola(0, -.84f, .24f, i.cor); i.bola(0, -.84f, .11f, i.tinta);
    i.cheio(coroa, i.escuro);
    i.bola(0, .24f, .74f, i.cor);
    if (i.detalhes()) { i.bola(0, .24f, .60f, i.escuro); i.bola(0, .24f, .53f, i.claro); }
    i.cheio(estrela, i.detalhes() ? i.escuro : i.tinta);
}

// 2: caveira
inline void corpo(const Icone &i)
{
    static const Pts cranio = Caminho(0, -.95f).c(.55f, -.95f, .86f, -.62f, .86f, -.14f).c(.86f, .16f, .74f, .30f, .56f, .42f)
        .r(.50f, .84f).c(.36f, .97f, -.36f, .97f, -.50f, .84f).r(-.56f, .42f).c(-.74f, .30f, -.86f, .16f, -.86f, -.14f).c(-.86f, -.62f, -.55f, -.95f, 0, -.95f).p;
    static const Pts nariz{ { 0, .22f }, { .13f, .47f }, { -.13f, .47f } };
    i.sombra(cranio);
    i.cheio(cranio, i.cor);
    i.bola(-.37f, .02f, .25f, i.tinta); i.bola(.37f, .02f, .25f, i.tinta);
    i.cheio(nariz, i.tinta);
    if (i.detalhes())
        for (float x : { -.22f, 0.f, .22f }) i.traco({ { x, .64f }, { x, .90f } }, i.tinta, .08f);
}

// 3: cabeca da galinha falante, de perfil
inline void animal(const Icone &i)
{
    static const Pts cabeca = Caminho(-.62f, .95f).c(-.72f, .30f, -.66f, -.44f, .06f, -.46f).c(.52f, -.46f, .62f, -.02f, .46f, .30f).c(.36f, .52f, .42f, .74f, .52f, .95f).p;
    static const Pts crista = Caminho(-.56f, -.30f).c(-.86f, -.58f, -.52f, -.86f, -.32f, -.62f).c(-.34f, -1.02f, .10f, -1.06f, .10f, -.66f).c(.26f, -.98f, .62f, -.78f, .40f, -.34f).p;
    static const Pts bico{ { .46f, -.16f }, { .96f, .08f }, { .44f, .24f } };
    static const Pts barbela = Caminho(.36f, .26f).c(.66f, .26f, .66f, .70f, .42f, .66f).c(.26f, .62f, .26f, .40f, .36f, .26f).p;
    i.sombra(crista); i.sombra(cabeca); i.sombra(bico); i.sombra(barbela);
    i.cheio(crista, i.cor);
    i.cheio(cabeca, i.claro);
    i.cheio(bico, IM_COL32(255, 190, 60, 255));
    i.cheio(barbela, i.cor);
    i.bola(.12f, -.10f, i.detalhes() ? .13f : .17f, i.tinta);
}

// 4: caixa de carga com tampa e trava
inline void bau(const Icone &i)
{
    static const Pts tampa{ { -.70f, -.66f }, { .70f, -.66f }, { .94f, -.08f }, { -.94f, -.08f } };
    static const Pts corpo_{ { -.94f, -.08f }, { .94f, -.08f }, { .84f, .78f }, { -.84f, .78f } };
    static const Pts trava{ { -.20f, -.24f }, { .20f, -.24f }, { .20f, .22f }, { -.20f, .22f } };
    i.sombra(tampa); i.sombra(corpo_);
    i.cheio(tampa, i.claro);
    i.cheio(corpo_, i.cor);
    i.traco({ { -.94f, -.08f }, { .94f, -.08f } }, i.tinta, .10f);
    if (i.detalhes())
    {
        i.traco({ { -.60f, .06f }, { -.55f, .74f } }, i.escuro, .13f);
        i.traco({ { .60f, .06f }, { .55f, .74f } }, i.escuro, .13f);
    }
    i.cheio(trava, i.tinta);
}

// 5: capsula do projeto, a piramide com esferas nas pontas
inline void projeto(const Icone &i)
{
    static const ImVec2 A{ 0, -.76f }, B{ -.74f, .46f }, C{ .10f, .74f }, D{ .76f, .38f };
    const ImU32 metal = IM_COL32(226, 230, 236, 255);
    i.sombra({ A, D, C, B });
    for (const ImVec2 &v : { A, B, C, D }) i.sombra_bola(v.x, v.y, .23f);
    i.cheio({ A, C, B }, i.cor);
    i.cheio({ A, D, C }, i.escuro);
    if (i.detalhes()) { i.traco({ A, B, C, D, A, C }, metal, .11f); }
    for (const ImVec2 &v : { A, B, C, D }) i.bola(v.x, v.y, .23f, metal);
    if (i.detalhes()) for (const ImVec2 &v : { A, B, C, D }) i.bola(v.x + .05f, v.y + .06f, .11f, IM_COL32(150, 156, 170, 255));
}

// 6: barra de chocolate Alionka, com o rosto na embalagem
inline void alionka(const Icone &i)
{
    static const Pts barra{ { -.46f, -.98f }, { .74f, -.78f }, { .46f, .98f }, { -.74f, .78f } };
    static const Pts faixa{ { -.655f, .24f }, { .546f, .44f }, { .46f, .98f }, { -.74f, .78f } };
    const ImU32 cabelo = IM_COL32(255, 206, 92, 255), pele = IM_COL32(255, 226, 200, 255);
    i.sombra(barra);
    i.cheio(barra, i.cor);
    i.cheio(faixa, IM_COL32(250, 246, 238, 255));
    i.bola(.03f, -.20f, .46f, cabelo);
    i.bola(.02f, -.10f, .31f, pele);
    if (i.detalhes())
    {
        i.bola(-.10f, -.12f, .06f, i.tinta); i.bola(.14f, -.08f, .06f, i.tinta);
        i.bola(-.10f, .60f, .15f, i.escuro);
    }
}

inline void folha(const Icone &i, bool so_sombra)
{
    static const Pts f = Caminho(.10f, -.58f).c(.14f, -.98f, .50f, -1.04f, .78f, -.94f).c(.68f, -.62f, .40f, -.48f, .10f, -.58f).p;
    if (so_sombra) i.sombra(f); else i.cheio(f, IM_COL32(120, 214, 86, 255));
}

// 7: maca do contador do Limbo
inline void maca(const Icone &i)
{
    static const Pts m = Caminho(0, -.40f).c(.22f, -.60f, .90f, -.62f, .90f, .06f).c(.90f, .56f, .52f, 1.02f, .20f, .93f)
        .c(.08f, .89f, -.08f, .89f, -.20f, .93f).c(-.52f, 1.02f, -.90f, .56f, -.90f, .06f).c(-.90f, -.62f, -.22f, -.60f, 0, -.40f).p;
    static const Pts cabo{ { 0, -.36f }, { -.03f, -.62f }, { -.14f, -.88f } };
    i.sombra_traco(cabo, .14f); folha(i, true); i.sombra(m);
    i.traco(cabo, IM_COL32(150, 96, 60, 255), .14f);
    folha(i, false);
    i.cheio(m, i.cor);
    if (i.detalhes()) { i.bola(-.48f, -.06f, .17f, i.claro); i.bola(-.44f, .20f, .08f, i.claro); }
}

// 8: moeda com "Au"
inline void moeda(const Icone &i)
{
    i.sombra_bola(0, 0, .90f);
    i.bola(0, 0, .90f, i.cor);
    const ImU32 ouro = misturar(i.cor, IM_COL32(150, 84, 10, 255), .55f);
    if (i.detalhes()) { i.bola(0, 0, .76f, ouro); i.bola(0, 0, .68f, i.cor); }
    const ImU32 t = i.detalhes() ? IM_COL32(112, 62, 8, 255) : i.tinta;
    i.traco({ { -.50f, .36f }, { -.24f, -.40f }, { .02f, .36f } }, t, .17f);
    i.traco({ { -.40f, .12f }, { -.08f, .12f } }, t, .13f);
    i.traco({ { .16f, -.12f }, { .16f, .22f }, { .24f, .35f }, { .38f, .35f }, { .48f, .22f }, { .48f, -.12f } }, t, .16f);
}

// categorias sem icone proprio (criadas pelo usuario no config.lua): o losango de sempre
inline void losango(const Icone &i)
{
    static const Pts p{ { 0, -.85f }, { .85f, 0 }, { 0, .85f }, { -.85f, 0 } };
    i.sombra(p);
    i.cheio(p, i.cor);
}

// 10: esconderijo do Cacador, a caixa na mira
inline void cacador(const Icone &i)
{
    static const Pts tracos[4] = { { { 0, -1.f }, { 0, -.56f } }, { { 0, .56f }, { 0, 1.f } }, { { -1.f, 0 }, { -.56f, 0 } }, { { .56f, 0 }, { 1.f, 0 } } };
    static const Pts caixa{ { -.36f, -.28f }, { .36f, -.28f }, { .36f, .34f }, { -.36f, .34f } };
    for (const Pts &t : tracos) i.sombra_traco(t, .18f);
    i.sombra_bola(0, 0, .80f);
    i.bola(0, 0, .80f, i.cor); i.bola(0, 0, .60f, i.tinta);
    for (const Pts &t : tracos) i.traco(t, i.cor, .18f);
    i.cheio(caixa, i.claro);
    if (i.detalhes()) { i.traco({ { -.36f, -.06f }, { .36f, -.06f } }, i.tinta, .09f); i.traco({ { 0, -.12f }, { 0, .08f } }, i.tinta, .15f); }
}

// 11: menino de cristal
inline void estatueta(const Icone &i)
{
    static const Pts cabelo{ { 0, -1.f }, { .40f, -.52f }, { .98f, -.58f }, { .74f, .10f }, { -.74f, .10f }, { -.98f, -.58f }, { -.40f, -.52f } };
    static const Pts rosto{ { -.70f, -.02f }, { -.34f, -.28f }, { 0, -.06f }, { .34f, -.28f }, { .70f, -.02f }, { .68f, .40f }, { .42f, .72f }, { 0, .94f }, { -.42f, .72f }, { -.68f, .40f } };
    i.sombra(cabelo); i.sombra(rosto); i.sombra_bola(-.76f, .24f, .15f); i.sombra_bola(.76f, .24f, .15f);
    i.cheio(cabelo, i.cor);
    if (i.detalhes()) i.cheio({ { 0, -1.f }, { .40f, -.52f }, { 0, -.10f } }, i.escuro);
    i.bola(-.76f, .24f, .15f, i.claro); i.bola(.76f, .24f, .15f, i.claro);
    i.cheio(rosto, i.claro);
    i.bola(-.30f, .20f, i.detalhes() ? .13f : .17f, i.tinta); i.bola(.30f, .20f, i.detalhes() ? .13f : .17f, i.tinta);
    if (i.detalhes()) i.traco({ { -.26f, .52f }, { -.10f, .62f }, { .10f, .62f }, { .26f, .52f } }, i.tinta, .10f);
}

inline void desenhar(Pincel &g, int categoria, ImVec2 centro, float raio, ImU32 cor)
{
    using F = void (*)(const Icone &);
    static const F LISTA[N_ICONES] = { zunidor, corpo, animal, bau, projeto, alionka, maca, moeda, losango, cacador, estatueta, maca };
    const Icone i(g, centro, raio, cor);
    (categoria >= 1 && categoria <= N_ICONES ? LISTA[categoria - 1] : losango)(i);
}
} // namespace icones
