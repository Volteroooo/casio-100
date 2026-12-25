# Pocket Keys

Wtyczka **VST3** (Windows, macOS; na macOS także AU) grająca na próbkach nagranych z Twojej klawiatury.
Polifonia 16 głosów, **menu wyboru brzmienia** (wiele brzmień w jednej wtyczce), regulacja: Gain, Attack, Release, Filtr dolnoprzepustowy, Rezonans, klawiatura na ekranie.

W folderze `Samples/Demo` leży na start 16 próbek **demo** (syntetyczne brzmienie), żeby od razu sprawdzić,
czy cały proces budowania działa. Później dodajesz swoje brzmienia jako osobne foldery (patrz rozdział 3).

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

## 3. Własne brzmienia z Casio

Wtyczka ma **menu wyboru brzmienia** (pole na górze okna, strzałki `<` `>` i przycisk **Add sounds**).
Każde brzmienie z keyboardu to osobny **folder** z próbkami.

### Struktura folderu `Samples/`
```
Samples/
  Organy/        <- nazwa folderu = nazwa w menu
    KEYS_036.flac
    KEYS_037.flac
    ...
  Pianino/
    KEYS_036.flac
    ...
  Smyczki/
    ...
```
- Nazwy folderów: bez znaków `\ / : * ? " < > | [ ] ;`. Polskie litery i spacje działają, ale bezpieczniej bez polskich liter.
- Kolejność w menu to kolejność alfabetyczna. Chcesz własną? Dopisz numery: `01 Pianino`, `02 Organy`.
- Pliki luzem w `Samples/` (bez folderu) trafiają do brzmienia „Default”.
- Brzmienie `Demo` (folder `Samples/Demo`) znika z menu, gdy dodasz własne.

### Nagrywanie (jedno brzmienie)
- Podłącz wyjście liniowe (lub słuchawkowe z mocno obniżoną głośnością) do wejścia **liniowego** interfejsu audio. Pilnuj, żeby nie przesterować wejścia.
- Nagrywaj w DAW: 24 bity, 44,1 lub 48 kHz.
- Wybierz **jedno** brzmienie na klawiaturze, wyłącz wbudowane efekty (pogłos, chorus), jeśli się da.
- Zagraj **kolejno wszystkie klawisze od najniższego do najwyższego**, po jednym. Każdy trzymaj tak samo długo
  (3 s), puść i poczekaj aż dźwięk **całkiem** wybrzmi (min. 0,5 s ciszy). Dopiero potem następny.
- Zapisz jako jeden plik WAV. Powtórz dla każdego brzmienia (osobny plik na każde).

### Cięcie na próbki (skrypt)
Potrzebujesz Pythona (python.org, przy instalacji zaznacz „Add python.exe to PATH”). W terminalu, w folderze projektu:
```
pip install numpy soundfile
python tools/slice_chromatic.py organy.wav --patch "Organy" --start C2 --expect 49 --max-length 3 --mono
```
- `--patch` to nazwa brzmienia: pliki trafią do `Samples/Organy/` (a ta nazwa pojawi się w menu).
- Najpierw uruchom bez `--start`: skrypt podpowie, jaka to nuta (np. `C2`), i niczego nie zapisze. Potem dopisz ją jako `--start C2`.
  Konwencja: **C4 = 60 = środkowe C** (można też podać numer MIDI). Jeśli podasz inną nutę niż wykryta, skrypt ostrzeże o pomyłce oktawy.
- `--expect` to liczba klawiszy, które zagrałeś. Skrypt ostrzeże, jeśli znajdzie inną liczbę.
- `--max-length 3` skraca próbki do 3 s, `--mono` zmniejsza pliki o połowę, `--even` wyrównuje głośność nut.
- Domyślny format to **FLAC** (ok. 2x mniejszy niż WAV). Możesz dopisać `--format wav`.
- Z `--dry-run` zobaczysz wynik bez zapisywania.

Alternatywa bez skryptu: potnij nagranie ręcznie w DAW i nazwij pliki numerem nuty MIDI lub nazwą nuty (patrz niżej).

### Nazwy plików (to ważne)
Wtyczka rozpoznaje nutę z końcówki nazwy pliku:

| Nazwa pliku | Nuta |
|---|---|
| `060.wav`, `KEYS_060.flac` | MIDI 60 (środkowe C) |
| `C4.wav`, `Piano_C4.wav` | 60 |
| `Piano_F#3.wav`, `Piano_Bb2.wav` | 54, 46 |

Numer lub nazwa nuty musi być **ostatnim** elementem nazwy. Pliki, których wtyczka nie rozpozna, są pomijane.
Nie musisz mieć próbki na każdej nucie: brakujące nuty wtyczka wypełnia, przesuwając wysokość sąsiedniej próbki.
Ale pamiętaj: w jednym folderze jest **jedno** brzmienie (nie mieszaj pianina i smyczków w jednym folderze).

### Ile to zajmuje miejsca (ważne przy wielu brzmieniach)
Próbki są wkompilowane w wtyczkę. Pomiar dla jednego brzmienia, 49 klawiszy, mono, 16 bitów, 44,1 kHz:

| Wariant | WAV | FLAC (typowo) |
|---|---|---|
| 3 s na klawisz, każdy klawisz | 13 MB | 6-8 MB |
| 2 s na klawisz, każdy klawisz | 8,6 MB | 4-6 MB |
| 3 s, co drugi klawisz | 6,6 MB | 3-4 MB |
| 3 s, co trzeci klawisz | 4,5 MB | 2-3 MB |

Przykład: 15 brzmień po 3 s na każdy klawisz to ok. 90-120 MB, a przy próbkach co drugi klawisz ok. 45-60 MB.
Wszystkie 100+ brzmień na raz nie jest rozsądne (kilkaset MB). Dlatego wtyczka ma dwa sposoby dodawania brzmień:

**A) Wkompilowane (Twój wybór kilkunastu).** Dodajesz folder do `Samples/` na GitHubie i wtyczka buduje się od nowa. Plik wtyczki
rośnie o rozmiar próbek. W pamięci RAM siedzi tylko **aktualnie wybrane** brzmienie (ok. 30 MB), reszta czeka w pliku.

**B) Z folderu użytkownika (bez przebudowy i bez limitu).** Kliknij w oknie wtyczki **Add sounds**. Otworzy się folder
(Windows: `%APPDATA%\Student Audio\Pocket Keys\Sounds`, macOS: `~/Library/Application Support/Student Audio/Pocket Keys/Sounds`).
Wrzuć tam podfolder z próbkami (taka sama struktura jak wyżej: nazwa folderu = nazwa brzmienia). Po 2-3 sekundach brzmienie pojawi się
w menu w sekcji **Your sounds**, bez zamykania wtyczki. Tak możesz dodać dowolnie dużo brzmień, ale muszą one leżeć na komputerze, na którym
używasz wtyczki (przy przekazaniu wtyczki komuś innemu nie pojawią się u niego).

Wtyczka **czyta pliki tylko z tego jednego folderu** (nic nie zapisuje, nie łączy się z internetem). Przycisk **Add sounds** tworzy ten folder
i otwiera go w Eksploratorze.

### Podmiana próbek na GitHubie
1. Wrzuć swoje foldery do `Samples/` (na GitHubie: *Add file → Upload files*, przeciągnij foldery).
2. Folder `Demo` możesz zostawić: jest pomijany, gdy są inne brzmienia.
3. Poczekaj na nowy przebieg w Actions i pobierz wtyczkę.

## 4. Rozwiązywanie problemów

| Problem | Rozwiązanie |
|---|---|
| DAW nie widzi wtyczki | Sprawdź folder instalacji i zrób ponowne skanowanie. W Reaperze wybierz *Clear cache / re-scan*. |
| Wtyczka bez dźwięku | Sprawdź napis w prawym górnym rogu okna: ma być „N samples loaded”. Jeśli jest „No samples loaded”, nazwy plików są złe. |
| Dźwięk przesterowany | Obniż pokrętło Gain. Przy akordach głosy się sumują. |
| Nuty brzmią o oktawę za nisko/wysoko | Inna konwencja numeracji oktaw. Użyj numerów MIDI w nazwach plików. |
| Skrypt znajduje za dużo/za mało nut | Zmień `--threshold` (np. `-40` lub `-60`) albo `--min-gap`. |
| Czerwony przebieg w Actions, w kroku Checkout błąd `couldn't find remote ref` z 64-znakowym hashem | Repozytorium używa SHA-256. W pliku `.github/workflows/build.yml` krok `actions/checkout` musi mieć `env: GIT_DEFAULT_HASH: sha256` (w tej wersji projektu już jest). |
| Czerwony przebieg w Actions (inny błąd) | Skopiuj końcówkę błędu i wklej do Claude. |
| macOS: „job was not acquired by Runner” | Chwilowy problem GitHuba z dostępnością maszyn macOS. Spróbuj ponownie później, wersja Windows nie jest tym dotknięta. |

## 5. Pomysły na rozbudowę (kolejne wersje)

- zapętlanie próbek (organy, smyczki grające dowolnie długo),
- brzmienia widoczne jako presety w menu DAW (zmiana brzmienia komunikatem MIDI Program Change),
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
Samples/<Brzmienie>/      Twoje brzmienia (każdy folder = jedno brzmienie w menu)
tests/                    test silnika (opcjonalny, dla programistów)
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
