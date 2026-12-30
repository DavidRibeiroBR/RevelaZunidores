-- coletados.lua: descobre se um item JA FOI OBTIDO, consultando os registros do proprio jogo.
--
-- No Novo Jogo+ o mapa recria os itens, mas o jogador mantem os registros da campanha
-- anterior; sem esta consulta o mod marcava de novo o que ja tinha sido coletado.
--
-- Campo "registro" de cada categoria no config.lua:
--   "diario"  zunidores: ator.AudioDiaryTag esta em BP_AudioDiary_C.KnownDiaries
--             (a mesma comparacao que o BP_Pickupable_AudioDiary faz)
--   "dialogo" corpos/animais falantes: o codigo do dialogo (D_0121_... -> "0121") esta em
--             BP_AchievementSubsystem_C.PlayerGameStatistics.DialogAchievementProgress,
--             ou a conversa ja comecou neste save (DialogueCharacter.VisitedNodes)
--   "projeto" projetos: o item correspondente esta em BP_PlayerInventory_C.PlayerItemsToCraft
--   "bau"     baus: ator.bLooted (o conteudo volta no Novo Jogo+, entao vale so o save atual)
--
-- Na duvida (propriedade ausente, erro de leitura) o item continua sendo mostrado.

local M = {}

-- classes de projeto cujo nome nao segue BP_Pickable_X_Recipe -> DA_Item_X_Recipe
local PROJETOS = {
    AK_BarrelAO = "Item_AK_BarrelAgainstOrganics",
    AK_BarrelAR = "Item_AK_BarrelAgainstRobots",
    AK_Cassete = "Item_AK_Cassette",
    AK_Scope_Capacity = "Item_AK_IncreaseCapacityMag",
    AK_Scope_Thermal = "Item_AK_Scope_ThermalScope",
    Ammo_Weak = "Item_WeakAmmo",
    BigAid = "Consumable_aid_big",
    SmallAid = "Consumable_aid_small",
    aid_medium = "Consumable_aid_medium",
    aid_medium_DLC1 = "Consumable_aid_medium_DLC1",
    adrenalin = "Consumable_adrenalin",
    energetic = "Consumable_energetic",
    meldonium = "Consumable_meldonium",
    Dominator_Cassete = "Item_Klusha_UpgradeCasette",
    Electro_ElectroLeashes = "Item_Electro_ElectroLeash",
    Electro_Electro_EmiImpulse = "Item_Electro_EmiImpulse",
    KS23_BarrelAO = "Item_KS23_BarrelAgainstOrganics",
    KS23_BarrelAR = "Item_KS23_BarrelAgainstRobots",
    KS23_FireRate = "Item_KS23_DecreaseRecoil",
    KS23_Scope_Capacity = "Item_KS23_IncreaseCapacityMag",
    KS23_Scope_Thermal = "Item_KS23_Scope_ThermalScope",
    Klusha_DLC4UpgradeHandle = "Item_Klusha_UpgradeHandle",
    Klusha_DLC4UpgradePowerAttack = "Item_Klusha_UpgradePowerAttack",
    Klusha_DLC4_UpgradeBlades = "Item_Klusha_UpgradeBlade",
    Klusha_DLC4_UpgradeElementDrain = "Item_Klusha_UpgradeCasette",
    Klusha_UpgradeBlades = "Item_Klusha_UpgradeBlade",
    Kuzmich_UpgradedPlaneBarrel = "Item_Kuzmich_UpgradePlaneBarrel",
    Kuzmich_UpgradedSlugBarrel = "Item_Kuzmich_UpgradeSlugBarrel",
    PM_BarrelAO = "Item_PM_BarrelAgainstOrganics",
    PM_BarrelAR = "Item_PM_BarrelAgainstRobots",
    PM_Scope_Capacity = "Item_PM_IncreaseCapacityMag",
    PM_Scope_Thermal = "Item_PM_Scope_ThermalScope",
    Pashtet_FlyingBlades = "Item_Pashtet_FlyingBlade",
    Plasmagun_UpgradeIncreaseWaveSpeed = "Item_Plasmagun_Upgrade_IncreaseWaveSpeed",
    Plasmagun_UpgradedBarrel = "Item_Plasmagun_UpgradeBarrel",
    RocketAmmo = "Item_StrongAmmo",
    Cassette_Fire = "Item_Cassette_FIre", -- grafia do jogo
}
-- FName nao diferencia maiusculas (o jogo usa Ak47/AK47): compara tudo em minusculas
local PROJETOS_MIN = {}
for k, v in pairs(PROJETOS) do PROJETOS_MIN[k:lower()] = v:lower() end

local registros = { diario = {}, dialogo = {}, projeto = {} }

local function tentar(fn, ...)
    local ok, v = pcall(fn, ...)
    if ok then return v end
    return nil
end

local function lerValido(o) return o:IsValid() end
local function valido(o)
    return o ~= nil and tentar(lerValido, o) == true
end

-- GetFName/GetClass do UE4SS nao conferem objeto nulo: derrubam o jogo, e o pcall nao segura.
-- Era o crash ao entrar em areas novas: o corpo ja existe, mas PlayerDialog ainda nao carregou.
local function nomeDe(o)
    if not valido(o) then return nil end
    return tentar(function() return o:GetFName():ToString() end)
end

-- percorre TArray (indice, elemento) ou TSet (elemento)
local function cada(conjunto, fn)
    conjunto:ForEach(function(a, b)
        local elem = b ~= nil and b or a
        pcall(function() fn(elem:get()) end)
    end)
end

-- componente do jogador atual (ignora os de um save anterior que ainda estejam na memoria)
local function componente(classe, pc, pawn)
    local lista = FindAllOf(classe) or {}
    local donoPawn = pawn and tentar(function() return pawn:GetFullName() end)
    local donoPc = pc and tentar(function() return pc:GetFullName() end)
    local vivos = {}
    for _, c in ipairs(lista) do
        if valido(c) then
            table.insert(vivos, c)
            local dono = tentar(function() return c:GetOwner():GetFullName() end)
            if dono and (dono == donoPawn or dono == donoPc) then return c end
        end
    end
    return #vivos == 1 and vivos[1] or nil
end

-- "D_0121_FirstSpeakingDead" -> "0121"; "D_DLC03_27" -> "DLC03_27"
function M.codigoDialogo(nome)
    if not nome then return nil end
    return nome:match("^D_(%d%d%d%d)_") or nome:match("^D_(%d%d%d%d)$") or nome:match("^D_(DLC%d+_%d+)")
end

-- "BP_Pickable_PM_BarrelAO_Recipe_C" -> "item_pm_barrelagainstorganics"
function M.itemDoProjeto(classe)
    local base = classe and classe:gsub("_C$", ""):match("^BP_Pick%a*_(.+)_Recipe$")
    if not base then return nil end
    base = base:lower()
    return PROJETOS_MIN[base] or ("item_" .. base)
end

-- cada leitor preenche "novo" com o que o registro tem agora
local LEITORES = {
    diario = function(novo, pc, pawn)
        local c = componente("BP_AudioDiary_C", pc, pawn)
        if c then cada(c.KnownDiaries, function(tag) novo[tag.TagName:ToString()] = true end) end
    end,
    dialogo = function(novo)
        local s = FindFirstOf("BP_AchievementSubsystem_C")
        if valido(s) then
            cada(s.PlayerGameStatistics.DialogAchievementProgress, function(n) novo[n:ToString()] = true end)
        end
    end,
    projeto = function(novo, pc, pawn)
        local c = componente("BP_PlayerInventory_C", pc, pawn)
        if c then
            cada(c.PlayerItemsToCraft, function(item)
                local n = nomeDe(item)
                -- melhorias ficam como DA_..._Recipe; armas e consumiveis, sem o sufixo
                if n then novo[n:lower():gsub("^da_", ""):gsub("_recipe$", "")] = true end
            end)
        end
    end,
}
M.REGISTROS = { "diario", "dialogo", "projeto" }

local function contar(t) local k = 0; for _ in pairs(t) do k = k + 1 end; return k end

-- rele um registro do jogo; devolve true se a quantidade mudou (os registros so crescem num mesmo save)
function M.atualizar(pc, pawn, registro)
    local ler = LEITORES[registro]
    if not ler then return false end
    local antes, novo = contar(registros[registro]), {}
    pcall(ler, novo, pc, pawn)
    registros[registro] = novo
    return contar(novo) ~= antes
end

function M.limpar() registros = { diario = {}, dialogo = {}, projeto = {} } end

function M.contagem() return contar(registros.diario), contar(registros.dialogo), contar(registros.projeto) end

local TESTES = {
    diario = function(ator)
        local tag = ator.AudioDiaryTag.TagName:ToString()
        return tag ~= "None" and registros.diario[tag] == true
    end,
    dialogo = function(ator)
        local dc = ator.DialogueCharacter
        if not valido(dc) then return false end
        local cod = tentar(function() return M.codigoDialogo(nomeDe(dc.PlayerDialog)) end)
        if cod and registros.dialogo[cod] then return true end
        return (tentar(function() return #dc.VisitedNodes end) or 0) > 0
    end,
    projeto = function(_, classe)
        local item = M.itemDoProjeto(classe)
        return item ~= nil and registros.projeto[item] == true
    end,
    bau = function(ator) return ator.bLooted == true end,
}

function M.jaObtido(registro, ator, classe)
    local teste = registro and TESTES[registro]
    if not teste then return false end
    return tentar(teste, ator, classe) == true
end

-- o mesmo para um item de area nao carregada (posicoes.lua): sem ator, vale so o registro do jogo
function M.jaObtidoFixo(registro, classe, chave)
    if registro == "diario" then return chave ~= nil and registros.diario[chave] == true end
    if registro == "dialogo" then
        local cod = M.codigoDialogo(chave)
        return cod ~= nil and registros.dialogo[cod] == true
    end
    return registro == "projeto" and TESTES.projeto(nil, classe)
end

return M
