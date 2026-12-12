# Portage iOS 16 → Redmi 7 (onclite / onc, SDM632)

## Fait (2026-12-02)

| Étape | Résultat |
|---|---|
| Sauvegarde | `backup-redmi7/` : persist, persistbak, modemst1/2, fsg, fsc, boot, recovery (TWRP), dtbo, vbmeta, devinfo, splash, logo, misc, DDR, sec. SHA1 vérifiés contre le téléphone |
| Lancer notre code | `fastboot boot` **refusé** par LK (même TWRP officiel). Méthode : image dans `recovery` → `adb reboot recovery`. Format accepté : boot header v1, `Image.gz` + DTB SDM632+PMI632 (msm-id 349, pmic-id 65558 37), os_patch_level 2099-12 |
| test0 | écran blanc → **notre code s'exécute** |
| test1 | texte lisible : framebuffer LK **24 bpp, 2160 octets/ligne, ordre RGB** à 0x90001000 |
| test2 | cœur de démarrage Silver (MIDR 0x51AF8014) : EL1, **pas de 16K**, pas de LSE ni PAN ; **GICv2** confirmé (352 IRQ, 8 CPU) ; timer 19,2 MHz ; framebuffer en **BGR** |
| test3 | PSCI 1.0 ; `CPU_ON` réveille les **4 cœurs Gold** 0x100–0x103 (MIDR 0x51AF8002) en EL1, **tous avec les pages 16K** |
| test4 | l'écran passe par le pipe MDP **RGB0** ; bascule **24 → 32 bpp réussie** (format 0x000236ff, unpack 0x03020001, stride 2880, flush CTL bit 3) : XNU pourra utiliser le framebuffer en a8r8g8b8 |
| Compilation XNU | run 46878155024 réussi (15 min, macos-15-intel) : `kernel.development.sweet` (noyau ios-topaz de référence) |
| Retour en fastboot après test | ne marche pas (repart sur Android) ; sans gravité |

## Stratégie noyau

Les deux défis du Redmi 7 ont déjà été résolus séparément par deux portages publics basés sur ios-sweet :

| Défi | Portage qui l'a résolu | Quoi reprendre |
|---|---|---|
| Cœurs **ARMv8.0** (pas de LSE, pas de PAN, pas de `ldapr`) | **ios-topaz** (Redmi Note 12 4G, SD685) — `MakrSas/ios-topaz`, branche `topaz` | patch 0081 (émulation LSE/`ldapr` dans `handle_uncategorized`), build `-mcpu=cortex-a53`, PAN off ; démarrage sur un cœur Gold (A73) via PSCI `CPU_ON` si le cœur de boot n'a pas les pages 16K |
| **GICv2** (GIC-400, mémoire mappée) | **Galaxy S7** (Exynos 8890) — `wardevsa/ios-a5xelte`, branche `herolte` | pilote GICv2 de leur config `MACHINE_CONFIG=HEROLTE` ; leur loader démarre aussi depuis une partition (BOOT) et non `fastboot boot`, comme nous (recovery) |

Restent propres au Redmi 7 : pilote **eMMC SDHCI** (0x07824900), tactile **Goodix GT1x** I²C-3 @0x14 (BLSP QUP v2, pas GENI), PMIC PM8953/PMI632 via SPMI @0x0200f000.

## Dépôt et compilation

- Fork public `ios-onclite` d'ios-topaz (branche `topaz`) sur le compte de l'utilisateur ; travail Redmi 7 sous `onclite/`.
- `macos-14` n'existe plus sur GitHub Actions : workflow passé sur `macos-15-intel` (Xcode 16) + patch
  `0999-onclite-xcode16-iig-kernel-content` repris du portage Galaxy S7 (`0083-xcode27-iig-kernel-content`).
- Run 46878155024 : première compilation de référence (config SWEET + patchs topaz, sans changement onclite).
- GICv2 à reprendre du S7 : `0086-a5xelte-gicv2-platform.patch` (GICC_IAR/EOIR dans `sleh_irq`, init GICD/GICC
  dans `pe_init_fiq`, IPI par GICD_SGIR 0xf00, adresses lues dans l'ADT).

## Démarrages XNU sur le téléphone (2026-12-02)

| Essai | Noyau / image | Résultat |
|---|---|---|
| 1 | topaz (GICv3) | XNU démarre (VM, fbcon), panic `find_gicr_pe_base: cannot find GICR base for core 0` (pe_fiq.c:73) : attendu |
| 2 | + `0990-onclite-gicv2` (run 46965905706) | `cpu=0 mpidr=0x100 came alive; SGI1 OK`, `1/1 CPUs initialized, SGI1 verified`, BSD, MAC, AMFI, AKS, IOWatchdog, IOCoreSurface, HID, platform expert ; puis ~30 s et **reset silencieux** (pas de panic : `debug=0xc` aurait figé l'écran) |
| 3 | même noyau ; ADT sans `disp0`/`wlan`, boot-args `sweetcpufreq=0 sweettouch=0 sweetkeys=0 sweetusb=0 sweetbattery=0 sweetchg=0 sweetaccel=0` | va jusqu'au montage de la racine : `Failed to write boot-picker-bringup-reason to NVRAM` = `IOSetRecoveryBoot(BSD_BOOTFAIL_MEDIA_MISSING)` puis reboot. **XNU démarre entièrement ; il ne manque que le disque** |

| 4 | même noyau + RAM disk mockfs = `sweet-init` (`tools/sweet-init.S` + `tools/mkinit.py`), `rd=md0` (`ROOTIMG=` dans `onclite/shim/build.sh`) | **USERSPACE SUR LE TÉLÉPHONE** : `*** SWEET userspace: init running as PID 1 ***` puis `SWEET init: still alive` répété (5 s) — exec Mach-O signé, syscalls, console, timer/ordonnanceur via GICv2 OK (confirmé par l'utilisateur, 2026-12-02) |

Conclusion de l'essai 2→3 : les pilotes sweet/topaz actifs par défaut (SweetFramebuffer : MDP/DSI/Adreno topaz à 0x5e0xxxx sans condition ; cpufreq 0xf523000 ; touch QUP 0x4a88000 ; keys/battery SPMI ; USB 0xa600000) font réinitialiser le SDM632. Chacun devra avoir un chemin onclite avant d'être réactivé.

## eMMC (2026-12-04/05)

| Test | Résultat |
|---|---|
| test5 | lecture LBA 1 avec le contrôleur tel que LK le laisse : `DEAD0002` (aucune réponse) |
| test6 | réveil CMD5/CMD7 (RCA 2) : CMD5 `DEAD0012`, la commande ne part même pas |
| test7/8 | horloge lente + CMD0, puis horloges GCC : CMD0 `DEAD0012` |
| cause | lk2nd `target_uninit()` : `mmc_put_card_to_sleep()` (CMD7 désélection, CMD5 sommeil) + `sdhci_mode_disable()` (core 0x78 bit 0 à 0) avant de lancer un noyau |
| **test9** | **init complète façon LK, lecture seule : GPT « EFI PART » lu et `userdata` trouvée (étape 7)** — résultat lu sans photo : la durée avant reset vaut 5 s + 15 s × étape ; étalonnage 26 s, test9 132 s ⇒ étape 7. `onclite/tools/run-timed.ps1` |

Séquence qui marche (test9/main.c) : GCC SDCC1 BCR reset, AHB + APPS CBCR, RCG = CXO 19,2 MHz ; vendor func (hc+0x10c) = 0xA1C ; core+0x78 |= bit0 | bit13 ; SDHCI RESET_ALL ; PWRCTL (core+0xdc/e0/e4/e8) clear/ack, mask 0xF ; vendor caps (hc+0x11c) |= 1,8 V ; puissance 1,8 V (0x0A puis 0x0B) puis attente d'une demande PWRCTL (bits 0-3 : Linux bit 1 = BUS_ON) et ack (bit 0 bus, bit 2 IO) ; bus 1 bit, 400 kHz (diviseur SDHCI 24) ; CMD0, CMD1 (0x40FF8080) jusqu'à OCR prêt, CMD2, CMD3 (RCA 2), CMD7, CMD13, CMD17 PIO.

### Pilote eMMC dans XNU (2026-12-05)

Patch `0991-onclite-emmc` (`bsd/dev/onclite_emmc.c`, hook `IOFindBSDRoot`, ADT `/onclite-emmc`), run 47445144008.
Lecture seule, PIO CMD17/CMD18, 19,2 MHz bus 1 bit ; partition `emmcroot=` (défaut `userdata`) → `/dev/emmcroot0`, racine `rd=emmcroot0`.
Auto-test `emmctest` (durée avant reset PS_HOLD = 5 s + 15 s × étape) :
étalonnage `emmctest=2` **70 s**, test `emmctest=1` **178 s** ⇒ **étape 7 : le noyau XNU initialise l'eMMC, lit la GPT, trouve `userdata` et publie `/dev/emmcroot0`**.
Note : depuis le noyau, le reset fiable est PS_HOLD (PSCI SYSTEM_RESET revient sans effet sur ce SoC).

### Racine iOS sur l'eMMC (2026-12-12)

- Racine : iPhone X iOS 16.7.16 (20H392), `tools/mkiosroot.sh` (OS 087-86698-044, SystemOS 087-86593-047, AppOS 087-86715-047) + `tools/sweet-root-tweaks.py` ; HFS+ journalisé 16 Go (12 Go utilisés), `onclite/tools/build-root.sh`.
  WSL : noyau 6.18.58.1 sans HFS+ → `hfsplus.ko` compilé depuis `microsoft/WSL2-Linux-Kernel` tag `linux-msft-wsl-6.18.58.1` (`onclite/tools/wsl-hfsplus.sh`) ; apfs-fuse compilé (GCC 15 : `#include <cstdint>` dans PList.h).
- Flash (**Android effacé, accord de l'utilisateur**) : `fastboot -S 256M flash userdata ios16-root.simg` (47 blocs, 1190 s). Sans `-S`, fastboot envoie un bloc de 3,4 Go et LK casse la liaison USB ; après chaque longue écriture la liaison se bloque : Power + Volume bas pour relancer le bootloader.
- Noyau run 47447662001 (0991 avec écriture bornée), image `ios-emmc-boot.img` : `rd=emmcroot0 emmcrw=1 rootrw=1 unentitled_ios_sim_launch=1 ignition_level=1 wdt_test=no_user_checkin launchd_unsecure_cache=1 wdt=-1` + pilotes topaz coupés, cpus=1.
- `fastboot reboot recovery` est ignoré (démarre Android) : recovery par **Power + Volume haut**.
- **Résultat : launchd d'iOS démarre depuis l'eMMC et lance les services (`exec xpcproxy` en rafale à l'écran).** Pas d'interface : `disp0` (SweetFramebuffer) est retiré tant qu'il n'a pas de chemin onclite.

### Affichage iOS (2026-12-12)

Patch `0992-onclite-display` : `SweetFramebuffer` (AppleCLCD) reconnaît `xiaomi,onclite` et scanne par le pipe MDP5 RGB0 (0x01a15000), latché par CTL_FLUSH (0x01a02000 + 0x18) ; plus aucun accès aux adresses topaz (MDP 0x5e0xxxx, DSI, INTF, Adreno) qui faisaient redémarrer le SoC. ADT : `disp0` rétabli en 720×1520 ; boot-args `sweetfb_native=1 sweetfb_noconsole=1`.
Run 49022461630 (image sans le flush CTL0-2) : log `SWEET FB: MDP VIG0 src 0x90001000 stride 2880` (AppleCLCD démarre sans reset du SoC), puis le texte reste figé 2 min.
**Correction** : un logo Apple est apparu, mais l'utilisateur précise qu'il s'agissait de l'image d'AVANT ce patch (sans `disp0`) : c'est donc le logo de la console vidéo du noyau XNU, pas l'interface d'iOS. Ne prouve pas que backboardd dessine. Reste à tester.
Run 49025124239 : flush envoyé à CTL0, CTL1, CTL2 (comme test4), pas encore testé.
CI : Homebrew ne construit plus de bouteilles Intel (sept. 2026) et bloquait le job ; `gum`/`ccache` viennent de leurs releases, `bash` est compilé (`xnu.yml`, étape Deps).

## Prochaines étapes (mises à jour)

Fait : 1 (16K Gold), 2 (shim), 3 (noyau ios-topaz + GICv2), 4 (démarrage depuis la RAM jusqu'à PID 1).
Suivant : **pilote eMMC** — d'abord une sonde en lecture seule (test5 : lire la table GPT par le contrôleur SDHCI
que LK laisse configuré), puis un pilote noyau (bloc + IOMedia), puis la racine iOS HFS+ dans `userdata`
(**efface Android** : accord explicite de l'utilisateur requis avant).

## Prochaines étapes (plan initial)

1. ~~Lire test2/test3~~ → **décidé : XNU 16K pages sur les 4 cœurs Gold**, exactement comme ios-topaz (même MIDR Silver, Gold ARMv8.0 avec TGran16).
2. Shim onclite : console 24 bpp, réveil d'un cœur Gold par PSCI si besoin, init GICv2, chargement du payload XNU depuis le ramdisk de l'image recovery.
3. Noyau : ios-sweet + patches ios-topaz (v8.0) + GICv2 du S7, compilé sur runner macOS GitHub (compte de l'utilisateur).
4. Démarrage depuis RAM jusqu'à « waiting for root device ».
5. Pilote eMMC, racine HFS+ dans `userdata` (**efface Android** — à confirmer avant).
6. Tactile, boutons.
