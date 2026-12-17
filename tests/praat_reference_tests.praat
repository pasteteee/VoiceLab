# Independent reference checks: values from scripts/praat_metrics.praat must equal
# direct Praat commands on the same Sound.
# Run: tools\praat\Praat.exe --run --no-pref-files --utf8 tests\praat_reference_tests.praat
# Relative paths below are resolved from this script's folder.

metricsScript$ = "../scripts/praat_metrics.praat"
wav$ = temporaryDirectory$ + "/voicelab_reference.wav"
out$ = temporaryDirectory$ + "/voicelab_reference.txt"
passed = 0

procedure check: .condition, .message$
    if not .condition
        exitScript: "FAIL  " + .message$
    endif
    appendInfoLine: "ok    ", .message$
    passed = passed + 1
endproc

# Runs the metrics script on a Sound saved as WAV and returns the reloaded Sound.
# Both sides then read the same samples from the same file.
procedure analyze: .sound, .mode$
    selectObject: .sound
    Save as WAV file: wav$
    runScript: metricsScript$, wav$, out$, .mode$
    text$ = readFile$ (out$)
    .reloaded = Read from file: wav$
endproc

procedure metric: .key$
    .line$ = extractLine$ (text$, newline$ + "M " + .key$ + " ")
    .available = number (left$ (.line$, 1))
    .value = if .available = 1 then number (mid$ (.line$, 3, length (.line$))) else undefined fi
endproc

procedure close: .a, .b, .tolerance
    .ok = .a <> undefined and .b <> undefined and abs (.a - .b) <= .tolerance * max (1, abs (.b))
endproc

# Native reference on a 180 Hz tone.
tone = Create Sound from formula: "tone", 1, 0, 1, 16000, "0.5 * sin (2 * pi * 180 * x)"
@analyze: tone, "full"
sound = analyze.reloaded
pitch = To Pitch (ac): 0.01, 50, 15, "yes", 0.03, 0.45, 0.01, 0.35, 0.14, 1000
reference = Get mean: 0, 0, "Hertz"
@metric: "f0_mean"
@close: metric.value, reference, 1e-10
@check: close.ok, "f0_mean equals Pitch: Get mean"
selectObject: sound, pitch
pulses = To PointProcess (cc)
reference = Get jitter (local): 0, 0, 0.0001, 0.02, 1.3
@metric: "jitter_local"
@close: metric.value, 100 * reference, 1e-10
@check: close.ok, "jitter_local equals PointProcess: Get jitter (local)"
selectObject: sound, pulses
reference = Get shimmer (local): 0, 0, 0.0001, 0.02, 1.3, 1.6
@metric: "shimmer_local"
@close: metric.value, 100 * reference, 1e-10
@check: close.ok, "shimmer_local equals Get shimmer (local)"
selectObject: sound
harmonicity = To Harmonicity (cc): 0.01, 50, 0.1, 1.0
frames = Get number of frames
sum = 0
for i to frames
    value = Get value in frame: i
    sum = sum + value
endfor
@metric: "hnr_mean"
@close: metric.value, sum / frames, 1e-10
@check: close.ok, "hnr_mean equals the mean of Harmonicity frames"
@check: index (text$, newline$ + "W ") = 0, "no unavailable analyses on a tone"
@check: length (text$) - length (replace$ (text$, newline$ + "M ", "", 0)) = 45 * 3, "45 metric records"
@check: index (text$, newline$ + "META Praat.exe " + praatVersion$ + newline$) > 0, "META names Praat.exe and its version"

# Spectral grids equal direct To Spectrogram objects.
spectralTone = Create Sound from formula: "tone440", 1, 0, 1, 16000, "0.5 * sin (2 * pi * 440 * x)"
@analyze: spectralTone, "full"
for w to 2
    window = if w = 1 then 0.005 else 0.025 fi
    selectObject: analyze.reloaded
    spectrum = To Spectrogram: window, 5000, 0.005, 20, "Gaussian"
    matrix = To Matrix
    columns = Get number of columns
    rows = Get number of rows
    x1 = Get x of column: 1
    dx = Get column distance
    y1 = Get y of row: 1
    dy = Get row distance
    expected$ = "S " + string$ (window) + " " + string$ (columns) + " " + string$ (rows) + " " + string$ (x1) + " " +
    ... string$ (dx) + " " + string$ (y1) + " " + string$ (dy) + " " + string$ (5000) + newline$
    @check: index (text$, newline$ + expected$) > 0, "spectral grid " + string$ (window * 1000) + " ms equals To Spectrogram"
    removeObject: spectrum, matrix
endfor

# Formant medians equal direct Formant values at the voiced Pitch frames.
pulseTrain = Create Sound from formula: "vowel", 1, 0, 2, 16000, "if col mod round (16000 / 120) = 1 then 1 else 0 fi"
for f to 3
    hz = 500 + (f - 1) * 1000
    bandwidth = 60 + (f - 1) * 30
    radius = exp (-pi * bandwidth / 16000)
    coefficient = 2 * radius * cos (2 * pi * hz / 16000)
    # In-place formula: self [col - 1] is already filtered, which makes this the two-pole recursion.
    Formula: "if col > 2 then self + coefficient * self [col - 1] - radius ^ 2 * self [col - 2] else self fi"
endfor
peak = Get absolute extremum: 0, 0, "None"
Formula: "self * 0.7 / peak"
@analyze: pulseTrain, "full"
sound = analyze.reloaded
pitch = To Pitch (ac): 0.01, 50, 15, "yes", 0.03, 0.45, 0.01, 0.35, 0.14, 1000
frames = Get number of frames
selectObject: sound
formant = To Formant (burg): 0.01, 5, 5500, 0.025, 50
values# = zero# (frames)
count = 0
for i to frames
    selectObject: pitch
    hz = Get value in frame: i, "Hertz"
    t = Get time from frame number: i
    if hz <> undefined
        selectObject: formant
        value = Get value at time: 3, t, "hertz", "linear"
        if value <> undefined
            count = count + 1
            values# [count] = value
        endif
    endif
endfor
part# = zero# (count)
for i to count
    part# [i] = values# [i]
endfor
sorted# = sort# (part#)
median = if count mod 2 then sorted# [(count + 1) / 2] else (sorted# [count / 2] + sorted# [count / 2 + 1]) / 2 fi
@metric: "f3"
@close: metric.value, median, 1e-8
@check: close.ok, "f3 equals the median of Formant: Get value at time"
@metric: "f1"
@check: abs (metric.value - 500) < 80, "F1 of the synthetic vowel"

deleteFile: wav$
deleteFile: out$
appendInfoLine: "Praat reference: ", passed, " checks passed"
