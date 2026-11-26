# ROB RUN — External ESP + Aimbot

Cheat **externe** pour ROB RUN (Steam, IL2CPP / Unity 6, protégé **EAC**).

---

## Comment on contourne EAC

EAC protège le jeu sur 4 fronts classiques :

| protection EAC | effet normal | ce qu'on fait |
|---|---|---|
| **Blocklist de drivers** | refuse de charger tout driver non signé / vulnérable connu | ❌ on ne charge **aucun driver Windows** |
| **DSE** (signature obligatoire) | bloque les drivers non signés | ❌ rien à signer : pas de driver Windows |
| **Stripping de handle** | retire `OpenProcess` sur le jeu | ❌ on n'utilise **aucun handle** — on lit par PID côté noyau |
| **Anti-injection** | détecte DLL/hooks injectés | ❌ on n'injecte **rien** |

### Le principe : lire la mémoire *avant* Windows

1. Au **boot**, on démarre sur une clé USB (shell UEFI). Le `startup.nsh` charge **`memory.efi`**, un **driver UEFI runtime** — il tourne au niveau firmware, **avant** le démarrage de Windows, donc hors de portée d'EAC.
2. `memory.efi` **hooke `SetVariable`** du firmware et, quand on l'appelle, exécute **`MmCopyVirtualMemory`** (le même appel noyau que les drivers utilisent) pour lire/écrire la mémoire de n'importe quel process par son **PID**.
3. L'overlay (`rr_esp.exe`, process utilisateur normal) lui parle via **`NtSetSystemEnvironmentValueEx`** — une **API Windows légitime et banale** — avec une variable EFI nommée `Alex`.

```
overlay (usermode)
   │  NtSetSystemEnvironmentValueEx("Alex", cmd)
   ▼
firmware : SetVariable  ──►  memory.efi
   │                            │  MmCopyVirtualMemory(pid, addr)
   ▼                            ▼
(lecture/écriture de la mémoire du jeu, sans handle, sans driver, sans injection)
```

**Résultat :** EAC ne voit ni driver à bloquer, ni handle à retirer, ni code injecté. Le seul point d'entrée est un appel API standard.

### ⚠️ Ce que ça ne protège pas

- **Le ban comportemental** (signalements, replays, visée impossible) : le vrai risque.
- Le canal EFI est *théoriquement* observable si un anti-cheat surveille spécifiquement les écritures de variables EFI — improbable, mais pas impossible.
- L'overlay est **visible à l'écran** : ne streame/record pas avec l'ESP.

> Rien n'est « indétectable » à 100 %, mais ce montage est à peu près le plus furtif possible **en externe**.

---

## Fichiers

| fichier | rôle |
|---|---|
| `play.bat` | **lanceur quotidien** (jeu + overlay, admin) |
| `rr_esp.exe` | l'overlay ESP + aimbot + radar (binaire final) |
| `format_usb.bat` | prépare la clé EFI (**une seule fois**) |
| `usb_efi\` | contenu à copier sur la clé (`memory.efi`, shell, `startup.nsh`) |
| `build_efi_esp.bat` | recompile l'overlay (VS installé) |
| `redump.bat` | re-dump les offsets après une MAJ du jeu |
| `client\` | le backend mémoire (`efi_mem.*`) |
| `imgui_overlay\` | le code de l'ESP/aimbot + la lib ImGui |
| `il2cppdumper\` | l'outil de dump (pour les offsets) |
| `dumpout\` | le dump IL2CPP de référence (gros) |
| `_archive\` | anciens tests/probes (supprimable) |

---

## Installation (une seule fois)

1. Lance **`format_usb.bat`** (admin) : il formate une clé en FAT32 et y copie `usb_efi\`.
2. **Redémarre** le PC et **boote sur la clé** (F8/F12/Échap). Le shell UEFI charge `memory.efi` tout seul puis démarre Windows.

## Utilisation (chaque session)

1. Boote sur la clé EFI (étape ci-dessus).
2. Double-clique **`play.bat`** → lance le jeu + l'overlay.
3. Contrôles :
   - **INSERT** : ouvrir/fermer le menu ;
   - **clic droit maintenu** : aim assist ;
   - **END** : quitter l'overlay.

Menu : ESP, boîtes, noms, local, morts, radar, aim assist (mode silent/souris, FOV, smooth, height, lead).

## Après une mise à jour du jeu

Si le jeu se met à jour, les offsets peuvent bouger. Relance :

```
redump.bat
```

Il re-génère `dumpout\` via Il2CppDumper. Reporte ensuite les nouveaux offsets dans les `#define` en haut de `imgui_overlay\main.cpp` (ils y sont tous regroupés et commentés), puis recompile avec `build_efi_esp.bat`.

## Avertissement

Usage à tes risques. Cheat en ligne = bannissement possible.
