#pragma once
#include "Params.h"

namespace prism
{
constexpr int kScales = 8, kSizes = 6;
inline const char* const scaleNames[kScales] = { "Major", "Minor", "Lydian", "Dorian", "Mixolydian", "Harmonic minor", "Melodic minor", "Phrygian" };
inline const int scaleSteps[kScales][7] = { { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,8,10 }, { 0,2,4,6,7,9,11 }, { 0,2,3,5,7,9,10 }, { 0,2,4,5,7,9,10 }, { 0,2,3,5,7,8,11 }, { 0,2,3,5,7,9,11 }, { 0,1,3,5,7,8,10 } };
inline const char* const sizeNames[kSizes] = { "Triad", "Add 9", "7th", "9th", "11th", "Sus" };

using Tones = std::array<int, kTones>;

inline Tones packTones (std::vector<int> v)
{
    std::sort (v.begin(), v.end()); v.erase (std::unique (v.begin(), v.end()), v.end());
    Tones t; t.fill (kNoTone); for (size_t i = 0; i < v.size() && i < (size_t) kTones; ++i) t[i] = v[i];
    return t;
}

inline Tones scaleChord (int scale, int degree, int size)
{
    auto at = [&] (int d) { d += degree; return scaleSteps[scale][d % 7] + 12 * (d / 7) - scaleSteps[scale][degree]; };
    const int third = at (2); int nine = at (8), eleven = at (10);
    if (nine == 13) nine = 12;                              // a flat ninth clouds the root: double the root instead
    if (eleven == 17 && third == 4) eleven = 18;            // over a major third, raise the eleventh
    switch (size)
    {
        case 0:  return packTones ({ 0, third, at (4), 12, 12 + third });
        case 1:  return packTones ({ 0, third, at (4), nine, 12 + third });
        case 2:  return packTones ({ 0, third, at (4), at (6), 12 + third });
        case 3:  return packTones ({ 0, third, at (4), at (6), nine });
        case 4:  return packTones ({ 0, third, at (4), at (6), nine, eleven });
        default: { const int four = at (3) == 6 ? 5 : at (3); return packTones ({ 0, four, at (4), at (6) == 11 ? 14 : at (6), nine }); }
    }
}

inline Tones chromaticChord (int rel, int size)              // keys outside the scale: borrowed and secondary chords
{
    static const std::vector<int> maj { 0, 4, 7, 11, 14 }, dom { 0, 4, 7, 10, 14 }, hd { 0, 3, 6, 10, 15 }, min { 0, 3, 7, 10, 14 };
    static const std::vector<int>* const q[12] = { &maj, &maj, &dom, &maj, &dom, &min, &hd, &dom, &maj, &dom, &dom, &hd };
    auto v = *q[rel]; if (size <= 1) v[3] = 12; if (size == 0) v[4] = 12 + v[1];
    return packTones (v);
}

inline std::array<Tones, 12> buildChordMap (int key, int scale, int size)
{
    std::array<Tones, 12> m;
    for (int pc = 0; pc < 12; ++pc)
    {
        const int rel = (pc - key + 12) % 12; int deg = -1;
        for (int d = 0; d < 7; ++d) if (scaleSteps[scale][d] == rel) deg = d;
        m[(size_t) pc] = deg >= 0 ? scaleChord (scale, deg, size) : chromaticChord (rel, size);
    }
    return m;
}

inline const char* noteName (int pc, bool flats)
{
    static const char* const s[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, * const f[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    return (flats ? f : s)[((pc % 12) + 12) % 12];
}
inline bool keyUsesFlats (int key, int scale)
{
    static const int rel[kScales] = { 0, 3, 7, 10, 5, 3, 3, 8 };      // tonic of the relative major
    const int k = (key + rel[scale]) % 12; return k == 5 || k == 10 || k == 3 || k == 8 || k == 1;
}

inline std::string chordName (int pc, const Tones& t, bool flats)
{
    bool has[12] {}; int count = 0, low = 999;
    for (int v : t) if (v != kNoTone) { has[((v % 12) + 12) % 12] = true; ++count; low = std::min (low, v); }
    std::string n = noteName (pc, flats); if (count == 0) return "Rest"; if (count == 1 && has[0]) return n;
    const bool M = has[4], m = has[3] && ! M; const bool b5 = has[6] && ! has[7], s5 = has[8] && ! has[7] && M; const bool nat7 = has[11], b7 = has[10];
    std::string q, ext, alt;
    if (! M && ! m) q = has[5] ? "sus4" : has[2] ? "sus2" : (has[7] ? "5" : "");
    const bool nine = has[2] && q != "sus2", eleven = has[5] && q != "sus4", sixth = has[9] && ! b7 && ! nat7;
    const bool sharp11 = has[6] && has[7];
    std::string num = (b7 || nat7) ? (sharp11 || eleven ? (nine ? "11" : "7") : nine ? "9" : "7") : "";
    if (sharp11 && num == "11") num = "9";
    if (m && b5 && has[9] && ! b7 && ! nat7) return n + "dim7";
    if (m && b5 && ! b7 && ! nat7) return n + "dim";
    if (nat7) ext = m ? "m(maj" + num + ")" : "maj" + num; else if (b7) ext = (m ? "m" : "") + num; else ext = m ? "m" : "";
    if (sixth && (M || m)) ext += nine ? "6/9" : "6"; else if (num.empty() && nine && (M || m)) ext += m ? "(add9)" : "add9"; else if (num.empty() && eleven && (M || m)) ext += m ? "(add11)" : "add11";
    if (b5) alt += "b5"; if (s5) alt += "#5"; if (sharp11) alt += "#11"; if (has[1] && (b7 || nat7 || M || m)) alt += "b9";
    return n + ext + q + alt;
}

// Turns a chord-map entry into sounding notes: inversion, voicing, then voice leading from the last chord.
inline Tones voiceChord (int key, const Tones& map, int inversion, int spread, bool leading, const Tones& prev)
{
    Tones n; int cnt = 0; std::array<int, kTones> v {};
    for (int x : map) if (x != kNoTone) v[(size_t) cnt++] = x;
    n.fill (kNoTone); if (cnt == 0) return n;
    for (int i = 0; i < inversion; ++i) { v[0] += 12; std::sort (v.begin(), v.begin() + cnt); }
    if (spread >= 1 && cnt > 2) v[1] += 12;
    if (spread >= 2) v[0] -= 12;
    if (spread >= 3 && cnt > 3) v[3] += 12;
    std::sort (v.begin(), v.begin() + cnt);
    for (int i = 0; i < cnt; ++i) n[(size_t) i] = key + v[(size_t) i];
    if (leading && prev[1] != kNoTone)
    {
        for (int i = 1; i < cnt; ++i)
        {
            const int o = n[(size_t) i]; const int target = prev[(size_t) i] != kNoTone ? prev[(size_t) i] : o; int best = o; float bc = 1.0e9f;
            for (int k = -2; k <= 2; ++k)
            {
                const int c = o + 12 * k; if (c <= n[0]) continue; bool clash = false; for (int j = 0; j < i; ++j) clash |= n[(size_t) j] == c;
                const float cost = (float) std::abs (c - target) + 0.45f * (float) std::abs (c - o) + (clash ? 40.0f : 0.0f); if (cost < bc) { bc = cost; best = c; }
            }
            n[(size_t) i] = best;
        }
        std::sort (n.begin(), n.begin() + cnt);
    }
    for (int i = 0; i < cnt; ++i) { while (n[(size_t) i] > 120) n[(size_t) i] -= 12; while (n[(size_t) i] < 12) n[(size_t) i] += 12; }
    return n;
}
} // namespace prism
