<div align="center">

<img src="sfvita/assets/icon0.png" alt="VitaFlix icon" width="96" height="96">

# VitaFlix

**A native streaming client for the PlayStation Vita.**

Browse films, series and live TV and play them directly on the console over Wi-Fi.
No PC, phone or companion app required.

![Platform](https://img.shields.io/badge/platform-PS%20Vita-0b6fb0)
![Release](https://img.shields.io/badge/release-0.1-4fe0c4)
![Status](https://img.shields.io/badge/status-early%20release-orange)
![License](https://img.shields.io/badge/license-Apache--2.0-blue)
![Languages](https://img.shields.io/badge/UI-IT%20%C2%B7%20EN%20%C2%B7%20ES%20%C2%B7%20FR%20%C2%B7%20DE%20%C2%B7%20PL-lightgrey)

<img src="tests/screens/home.png" alt="VitaFlix home screen" width="720">

</div>

---

## Project status

VitaFlix is a personal project. I built it for my own use, and as an Italian speaker I have mostly tested the Italian interface and the Italian providers (StreamingCommunity and Pluto TV IT).

The other interface languages and providers have only been through the automated checks listed under [Testing status](#testing-status) and still need real-world testing. That is why this public release is numbered **0.1**. Expect rough edges outside the Italian setup.

Bug reports and issues are very welcome. See [Reporting bugs](#reporting-bugs).

## Table of contents

- [Project status](#project-status)
- [Features](#features)
- [Requirements](#requirements)
- [Installation](#installation)
- [Getting started](#getting-started)
- [Controls](#controls)
- [Settings](#settings)
- [Providers](#providers)
- [Building from source](#building-from-source)
- [Project structure](#project-structure)
- [Testing status](#testing-status)
- [Known limitations](#known-limitations)
- [Reporting bugs](#reporting-bugs)
- [Credits](#credits)
- [License](#license)
- [Disclaimer](#disclaimer)

## Features

- **Native Vita application.** Written in C/C++ with VitaSDK. It runs standalone on the console with no streaming server on another device.
- **Films, series and live TV.** Home, Films, TV Series, Search and Favorites tabs, with season and episode browsing for series.
- **Hardware-accelerated playback.** H.264 is decoded by the Vita's AVC decoder. HTTPS HLS streams up to 1280 × 720 are supported, with AAC, AC-3, E-AC-3 and MP3 audio.
- **13 providers in 5 language groups.** Providers are grouped by language, as in the Android app, and can be starred as favorites.
- **Localized interface.** The UI is available in Italian, English, Spanish, French, German and Polish and follows the console's system language.
- **Touch and button input.** Every screen works with the buttons. Touch can be used to tap stars and to seek on the playback timeline.
- **Tunable streaming.** Preferred resolution (360p, 480p or 720p) and startup buffer (5, 10 or 18 seconds) can be set for slower networks.
- **Custom LiveArea.** Original icon, gate and background artwork.

## Requirements

- A PlayStation Vita with homebrew enabled (for example HENkaku, h-encore² or Ensō)
- [VitaShell](https://github.com/TheOfficialFloW/VitaShell) to install the package
- A Wi-Fi connection

## Installation

1. Download [`VitaFlix-0.6.vpk`](VitaFlix-0.6.vpk) from this repository.
2. *(Optional)* Verify the file. Its SHA-256 checksum is:

   ```
   cd598b18ba4222af1fd1b8fe39b4f4136a5f126b67c33d4d0469c924324375be  VitaFlix-0.6.vpk
   ```

3. Copy the file to the Vita, for example over USB or FTP with VitaShell.
4. Open the file in VitaShell and confirm the installation.
5. Launch **VitaFlix** from the LiveArea. The title ID is `STRFLX001`.

Installing a newer `.vpk` the same way updates the existing installation.

Release 0.1 is distributed as `VitaFlix-0.6.vpk`. The file name keeps the internal build number.

## Getting started

On first launch, VitaFlix picks the interface language from the console's system language. Unsupported languages fall back to English. It then opens the **provider picker** with the providers for that language. If none match, it uses the English group.

<div align="center">
<img src="tests/screens/providers-it.png" alt="Provider picker" width="640">
</div>

1. Use **L / R** to change the language filter.
2. Press **✕** to choose a provider.
3. Press **□** or tap the star to add a provider to your favorites.

If the system language changes, the provider picker opens again on the next launch.

## Controls

### Browsing

| Button | Action |
| --- | --- |
| **L / R** | Switch tabs (Home, Films, TV Series, Search, Favorites) |
| **D-pad** | Move the selection |
| **✕** | Open the selected title or its episodes |
| **□** | Add or remove a favorite |
| **△** | Search |
| **○** | Open the provider picker |
| **SELECT** | Refresh the catalog |
| **START** | Open settings |

### Provider picker

| Button | Action |
| --- | --- |
| **L / R** | Change the language filter |
| **✕** | Select the provider |
| **□** / tap the star | Add or remove a favorite |
| **△** | Toggle between favorites and the full list |
| **○** | Back |

### Playback

| Button | Action |
| --- | --- |
| **✕** | Pause, resume, or retry after an error |
| **← / →** or tap the timeline | Seek (on-demand video only) |
| **SELECT** | Show or hide the video statistics |
| **○** | Exit the player |

Live broadcasts may have no seekable timeline.

## Settings

Press **START** on the home screen to open settings. Press **START** again to save and close.

<div align="center">
<img src="tests/screens/settings.png" alt="Settings screen" width="640">
</div>

| Setting | Options | Default |
| --- | --- | --- |
| Provider | Any available provider | Based on the system language |
| Preferred quality | 360p, 480p, 720p | 480p |
| Startup buffer | 5 s, 10 s, 18 s | 10 s |
| Touch controls | On, Off | On |
| Video statistics | On, Off | Off |

> [!IMPORTANT]
> **480p is the recommended quality** and the default. In my tests, 720p caused playback problems, so I suggest keeping 480p unless you want to experiment.

> [!TIP]
> On slow or unstable connections, use **360p** with an **18 s** startup buffer.

## Providers

All provider logic is adapted from [Streamflix Reborn](https://git.gay/streamflix-reborn2/streamflix), revision `114c10e0579dc9eecb6369e2a6061cc36c041a3a`.

| Language group | Films and series | Live TV |
| --- | --- | --- |
| Italiano | StreamingCommunity | Pluto TV IT |
| English | StreamingCommunity (EN) | Pluto TV US, IPTV-All World |
| Deutsch | Filmpalast | Pluto TV DE |
| Español | — | Pluto TV ES, Pluto TV MX, Pluto TV AR, IPTV Spain |
| Français | FrenchStream | Pluto TV FR |

Language groups follow the Android app. The audio language of a single stream may differ from its group.

Every provider passed a video and PCM audio decoding check during development. Individual channels may still be offline, geo-restricted or use unsupported media. The app ships a small cache of catalog listings and contains no video files.

<details>
<summary>Provider picker in all supported interface languages</summary>
<br>
<img src="tests/screens/languages.png" alt="Provider picker in six languages" width="800">
</details>

## Building from source

### Prerequisites

- Linux
- [VitaSDK](https://vitasdk.org/), with the `VITASDK` environment variable set
- The Vita ports of SDL2, zlib and pthread (installable with `vdpm`)
- Standard tools: `bash`, `make`, `tar`, `xz` and `sha256sum`

FFmpeg and the other dependencies (curl, Mbed TLS, libwebp, Zstandard) are bundled as source or prebuilt archives in `dl/`, so no other download is needed.

### Build

```bash
export VITASDK=/usr/local/vitasdk   # adjust to your installation
bash build.sh
```

`build.sh` runs these steps:

1. Checks the archives in `dl/` against `SHA256SUMS`.
2. Unpacks curl, Mbed TLS, libwebp and Zstandard into `libs/`.
3. Configures and cross-compiles a minimal FFmpeg 7.1.1 with `ffbuild.sh`.
4. Compiles and links the application and packs the installer with `sfvita/build.sh`.

The installer is written to **`sfvita/VitaFlix-0.6.vpk`**.

### Modifying FFmpeg

FFmpeg is built without its own network layer. The HTTPS protocol is provided by the native client in `sfvita/src/https.c`. To relink against a modified FFmpeg, edit the extracted `ffmpeg-7.1.1/` tree and run `build.sh` again.

## Project structure

```
.
├── build.sh              # Top-level build: verify, unpack, FFmpeg, app
├── ffbuild.sh            # Minimal FFmpeg 7.1.1 configuration for the Vita
├── SHA256SUMS            # Checksums for the archives in dl/
├── VitaFlix-0.6.vpk      # Prebuilt installer
├── dl/                   # FFmpeg source and dependency archives
├── sfvita/
│   ├── build.sh          # Application build and VPK packaging
│   ├── vita.ld           # Linker script
│   ├── src/
│   │   ├── main.cpp      # Release entry point
│   │   ├── registry.inc  # Provider registry
│   │   ├── channels.inc  # Live channel parsing
│   │   ├── providers.hpp # Catalog and episode flows ported from Streamflix
│   │   ├── media.hpp     # Stream download, buffering and demuxing
│   │   ├── output.hpp    # Audio output and hardware video decoding
│   │   ├── play.hpp      # Player
│   │   ├── https.c       # HTTPS protocol for FFmpeg
│   │   ├── i18n.hpp      # Translations
│   │   └── unit.cpp, test.cpp, sweep.cpp   # Test drivers (not in the release)
│   ├── vendor/           # cJSON, stb_image, stb_truetype
│   └── assets/           # LiveArea, fonts, CA bundle, cached listings, licenses
├── tests/                # Screenshots, logs and test results
└── vf/art/               # Artwork sources and render script (not part of the build)
```

The scripted UI capture is enabled by the `UI_TEST` define and is not included in release builds.

## Testing status

| Area | Method | Result |
| --- | --- | --- |
| Italian interface and Italian providers | Everyday use by the author | Tested |
| Installation, startup and UI | [Vita3K](https://vita3k.org/) emulator | Passed; screenshots in [`tests/screens`](tests/screens) |
| Language and provider selection | Vita3K, all six UI languages | Passed; see [`tests/languages.txt`](tests/languages.txt) |
| Unit tests | Test driver `sfvita/src/unit.cpp` | Passed; see [`tests/unit.txt`](tests/unit.txt) |
| Stream decoding | Desktop build of the provider and media code | Passed for the samples in [`tests/playback.txt`](tests/playback.txt) |
| Other interface languages and providers | Everyday use | **Not yet tested** |

The stream decoding checks used a desktop build because the emulator could not resolve remote hosts. If you use VitaFlix in another language or with another provider, please share your results in an issue.

## Known limitations

- Maximum resolution is 1280 × 720. Only HTTPS HLS streams with H.264 video are supported.
- 720p playback caused problems in my tests. 480p is the recommended setting.
- Live channel lists change over time, and some channels may fail to open or have no audio.
- Some content may be unavailable in your region.
- Interface languages other than Italian, and providers outside the Italian group, have not yet been tested in everyday use.

## Reporting bugs

Bug reports, issues and feedback are welcome, especially for the languages and providers I could not test myself. Please open an issue on the [issue tracker](https://github.com/SancioPanza88/VitaFlix/issues) and include as much of the following as you can:

- the interface language and the provider you were using
- the title or channel, what you expected and what happened instead
- your homebrew setup and firmware version
- a photo or screenshot of the problem

For playback problems, press **SELECT** in the player to show the video statistics and include them in the report.

## Credits

- **[Streamflix Reborn](https://git.gay/streamflix-reborn2/streamflix)**: original provider logic (Apache 2.0)
- **[FFmpeg](https://ffmpeg.org/)** 7.1.1: demuxing and audio decoding (LGPL 2.1 or later)
- **[SDL2](https://www.libsdl.org/)**, **[curl](https://curl.se/)**, **[Mbed TLS](https://www.trustedfirmware.org/projects/mbed-tls/)**, **[zlib](https://zlib.net/)**, **[Zstandard](https://facebook.github.io/zstd/)**, **[libwebp](https://chromium.googlesource.com/webm/libwebp)**
- **[cJSON](https://github.com/DaveGamble/cJSON)** and **[stb](https://github.com/nothings/stb)**
- **[Open Sans](https://fonts.google.com/specimen/Open+Sans)** by Google (Apache 2.0)
- **[VitaSDK](https://vitasdk.org/)** and the PS Vita homebrew community

The full third-party notices are in [`sfvita/assets/data/licenses`](sfvita/assets/data/licenses). For the launcher artwork, see [`vf/art/README.md`](vf/art/README.md).

## License

VitaFlix is released under the [Apache License 2.0](LICENSE).

FFmpeg is used under the LGPL 2.1 or later. Its complete source, the build changes and the application source needed to relink it are included in this repository.

## Disclaimer

VitaFlix is an independent homebrew project. It is not affiliated with, endorsed by or sponsored by Sony Interactive Entertainment or any content provider listed above. "PlayStation" and "PS Vita" are trademarks of Sony Interactive Entertainment Inc.

VitaFlix hosts no media. Catalog text and artwork belong to their respective owners. You are responsible for making sure that you have the right to access any content you play and that your use complies with the laws of your country.


## VitaFlix Brasil (community fork)

Experimental 0.6.2 PT-BR: [download the pre-release](https://github.com/joaopedr00000/VitaFlix-PTBR/releases). The Brazilian provider group includes VitaFlix Brasil (combined), IPTV-org Brasil, CatTV Brasil, Pluto TV Brasil, Runtime Brasil, Broadcast Atlas BR and a personal M3U list. Public FAST/free-to-air sources are external and availability, authorization and regional restrictions may change. No geo-bypass, DRM workaround or subscription bypass is implemented.

- Select a Brazilian provider in the provider picker. Portuguese (Brazil) system locale defaults to VitaFlix Brasil on first configuration.
- Hold SELECT and press left/right on Home or Live TV to cycle categories, or tap the category line. Search also matches channel name and category.
- Copy a legally accessible UTF-8 M3U list to `ux0:data/streamflix/iptv.m3u` via VitaShell, then select Minha lista M3U. Only HTTPS HLS-compatible streams are supported. Copy an optional uncompressed XMLTV guide to `ux0:data/streamflix/epg.xml` (max 13 MB) for current programme text, matched by tvg-id. No personal list or guide is uploaded.
- Public playlists are cached for 15 minutes and refreshed during browsing; stale cache may be used on network failure. Duplicate channel names are merged in the combined view. Selected channels are probed by the existing HLS resolver; not every channel is probed in advance. Auto quality is a conservative 480p target, not adaptive bitrate switching.
- HEVC remains opt-in and experimental (8-bit, up to 480p). H.264 hardware playback remains the default.

Sources: [IPTV-org](https://github.com/iptv-org/iptv), [CatTV](https://github.com/SamuelSantos-R/cattv-playlist), [Pluto playlist](https://github.com/BuddyChewChew/app-m3u-generator), [Runtime playlist](https://github.com/josemtocco/m3u-fast-br), [Broadcast Atlas](https://broadcastatlas.com/official/br). Direct public broadcaster links serve as fallback. External playlist links are not an endorsement or a guarantee of rights. Use only streams you are authorized to access. New sources have not yet been validated on a physical Vita.


### 0.6.3: estabilidade das transmissões

O buffer inicial oferece 20, 30 (padrão), 45 e 60 segundos. O cache de segmentos HLS comprimidos foi ampliado para 28 MiB, com até 32 segmentos prontos e pré-carregamento também em playlists ao vivo. A reserva real depende da janela da transmissão, bitrate, memória e rede; não é possível garantir ausência de pausas. A reprodução ao vivo começa mais atrás da borda ao vivo. A resolução de vídeo fica limitada a 960×544; playlists 720p/1080p são ignoradas quando há alternativa e streams exclusivamente superiores são rejeitados. Não há transcodificação no console. HEVC continua limitado a 480p.


### 0.6.4 experimental: downscale automático

Quando não há variante compatível com a tela, o seletor aceita H.264 até 720p preferencialmente por hardware e tenta até 1080p por software como último recurso experimental. A imagem é reduzida antes da fila de apresentação para no máximo 960×544, mantendo proporção (16:9 resulta em 960×540). Streams menores não são ampliados pelo scaler. A taxa de download e o custo da decodificação continuam correspondendo à resolução de origem. HEVC continua limitado a 480p. O buffer da 0.6.3 foi preservado. A versão estável anterior permanece disponível.
