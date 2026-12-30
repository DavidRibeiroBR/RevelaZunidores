 <div align="center">

<h1>RevelaZunidores</h1>

<p><strong>Collectible Finder for Atomic Heart (Base Game + All DLCs)</strong></p>

<p align="center">
  <a href="https://davidribeirobr.github.io/RevelaZunidores/"><img src="https://img.shields.io/badge/🌐_OPEN_PROJECT_PAGE-Guides_%26_Interactive_Docs_(EN_%2F_PT--BR)-d9383a?style=for-the-badge" alt="Open Project Page" height="42"></a>
</p>

<p align="center">
  <a href="https://www.nexusmods.com/atomicheart/mods/277"><img src="https://img.shields.io/badge/Nexus_Mods-Download-da8e35?style=for-the-badge&logo=nexusmods&logoColor=white" alt="Nexus Mods" height="28"></a>
  <a href="https://github.com/DavidRibeiroBR/RevelaZunidores/releases"><img src="https://img.shields.io/badge/GitHub-Releases_%26_Source-181717?style=for-the-badge&logo=github&logoColor=white" alt="GitHub Tags" height="28"></a>
</p>

</div>

> **💡 Tip:** Visit the **[Interactive Project Page](https://davidribeirobr.github.io/RevelaZunidores/)** for installation guides, keybinds, changelog, and instant **EN / PT-BR** language switching.

> **📥 To install the mod, download a ZIP from [Releases](https://github.com/DavidRibeiroBR/RevelaZunidores/releases/latest).** The green **Code > Download ZIP** button only gives you the source code, which does not work if extracted into the game.

---

Collectible finder for **Atomic Heart** (base game + DLCs). It displays the locations of collectibles on the current map, including Chirpers, talking corpses, Testing Ground crates, weapon blueprints, Limbo apples and coins, DLC4 statuettes, and more.

English is the default language. Portuguese (Brazil) and Simplified Chinese are also available.

Each collectible has its own icon and color:

![Icons: Chirpers, Talking Dead, talking animals, Lootyagin chests, blueprints, Alionka, apples, coins, Hunter's stashes, figurines](docs/icones.png)

## Parts

| Folder / File | Description |
|---|---|
| `RevelaZunidores/` | UE4SS Lua mod (`Scripts/`) |
| `reshade_addon/` | ReShade add-on (`RevelaZunidores.addon64`) for the in-game overlay, including its C++ source |
| `ue4ss/MemberVariableLayout.ini` | UE4SS member layout for Atomic Heart's modified UE 4.27 |
| `ue4ss/UE4SS_Signatures/` | Signature overrides for UE4SS (ConsoleManager, StaticConstructObject) |
| `ue4ss/UE4SS-settings.ini` | UE4SS configuration for Atomic Heart (`FExecVTableOffsetInLocalPlayer = 0x30`, hot reload and console settings) |

## Requirements

- [UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) v4.0.0
- [ReShade](https://reshade.me/) with add-on support (the `_Addon` installer; tested with 6.8.0 and 6.9.1) — required for the overlay

---

# 📖 Installation Guide — RevelaZunidores

## 🎥 Installation Video

[▶️ Watch the installation tutorial on YouTube](https://youtu.be/NxZAhpDcAh0)

---

### 1. Mod + UE4SS

Download **one** of the ZIPs from [Releases](https://github.com/DavidRibeiroBR/RevelaZunidores/releases) and extract it into the game's `Win64` folder, replacing files when asked:

```text
Atomic Heart\AtomicHeart\Binaries\Win64
```

| ZIP | Use it when |
|---|---|
| `RevelaZunidores-1.0.5-com-UE4SS.zip` | You don't have UE4SS yet. Includes the official UE4SS 4.0.0. |
| `RevelaZunidores-1.0.5.zip` | You already have UE4SS 4.0.0 in the game. |

The ZIPs follow the game's folder structure and the mod is already enabled. Older UE4SS versions do not work.

**Vortex:** install the [Atomic Heart extension](https://www.nexusmods.com/site/mods/1832) and use the ZIP **with UE4SS** (`com-UE4SS`). Do not use the mod-only ZIP in Vortex: it would install just the scripts, without the on-screen icons. If Vortex reports a conflict with another UE4SS, let RevelaZunidores load after it. ReShade is still installed separately.

### 2. ReShade (on-screen icons)

Download **ReShade with full add-on support** from [reshade.me](https://reshade.me/) (tested with 6.8.0 and 6.9.1). Run it, select `AtomicHeart-Win64-Shipping.exe`, and click **Next** until it finishes. No extra effects are needed.

> **⚠️ The installer name must end in `_Addon.exe`**, for example `ReShade_Setup_6.9.1_Addon.exe`. The regular ReShade does not load this mod: its panel opens, but RevelaZunidores is missing and the Add-ons tab says *"Some add-ons were not loaded because this build of ReShade has only limited add-on functionality"*. To fix it, run the `_Addon` installer over the same game.

The video shows the older, manual installation; the result is the same.

---

<details>
<summary><strong>⚠️ Troubleshooting</strong></summary>

<br>

If the mod does not work correctly, double-check that:

- UE4SS was installed in the correct directory.
- The files were replaced when extracting the ZIP.
- The `RevelaZunidores` folder is inside `ue4ss\Mods`.
- `RevelaZunidores.addon64` is next to `AtomicHeart-Win64-Shipping.exe`.
- ReShade was installed with the `_Addon.exe` installer. If the ReShade panel opens but RevelaZunidores is not in the Add-ons tab, you have the regular version.

</details>

---

<sub>Enjoy using RevelaZunidores!</sub>

---

## 🧠 How It Works

1. **The Lua mod (UE4SS)** looks for the collectibles the game has loaded and reads their positions. For areas not loaded yet, it uses positions taken from the game's own maps.
2. **It checks what you already obtained** in the game's own records, so those items are hidden or shown in gray.
3. **The ReShade add-on** draws the icons, the compass and the item list on top of the screen.

The mod does not change your save files or the game's files.

## 🎮 In-Game Controls

| Key | Action |
|---|---|
| F5 | Switch between categories |
| F6 | Export the map's actor classes to `classes.txt` |
| F7 | Export the selected category's items to `encontrados.txt` and the console |
| F8 | Teleport to the next item in the selected category |
| F9 | Export details of the nearest item to `inspecao.txt` |
| Ctrl+Shift+I | Show/hide the markers |
| PrintScreen | Save a screenshot to the Steam library |
| Ctrl+R | Reload all UE4SS mods |

To teleport to a specific item, open ReShade (**Home**) > **Add-ons > RevelaZunidores > Nearest items and teleport**.

F5–F9 can be changed in `config.lua` (`TECLAS`). The marker shortcut and the PrintScreen option are in ReShade: **Home > Add-ons > RevelaZunidores**.

## ⚙️ Settings

Edit `RevelaZunidores/Scripts/config.lua`:

- `IDIOMA = "en"` (default), `"pt-BR"` or `"zh-CN"`.
- `DISTANCIA_PADRAO_M`: default display distance in meters. Each category can override it using `distancia`. Set to `0` for unlimited distance.
- `OCULTAR_COLETADOS`: hides what you already obtained, including in New Game+ (default `true`).
- Categories, class keywords, and reference counts can also be configured.

Distance and language can be changed at runtime in the ReShade overlay.

> **⚠️ Performance:** a very long display distance, or **No limit**, can draw many icons at the same time and make the game heavier, especially in Limbo. If that happens, lower the distance and uncheck the categories you don't need.

### If the game crashes

1. Don't reopen the game yet: `UE4SS.log` is overwritten every time it starts.
2. Copy `UE4SS.log` from `Atomic Heart\AtomicHeart\Binaries\Win64\ue4ss`.
3. Press Win + R, open `%LOCALAPPDATA%\AtomicHeart\Saved\Crashes` and copy `CrashContext.runtime-xml` and `UE4Minidump.dmp` from the most recent folder.
4. Send them privately: they can contain your Windows user name and PC details.

### Chinese (Simplified)

1. Open ReShade (**Home**) > **Add-ons > RevelaZunidores > Language / Idioma** and choose **Chinese (Simplified)**.
2. If the button **Use the Windows Chinese font (Microsoft YaHei)** appears, click it and restart the game.

ReShade uses one font for its whole interface, so this changes the entire panel. To go back, choose another language, then clear **Settings > Overlay & Styling > Global font** and restart the game.

## Known limitation

Icons are drawn on top of the screen by ReShade, not inside the game world. When you turn the camera quickly, distant icons may shift slightly before settling. **Camera sync** in the ReShade panel allows fine tuning.

## 🔨 Building the ReShade Add-on

Requires Visual Studio 2022 Build Tools with C++ support.

- Build: `reshade_addon/compilar.bat`

## 📋 Changelog

### 1.0.5

- **Items of areas that are not loaded yet:** with a long distance or "No limit", the mod now also shows collectibles of areas the game has not loaded, using positions read from the game's own maps. Before, it could only show what was already loaded.
- **Talking animals:** the cow, the pig and the chicken of the base game are now found.
- **Items with repeated names:** items of different areas that share a name are no longer hidden (for example, 17 Chirpers of DLC3 share 8 names).
- **Limbo apples split in two categories:** the 99 apples of the campaign and the ones of the Trapped in Limbo DLC, each with its own icon color.
- **Safer teleport to areas that are not loaded:** the mod stops reading the game while the area loads, and brings you back if it does not load in about 12 seconds. Teleporting far away can still crash the game, so save first.
- **Good to know:** chests, stashes, Alionka cards and figurines you already took may look missing from far away until you get close. Most blueprints, apples and coins still appear only in loaded areas.

### 1.0.4

- **Crash fix:** the game could crash while loading a new area, even without teleporting. The mod asked for the name of a dialogue that had not loaded yet.
- **Safer area changes:** the mod no longer keeps references to items of areas the game has unloaded.
- **Lighter searches:** item searches are spread over time and run more often only near items you are missing. Far items can take up to 3 seconds to appear or disappear.
- **Lighter ReShade panel:** less work per frame and faster loading of the item list.
- **Talking corpses:** seven background bodies (Vavilov tunnel and Pavlov) are no longer marked.
- **Performance tip in the panel:** a note next to the distance buttons about showing too many icons at once.
- **More robust data reading:** invalid positions are ignored instead of reaching the overlay.

### 1.0.3

- **New icons:** each collectible type has its own icon and color, based on how it looks in the game. The old diamonds are still available in the ReShade panel.
- **Teleport in the ReShade panel:** a list of the nearest items with distance and direction, a Teleport button for each one, a Go back button and an Original position button, which returns to the last solid ground before the jumps. After a teleport the mod holds you in place for a few seconds while the area loads. **Warning:** far away areas may not be loaded; you can fall into the void or the game can crash, so save first.
- **Proximity sound:** an optional soft note that speeds up as you approach the nearest missing item. It goes silent within 5 m of the item (adjustable or optional). Volume and range are in the ReShade panel; the sound is off by default.
- **Simplified Chinese:** ReShade panel and mod messages, using the game's official terms. If the panel shows no Chinese characters, it offers to switch to the Windows Chinese font.
- **New Game+:** items you already obtained are no longer marked. The mod now checks the game's own records for Chirpers, talking corpses and animals, blueprints, and opened chests.
- **Desktop window no longer in the ZIPs:** the ReShade panel now has the item list, teleport and proximity sound, so Python is not needed. When updating, you can delete the old `menu` folder.
- **Pears (Limbo) removed:** the game has no collectible pear. Settings of the other categories are kept.
- **See what you already collected:** an option in the ReShade panel (off by default) shows those items in gray, so you can find their original spots in New Game+.
- **Talking corpses:** the neuropolymer corpses of DLC4 are no longer marked as talking corpses.
- **Markers follow the camera:** the add-on reads the camera every frame, so icons no longer lag behind when you turn. **Camera sync** in the ReShade panel allows fine tuning.
- **No more flicker:** the overlay no longer disappears for a single frame while the mod updates its data.
- **Stability:** two UE4SS hooks the mod does not use are now off in the bundled `UE4SS-settings.ini` (`HookProcessInternal`, `HookProcessLocalScriptFunction`); a crash was traced to one of them. If you use Blueprint mods (LogicMods), set both back to `1`.
- **Screenshots:** PrintScreen saves to the Steam screenshot library instead of the game's `Win64` folder.
- **Shortcuts:** the marker shortcut (Ctrl+Shift+I) and the F5–F9 keys can be changed or turned off.
- **Easier installation:** the ZIPs follow the game's folder structure, the mod comes enabled, and there is a ZIP that includes UE4SS.

### 1.0.2

- Removed development files from the package. No functionality changes.

### 1.0.1

- **Steam overlay compatibility:** Shift+Tab works again. The bundled `UE4SS-settings.ini` no longer opens the UE4SS debug window (`GuiConsoleEnabled = 0`), which previously interfered with the Steam overlay.
- **Category-specific marker limits:** Marker and compass limits can now be configured per category. This prevents categories with many nearby items (such as Limbo apples) from hiding other selected categories.
- **Faster marker initialization:** Markers appear within seconds of loading a save. The mod repeats the full scan every 3 seconds while the level is loading instead of waiting 60 seconds.
- **ReShade distance fallback:** The ReShade add-on uses a 500 m distance limit when the mod does not provide a category-specific distance, instead of using unlimited distance.

### 1.0.0

- First release.

## 📦 Third-Party Files

`reshade_addon/sdk/` contains headers from:

- [ReShade SDK](https://github.com/crosire/reshade) — BSD 3-Clause License
- [Dear ImGui](https://github.com/ocornut/imgui) — MIT License

These components are distributed under their respective licenses.

---

## 🇧🇷 Português (Brasil)

Localizador de colecionáveis para **Atomic Heart** (jogo base + DLCs). Exibe a localização dos colecionáveis do mapa atual, incluindo Chirpers, cadáveres falantes, caixas dos Testing Grounds, projetos de armas, maçãs e moedas do Limbo, estatuetas do DLC4 e muito mais.

O inglês é o idioma padrão. O português (Brasil) e o chinês simplificado também estão disponíveis.

Para utilizar o mod em português, defina `IDIOMA = "pt-BR"` no arquivo `config.lua`, ou altere o idioma diretamente pelo overlay do ReShade.

Acesse a [página interativa do projeto](https://davidribeirobr.github.io/RevelaZunidores/) para consultar os guias de instalação, controles, changelog e alternar instantaneamente entre EN e PT-BR.
