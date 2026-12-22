# XAHAX SILENCE 1.0

Eksperimentalni audio efekt: tri motora (Space, Spectral, Fragments), Evolution, Time designer, Random/Mutation,
Negative space i hibridno rutiranje. Jedan C++20 kod za macOS, Windows i Linux; formati VST3, AU (macOS) i Standalone.

![Interfejs](Documentation/interface.png)

## Gradnja

Potrebni su CMake 3.22+, Git i kompajler. JUCE 8.0.4 se preuzima sam.

| Sistem | Preduslov | Komande |
|---|---|---|
| macOS | Xcode | `cmake -B build -G Xcode "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"` pa `cmake --build build --config Release` |
| Windows | Visual Studio 2022 (Desktop C++) | `cmake -B build -A x64` pa `cmake --build build --config Release` |
| Linux | paketi ispod | `cmake -B build -DCMAKE_BUILD_TYPE=Release` pa `cmake --build build` |

Linux paketi: `libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev`

Gotov plugin je u `build/XahaxSilence_artefacts/Release`. Sa `-DXAHAX_COPY_AFTER_BUILD=ON` se odmah instalira.
Lokalni JUCE: `-DXAHAX_JUCE_PATH=/putanja/do/JUCE`.

**Bez instaliranja alata:** na GitHubu otvorite Actions > Build > Run workflow. Gradnja se pokreće samo ručno, za sva tri
sistema, a gotovi fajlovi se preuzimaju sa stranice tog pokretanja.

Folderi za VST3:
- macOS: `~/Library/Audio/Plug-Ins/VST3` (AU: `~/Library/Audio/Plug-Ins/Components`)
- Windows: `C:\Program Files\Common Files\VST3`
- Linux: `~/.vst3`

macOS verzija nije potpisana. Za distribuciju drugima potrebni su Apple Developer potpis i notarizacija.

## Upotreba

- **L / E / T** ispod dugmeta: zaključano za Random, pomjera ga Evolution, pomjera ga Time designer. Topla tačka na prstenu pokazuje stvarnu, moduliranu vrijednost.
- **Dvoklik** na dugme vraća početnu vrijednost; dvoklik na broj omogućava unos.
- **Roll** nasumično mijenja samo tu sekciju ("Randomize Selected"); **Lock** zaključava cijelu, uključujući padajuće menije.
- **Hold** kod Seed: isti seed daje isti rezultat. Bez njega svaki Random bira novi seed.
- **Negative space**: uključen korak je *pauza*. Amount mora biti iznad nule. Desni klik na korak uključuje akcenat.
- **On** isključen uklanja motor (i njegovu latenciju); **Bypass** propušta suv signal i zadržava latenciju.
- Freeze uključen u tišini čeka dok ne stigne zvuk.

## Testovi

`ctest --test-dir build -C Release` pokreće DspTests (DSP), PluginTests (plugin sloj) i HostTest (gotov VST3 u hostu).
Rezultati i ograničenja: `Documentation/TESTING.md`. Opis algoritama: `Documentation/DSP.md`.

## Licence

JUCE 8 je dostupan pod AGPLv3 ili komercijalnom JUCE licencom; zatvoren plugin zahtijeva komercijalnu.
Font "Silence Sans" je preimenovan i sužen podskup fonta Roboto (SIL OFL 1.1, `Resources/SilenceSans-OFL.txt`).
