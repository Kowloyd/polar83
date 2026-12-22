// Every number that comes from the hardware lives here, with its evidence class:
//   [A] read from the Roland service notes (Nov 1978) / schematic 354-034
//   [B] engineering interpretation (derived, fitted, or a hard-to-read value)
//   [C] digital implementation decision
// Left-channel reference designators are used; the right channel is identical.
#pragma once
#include <algorithm>
#include <cmath>

namespace ph830::cal {

inline constexpr double kPi = 3.14159265358979323846;

inline constexpr double parallel(double a, double b) { return a * b / (a + b); }

// ---- All-pass stages (IC202..IC205) --------------------------------------------------
inline constexpr int    kStages   = 8;        // [A]
inline constexpr int    kLedPairs = 4;        // [A] PH201..PH204, two LDRs per LED
inline constexpr double kStageC   = 0.01e-6;  // [A] C222..C229
inline constexpr double kStageRp  = 560.0e3;  // [A] R255 etc., in parallel with each LDR
inline constexpr double kCentreHz = 1000.0;   // [A] adjustment 3-2: 90 deg per stage at 1 kHz

// ---- Feedback summing amplifier (IC201) ----------------------------------------------
inline constexpr double kRinPhaser = 68.0e3;  // [A] R246
inline constexpr double kRfSum     = 47.0e3;  // [A] R248
inline constexpr double kRfbA      = 39.0e3;  // [A] R250
inline constexpr double kRfbB      = 27.0e3;  // [A] R249
inline constexpr double kCfb       = 470.0e-12; // [A] C221
inline constexpr double kResPot    = 10.0e3;  // [A] VR201, 10k linear
inline constexpr double kCwet      = 10.0e-6; // [A] C230
inline constexpr double kPhaserInGain = kRfSum / kRinPhaser;              // 0.691 = -3.2 dB
inline constexpr double kFeedbackLpHz =
    1.0 / (2.0 * kPi * kCfb * parallel(kRfbA, kRfbB));                    // 21.2 kHz
inline constexpr double kWetHpHz = 1.0 / (2.0 * kPi * kCwet * kResPot);   // 1.6 Hz

/** Loop gain for resonance pot position p (0..1), including loading of the wiper.
    Maximum is 47/66 = 0.712, so the original can never self-oscillate. */
inline double resonanceLoopGain(double p) {
    p = std::clamp(p, 0.0, 1.0);
    return p * kRfSum / (kRfbA + kRfbB + kResPot * p * (1.0 - p));
}

// ---- Output mixer (Q208..Q212) -------------------------------------------------------
inline constexpr double kRmixF   = 47.0e3;    // [A] R241
inline constexpr double kRdryS   = 10.0e3;    // [A] R227 (PH206 shunts it when bypassed)
inline constexpr double kRdryG   = 47.0e3;    // [A] R228
inline constexpr double kRdryM   = 47.0e3;    // [A] R229
inline constexpr double kRwetS   = 10.0e3;    // [A] R230
inline constexpr double kRwetG   = 47.0e3;    // [B] R231 is smeared: 47k gives near-equal dry/wet;
                                              //     4.7k would leave the notches only ~7 dB deep
inline constexpr double kRwetM   = 33.0e3;    // [A] R232
inline constexpr double kDryGainPhase = parallel(kRdryG, kRdryM)
        / (parallel(kRdryG, kRdryM) + kRdryS) * kRmixF / kRdryM;          // 0.701
inline constexpr double kDryGainNormal = 1.0;                             // R226 = R241
inline constexpr double kWetGain = parallel(kRwetG, kRwetM)
        / (parallel(kRwetG, kRwetM) + kRwetS) * kRmixF / kRwetM;          // 0.940
inline constexpr double kMixHpHz = 2.0;       // [B] C210 4.7u with the mixer source resistance

// ---- Input / output level ------------------------------------------------------------
// The panel legend is the NOMINAL LEVEL, not a gain. [A] by switch wiring:
//   "-20 dB" -> buffer -> R213 5.6k into the 56k amplifier  = +20 dB of gain
//   "+20 dB" -> 47k / 5.6k attenuator                        = -20 dB of gain
inline constexpr double kGainForMinus20 = 56.0e3 / 5.6e3;                 // +20.0 dB
inline constexpr double kGainForPlus20 =
        parallel(5.6e3, 56.0e3) / (parallel(5.6e3, 56.0e3) + 47.0e3);     // -20.2 dB
inline constexpr double kOutputPad = 0.1;     // [A] legend -20 dB

// ---- Control voltage and LDR law -----------------------------------------------------
// The LED current of each pair is one half of a PNP differential pair (Q213..Q216):
//   I = It / (1 + exp(-(v0 + u))),  R_LDR ~ I^-gamma
inline constexpr double kLfoVolts = 5.0;      // [A] 10 Vp-p +/-1 V, adjustment 2-1 and 2-2
/** Travel of the SHIFT FREQUENCY pot equivalent to 1 V on EXT CV at full intensity.
    IC6: (4.7k/43.7k)*(1 + 22k/(220k||330k)) against 15 V * 22k/220k. [B] */
inline constexpr double kKnobPerVolt = 0.083651;
// Fitted to the 12 panel graduations (30..10k); rms error 0.09 octave. [B]
// gamma is an effective exponent for LED + CdS cell, not a data-sheet value.
inline constexpr double kDriveK  =  6.75406294;
inline constexpr double kGamma   =  2.28721125;
inline constexpr double kDriveV0 = -0.67256405;

inline double ledFraction(double v) { return 1.0 / (1.0 + std::exp(-v)); }

/** LDR conductance at the 1 kHz calibration point. */
inline double refConductance() {
    return 2.0 * kPi * kCentreHz * kStageC - 1.0 / kStageRp;
}
/** Static LDR conductance for a control position u in pot-travel units (0 = 1 kHz). */
inline double ldrConductance(double u) {
    const double ratio = ledFraction(kDriveV0 + kDriveK * u) / ledFraction(kDriveV0);
    return refConductance() * std::pow(ratio, kGamma);
}
/** All-pass corner frequency: LDR in parallel with 560k, against 0.01 uF. */
inline double cornerHz(double conductance) {
    return (conductance + 1.0 / kStageRp) / (2.0 * kPi * kStageC);
}
inline double knobToHz(double knob) { return cornerHz(ldrConductance(knob - 0.5)); }
inline double hzToKnob(double hz) {
    const double g = std::max(2.0 * kPi * hz * kStageC - 1.0 / kStageRp, 1.0e-9);
    double s = ledFraction(kDriveV0) * std::pow(g / refConductance(), 1.0 / kGamma);
    s = std::clamp(s, 1.0e-6, 1.0 - 1.0e-6);
    return std::clamp(0.5 + (std::log(s / (1.0 - s)) - kDriveV0) / kDriveK, 0.0, 1.0);
}

// LDR dynamics: the service notes give no figures; typical CdS behaviour assumed. [B]
inline constexpr double kLdrTauRise = 0.006;  // s, resistance falling (LED brighter)
inline constexpr double kLdrTauFall = 0.018;  // s, resistance rising, at the 1 kHz point

// ---- LFO (IC7, IC8, IC9) -------------------------------------------------------------
inline constexpr double kRateMinHz = 0.016;   // [A] adjustment 2-1
inline constexpr double kRateMaxHz = 10.0;    // [A] adjustment 2-2
inline constexpr double kSineLpHz  = 1.0 / (2.0 * kPi * 100.0e3 * 0.047e-6); // [A] C44, 34 Hz
inline constexpr double kSawLpHz   = 1.0 / (2.0 * kPi * 100.0e3 * 0.01e-6);  // [A] C45, 159 Hz
inline constexpr double kTrigTau   = 0.22e-6 * 4.7e3; // [B] C43 discharged through R123, ~1 ms

// ---- Digital level reference ---------------------------------------------------------
inline constexpr double kVoltsPerUnit = 8.70;                  // [C] -18 dBFS = 0 dBu (sine)
inline constexpr double kClipLevel    = 13.0 / kVoltsPerUnit;  // [B] op-amp swing on +/-15 V
inline constexpr double kLedRedLevel  = 12.7 / kVoltsPerUnit;  // [B] CD4001 threshold, R328/R329
inline constexpr double kLedGreenLevel = 0.03;                 // [C] signal-present indication

} // namespace ph830::cal
