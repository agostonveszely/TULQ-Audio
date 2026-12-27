# Tulcompressor · Mérési jegyzőkönyv

A mérések 2026. december 27-én készültek. A nyers adatok a measurements.txt fájlban találhatók. A tesztelt fejlesztői kiadás nem kapott DAW- vagy szabványtanúsítást.

## Fordítás és betöltés

| Cél | Eredmény |
|---|---|
| macOS 15.6, arm64, AUv2 | Release elkészült. Ad hoc aláírás ellenőrizve. Közvetlenül meghívott AUv2 interfészen sztereó impulzus feldolgozva. |
| macOS 15.6, arm64, VST3 | Release elkészült. Ad hoc aláírás ellenőrizve. A VST3 factory, az IComponent és az IAudioProcessor betöltődött. |
| Windows x64, VST3 | A [GitHub Actions futás](https://github.com/agostonveszely/TULQ-Audio/actions/runs/52175624540) Release fordítása, DSP- és paneltesztje sikerült. [Windows x64 ZIP](https://github.com/agostonveszely/TULQ-Audio/actions/runs/52175624540/artifacts/18000879938). Külön Windows DAW-teszt nem történt. |

A MacCheck ugyanazt a 0,25 amplitúdójú impulzust küldte mindkét csatornára 48 kHz-en, 512 mintás blokkal. A jel a 160. mintán jelent meg. A két plugin közötti eltérés a teljes blokkon 10⁻⁶ alatt maradt. Ez az ellenőrzés kihagyta az operációs rendszer pluginregisztrációját. A gyári komponenskeresést, az auval vizsgálatot, a DAW-ok automatizálási módjait és az offline exportot külön hostban még ellenőrizni kell.

## DSP

| Mérés | Eredmény |
|---|---|
| Alaphelyzeti átvitel | Hat mintavételi frekvencián a késleltetés levonása után a maximális abszolút hiba 1,30 × 10⁻¹³ alatt maradt. |
| HPF, LPF | 1 kHz-es határfrekvencián mindkét szűrő −3,0103 dB. |
| EQ | +6 dB beállítással a két polcszűrő fordulópontján +3 dB, a haranggörbe közepén +6 dB. A teszt a közös szűrőtervező függvényt vizsgálja. |
| DRIVE | 997 Hz, 0,25 csúcsamplitúdó. A második és harmadik felharmonikus együttes aránya 10, 50 és 100% állásban 1,14%, 22,30% és 33,00%. Ez nem teljes THD+N mérés. |
| SAT | A külön megmért öt sáv maradékjelét összegezve 5,96 × 10⁻⁸ maximális eltérés a teljes szaturációhoz képest. Mindegyik sáv külön megváltoztatta a kimenetet. |
| MIX | 0%-on a késleltetett eredeti jel visszaállt, miközben mindkét bemeneti erősítés +12 dB volt. |
| Kompresszor | 12 dB túllépésnél a statikus csillapítás a növekvő ratio sorrendjében 6, 9, 10,5, 11 és 11,4 dB. A 9 dB-es célértékre 10 ms alatt 5,689 dB-ig jutott, majd 100 ms alatt 2,093 dB-re állt vissza. |
| MATCH | Öt másodperc 997 Hz-es mono szinusz 0,25 amplitúdóval −15,0517 LUFS. A +6 dB-es OUTPUT pontosan −6 dB korrekciót adott. Az öt másodperc csendet elutasította. |
| Limiter | −1 dBTP plafonnal 997 Hz, 11 kHz, 18 kHz, zaj és impulzus esetén a legmagasabb érték −1,072 dBTP volt. A további 80 megszakított szinuszpróba legmagasabb értéke −1,086 dBTP. Az ellenőrzés 16-szoros sinc interpolációval történt. |
| Külső hangminta | A macOS Glass rendszerhang 48 kHz-es mono PCM változatán 50% DRIVE, −20 dB THRESHOLD, +12 dB OUTPUT és aktív limiter mellett −2,412 dBTP. A tesztcsomag nem tartalmazza a hangfelvételt. |
| Stabilitás | A változó blokkok és az egybefüggő render azonos eredményt adtak. 700 véletlen paraméterváltás és nem véges bemeneti minták mellett is véges volt a kimenet. A DSP külön AddressSanitizer és UndefinedBehaviorSanitizer futása hibajelzés nélkül zárult. |

## Késleltetés és futásidő

Egy másodpercnyi kétcsatornás jel egyetlen Release futása aktív szűrőkkel, szaturációval, kompresszorral és limiterrel. Az eltelt időt az aktuális gépterhelés is befolyásolja. Az adatok nem garantálják egy kis pufferű DAW-projekt határidőinek teljesítését.

| Hz | Késleltetés mintában | Eltelt ms |
|---:|---:|---:|
| 44 100 | 152 | 39,92 |
| 48 000 | 160 | 31,77 |
| 88 200 | 240 | 57,43 |
| 96 000 | 256 | 103,22 |
| 176 400 | 416 | 191,84 |
| 192 000 | 448 | 150,34 |

## Felület és állapot

- Két példány 500 darab 256 mintás blokkját hasonlítottuk össze azonos hangparaméterekkel. Az egyik példányon hét blokkonként PRE/POST, kilenc blokkonként SAT/EQ kattintást szimuláltunk. A kimeneti eltérés nulla volt.
- A motor célba ért 30, 60 és 120 Hz-es szimulált időlépésekkel. Az irányváltás folytonos maradt. A megszakítás közbeni Shift-húzás a kiválasztott bankot módosította. A dupla kattintás, a limiter, az IN és a ratio gombja is átment a teszten.
- A mentett állapot új példányban visszaállította a paramétereket, a nézeteket és a −4,5 dB-es MATCH értéket. 950 tesztblokk alatt működött a MATCH aktiválása, a GR mutató és a szintkijelző. A képernyőkép a tényleges szerkesztőt mutatja.
- Nem történt teljes körű, több DAW-ra kiterjedő zenei meghallgatás, szabványos EBU tesztkészlettel való hitelesítés, valamint fizikai kijelzőn képkockaidő- és színmérés. A stúdióhasználat előtti következő lépés a saját DAW-ban végzett ellenőrzés.

