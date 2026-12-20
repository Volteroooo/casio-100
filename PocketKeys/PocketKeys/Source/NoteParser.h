#pragma once

#include <juce_core/juce_core.h>

// Zamienia nazwę pliku próbki na numer nuty MIDI (0-127), albo zwraca -1.
//
// Rozpoznawane nazwy (liczy się ostatni fragment po "_", "-" lub spacji):
//   "060.wav"              -> 60   (sam numer MIDI - najprostsze i jednoznaczne)
//   "EPiano_060.wav"       -> 60
//   "C4.wav"               -> 60   (C4 = 60 = środkowe C)
//   "EPiano_F#3.wav"       -> 54
//   "Piano_Bb2.wav"        -> 46
namespace NoteParser
{
    inline int fromFilename (const juce::String& filename)
    {
        auto stem = filename.upToLastOccurrenceOf (".", false, false).trim();
        if (stem.isEmpty())
            stem = filename.trim();

        // ostatni fragment po separatorze
        auto token = stem;
        for (auto sep : { "_", " ", "-" })
            if (token.containsChar (sep[0]))
            {
                // myślnik może być znakiem minus w oktawie (np. "C-1"), więc go pomijamy,
                // jeśli po nim nie ma litery
                auto last = token.fromLastOccurrenceOf (sep, false, false);
                if (last.isNotEmpty() && (sep[0] != '-' || juce::CharacterFunctions::isLetter (last[0])))
                    token = last;
            }

        token = token.trim();
        if (token.isEmpty())
            return -1;

        // 1) same cyfry -> numer MIDI
        if (token.containsOnly ("0123456789"))
        {
            const int n = token.getIntValue();
            return (n >= 0 && n <= 127) ? n : -1;
        }

        // 2) nazwa nuty: litera, opcjonalnie # lub b, opcjonalnie minus, cyfry oktawy
        const auto letter = juce::CharacterFunctions::toUpperCase (token[0]);
        int semitone = 0;
        switch (letter)
        {
            case 'C': semitone = 0;  break;
            case 'D': semitone = 2;  break;
            case 'E': semitone = 4;  break;
            case 'F': semitone = 5;  break;
            case 'G': semitone = 7;  break;
            case 'A': semitone = 9;  break;
            case 'B': semitone = 11; break;
            default:  return -1;
        }

        int pos = 1;
        if (token[pos] == '#')
        {
            ++semitone;
            ++pos;
        }
        else if (token[pos] == 'b' && (juce::CharacterFunctions::isDigit (token[pos + 1]) || token[pos + 1] == '-'))
        {
            --semitone;
            ++pos;
        }

        const auto octaveText = token.substring (pos);
        if (octaveText.isEmpty() || ! octaveText.containsOnly ("-0123456789"))
            return -1;

        const int octave = octaveText.getIntValue();
        const int midi = 12 * (octave + 1) + semitone;
        return (midi >= 0 && midi <= 127) ? midi : -1;
    }
}
