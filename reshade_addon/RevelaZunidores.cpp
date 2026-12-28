// RevelaZunidores - add-on do ReShade para Atomic Heart
//
// Desenha DENTRO da imagem do jogo (funciona ate em tela cheia exclusiva):
//   - marcadores nos colecionaveis, visiveis atraves das paredes
//   - seta na borda da tela apontando o item mais proximo
//   - bussola no topo
// Os dados vem do mod Lua RevelaZunidores (UE4SS), que grava:
//   <pasta do jogo>\ue4ss\Mods\RevelaZunidores\camera.json  (a cada 50 ms)
//   <pasta do jogo>\ue4ss\Mods\RevelaZunidores\estado.json  (a cada 500 ms)
// Configuracoes: menu do ReShade (tecla Home) > aba Add-ons > RevelaZunidores.
// Atalho no jogo: Ctrl+Shift+I (configuravel na aba) liga/desliga os indicadores.
// PrintScreen: a captura e pedida a Steam (biblioteca de capturas), em vez de o ReShade
// gravar o arquivo na pasta do jogo.

#define ImTextureID ImU64
#define NOMINMAX
#include <windows.h>
#include <imgui.h>
#include <reshade.hpp>
#include "icones.h"
#include "som.h"
#include "textos_zh.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

extern "C" __declspec(dllexport) const char *NAME = "RevelaZunidores";
extern "C" __declspec(dllexport) const char *DESCRIPTION =
    "Markers, arrow and compass for Atomic Heart collectibles (data from the RevelaZunidores UE4SS mod).";

namespace
{
// ---------------------------------------------------------------------------
// JSON minimo (so o necessario para estado.json/camera.json): le direto para as estruturas,
// sem montar uma arvore. O estado passa de 300 KB e e lido no quadro em que muda.
// ---------------------------------------------------------------------------
struct Leitor
{
    const char *p, *e;
    bool ok = true;

    void ws() { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) ++p; }
    bool eh(char c) { ws(); return p < e && *p == c; }
    bool pega(char c) { if (!eh(c)) return false; ++p; return true; }

    static void utf8(std::string &out, unsigned cp)
    {
        if (cp < 0x80) out += char(cp);
        else if (cp < 0x800) { out += char(0xC0 | (cp >> 6)); out += char(0x80 | (cp & 0x3F)); }
        else { out += char(0xE0 | (cp >> 12)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
    }

    // pula o conteudo de um texto e a aspa final; devolve o trecho cru
    std::string_view cru()
    {
        const char *i = p;
        while (p < e && *p != '"') p += *p == '\\' && p + 1 < e ? 2 : 1;
        if (p >= e) { ok = false; return {}; }
        return { i, size_t(p++ - i) };
    }
    void txt(std::string &r)
    {
        r.clear();
        if (!pega('"')) return pular(); // outro tipo: fica vazio
        const std::string_view t = cru();
        if (t.find('\\') == t.npos) { r = t; return; }
        for (size_t i = 0; i < t.size(); ++i)
        {
            if (t[i] != '\\' || i + 1 >= t.size()) { r += t[i]; continue; }
            switch (t[++i])
            {
            case 'n': r += '\n'; break;
            case 't': r += '\t'; break;
            case 'r': r += '\r'; break;
            case 'b': r += '\b'; break;
            case 'f': r += '\f'; break;
            case 'u':
                if (i + 4 < t.size()) { unsigned cp = 0; std::from_chars(t.data() + i + 1, t.data() + i + 5, cp, 16); utf8(r, cp); i += 4; }
                break;
            default: r += t[i]; break;
            }
        }
    }
    double num(double d = 0)
    {
        ws();
        // caso comum ("-1234.5"): com ate 15 digitos o inteiro e a potencia de 10 sao exatos, e a
        // divisao da o mesmo resultado que o from_chars, varias vezes mais rapido
        static const double P10[] = { 1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15 };
        const char *q = p;
        const bool neg = q < e && *q == '-';
        if (neg) ++q;
        long long m = 0;
        int dig = 0, casas = 0;
        for (; q < e && *q >= '0' && *q <= '9' && dig < 16; ++q, ++dig) m = m * 10 + (*q - '0');
        if (dig && q + 1 < e && *q == '.' && q[1] >= '0' && q[1] <= '9')
            for (++q; q < e && *q >= '0' && *q <= '9' && dig < 16; ++q, ++dig, ++casas) m = m * 10 + (*q - '0');
        if (dig && dig < 16 && !(q < e && (*q == '.' || *q == 'e' || *q == 'E'))) { p = q; return (neg ? -1 : 1) * (double(m) / P10[casas]); }
        double v = 0;
        const auto r = std::from_chars(p, e, v);
        if (r.ec != std::errc()) { pular(); return d; }
        p = r.ptr;
        return v;
    }
    int inteiro(int d = 0) { const double v = num(d); return std::abs(v) < 1e9 ? int(v) : d; } // NaN e exageros: o padrao
    bool boo()
    {
        ws();
        const bool v = e - p >= 4 && !strncmp(p, "true", 4);
        pular();
        return v;
    }

    // "campo" recebe a chave e precisa consumir o valor
    template <class F> void objeto(F campo)
    {
        if (!pega('{')) return pular(); // outro tipo: ignora
        if (pega('}')) return;
        do
        {
            if (!pega('"')) { ok = false; return; }
            const std::string_view k = cru();
            if (!pega(':')) { ok = false; return; }
            campo(k);
        } while (ok && pega(','));
        if (!pega('}')) ok = false;
    }
    template <class F> void lista(F elemento)
    {
        if (!pega('[')) return pular();
        if (pega(']')) return;
        do elemento(); while (ok && pega(','));
        if (!pega(']')) ok = false;
    }
    void pular(int prof = 0)
    {
        ws();
        if (p >= e || prof > 32) { ok = false; return; }
        if (*p == '{') objeto([&](std::string_view) { pular(prof + 1); });
        else if (*p == '[') lista([&] { pular(prof + 1); });
        else if (*p == '"') { ++p; cru(); }
        else
        {
            const char *i = p;
            while (p < e && *p > ' ' && *p != ',' && *p != '}' && *p != ']' && *p != ':' && *p != '"') ++p; // numero, true, false, null
            if (p == i) ok = false;
        }
    }
};

// le o arquivo se ele mudou desde "visto"; "data" e a data do que foi lido
bool ler_arquivo(const std::wstring &caminho, std::string &dados, const FILETIME &visto, FILETIME &data)
{
    WIN32_FILE_ATTRIBUTE_DATA at;
    if (!GetFileAttributesExW(caminho.c_str(), GetFileExInfoStandard, &at)) return false;
    if (CompareFileTime(&at.ftLastWriteTime, &visto) == 0) return false; // sem mudanca
    // compartilha leitura/escrita/exclusao para nao travar o os.remove/os.rename do Lua
    HANDLE h = CreateFileW(caminho.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER tam{};
    DWORD lidos = 0;
    bool ok = GetFileSizeEx(h, &tam) && tam.QuadPart > 0 && tam.QuadPart < (64 << 20);
    if (ok)
    {
        try { dados.resize(size_t(tam.QuadPart)); } catch (...) { CloseHandle(h); throw; }
        ok = ReadFile(h, dados.data(), DWORD(dados.size()), &lidos, nullptr) && lidos > 0;
        dados.resize(lidos);
    }
    CloseHandle(h);
    data = at.ftLastWriteTime;
    return ok;
}

// segundos desde uma data de modificacao
double idade_data(const FILETIME &data)
{
    FILETIME agora; GetSystemTimeAsFileTime(&agora);
    ULARGE_INTEGER a, b;
    a.LowPart = agora.dwLowDateTime; a.HighPart = agora.dwHighDateTime;
    b.LowPart = data.dwLowDateTime; b.HighPart = data.dwHighDateTime;
    return a.QuadPart > b.QuadPart ? double(a.QuadPart - b.QuadPart) / 1e7 : 0.0;
}

// ---------------------------------------------------------------------------
// estado
// ---------------------------------------------------------------------------
struct Item { std::string nome; double x, y, z; bool oculto; bool coletado = false; };
struct Categoria { int i; std::string nome; std::string conteudo; int total; double dist; std::vector<Item> itens; std::string nome_en, nome_pt, nome_zh; std::vector<Item> coletados; };

const char *const NOMES_CAMERA[7] = { "x", "y", "z", "pitch", "yaw", "roll", "fov" };
struct Camera
{
    double v[7] = { 0, 0, 0, 0, 0, 0, 90 }; // na ordem de NOMES_CAMERA
    unsigned long long cm = 0;              // endereco do PlayerCameraManager (0 = nao informado)
    bool valida = false;
};

struct Config
{
    bool ativo = true, marcadores = true, nomes = false, seta = true, bussola = true, esconder_ocultos = false;
    int max_marcadores = 40;
    // categorias NAO reveladas, no formato ",3,7," (categorias novas ficam reveladas por padrao).
    // Independente da categoria do medidor/F5 do mod.
    std::string ocultas = ",";
    // ajustes de distancia de exibicao feitos no ReShade, por categoria: "3=40;7=0;"
    // (0 = sem limite). Categoria sem ajuste usa a distancia informada pelo mod
    // (config.lua: DISTANCIA_PADRAO_M / "distancia" da categoria, ou o que a janela definiu).
    std::string distancias;
    int idioma = 0; // 0 = segue o mod (config.lua IDIOMA, padrao ingles), 1 = English, 2 = Portugues (Brasil), 3 = chines simplificado
    bool som = false;     // nota suave que acelera ao chegar perto do item
    int som_alcance = 50; // metros
    int som_volume = 35;  // %
    bool som_calar = true; // silencia dentro do raio abaixo
    int som_raio = 5;       // metros
    bool mostrar_coletados = false; // mostra, em cor apagada, os itens que o jogador ja obteve
    bool icones = true; // icone proprio de cada coletavel; false = losangos
    float escala = 1.f;
    // atalho que liga/desliga os indicadores: tecla (codigo virtual) + modificadores; 0 = sem atalho
    int atalho = 'I';
    bool atalho_ctrl = true, atalho_shift = true, atalho_alt = false;
    bool captura_steam = true; // PrintScreen salva na biblioteca da Steam
    // ajuste fino do sincronismo da camera (ms): positivo segura os icones (se eles se adiantam
    // ao cenario ao girar), negativo preve o movimento (se eles se atrasam)
    int sincronia = 0;
} cfg;

std::wstring pasta_mod, arq_camera, arq_estado, arq_sinal, arq_comandos;
Camera camera;
FILETIME mt_camera{}, mt_estado{};
std::vector<Categoria> categorias;
int categoria_atual = 1;
std::string idioma_mod = "en";
bool pode_voltar = false, pode_origem = false; // teleporte: informado pelo mod (vale tambem para o F8 e a janela)

// idioma da interface: ingles por padrao, portugues se escolhido (ou se o mod estiver em pt-BR)
bool em_pt() { return cfg.idioma == 2 || (cfg.idioma == 0 && idioma_mod == "pt-BR"); }
bool quer_zh() { return cfg.idioma == 3 || (cfg.idioma == 0 && idioma_mod == "zh-CN"); }
bool fonte_chinesa = false; // a fonte do ReShade tem os caracteres; sem eles sairia "???", entao fica em ingles
bool em_zh() { return quer_zh() && fonte_chinesa; }
const char *TR(const char *en, const char *pt) { return em_pt() ? pt : em_zh() ? texto_zh(en) : en; }
ULONGLONG ultimo_sinal = 0;

ImU32 cor(int i) { return icones::CORES[(std::max(1, i) - 1) % (sizeof(icones::CORES) / sizeof(icones::CORES[0]))]; }
const ImU32 PRETO = IM_COL32(0, 0, 0, 220);

bool revelada(int i)
{
    return cfg.ocultas.find("," + std::to_string(i) + ",") == std::string::npos;
}

void definir_revelada(int i, bool sim)
{
    const std::string k = "," + std::to_string(i) + ",";
    const size_t p = cfg.ocultas.find(k);
    if (sim && p != std::string::npos) cfg.ocultas.erase(p, k.size() - 1);
    else if (!sim && p == std::string::npos) cfg.ocultas += std::to_string(i) + ",";
}

// ajuste de distancia da categoria no ReShade: -1 = sem ajuste (segue o mod)
int ajuste_distancia(int i)
{
    const std::string k = std::to_string(i) + "=";
    size_t p = 0;
    while ((p = cfg.distancias.find(k, p)) != std::string::npos)
    {
        if (p == 0 || cfg.distancias[p - 1] == ';')
            return atoi(cfg.distancias.c_str() + p + k.size());
        p += k.size();
    }
    return -1;
}

void definir_ajuste_distancia(int i, int metros)
{
    std::string novo;
    size_t p = 0;
    while (p < cfg.distancias.size())
    {
        size_t f = cfg.distancias.find(';', p);
        if (f == std::string::npos) f = cfg.distancias.size();
        std::string par = cfg.distancias.substr(p, f - p);
        if (!par.empty() && atoi(par.c_str()) != i) novo += par + ";";
        p = f + 1;
    }
    if (metros >= 0) novo += std::to_string(i) + "=" + std::to_string(metros) + ";";
    cfg.distancias = novo;
}

// distancia de exibicao em uso (m); 0 = sem limite
double limite(const Categoria &c)
{
    const int a = ajuste_distancia(c.i);
    return a >= 0 ? double(a) : c.dist;
}

void definir_caminhos(HMODULE modulo)
{
    wchar_t buf[MAX_PATH * 2];
    GetModuleFileNameW(modulo, buf, ARRAYSIZE(buf));
    std::wstring dir(buf);
    dir = dir.substr(0, dir.find_last_of(L"\\/"));
    pasta_mod = dir + L"\\ue4ss\\Mods\\RevelaZunidores";
    arq_camera = pasta_mod + L"\\camera.json";
    arq_estado = pasta_mod + L"\\estado.json";
    arq_sinal = pasta_mod + L"\\reshade_ativo.txt";
    arq_comandos = pasta_mod + L"\\comandos.txt";
}

void carregar_config()
{
    using reshade::get_config_value;
    get_config_value(nullptr, "RevelaZunidores", "Ativo", cfg.ativo);
    get_config_value(nullptr, "RevelaZunidores", "Marcadores", cfg.marcadores);
    get_config_value(nullptr, "RevelaZunidores", "Nomes", cfg.nomes);
    get_config_value(nullptr, "RevelaZunidores", "Seta", cfg.seta);
    get_config_value(nullptr, "RevelaZunidores", "Bussola", cfg.bussola);
    get_config_value(nullptr, "RevelaZunidores", "EsconderOcultos", cfg.esconder_ocultos);
    get_config_value(nullptr, "RevelaZunidores", "MaxMarcadores", cfg.max_marcadores);
    char buf[512]; size_t tam = sizeof(buf) - 1;
    if (reshade::get_config_value(nullptr, "RevelaZunidores", "CategoriasOcultas", buf, &tam)) { buf[std::min(tam, sizeof(buf) - 1)] = 0; cfg.ocultas = buf; }
    if (cfg.ocultas.empty() || cfg.ocultas.front() != ',') cfg.ocultas = "," + cfg.ocultas;
    get_config_value(nullptr, "RevelaZunidores", "Idioma", cfg.idioma);
    char bufd[1024]; size_t tamd = sizeof(bufd) - 1;
    if (reshade::get_config_value(nullptr, "RevelaZunidores", "Distancias", bufd, &tamd)) { bufd[std::min(tamd, sizeof(bufd) - 1)] = 0; cfg.distancias = bufd; }
    get_config_value(nullptr, "RevelaZunidores", "Escala", cfg.escala);
    if (!std::isfinite(cfg.escala)) cfg.escala = 1.f;
    get_config_value(nullptr, "RevelaZunidores", "Atalho", cfg.atalho);
    if (cfg.atalho < 0 || cfg.atalho > 255) cfg.atalho = 'I';
    get_config_value(nullptr, "RevelaZunidores", "AtalhoCtrl", cfg.atalho_ctrl);
    get_config_value(nullptr, "RevelaZunidores", "AtalhoShift", cfg.atalho_shift);
    get_config_value(nullptr, "RevelaZunidores", "AtalhoAlt", cfg.atalho_alt);
    get_config_value(nullptr, "RevelaZunidores", "CapturaSteam", cfg.captura_steam);
    get_config_value(nullptr, "RevelaZunidores", "Icones", cfg.icones);
    get_config_value(nullptr, "RevelaZunidores", "Som", cfg.som);
    get_config_value(nullptr, "RevelaZunidores", "SomAlcance", cfg.som_alcance);
    get_config_value(nullptr, "RevelaZunidores", "SomVolume", cfg.som_volume);
    cfg.som_alcance = std::clamp(cfg.som_alcance, 10, 200);
    cfg.som_volume = std::clamp(cfg.som_volume, 0, 100);
    get_config_value(nullptr, "RevelaZunidores", "SomCalarPerto", cfg.som_calar);
    get_config_value(nullptr, "RevelaZunidores", "SomRaio", cfg.som_raio);
    cfg.som_raio = std::clamp(cfg.som_raio, 1, 50);
    get_config_value(nullptr, "RevelaZunidores", "MostrarColetados", cfg.mostrar_coletados);
    get_config_value(nullptr, "RevelaZunidores", "Sincronia", cfg.sincronia);
    cfg.sincronia = std::clamp(cfg.sincronia, -40, 60);
}

void salvar_config()
{
    using reshade::set_config_value;
    set_config_value(nullptr, "RevelaZunidores", "Ativo", cfg.ativo);
    set_config_value(nullptr, "RevelaZunidores", "Marcadores", cfg.marcadores);
    set_config_value(nullptr, "RevelaZunidores", "Nomes", cfg.nomes);
    set_config_value(nullptr, "RevelaZunidores", "Seta", cfg.seta);
    set_config_value(nullptr, "RevelaZunidores", "Bussola", cfg.bussola);
    set_config_value(nullptr, "RevelaZunidores", "EsconderOcultos", cfg.esconder_ocultos);
    set_config_value(nullptr, "RevelaZunidores", "MaxMarcadores", cfg.max_marcadores);
    set_config_value(nullptr, "RevelaZunidores", "CategoriasOcultas", cfg.ocultas.c_str());
    set_config_value(nullptr, "RevelaZunidores", "Distancias", cfg.distancias.c_str());
    set_config_value(nullptr, "RevelaZunidores", "Idioma", cfg.idioma);
    set_config_value(nullptr, "RevelaZunidores", "Escala", cfg.escala);
    set_config_value(nullptr, "RevelaZunidores", "Atalho", cfg.atalho);
    set_config_value(nullptr, "RevelaZunidores", "AtalhoCtrl", cfg.atalho_ctrl);
    set_config_value(nullptr, "RevelaZunidores", "AtalhoShift", cfg.atalho_shift);
    set_config_value(nullptr, "RevelaZunidores", "AtalhoAlt", cfg.atalho_alt);
    set_config_value(nullptr, "RevelaZunidores", "CapturaSteam", cfg.captura_steam);
    set_config_value(nullptr, "RevelaZunidores", "Icones", cfg.icones);
    set_config_value(nullptr, "RevelaZunidores", "Som", cfg.som);
    set_config_value(nullptr, "RevelaZunidores", "SomAlcance", cfg.som_alcance);
    set_config_value(nullptr, "RevelaZunidores", "SomVolume", cfg.som_volume);
    set_config_value(nullptr, "RevelaZunidores", "SomCalarPerto", cfg.som_calar);
    set_config_value(nullptr, "RevelaZunidores", "SomRaio", cfg.som_raio);
    set_config_value(nullptr, "RevelaZunidores", "MostrarColetados", cfg.mostrar_coletados);
    set_config_value(nullptr, "RevelaZunidores", "Sincronia", cfg.sincronia);
}

// ---------------------------------------------------------------------------
// atalho configuravel
// ---------------------------------------------------------------------------
bool capturando_atalho = false; // esperando a nova tecla na aba do add-on
int soltar_tecla = 0;           // tecla recem-escolhida: ignora ate ser solta

bool tecla_valida(int vk)
{
    if (vk < 8 || vk > 0xFE || vk == VK_ESCAPE || vk == VK_SNAPSHOT) return false;
    if (vk >= VK_SHIFT && vk <= VK_MENU) return false;      // Shift, Ctrl, Alt
    if (vk >= VK_LSHIFT && vk <= VK_RMENU) return false;
    return vk != VK_LWIN && vk != VK_RWIN;
}

std::string nome_atalho()
{
    if (cfg.atalho == 0) return "-";
    std::string s;
    if (cfg.atalho_ctrl) s += "Ctrl+";
    if (cfg.atalho_shift) s += "Shift+";
    if (cfg.atalho_alt) s += "Alt+";
    if ((cfg.atalho >= '0' && cfg.atalho <= '9') || (cfg.atalho >= 'A' && cfg.atalho <= 'Z')) return s + char(cfg.atalho);
    if (cfg.atalho >= VK_F1 && cfg.atalho <= VK_F24) return s + "F" + std::to_string(cfg.atalho - VK_F1 + 1);
    LONG scan = LONG(MapVirtualKeyW(UINT(cfg.atalho), MAPVK_VK_TO_VSC)) << 16;
    if ((cfg.atalho >= VK_PRIOR && cfg.atalho <= VK_DOWN) || cfg.atalho == VK_INSERT || cfg.atalho == VK_DELETE) scan |= 1 << 24; // teclas estendidas
    wchar_t nome[64];
    char u8[192];
    if (scan && GetKeyNameTextW(scan, nome, ARRAYSIZE(nome)) > 0 &&
        WideCharToMultiByte(CP_UTF8, 0, nome, -1, u8, sizeof(u8), nullptr, nullptr) > 0) return s + u8;
    return s + "VK " + std::to_string(cfg.atalho);
}

// os modificadores precisam ser exatamente os escolhidos
bool atalho_bate(bool ctrl, bool shift, bool alt)
{
    return ctrl == cfg.atalho_ctrl && shift == cfg.atalho_shift && alt == cfg.atalho_alt;
}

// ---------------------------------------------------------------------------
// fonte com caracteres chineses para o painel do ReShade
// ---------------------------------------------------------------------------
bool usar_fonte_chinesa = false; // pedido pelo usuario no painel

// "forcar" troca a fonte atual; ao abrir o jogo, so preenche se nenhuma estiver escolhida
void aplicar_fonte_chinesa(bool forcar)
{
    char v[MAX_PATH] = {};
    size_t n = sizeof(v) - 1;
    const bool tem = reshade::get_config_value(nullptr, "STYLE", "Font", v, &n) && v[0];
    wchar_t win[MAX_PATH];
    if ((tem && !forcar) || !GetWindowsDirectoryW(win, ARRAYSIZE(win))) return;
    const std::wstring fonte = std::wstring(win) + L"\\Fonts\\msyh.ttc";
    if (GetFileAttributesW(fonte.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    char u8[MAX_PATH * 3];
    if (WideCharToMultiByte(CP_UTF8, 0, fonte.c_str(), -1, u8, sizeof(u8), nullptr, nullptr) <= 0) return;
    reshade::set_config_value(nullptr, "STYLE", "Font", static_cast<const char *>(u8));
    reshade::set_config_value(nullptr, "RevelaZunidores", "FonteChinesa", usar_fonte_chinesa);
}

// ---------------------------------------------------------------------------
// PrintScreen -> biblioteca de capturas da Steam
// ---------------------------------------------------------------------------
bool captura_assumida = false; // a tecla de captura do ReShade foi desligada por este add-on

// "44\0" "0\0" "0\0" "0" -> so a tecla, sem modificadores
bool eh_printscreen_puro(const char *v, size_t n)
{
    int campo = 0;
    for (size_t i = 0; i < n && campo < 4; ++campo)
    {
        const std::string parte(v + i, strnlen(v + i, n - i));
        if (atoi(parte.c_str()) != (campo == 0 ? VK_SNAPSHOT : 0)) return false;
        i += parte.size() + 1;
    }
    return campo > 0;
}

bool jogo_da_steam()
{
    wchar_t exe[MAX_PATH * 2] = L"";
    GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
    std::wstring s(exe);
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return wchar_t(towlower(c)); });
    return s.find(L"\\steamapps\\") != std::wstring::npos;
}

void definir_tecla_captura(bool ligada)
{
    if (ligada) reshade::set_config_value(nullptr, "INPUT", "KeyScreenshot", "44\0" "0\0" "0\0" "0", 8);
    else reshade::set_config_value(nullptr, "INPUT", "KeyScreenshot", "0\0" "0\0" "0\0" "0", 7);
}

// roda ao carregar o add-on, antes de o ReShade ler as teclas. So mexe na tecla se ela
// for o PrintScreen padrao: quem escolheu outra tecla de captura no ReShade fica como esta.
void ajustar_tecla_captura()
{
    reshade::get_config_value(nullptr, "RevelaZunidores", "CapturaAssumida", captura_assumida);
    if (cfg.captura_steam && !captura_assumida && jogo_da_steam())
    {
        char v[64] = {};
        size_t n = sizeof(v) - 1;
        const bool existe = reshade::get_config_value(nullptr, "INPUT", "KeyScreenshot", v, &n);
        if (existe && !eh_printscreen_puro(v, std::min(n, sizeof(v) - 1))) return;
        definir_tecla_captura(false);
        captura_assumida = true;
    }
    else if (!cfg.captura_steam && captura_assumida)
    {
        definir_tecla_captura(true);
        captura_assumida = false;
    }
    else return;
    reshade::set_config_value(nullptr, "RevelaZunidores", "CapturaAssumida", captura_assumida);
}

// pede a captura a Steam pela API que o proprio jogo ja carregou (igual a tecla F12)
bool capturar_pela_steam()
{
    HMODULE dll = GetModuleHandleW(L"steam_api64.dll");
    if (!dll) return false;
    const auto obter = reinterpret_cast<void *(*)()>(GetProcAddress(dll, "SteamAPI_SteamScreenshots_v003"));
    const auto disparar = reinterpret_cast<void (*)(void *)>(GetProcAddress(dll, "SteamAPI_ISteamScreenshots_TriggerScreenshot"));
    void *const api = obter && disparar ? obter() : nullptr;
    if (!api) return false;
    disparar(api);
    return true;
}

void tratar_captura(reshade::api::effect_runtime *runtime)
{
    if (!captura_assumida || !cfg.captura_steam || !runtime->is_key_pressed(VK_SNAPSHOT)) return;
    if (capturar_pela_steam()) return;
    // sem a API da Steam: devolve a tecla ao ReShade (vale na proxima abertura do jogo)
    reshade::log::message(reshade::log::level::warning, "RevelaZunidores: Steam screenshot API not available; giving PrintScreen back to ReShade.");
    cfg.captura_steam = false;
    salvar_config();
    ajustar_tecla_captura();
}

// ---------------------------------------------------------------------------
// camera ao vivo: o arquivo so muda a cada 50 ms, e por isso os marcadores atrasavam ao
// girar. O mod envia o endereco do PlayerCameraManager; aqui procuramos nele os 7 floats
// da camera (posicao, rotacao, FOV) iguais aos do arquivo e passamos a le-los a cada quadro.
// ---------------------------------------------------------------------------
// amostras da camera dos ultimos quadros, para o ajuste fino de sincronismo
struct HistoricoCamera
{
    struct Amostra { double t; float f[7]; };
    std::vector<Amostra> a;

    static double curto(double g) { return fmod(fmod(g + 180.0, 360.0) + 360.0, 360.0) - 180.0; } // menor giro
    void incluir(double t, const float *f)
    {
        if (!a.empty())
        {
            const Amostra &u = a.back();
            const double dx = f[0] - u.f[0], dy = f[1] - u.f[1], dz = f[2] - u.f[2];
            // corte de camera, teleporte ou pausa: nao mistura com o que veio antes
            if (t <= u.t || t - u.t > 0.25 || dx * dx + dy * dy + dz * dz > 500.0 * 500.0) a.clear();
        }
        Amostra n; n.t = t; std::copy(f, f + 7, n.f);
        a.push_back(n);
        while (a.size() > 2 && t - a.front().t > 0.2) a.erase(a.begin());
    }
    // camera em "agora - atraso" (s); atraso negativo preve o movimento
    void em(double atraso, float *f) const
    {
        const Amostra &u = a.back();
        std::copy(u.f, u.f + 7, f);
        if (atraso == 0 || a.size() < 2) return;
        const double alvo = u.t - atraso;
        size_t i = a.size() - 1;
        if (atraso > 0) { while (i > 1 && a[i - 1].t > alvo) --i; }
        else while (i > 1 && u.t - a[i - 1].t < 0.015) --i; // velocidade medida em pelo menos 15 ms
        const Amostra &p = a[i - 1], &q = atraso > 0 ? a[i] : u;
        const double k = std::max(0.0, (alvo - p.t) / (q.t - p.t));
        for (int c = 0; c < 7; ++c)
        {
            const double d = c >= 3 && c <= 5 ? curto(q.f[c] - p.f[c]) : q.f[c] - p.f[c];
            f[c] = float(p.f[c] + d * k);
        }
    }
};

struct CameraViva
{
    static constexpr size_t TAM = 0x3000;
    unsigned long long base = 0;
    size_t desloc = 0; // 0 = ainda nao encontrado
    int amostras = 0;
    float ultimo[7] = {}; // camera do arquivo anterior
    int divergencias = 0;
    HistoricoCamera hist;

    static bool ler(unsigned long long ender, void *dst, size_t n)
    {
        SIZE_T lidos = 0; // falha sem derrubar o jogo se o endereco nao valer mais
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(ender), dst, n, &lidos) && lidos == n;
    }
    static bool igual(const float *f, const Camera &d)
    {
        for (int i = 0; i < 7; ++i)
            if (!std::isfinite(f[i]) || std::abs(double(f[i]) - d.v[i]) > (i < 3 ? 0.12 : 0.002)) return false;
        return true;
    }
    // chamado a cada camera.json novo
    void calibrar(const Camera &d)
    {
        if (d.cm != base) { base = d.cm; desloc = 0; amostras = 0; hist.a.clear(); }
        if (!base) return;
        // camera parada ha dois arquivos e a memoria diz outra coisa: era uma copia que o jogo
        // deixou de atualizar; procura de novo
        const bool parada = igual(ultimo, d);
        for (int i = 0; i < 7; ++i) ultimo[i] = float(d.v[i]);
        float f[7];
        if (desloc && parada && (!ler(base + desloc, f, sizeof(f)) || !igual(f, d)))
        {
            if (++divergencias >= 3) { desloc = 0; amostras = 0; divergencias = 0; hist.a.clear(); }
        }
        else if (parada) divergencias = 0;
        if (desloc && amostras >= 400) return; // enquanto nao achar, continua procurando
        if (std::abs(d.v[0]) + std::abs(d.v[1]) + std::abs(d.v[2]) < 1) return; // camera na origem: ambiguo
        ++amostras;
        // a copia atual da camera vem antes da copia do quadro anterior: fica o menor deslocamento
        static float mem[TAM / 4];
        size_t n = TAM;
        while (n >= 0x400 && !ler(base, mem, n)) n /= 2;
        if (n < 0x400) return;
        const size_t fim = desloc ? desloc / 4 : n / 4 - 7;
        for (size_t i = 8; i < fim; ++i)
            if (igual(mem + i, d)) { desloc = i * 4; break; }
    }
    // troca a camera do arquivo pela da memoria, se ela for plausivel
    bool aplicar(Camera &d, double t = 0, double atraso = 0)
    {
        float f[7];
        if (!base || !desloc || !ler(base + desloc, f, sizeof(f))) return false;
        for (float v : f) if (!std::isfinite(v)) return false;
        if (f[6] < 5 || f[6] > 170 || std::abs(f[3]) > 360 || std::abs(f[4]) > 720 || std::abs(f[5]) > 360) return false;
        const double dx = f[0] - d.v[0], dy = f[1] - d.v[1], dz = f[2] - d.v[2];
        if (dx * dx + dy * dy + dz * dz > 1500.0 * 1500.0) return false; // 15 m em 50 ms: nao e a camera
        hist.incluir(t, f);
        hist.em(atraso, f);
        std::copy(f, f + 7, d.v);
        return true;
    }
} camera_viva;
bool usando_camera_viva = false;

// O mod apaga e recria camera.json 20 vezes por segundo. Olhar se o arquivo existe a cada quadro
// fazia tudo sumir por um quadro (piscar) quando a consulta caia entre apagar e recriar.
// Por isso vale a data da ultima leitura boa: some so se o mod parar de gravar por 2 s.
double idade_camera() { return camera.valida ? idade_data(mt_camera) : 1e9; }
bool camera_recente() { return idade_camera() <= 2.0; }

bool interpretar_camera(const std::string &dados, Camera &saida)
{
    Leitor l{ dados.data(), dados.data() + dados.size() };
    Camera c;
    if (!l.eh('{')) return false;
    l.objeto([&](std::string_view k) {
        for (int i = 0; i < 7; ++i) if (k == NOMES_CAMERA[i]) { c.v[i] = l.num(c.v[i]); return; }
        if (k != "cm") return l.pular();
        const double cm = l.num();
        c.cm = cm > 0 && cm < 9e15 ? static_cast<unsigned long long>(cm) : 0;
    });
    // o jogo pode informar NaN (o Lua grava "-nan(ind)"): fica a camera anterior
    for (double v : c.v) if (!std::isfinite(v)) return false;
    if (!l.ok) return false;
    c.valida = true;
    saida = c;
    return true;
}

void ler_itens(Leitor &l, std::vector<Item> &v, bool coletado)
{
    size_t n = 0;
    l.lista([&] {
        if (n == v.size()) v.emplace_back();
        Item &it = v[n];
        it.nome.clear(); it.x = it.y = it.z = 0; it.oculto = false; it.coletado = coletado;
        l.objeto([&](std::string_view k) {
            switch (k.size() == 1 ? k[0] : 0)
            {
            case 'n': l.txt(it.nome); break;
            case 'x': it.x = l.num(); break;
            case 'y': it.y = l.num(); break;
            case 'z': it.z = l.num(); break;
            case 'h': it.oculto = l.boo(); break;
            default: l.pular(); break;
            }
        });
        // posicao NaN/infinita baguncaria a ordem por distancia: ignora o item
        if (std::isfinite(it.x) && std::isfinite(it.y) && std::isfinite(it.z)) ++n;
    });
    v.resize(n);
}

// so troca os dados em uso se o arquivo inteiro for valido
bool interpretar_estado(const std::string &dados)
{
    static std::vector<Categoria> novas; // reaproveita a memoria da leitura anterior
    Leitor l{ dados.data(), dados.data() + dados.size() };
    if (!l.eh('{')) return false;
    int atual = 1;
    bool voltar = false, origem = false;
    std::string idioma;
    size_t n = 0;
    l.objeto([&](std::string_view k) {
        if (k == "categoria_atual") atual = l.inteiro(1);
        else if (k == "idioma") l.txt(idioma);
        else if (k == "voltar") voltar = l.boo();
        else if (k == "origem") origem = l.boo();
        else if (k != "categorias") l.pular();
        else l.lista([&] {
            if (n == novas.size()) novas.emplace_back();
            Categoria &c = novas[n++];
            // sem "dist" no estado (mod antigo): 500 m, nunca "sem limite" (pesa no Limbo)
            c.i = 0; c.total = -1; c.dist = 500;
            for (std::string *t : { &c.nome, &c.conteudo, &c.nome_en, &c.nome_pt, &c.nome_zh }) t->clear();
            bool itens = false, coletados = false;
            l.objeto([&](std::string_view k) {
                if (k == "i") c.i = l.inteiro();
                else if (k == "nome") l.txt(c.nome);
                else if (k == "conteudo") l.txt(c.conteudo);
                else if (k == "nome_en") l.txt(c.nome_en);
                else if (k == "nome_pt") l.txt(c.nome_pt);
                else if (k == "nome_zh") l.txt(c.nome_zh);
                else if (k == "total") c.total = l.inteiro(-1);
                else if (k == "dist") { c.dist = l.num(500); if (!std::isfinite(c.dist)) c.dist = 500; }
                else if (k == "itens") { ler_itens(l, c.itens, false); itens = true; }
                else if (k == "coletados") { ler_itens(l, c.coletados, true); coletados = true; }
                else l.pular();
            });
            if (!itens) c.itens.clear();
            if (!coletados) c.coletados.clear();
            if (c.total < 0) c.total = int(c.itens.size());
        });
    });
    if (!l.ok) return false;
    novas.resize(n);
    categorias.swap(novas);
    categoria_atual = atual;
    idioma_mod = idioma.empty() ? "en" : idioma;
    pode_voltar = voltar;
    pode_origem = origem;
    return true;
}

void atualizar_dados(bool ver_camera = true, bool ver_estado = true)
{
    static std::string dados;
    FILETIME data;
    if (ver_camera && ler_arquivo(arq_camera, dados, mt_camera, data) && interpretar_camera(dados, camera))
    {
        mt_camera = data;
        camera_viva.calibrar(camera);
    }
    if (ver_estado && ler_arquivo(arq_estado, dados, mt_estado, data) && interpretar_estado(dados)) mt_estado = data;
}

// consultar a data de um arquivo custa uns 35 us: o estado (que muda a cada 500 ms) e, com a camera
// ao vivo, o camera.json (a cada 50 ms) nao precisam ser consultados em todo quadro
void atualizar_no_quadro()
{
    static ULONGLONG t_camera = 0, t_estado = 0;
    const ULONGLONG t = GetTickCount64();
    const bool c = !usando_camera_viva || t - t_camera >= 25, e = t - t_estado >= 50;
    if (c) t_camera = t;
    if (e) t_estado = t;
    atualizar_dados(c, e);
}

// sinaliza para a janela Python que a camada do ReShade esta ativa (ela pausa a propria camada)
void enviar_sinal()
{
    ULONGLONG agora = GetTickCount64();
    if (agora - ultimo_sinal < 1000) return;
    ultimo_sinal = agora;
    HANDLE h = CreateFileW(arq_sinal.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    char txt[64];
    int n = snprintf(txt, sizeof(txt), "%llu\n", agora);
    DWORD escritos = 0;
    WriteFile(h, txt, DWORD(n), &escritos, nullptr);
    CloseHandle(h);
}

// ---------------------------------------------------------------------------
// projecao (Unreal: X frente, Y direita, Z cima; FOV horizontal)
// ---------------------------------------------------------------------------
struct Cam
{
    double x, y, z, yaw, tanf;
    double f[3], r[3], u[3];

    explicit Cam(const Camera &d)
    {
        const double rad = 3.14159265358979 / 180.0;
        x = d.v[0]; y = d.v[1]; z = d.v[2]; yaw = d.v[4];
        double p = d.v[3] * rad, w = yaw * rad, ro = d.v[5] * rad;
        double sp = sin(p), cp = cos(p), sy = sin(w), cy = cos(w), sr = sin(ro), cr = cos(ro);
        f[0] = cp * cy; f[1] = cp * sy; f[2] = sp;
        r[0] = sr * sp * cy - cr * sy; r[1] = sr * sp * sy + cr * cy; r[2] = -sr * cp;
        u[0] = -(cr * sp * cy + sr * sy); u[1] = cy * sr - cr * sp * sy; u[2] = cr * cp;
        double fov = std::clamp(d.v[6], 10.0, 170.0);
        tanf = tan(fov * rad / 2);
    }
    void local(double px, double py, double pz, double &lf, double &lr, double &lu) const
    {
        double dx = px - x, dy = py - y, dz = pz - z;
        lf = dx * f[0] + dy * f[1] + dz * f[2];
        lr = dx * r[0] + dy * r[1] + dz * r[2];
        lu = dx * u[0] + dy * u[1] + dz * u[2];
    }
    bool projetar(double px, double py, double pz, float w, float h, ImVec2 &out) const
    {
        double lf, lr, lu;
        local(px, py, pz, lf, lr, lu);
        if (!(lf > 1)) return false;
        double k = (w / 2) / tanf;
        out = ImVec2(float(w / 2 + lr / lf * k), float(h / 2 - lu / lf * k));
        return true;
    }
    double dist(double px, double py, double pz) const { return sqrt((px - x) * (px - x) + (py - y) * (py - y) + (pz - z) * (pz - z)) / 100; }
    double rumo(double px, double py) const
    {
        double a = atan2(py - y, px - x) * 180.0 / 3.14159265358979 - yaw;
        return fmod(a + 540.0, 360.0) - 180.0;
    }
};

void texto_contorno(ImDrawList *dl, ImVec2 p, ImU32 c, const char *t, float tamanho)
{
    ImFont *fonte = ImGui::GetFont();
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            if (dx || dy) dl->AddText(fonte, tamanho, ImVec2(p.x + dx, p.y + dy), PRETO, t, nullptr, 0.f, nullptr);
    dl->AddText(fonte, tamanho, p, c, t, nullptr, 0.f, nullptr);
}

// desenha os icones na lista do ImGui
struct PincelImGui : icones::Pincel
{
    ImDrawList *dl;
    std::vector<ImVec2> tmp;
    bool apagado = false; // item ja coletado
    explicit PincelImGui(ImDrawList *lista) : dl(lista) {}
    ImU32 tom(ImU32 c) const { return apagado ? icones::apagar(c) : c; }

    // prepara o poligono para o ImGui: sem ponto final repetido e em sentido horario
    static void normalizar(std::vector<ImVec2> &p)
    {
        while (p.size() > 3 && std::abs(p.front().x - p.back().x) < .01f && std::abs(p.front().y - p.back().y) < .01f) p.pop_back();
        float area = 0;
        for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) area += p[j].x * p[i].y - p[i].x * p[j].y;
        if (area < 0) std::reverse(p.begin(), p.end());
    }
    void poligono(const ImVec2 *p, int n, ImU32 c) override { tmp.assign(p, p + n); normalizar(tmp); dl->AddConcavePolyFilled(tmp.data(), int(tmp.size()), tom(c)); }
    void linha(const ImVec2 *p, int n, ImU32 c, float esp, bool fechada) override
    {
        tmp.assign(p, p + n);
        if (fechada) normalizar(tmp);
        dl->AddPolyline(tmp.data(), int(tmp.size()), tom(c), fechada ? ImDrawFlags_Closed : 0, esp);
    }
    void circulo(ImVec2 o, float r, ImU32 c) override { dl->AddCircleFilled(o, r, tom(c), 0); }
};

// "123 m" (igual a snprintf com "%.0f m", umas cinco vezes mais rapido: ha um rotulo por marcador)
template <size_t N> void texto_metros(char (&t)[N], double d)
{
    memcpy(std::to_chars(t, t + N - 3, d, std::chars_format::fixed, 0).ptr, " m", 3);
}

struct Alvo { const Item *it; double d; int cat; int k = 0; }; // cat: numero no config.lua; k: posicao em categorias

// o mais proximo ainda nao coletado (a lista ja vem por distancia)
const Alvo *primeiro_que_falta(const std::vector<Alvo> &l)
{
    for (const Alvo &a : l) if (!a.it->coletado) return &a;
    return nullptr;
}

som::Tocador tocador;
som::Ritmo ritmo;

void desenhar(reshade::api::effect_runtime *runtime)
{
    tratar_captura(runtime);
    if (soltar_tecla && !runtime->is_key_down(uint32_t(soltar_tecla))) soltar_tecla = 0;
    else if (!soltar_tecla && !capturando_atalho && cfg.atalho && runtime->is_key_pressed(uint32_t(cfg.atalho)) &&
             atalho_bate(runtime->is_key_down(VK_CONTROL), runtime->is_key_down(VK_SHIFT), runtime->is_key_down(VK_MENU)))
    {
        cfg.ativo = !cfg.ativo;
        salvar_config();
    }
    if (!cfg.ativo) return;

    atualizar_no_quadro();
    if (!camera_recente()) return; // jogo pausado/menu/mod parado
    enviar_sinal();

    const ImVec2 tela = ImGui::GetIO().DisplaySize;
    const float W = tela.x, H = tela.y;
    const float esc = std::clamp(cfg.escala, 0.5f, 3.f);
    const float fonte = ImGui::GetFontSize() * esc;
    ImDrawList *dl = ImGui::GetBackgroundDrawList(nullptr);
    PincelImGui pincel(dl);
    Camera agora = camera;
    static const double freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return double(f.QuadPart); }();
    LARGE_INTEGER tique; QueryPerformanceCounter(&tique);
    usando_camera_viva = camera_viva.aplicar(agora, double(tique.QuadPart) / freq, cfg.sincronia / 1000.0);
    Cam cam(agora);

    static std::vector<Alvo> lista; // estaticas so para nao alocar memoria a cada quadro
    static std::vector<int> por_cat;
    lista.clear();
    const Alvo *alvo = nullptr;
    for (const Categoria &c : categorias)
    {
        if (!revelada(c.i)) continue; // categorias escolhidas na aba do add-on
        const double lim = limite(c);
        for (const std::vector<Item> *itens : { &c.itens, &c.coletados })
        {
            if (itens == &c.coletados && !cfg.mostrar_coletados) continue;
            for (const Item &it : *itens)
            {
                if (cfg.esconder_ocultos && it.oculto) continue;
                double d = cam.dist(it.x, it.y, it.z);
                if (lim > 0 && d > lim) continue; // distancia de exibicao da categoria
                lista.push_back({ &it, d, c.i, int(&c - categorias.data()) });
            }
        }
    }
    std::sort(lista.begin(), lista.end(), [](const Alvo &a, const Alvo &b) { return a.d < b.d; });
    alvo = primeiro_que_falta(lista); // a seta e a bussola so seguem o que ainda falta coletar

    if (cfg.som && ritmo.passo(GetTickCount64() / 1000.0, alvo ? alvo->d : -1, cfg.som_alcance, cfg.som_calar ? cfg.som_raio : 0))
        tocador.tocar(som::nota(alvo->d, cfg.som_alcance), cfg.som_volume / 100.0);

    char rotulo[160];
    if (cfg.marcadores)
    {
        // limite POR CATEGORIA: uma categoria com muitos itens perto (ex.: 432 macas)
        // nao pode esconder as outras categorias marcadas
        por_cat.assign(categorias.size() * 2, 0);
        static std::vector<std::pair<const Alvo *, ImVec2>> visiveis;
        visiveis.clear();
        for (const Alvo &a : lista)
        {
            int &n = por_cat[a.k * 2 + a.it->coletado]; // os coletados nao ocupam a vaga dos que faltam
            if (n >= cfg.max_marcadores) continue;
            ImVec2 s;
            if (!cam.projetar(a.it->x, a.it->y, a.it->z, W, H, s) || s.x < -20 || s.x > W + 20 || s.y < -20 || s.y > H + 20) continue;
            ++n;
            visiveis.push_back({ &a, s });
        }
        // do mais longe para o mais perto: o item proximo fica por cima
        for (auto v = visiveis.rbegin(); v != visiveis.rend(); ++v)
        {
            const Alvo &a = *v->first;
            const ImVec2 s = v->second;
            pincel.apagado = a.it->coletado;
            const ImU32 c = cor(a.cat);
            float t;
            if (cfg.icones)
            {
                t = float(std::clamp(17.0 - a.d / 30.0, 10.0, 17.0)) * esc;
                icones::desenhar(pincel, a.cat, s, t, c);
                t *= 1.15f; // contorno
            }
            else
            {
                t = float(std::clamp(13.0 - a.d / 25.0, 5.0, 13.0)) * esc;
                ImVec2 pts[4] = { { s.x, s.y - t }, { s.x + t, s.y }, { s.x, s.y + t }, { s.x - t, s.y } };
                dl->AddConvexPolyFilled(pts, 4, pincel.tom(c));
                dl->AddPolyline(pts, 4, PRETO, ImDrawFlags_Closed, 2.f);
            }
            if (cfg.nomes) snprintf(rotulo, sizeof(rotulo), "%s  %.0f m", a.it->nome.c_str(), a.d);
            else texto_metros(rotulo, a.d);
            ImVec2 tam = ImGui::CalcTextSize(rotulo);
            tam.x *= esc; tam.y *= esc;
            texto_contorno(dl, ImVec2(s.x - tam.x / 2, s.y - t - tam.y - 2), pincel.tom(c), rotulo, fonte);
        }
        pincel.apagado = false;
    }

    if (cfg.seta && alvo)
    {
        ImVec2 s;
        const float margem = 60 * esc;
        bool na_tela = cam.projetar(alvo->it->x, alvo->it->y, alvo->it->z, W, H, s) &&
                       s.x > margem && s.x < W - margem && s.y > margem && s.y < H - margem;
        if (!na_tela)
        {
            double lf, lr, lu;
            cam.local(alvo->it->x, alvo->it->y, alvo->it->z, lf, lr, lu);
            double vx = lr, vy = -lu;
            if (lf <= 1 && std::abs(vx) < 1e-3) vx = 1;
            double n = std::max(1e-6, sqrt(vx * vx + vy * vy));
            vx /= n; vy /= n;
            double rx = std::max(1.f, W / 2 - margem), ry = std::max(1.f, H / 2 - margem); // janela minuscula: sem dividir por zero
            double k = 1 / sqrt((vx / rx) * (vx / rx) + (vy / ry) * (vy / ry));
            float px = float(W / 2 + vx * k), py = float(H / 2 + vy * k);
            float ang = float(atan2(vy, vx));
            ImU32 c = cor(alvo->cat);
            ImVec2 pts[4];
            const float da[4] = { 0.f, 2.5f, 3.14159f, -2.5f }, raio[4] = { 26.f, 14.f, 6.f, 14.f };
            for (int i = 0; i < 4; ++i) pts[i] = ImVec2(px + raio[i] * esc * cosf(ang + da[i]), py + raio[i] * esc * sinf(ang + da[i]));
            dl->AddTriangleFilled(pts[0], pts[1], pts[2], c);
            dl->AddTriangleFilled(pts[0], pts[2], pts[3], c);
            dl->AddPolyline(pts, 4, PRETO, ImDrawFlags_Closed, 2.f);
            texto_metros(rotulo, alvo->d);
            ImVec2 tam = ImGui::CalcTextSize(rotulo);
            texto_contorno(dl, ImVec2(px - float(vx) * 40 * esc - tam.x * esc / 2, py - float(vy) * 40 * esc - tam.y * esc / 2), c, rotulo, fonte * 1.15f);
        }
    }

    if (cfg.bussola)
    {
        const float larg = std::min(700.f * esc, W * 0.45f);
        const float x0 = W / 2 - larg / 2, x1 = W / 2 + larg / 2, yb = 34 * esc;
        const ImU32 cinza = IM_COL32(200, 200, 200, 230);
        dl->AddLine(ImVec2(x0, yb), ImVec2(x1, yb), PRETO, 4.f);
        dl->AddLine(ImVec2(x0, yb), ImVec2(x1, yb), cinza, 2.f);
        for (int a = -90; a <= 90; a += 15)
        {
            float xx = W / 2 + a / 90.f * larg / 2;
            dl->AddLine(ImVec2(xx, yb - (a % 45 == 0 ? 6 : 3) * esc), ImVec2(xx, yb), cinza, 1.f);
        }
        texto_contorno(dl, ImVec2(W / 2 - 4 * esc, yb - 20 * esc), IM_COL32_WHITE, "v", fonte);
        por_cat.assign(categorias.size(), 0); // ate 20 pontos por categoria na bussola
        float alvo_x = -1;
        for (const Alvo &a : lista)
        {
            if (a.it->coletado || por_cat[a.k]++ >= 20) continue;
            double ru = cam.rumo(a.it->x, a.it->y);
            if (std::abs(ru) > 90) continue;
            float xx = float(W / 2 + ru / 90 * larg / 2);
            bool eh_alvo = alvo && a.it == alvo->it;
            float r = (eh_alvo ? 6.f : 3.f) * esc;
            if (!eh_alvo || !cfg.icones)
            {
                dl->AddCircleFilled(ImVec2(xx, yb + 4 * esc + r), r + 1, PRETO, 0);
                dl->AddCircleFilled(ImVec2(xx, yb + 4 * esc + r), r, cor(std::abs(a.cat)), 0);
            }
            if (eh_alvo) alvo_x = xx;
        }
        if (alvo_x >= 0) // por ultimo, para os pontos vizinhos nao cobrirem o alvo
        {
            const Alvo &a = *alvo;
            const float xx = alvo_x;
            if (cfg.icones) icones::desenhar(pincel, a.cat, ImVec2(xx, yb + 11 * esc), 9 * esc, cor(std::abs(a.cat)));
            {
                texto_metros(rotulo, a.d);
                ImVec2 tam = ImGui::CalcTextSize(rotulo);
                texto_contorno(dl, ImVec2(xx - tam.x * esc / 2, yb + (cfg.icones ? 23 : 18) * esc), cor(alvo->cat), rotulo, fonte);
            }
        }
        if (alvo)
        {
            double ru = cam.rumo(alvo->it->x, alvo->it->y);
            if (std::abs(ru) > 90)
                texto_contorno(dl, ImVec2(ru > 0 ? x1 + 10 * esc : x0 - 22 * esc, yb - 10 * esc), cor(alvo->cat), ru > 0 ? ">>" : "<<", fonte * 1.2f);
        }
    }
}

// nome da categoria no idioma da interface (o mod envia os dois)
const std::string &nome_cat(const Categoria &c)
{
    const std::string &n = em_pt() ? c.nome_pt : em_zh() ? c.nome_zh : c.nome_en;
    return n.empty() ? c.nome : n;
}

// ---------------------------------------------------------------------------
// teleporte: o add-on pede, o mod Lua move o jogador (em ate meio segundo)
// ---------------------------------------------------------------------------
ULONGLONG comando_enviado = 0; // quando saiu o ultimo comando (0 = nenhum)

// acrescenta uma linha a comandos.txt, que o mod le e apaga
bool enviar_comando(std::string linha)
{
    linha.erase(std::remove_if(linha.begin(), linha.end(), [](unsigned char c) { return c < 32; }), linha.end());
    linha += "\n";
    HANDLE h = CreateFileW(arq_comandos.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    const bool ok = WriteFile(h, linha.data(), DWORD(linha.size()), &n, nullptr) && n == linha.size();
    CloseHandle(h);
    if (ok) comando_enviado = GetTickCount64();
    return ok;
}

void teleportar(int categoria, const std::string &nome)
{
    enviar_comando("teleportar " + std::to_string(categoria) + " " + nome);
}

// direcao em relacao a camera: 0 = a frente, positivo = a direita
const char *direcao(double rumo)
{
    const double a = std::abs(rumo);
    if (a <= 22.5) return TR("ahead", "a frente");
    if (a > 157.5) return TR("behind", "atras");
    const bool d = rumo > 0;
    if (a <= 67.5) return d ? TR("ahead right", "frente-direita") : TR("ahead left", "frente-esquerda");
    if (a <= 112.5) return d ? TR("right", "direita") : TR("left", "esquerda");
    return d ? TR("behind right", "atras-direita") : TR("behind left", "atras-esquerda");
}

// itens das categorias reveladas, do mais perto ao mais longe (sem o limite de distancia da tela)
std::vector<Alvo> itens_proximos(const Cam &cam)
{
    std::vector<Alvo> l;
    for (const Categoria &c : categorias)
        if (revelada(c.i))
            for (const std::vector<Item> *itens : { &c.itens, &c.coletados })
                for (const Item &it : *itens)
                    if ((!it.coletado || cfg.mostrar_coletados) && !(cfg.esconder_ocultos && it.oculto)) l.push_back({ &it, cam.dist(it.x, it.y, it.z), c.i });
    std::sort(l.begin(), l.end(), [](const Alvo &a, const Alvo &b) { return a.d < b.d; });
    return l;
}

void secao_teleporte()
{
    if (!cfg.ativo) atualizar_no_quadro(); // com os marcadores desligados ninguem mais le os arquivos
    if (!camera_recente() || categorias.empty())
    {
        ImGui::TextDisabled("%s", TR("Load a save to see the items.", "Carregue um save para ver os itens."));
        return;
    }
    const Cam cam(camera);
    const std::vector<Alvo> lista = itens_proximos(cam);
    char txt[160];
    const Alvo *const falta = primeiro_que_falta(lista);
    ImGui::BeginDisabled(!falta);
    if (ImGui::Button(TR("Teleport to the nearest###telep", "Teleportar para o mais proximo###telep")) && falta) teleportar(falta->cat, falta->it->nome);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!pode_voltar);
    if (ImGui::Button(TR("Go back###volta", "Voltar###volta"))) enviar_comando("voltar");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!pode_origem);
    if (ImGui::Button(TR("Original position###origem", "Posicao original###origem"))) enviar_comando("origem");
    ImGui::EndDisabled();
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 200, 60, 255));
    ImGui::TextWrapped("%s", TR("Warning: far away areas may not be loaded. You can fall into the void or the game can crash. Save first.",
                                "Aviso: areas distantes podem nao estar carregadas. Voce pode cair no vazio ou o jogo pode travar. Salve antes."));
    ImGui::PopStyleColor(1);
    ImGui::TextDisabled("%s", TR("Go back = before the last teleport. Original position = last solid ground before the jumps.",
                                 "Voltar = antes do ultimo teleporte. Posicao original = ultimo chao firme antes dos saltos."));
    // o mod apaga o arquivo ao ler; se ele continua la, o mod nao esta respondendo
    if (comando_enviado && GetTickCount64() - comando_enviado > 3000 && GetFileAttributesW(arq_comandos.c_str()) != INVALID_FILE_ATTRIBUTES)
        ImGui::TextUnformatted(TR("The mod did not answer. Is the game paused?", "O mod nao respondeu. O jogo esta pausado?"));
    ImGui::TextDisabled("%s", TR("Items of the checked categories, nearest first.",
                                 "Itens das categorias marcadas, do mais perto ao mais longe."));
    if (lista.empty())
    {
        ImGui::TextDisabled("%s", TR("No items of the checked categories on this map.", "Nenhum item das categorias marcadas neste mapa."));
        return;
    }
    const float alt = ImGui::GetFrameHeight();
    const size_t n = std::min<size_t>(lista.size(), 40);
    if (ImGui::BeginChild("##itens", ImVec2(0, (alt + 4) * float(std::min<size_t>(n, 9)) + 10), ImGuiChildFlags_Borders, 0))
    {
        PincelImGui pincel(ImGui::GetWindowDrawList());
        for (size_t k = 0; k < n; ++k)
        {
            const Alvo &a = lista[k];
            ImGui::PushID(int(k));
            if (ImGui::Button(TR("Teleport###t", "Teleportar###t"))) teleportar(a.cat, a.it->nome);
            ImGui::SameLine();
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(alt, alt));
            pincel.apagado = a.it->coletado;
            icones::desenhar(pincel, cfg.icones ? a.cat : 0, ImVec2(p.x + alt / 2, p.y + alt / 2), alt * .44f, cor(a.cat));
            ImGui::SameLine();
            ImGui::AlignTextToFramePadding();
            const char *nome = "";
            for (const Categoria &c : categorias) if (c.i == a.cat) nome = nome_cat(c).c_str();
            const double dz = (a.it->z - cam.z) / 100;
            snprintf(txt, sizeof(txt), "%.0f m  %s  (%+.0f m)  %s%s", a.d, direcao(cam.rumo(a.it->x, a.it->y)), dz, nome,
                     a.it->coletado ? TR("  [collected]", "  [coletado]") : "");
            ImGui::TextUnformatted(txt);
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

// aba de configuracoes em ReShade > Add-ons
void configuracoes(reshade::api::effect_runtime *runtime)
{
    bool mudou = false;
    char rotulo[256];
    ImFont *const fonte_atual = ImGui::GetFont();
    fonte_chinesa = fonte_atual->IsGlyphInFont(0x5541) && fonte_atual->IsGlyphInFont(0x7075) && fonte_atual->IsGlyphInFont(0x955C);
    snprintf(rotulo, sizeof(rotulo), TR("Enable reveal (%s)###ativo", "Ativar revelacao (%s)###ativo"), nome_atalho().c_str());
    mudou |= ImGui::Checkbox(rotulo, &cfg.ativo);
    if (capturando_atalho)
    {
        ImGui::TextUnformatted(TR("Press the new shortcut (Esc cancels)...", "Pressione o novo atalho (Esc cancela)..."));
        if (runtime->is_key_pressed(VK_ESCAPE)) capturando_atalho = false;
        for (int vk = 8; capturando_atalho && vk <= 0xFE; ++vk)
            if (tecla_valida(vk) && runtime->is_key_pressed(uint32_t(vk)))
            {
                cfg.atalho = vk;
                cfg.atalho_ctrl = runtime->is_key_down(VK_CONTROL);
                cfg.atalho_shift = runtime->is_key_down(VK_SHIFT);
                cfg.atalho_alt = runtime->is_key_down(VK_MENU);
                capturando_atalho = false;
                soltar_tecla = vk;
                mudou = true;
            }
    }
    else
    {
        if (ImGui::SmallButton(TR("Change shortcut###mudaatalho", "Mudar atalho###mudaatalho"))) capturando_atalho = true;
        ImGui::SameLine();
        if (ImGui::SmallButton(TR("No shortcut###sematalho", "Sem atalho###sematalho"))) { cfg.atalho = 0; mudou = true; }
    }
    if (ImGui::Checkbox(TR("PrintScreen saves to the Steam screenshot library###captura",
                           "PrintScreen salva na biblioteca de capturas da Steam###captura"), &cfg.captura_steam))
    {
        mudou = true;
        ajustar_tecla_captura();
    }
    ImGui::TextDisabled("%s", TR("Takes effect the next time the game starts. Turn it off if PrintScreen is already your Steam key.",
                                 "Vale na proxima abertura do jogo. Desligue se o PrintScreen ja for a sua tecla na Steam."));

    if (ImGui::CollapsingHeader(TR("Reveal methods###metodos", "Metodos de revelacao###metodos"), ImGuiTreeNodeFlags_DefaultOpen))
    {
        mudou |= ImGui::Checkbox(TR("Item markers (through walls)###marc", "Marcadores nos itens (atraves das paredes)###marc"), &cfg.marcadores);
        mudou |= ImGui::Checkbox(TR("Item icons (off = diamonds)###icones", "Icones dos itens (desligado = losangos)###icones"), &cfg.icones);
        mudou |= ImGui::Checkbox(TR("Show actor name on marker###nomes", "Mostrar nome do ator no marcador###nomes"), &cfg.nomes);
        mudou |= ImGui::Checkbox(TR("Screen-edge arrow to the nearest###seta", "Seta na borda para o mais proximo###seta"), &cfg.seta);
        mudou |= ImGui::Checkbox(TR("Compass at the top###bussola", "Bussola no topo###bussola"), &cfg.bussola);
        if (ImGui::Checkbox(TR("Proximity sound###som", "Som de proximidade###som"), &cfg.som)) { mudou = true; tocador.tentar_de_novo(); }
        if (cfg.som)
        {
            ImGui::Indent(22.f);
            mudou |= ImGui::SliderInt(TR("Range###somalc", "Alcance###somalc"), &cfg.som_alcance, 10, 200, "%d m", ImGuiSliderFlags_AlwaysClamp);
            mudou |= ImGui::SliderInt(TR("Volume###somvol", "Volume###somvol"), &cfg.som_volume, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp);
            mudou |= ImGui::Checkbox(TR("Silence when close to the item###somcalar", "Silenciar ao chegar perto do item###somcalar"), &cfg.som_calar);
            if (cfg.som_calar)
                mudou |= ImGui::SliderInt(TR("Silence radius###somraio", "Raio de silencio###somraio"), &cfg.som_raio, 1, 50, "%d m", ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::SmallButton(TR("Test sound###somteste", "Testar som###somteste"))) { tocador.tentar_de_novo(); tocador.tocar(493.88, cfg.som_volume / 100.0); }
            ImGui::TextDisabled("%s", TR("Follows the nearest item still missing. Faster = closer.", "Segue o item que falta mais perto. Mais rapido = mais perto."));
            ImGui::Unindent(22.f);
        }
        mudou |= ImGui::SliderInt(TR("Max. markers per category###maxm", "Max. de marcadores por categoria###maxm"), &cfg.max_marcadores, 1, 300);
        mudou |= ImGui::SliderFloat(TR("Scale###esc", "Escala###esc"), &cfg.escala, 0.5f, 3.f, "%.2f");
        mudou |= ImGui::SliderInt(TR("Camera sync###sinc", "Sincronia da camera###sinc"), &cfg.sincronia, -40, 60, "%d ms", ImGuiSliderFlags_AlwaysClamp);
        ImGui::TextDisabled("%s", TR("Turning the camera: icons drag behind = lower it; icons run ahead = raise it. 0 = off.",
                                     "Ao girar a camera: icones atrasados = diminua; icones adiantados = aumente. 0 = desligado."));
    }

    if (ImGui::CollapsingHeader(TR("Revealed categories###cats", "Categorias reveladas###cats"), ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::TextDisabled("%s", TR("Each collectible type is toggled separately (independent of F5/meter).",
                                     "Cada tipo de coletavel liga/desliga separadamente (independe do F5/medidor)."));
        mudou |= ImGui::Checkbox(TR("Show items already collected (New Game+), in gray###coletados",
                                    "Mostrar itens ja coletados (Novo Jogo+), em cinza###coletados"), &cfg.mostrar_coletados);
        if (categorias.empty())
            ImGui::TextDisabled("%s", TR("Waiting for estado.json from the Lua mod...", "Aguardando estado.json do mod Lua..."));
        for (const Categoria &c : categorias)
        {
            ImGui::PushID(c.i);
            const ImVec2 canto = ImGui::GetCursorScreenPos();
            const float lado = ImGui::GetFrameHeight();
            ImGui::Dummy(ImVec2(lado + 4, lado));
            PincelImGui legenda(ImGui::GetWindowDrawList());
            icones::desenhar(legenda, cfg.icones ? c.i : 0, ImVec2(canto.x + lado / 2 + 2, canto.y + lado / 2), lado * .46f, cor(c.i));
            ImGui::SameLine();
            bool v = revelada(c.i);
            snprintf(rotulo, sizeof(rotulo), TR("%s  [%s]  (%d on map)###rev", "%s  [%s]  (%d no mapa)###rev"),
                     nome_cat(c).c_str(), c.conteudo.c_str(), c.total);
            if (ImGui::Checkbox(rotulo, &v)) { definir_revelada(c.i, v); mudou = true; }
            ImGui::Indent(22.f);
            int aj = ajuste_distancia(c.i);
            char fmt[96];
            const std::string do_mod = c.dist > 0 ? std::to_string(int(c.dist)) + " m" : TR("no limit", "sem limite");
            if (aj < 0) snprintf(fmt, sizeof(fmt), TR("follow mod (%s)", "segue o mod (%s)"), do_mod.c_str());
            else if (aj == 0) snprintf(fmt, sizeof(fmt), "%s", TR("no limit", "sem limite"));
            else snprintf(fmt, sizeof(fmt), "%%d m");
            ImGui::SetNextItemWidth(220.f);
            if (ImGui::SliderInt(TR("distance###d", "distancia###d"), &aj, -1, 1000, fmt, ImGuiSliderFlags_AlwaysClamp))
            {
                definir_ajuste_distancia(c.i, aj);
                mudou = true;
            }
            ImGui::Unindent(22.f);
            ImGui::PopID();
        }
        if (ImGui::SmallButton(TR("Check all###todas", "Marcar todas###todas"))) { cfg.ocultas = ","; mudou = true; }
        ImGui::SameLine();
        if (ImGui::SmallButton(TR("Uncheck all###nenhuma", "Desmarcar todas###nenhuma")))
        {
            for (const Categoria &c : categorias) definir_revelada(c.i, false);
            mudou = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(TR("Only the meter/F5 one###so", "So a do medidor/F5###so")))
        {
            for (const Categoria &c : categorias) definir_revelada(c.i, c.i == categoria_atual);
            mudou = true;
        }
        ImGui::TextDisabled("%s", TR("Display distance (drag to the far left = follow the mod; 0 = no limit):",
                                     "Distancia de exibicao (arraste ate o fim esquerdo = seguir o mod; 0 = sem limite):"));
        const int rapidos[] = { -1, 50, 100, 150, 300, 0 };
        const char *nomes[] = { TR("All: from mod###r0", "Todas: do mod###r0"), "50 m###r1", "100 m###r2", "150 m###r3", "300 m###r4",
                                TR("No limit###r5", "Sem limite###r5") };
        for (int k = 0; k < 6; ++k)
        {
            if (k) ImGui::SameLine();
            if (ImGui::SmallButton(nomes[k]))
            {
                for (const Categoria &c : categorias) definir_ajuste_distancia(c.i, rapidos[k]);
                mudou = true;
            }
        }
        ImGui::TextWrapped("%s", TR("Performance: long distances or \"No limit\" show many icons at once and can make the game heavier.",
                                    "Desempenho: distancias longas ou \"Sem limite\" mostram muitos icones ao mesmo tempo e podem pesar no jogo."));
    }

    if (ImGui::CollapsingHeader(TR("Nearest items and teleport###teleporte", "Itens proximos e teleporte###teleporte"), ImGuiTreeNodeFlags_DefaultOpen))
        secao_teleporte();

    if (ImGui::CollapsingHeader(TR("Reveal filter###filtro", "Filtro da revelacao###filtro")))
    {
        mudou |= ImGui::Checkbox(TR("Don't reveal hidden items###ocultos", "Nao revelar itens ocultos###ocultos"), &cfg.esconder_ocultos);
        ImGui::PushTextWrapPos(0.f);
        ImGui::TextDisabled("%s", TR("Hides items that exist on the map but that the game keeps invisible right now, for example until a mission event. "
                                     "Turn it on if you reach an icon and find nothing there.",
                                     "Esconde itens que existem no mapa, mas que o jogo mantem invisiveis neste momento, por exemplo ate um evento da missao. "
                                     "Marque se voce chegar a um icone e nao encontrar nada."));
        ImGui::PopTextWrapPos();
    }

    if (ImGui::CollapsingHeader("Language / Idioma###idioma"))
    {
        mudou |= ImGui::RadioButton("Follow mod / Segue o mod###l0", &cfg.idioma, 0);
        ImGui::SameLine();
        mudou |= ImGui::RadioButton("English###l1", &cfg.idioma, 1);
        ImGui::SameLine();
        mudou |= ImGui::RadioButton("Portugues (Brasil)###l2", &cfg.idioma, 2);
        ImGui::SameLine();
        mudou |= ImGui::RadioButton(fonte_chinesa ? "\xE7\xAE\x80\xE4\xBD\x93\xE4\xB8\xAD\xE6\x96\x87###l3" : "Chinese (Simplified)###l3", &cfg.idioma, 3);
        if (quer_zh() && !fonte_chinesa)
        {
            ImGui::TextUnformatted("The current ReShade font has no Chinese characters.");
            if (usar_fonte_chinesa) ImGui::TextUnformatted("Font set. Restart the game to see the panel in Chinese.");
            else if (ImGui::SmallButton("Use the Windows Chinese font (Microsoft YaHei)"))
            {
                usar_fonte_chinesa = true;
                aplicar_fonte_chinesa(true);
            }
        }
        ImGui::TextDisabled(TR("Mod language: %s", "Idioma do mod: %s"), idioma_mod.c_str());
    }
    if (mudou) salvar_config();

    if (ImGui::CollapsingHeader(TR("Status###estado", "Estado###estado")))
    {
        double idade = idade_camera();
        int total = 0, rev = 0;
        for (const auto &c : categorias) { total += c.total; if (revelada(c.i)) rev += c.total; }
        if (idade > 1e8) ImGui::TextDisabled("%s", TR("camera.json not found - is the Lua mod running?", "camera.json nao encontrado - o mod Lua esta rodando?"));
        else ImGui::TextDisabled(TR("camera.json: %.1f s ago | %d items on map | %d revealed", "camera.json: %.1f s atras | %d itens no mapa | %d revelados"), idade, total, rev);
        ImGui::TextDisabled("%s", usando_camera_viva ? TR("Camera: live (every frame)", "Camera: ao vivo (a cada quadro)")
                                                     : TR("Camera: from file (every 50 ms)", "Camera: pelo arquivo (a cada 50 ms)"));
    }
}

// uma excecao de C++ (ex.: falta de memoria) nao pode sair daqui para o ReShade: fecharia o jogo
template <void (*F)(reshade::api::effect_runtime *)>
void protegido(reshade::api::effect_runtime *runtime)
{
    static bool avisou = false;
    try { F(runtime); }
    catch (...)
    {
        if (!avisou) reshade::log::message(reshade::log::level::error, "RevelaZunidores: unexpected error while drawing; frame skipped.");
        avisou = true;
    }
}
} // namespace

// o ReShade chama antes de descarregar o add-on, fora do DllMain (onde fechar o som poderia travar)
extern "C" __declspec(dllexport) void AddonUninit(HMODULE, HMODULE) { tocador.fechar(); }

BOOL APIENTRY DllMain(HMODULE modulo, DWORD motivo, LPVOID reservado)
{
    switch (motivo)
    {
    case DLL_PROCESS_ATTACH:
        if (!reshade::register_addon(modulo)) return FALSE;
        definir_caminhos(modulo);
        carregar_config();
        ajustar_tecla_captura();
        reshade::get_config_value(nullptr, "RevelaZunidores", "FonteChinesa", usar_fonte_chinesa);
        // so com o chines escolhido: quem voltou a outro idioma e limpou a fonte fica com a padrao
        if (usar_fonte_chinesa && cfg.idioma == 3) aplicar_fonte_chinesa(false);
        else if (usar_fonte_chinesa)
        {
            usar_fonte_chinesa = false;
            reshade::set_config_value(nullptr, "RevelaZunidores", "FonteChinesa", false);
        }
        reshade::register_event<reshade::addon_event::reshade_overlay>(protegido<desenhar>);
        reshade::register_overlay(nullptr, protegido<configuracoes>);
        break;
    case DLL_PROCESS_DETACH:
        if (!reservado) tocador.fechar(); // so ao descarregar o add-on; no fim do processo o Windows cuida disso
        reshade::unregister_overlay(nullptr, protegido<configuracoes>);
        reshade::unregister_event<reshade::addon_event::reshade_overlay>(protegido<desenhar>);
        reshade::unregister_addon(modulo);
        break;
    }
    return TRUE;
}
