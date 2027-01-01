<!-- Hero Banner -->
<div align="center">
  <img width="100%" src="https://capsule-render.vercel.app/api?type=waving&color=0:0b0d10,55:4a1216,100:d9383a&height=175&section=header&text=RevelaZunidores&fontSize=44&fontColor=f8fafc&fontAlignY=36&desc=Collectible%20Finder%20for%20Atomic%20Heart%20(Base%20Game%20%2B%20All%20DLCs)&descAlignY=58&descSize=16&animation=fadeIn" alt="RevelaZunidores Banner"/>

  <p>
    <a href="https://davidribeirobr.github.io/RevelaZunidores/">
      <img src="https://img.shields.io/badge/🌐_OPEN_PROJECT_PAGE-Guides_%26_Interactive_Docs_(EN_%2F_PT--BR)-d9383a?style=for-the-badge" alt="Open Project Page" height="40"/>
    </a>
  </p>

  <p>
    <a href="https://www.nexusmods.com/atomicheart/mods/277"><img src="https://img.shields.io/badge/Nexus_Mods-Download-da8e35?style=for-the-badge&logo=nexusmods&logoColor=white" alt="Nexus Mods"/></a>
    <a href="https://github.com/DavidRibeiroBR/RevelaZunidores/releases"><img src="https://img.shields.io/badge/GitHub-Releases_%26_Source-181717?style=for-the-badge&logo=github&logoColor=white" alt="GitHub Releases"/></a>
    <img src="https://img.shields.io/badge/UE4SS-v4.0.0-2563eb?style=for-the-badge" alt="UE4SS v4.0.0"/>
    <img src="https://img.shields.io/badge/ReShade-6.8%2B_Addon-7c3aed?style=for-the-badge" alt="ReShade Add-on"/>
    <img src="https://img.shields.io/badge/Languages-EN_%7C_PT--BR_%7C_ZH--CN-0f766e?style=for-the-badge" alt="Languages"/>
  </p>

  <p>
    <a href="#-installation-guide">Installation</a> •
    <a href="#-how-it-works">How It Works</a> •
    <a href="#-in-game-controls">Controls</a> •
    <a href="#%EF%B8%8F-settings">Settings</a> •
    <a href="#-changelog">Changelog</a> •
    <a href="#-português-brasil">Português (BR)</a>
  </p>
</div>

> [!TIP]
> Visit the **[Interactive Project Page](https://davidribeirobr.github.io/RevelaZunidores/)** for installation guides, keybinds, changelog, and instant **EN / PT-BR** language switching.

> [!IMPORTANT]
> **To install the mod, download a ZIP from [Releases](https://github.com/DavidRibeiroBR/RevelaZunidores/releases/latest).** The green **Code > Download ZIP** button only gives you the source code, which does not work if extracted into the game.

---

## ✨ Overview

Collectible finder for **Atomic Heart** (base game + all DLCs). Displays live locations of collectibles on the current map — including **Chirpers**, **talking corpses**, **talking animals**, **Testing Ground crates**, **weapon blueprints**, **Limbo apples & coins**, **DLC4 statuettes**, and more.

- **Languages:** English (default), Portuguese (Brazil), and Simplified Chinese.
- **Features:** Custom per-collectible icons, directional compass, nearest-item list with **teleport**, and optional **proximity sound**.

<div align="center">
  <img src="docs/icones.png" alt="Icons: Chirpers, Talking Dead, talking animals, Lootyagin chests, blueprints, Alionka, apples, coins, Hunter's stashes, figurines"/>
  <br/>
  <sub><i>Each collectible type has its own distinct icon and color.</i></sub>
</div>

---

## 📁 Project Structure

| Folder / File | Purpose |
|---|---|
| `RevelaZunidores/` | UE4SS Lua mod (`Scripts/`) — scans loaded & map-level collectibles |
| `reshade_addon/` | ReShade add-on (`RevelaZunidores.addon64`) + C++ source for the in-game overlay |
| `ue4ss/MemberVariableLayout.ini` | UE4SS member layout for Atomic Heart's modified UE 4.27 |
| `ue4ss/UE4SS_Signatures/` | Signature overrides for UE4SS (`ConsoleManager`, `StaticConstructObject`) |
| `ue4ss/UE4SS-settings.ini` | UE4SS configuration (`FExecVTableOffsetInLocalPlayer = 0x30`, hot reload & console) |
| `index.html` | Interactive project & documentation page (GitHub Pages) |

### Requirements

- **[UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) v4.0.0**
- **[ReShade](https://reshade.me/) with full add-on support** (the `_Addon` installer; tested with `6.8.0` and `6.9.1`) — required for the overlay

---

## 📖 Installation Guide

🎥 **[Watch the installation tutorial on YouTube](https://youtu.be/NxZAhpDcAh0)** *(shows the older manual setup; the result is the same)*

### 1. Mod + UE4SS

Download **one** of the ZIPs from **[Releases](https://github.com/DavidRibeiroBR/RevelaZunidores/releases)** and extract it into the game's `Win64` folder, replacing files when asked:

```text
Atomic Heart\AtomicHeart\Binaries\Win64
```

| Package | When to use it |
|---|---|
| `RevelaZunidores-1.0.5-com-UE4SS.zip` | You don't have UE4SS yet *(includes official UE4SS 4.0.0)*. |
| `RevelaZunidores-1.0.5.zip` | You already have UE4SS 4.0.0 installed in the game. |

The ZIPs follow the game's folder structure and the mod comes pre-enabled. Older UE4SS versions do not work.

> [!NOTE]
> **Using Vortex?** Install the [Atomic Heart extension](https://www.nexusmods.com/site/mods/1832) and use **`RevelaZunidores-1.0.5-com-UE4SS.zip`** (never the mod-only ZIP, which omits the overlay). If Vortex reports a conflict with another UE4SS, let RevelaZunidores load after it. ReShade is still installed separately.

### 2. ReShade (on-screen icons)

Download **ReShade with full add-on support** from **[reshade.me](https://reshade.me/)** (tested with `6.8.0` and `6.9.1`). Run it, select `AtomicHeart-Win64-Shipping.exe`, and click **Next** until it finishes (no extra effects needed).

> [!WARNING]
> **The installer filename must end in `_Addon.exe`** (e.g., `ReShade_Setup_6.9.1_Addon.exe`). Regular ReShade will **not** load this mod — its panel will open, but RevelaZunidores will be missing and the Add-ons tab will say *"Some add-ons were not loaded because this build of ReShade has only limited add-on functionality"*. To fix it, run the `_Addon` installer over the same game.

<details>
<summary><strong>⚠️ Troubleshooting Checklist</strong></summary>

<br/>

If the mod does not work as expected, verify:
- UE4SS was extracted into `Atomic Heart\AtomicHeart\Binaries\Win64`.
- Files were overwritten when extracting the ZIP.
- The `RevelaZunidores` folder is inside `ue4ss\Mods`.
- `RevelaZunidores.addon64` is next to `AtomicHeart-Win64-Shipping.exe`.
- ReShade was installed using the **`_Addon.exe`** installer.

</details>

---

## 🧠 How It Works

```mermaid
flowchart LR
  A["Atomic Heart (UE 4.27)"] -->|"Loaded actors + map data"| B["UE4SS Lua Mod"]
  B -->|"Filters already-collected items"| C["Shared Overlay State"]
  C -->|"Frame-synced camera projection"| D["ReShade C++ Add-on"]
  D --> E["Icons • Compass • Teleport • Proximity Audio"]
```

1. **The Lua mod (UE4SS)** scans loaded collectibles and reads their coordinates; for unloaded areas, it uses positions extracted from the game's own maps.
2. **Collection tracking** checks the game's own save records, hiding or graying out items you already obtained (including in New Game+).
3. **The ReShade add-on** renders the 3D-projected icons, directional compass, item list, and proximity audio on top of the screen without modifying your save files or game binaries.

---

## 🎮 In-Game Controls

| Shortcut | Action |
|---|---|
| `F5` | Switch between collectible categories |
| `F6` | Export current map's actor classes to `classes.txt` |
| `F7` | Export selected category's items to `encontrados.txt` & console |
| `F8` | Teleport to the next item in the selected category |
| `F9` | Export details of the nearest item to `inspecao.txt` |
| `Ctrl+Shift+I` | Show / hide markers |
| `PrintScreen` | Save screenshot to Steam library |
| `Ctrl+R` | Reload all UE4SS mods |

> **Specific Teleport:** Open ReShade (`Home`) → **Add-ons → RevelaZunidores → Nearest items and teleport**.  
> `F5`–`F9` can be customized in `config.lua` (`TECLAS`). Marker toggle and PrintScreen options are in the ReShade add-on panel.

---

## ⚙️ Settings

Edit `RevelaZunidores/Scripts/config.lua` (or change distance/language live in the ReShade overlay):

- `IDIOMA`: `"en"` (default), `"pt-BR"`, or `"zh-CN"`.
- `DISTANCIA_PADRAO_M`: default display distance in meters (`0` = unlimited). Categories can override this via `distancia`.
- `OCULTAR_COLETADOS`: hides already-obtained items, including in New Game+ (default `true`).

> [!CAUTION]
> **Performance:** Very long distances or **No limit** can draw many icons at once and lower FPS, especially in Limbo. Lower the distance or uncheck unneeded categories if that happens.

<details>
<summary><strong>🛠️ Advanced: Crash Reporting, Chinese Font & Building from Source</strong></summary>

### If the game crashes
1. Do **not** reopen the game yet (`UE4SS.log` is overwritten on startup).
2. Copy `UE4SS.log` from `Atomic Heart\AtomicHeart\Binaries\Win64\ue4ss`.
3. Press `Win + R`, open `%LOCALAPPDATA%\AtomicHeart\Saved\Crashes`, and copy `CrashContext.runtime-xml` and `UE4Minidump.dmp` from the latest folder.
4. Send them privately (they may contain your Windows username and PC details).

### Chinese (Simplified)
1. Open ReShade (`Home`) → **Add-ons → RevelaZunidores → Language / Idioma** → **Chinese (Simplified)**.
2. Click **Use the Windows Chinese font (Microsoft YaHei)** if prompted, then restart the game.
3. To revert, switch languages and clear **Settings → Overlay & Styling → Global font**, then restart.

### Building the ReShade Add-on
Requires **Visual Studio 2022 Build Tools** with C++ support:
```bat
reshade_addon\compilar.bat
```

</details>

### Known Limitation
Icons are drawn on top of the screen by ReShade rather than inside the game world. Rapid camera turns may briefly shift distant icons before settling; **Camera sync** in the ReShade panel allows fine-tuning.

---

## 📋 Changelog

### `v1.0.5`
- **Unloaded areas:** With a long distance or *No limit*, collectibles in unloaded areas are now shown using map-level positions.
- **Talking animals:** Base-game cow, pig, and chicken are now tracked.
- **Repeated names fixed:** Items in different areas sharing a name (e.g., 17 Chirpers in DLC3) are no longer hidden.
- **Limbo apples split:** Campaign apples (99) and *Trapped in Limbo* DLC apples now have separate categories and icon colors.
- **Safer long-range teleport:** Pauses game reads while loading and restores position if loading takes over ~12s *(save first before far teleports)*.
- **Note:** Some chests, stashes, Alionka cards, and figurines may appear missing from afar until loaded; most blueprints, apples, and coins appear only in loaded areas.

<details>
<summary><strong>📜 Older Versions (v1.0.0 – v1.0.4)</strong></summary>

### `v1.0.4`
- Fixed crash during area transitions when querying unloaded dialogue names.
- Safer area unloads, staggered item searches, lighter ReShade frame overhead, and invalid-position filtering.
- Excluded 7 background corpses (Vavilov tunnel & Pavlov) and added performance tip next to distance buttons.

### `v1.0.3`
- Per-collectible custom icons, nearest-item teleport list with *Go back* & *Original position*, and optional proximity sound.
- Simplified Chinese support, New Game+ completion tracking, camera-synced projection (no flicker), and Steam screenshot support.
- Removed Python desktop menu (everything is now in the ReShade overlay) and disabled unused UE4SS hooks for stability.

### `v1.0.2`
- Removed development files from release packages.

### `v1.0.1`
- Restored Steam overlay (`Shift+Tab`) compatibility, added per-category marker limits, faster 3s scan during level load, and 500 m ReShade fallback.

### `v1.0.0`
- Initial release.

</details>

---

## 📦 Third-Party Files

`reshade_addon/sdk/` includes headers from [ReShade SDK](https://github.com/crosire/reshade) (BSD 3-Clause) and [Dear ImGui](https://github.com/ocornut/imgui) (MIT).

---

## 🇧🇷 Português (Brasil)

Localizador de colecionáveis para **Atomic Heart** (jogo base + todas as DLCs). Exibe a localização dos colecionáveis do mapa atual, incluindo **Chirpers**, **cadáveres falantes**, **animais falantes**, **caixas dos Testing Grounds**, **projetos de armas**, **maçãs e moedas do Limbo**, **estatuetas da DLC4** e muito mais.

- O inglês é o idioma padrão; **português (Brasil)** e **chinês simplificado** também estão disponíveis.
- Para usar em português, defina `IDIOMA = "pt-BR"` em `RevelaZunidores/Scripts/config.lua` ou troque diretamente pelo overlay do ReShade (`Home` → *Add-ons → RevelaZunidores*).
- Acesse a **[página interativa do projeto](https://davidribeirobr.github.io/RevelaZunidores/)** para guias completos de instalação, controles e changelog em **PT-BR**.

<!-- Footer Banner -->
<div align="center">
  <img width="100%" src="https://capsule-render.vercel.app/api?type=waving&color=0:0b0d10,55:4a1216,100:d9383a&height=95&section=footer" alt="RevelaZunidores Footer"/>
</div>
