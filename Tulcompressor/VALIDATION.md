# Tulcompressor 1.1.0 · Műszaki jelentés

2026. december 28. • TULQ Audio • [Forrás a fordításkor](https://github.com/agostonveszely/TULQ-Audio/commit/8c669ae7bf1cc41cc5b2a38460df78413f96e5c9)

## A MATCH hibája

Az 1.0.0 az új mérés kezdetén törölte a már érvényes csillapítást. Az általános, 6 ms időállandójú simítással a −12 dB-es korrekció 48 kHz-en 480 minta alatt −2,27 dB-re változott. Ez 10 ms alatt 9,73 dB erősödést jelentett. A mérés végi korrekció és a kikapcsolás is ezt a gyors átmenetet használta. Ettől független hiba volt, hogy az öt másodperc alatt képződő 47 átfedő ablakhoz csak 46 hely volt lefoglalva. Az utolsó írás túllépte a tömb határát. Ez a mérés végén történt, nem magyarázza önmagában a kattintás pillanatában észlelt hibát. Az első bekapcsoláskor jelzett pattanást az eredeti DAW-munkamenet nélkül nem sikerült külön reprodukálni.

Az 1.1.0-ban a MATCH kikapcsolt alapállapotból 0 dB-en indul. Shift+kattintásra az új mérés rögzíti az aktuálisan hallható korrekciót. Eredményt csak öt lejátszott másodperc után alkalmaz. A korrekció legfeljebb ±12 dB, beállása és kikapcsolása mintánként számolt, 400 ms-os simított átmenet. Az új mérés nem törli a limiter előretekintő pufferét. A mérő 47 ablakot tárol, és a megtelt puffert írás ellen védi. Mindkét ágban −60 LUFS feletti integrált szint és legalább öt közös, megfelelő energiájú 100 ms-os rész szükséges. Érvénytelen bemenet, csend vagy elégtelen adat esetén új korrekció nem lép életbe.

## Új vezérlők

A DRIVE melletti MIX a szűrők utáni, 32 mintával késleltetett jelet keveri lineárisan a teljes SAT/EQ kimenettel. A globális MIX helye változatlan. Az INPUT, SAT/EQ, COMPRESSOR és OUTPUT kapcsolója 20 ms alatt vált. A PRE és POST átmenete ugyanazt az időben igazított súlyt használja dB-ben. A szűrők, a kompresszor és a limiter belső állapotai folyamatosan frissülnek. Az eredeti 25 paraméter után öt új, 2-es verziójelű paraméter következik. A régi állapot helyi MIX értéke 100%, mind a négy fokozat aktív.

## Mérések

| Próba | Eredmény |
|---|---|
| Hangos sztereó jel, DRIVE 94%, THRESHOLD −36 dB, OUTPUT +15 dB | A MATCH aktiválását követő öt másodpercben a maximális eltérés a MATCH nélküli példányhoz képest 0, limiterrel és nélküle is. |
| Újramérés −12 dB korrekció mellett | −12 dB maradt. Csend, rövid impulzus, nagyon halk és nem véges bemenet esetén a mérés elutasítva. |
| 44,1 / 48 / 88,2 / 96 / 176,4 / 192 kHz | A MATCH átmenete 400 ms, a szekcióké 20 ms. A késleltetés rendre 152, 160, 240, 256, 416, 448 minta. |
| Helyi MIX 0 / 25 / 50 / 75 / 100% | A száraz végpont megegyezett a SAT/EQ bypass jelével. A köztes arányok számított és mért eltérése legfeljebb 5,97 × 10⁻⁸. |
| Mind a 16 kapcsolóállás | A négy szekció kombinációinak összehasonlítása sikerült. OUTPUT bypass mellett −1 dBTP-es plafonnál −1,100 dBTP volt a mért csúcs. |
| Gyors automatizálás | Mono és sztereó, négy mintavételi frekvencia. Ugyanazon eseményeknél 31 és 1024 mintás maximális blokkmérettel azonos kimenet. A négy külön kapcsoló állandó tesztjelén a legnagyobb egymást követő mintakülönbség 0,000480 alatt maradt. |
| Állapot és kezelőfelület | Tényleges 1.0.0 állapot visszatöltése után 51 200 bal oldali mintán nulla eltérés. Az új paraméterek mentése és visszatöltése, a négy kapcsoló, a motoros váltások és a megszakított húzás tesztje sikerült. |
| Apple Silicon AUv2 és VST3 | Mindkét natív Release csomag betöltődött. Sztereó impulzus 48 kHz-en a 160. mintán. Formátumok közötti hiba 10⁻⁶ alatt. Az UpdateTests AddressSanitizer és UndefinedBehaviorSanitizer futása hibamentes. |
| Windows x64 VST3 | A [Windows-fordítás](https://github.com/agostonveszely/TULQ-Audio/actions/runs/52187755594), a CTest és a [VST3 csomag](https://github.com/agostonveszely/TULQ-Audio/actions/runs/52187755594/artifacts/18005649541) feltöltése sikerült. Windows DAW-ban külön nem vizsgáltuk. |

A nyers mérési sorok a measurements.txt fájlban találhatók. A mérések programozott próbák. A konkrét Logic-munkamenet, a több DAW-ban végzett zenei meghallgatás és a telepítés utáni auval vizsgálat nem része az ellenőrzésnek. A Mac-csomagok ad hoc aláírást kaptak, Apple-notarizáció nélkül.
