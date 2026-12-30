-- RevelaZunidores: mostra onde estao os colecionaveis do mapa atual.
--
-- Teclas no jogo (padrao; mude em TECLAS no config.lua):
--   F5 = troca a categoria
--   F6 = lista as classes de atores do mapa em classes.txt
--   F7 = lista os itens da categoria em encontrados.txt e no console
--   F8 = teleporta para o proximo item da categoria
--   Ctrl+R = recarrega todos os mods (recurso do UE4SS)
--
-- Janela de menu (menu\menu_revela.pyw):
--   o mod grava estado.json a cada INTERVALO_MS e le comandos.txt
--   (comandos: recarregar | atualizar | categoria <n> | teleportar <n> <nome do ator> | voltar | origem)

local UEHelpers = require("UEHelpers")

local PASTA_MOD = (debug.getinfo(1, "S").source:gsub("^@", ""):gsub("[/\\]Scripts[/\\]main%.lua$", ""))
package.path = PASTA_MOD .. "/Scripts/?.lua;" .. package.path
package.loaded["config"] = nil
local cfg = require("config")
package.loaded["coletados"] = nil
local coletados = require("coletados")
package.loaded["posicoes"] = nil
local okPos, POSICOES = pcall(require, "posicoes")
if not okPos then POSICOES = {} end
local MENU = cfg.MENU or { ATIVO = false }

local ARQ_ESTADO = PASTA_MOD .. "/estado.json"
local ARQ_COMANDOS = PASTA_MOD .. "/comandos.txt"

-- idioma: "en" (padrao), "pt-BR" ou "zh-CN"; pode mudar ao vivo com o comando "idioma"
package.loaded["textos_zh"] = nil
local ZH = require("textos_zh")
local IDIOMAS = { ["en"] = true, ["pt-BR"] = true, ["zh-CN"] = true }
local idioma = IDIOMAS[cfg.IDIOMA] and cfg.IDIOMA or "en"
local function L(en, pt)
    if idioma == "pt-BR" then return pt end
    return idioma == "zh-CN" and ZH[en] or en
end
local function nomeCat(c)
    if idioma == "pt-BR" then return c.nome end
    return idioma == "zh-CN" and c.nome_zh or c.nome_en or c.nome
end
local function refCat(c)
    if idioma == "pt-BR" then return c.referencia end
    return idioma == "zh-CN" and c.referencia_zh or c.referencia_en or c.referencia
end

local function log(msg)
    print("[RevelaZunidores] " .. msg .. "\n")
end

local categoriaAtual = cfg.CATEGORIA_INICIAL or 1
local indice = 0 -- posicao do F8 na lista atual
local function categoria() return cfg.CATEGORIAS[categoriaAtual] end

---------------------------------------------------------------------------
-- utilitarios
---------------------------------------------------------------------------
local function escrever(nome, linhas)
    local f = io.open(PASTA_MOD .. "/" .. nome, "w")
    if not f then
        log(L("Could not write ", "Nao consegui gravar ") .. nome)
        return
    end
    f:write(table.concat(linhas, "\n"), "\n")
    f:close()
    log(L("Saved to ", "Salvo em ") .. PASTA_MOD .. "/" .. nome)
end

local function contem(texto, lista)
    local t = texto:lower()
    for _, p in ipairs(lista) do
        if t:find(p:lower(), 1, true) then return true end
    end
    return false
end

-- REGRAS PARA NAO DERRUBAR O JOGO (o pcall nao segura leitura de memoria invalida):
--   1. confira valido(o) antes de chamar GetFName, GetClass ou qualquer funcao de um objeto;
--      propriedade vazia chega como objeto nulo, e o UE4SS nao confere isso
--   2. nunca guarde um ator para o proximo tick: ao descarregar uma area (trem, elevador) o jogo
--      libera a memoria dele, e ate o IsValid le essa memoria. O cache guarda so nome e posicao
local function lerValido(o) return o:IsValid() end
local function valido(o)
    if o == nil then return false end
    local ok, v = pcall(lerValido, o)
    return ok and v == true
end

local function lerNomeClasse(ator)
    local cls = ator:GetClass()
    return cls:IsValid() and cls:GetFName():ToString() or nil
end
local function nomeClasse(ator)
    local ok, nome = pcall(lerNomeClasse, ator)
    return ok and nome or "?"
end

-- igual a nomeClasse, mas para percorrer milhares de atores: le o nome uma vez por classe.
-- O endereco da classe (so um numero) serve de chave; crie um leitor novo a cada varredura
local function lerEnderecoClasse(ator) return ator:GetClass():GetAddress() end
local function leitorDeClasses()
    local nomes = {}
    return function(ator)
        local ok, e = pcall(lerEnderecoClasse, ator)
        if not ok then return "?" end
        if not nomes[e] then nomes[e] = nomeClasse(ator) end
        return nomes[e]
    end
end

-- [indice da categoria] = true para cada categoria da classe. Depende so do config.lua
local categoriasPorClasse = {}
local function categoriasDaClasse(classe)
    local cats = categoriasPorClasse[classe]
    if not cats then
        cats = {}
        for i, c in ipairs(cfg.CATEGORIAS) do
            if not c.reservada and contem(classe, c.palavras) and not contem(classe, cfg.IGNORAR) then cats[i] = true end
        end
        categoriasPorClasse[classe] = cats
    end
    return cats
end

local function casaCaminho(c, ator)
    if not c.caminho then return true end
    local ok, nome = pcall(function() return ator:GetFullName() end)
    return ok and contem(nome, { c.caminho })
end

-- cenario que usa a mesma classe do colecionavel (ignorar_nomes no config.lua)
local function nomeIgnorado(c, nome) return c.ignorar_nomes ~= nil and contem(nome, c.ignorar_nomes) end

-- item que o jogador ja obteve (inclusive na campanha anterior, no Novo Jogo+)
local function jaObtido(c, ator, classe)
    return cfg.OCULTAR_COLETADOS ~= false and coletados.jaObtido(c.registro, ator, classe)
end

local function jogador()
    local pc = UEHelpers.GetPlayerController()
    if not pc or not pc:IsValid() then return nil end
    local pawn = pc.Pawn
    if not pawn or not pawn:IsValid() then return nil end
    return pc, pawn
end

-- angulo relativo a camera: 0 = a frente, positivo = a direita (-180..180)
local function anguloRelativo(yaw, dx, dy)
    return (math.deg(math.atan(dy, dx)) - yaw + 540) % 360 - 180
end

local function distanciaAte(it, origem)
    local dx, dy, dz = it.x - origem.X, it.y - origem.Y, it.z - origem.Z
    return math.sqrt(dx * dx + dy * dy + dz * dz) / 100
end

local function direcaoTexto(rel)
    local nomes = {
        { 22.5, "a frente" }, { 67.5, "frente-direita" }, { 112.5, "a direita" },
        { 157.5, "tras-direita" }, { 180.1, "atras" },
    }
    local abs = math.abs(rel)
    for _, n in ipairs(nomes) do
        if abs <= n[1] then
            local d = n[2]
            if rel < 0 then d = d:gsub("direita", "esquerda") end
            return d
        end
    end
    return "?"
end

---------------------------------------------------------------------------
-- cache de itens por categoria (usado pela janela de menu)
--   cache[i] = { classes = { [nomeClasse] = grupo }, itens = { item }, coletados = { item } }
--   grupo = { proximo = tick da proxima leitura, perto = tem item a pegar por perto,
--             lista = { item }, porEndereco = { [endereco do ator] = item }, coberto = outra classe ja o inclui }
--   item  = { nome, classe, x, y, z, oculto, obtido, reler = tick da proxima leitura completa }
-- O endereco e so um numero, para reconhecer o ator na leitura seguinte: nunca volta a ser um ator.
--
-- Cada FindAllOf percorre TODOS os objetos do jogo. Por isso as classes sao lidas em ticks
-- diferentes, e as que nao tem item a pegar por perto, com menos frequencia.
---------------------------------------------------------------------------
local function emTicks(ms) return math.max(1, math.floor(ms / (MENU.INTERVALO_MS or 500) + 0.5)) end
local TICKS_PERTO = emTicks(MENU.INTERVALO_ITENS_MS or 1000)
local TICKS_LONGE = math.max(TICKS_PERTO, emTicks(3000))
local TICKS_RELER = emTicks(5000) -- item longe: posicao e situacao sao relidas a cada 5 a 10 s
local PERTO_M = 60

local tick = 0
local cache = {}
local contornoAplicado = {} -- nome do ator -> valor de stencil aplicado
local registroLido = {}     -- registro do coletados.lua -> tick da ultima leitura
local lerTudo = false       -- le todas as classes no proximo tick (teleporte, pedido do menu)
local function zerarCache()
    cache, contornoAplicado, registroLido = {}, {}, {}
    for i = 1, #cfg.CATEGORIAS do cache[i] = { classes = {}, itens = {}, coletados = {}, todos = {}, todosColetados = {} } end
end
zerarCache()

-- Varredura pesada: passa por todos os atores para descobrir quais classes
-- pertencem a cada categoria.
local function descobrirClasses()
    local n, classeDe = 0, leitorDeClasses()
    for _, a in ipairs(FindAllOf("Actor") or {}) do
        if a:IsValid() then
            n = n + 1
            local classe = classeDe(a)
            for i in pairs(categoriasDaClasse(classe)) do
                local classes = cache[i].classes
                classes[classe] = classes[classe] or { proximo = 0, lista = {}, porEndereco = {} }
            end
        end
    end
    return n
end

-- rele um registro de itens obtidos: a cada tick no maximo, ou a cada TICKS_LONGE se nao ha pressa
local function atualizarRegistro(registro, pressa, pc, pawn)
    if not registro or cfg.OCULTAR_COLETADOS == false then return end
    if tick - (registroLido[registro] or -TICKS_LONGE) < (pressa and 1 or TICKS_LONGE) then return end
    registroLido[registro] = tick
    if not coletados.atualizar(pc, pawn, registro) then return end
    for i, c in ipairs(cfg.CATEGORIAS) do -- o registro mudou: confere de novo todos os itens dele
        if c.registro == registro then
            for _, g in pairs(cache[i].classes) do g.porEndereco = {} end
        end
    end
end

local function lerNome(ator) return ator:GetFName():ToString() end
local function lerPosicao(ator)
    local p = ator:K2_GetActorLocation()
    return { X = p.X, Y = p.Y, Z = p.Z }
end
local function lerOculto(ator) return ator.bHidden end
local function lerItem(c, a, antigo)
    if not casaCaminho(c, a) then return { fora = true } end
    local okN, nome = pcall(lerNome, a)
    local okP, p = pcall(lerPosicao, a)
    if not (okN and okP) then return nil end
    if nomeIgnorado(c, nome) then return { fora = true } end
    local classe = antigo and antigo.nome == nome and antigo.classe or nomeClasse(a)
    local okH, oculto = pcall(lerOculto, a)
    return { nome = nome, classe = classe, x = p.X, y = p.Y, z = p.Z,
        oculto = okH and oculto == true, obtido = jaObtido(c, a, classe) }
end

-- le os atores de uma classe. Os que estao longe e ja sao conhecidos so passam pelo IsValid
local function lerGrupo(c, classe, classes, origem, atores)
    local g = classes[classe]
    local antigos = g.porEndereco
    g.lista, g.porEndereco, g.perto = {}, {}, false
    for k, a in ipairs(FindAllOf(classe) or {}) do
        if a:IsValid() then
            local e = a:GetAddress()
            local it = antigos[e]
            if not it or tick >= it.reler or (not it.fora and distanciaAte(it, origem) <= PERTO_M) then
                it = lerItem(c, a, it)
                if it then it.reler = tick + TICKS_RELER + k % TICKS_RELER end
            end
            g.porEndereco[e] = it
            if it and not it.fora then
                g.lista[#g.lista + 1] = it
                if not it.obtido and distanciaAte(it, origem) <= PERTO_M then g.perto = true end
                if atores and not atores[it.nome] then atores[it.nome] = a end
                -- FindAllOf inclui as classes derivadas: elas nao precisam de busca propria
                if it.classe ~= classe and classes[it.classe] then classes[it.classe].coberto = true end
            end
        end
    end
end

-- os ja obtidos vao separados: o painel do ReShade pode mostrar em outra cor
local function juntarGrupos(k)
    local nomes = {}
    k.itens, k.coletados = {}, {}
    for _, g in pairs(k.classes) do
        for _, it in ipairs(g.coberto and {} or g.lista) do
            -- areas diferentes repetem nomes (ex.: os 17 zunidores da DLC3 usam 8 nomes)
            local chave = string.format("%s|%.0f|%.0f|%.0f", it.nome, it.x / 100, it.y / 100, it.z / 100)
            if not nomes[chave] then
                nomes[chave] = true
                local lista = it.obtido and k.coletados or k.itens
                lista[#lista + 1] = it
            end
        end
    end
end

-- Varredura leve: so as classes ja conhecidas que estao na vez. Se "atores" vier, recebe os atores
-- lidos, por categoria e nome; eles so valem ate o fim deste tick (ver as regras em valido)
local function atualizarItens(pc, pawn, origem, atores)
    local tudo, n = lerTudo, 0
    lerTudo = false
    for i, c in ipairs(cfg.CATEGORIAS) do
        local classes, mudou = cache[i].classes, false
        if atores then atores[i] = {} end
        for classe, g in pairs(classes) do
            if not g.coberto and (tudo or tick >= g.proximo) then
                atualizarRegistro(c.registro, tudo or g.perto, pc, pawn)
                lerGrupo(c, classe, classes, origem, atores and atores[i])
                n, mudou = n + 1, true
                local espera = g.perto and TICKS_PERTO or TICKS_LONGE
                -- classes lidas juntas (novas ou lerTudo) se espalham pelos ticks seguintes
                local junto = tudo or g.proximo == 0
                g.proximo = tick + espera - (junto and n % espera or 0)
            end
        end
        if mudou then juntarGrupos(cache[i]) end
    end
end

---------------------------------------------------------------------------
-- itens fixos de areas que o jogo ainda nao carregou (posicoes.lua)
--   O jogo so cria os atores das areas proximas; sem isto, "sem limite" mostrava so o que estava carregado.
--   Item com ator carregado: vale o ator. Sem ator: vale a posicao do mapa e o registro do jogo.
---------------------------------------------------------------------------
local MESMO_M, AQUI_M = 5, 15      -- mesmo item se estiver a ate 5 m; "aqui" = o jogador esta no local
local TICKS_AQUI = emTicks(10000)  -- no local ha 10 s e o item nao existe: ja foi pego
local fixos = { mundo = nil, porCategoria = {} }

local function carregarFixos(pc)
    if fixos.mundo ~= nil then return end -- uma vez por mapa (a troca de mapa zera)
    local ok, nome = pcall(function() return pc:GetFullName() end)
    if not ok or type(nome) ~= "string" then return end
    local mundo
    for m in pairs(POSICOES) do
        if nome:find("/" .. m .. ".", 1, true) then mundo = m end
    end
    fixos.mundo, fixos.porCategoria = mundo or false, {}
    for _, p in ipairs(POSICOES[mundo] or {}) do
        local i = p[1]
        local c = cfg.CATEGORIAS[i]
        if c and not c.reservada and not nomeIgnorado(c, p[2]) then
            local t = fixos.porCategoria[i] or {}
            fixos.porCategoria[i] = t
            t[#t + 1] = { nome = p[2], classe = p[3], x = p[4], y = p[5], z = p[6], chave = p[7], oculto = false, fixo = true, aqui = 0 }
        end
    end
end

local function juntarFixos(pc, origem)
    carregarFixos(pc)
    for i, c in ipairs(cfg.CATEGORIAS) do
        local k, porNome, vezes = cache[i], {}, {}
        k.todos, k.todosColetados = {}, {}
        local function incluir(it, obtido)
            local lista = obtido and k.todosColetados or k.todos
            lista[#lista + 1] = it
            vezes[it.nome] = (vezes[it.nome] or 0) + 1
        end
        for obtido, lista in pairs({ [false] = k.itens, [true] = k.coletados }) do
            for _, it in ipairs(lista) do
                incluir(it, obtido)
                porNome[it.nome] = porNome[it.nome] or {}
                table.insert(porNome[it.nome], it)
            end
        end
        for _, f in ipairs(fixos.porCategoria[i] or {}) do
            local vivo
            for _, it in ipairs(porNome[f.nome] or {}) do
                if distanciaAte(it, { X = f.x, Y = f.y, Z = f.z }) <= MESMO_M then vivo = it end
            end
            local d = distanciaAte(f, origem)
            local aqui = d <= AQUI_M
            -- chegando perto: procura a classe ja, sem esperar a proxima busca completa
            if d <= 150 and not k.classes[f.classe] then
                k.classes[f.classe] = { proximo = 0, lista = {}, porEndereco = {} }
            end
            if vivo then
                f.visto, f.sumiu, f.aqui, f.obtidoVisto = true, false, 0, vivo.obtido
            else
                f.aqui = aqui and f.aqui + 1 or 0
                -- estava carregado e sumiu ao lado do jogador, ou nunca apareceu com ele no local
                if (aqui and f.visto) or f.aqui >= TICKS_AQUI then f.sumiu = true end
                f.visto = false
                if not f.sumiu then
                    incluir(f, cfg.OCULTAR_COLETADOS ~= false and (f.obtidoVisto or coletados.jaObtidoFixo(c.registro, f.classe, f.chave)))
                end
            end
        end
        -- nome repetido leva a posicao, para o teleporte do painel saber qual e
        for _, lista in ipairs({ k.todos, k.todosColetados }) do
            for _, it in ipairs(lista) do
                local id = vezes[it.nome] > 1 and string.format("%s#%.0f,%.0f,%.0f", it.nome, it.x / 100, it.y / 100, it.z / 100) or it.nome
                if it.id ~= id then it.id, it.jsonFim = id, nil end
            end
        end
    end
end

---------------------------------------------------------------------------
-- busca direta (teclas F7/F8)
---------------------------------------------------------------------------
local function buscarZunidores()
    local pc, pawn = jogador()
    if not pawn then
        log(L("Player not found (load a save first).", "Jogador nao encontrado (carregue um save primeiro)."))
        return nil
    end
    local origem = pawn:K2_GetActorLocation()
    local yaw = pc:GetControlRotation().Yaw
    local c = categoria()
    local achados = {}
    if cfg.OCULTAR_COLETADOS ~= false and c.registro then coletados.atualizar(pc, pawn, c.registro) end
    local classeDe = leitorDeClasses()
    for _, a in ipairs(FindAllOf("Actor") or {}) do
        if a:IsValid() then
            local classe = classeDe(a)
            if categoriasDaClasse(classe)[categoriaAtual] and casaCaminho(c, a)
                and not nomeIgnorado(c, a:GetFName():ToString()) and not jaObtido(c, a, classe) then
                local p = a:K2_GetActorLocation()
                local dx, dy, dz = p.X - origem.X, p.Y - origem.Y, p.Z - origem.Z
                table.insert(achados, {
                    ator = a, classe = classe, nome = a:GetFName():ToString(),
                    x = p.X, y = p.Y, z = p.Z,
                    dist = math.sqrt(dx * dx + dy * dy + dz * dz) / 100, -- metros
                    dir = direcaoTexto(anguloRelativo(yaw, dx, dy)),
                    dz = dz / 100,
                })
            end
        end
    end
    table.sort(achados, function(a, b) return a.dist < b.dist end)
    return achados, pawn
end

-- F6: inventario de classes do mapa
local function listarClasses()
    local contagem, classeDe = {}, leitorDeClasses()
    for _, a in ipairs(FindAllOf("Actor") or {}) do
        if a:IsValid() then
            local c = classeDe(a)
            contagem[c] = (contagem[c] or 0) + 1
        end
    end
    local lista = {}
    for c, n in pairs(contagem) do table.insert(lista, { c = c, n = n }) end
    table.sort(lista, function(a, b) return a.c < b.c end)
    local linhas = { L("Actor classes on the current map (count  class):", "Classes de atores no mapa atual (quantidade  classe):") }
    for _, e in ipairs(lista) do
        table.insert(linhas, string.format("%5d  %s", e.n, e.c))
    end
    escrever("classes.txt", linhas)
    log(#lista .. L(" classes found. Look for the collectible class in classes.txt and put it in config.lua.",
        " classes encontradas. Procure no classes.txt o nome do colecionavel e coloque-o em config.lua."))
end

-- F7: lista os itens da categoria
local function listar()
    local achados = buscarZunidores()
    if not achados then return end
    local c = categoria()
    if #achados == 0 then
        log(L("No '", "Nenhum item de '") .. nomeCat(c) .. L("' on this map with the current keywords. Use F6 and adjust config.lua.",
            "' neste mapa com as palavras-chave atuais. Use F6 e ajuste config.lua."))
        return
    end
    local linhas = { string.format(L("%s: %d on the loaded map (total reference: %s). Nearest to farthest:",
        "%s: %d no mapa carregado (referencia total: %s). Do mais perto ao mais longe:"),
        nomeCat(c), #achados, refCat(c)) }
    for i, z in ipairs(achados) do
        local altura = z.dz > 3 and L("above", "acima") or (z.dz < -3 and L("below", "abaixo") or L("same level", "mesmo nivel"))
        local l = string.format("%3d. %6.0f m  %-16s %-11s  X=%.0f Y=%.0f Z=%.0f  [%s] %s",
            i, z.dist, z.dir, altura, z.x, z.y, z.z, z.classe, z.nome)
        table.insert(linhas, l)
        if i <= cfg.MAX_LISTA then log(l) end
    end
    escrever("encontrados.txt", linhas)
end

-- F5: troca a categoria
local function definirCategoria(n)
    if n < 1 or n > #cfg.CATEGORIAS or cfg.CATEGORIAS[n].reservada then return end
    categoriaAtual = n
    indice = 0
    local c = categoria()
    log(string.format(L("Category %d/%d: %s [%s] - reference: %s", "Categoria %d/%d: %s [%s] - referencia: %s"),
        categoriaAtual, #cfg.CATEGORIAS, nomeCat(c), c.conteudo, refCat(c)))
end

local function trocarCategoria()
    local n = categoriaAtual
    repeat n = n % #cfg.CATEGORIAS + 1 until not cfg.CATEGORIAS[n].reservada or n == categoriaAtual
    definirCategoria(n)
end

-- Teleporte. Lugares longe podem nao estar carregados: o personagem cairia no vazio.
--   tp.antes  = posicao de antes do ultimo teleporte (comando "voltar")
--   tp.origem = ultimo chao firme antes de uma sequencia de teleportes (comando "origem")
--   tp.segura = destino em que o personagem e mantido ate o chao carregar
local tp = { antes = nil, origem = nil, segura = nil, quando = nil }
local ESPERA_CHAO_S = 20    -- parado em chao firme este tempo depois de um salto, o lugar vira a nova origem
local SEGURAR_TICKS = 24    -- no maximo ~12 s segurando (um tick = INTERVALO_MS)

-- true = pisando no chao, false = caindo/voando, nil = nao deu para saber
local function noChao(pawn)
    local ok, modo = pcall(function() return pawn.CharacterMovement.MovementMode end)
    if not ok or type(modo) ~= "number" then return nil end
    return modo == 1 or modo == 2 -- Walking, NavWalking
end

local function pararMovimento(pawn)
    pcall(function()
        local cmc = pawn.CharacterMovement
        if valido(cmc) then cmc:StopMovementImmediately() end
    end)
end

local function mover(pawn, p)
    pararMovimento(pawn) -- sem velocidade de queda acumulada
    pawn:K2_SetActorLocation({ X = p.X, Y = p.Y, Z = p.Z }, false, {}, true)
    tp.segura = noChao(pawn) ~= nil and { X = p.X, Y = p.Y, Z = p.Z, ticks = SEGURAR_TICKS, firme = 0 } or nil
    tp.quando = os.time()
    lerTudo = true
end

local function teleportarPara(pawn, x, y, z, rotulo, fixo)
    local ok, p = pcall(function() return pawn:K2_GetActorLocation() end)
    if ok and p then
        tp.antes = { X = p.X, Y = p.Y, Z = p.Z }
        local assentado = tp.quando == nil or os.time() - tp.quando >= ESPERA_CHAO_S
        if not tp.origem or (assentado and noChao(pawn) == true) then tp.origem = tp.antes end
    end
    mover(pawn, { X = x, Y = y, Z = z + cfg.ALTURA_TELEPORTE })
    if tp.segura then tp.segura.fixo = fixo end
    log(L("Teleported to ", "Teleportado para ") .. rotulo)
end

-- a cada tick: se o personagem despencou do destino, devolve; solta quando ele firma no chao
local function segurarNoDestino(pawn)
    local s = tp.segura
    if not s then return end
    s.ticks = s.ticks - 1
    local chao = noChao(pawn)
    s.firme = chao == true and s.firme + 1 or 0
    -- area que nao carregou a tempo: volta, em vez de deixar o personagem cair no vazio
    if s.fixo and s.ticks <= 0 and chao == false and tp.antes then
        local volta = tp.antes
        tp.antes = nil
        mover(pawn, volta)
        if tp.segura then tp.segura.fixo = true end -- a area de origem tambem pode estar recarregando
        log(L("That area did not load. Back to the previous position.", "Essa area nao carregou. De volta a posicao anterior."))
        return
    end
    if s.ticks <= 0 or s.firme >= 2 or chao == nil then tp.segura = nil; return end
    local p = pawn:K2_GetActorLocation()
    if chao == false and p.Z < s.Z - 250 then
        pararMovimento(pawn)
        pawn:K2_SetActorLocation({ X = s.X, Y = s.Y, Z = s.Z }, false, {}, true)
    end
end

-- F8: teleporta para o proximo
local function teleportar()
    local achados, pawn = buscarZunidores()
    if not achados or #achados == 0 then
        log(L("Nothing to teleport to. Use F7 to check the list.", "Nada para teleportar. Use F7 para conferir a lista."))
        return
    end
    indice = indice % #achados + 1
    local z = achados[indice]
    teleportarPara(pawn, z.x, z.y, z.z, string.format("%d/%d: %s (%s)", indice, #achados, z.nome, z.classe))
end

---------------------------------------------------------------------------
-- estado.json para a janela de menu
---------------------------------------------------------------------------
-- indicadores dentro do jogo: contorno (custom depth), vibracao, camera.json
---------------------------------------------------------------------------
local IND = cfg.INDICADORES or {}
local ind = {
    contorno = IND.CONTORNO == true,
    contornoValor = IND.CONTORNO_VALOR or 252,
    vibracao = IND.VIBRACAO == true,
    vibracaoDist = IND.VIBRACAO_DISTANCIA_M or 15,
    categorias = {}, -- [indice da categoria] = true -> revelada (contorno/vibracao)
}
for i = 1, #cfg.CATEGORIAS do ind.categorias[i] = IND.CATEGORIAS == nil end
for _, i in ipairs(IND.CATEGORIAS or {}) do ind.categorias[i] = true end

-- distancia de exibicao (m) por categoria: ajuste ao vivo > config da categoria > padrao. 0 = sem limite
ind.distanciaPadrao = IND.DISTANCIA_PADRAO_M or 150
ind.distancias = {} -- [indice] = metros (ajustes recebidos da janela)

local function distanciaDe(i)
    if ind.distancias[i] ~= nil then return ind.distancias[i] end
    local c = cfg.CATEGORIAS[i]
    if c and c.distancia ~= nil then return c.distancia end
    return ind.distanciaPadrao
end

local function dentroDoLimite(i, d)
    local lim = distanciaDe(i)
    return lim <= 0 or (d ~= nil and d >= 0 and d <= lim)
end

local function listaCategoriasReveladas()
    local t = {}
    for i = 1, #cfg.CATEGORIAS do
        if ind.categorias[i] and not cfg.CATEGORIAS[i].reservada then table.insert(t, tostring(i)) end
    end
    return t
end
local ARQ_CAMERA = PASTA_MOD .. "/camera.json"
local classePrimitiva, customDepthLigado, avisouVibracao, encerrando = nil, false, false, false

local function componentesPorClasse(ator, caminhoClasse)
    local lista = {}
    local okC, classe = pcall(StaticFindObject, caminhoClasse)
    if not okC or not classe or not classe:IsValid() then return lista end
    local ok, arr = pcall(function() return ator:K2_GetComponentsByClass(classe) end)
    if ok and arr then
        pcall(function()
            arr:ForEach(function(_, elem)
                local c = elem:get()
                if c and c:IsValid() then table.insert(lista, c) end
            end)
        end)
    end
    return lista
end

local function ligarCustomDepthGlobal(pc)
    if customDepthLigado then return end
    customDepthLigado = true
    local ok, err = pcall(function()
        local ksl = StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
        ksl:ExecuteConsoleCommand(UEHelpers.GetWorld(), "r.CustomDepth 3", pc)
    end)
    if not ok then log(L("Could not enable r.CustomDepth 3: ", "Nao consegui ativar r.CustomDepth 3: ") .. tostring(err)) end
end

local function aplicarContorno(ator, valor, pc)
    if valor then ligarCustomDepthGlobal(pc) end
    for _, comp in ipairs(componentesPorClasse(ator, "/Script/Engine.PrimitiveComponent")) do
        pcall(function()
            comp:SetRenderCustomDepth(false)
            if valor then
                comp:SetCustomDepthStencilValue(valor)
                comp:SetRenderCustomDepth(true)
            end
        end)
    end
end

-- contorno nas categorias reveladas (independente da categoria do medidor/F5).
-- atores = os que atualizarItens leu neste mesmo tick (os outros ficam para a vez deles)
local function atualizarContornos(pc, origem, atores)
    for i = 1, #cache do
        for _, it in ipairs(cache[i].itens) do
            local perto = origem ~= nil and dentroDoLimite(i, distanciaAte(it, origem))
            local desejado = (ind.contorno and ind.categorias[i] and perto) and ind.contornoValor or nil
            local ator = atores[i] and atores[i][it.nome]
            if contornoAplicado[it.nome] ~= desejado and valido(ator) then
                aplicarContorno(ator, desejado, pc)
                contornoAplicado[it.nome] = desejado
            end
        end
    end
end

local function vibrar(pc, origem)
    if not ind.vibracao or not origem then return end
    local melhor
    for i = 1, #cache do
        if ind.categorias[i] then
            for _, it in ipairs(cache[i].itens) do
                local d = distanciaAte(it, origem)
                if dentroDoLimite(i, d) and (not melhor or d < melhor) then melhor = d end
            end
        end
    end
    if melhor and melhor <= ind.vibracaoDist then
        local intensidade = math.max(0.15, 1 - melhor / ind.vibracaoDist)
        local ok, err = pcall(function()
            pc:PlayDynamicForceFeedback(intensidade, 0.12, true, true, true, true, 0, {})
        end)
        if not ok and not avisouVibracao then
            avisouVibracao = true
            log(L("Vibration unavailable: ", "Vibracao indisponivel: ") .. tostring(err))
        end
    end
end

-- camera parada: depois de alguns arquivos iguais (o add-on do ReShade os usa para conferir a
-- memoria da camera), basta um a cada ~250 ms para os leitores saberem que o mod esta vivo (limite: 2 s)
local CAMERA_IGUAIS = math.max(1, math.floor(250 / (MENU.CAMERA_MS or 50)))
local ultimaCamera, camerasIguais = nil, 0
local seqCamera = 0
local function gravarCamera()
    local pc = UEHelpers.GetPlayerController()
    if not pc or not pc:IsValid() then return end
    local cm = pc.PlayerCameraManager
    if not cm or not cm:IsValid() then return end
    local l = cm:GetCameraLocation()
    local r = cm:GetCameraRotation()
    local fov = cm:GetFOVAngle()
    -- endereco do gerenciador de camera: com ele o add-on do ReShade le a camera direto da
    -- memoria a cada quadro, e os marcadores nao atrasam quando a visao gira
    local okE, ender = pcall(function() return cm:GetAddress() end)
    if not okE or math.type(ender) ~= "integer" then ender = 0 end
    local texto = string.format('"x":%.1f,"y":%.1f,"z":%.1f,"pitch":%.3f,"yaw":%.3f,"roll":%.3f,"fov":%.3f,"cm":%d}',
        l.X, l.Y, l.Z, r.Pitch, r.Yaw, r.Roll, fov, ender)
    camerasIguais = texto == ultimaCamera and camerasIguais + 1 or 0
    ultimaCamera = texto
    if camerasIguais > CAMERA_IGUAIS and camerasIguais % CAMERA_IGUAIS ~= 0 then return end
    local tmp = ARQ_CAMERA .. ".tmp"
    local f = io.open(tmp, "w")
    if not f then return end
    seqCamera = seqCamera + 1
    f:write(string.format('{"seq":%d,"t":%d,', seqCamera, os.time()), texto)
    f:close()
    os.remove(ARQ_CAMERA)
    os.rename(tmp, ARQ_CAMERA)
end

-- F9 / comando "inspecionar": grava funcoes, propriedades e componentes do item
-- mais proximo em inspecao.txt (para descobrir como o scanner do jogo destaca itens)
local function inspecionarAtor(ator, rotulo)
    local saida = { L("Inspection of ", "Inspecao de ") .. rotulo, "" }
    local function add(s) table.insert(saida, s) end
    pcall(function() add(L("Full name: ", "Nome completo: ") .. ator:GetFullName()) end)
    pcall(function()
        local cls = ator:GetClass()
        while cls and cls:IsValid() do
            local nome = cls:GetFName():ToString()
            if nome == "Actor" or nome == "Object" then
                add("")
                add(L("== (inherits from ", "== (herda de ") .. nome .. ")")
                break
            end
            add("")
            add(L("== Class ", "== Classe ") .. nome)
            pcall(function() cls:ForEachFunction(function(fn) add(L("  function: ", "  funcao: ") .. fn:GetFName():ToString()) end) end)
            pcall(function() cls:ForEachProperty(function(p) add(L("  property: ", "  propriedade: ") .. p:GetFName():ToString()) end) end)
            local okS, sup = pcall(function() return cls:GetSuperStruct() end)
            if not okS or not sup or not sup:IsValid() then break end
            cls = sup
        end
    end)
    add("")
    add(L("== Components", "== Componentes"))
    for _, c in ipairs(componentesPorClasse(ator, "/Script/Engine.ActorComponent")) do
        pcall(function() add("  " .. c:GetClass():GetFName():ToString() .. "  " .. c:GetFName():ToString()) end)
    end
    escrever("inspecao.txt", saida)
end

local function inspecionarMaisProximo()
    local achados = buscarZunidores()
    if not achados or #achados == 0 then
        log(L("Nothing to inspect in this category.", "Nada para inspecionar nesta categoria."))
        return
    end
    inspecionarAtor(achados[1].ator, achados[1].nome .. " (" .. achados[1].classe .. ")")
end

---------------------------------------------------------------------------
-- so os controles ASCII: %c depende do idioma do Windows e estragaria os bytes do chines (UTF-8)
local function js(s)
    return '"' .. (tostring(s):gsub('[\0-\31\127"\\]', function(ch) return string.format("\\u%04x", ch:byte()) end)) .. '"'
end
local function jn(v) return string.format("%.1f", v) end

-- os "limite" itens mais proximos, em ordem. O Limbo tem milhares de macas e ordenar todas a cada
-- 0,5 s pesa: conta quantas ha em cada metro, acha a distancia de corte e ordena so as de dentro
local CORTE_MAX = 5000
local function maisProximos(lista, limite)
    local porMetro, corte, soma = {}, -1, 0
    for _, it in ipairs(lista) do
        local metro = it.d < CORTE_MAX and math.floor(it.d) or CORTE_MAX
        porMetro[metro] = (porMetro[metro] or 0) + 1
    end
    while soma < limite and corte < CORTE_MAX do
        corte = corte + 1
        soma = soma + (porMetro[corte] or 0)
    end
    local perto = {}
    for _, it in ipairs(lista) do
        if corte == CORTE_MAX or it.d < corte + 1 then perto[#perto + 1] = it end
    end
    table.sort(perto, function(a, b) return a.d < b.d end)
    return perto
end

-- JSON dos itens mais proximos de uma lista
local function itensJson(lista, origem, yaw, limite)
    for _, it in ipairs(lista) do it.d = origem and distanciaAte(it, origem) or -1 end
    local ordem = #lista > limite and origem and maisProximos(lista, limite) or lista
    local itens = {}
    for k = 1, math.min(#ordem, limite) do
        local it = ordem[k]
        local ang, dz = 0, 0
        if origem then
            ang = anguloRelativo(yaw, it.x - origem.X, it.y - origem.Y)
            dz = (it.z - origem.Z) / 100
        end
        if not it.jsonFim then -- a parte que nao depende do jogador fica pronta
            it.jsonIni = '{"n":' .. js(it.id or it.nome) .. ',"c":' .. js(it.classe)
            it.jsonFim = string.format(',"x":%.1f,"y":%.1f,"z":%.1f,"h":%s}', it.x, it.y, it.z, it.oculto and "true" or "false")
        end
        itens[k] = it.jsonIni .. string.format(',"d":%.1f,"ang":%.1f,"dz":%.1f', it.d, ang, dz) .. it.jsonFim
    end
    return table.concat(itens, ",")
end

local ultimoEstado, quandoEstado = nil, 0
local function gravarEstado(pc, origem)
    local partes = {}
    local yaw = origem and pc:GetControlRotation().Yaw
    local limite = MENU.MAX_ITENS_POR_CATEGORIA or 300
    for i, c in ipairs(cfg.CATEGORIAS) do
        if c.reservada then goto proxima end
        local itens = itensJson(cache[i].todos, origem, yaw, limite)
        local itensObtidos = itensJson(cache[i].todosColetados, origem, yaw, limite)
        table.insert(partes, string.format('{"i":%d,"nome":%s,"nome_en":%s,"nome_pt":%s,"nome_zh":%s,"conteudo":%s,"referencia":%s,"total":%d,"dist":%s,"dist_cfg":%s,"itens":[%s],"coletados":[%s]}',
            i, js(nomeCat(c)), js(c.nome_en or c.nome), js(c.nome), js(c.nome_zh or c.nome_en or c.nome), js(c.conteudo), js(refCat(c)), #cache[i].todos, jn(distanciaDe(i)),
            c.distancia ~= nil and jn(c.distancia) or "null", itens, itensObtidos))
        ::proxima::
    end
    local indicadores = string.format('{"contorno":%s,"contorno_valor":%d,"vibracao":%s,"vibracao_dist":%s,"categorias":[%s],"dist_padrao":%s}',
        ind.contorno and "true" or "false", ind.contornoValor, ind.vibracao and "true" or "false", jn(ind.vibracaoDist),
        table.concat(listaCategoriasReveladas(), ","), jn(ind.distanciaPadrao))
    local texto = string.format('"jogador":%s,"categoria_atual":%d,"voltar":%s,"origem":%s,"indicadores":%s,"categorias":[%s]}',
        origem and "true" or "false", categoriaAtual, tostring(tp.antes ~= nil), tostring(tp.origem ~= nil), indicadores, table.concat(partes, ","))
    -- nada mudou: regrava so a cada 2 s, para a janela saber que o mod esta vivo (limite: 5 s)
    local agora = os.time()
    if texto == ultimoEstado and agora - quandoEstado < 2 then return end
    local tmp = ARQ_ESTADO .. ".tmp"
    local f = io.open(tmp, "w")
    if not f then return end
    f:write('{"versao":3,"idioma":"' .. idioma .. '","t":' .. agora .. ',', texto)
    f:close()
    os.remove(ARQ_ESTADO)
    -- a troca falha se a janela estiver lendo o arquivo: tenta de novo no proximo tick
    ultimoEstado, quandoEstado = os.rename(tmp, ARQ_ESTADO) and texto or nil, agora
end

local function lerComandos()
    local f = io.open(ARQ_COMANDOS, "r")
    if not f then return {} end
    local t = {}
    for l in f:lines() do
        if l:match("%S") then table.insert(t, (l:gsub("%s+$", ""))) end
    end
    f:close()
    os.remove(ARQ_COMANDOS)
    return t
end

local proximaDescoberta, pedirRecarga = 0, false

-- Descoberta rapida: ao carregar um save ou trocar de mapa, o nivel ainda esta
-- sendo carregado (a primeira busca chega a ver so ~500 de ~3700 atores).
-- Enquanto a contagem de atores nao estabiliza, a busca completa se repete a
-- cada INTERVALO_DESCOBERTA_RAPIDA_MS, em vez de esperar INTERVALO_DESCOBERTA_MS.
local rapida = { ativa = true, inicio = nil, ate = nil, ultimoN = nil, estaveis = 0 }

local function iniciarDescobertaRapida()
    rapida.ativa, rapida.inicio, rapida.ate, rapida.ultimoN, rapida.estaveis = true, nil, nil, nil, 0
end

-- decide o intervalo ate a proxima busca completa, a partir do total de atores n.
-- A fase rapida termina quando a contagem fica estavel em 2 buscas seguidas
-- (variacao de ate 2%) depois de pelo menos 15 s, ou no tempo maximo.
local function intervaloAposDescoberta(agora, n)
    if not rapida.ativa then return MENU.INTERVALO_DESCOBERTA_MS end
    rapida.inicio = rapida.inicio or agora
    rapida.ate = rapida.ate or (agora + (MENU.DESCOBERTA_RAPIDA_MAX_MS or 45000))
    if rapida.ultimoN and math.abs(n - rapida.ultimoN) <= math.max(10, rapida.ultimoN * 0.02) then
        rapida.estaveis = rapida.estaveis + 1
    else
        rapida.estaveis = 0
    end
    rapida.ultimoN = n
    if (rapida.estaveis >= 2 and agora - rapida.inicio >= 15000) or agora >= rapida.ate then
        rapida.ativa = false
        return MENU.INTERVALO_DESCOBERTA_MS
    end
    return MENU.INTERVALO_DESCOBERTA_RAPIDA_MS or 3000
end

local function executarComando(cmd, pc, pawn)
    local nome, resto = cmd:match("^(%S+)%s*(.*)$")
    if nome == "recarregar" then
        pedirRecarga = true
    elseif nome == "atualizar" then
        proximaDescoberta, lerTudo = 0, true
        log(L("Full scan requested by the menu.", "Busca completa pedida pelo menu."))
    elseif nome == "categoria" then
        definirCategoria(tonumber(resto) or categoriaAtual)
    elseif nome == "teleportar" then
        local n, ator = resto:match("^(%d+)%s+(.+)$")
        n = tonumber(n)
        if not pawn or not n or not cache[n] then return end
        for _, lista in ipairs({ cache[n].todos, cache[n].todosColetados }) do
            for _, it in ipairs(lista) do
                if (it.id or it.nome) == ator then
                    teleportarPara(pawn, it.x, it.y, it.z, it.nome .. " (" .. it.classe .. ")", it.fixo)
                    return
                end
            end
        end
        log("Item '" .. tostring(ator) .. L("' is no longer on the map.", "' nao esta mais no mapa."))
    elseif nome == "voltar" then
        if pawn and tp.antes then
            mover(pawn, tp.antes)
            tp.antes = nil
            log(L("Back to the position before the teleport.", "De volta a posicao de antes do teleporte."))
        end
    elseif nome == "origem" then
        if pawn and tp.origem then
            mover(pawn, tp.origem)
            tp.antes, tp.origem = nil, nil
            log(L("Back to the original position.", "De volta a posicao original."))
        end
    elseif nome == "idioma" then
        idioma = IDIOMAS[resto] and resto or "en"
        log(L("Language: English", "Idioma: Portugues (Brasil)"))
    elseif nome == "inspecionar" then
        inspecionarMaisProximo()
    elseif nome == "indicador" and resto:match("^distancia%s") then
        -- "indicador distancia <categoria> <metros|padrao>"  (0 = sem limite)
        local ci, cv = resto:match("^distancia%s+(%d+)%s+(%S+)$")
        ci = tonumber(ci)
        if ci and cfg.CATEGORIAS[ci] and not cfg.CATEGORIAS[ci].reservada then
            ind.distancias[ci] = (cv ~= "padrao") and math.max(0, tonumber(cv) or 0) or nil
            log(string.format(L("Display distance for '%s': %s", "Distancia de exibicao de '%s': %s"), nomeCat(cfg.CATEGORIAS[ci]),
                distanciaDe(ci) > 0 and string.format("%.0f m", distanciaDe(ci)) or L("no limit", "sem limite")))
        end
    elseif nome == "indicador" then
        local qual, valor = resto:match("^(%S+)%s+(%S+)$")
        local num = tonumber(valor)
        if qual == "contorno" then
            ind.contorno = valor == "1"
        elseif qual == "contorno_valor" and num then
            ind.contornoValor = math.max(1, math.min(255, math.floor(num)))
        elseif qual == "vibracao" then
            ind.vibracao = valor == "1"
        elseif qual == "distancia_padrao" and num then
            ind.distanciaPadrao = math.max(0, num)
        elseif qual == "vibracao_dist" and num then
            ind.vibracaoDist = math.max(1, num)
        elseif qual == "categorias" and valor then
            -- "1,3,5" ou "nenhuma"
            for i = 1, #cfg.CATEGORIAS do ind.categorias[i] = false end
            for n in valor:gmatch("%d+") do
                local k = tonumber(n)
                if k and k >= 1 and k <= #cfg.CATEGORIAS then ind.categorias[k] = true end
            end
        else
            return
        end
        lerTudo = true -- o contorno so muda junto com a releitura dos itens
        log(string.format(L("Indicators: outline=%s (value %d), vibration=%s (%.0f m), revealed categories: %s",
            "Indicadores: contorno=%s (valor %d), vibracao=%s (%.0f m), categorias reveladas: %s"),
            tostring(ind.contorno), ind.contornoValor, tostring(ind.vibracao), ind.vibracaoDist,
            table.concat(listaCategoriasReveladas(), ",")))
    end
end

local function tickMenu()
    local pc, pawn = jogador()
    for _, cmd in ipairs(lerComandos()) do
        local ok, err = pcall(executarComando, cmd, pc, pawn)
        if not ok then log(L("Error in command '", "Erro no comando '") .. cmd .. "': " .. tostring(err)) end
    end
    local carregava = tp.segura ~= nil and tp.segura.fixo
    if pawn then pcall(segurarNoDestino, pawn) end
    -- teleporte para area nao carregada: enquanto o jogo carrega, o mod nao le nenhum ator (os objetos
    -- podem estar pela metade). Quando o personagem firma no chao, a busca completa recomeca
    local carregando = tp.segura ~= nil and tp.segura.fixo
    if carregava and not carregando then
        proximaDescoberta, lerTudo = 0, true
        iniciarDescobertaRapida()
    end
    local origem = pawn and lerPosicao(pawn)
    local agora = os.time() * 1000
    if pawn and not carregando then
        tick = tick + 1
        if agora >= proximaDescoberta then
            local n = descobrirClasses()
            for _, registro in ipairs(coletados.REGISTROS) do atualizarRegistro(registro, true, pc, pawn) end
            local estavaRapida = rapida.ativa
            proximaDescoberta = agora + intervaloAposDescoberta(agora, n)
            if not estavaRapida or not rapida.ativa then
                local nd, nf, np = coletados.contagem()
                log(L("Full scan: ", "Busca completa: ") .. n .. L(" actors checked.", " atores verificados.") ..
                    string.format(L(" Already obtained: %d recordings, %d dialogues, %d blueprints.",
                        " Ja obtidos: %d gravacoes, %d dialogos, %d projetos."), nd, nf, np))
            end
        end
        local atores = (ind.contorno or next(contornoAplicado) ~= nil) and {} or nil
        atualizarItens(pc, pawn, origem, atores)
        local okF, errF = pcall(juntarFixos, pc, origem)
        if not okF then log(L("Error: ", "Erro: ") .. tostring(errF)) end
        if atores then
            local ok, err = pcall(atualizarContornos, pc, origem, atores)
            if not ok then log(L("Outline error: ", "Erro no contorno: ") .. tostring(err)) end
        end
        local ok, err = pcall(vibrar, pc, origem)
        if not ok then log(L("Vibration error: ", "Erro na vibracao: ") .. tostring(err)) end
    end
    gravarEstado(pc, origem)
end

-- Os loops rodam NA THREAD DO JOGO (LoopInGameThreadWithDelay, UE4SS 4.x).
-- A versao anterior usava LoopAsync + ExecuteInGameThread: duas threads mexendo
-- no mesmo estado Lua, o que corrompeu o estado e derrubou o jogo no Limbo
-- ("Ref was not function", erro falso em ipairs e crash dentro do Lua do UE4SS).
local loops = {}

local function cancelarLoops()
    for _, h in ipairs(loops) do pcall(CancelDelayedAction, h) end
    loops = {}
end

local function recarregar()
    log(L("Reloading the mod...", "Recarregando o mod..."))
    encerrando = true
    cancelarLoops()
    if type(RestartCurrentMod) == "function" then
        ExecuteWithDelay(100, function() RestartCurrentMod() end)
    else
        log(L("RestartCurrentMod is not available in this UE4SS version; use Ctrl+R.",
            "RestartCurrentMod indisponivel nesta versao do UE4SS; use Ctrl+R."))
    end
end

-- acoes pedidas pelas teclas F6-F9: executadas pelo loop na thread do jogo
local acoesPendentes = {}

local function executarPendentes()
    local lista = acoesPendentes
    acoesPendentes = {}
    for _, fn in ipairs(lista) do
        local ok, err = pcall(fn)
        if not ok then log(L("Error: ", "Erro: ") .. tostring(err)) end
    end
end

local function tickMenuSeguro()
    if encerrando then return end
    if pedirRecarga then
        pedirRecarga = false
        recarregar()
        return
    end
    executarPendentes()
    local ok, err = pcall(tickMenu)
    if not ok then log(L("Menu error: ", "Erro no menu: ") .. tostring(err)) end
end

local function tickCameraSeguro()
    if not encerrando then pcall(gravarCamera) end
end

if MENU.ATIVO then
    if type(LoopInGameThreadWithDelay) == "function" then
        table.insert(loops, LoopInGameThreadWithDelay(MENU.INTERVALO_MS or 500, tickMenuSeguro))
        -- camera.json para a camada sobre o jogo (marcadores, seta, bussola)
        table.insert(loops, LoopInGameThreadWithDelay(MENU.CAMERA_MS or 50, tickCameraSeguro))
    else
        -- UE4SS antigo: um unico LoopAsync, sem closures novas a cada volta
        log(L("LoopInGameThreadWithDelay not available; using LoopAsync (less safe).",
            "LoopInGameThreadWithDelay indisponivel; usando LoopAsync (menos seguro)."))
        local function noJogoTick() tickMenuSeguro(); tickCameraSeguro() end
        LoopAsync(MENU.INTERVALO_MS or 500, function()
            if encerrando then return true end
            ExecuteInGameThread(noJogoTick)
            return false
        end)
    end

    -- ao trocar de mapa, recomeca a descoberta de classes
    pcall(function()
        RegisterLoadMapPostHook(function()
            zerarCache()
            fixos.mundo, fixos.porCategoria = nil, {}
            coletados.limpar()
            tp.antes, tp.origem, tp.segura, tp.quando = nil, nil, nil, nil -- as posicoes eram de outro mapa
            iniciarDescobertaRapida()
            proximaDescoberta = os.time() * 1000 + (MENU.INTERVALO_DESCOBERTA_RAPIDA_MS or 3000)
        end)
    end)
end

---------------------------------------------------------------------------
-- teclas
---------------------------------------------------------------------------
local usaLoopNoJogo = MENU.ATIVO and type(LoopInGameThreadWithDelay) == "function"

local function noJogo(fn)
    return function()
        if usaLoopNoJogo then
            -- so enfileira; o loop da thread do jogo executa em ate INTERVALO_MS
            table.insert(acoesPendentes, fn)
        else
            ExecuteInGameThread(function()
                local ok, err = pcall(fn)
                if not ok then log(L("Error: ", "Erro: ") .. tostring(err)) end
            end)
        end
    end
end

local TECLAS = cfg.TECLAS or {}
local function tecla(acao, padrao, fn)
    local nome = TECLAS[acao] or padrao
    if nome == "" then return "-" end
    local codigo = Key[nome]
    if not codigo then
        log(L("Unknown key in config.lua: ", "Tecla desconhecida no config.lua: ") .. acao .. " = " .. tostring(nome))
        nome, codigo = padrao, Key[padrao]
    end
    RegisterKeyBind(codigo, fn)
    return nome
end
local tCat = tecla("CATEGORIA", "F5", trocarCategoria)
local tCla = tecla("CLASSES", "F6", noJogo(listarClasses))
local tLis = tecla("LISTAR", "F7", noJogo(listar))
local tTel = tecla("TELEPORTAR", "F8", noJogo(teleportar))
local tIns = tecla("INSPECIONAR", "F9", noJogo(inspecionarMaisProximo))

log(L("Loaded. Category: ", "Carregado. Categoria: ") .. nomeCat(categoria()) ..
    string.format(L(". %s = next category, %s = map classes, %s = list, %s = teleport, %s = inspect.",
      ". %s = trocar categoria, %s = classes do mapa, %s = listar, %s = teleportar, %s = inspecionar."), tCat, tCla, tLis, tTel, tIns) ..
    (MENU.ATIVO and L(" Menu: estado.json active.", " Menu: estado.json ativo.") or ""))
