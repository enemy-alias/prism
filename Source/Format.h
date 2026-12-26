#pragma once
#include <juce_core/juce_core.h>
#include "dsp/Params.h"

namespace prism
{
inline juce::String secondsText (float s) { return s < 0.1f ? juce::String (s * 1000, 1) + " ms" : s < 1 ? juce::String (juce::roundToInt (s * 1000)) + " ms" : juce::String (s, 2) + " s"; }

inline juce::String valueText (int i, float norm, bool synced = false)
{
    const auto& d = params()[(size_t) i]; const float v = d.denorm (norm);
    switch (d.unit)
    {
        case Unit::Pct:    return juce::String (juce::roundToInt (v * 100)) + "%";
        case Unit::BiPct:  if (d.name.find ("Pan") != std::string::npos) { const int p = juce::roundToInt (v * 100); return p == 0 ? "Centre" : juce::String (std::abs (p)) + (p < 0 ? " L" : " R"); } return juce::String (juce::roundToInt (v * 100)) + "%";
        case Unit::Hz:     return v >= 10000 ? juce::String (v / 1000, 1) + " kHz" : v >= 1000 ? juce::String (v / 1000, 2) + " kHz" : juce::String (v, v < 10 ? 2 : 1) + " Hz";
        case Unit::Sec:    return secondsText (v);
        case Unit::Ms:     return v < 10 ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms";
        case Unit::Db:     return (v > 0.05f ? "+" : "") + juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB";
        case Unit::Cents:  return (v > 0.05f ? "+" : "") + juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " ct";
        case Unit::Semi:   return juce::String ((int) v) + " st";
        case Unit::X:      return juce::String (v, 2) + "x";
        case Unit::Choice: case Unit::Toggle: return d.choices[(int) v];
        case Unit::Int:    return juce::String ((int) v);
        case Unit::Bits: return juce::String (v, 1) + " bit";
        case Unit::LfoRate: return synced ? juce::String (divNames[divIndex (norm)]) : juce::String (lfoHz (norm), lfoHz (norm) < 1 ? 2 : 1) + " Hz";
        case Unit::DelayTime: return synced ? juce::String (divNames[divIndex (norm)]) : secondsText (delaySeconds (norm));
    }
    return {};
}

inline juce::String hostName (int i)
{
    const auto& d = params()[(size_t) i]; const juce::String n (d.name);
    const bool own = d.module <= MdBells || d.module == MdMaster || d.module == MdModulation || i == pGrainMorph || (i >= pMat0 && i <= pMat3) || i == pMatX || i == pMatY || i == pShOn || i == pOtOn || i == pSdOn || i == pStOn || i == pChOn || i == pEqOn || i == pGlOn || i == pCrOn || i == pFlOn || i == pArOn;
    return own ? n : juce::String (moduleNames[d.module]) + " " + n;
}
} // namespace prism
