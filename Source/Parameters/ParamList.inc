// PARAM(enumName, id, displayName, kind, min, max, default, unit, choices, modulatable)
// The order defines automation indices and modulation destinations: append, do not reorder.

// ---- Global ------------------------------------------------------------------------------
PARAM(mode,       "mode",       "Mode",            Choice, 0, 2, 0, None, "Vintage|Hybrid|Experimental", 0)
PARAM(inGain,     "in_gain",    "Input Gain",      Lin, -24, 24, 0, dB, "", 0)
PARAM(outGain,    "out_gain",   "Output Gain",     Lin, -24, 24, 0, dB, "", 0)
PARAM(mix,        "mix",        "Dry/Wet",         Lin, 0, 1, 1, Percent, "", 1)
PARAM(width,      "width",      "Master Width",    Lin, 0, 2, 1, Percent, "", 1)
PARAM(safety,     "safety",     "Output Safety",   Choice, 0, 2, 2, None, "Off|Soft|Limiter", 0)
PARAM(mono,       "mono",       "Mono Check",      Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(bypass,     "bypass",     "Bypass",          Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(oversample, "oversample", "Oversampling",    Choice, 0, 2, 1, None, "1x|2x|4x", 0)

// ---- Original PH-830 ---------------------------------------------------------------------
PARAM(vOn,        "v_on",       "PH-830 On",       Bool, 0, 1, 1, None, "Off|On", 0)
PARAM(vRate,      "v_rate",     "Sweep Speed",     Log, 0.016f, 10, 0.3f, Hz, "", 1)
PARAM(vWave,      "v_wave",     "Waveform",        Choice, 0, 2, 0, None, "Sine|Triangle|Sawtooth", 0)
PARAM(vInvert,    "v_invert",   "Inverter Right",  Bool, 0, 1, 1, None, "Off|On", 0)
PARAM(vPhaseL,    "v_phase_l",  "Phase Shift L",   Bool, 0, 1, 1, None, "Normal|Phase Shift", 0)
PARAM(vShiftL,    "v_shift_l",  "Shift Frequency L", Lin, 0, 1, 0.5f, Shift, "", 1)
PARAM(vIntL,      "v_int_l",    "Intensity L",     Lin, 0, 1, 0.5f, Ten, "", 1)
PARAM(vResL,      "v_res_l",    "Resonance L",     Lin, 0, 1, 0.3f, Ten, "", 1)
PARAM(vInL,       "v_in_l",     "Input Level L",   Choice, 0, 2, 1, None, "-20 dB|0 dB|+20 dB", 0)
PARAM(vOutL,      "v_out_l",    "Output Level L",  Choice, 0, 1, 0, None, "0 dB|-20 dB", 0)
PARAM(vPhaseR,    "v_phase_r",  "Phase Shift R",   Bool, 0, 1, 1, None, "Normal|Phase Shift", 0)
PARAM(vShiftR,    "v_shift_r",  "Shift Frequency R", Lin, 0, 1, 0.5f, Shift, "", 1)
PARAM(vIntR,      "v_int_r",    "Intensity R",     Lin, 0, 1, 0.5f, Ten, "", 1)
PARAM(vResR,      "v_res_r",    "Resonance R",     Lin, 0, 1, 0.3f, Ten, "", 1)
PARAM(vInR,       "v_in_r",     "Input Level R",   Choice, 0, 2, 1, None, "-20 dB|0 dB|+20 dB", 0)
PARAM(vOutR,      "v_out_r",    "Output Level R",  Choice, 0, 1, 0, None, "0 dB|-20 dB", 0)

// ---- Routing -----------------------------------------------------------------------------
#define MODULES "Empty|PH-830|Phase Matrix|Phase Distortion|Resonator|Spatial Phase"
PARAM(topology,   "topology",   "Routing",         Choice, 0, 4, 0, None, "Serial|Parallel|Split|Dual L/R|Fan", 0)
PARAM(slot1,      "slot1",      "Slot 1",          Choice, 0, 5, 1, None, MODULES, 0)
PARAM(slot2,      "slot2",      "Slot 2",          Choice, 0, 5, 2, None, MODULES, 0)
PARAM(slot3,      "slot3",      "Slot 3",          Choice, 0, 5, 3, None, MODULES, 0)
PARAM(slot4,      "slot4",      "Slot 4",          Choice, 0, 5, 4, None, MODULES, 0)
PARAM(slot5,      "slot5",      "Slot 5",          Choice, 0, 5, 5, None, MODULES, 0)
#undef MODULES
PARAM(gfAmount,   "gf_amount",  "Loop Feedback",   Lin, 0, 0.95f, 0, Percent, "", 1)
PARAM(gfTime,     "gf_time",    "Loop Time",       Log, 5, 1000, 180, Ms, "", 1)
PARAM(gfTone,     "gf_tone",    "Loop Tone",       Log, 200, 16000, 6000, Hz, "", 1)
PARAM(gfCross,    "gf_cross",   "Loop Cross",      Lin, 0, 1, 0, Percent, "", 1)

// ---- Phase Matrix ------------------------------------------------------------------------
PARAM(mxOn,       "mx_on",      "Matrix On",       Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(mxConfig,   "mx_config",  "Matrix Routing",  Choice, 0, 5, 0, None, "Serial|Parallel|Stereo Cross|Dual Independent|Recursive|Experimental", 0)
PARAM(mxStages,   "mx_stages",  "Matrix Stages",   Int, 1, 12, 6, None, "", 0)
PARAM(mxFreq,     "mx_freq",    "Phase Frequency", Log, 30, 12000, 700, Hz, "", 1)
PARAM(mxSpread,   "mx_spread",  "Phase Spread",    Lin, -4, 4, 1, Octave, "", 1)
PARAM(mxOffset,   "mx_offset",  "Line Offset",     Lin, -4, 4, 1, Octave, "", 1)
PARAM(mxStereo,   "mx_stereo",  "Stereo Offset",   Lin, -4, 4, 0.3f, Octave, "", 1)
PARAM(mxFeedback, "mx_feedback","Matrix Feedback", Lin, -0.98f, 0.98f, 0.5f, Percent, "", 1)
PARAM(mxCross,    "mx_cross",   "Matrix Cross",    Lin, 0, 1, 0, Percent, "", 1)
PARAM(mxTwist,    "mx_twist",   "Matrix Twist",    Lin, 0, 1, 0.3f, Percent, "", 1)
PARAM(mxTime,     "mx_time",    "Matrix Time",     Log, 0.02f, 60, 0.02f, Ms, "", 1)
PARAM(mxLowCut,   "mx_lowcut",  "Feedback Low Cut", Log, 10, 2000, 30, Hz, "", 1)
PARAM(mxHighCut,  "mx_highcut", "Feedback High Cut", Log, 300, 18000, 14000, Hz, "", 1)
PARAM(mxInvert,   "mx_invert",  "Matrix Invert",   Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(mxMix,      "mx_mix",     "Matrix Mix",      Lin, 0, 1, 0.5f, Percent, "", 1)

// ---- Phase Distortion --------------------------------------------------------------------
PARAM(pdOn,       "pd_on",      "Distortion On",   Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(pdAmount,   "pd_amount",  "PD Amount",       Lin, 0, 1, 0.5f, Percent, "", 1)
PARAM(pdWarp,     "pd_warp",    "Phase Warp",      Lin, 0, 1, 0.3f, Percent, "", 1)
PARAM(pdFold,     "pd_fold",    "Phase Fold",      Lin, 0, 1, 0, Percent, "", 1)
PARAM(pdAsym,     "pd_asym",    "Asymmetry",       Lin, -1, 1, 0, Percent, "", 1)
PARAM(pdDensity,  "pd_density", "Harmonic Density", Lin, 1, 8, 4, Number, "", 1)
PARAM(pdTension,  "pd_tension", "Spectral Tension", Log, 60, 10000, 900, Hz, "", 1)
PARAM(pdRate,     "pd_rate",    "PD Mod Rate",     Log, 0.05f, 2000, 60, Hz, "", 1)
PARAM(pdDepth,    "pd_depth",   "PD Mod Depth",    Lin, 0, 1, 0.2f, Percent, "", 1)
PARAM(pdFeedback, "pd_feedback","PD Feedback",     Lin, 0, 0.95f, 0, Percent, "", 1)
PARAM(pdMix,      "pd_mix",     "PD Mix",          Lin, 0, 1, 1, Percent, "", 1)

// ---- Resonator ---------------------------------------------------------------------------
PARAM(rsOn,       "rs_on",      "Resonator On",    Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(rsType,     "rs_type",    "Resonator Type",  Choice, 0, 5, 0, None, "Harmonic|Inharmonic|Metallic|Bell|Industrial|Experimental", 0)
PARAM(rsFreq,     "rs_freq",    "Resonator Freq",  Log, 20, 4000, 110, Hz, "", 1)
PARAM(rsResonance,"rs_reso",    "Resonance",       Lin, 0, 1, 0.5f, Percent, "", 1)
PARAM(rsDecay,    "rs_decay",   "Decay",           Log, 0.05f, 60, 3, Sec, "", 1)
PARAM(rsDamping,  "rs_damping", "Damping",         Lin, 0, 1, 0.3f, Percent, "", 1)
PARAM(rsFeedback, "rs_feedback","Mode Feedback",   Lin, 0, 1, 0.2f, Percent, "", 1)
PARAM(rsStretch,  "rs_stretch", "Stretch",         Lin, -0.5f, 0.5f, 0, Percent, "", 1)
PARAM(rsDensity,  "rs_density", "Mode Density",    Lin, 1, 32, 20, Number, "", 1)
PARAM(rsDetune,   "rs_detune",  "Stereo Detune",   Lin, 0, 1, 0.2f, Percent, "", 1)
PARAM(rsMix,      "rs_mix",     "Resonator Mix",   Lin, 0, 1, 0.5f, Percent, "", 1)

// ---- Phase Freeze (phase configuration) and Spectral Freeze (audio) ----------------------
PARAM(fzHold,     "fz_hold",    "Phase Freeze",    Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(fzMorph,    "fz_morph",   "Morph Amount",    Lin, 0, 1, 1, Percent, "", 1)
PARAM(fzFreq,     "fz_freq",    "Frequency Morph", Lin, -4, 4, 0, Octave, "", 1)
PARAM(fzSpread,   "fz_spread",  "Frozen Spread",   Lin, -4, 4, 0, Octave, "", 1)
PARAM(fzReso,     "fz_reso",    "Frozen Resonance", Lin, 0, 1, 0.5f, Percent, "", 1)
PARAM(fzFeedback, "fz_feedback","Frozen Feedback", Lin, -1, 1, 0, Percent, "", 1)
PARAM(fzSpectral, "fz_spectral","Spectral Position", Lin, -3, 3, 0, Octave, "", 1)
PARAM(fzStereo,   "fz_stereo",  "Stereo Position", Lin, -1, 1, 0, Percent, "", 1)
PARAM(sfHold,     "sf_hold",    "Spectral Freeze", Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(sfLevel,    "sf_level",   "Spectral Level",  Lin, 0, 1, 0.7f, Percent, "", 1)
PARAM(sfInput,    "sf_input",   "Live Input",      Lin, 0, 1, 1, Percent, "", 1)
PARAM(sfShift,    "sf_shift",   "Spectral Shift",  Lin, -24, 24, 0, Semi, "", 1)
PARAM(sfBlur,     "sf_blur",    "Spectral Blur",   Lin, 0, 1, 0.1f, Percent, "", 1)
PARAM(sfMotion,   "sf_motion",  "Spectral Motion", Lin, 0, 1, 0.5f, Percent, "", 1)

// ---- Spatial Phase -----------------------------------------------------------------------
PARAM(spOn,       "sp_on",      "Spatial On",      Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(spWidth,    "sp_width",   "Spatial Width",   Lin, 0, 2, 1.2f, Percent, "", 1)
PARAM(spRotate,   "sp_rotate",  "Rotation",        Lin, -1, 1, 0, Angle, "", 1)
PARAM(spOrbit,    "sp_orbit",   "Orbit Depth",     Lin, 0, 1, 0.2f, Percent, "", 1)
PARAM(spRate,     "sp_rate",    "Orbit Rate",      Log, 0.01f, 10, 0.1f, Hz, "", 1)
PARAM(spDiverge,  "sp_diverge", "Phase Divergence", Lin, 0, 1, 0.3f, Percent, "", 1)
PARAM(spDecorr,   "sp_decorr",  "Decorrelation",   Lin, 0, 1, 0.2f, Percent, "", 1)
PARAM(spCross,    "sp_cross",   "Cross Feedback",  Lin, 0, 0.9f, 0, Percent, "", 1)
PARAM(spAsym,     "sp_asym",    "Asymmetric Mod",  Lin, 0, 1, 0.2f, Percent, "", 1)
PARAM(spBass,     "sp_bass",    "Mono Bass",       Log, 20, 500, 90, Hz, "", 1)
PARAM(spInvert,   "sp_invert",  "Invert Right",    Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(spMix,      "sp_mix",     "Spatial Mix",     Lin, 0, 1, 1, Percent, "", 1)

// ---- Phase Evolution ---------------------------------------------------------------------
PARAM(evOn,       "ev_on",      "Evolution On",    Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(evSpeed,    "ev_speed",   "Evolution Speed", Log, 0.1f, 10, 1, Times, "", 0)
PARAM(evLength,   "ev_length",  "Evolution Length", Log, 1, 60, 8, Sec, "", 0)
PARAM(evComplex,  "ev_complex", "Complexity",      Lin, 0, 1, 0.5f, Percent, "", 0)
PARAM(evHarmonic, "ev_harmonic","Harmonicity",     Lin, 0, 1, 0.5f, Percent, "", 0)
PARAM(evRandom,   "ev_random",  "Randomness",      Lin, 0, 1, 0.4f, Percent, "", 0)
PARAM(evStable,   "ev_stable",  "Stability",       Lin, 0, 1, 0.5f, Percent, "", 0)
PARAM(evMutate,   "ev_mutate",  "Mutation Amount", Lin, 0, 1, 0.4f, Percent, "", 1)
PARAM(evRepeat,   "ev_repeat",  "Repeat Probability", Lin, 0, 1, 0.2f, Percent, "", 0)
PARAM(evSeed,     "ev_seed",    "Evolution Seed",  Int, 1, 999, 83, None, "", 0)

// ---- Modulators --------------------------------------------------------------------------
#define SYNCS "Free|8 bars|4 bars|2 bars|1 bar|1/2|1/4|1/8|1/16|1/4 T|1/8 T|1/4 D|1/8 D"
#define LFO(n, r) \
PARAM(l##n##Type,   "l" #n "_type",   "LFO " #n " Type",   Choice, 0, 6, 0, None, "Sine|Triangle|Saw|Square|Random|S & H|Smooth Random", 0) \
PARAM(l##n##Rate,   "l" #n "_rate",   "LFO " #n " Rate",   Log, 0.01f, 30, r, Hz, "", 1) \
PARAM(l##n##Sync,   "l" #n "_sync",   "LFO " #n " Sync",   Choice, 0, 12, 0, None, SYNCS, 0) \
PARAM(l##n##Depth,  "l" #n "_depth",  "LFO " #n " Depth",  Lin, 0, 1, 1, Percent, "", 1) \
PARAM(l##n##Phase,  "l" #n "_phase",  "LFO " #n " Phase",  Lin, 0, 1, 0, Angle360, "", 1) \
PARAM(l##n##Offset, "l" #n "_offset", "LFO " #n " Offset", Lin, -1, 1, 0, Percent, "", 1) \
PARAM(l##n##Shape,  "l" #n "_shape",  "LFO " #n " Shape",  Lin, -1, 1, 0, Percent, "", 1) \
PARAM(l##n##Trig,   "l" #n "_trig",   "LFO " #n " Trigger", Choice, 0, 3, 0, None, "Free|Trigger|Transient|One Shot", 0)
LFO(1, 0.2f) LFO(2, 0.07f) LFO(3, 1) LFO(4, 4)
#undef LFO
PARAM(envAttack,  "env_attack", "Envelope Attack", Log, 0.5f, 500, 10, Ms, "", 0)
PARAM(envRelease, "env_release","Envelope Release", Log, 5, 5000, 300, Ms, "", 0)
PARAM(envGain,    "env_gain",   "Envelope Gain",   Lin, 0, 36, 12, dB, "", 0)
PARAM(trSense,    "tr_sense",   "Transient Sensitivity", Lin, 0, 1, 0.5f, Percent, "", 0)
PARAM(trDecay,    "tr_decay",   "Transient Decay", Log, 10, 10000, 400, Ms, "", 0)
PARAM(sqSync,     "sq_sync",    "Steps Sync",      Choice, 0, 12, 0, None, SYNCS, 0)
PARAM(sqRate,     "sq_rate",    "Steps Rate",      Log, 0.1f, 30, 4, Hz, "", 1)
PARAM(sqLength,   "sq_length",  "Steps Length",    Int, 1, 16, 16, None, "", 0)
PARAM(sqGlide,    "sq_glide",   "Steps Glide",     Lin, 0, 1, 0.1f, Percent, "", 1)
#undef SYNCS
#define STEP(n, d) PARAM(step##n, "step" #n, "Step " #n, Lin, -1, 1, d, Percent, "", 0)
STEP(1, 1) STEP(2, 0) STEP(3, 0.5f) STEP(4, -0.5f) STEP(5, 0.8f) STEP(6, 0) STEP(7, -1) STEP(8, 0.3f)
STEP(9, 1) STEP(10, -0.3f) STEP(11, 0.5f) STEP(12, 0) STEP(13, -0.8f) STEP(14, 0.2f) STEP(15, 0.6f) STEP(16, -0.6f)
#undef STEP

// ---- Motion Recorder playback ------------------------------------------------------------
PARAM(mrPlay,     "mr_play",    "Motion Play",     Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(mrMode,     "mr_mode",    "Motion Mode",     Choice, 0, 3, 0, None, "Loop|One Shot|Reverse|Ping Pong", 0)
PARAM(mrSpeed,    "mr_speed",   "Motion Speed",    Log, 0.1f, 10, 1, Times, "", 1)
PARAM(mrDepth,    "mr_depth",   "Motion Depth",    Lin, 0, 2, 1, Percent, "", 1)
PARAM(mrQuant,    "mr_quant",   "Motion Quantize", Int, 0, 32, 0, None, "", 0)
PARAM(mrSmooth,   "mr_smooth",  "Motion Smooth",   Lin, 0, 1, 0.1f, Percent, "", 0)

// ---- Time Designer -----------------------------------------------------------------------
PARAM(tdOn,       "td_on",      "Time Designer On", Bool, 0, 1, 0, None, "Off|On", 0)
PARAM(tdLength,   "td_length",  "Timeline Length", Log, 1, 120, 30, Sec, "", 1)
PARAM(tdMode,     "td_mode",    "Timeline Mode",   Choice, 0, 5, 1, None, "One Shot|Loop|Reverse|Ping Pong|Hold|Random Evolution", 0)
PARAM(tdSync,     "td_sync",    "Timeline Clock",  Choice, 0, 2, 0, None, "Seconds|Host Tempo|Host Position", 0)
PARAM(tdTrig,     "td_trig",    "Timeline Trigger", Choice, 0, 3, 0, None, "Button|MIDI Note|Transient|Host Play", 0)

// ---- Modulation matrix -------------------------------------------------------------------
#define ROUTE(n) \
PARAM(m##n##Src, "m" #n "_src", "Mod " #n " Source", Source, 0, 0, 0, None, "", 0) \
PARAM(m##n##Dst, "m" #n "_dst", "Mod " #n " Destination", Dest, 0, 0, 0, None, "", 0) \
PARAM(m##n##Amt, "m" #n "_amt", "Mod " #n " Amount", Lin, -1, 1, 0, Percent, "", 0)
ROUTE(1) ROUTE(2) ROUTE(3) ROUTE(4) ROUTE(5) ROUTE(6) ROUTE(7) ROUTE(8)
ROUTE(9) ROUTE(10) ROUTE(11) ROUTE(12) ROUTE(13) ROUTE(14) ROUTE(15) ROUTE(16)
#undef ROUTE
