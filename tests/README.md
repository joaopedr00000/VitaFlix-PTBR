# VitaFlix 0.2.1 verification

## English playback

A viewer reported "Provider unavailable" on every US film and show. The English film and series provider is StreamingCommunity (EN). Pluto TV US offers live channels. The report contained no HTTP or curl number, and the original network was unavailable for testing.

On the test connection, 0.2 successfully played an English film and episode. Requests to streamingunity.fun returned a 301 redirect to streamingunity.day. Builds before 0.2.1 depended on the first domain for every English request. The failure on the viewer's network remains unconfirmed.

Version 0.2.1 starts directly on the current site. It can switch between two HTTPS origins while retaining the English path, search query, title, season, episode ID and language. The default configuration remembers a working backup for the session. A saved preset is tried first. A custom URL outside this pair stays on its own host. The request loop stops on cancellation, certificate verification failures and explicit HTTP 401, 403, 429 or 451 responses.

## Network checks on Linux

The [native desktop runs](live/) cover the following cases.

- English homepage and search, plus a film and an episode on each of the two domains at 1280 × 720.
- A simulated connection failure on the first site during film selection, and a separate failure starting at the series catalogue. The second site was contacted online in both runs. Both produced H.264 frames and decoded PCM audio at the beginning, after a midpoint seek and near EOF.
- Italian film and episode regression checks, and Pluto TV US live playback.

The [additional providers](final/) were tested with the same C++ code. NASA+ returned 59 individual videos and 25 series in the sampled homepage. The Europa Concept and an episode of Moonbound decoded at 1280 × 720, passed both seeks and reached EOF. Availability and display order may change.

All eight channels listed in US Movies & Series each passed an eight-second sample with video and PCM audio. Four other candidates were [excluded](excluded/) after timeouts, an unavailable playlist or a media-open failure. The US list uses the source channel identifiers and refreshes the stream address on selection. Its schedule is live. It does not duplicate the on-demand catalogue.

The tests cover selected segments. They do not establish uninterrupted playback of full programmes or reproducibility on a US network.

## Vita3K

The shipping VPK booted with US English settings and stored provider IDs 1, 20 and 21. The three boot logs show the cached lists and a curl -6 DNS error during the network refresh. Both English addresses were attempted. The previous release had the same emulator DNS limitation. No physical console was available.

- The UI_TEST build passed 68 assertions across US English, British English, Italian, Brazilian Portuguese and Spanish. See ui-*.txt and [screens](screens/).
- In the [local playback test](fixture-en.log), the first site returned a simulated DNS failure. The second supplied a synthetic English episode page for a generated 24-second H.264/AAC clip. The emulator displayed all 600 frames, with zero dropped frames, audio errors or rebuffers. No outside network was used in this test.

## Reproduction

Run the following from the extracted project root. The host checks need Linux x86-64, GCC, make and libcurl development files. The first command builds the desktop harness and runs the offline assertions. The last two use the network.

    bash tests/build-host.sh
    bash tests/online.sh
    bash tests/simulate.sh

Run logs go to run-logs/. The feeds command takes provider ID, tab, item index, target resolution, optional address, initial sample duration in seconds and optional search query. For example, to test an English episode use

    ./.tests-host/feeds 1 2 1 720 "" 12

For the isolated Vita3K benchmark, build the release first, generate the clips with bash tests/fixture.sh and prepare a separate test tree with python3 tests/fixture-en.py. Build it with VITADEPS="$PWD/libs" bash emulator-test/build.sh. Place the contents of clips/avc/ in ux0:data/streamflix/ in a disposable emulator profile. Only the test build uses the generated response fixtures. Test builds share the title ID and can change preferences.

Verify the installer from the extracted project root with

    sha256sum -c tests/installer.sha256
