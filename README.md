# Pocket Keys

Wtyczka **VST3** (Windows, macOS; na macOS także AU) grająca na próbkach nagranych z Twojej klawiatury.
Polifonia 16 głosów, regulacja: Gain, Attack, Release, Filtr dolnoprzepustowy, Rezonans, klawiatura na ekranie.

W folderze `Samples/` leży na start 16 próbek **demo** (syntetyczne brzmienie), żeby od razu sprawdzić,
czy cały proces budowania działa. Później podmieniasz je swoimi nagraniami.

---

## 1. Zbuduj wtyczkę bez instalowania żadnych programów (GitHub)

Nie musisz instalować Visual Studio, Xcode ani JUCE. Budowaniem zajmie się GitHub (za darmo).

1. Załóż konto na **github.com** (jeśli nie masz).
2. Kliknij **New repository**, nazwij np. `pocket-keys`, ustaw **Public**, kliknij *Create repository*.
3. Na stronie nowego repozytorium wybierz **uploading an existing file** i **przeciągnij całą zawartość
   rozpakowanego folderu `PocketKeys`** (razem z folderami `Source`, `Samples`, `tools`, `ci` oraz ukrytym `.github`).
   Kliknij **Commit changes**.
   - GitHub przyjmuje do 100 plików na jedno wgranie. Jeśli masz więcej próbek, wgraj je osobno w kilku partiach.
4. Wejdź w zakładkę **Actions**. Powinien ruszyć przebieg **Build plugin** (żółte kółko). Trwa ok. 10–20 minut.
   - Jeśli zakładka Actions nic nie pokazuje: folder `.github` nie wgrał się. Kliknij **Add file → Create new file**,
     w polu nazwy wpisz `.github/workflows/build.yml` i wklej zawartość pliku `ci/build.yml`.
5. Gdy będzie zielony znaczek, kliknij ostatni przebieg i na dole w sekcji **Artifacts** pobierz:
   - `PocketKeys-Windows`
   - `PocketKeys-macOS`
6. Jeśli przebieg jest czerwony: kliknij go, skopiuj ostatnie ok. 30 linijek błędu i wklej do Claude. Poprawimy kod.

## 2. Instalacja w DAW

**Windows**
1. Rozpakuj pobrany artefakt. Skopiuj folder `Pocket Keys.vst3` (z podfolderu `VST3`) do:
   `C:\Program Files\Common Files\VST3\`
2. W DAW uruchom ponowne skanowanie wtyczek (Reaper: *Preferences → Plug-ins → VST → Re-scan*).
3. Wtyczka pojawi się jako instrument: **Pocket Keys** (producent: Student Audio).
4. Wersja `Standalone` (plik `Pocket Keys.exe`) działa bez DAW. Windows może zapytać o zaufanie (SmartScreen): *Więcej informacji → Uruchom mimo to*.

**macOS**
1. Rozpakuj `PocketKeys-macOS.zip`. Skopiuj `Pocket Keys.vst3` do `~/Library/Audio/Plug-Ins/VST3/`
   (a `Pocket Keys.component` do `~/Library/Audio/Plug-Ins/Components/`).
2. Wtyczka nie jest podpisana, więc macOS ją zablokuje. Odblokuj w Terminalu:
   ```
   xattr -dr com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/VST3/Pocket Keys.vst3"
   xattr -dr com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/Components/Pocket Keys.component"
   ```
3. Przeskanuj wtyczki w DAW.

## 3. Własne próbki z Casio

### Nagrywanie
- Podłącz wyjście liniowe (lub słuchawkowe z mocno obniżoną głośnością) do interfejsu audio. Pilnuj, żeby nie przesterować wejścia.
- Nagrywaj w Reaperze (lub innym DAW): 24 bity, 48 kHz.
- Wybierz **jedno** brzmienie na klawiaturze, wyłącz wbudowane efekty (pogłos, chorus), jeśli się da.
- Zagraj **kolejno wszystkie klawisze od najniższego do najwyższego**, po jednym. Każdy trzymaj tak samo długo
  (3–4 s), puść i poczekaj aż dźwięk **całkiem** wybrzmi (min. 0,5 s ciszy). Dopiero potem następny.
- Zapisz jako jeden plik WAV.

### Cięcie na próbki (skrypt)
Potrzebujesz Pythona (python.org). W terminalu, w folderze projektu:
```
pip install numpy soundfile
python tools/slice_chromatic.py moje_nagranie.wav --start C2 --expect 61 --mono
```
- `--start` to nuta pierwszego zagranego klawisza (np. `C2`; konwencja **C4 = 60 = środkowe C**; można też podać numer MIDI).
- `--expect` to liczba klawiszy, które zagrałeś. Skrypt ostrzeże, jeśli znajdzie inną liczbę.
- `--mono` zmniejsza pliki o połowę (wtyczka zajmie mniej miejsca). Dodatkowo `--even` wyrównuje głośność nut.
- Najpierw możesz dopisać `--dry-run`, żeby zobaczyć wynik bez zapisywania.
- Pliki trafiają do `Samples/` jako `KEYS_036.wav`, `KEYS_037.wav`, ...

Alternatywa bez skryptu: potnij nagranie ręcznie w DAW i nazwij pliki numerem nuty MIDI lub nazwą nuty.

### Nazwy plików (to ważne)
Wtyczka rozpoznaje nutę z końcówki nazwy pliku:

| Nazwa pliku | Nuta |
|---|---|
| `060.wav`, `KEYS_060.wav` | MIDI 60 (środkowe C) |
| `C4.wav`, `Piano_C4.wav` | 60 |
| `Piano_F#3.wav`, `Piano_Bb2.wav` | 54, 46 |

Numer lub nazwa nuty musi być **ostatnim** elementem nazwy. Pliki, których wtyczka nie rozpozna, są pomijane.
Nie musisz mieć próbki na każdej nucie: brakujące nuty wtyczka wypełnia, przesuwając wysokość sąsiedniej próbki.

### Podmiana próbek
1. **Usuń z folderu `Samples/` wszystkie pliki `DEMO_*.wav`.**
2. Wrzuć swoje pliki.
3. Wgraj zmiany na GitHub (w repozytorium: *Add file → Upload files*, a stare pliki DEMO usuń przez kliknięcie pliku → ikona kosza).
4. Poczekaj na nowy przebieg w Actions i pobierz wtyczkę.

Rozmiar: próbki są wkompilowane w wtyczkę. Celuj w **maks. ok. 80 MB** w sumie (mono, 16 bitów, 61 próbek po 4 s to ok. 21 MB).

## 4. Rozwiązywanie problemów

| Problem | Rozwiązanie |
|---|---|
| DAW nie widzi wtyczki | Sprawdź folder instalacji i zrób ponowne skanowanie. W Reaperze wybierz *Clear cache / re-scan*. |
| Wtyczka bez dźwięku | Sprawdź napis w prawym górnym rogu okna: ma być „N samples loaded”. Jeśli jest „No samples loaded”, nazwy plików są złe. |
| Dźwięk przesterowany | Obniż pokrętło Gain. Przy akordach głosy się sumują. |
| Nuty brzmią o oktawę za nisko/wysoko | Inna konwencja numeracji oktaw. Użyj numerów MIDI w nazwach plików. |
| Skrypt znajduje za dużo/za mało nut | Zmień `--threshold` (np. `-40` lub `-60`) albo `--min-gap`. |
| Czerwony przebieg w Actions | Skopiuj końcówkę błędu i wklej do Claude. |

## 5. Pomysły na rozbudowę (kolejne wersje)

- zapętlanie próbek (organy, smyczki grające dowolnie długo),
- warstwy velocity (jeśli klawiatura reaguje na siłę nacisku),
- własny wygląd (grafika, kolory),
- pitch bend, vibrato, wbudowany pogłos i chorus,
- instalator (Inno Setup) i podpisywanie na macOS.

## 6. Licencje i prawa (sprawdź, zanim opublikujesz)

- **JUCE** (framework): używany na licencji JUCE 8. Do projektów z przychodem do 20 tys. USD rocznie jest darmowa
  warstwa *Starter*. Szczegóły i aktualne warunki: juce.com. Alternatywnie JUCE można użyć na licencji AGPLv3, jeśli wtyczka będzie open source.
- **Próbki z Casio**: wbudowane brzmienia należą do producenta. Do portfolio i darmowego, niekomercyjnego pokazywania ryzyko jest
  niewielkie, ale sprzedaży biblioteki lepiej nie planować bez sprawdzenia warunków. Nie jestem prawnikiem.
- Nie wrzucaj na GitHub nagrań cudzej muzyki ani próbek z cudzych bibliotek.

## 7. Struktura projektu

```
CMakeLists.txt            konfiguracja budowania
Source/PluginProcessor.*  silnik: wczytanie próbek, mapowanie, głosy, filtr, gain
Source/PluginEditor.*     okno wtyczki (pokrętła, klawiatura)
Source/NoteParser.h       rozpoznawanie nuty z nazwy pliku
Samples/                  Twoje próbki (domyślnie: DEMO)
tools/slice_chromatic.py  cięcie nagrania na próbki
.github/workflows/        automatyczne budowanie na GitHubie
```

### Budowanie lokalnie (dla zaawansowanych)
Potrzebne: CMake 3.22+, kompilator (Visual Studio 2022 lub Xcode).
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Wynik: `build/PocketKeys_artefacts/Release/VST3/Pocket Keys.vst3`.
