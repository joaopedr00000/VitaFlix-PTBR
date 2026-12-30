# VitaFlix 0.6.7 PT-BR

Versão experimental baseada no último código publicado da [0.2.1 original](https://github.com/SancioPanza88/VitaFlix/commit/99a039e). Inclui NASA+, US Movies & Series, endereços configuráveis do StreamingCommunity, diagnósticos e as fontes de TV do Brasil.

## Instalação e uso

Instale o [**VitaFlix-0.6.7-PTBR.vpk**](https://github.com/joaopedr00000/VitaFlix-PTBR/releases/download/v0.6.7-ptbr/VitaFlix-0.6.7-PTBR.vpk) pelo VitaShell. O pacote atualiza `STRFLX001` para `00.67` e mantém favoritos e configurações. Confirme **0.6.7** na tela inicial ou em **Configurações**. O arquivo `VitaFlix-0.2.1.vpk` na raiz é a versão original.

- **TV ao vivo | Filmes | Séries**: no **VitaFlix Brasil** e nas outras fontes brasileiras de TV, toque na aba ou use **L/R**. Filmes e Séries abrem o SuperFlix sem alterar a fonte de TV salva. A primeira página de cada categoria vem no pacote com 30 títulos; as capas e a atualização da lista dependem da rede. **Buscar** e **Favoritos** acompanham o último catálogo aberto (TV ou SuperFlix).
- **Reprodução**: o app consulta o Fembed e dá preferência ao MegaEmbed. Só abre playlists HLS HTTPS acessíveis ao cliente nativo. Alguns títulos dependem de JavaScript, verificação no navegador ou servidores indisponíveis. Use apenas conteúdo que tenha autorização para acessar.
- **Catálogo**: nas abas Filmes e Séries, toque nas setas de **Página** ou **Bloco** acima das capas. Na aba Séries, toque em **Séries**, **Animes** ou **Doramas**. Pelo controle, use **SELECT + esquerda/direita** para mudar de página, **SELECT + L/R** para trocar de bloco de até 20 páginas e **SELECT + triângulo** para alternar categorias. O app carrega uma página por vez. A busca mostra os resultados que o site retorna para o termo. **SELECT + cima/baixo** fica reservado ao PSVshell.
- **Troca automática**: o app tenta os próximos links do mesmo título, episódio ou canal. Se a reprodução cair, tenta retomar a posição quando o servidor aceita busca. Na TV, volta ao vivo. O botão **○** interrompe as tentativas.
- **Vídeo**: a saída cabe em 960 × 544 sem deformar a imagem (960 × 540 para 16:9). A seleção prioriza versões menores e aceita playlists apenas em HD ou superior. O Vita decodifica AVC até 1280 × 720 por hardware. Acima disso usa FFmpeg por software. HEVC de 8 bits é opcional. A memória disponível, o codec e a velocidade da CPU podem impedir a reprodução ou causar perda de quadros. O downscale ocorre após a decodificação.
- **Buffer**: em **START**, escolha 20, 30, 45, 60 ou 90 s (45 s em instalações novas). O cache de segmentos usa até 36 MiB, com redução para fontes muito grandes. A janela ao vivo, a taxa de dados e a memória podem reduzir a reserva. A reprodução pode começar antes da meta para limitar a espera. Uma reserva maior pode aumentar o atraso da TV.
- **Retomada**: após uma pausa por falta de dados, a meta temporária de reserva cai para 1,5 s. A reprodução pode voltar antes, se houver quadros e áudio disponíveis. O restante do buffer é preenchido em segundo plano. Na TV, após 8,5 s sem recuperação durante a reprodução, o app tenta outra fonte ou reabre uma vez o último endereço. O tempo total depende da rede e do servidor.
- **Áudio**: ganho fixo de 2× (+6,02 dB) aplicado por software ao PCM estéreo. Um limitador reduz o ganho nos picos. Comece com o volume baixo, principalmente com fones. Use os botões físicos do Vita para ajustar o volume.

### Menu durante o vídeo

Pressione e solte **SELECT** ou toque em **SELECT   Opções** nos controles do vídeo. Use cima/baixo e **X** ou toque na opção. **○** volta e **SELECT** fecha o menu.

- **Mudar fonte**: escolha um servidor anunciado pelo provedor. A lista indica a fonte atual. A troca vale para a reprodução em curso. O app tenta retomar a posição em filmes e séries e volta ao vivo na TV. Se a escolha falhar, as tentativas automáticas continuam. Alguns títulos têm apenas uma fonte.
- **Legendas**: escolha uma faixa ou desligue as legendas. As faixas em português aparecem primeiro. O app lê WebVTT e SRT em UTF-8 por HTTPS, incluindo WebVTT segmentado em HLS. As legendas começam desligadas e a seleção é reaplicada ao mudar de servidor se a próxima fonte anunciar o mesmo idioma. Faixas criptografadas, legendas em imagem e sinais de closed caption embutidos no vídeo não são suportados. A sincronia ao vivo depende dos tempos informados pela fonte.
- **Estatísticas de vídeo**: veja a resolução e a reserva disponível. Para diagnóstico, copie `ux0:data/streamflix/vita.log` antes de abrir o app novamente.

Alguns servidores retornam um aviso em vídeo no lugar do título. No SuperFlix, o player tenta outra fonte quando detecta um clipe de até 10 s ou de aproximadamente 30 s. Esse filtro por duração também pode descartar um vídeo legítimo muito curto. A disponibilidade do título completo depende dos servidores.

### Abas do VitaFlix Brasil

<img src="tests/screens/pt-filmes.png" width="48%" alt="Aba Filmes"> <img src="tests/screens/pt-series.png" width="48%" alt="Aba Séries com Animes e Doramas">

Capturas do teste offline no Vita3K. Enquanto as capas não chegam, cada cartão mostra o título.

## Compilação e testes

Execute `bash build.sh` com VitaSDK. Para testes Linux, execute `bash tests/build-host.sh`, `bash tests/hd-fixture.sh` e `bash tests/notice-fixture.sh` (requerem FFmpeg com libx264). Os relatórios originais abaixo se referem à versão 0.2.1.

---

## Original project notes

Stream films, series and live TV on PS Vita over Wi-Fi. Playback runs directly on the console.

<img src="tests/screens/en.png" width="48%" alt="English provider picker"> <img src="tests/screens/setting.png" width="48%" alt="English settings">

## Install

Open **VitaFlix-0.6.7-PTBR.vpk** in VitaShell. It updates **STRFLX001** in place.

## English providers

Press **Circle** on Home and use **L/R** to select English.

| Provider | Catalogue |
| --- | --- |
| StreamingCommunity (EN) | On-demand films and series |
| NASA+ | On-demand documentaries, short videos and series from the NASA+ homepage |
| US Movies & Series | Eight live channels selected from the IPTV-org US playlist |
| Pluto TV US | Live TV |
| IPTV-All World | International live TV |

StreamingCommunity (EN) goes directly to the English site. If the primary address fails to connect, the app tries the other built-in address once. Both addresses serve the same catalogue. The other providers carry their own programmes.

To choose a preferred address, open **START → URL StreamingCommunity EN**. Tap a preset or enter a full HTTPS site address. **Triangle** cycles presets, **SELECT** clears, **START** saves and **Circle** cancels. A custom address outside the built-in pair stays separate. The Italian provider has its own setting.

If a stream fails, include the provider, operation and the number shown in parentheses in your report. Diagnostics are stored in ux0:data/streamflix/vita.log until the next launch. Availability varies by title, region and network. Use streams you are authorised to access.

## Controls

**Square** stars a provider. **Triangle** in the picker shows favourites. **START** on Home opens playback settings. Use Auto for a maximum output of 960 × 544. Both Portuguese locales use Brazilian Portuguese. In the Brazilian channel lists, **SELECT + Left/Right** changes category. Local playlists use ux0:data/streamflix/iptv.m3u with an optional epg.xml alongside it.

## Build and verification

On Linux with VitaSDK, SDL2, zlib and pthread, set VITASDK and run

    bash build.sh

The installer is written to sfvita/VitaFlix-0.6.7-PTBR.vpk. The entry point is sfvita/src/main.cpp. The dl directory includes FFmpeg 7.1.1 source and the dependency packages. See ffbuild.sh for configuration, sfvita/assets/data/licenses for third-party notices and the [upstream test report](tests/README.md) for checks and limitations.

## Status and bug reports

VitaFlix is a work in progress built for personal use. Everything has been tested in Italy, mostly with the Italian interface and providers, so some things may not work in other languages, providers or countries.

If something doesn't work, [open a bug report](https://github.com/SancioPanza88/VitaFlix/issues/new/choose) and attach ux0:data/streamflix/vita.log. Copy the log with VitaShell before launching the app again, because it is replaced at every launch.

## Troubleshooting

**"DNS unavailable", "Provider unavailable" or nothing connects.** Some internet providers (common in the UK) block streaming sites at DNS level. Set a public DNS on the Vita:

1. Open **Settings → Network → Wi-Fi Settings** and select your network.
2. Choose **Advanced Settings** and set **DNS Settings** to **Manual**.
3. Enter **1.1.1.1** as primary DNS and **8.8.8.8** as secondary, then save and restart VitaFlix.

If it still fails, check whether other providers (for example Pluto TV) work, then open a bug report with the log.

**Playback stutters.** Try 480p or 360p and increase the startup buffer on slow Wi-Fi.

## Changelog

### 0.2.1 (14 December 2026)

Added
- NASA+: on-demand documentaries, short videos and series from the NASA+ homepage.
- US Movies & Series: eight live channels selected from the IPTV-org US playlist.
- URL StreamingCommunity EN setting, with presets or a custom HTTPS address.
- Brazilian Portuguese interface, Brazilian live TV providers, a local M3U playlist with optional EPG and channel categories (SELECT + Left/Right), adapted from VitaFlix-PTBR.
- Diagnostics log in ux0:data/streamflix/vita.log and error codes in messages.

Changed
- StreamingCommunity (EN) starts on the current site and falls back to a second address if the first one fails.
- System version 00.63, so the package installs over all previous builds and keeps favourites and settings.

Tested
- On a Linux desktop build: English home, search, a film and an episode on both StreamingCommunity addresses at 1280 × 720, including a simulated failure of the first address; NASA+ film, episode and search; all eight US channels; Italian film and episode regression; Pluto TV US.
- On Vita3K: boot with US English settings and 68 interface checks in five languages; a local 24-second H.264/AAC clip played with no dropped frames.
- Not yet tested on a physical console outside Italy or on a US network. See the [test report](tests/README.md).

### 0.1 (13 December 2026)

First public release (package VitaFlix-0.6.vpk).
- 13 providers in five language groups: films and series from StreamingCommunity, Filmpalast and FrenchStream, plus Pluto TV and IPTV live channels.
- Hardware H.264 playback of HTTPS HLS streams up to 1280 × 720.
- Interface in Italian, English, Spanish, French, German and Polish, with favourites, search and touch controls.
- Tested mainly with the Italian interface and providers.

Based on [VitaFlix](https://github.com/SancioPanza88/VitaFlix) and [Streamflix Reborn](https://git.gay/streamflix-reborn2/streamflix). Portuguese localisation and selected player changes adapted from [VitaFlix-PTBR](https://github.com/joaopedr00000/VitaFlix-PTBR) and [PR #1](https://github.com/SancioPanza88/VitaFlix/pull/1). Additional catalogues use [NASA+](https://plus.nasa.gov/) and [IPTV-org](https://github.com/iptv-org/iptv).
