# TULQ Audio · Tulcompressor 1.1.0

Fejlesztői kiadás. Önálló effekt, saját pluginkóddal. A Curvy projektjeit és presetjeit nem írja felül. A két termék állapotfájlja eltér.

## Telepítés

Zárd be a DAW-ot. Macen a Finderben a ⇧⌘G billentyűvel nyisd meg a célmappát. Másold be a teljes csomagot, majd indítsd újra a DAW-ot.

| DAW | Fájl | Célmappa |
|---|---|---|
| Logic Pro, Apple Silicon | Tulcompressor.component | ~/Library/Audio/Plug-Ins/Components/ |
| VST3, Apple Silicon | Tulcompressor.vst3 | ~/Library/Audio/Plug-Ins/VST3/ |
| VST3, Windows x64 | Windowsra fordított Tulcompressor.vst3 | C:\Program Files\Common Files\VST3\ |

Logicban az Audio FX → Audio Units → TULQ Audio → Tulcompressor menüpontot keresd. Ha nem jelenik meg, a Plug-in Managerben jelöld ki, majd futtasd a Reset & Rescan Selection műveletet. A Mac-csomagok helyi ad hoc aláírást kaptak. Nincs Apple-notarizáció, ezért másik gépen a macOS blokkolhatja a betöltést. A telepítés után az AU ellenőrző parancsa `auval -v aufx Tlc1 Tulq`.

## Újdonságok az 1.1.0-ban

- A DRIVE melletti MIX a szűrők utáni, időben igazított jelet keveri az öt szaturációs és az öt EQ-sáv együttes eredményével. 0% teljesen száraz, 100% teljesen feldolgozott. Az OUTPUT rész MIX potija a teljes kompresszált jellel dolgozik.
- A négy borostyánszínű bekapcsológomb a hozzá tartozó szekciót engedélyezi. A sötét gomb jelentése bypass. Az INPUT a PRE, HPF, LPF és POST fokozatokat együtt kapcsolja. Az OUTPUT az erősítést és a MATCH korrekciót együtt kapcsolja. A globális MIX és a LIMITER független marad.
- A vezérlők bypassban is szerkeszthetők. A DAW-ban a SatEqMix paraméter 0–100%, a BypassInput, BypassSatEq, BypassComp és BypassOutput kapcsolókon az 1 jelenti a bypass állapotot. Az 1.0.0 állapotfájlok betöltésekor a helyi MIX 100%, mind a négy szekció aktív.
- A plugin az 1.0.0 azonosítóit használja. Frissítéshez zárd be a DAW-ot, és az eredeti helyén cseréld a teljes plugincsomagot. Az előző verzióról érdemes a DAW által vizsgált mappán kívül biztonsági másolatot tartani.
- A Specification.md a kiinduló 1.0.0 követelményeket tartalmazza. A frissítés mérési eredményei a VALIDATION.md fájlban olvashatók.

## Használat

- Húzd a potmétereket függőlegesen. A Shift tízszer finomabb beállítást ad. A dupla kattintás visszaállítja a folytonos vezérlők alapértékét.
- A PRE a szűrők és a szaturáció elé kerül, a POST az EQ után hajtja a kompresszort. Mindkét erősítés aktív. A kapcsoló csak azt választja ki, hogy melyiket szerkeszted.
- A DRIVE kezdetben nulla. Próbáld 15%-on, majd SAT módban húzd le a LOW fadert, ha a basszust tisztábban akarod tartani. EQ módban az öt sáv ±12 dB között működik. Váltáskor mindkét beállítás megmarad.
- A THRESHOLD csökkentése indítja a kompressziót. A mutató a kompenzáció előtti csillapítást jelzi. A MIX az eredeti bemenetet keveri a kompresszált jellel.
- A MATCH gombot lejátszás közben nyomd meg. Öt másodpercig pulzál, utána a mért korrekciót tartja. Ha a jelenlegi korrekciót újramérés közben is meg akarod tartani, Shift+kattintással indíts új mérést a MATCH gombon. Egyszerű kattintásra a kompenzáció 400 ms alatt tér vissza 0 dB-re. Csend esetén a fény kialszik, és a következő megnyomás új mérést indít. A LIMITER az összehasonlítás után dolgozik, ezért a végső hangerő eltérhet a mért értéktől.
- A kezelőfelület külön presetkezelő helyett a DAW saját mentését használja.

## Fordítás

C++17, CMake 3.22 vagy újabb és JUCE 8.0.8. A parancsokat a Tulcompressor könyvtárból futtasd. A JUCE_PATH megadásával helyi JUCE-forrás használható. Enélkül a CMake a GitHubról tölti le a megadott verziót.

### Apple Silicon

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DJUCE_PATH="$HOME/Downloads/JUCE"
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
bash check-mac.sh build "$HOME/Downloads/JUCE"
```

A natív teszt közvetlenül példányosítja a két formátumot. Az AU-teszthez nem kell a rendszerbe telepíteni az effektet.

### Windows x64

Visual Studio 2022 Desktop development with C++ és Windows SDK szükséges.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
```

A kimenet a build/Tulcompressor_artefacts/Release mappában keletkezik. A VST3 mappában lévő teljes csomagot tartsd egyben. A két formátum ugyanazt a processzort fordítja. A JUCE és a mellékelt SDK-k saját licencfeltételei érvényesek.

## Felépítés

- Processor.h kezeli a 30 hostparamétert, a mono és sztereó elrendezést, az XML-állapotot és a késleltetés jelentését. A nézetválasztók csak a mentett felületállapot részei.
- Stages.h tartalmazza a szűrőket, a szaturációt, a kompresszort, a hangosságmérést és a limitert. Az Engine.h köti össze őket. A folyamatos paraméterek simítása 6 ms időállandójú, a szűrőegyütthatók nyolc mintánként követik a változást.
- A négyszeres túlmintavételezés szimmetrikus sinc szűrőt használ. A tiszta és a torzított jel különbségét négy egymást átfedő aluláteresztő bontja fel. A szomszédos kimenetek kivonása öt sávot ad. Ez a lineáris felbontás azonos eredményt ad a két út külön felbontásával és keverésével. Az egyes sávok fázisa eltérhet, azonos keverési aránynál a differenciák kiesnek.
- A kompresszor a két csatorna nagyobb csúcsát követi. A térd négyzetes átmenetű. A szintkompenzáció a −16 dB-es referencián számolt csillapítás 55%-át célozza, legfeljebb 9 dB-t. A karaktert enyhe nemlinearitás adja. Ez algoritmikus FET-modell.
- A MATCH K-súlyozást, 400 ms-os ablakot, 100 ms-os lépést, −70 LUFS abszolút és −10 LU relatív kaput használ. A korrekció határa ±12 dB. Mérési alap [ITU-R BS.1770-5](https://www.itu.int/rec/R-REC-BS.1770-5-202311-I/en).
- A limiter 12-szeres interpolációval mér, körülbelül 2 ms előretekintéssel, mozgó minimummal és programfüggő visszaengedéssel. A belső tartalék 0,1 dB. A teljes késleltetés 64 + floor(0,002 × mintavételi frekvencia) minta, kikapcsolt limiternél is.
- Face.h rajzolja a statikus előlapot. A Panel.h kezeli az időalapú mozgásokat, a megszakítható húzást és a műszereket. A célfrissítés 60 Hz. A feliratokhoz használt betűtípus a rendszertől függ. A logó és a kezelők az átadott kép alapján újrarajzolt elemek.
- A Tests.cpp opcionális argumentuma egy 48 kHz-es, mono, 16 bites PCM WAV. A PanelTests.cpp opcionális argumentuma egy új PNG fájl neve. A mérési eredményeket a VALIDATION.md tartalmazza.

## További mérések

A build könyvtárban készült PanelTests programnak két új PNG fájlnevet megadva az alapállapot és az aktív mérés képe is elmenthető. Az első fájlt a teszt újraírja. A külön csúcsértékvizsgálatot a következő parancsokkal lehet futtatni Apple Silicon gépen.

```sh
clang++ -O3 -std=c++17 PeakSweep.cpp -o build/PeakSweep
build/PeakSweep
```


A CTest Update tesztje a MATCH, a helyi keverés és a bypass működését méri. A további gyors kapcsolási teszt külön is futtatható.

```sh
clang++ -O3 -std=c++17 TransitionTests.cpp -o build/TransitionTests
build/TransitionTests
```

A PanelTests az 1.0.0-val mentett bináris állapotot tartalmazza. A harmadik opcionális argumentum egy 51 200 mintás, natív float32 referenciafájl a bal csatornáról, amelyet az 1.0.0-val állítottunk elő. A LegacyFixture.cpp fájlt az 1.0.0 forráskönyvtárába másolva és ott a PanelTests.cpp helyén fordítva létrehozható a két referenciafájl. A teszt ideiglenes mappában futtatandó, mivel a legacy.bin és az old.raw újraíródik.
