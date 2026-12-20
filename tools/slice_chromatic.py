#!/usr/bin/env python3
"""
slice_chromatic.py - tnie jedno długie nagranie klawiatury na osobne próbki.

JAK NAGRYWAĆ:
  Zagraj kolejne klawisze od NAJNIŻSZEGO do NAJWYŻSZEGO, po jednym, bez pomijania.
  Każdą nutę przytrzymaj tak samo długo (np. 3-4 sekundy), potem puść i poczekaj,
  aż dźwięk całkiem wybrzmi (min. pół sekundy ciszy), dopiero wtedy następna nuta.
  Nagraj to jako jeden plik WAV.

JAK UŻYWAĆ (w terminalu / wierszu poleceń):
  pip install numpy soundfile
  python slice_chromatic.py moje_nagranie.wav --start C2 --out ../Samples

  --start    nuta pierwszego zagranego klawisza (np. C2, F#1, albo numer MIDI, np. 36)
             Konwencja: C4 = 60 = środkowe C.
  --out      folder docelowy (domyślnie ../Samples obok skryptu)
  --expect   ile klawiszy zagrałeś (skrypt ostrzeże, jeśli znajdzie inną liczbę)
  --dry-run  tylko pokaż, co znalazł, niczego nie zapisuj

Jeśli skrypt znajduje za dużo/za mało nut, pobaw się: --threshold i --min-gap.
"""

import argparse
import os
import sys

import numpy as np
import soundfile as sf

NOTE_OFFSETS = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def parse_note(text: str) -> int:
    """'C2' / 'F#3' / 'Bb1' / '36' -> numer MIDI (C4 = 60)."""
    text = text.strip()
    if text.lstrip("-").isdigit():
        n = int(text)
    else:
        letter = text[0].upper()
        if letter not in NOTE_OFFSETS:
            raise ValueError(f"Nie rozumiem nuty: {text!r}")
        semitone = NOTE_OFFSETS[letter]
        rest = text[1:]
        if rest.startswith("#"):
            semitone += 1
            rest = rest[1:]
        elif rest.startswith("b"):
            semitone -= 1
            rest = rest[1:]
        n = 12 * (int(rest) + 1) + semitone
    if not 0 <= n <= 127:
        raise ValueError(f"Nuta poza zakresem MIDI 0-127: {text!r} -> {n}")
    return n


def note_name(n: int) -> str:
    names = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
    return f"{names[n % 12]}{n // 12 - 1}"


def db(x: float) -> float:
    return 20.0 * np.log10(max(float(x), 1e-9))


def find_segments(mono: np.ndarray, sr: int, threshold_db: float, min_gap: float, min_len: float):
    hop = int(sr * 0.010)
    win = int(sr * 0.020)
    n_frames = max(1, (len(mono) - win) // hop + 1)
    env = np.empty(n_frames)
    for i in range(n_frames):
        chunk = mono[i * hop: i * hop + win]
        env[i] = np.sqrt(np.mean(chunk * chunk)) if len(chunk) else 0.0
    env_db = 20.0 * np.log10(np.maximum(env, 1e-9))

    noise_floor = float(np.percentile(env_db, 5))
    active = env_db > threshold_db

    # zbierz ciągłe odcinki aktywności
    segments = []
    start = None
    for i, a in enumerate(active):
        if a and start is None:
            start = i
        elif not a and start is not None:
            segments.append([start, i])
            start = None
    if start is not None:
        segments.append([start, len(active)])

    # połącz odcinki rozdzielone krótką przerwą
    gap_frames = int(min_gap / 0.010)
    merged = []
    for seg in segments:
        if merged and seg[0] - merged[-1][1] < gap_frames:
            merged[-1][1] = seg[1]
        else:
            merged.append(seg)

    # odrzuć zbyt krótkie (stuknięcia, trzaski)
    min_frames = int(min_len / 0.010)
    merged = [s for s in merged if s[1] - s[0] >= min_frames]

    return [(s[0] * hop, min(len(mono), s[1] * hop + win)) for s in merged], noise_floor


def main():
    ap = argparse.ArgumentParser(description="Tnie nagranie chromatyczne na próbki.")
    ap.add_argument("input", help="plik WAV/FLAC z nagraniem")
    ap.add_argument("--start", required=True, help="nuta pierwszego klawisza, np. C2 lub 36")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Samples"))
    ap.add_argument("--prefix", default="KEYS", help="początek nazwy pliku (domyślnie KEYS)")
    ap.add_argument("--expect", type=int, help="ile nut zagrałeś (do kontroli)")
    ap.add_argument("--threshold", type=float, default=-50.0, help="próg ciszy w dBFS (domyślnie -50)")
    ap.add_argument("--min-gap", type=float, default=0.25, help="minimalna cisza między nutami, s (0.25)")
    ap.add_argument("--min-len", type=float, default=0.15, help="minimalna długość nuty, s (0.15)")
    ap.add_argument("--peak", type=float, default=-9.0, help="docelowy szczyt najgłośniejszej nuty, dBFS (-9)")
    ap.add_argument("--even", action="store_true", help="wyrównaj głośność nut (maks. +-6 dB)")
    ap.add_argument("--mono", action="store_true", help="zapisz jako mono (mniejsze pliki)")
    ap.add_argument("--bits", type=int, choices=[16, 24], default=16, help="głębia bitowa (16)")
    ap.add_argument("--dry-run", action="store_true", help="tylko pokaż wynik")
    args = ap.parse_args()

    data, sr = sf.read(args.input, dtype="float32", always_2d=True)
    mono = data.mean(axis=1)
    start_note = parse_note(args.start)

    segments, noise_floor = find_segments(mono, sr, args.threshold, args.min_gap, args.min_len)
    print(f"Plik: {args.input}  ({len(data) / sr:.1f} s, {sr} Hz, {data.shape[1]} kan.)")
    print(f"Poziom szumu tła: ok. {noise_floor:.0f} dBFS, próg: {args.threshold:.0f} dBFS")
    if args.threshold < noise_floor + 6:
        print("UWAGA: próg jest bardzo blisko szumu tła - podnieś go, np. --threshold -40")
    print(f"Znaleziono nut: {len(segments)}")

    if args.expect is not None and args.expect != len(segments):
        print(f"UWAGA: spodziewano się {args.expect} nut, a znaleziono {len(segments)}.")
        print("  Za dużo -> podnieś --threshold (np. -40) albo zwiększ --min-len.")
        print("  Za mało -> obniż --threshold (np. -60) albo zmniejsz --min-gap.")

    if not segments:
        sys.exit("Nie znaleziono żadnej nuty.")
    if start_note + len(segments) - 1 > 127:
        sys.exit("Za dużo nut - wyszłyby poza zakres MIDI 0-127. Sprawdź --start.")

    pre = int(0.010 * sr)
    post = int(0.050 * sr)
    fade = int(0.030 * sr)

    clips = []
    for s, e in segments:
        a = max(0, s - pre)
        b = min(len(data), e + post)
        clip = data[a:b].copy()
        if args.mono and clip.shape[1] > 1:
            clip = clip.mean(axis=1, keepdims=True)
        f = min(fade, len(clip))
        clip[-f:] *= np.linspace(1.0, 0.0, f, dtype=np.float32)[:, None]
        clips.append(clip)

    if args.even:
        levels = []
        for clip in clips:
            head = clip[: int(0.3 * sr)]
            levels.append(np.sqrt(np.mean(head * head)) + 1e-9)
        target = float(np.median(levels))
        for i, clip in enumerate(clips):
            g = np.clip(target / levels[i], 0.5, 2.0)  # +-6 dB
            clips[i] = clip * g

    peak_all = max(float(np.max(np.abs(c))) for c in clips)
    gain = 10 ** (args.peak / 20.0) / peak_all
    print(f"Wspólne wzmocnienie: {db(gain):+.1f} dB (najgłośniejsza nuta -> {args.peak:.0f} dBFS)")
    print()
    print(f"{'#':>3}  {'nuta':<5} {'MIDI':>4}  {'start':>7}  {'długość':>8}  plik")

    if not args.dry_run:
        os.makedirs(args.out, exist_ok=True)

    subtype = "PCM_16" if args.bits == 16 else "PCM_24"
    for i, ((s, e), clip) in enumerate(zip(segments, clips)):
        midi = start_note + i
        fname = f"{args.prefix}_{midi:03d}.wav"
        print(f"{i + 1:>3}  {note_name(midi):<5} {midi:>4}  {s / sr:>6.2f}s  {len(clip) / sr:>7.2f}s  {fname}")
        if not args.dry_run:
            sf.write(os.path.join(args.out, fname), clip * gain, sr, subtype=subtype)

    print()
    if args.dry_run:
        print("Tryb próbny - nic nie zapisano.")
    else:
        print(f"Zapisano {len(clips)} plików w: {os.path.abspath(args.out)}")
        print("Pamiętaj: usuń z folderu Samples stare pliki DEMO_*.wav!")


if __name__ == "__main__":
    main()
